// SPDX-License-Identifier: GPL-3.0-or-later
// Original Windows transport backend. Algorithms/callbacks are unchanged in B2.1.
// No STL, Cinema SDK objects, renderer pointers or allocator crosses this API.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <wchar.h>
#include <stdio.h>
#include <windows.h>
#include "../../../shared/scene_limits.h"
#include "../../../shared/build_identity.h"
#include "../../../shared/worker_diagnostics.h"
#include "../../../shared/preview_control.h"
#include "../../../shared/scene_delta_wire.h"
#include "../../../shared/material_graph_wire.h"
#include "../../../shared/material_binding_wire.h"
#include "../../../shared/render_settings.h"

#include "primitives.h"
#include "../../worker_client_types.h"
namespace cinecycles::client
{
struct Handle
{
	HANDLE h = nullptr;
	~Handle()
	{
		if (h && h != INVALID_HANDLE_VALUE)
			CloseHandle(h);
	}
	Handle() = default;
	Handle(const Handle&) = delete;
	Handle& operator=(const Handle&) = delete;
};
inline void
Put32(unsigned char *p, unsigned v)
{
	for (unsigned i = 0; i < 4; ++i)
		p[i] = static_cast<unsigned char>(v >> (i * 8));
}
inline void
Put64(unsigned char *p, unsigned long long v)
{
	for (unsigned i = 0; i < 8; ++i)
		p[i] = static_cast<unsigned char>(v >> (i * 8));
}
inline unsigned
Get32(const unsigned char *p)
{
	unsigned v = 0;
	for (unsigned i = 0; i < 4; ++i)
		v |= static_cast<unsigned>(p[i]) << (i * 8);
	return v;
}
inline unsigned long long
Get64(const unsigned char *p)
{
	return Get32(p) | (static_cast<unsigned long long>(Get32(p + 4)) << 32);
}
inline bool
Cancel(const Options& o)
{
	return o.cancelled && o.cancelled(o.context);
}

inline bool
Transfer(HANDLE pipe, void *buffer, unsigned size, bool write, const Options& o, ULONGLONG deadline)
{
	auto *bytes = static_cast<unsigned char *>(buffer);
	unsigned offset = 0;
	while (offset < size)
	{
		Handle event;
		event.h = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		if (!event.h)
			return false;
		OVERLAPPED operation{};
		operation.hEvent = event.h;
		DWORD count = 0;
		const BOOL ok = write ? WriteFile(pipe, bytes + offset, size - offset, &count, &operation)
													: ReadFile(pipe, bytes + offset, size - offset, &count, &operation);
		if (!ok)
		{
			if (GetLastError() != ERROR_IO_PENDING)
				return false;
			while (WaitForSingleObject(event.h, 5) == WAIT_TIMEOUT)
			{
				if (Cancel(o) || GetTickCount64() >= deadline)
				{
					CancelIoEx(pipe, &operation);
					// The OVERLAPPED/event/storage must outlive completion, even on cancellation.
					GetOverlappedResult(pipe, &operation, &count, TRUE);
					return false;
				}
			}
			if (!GetOverlappedResult(pipe, &operation, &count, FALSE))
				return false;
		}
		if (!count)
			return false;
		offset += count;
	}
	return true;
}
inline bool
Send(HANDLE pipe,
		 unsigned type,
		 unsigned request,
		 void *data,
		 unsigned size,
		 const Options& o,
		 ULONGLONG deadline)
{
	unsigned char header[24] = { 'C', 'C', 'Y', '1', 1, 0, 0, 0 };
	header[6] = static_cast<unsigned char>(type);
	Put32(header + 8, size);
	Put64(header + 12, 1);
	Put32(header + 20, request);
	return Transfer(pipe, header, 24, true, o, deadline) && Transfer(pipe, data, size, true, o, deadline);
}
inline Result
Run(const Options& initial)
{
	Options o = initial;
	const bool persistent = o.next && o.changed && o.progressive;
	if (!o.executable || !o.resources || !o.payload || o.payload_size < 24 ||
			o.payload_size > scene_limits::kMaxSnapshotBytes + 24u || !o.width || !o.height ||
			static_cast<unsigned long long>(o.width) * o.height > 16777216 || (!o.frame && !o.revision_frame && !o.scene_frame))
		return Result::ProtocolFailed;
	const DWORD attributes = GetFileAttributesW(o.executable);
	if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY))
		return Result::LaunchFailed;
	wchar_t pipe_name[128];
	static volatile LONG sequence = 0;
	if (swprintf_s(pipe_name,
								 L"\\\\.\\pipe\\cinecycles-host-%lu-%llu-%ld",
								 GetCurrentProcessId(),
								 GetTickCount64(),
								 InterlockedIncrement(&sequence)) < 0)
		return Result::LaunchFailed;
	// Quote explicit arguments; quotes within filesystem paths are rejected.
	for (const wchar_t *p = o.executable; *p; ++p)
		if (*p == L'"')
			return Result::LaunchFailed;
	for (const wchar_t *p = o.resources; *p; ++p)
		if (*p == L'"')
			return Result::LaunchFailed;
	wchar_t command[32768];
	if (swprintf_s(
				command, L"\"%s\" --pipe \"%s\" --resources \"%s\\.\"", o.executable, pipe_name, o.resources) < 0)
		return Result::LaunchFailed;
	Handle job;
	job.h = CreateJobObjectW(nullptr, nullptr);
	if (!job.h)
		return Result::LaunchFailed;
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	if (!SetInformationJobObject(job.h, JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
		return Result::LaunchFailed;
	STARTUPINFOW startup{};
	startup.cb = sizeof(startup);
	PROCESS_INFORMATION process_info{};
	if (!CreateProcessW(o.executable,
											command,
											nullptr,
											nullptr,
											FALSE,
											CREATE_NO_WINDOW | CREATE_SUSPENDED |
												(o.progressive && !o.foreground ? BELOW_NORMAL_PRIORITY_CLASS : 0),
											nullptr,
											o.resources,
											&startup,
											&process_info))
		return Result::LaunchFailed;
	Handle process;
	process.h = process_info.hProcess;
	Handle thread;
	thread.h = process_info.hThread;
	if (!AssignProcessToJobObject(job.h, process.h))
	{
		TerminateProcess(process.h, 1);
		WaitForSingleObject(process.h, 5000);
		return Result::LaunchFailed;
	}
	if (ResumeThread(thread.h) == static_cast<DWORD>(-1))
		return Result::LaunchFailed;
	ULONGLONG deadline = GetTickCount64() + o.timeout_ms;
	Handle pipe;
	struct Cleanup
	{
		Handle& pipe;
		Handle& process;
		Handle& job;
		const Options& options;
		bool started = false;
		bool finished = false;
		~Cleanup()
		{
			if (finished)
				return;
			if (pipe.h && pipe.h != INVALID_HANDLE_VALUE)
			{
				if (started)
				{
					Options graceful = options;
					graceful.cancelled = nullptr;
					unsigned char cancel[8];
					Put64(cancel, options.revision);
					Send(pipe.h, 7, 3, cancel, 8, graceful, GetTickCount64() + 200);
				}
				CloseHandle(pipe.h);
				pipe.h = nullptr;
			}
			if (WaitForSingleObject(process.h, 2000) != WAIT_OBJECT_0)
			{
				TerminateJobObject(job.h, 1);
				WaitForSingleObject(process.h, 5000);
			}
		}
	} cleanup{ pipe, process, job, o };
	while (GetTickCount64() < deadline && !Cancel(o))
	{
		pipe.h = CreateFileW(
			pipe_name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
		if (pipe.h != INVALID_HANDLE_VALUE)
			break;
		if (WaitForSingleObject(process.h, 0) == WAIT_OBJECT_0)
			return Result::LaunchFailed;
		Sleep(5);
	}
	if (pipe.h == INVALID_HANDLE_VALUE || !pipe.h)
		return Cancel(o) ? Result::Cancelled : Result::Timeout;
	unsigned char handshake[8] = { 1, 0, 1, 0, 7, 0, 0, 0 };
	unsigned char header[24]{}, response[2048]{};
	bool received_packet = false;
	auto Receive = [&](unsigned expected, unsigned request, unsigned& size) -> bool
	{
		received_packet = false;
		if (!Transfer(pipe.h, header, 24, false, o, deadline))
			return false;
		size = Get32(header + 8);
		if (header[0] != 'C' || header[1] != 'C' || header[2] != 'Y' || header[3] != '1' || header[4] != 1 ||
				header[5] || header[7] || Get64(header + 12) != 1 || Get32(header + 20) != request ||
				size > sizeof(response))
			return false;
		if (!Transfer(pipe.h, response, size, false, o, deadline))
			return false;
		received_packet = true;
		deadline=GetTickCount64()+o.timeout_ms;
		if (header[6] == 10 && size >= 8 && Get32(response + 4) == size - 8 && o.error)
			o.error(o.context, unsigned(response[0]) | (unsigned(response[1]) << 8),
				reinterpret_cast<const char *>(response + 8), size - 8);
		return header[6] == expected;
	};
	unsigned size = 0;
	// Persistent IPR can change snapshot schema between revisions. Negotiate all current schemas.
	if (persistent || o.final_scene)
		Put32(handshake + 4, 2047u | (o.incremental ? delta::kFeature | delta::kFeatureUv | delta::material::kFeature | delta::kFeatureObjectProperties | delta::binding::kFeature | delta::binding::kNativeShadingFeature | delta::material::kImageFeature | delta::material::kContextFeature | delta::material::kChannelFeature | delta::material::kLayerFeature | delta::material::kPbrFeature | delta::kFeatureCamera | delta::kFeatureParticle : 0));
	if(o.final_scene&&!persistent)Put32(handshake+4,Get32(handshake+4)&~1024u);
	if (o.progressive)
		handshake[4] |= 8;
	const bool multi_light = o.payload_size >= 28 && Get32(o.payload + 24) == 2;
	if (multi_light)
		handshake[4] |= 16;
	const bool render_tags = o.payload_size >= 28 && Get32(o.payload + 24) == 3;
	if (render_tags)
		handshake[4] |= 32;
	const bool shading = o.payload_size >= 28 && Get32(o.payload + 24) == 4;
	if (shading)
		handshake[4] |= 64;
	const bool principled = o.payload_size >= 28 && (Get32(o.payload + 24) == 5 || Get32(o.payload + 24) == 6);
	if (principled)
		handshake[4] |= 128;
	const bool area_light = o.payload_size >= 28 && Get32(o.payload + 24) == 6;
	if (area_light)
		Put32(handshake + 4, Get32(handshake + 4) | 512u);
	// Negotiate before sending the descriptor: an old worker must refuse cleanly.
	const bool mapped_scene =
		o.payload_size > scene_limits::kInlinePayloadBytes ||
		(!o.incremental && o.payload_size >= 180 && (Get32(o.payload + 172) > 1000000 || Get32(o.payload + 176) > 1000000));
	if (mapped_scene)
		Put32(handshake + 4, Get32(handshake + 4) | scene_limits::kFeatureMappedScene);
	Put32(handshake + 4, Get32(handshake + 4) | o.required_features | (o.final_scene?render::kFinalFeature:0));
	Put32(handshake + 4, Get32(handshake + 4) | identity::kFeature | (o.diagnostic ? diagnostic::kFeature : 0));
	if (!Send(pipe.h, 1, 1, handshake, 8, o, deadline) || !Receive(2, 1, size) || size != 8 ||
			response[0] != 1 || response[1] || response[2] != 1 || response[3] || (Get32(response + 4) & 4) == 0)
		return Cancel(o) ? Result::Cancelled
										 : (GetTickCount64() >= deadline ? Result::Timeout : Result::ProtocolFailed);
	const unsigned agreed = Get32(response + 4);
 if(o.payload_size>=24&&!(agreed&(Get32(o.payload+20)==1?2u:1u))){const char text[]="Requested render device is unavailable in this worker; select an available backend explicitly.";if(o.error)o.error(o.context,6,text,unsigned(sizeof(text)-1));return Result::UnsupportedFeature;}
 if((agreed&o.required_features)!=o.required_features || (o.final_scene&&!(agreed&render::kFinalFeature)))
 {const char text[]="Worker lacks required Render Settings / final scene / region capability. Update plugin and worker together.";if(o.error)o.error(o.context,5,text,unsigned(sizeof(text)-1));return Result::UnsupportedFeature;}
 bool lightDesc=false, pause_capability=false,curveDesc=false,volumeDesc=false;
 unsigned materialNodes=0; // MaterialNodes=<level>; 2 adds Gradient Texture and Bump displacement.
 if (agreed & identity::kFeature)
 {
  if (!Receive(identity::kMessage,1,size) || !size || size>=sizeof(response) || response[size-1]!=0) return Result::ProtocolFailed;
  lightDesc=delta::lighting::HasCapability(reinterpret_cast<const char*>(response),size-1);
  curveDesc=delta::curves::HasCapability(reinterpret_cast<const char*>(response),size-1);
  volumeDesc=delta::volumes::HasCapability(reinterpret_cast<const char*>(response),size-1);
  materialNodes=delta::material::NodesCapability(reinterpret_cast<const char*>(response),size-1);
  pause_capability=preview_control::HasCapability(reinterpret_cast<const char*>(response),size-1);
  if (o.identity) o.identity(o.context,o.executable,reinterpret_cast<const char*>(response),size-1,agreed);
 }
 else if (o.identity) o.identity(o.context,o.executable,"unknown",7,agreed);
 if(o.diagnostic && !(agreed & diagnostic::kFeature))
 {const char message[]="Worker lacks diagnostic capability. Update plugin and worker together.";if(o.error)o.error(o.context,5,message,unsigned(sizeof(message)-1));return Result::UnsupportedFeature;}
 if (multi_light && (agreed & 16) == 0)
		return Result::UnsupportedFeature;
	if (render_tags && (agreed & 32) == 0)
		return Result::UnsupportedFeature;
	if (shading && (agreed & 64) == 0)
		return Result::UnsupportedFeature;
	if (principled && (agreed & 128) == 0)
		return Result::UnsupportedFeature;
	if (area_light && (agreed & 512u) == 0)
		return Result::UnsupportedFeature;
	if (mapped_scene && (agreed & scene_limits::kFeatureMappedScene) == 0)
		return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::kFeature) == 0)
		return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::kFeatureUv) == 0)
		return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::material::kFeature) == 0)
		return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::kFeatureObjectProperties) == 0)
		return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::binding::kFeature) == 0)
		return Result::UnsupportedFeature;
    if (o.incremental && !(agreed & delta::binding::kNativeShadingFeature))
    { const char message[]="Worker lacks Flat / scene-linear RGB support. Update plugin and worker together.";
      if(o.error)o.error(o.context,5,message,unsigned(sizeof(message)-1));return Result::UnsupportedFeature; }
	if (o.incremental && (agreed & delta::material::kImageFeature) == 0)
		return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::material::kContextFeature) == 0)
		return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::material::kChannelFeature) == 0)
		return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::material::kLayerFeature) == 0)
		return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::material::kPbrFeature)==0)
 { const char message[]="Worker lacks MaterialDesc v6 / extended PBR capability. Update plugin and worker together.";if(o.error)o.error(o.context,5,message,unsigned(sizeof(message)-1));return Result::UnsupportedFeature; }
	if(o.incremental && !(agreed&delta::kFeatureCamera)) {const char message[]="Worker lacks extended Perspective camera capability. Update plugin and worker together.";if(o.error)o.error(o.context,5,message,unsigned(sizeof(message)-1));return Result::UnsupportedFeature;}
	const bool streaming = o.progressive && (agreed & 8) != 0;
	if (persistent && (agreed & 2047u) != 2047u)
		return Result::UnsupportedFeature;
	const bool pause_control=persistent && o.incremental && pause_capability && o.pause_request && o.pause_applied;
	unsigned long long control_epoch=0, control_sequence=0, control_acked=0, control_request=0;
	bool control_wanted=false, control_effective=false;
	ULONGLONG control_deadline=0;
	Result control_error=Result::Ok;
	auto ServiceControls = [&]() -> bool
	{
		if(Cancel(o)){control_error=Result::Cancelled;return false;}
		const auto request=o.pause_request?o.pause_request(o.context):0ull;
		const bool wanted=(request&1)!=0;
		if(!pause_control)
		{
			if(request)
			{
				const char text[]="Worker/route lacks PreviewControl=1; Pause is unavailable. Update plugin and worker together.";
				if(o.error)o.error(o.context,5,text,unsigned(sizeof(text)-1));
				control_error=Result::UnsupportedFeature;return false;
			}
			return true;
		}
		const auto now=GetTickCount64();
		const auto epoch=o.payload_size>=delta::kHeader?Get64(o.payload+32):0;
		if(!epoch){control_error=Result::ProtocolFailed;return false;}
		if(control_epoch!=epoch || control_request!=request)
		{
			if(control_sequence==preview_control::kMaxSequence){control_error=Result::ProtocolFailed;return false;}
			control_epoch=epoch;control_wanted=wanted;control_request=request;++control_sequence;
			control_deadline=now+o.timeout_ms;
			deadline=control_deadline; // Resume/command ACK gets its own bounded wait.
			unsigned char packet[preview_control::kBytes];
			preview_control::Encode(packet,epoch,control_sequence,wanted);
			if(!Send(pipe.h,preview_control::kRequest,3,packet,sizeof(packet),o,deadline))
			{control_error=Cancel(o)?Result::Cancelled:(GetTickCount64()>=deadline?Result::Timeout:Result::TransportFailed);return false;}
		}
		if(control_acked!=control_sequence && now>=control_deadline)
		{
			const char text[]="PreviewControl ACK timed out; pause/resume was not confirmed. Reload Scene is required.";
			if(o.error)o.error(o.context,7,text,unsigned(sizeof(text)-1));
			control_error=Result::Timeout;return false;
		}
		// Confirmed pause may last indefinitely; a missing command ACK may not.
		if(control_wanted && control_acked==control_sequence)deadline=now+o.timeout_ms;
		return true;
	};
	auto PauseHeld = [&]() -> bool
	{
		return pause_control && ((o.pause_request(o.context)&1) || o.pause_request(o.context)!=control_request ||
			control_acked!=control_sequence || control_effective);
	};
	auto ControlReply = [&](unsigned bytes) -> bool
	{
		if(!pause_control || !preview_control::Valid(response,bytes))return false;
		const auto epoch=Get64(response),reply_sequence=Get64(response+8);
		if(epoch!=control_epoch)return true; // Retired epoch cannot alter current UI.
		if(reply_sequence>control_sequence)return false;
		if(reply_sequence<control_sequence)return true; // A newer click supersedes this ACK.
		const bool paused=Get32(response+16)!=0;
		if(paused!=control_wanted)return false;
		if(reply_sequence!=control_acked)
		{
			control_acked=reply_sequence;control_effective=paused;
			o.pause_applied(o.context,control_request);
		}
		return true;
	};
	// Side packets can race a final FrameReady. Drain them both while rendering
	// and while idle, before asking the mailbox for the next revision.
	auto SidePacket = [&](unsigned bytes) -> int
	{
		if(header[6]==preview_control::kApplied)return ControlReply(bytes)?1:-1;
		if(header[6]==diagnostic::kMessage)
		{
			if(!(agreed&diagnostic::kFeature) || !diagnostic::Valid(response,bytes) || !o.diagnostic)return -1;
			if(Get64(response+32)==o.revision)o.diagnostic(o.context,response,bytes);
			return 1;
		}
		if(o.incremental && header[6]==delta::kValidated)
		{
			if(bytes<32 || bytes>1056 || Get64(response+16)!=o.revision || Get32(response+24)>1 ||
				Get32(response+28)!=bytes-32 || !o.validated ||
				!o.validated(o.context,Get64(response),Get64(response+8),Get64(response+16),Get32(response+24)!=0,
					reinterpret_cast<const char*>(response+32),bytes-32))return -1;
			return 1;
		}
		if(o.incremental && header[6]==delta::kApplied)
		{
			if(bytes!=24 || Get64(response+16)!=o.revision || !o.applied ||
				!o.applied(o.context,Get64(response),Get64(response+8),Get64(response+16)))return -1;
			return 1;
		}
		return 0;
	};
	unsigned long long previous_sequence = 0;
	for (;;) // Many revisions, one process/device connection. Offline callers still render once.
	{
        if(o.incremental && delta::RequiresCurves(o.payload,o.payload_size) && !curveDesc) {
            const char message[]="Worker lacks CurveDesc=2. Update plugin and worker together for native curves.";
            if(o.error)o.error(o.context,5,message,unsigned(sizeof(message)-1));return Result::UnsupportedFeature;
        }
        if(o.incremental && delta::RequiresVolumes(o.payload,o.payload_size) && !volumeDesc) {
            const char message[]="Worker lacks VolumeDesc=1 (Cycles built without OpenVDB/NanoVDB). Update plugin and worker together for volume grids.";
            if(o.error)o.error(o.context,5,message,unsigned(sizeof(message)-1));return Result::UnsupportedFeature;
        }
        if(o.incremental && delta::material::RequiredNodesLevel(o.payload,o.payload_size) > materialNodes)
        {
            const char message[]="Worker lacks the required MaterialNodes level (extended Principled/Ramp/closures/procedurals; level 2: Gradient Texture, Bump displacement). Update plugin and worker together.";
            if(o.error)o.error(o.context,5,message,unsigned(sizeof(message)-1));return Result::UnsupportedFeature;
        }

        if(o.incremental && delta::RequiresLightDesc(o.payload,o.payload_size) && !lightDesc)
        {
            const char message[]="Worker lacks LightDesc=1 (Spot/Sun/Dome/textures/IES). Update plugin and worker together.";
            if(o.error)o.error(o.context,5,message,unsigned(sizeof(message)-1));return Result::UnsupportedFeature;
        }
        if (o.incremental && delta::RequiresParticles(o.payload, o.payload_size) && !(agreed & delta::kFeatureParticle))
        {
            const char message[] = "Worker lacks ParticleSetDesc v1 capability. Update plugin and worker together.";
            if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message)-1));
            return Result::UnsupportedFeature;
        }
		deadline = GetTickCount64() + o.timeout_ms;
		// Sends one scene part: inline on the pipe, or through a Local\ mapping when large.
		// Write once; worker maps read-only. The caller keeps scene_mapping alive until the worker is done with it.
		auto SendPart = [&](const unsigned char *part_data, unsigned part_size, Handle& scene_mapping) -> Result
		{
			deadline = GetTickCount64() + o.timeout_ms;
			unsigned char descriptor[256]{};
			const unsigned char *start_data = part_data;
			unsigned start_size = part_size;
			const bool map_revision =
				part_size > scene_limits::kInlinePayloadBytes ||
				(!o.incremental && part_size >= 180 && (Get32(part_data + 172) > 1000000 || Get32(part_data + 176) > 1000000));
			if (map_revision)
			{
				char name[128];
				if (sprintf_s(name,
											"Local\\cinecycles-scene-%lu-%llu-%ld",
											GetCurrentProcessId(),
											GetTickCount64(),
											InterlockedIncrement(&sequence)) < 0)
					return Result::TransportFailed;
				const unsigned scene_size = part_size - 24;
				scene_mapping.h =
					CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, scene_size, name);
				if (!scene_mapping.h || GetLastError() == ERROR_ALREADY_EXISTS)
					return Result::TransportFailed;
				struct View
				{
					void *data;
					~View()
					{
						if (data)
							UnmapViewOfFile(data);
					}
				} view{ MapViewOfFile(scene_mapping.h, FILE_MAP_WRITE, 0, 0, scene_size) };
				if (!view.data)
					return Result::TransportFailed;
				for (unsigned offset = 0; offset < scene_size;)
				{
					if (Cancel(o))
						return Result::Cancelled;
					if (GetTickCount64() >= deadline)
						return Result::Timeout;
					const unsigned count =
						scene_size - offset < 4u * 1024u * 1024u ? scene_size - offset : 4u * 1024u * 1024u;
					CopyMemory(static_cast<unsigned char *>(view.data) + offset, part_data + 24 + offset, count);
					offset += count;
				}
				unsigned name_size = 0;
				while (name[name_size])
					++name_size;
				CopyMemory(descriptor, part_data, 24);
				Put32(descriptor + 24, scene_limits::kMappedSchema);
				Put32(descriptor + 28, scene_size);
				Put32(descriptor + 32, name_size);
				CopyMemory(descriptor + 36, name, name_size);
				start_data = descriptor;
				start_size = 36 + name_size;
			}
			if (o.transport_trace)
				o.transport_trace(o.context, 1, o.revision);
			if (!Send(pipe.h, o.message_type, 2, const_cast<unsigned char *>(start_data), start_size, o, deadline))
				return Cancel(o) ? Result::Cancelled
												 : (GetTickCount64() >= deadline ? Result::Timeout : Result::TransportFailed);
			return Result::Ok;
		};
		Handle scene_mapping;
		{
			const Result sent = SendPart(o.payload, o.payload_size, scene_mapping);
			if (sent != Result::Ok)
				return sent;
		}
		// Staged final scene (delta::kPartial): the worker only stores each part and acknowledges it;
		// it renders after the part without kPartial. Each part is acknowledged before the next is built
		// and before its mapping is released, so peak host memory is one part, not the whole scene.
		for (const unsigned char *part = o.payload; part && (Get32(part + 28) & delta::kPartial);)
		{
			unsigned ack_size = 0;
			if (!Receive(delta::kApplied, 2, ack_size))
			{
				if (Cancel(o))
					return Result::Cancelled;
				if (GetTickCount64() >= deadline)
					return Result::Timeout;
				return received_packet && header[6] == 10 ? Result::WorkerFailed : Result::ProtocolFailed;
			}
			if (ack_size != 24 || Get64(response + 16) != o.revision)
				return Result::ProtocolFailed;
			if (scene_mapping.h)
			{
				CloseHandle(scene_mapping.h);
				scene_mapping.h = nullptr;
			}
			const unsigned char *next_data = nullptr;
			unsigned next_size = 0;
			if (!o.chunk || !o.chunk(o.context, &next_data, &next_size) || !next_data || next_size < delta::kHeader ||
					Get64(next_data) != o.revision)
				return Result::ProtocolFailed;
			const Result sent = SendPart(next_data, next_size, scene_mapping);
			if (sent != Result::Ok)
				return sent;
			part = next_data;
		}
		if (o.transport_trace)
			o.transport_trace(o.context, 2, o.revision);
		cleanup.started = true;
		platform::Waiter pause; // Never notified: a precise short sleep.
		bool superseded = false;
		for (;;)
		{
			if(!ServiceControls())return control_error;
			if (persistent)
			{
				// Poll only the pipe on this background thread; never call host document APIs here.
				for (;;)
				{
					if (Cancel(o))
						return Result::Cancelled;
					if(!ServiceControls())return control_error;
					DWORD available = 0;
					if (!PeekNamedPipe(pipe.h, nullptr, 0, nullptr, &available, nullptr))
						return Result::TransportFailed;
					if (available)
						break;
					if (!superseded && !PauseHeld() && o.changed(o.context))
					{
						unsigned char cancel[8];
						Put64(cancel, o.revision);
						if (!Send(pipe.h, 6, 3, cancel, 8, o, deadline))
							return Result::TransportFailed;
						superseded = true;
					}
					if (GetTickCount64() >= deadline)
						return Result::Timeout;
					pause.Wait(1);
				}
			}
			if (!Receive(9, 2, size))
			{
				if(received_packet)
				{
					const int side=SidePacket(size);
					if(side>0)continue;
					if(side<0)return Result::ProtocolFailed;
				}
				if (Cancel(o))
					return Result::Cancelled;
				if (GetTickCount64() >= deadline)
					return Result::Timeout;
				if (persistent && superseded && received_packet && header[6] == 10 && size >= 8 && response[0] == 9 &&
						response[1] == 0 && response[2] == 0 && response[3] == 0 && Get32(response + 4) == size - 8)
					break; // Worker has joined the old revision; its scene may now be updated.
				return header[6] == 10 ? Result::WorkerFailed : Result::ProtocolFailed;
			}
			const bool aux_frame=size>=40&&Get32(response+28)==2;
			const bool depth_frame = size >= 40 && Get32(response + 28) == 3;
            // Format 3 = RGBA + the AOV planes of o.passes (aov catalog order): 16 + 4*channels bytes per pixel.
            const unsigned long long expected = static_cast<unsigned long long>(o.width) * o.height * (aux_frame ? 40 : (depth_frame ? 16ull + 4ull * (aov::Channels(o.passes) + o.extra_channels) : 16));
            if(aux_frame&&(!(agreed&render::kAuxFeature)||!o.auxiliary))return Result::ProtocolFailed;
			if (depth_frame && (!(agreed & render::kDepthFeature) || !o.depth || (!o.passes && !o.extra_channels))) return Result::ProtocolFailed;
			if (size < 54 || Get64(response) != o.revision || Get64(response + 8) != previous_sequence + 1 ||
					Get32(response + 16) != o.width || Get32(response + 20) != o.height ||
					Get32(response + 24) != o.width * 16 || Get32(response + 28) != (aux_frame ? 2u : (depth_frame ? 3u : 1u)) ||
					Get64(response + 32) != expected || Get32(response + 40) != 1)
				return Result::ProtocolFailed;
			const unsigned name_size = Get32(response + 44);
			if (name_size < 6 || name_size > 255 || size != 48 + name_size + (streaming ? 12 : 0) + (o.incremental ? 16 : 0))
				return Result::ProtocolFailed;
			const bool final = !streaming || Get32(response + 48 + name_size) == 1;
			unsigned samples = 0, total = 0;
			if (streaming)
			{
				samples = Get32(response + 52 + name_size);
				total = Get32(response + 56 + name_size);
				if (Get32(response + 48 + name_size) > 1 || total != Get32(o.payload + 16) || samples > total)
					return Result::ProtocolFailed;
			}
			char name[256];
			for (unsigned i = 0; i < name_size; ++i)
			{
				const unsigned char c = response[48 + i];
				if (c < 32 || c > 126)
					return Result::ProtocolFailed;
				name[i] = static_cast<char>(c);
			}
			name[name_size] = 0;
			if (name[0] != 'L' || name[1] != 'o' || name[2] != 'c' || name[3] != 'a' || name[4] != 'l' ||
					name[5] != '\\')
				return Result::ProtocolFailed;
			{
				Handle mapping;
				mapping.h = OpenFileMappingA(FILE_MAP_READ, FALSE, name);
				if (!mapping.h)
					return Result::FrameFailed;
				const void *pixels = MapViewOfFile(mapping.h, FILE_MAP_READ, 0, 0, static_cast<SIZE_T>(expected));
				if (!pixels)
					return Result::FrameFailed;
				if (streaming && o.revision_progress)
					o.revision_progress(o.context, samples, total, o.revision);
				else if (streaming && o.progress)
					o.progress(o.context, samples, total);
				bool depth_copied=true; // AOV planes first: the IPR attaches them to the RGBA frame it receives next.
				if (depth_frame && o.depth) {const auto *rgba = static_cast<const float *>(pixels);const auto count = static_cast<unsigned long long>(o.width) * o.height;depth_copied = o.depth(o.context, rgba + count * 4, o.width, o.height);}
				const bool copied =
					o.incremental && o.scene_frame
						? o.scene_frame(o.context, static_cast<const float *>(pixels), o.width, o.height,
							o.revision, Get64(response + 48 + name_size + (streaming ? 12 : 0)),
							Get64(response + 48 + name_size + (streaming ? 20 : 8)), Get64(response + 8))
						: o.revision_frame
						? o.revision_frame(o.context, static_cast<const float *>(pixels), o.width, o.height, o.revision)
						: o.frame(o.context, static_cast<const float *>(pixels), o.width, o.height);
                bool aux_copied=true;
                if(aux_frame&&o.auxiliary){const auto* rgba=static_cast<const float*>(pixels);const auto count=static_cast<unsigned long long>(o.width)*o.height;aux_copied=o.auxiliary(o.context,rgba+count*4,rgba+count*7,o.width,o.height);}
                UnmapViewOfFile(pixels);
                if(!aux_copied||!depth_copied)return Result::FrameFailed;
				if (!copied)
					return Cancel(o) ? Result::Cancelled : Result::FrameFailed;
			} // Client mapping/view are closed before acknowledgement permits worker reuse.
			previous_sequence = Get64(response + 8);
			if(final&&o.end_revision&&!o.end_revision(o.context))return Result::FrameFailed;
			if (final && !persistent)
				break;
			unsigned char ack[16];
			Put64(ack, o.revision);
			Put64(ack + 8, previous_sequence);
			if (!Send(pipe.h, 11, 3, ack, 16, o, deadline))
				return Cancel(o) ? Result::Cancelled : Result::TransportFailed;
			if (final)
				break;
		}
		if (!persistent)
			break;
		const unsigned long long old_revision = o.revision;
		for (;;)
		{
			if (Cancel(o))return Result::Cancelled;
			if(!ServiceControls())return control_error;
			if (WaitForSingleObject(process.h, 0) == WAIT_OBJECT_0)return Result::WorkerFailed;
			DWORD available=0;
			if(!PeekNamedPipe(pipe.h,nullptr,0,nullptr,&available,nullptr))return Result::TransportFailed;
			if(available)
			{
				// A finished frame does not suspend the command/diagnostic channel.
				deadline=GetTickCount64()+o.timeout_ms;
				(void)Receive(preview_control::kApplied,2,size);
				if(received_packet)
				{
					const int side=SidePacket(size);
					if(side>0)continue;
					if(side<0)return Result::ProtocolFailed;
				}
				if(Cancel(o))return Result::Cancelled;
				return received_packet && header[6]==10?Result::WorkerFailed:Result::ProtocolFailed;
			}
			if(!PauseHeld() && o.next(o.context,o))break;
			if(o.finished&&o.finished(o.context))return Result::Ok;
			// A signalled scene mailbox stays signalled while paused. Do not spin
			// on that event; still service Stop/pipe/control every bounded sleep.
			if(!PauseHeld() && o.wait_changes)o.wait_changes(o.context,5);
			else pause.Wait(5);
		}
		if (!o.payload || o.payload_size < 24 || o.payload_size > scene_limits::kMaxSnapshotBytes + 24u ||
				o.revision <= old_revision || Get64(o.payload) != o.revision || !o.width || !o.height ||
				static_cast<unsigned long long>(o.width) * o.height > 16777216)
			return Result::ProtocolFailed;
	}
	unsigned char stop[8];
	Put64(stop, o.revision);
	if (!Send(pipe.h, 7, 3, stop, 8, o, deadline))
		return Result::TransportFailed;
	// On every exit, the job object closes and reaps any stuck owned worker.
	const DWORD wait = WaitForSingleObject(process.h, 5000);
	DWORD exit_code = 1;
	if (wait != WAIT_OBJECT_0 || !GetExitCodeProcess(process.h, &exit_code) || exit_code)
		return Result::WorkerFailed;
	cleanup.finished = true;
	return Result::Ok;
}
}
