// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Platform-independent client protocol loop: HELLO/capabilities, revisions,
// mapped scene upload, progressive frames, FrameAck, PreviewControl and side
// packets. Transcribed from core/platform/windows/worker_client.h Run() without
// changing message numbers, checks, ordering or error results (B2.2).
// Only the byte channel, mappings and child process come from a Transport:
//   bool Send(unsigned type,unsigned request,const void*,unsigned,const Options&,uint64_t deadline)
//   bool Read(void*,unsigned,const Options&,uint64_t deadline)
//   int  Available()                 // <0 transport error, 0 nothing pending, >0 readable
//   bool Exited()                    // owned worker has exited (no blocking)
//   void Started()                   // first revision sent: cleanup sends graceful Stop
//   Result UploadScene(const unsigned char*,unsigned,const Options&,uint64_t deadline,char (&name)[128],unsigned& size)
//   void ReleaseScene()              // end of the revision that referenced the upload
//   bool AcceptFrameName(const char*) // worker-published mapping belongs to this session
//   const void* OpenFrame(const char*,unsigned long long bytes); void CloseFrame()
//   bool FinishStop()                // after Stop: bounded wait, exit code 0
//   void Finished()                  // successful completion, no cleanup kill
// Windows still uses its original Run(); switching it here needs a Windows regression run.
#include "../shared/scene_limits.h"
#include "../shared/build_identity.h"
#include "../shared/worker_diagnostics.h"
#include "../shared/preview_control.h"
#include "../shared/scene_delta_wire.h"
#include "../shared/material_graph_wire.h"
#include "../shared/material_binding_wire.h"
#include "../shared/render_settings.h"
#include "../shared/gpu_backend.h"
#include "platform/primitives.h"
#include "worker_client_types.h"

namespace cinecycles::client
{
inline void Put32(unsigned char *p, unsigned v) {for (unsigned i = 0; i < 4; ++i) p[i] = static_cast<unsigned char>(v >> (i * 8));}
inline void Put64(unsigned char *p, unsigned long long v) {for (unsigned i = 0; i < 8; ++i) p[i] = static_cast<unsigned char>(v >> (i * 8));}
inline unsigned Get32(const unsigned char *p) {unsigned v = 0;for (unsigned i = 0; i < 4; ++i) v |= static_cast<unsigned>(p[i]) << (i * 8);return v;}
inline unsigned long long Get64(const unsigned char *p) {return Get32(p) | (static_cast<unsigned long long>(Get32(p + 4)) << 32);}
inline bool Cancel(const Options& o) {return o.cancelled && o.cancelled(o.context);}
inline bool ValidOptions(const Options& o)
{
	return o.executable && o.resources && o.payload && o.payload_size >= 24 &&
		o.payload_size <= scene_limits::kMaxSnapshotBytes + 24u && o.width && o.height &&
		static_cast<unsigned long long>(o.width) * o.height <= 16777216 && (o.frame || o.revision_frame || o.scene_frame);
}

template <class Transport>
Result RunProtocol(const Options& initial, Transport& t)
{
	namespace pl = ::cinecycles::platform;
	Options o = initial;
	const bool persistent = o.next && o.changed && o.progressive;
	uint64_t deadline = pl::NowMilliseconds() + o.timeout_ms;
	unsigned char handshake[8] = { 1, 0, 1, 0, 7, 0, 0, 0 };
	unsigned char header[24]{}, response[2048]{};
	bool received_packet = false;
	auto Receive = [&](unsigned expected, unsigned request, unsigned& size) -> bool
	{
		received_packet = false;
		if (!t.Read(header, 24, o, deadline))
			return false;
		size = Get32(header + 8);
		if (header[0] != 'C' || header[1] != 'C' || header[2] != 'Y' || header[3] != '1' || header[4] != 1 ||
				header[5] || header[7] || Get64(header + 12) != 1 || Get32(header + 20) != request ||
				size > sizeof(response))
			return false;
		if (!t.Read(response, size, o, deadline))
			return false;
		received_packet = true;
		deadline = pl::NowMilliseconds() + o.timeout_ms;
		if (header[6] == 10 && size >= 8 && Get32(response + 4) == size - 8 && o.error)
			o.error(o.context, unsigned(response[0]) | (unsigned(response[1]) << 8),
				reinterpret_cast<const char *>(response + 8), size - 8);
		return header[6] == expected;
	};
	unsigned size = 0;
	if (persistent || o.final_scene)
		Put32(handshake + 4, 2047u | (o.incremental ? delta::kFeature | delta::kFeatureUv | delta::material::kFeature | delta::kFeatureObjectProperties | delta::binding::kFeature | delta::binding::kNativeShadingFeature | delta::material::kImageFeature | delta::material::kContextFeature | delta::material::kChannelFeature | delta::material::kLayerFeature | delta::material::kPbrFeature | delta::kFeatureCamera | delta::kFeatureParticle : 0));
	if (o.final_scene && !persistent) Put32(handshake + 4, Get32(handshake + 4) & ~1024u);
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
	const bool mapped_scene =
		o.payload_size > scene_limits::kInlinePayloadBytes ||
		(!o.incremental && o.payload_size >= 180 && (Get32(o.payload + 172) > 1000000 || Get32(o.payload + 176) > 1000000));
	if (mapped_scene)
		Put32(handshake + 4, Get32(handshake + 4) | scene_limits::kFeatureMappedScene);
	Put32(handshake + 4, Get32(handshake + 4) | o.required_features | (o.final_scene ? render::kFinalFeature : 0));
	Put32(handshake + 4, Get32(handshake + 4) | identity::kFeature | (o.diagnostic ? diagnostic::kFeature : 0));
	if (!t.Send(1, 1, handshake, 8, o, deadline) || !Receive(2, 1, size) || size != 8 ||
			response[0] != 1 || response[1] || response[2] != 1 || response[3] || (Get32(response + 4) & 4) == 0)
		return Cancel(o) ? Result::Cancelled
										 : (pl::NowMilliseconds() >= deadline ? Result::Timeout : Result::ProtocolFailed);
	const unsigned agreed = Get32(response + 4);
	const unsigned requested_device = o.payload_size >= 24 ? Get32(o.payload + 20) : backend::kCpu;
	// Metal has no mask bit; it is validated against BuildInfo below.
	if (o.payload_size >= 24 && requested_device != backend::kMetal && !(agreed & (requested_device == 1 ? 2u : 1u)))
	{const char text[] = "Requested render device is unavailable in this worker; select an available backend explicitly.";if (o.error) o.error(o.context, 6, text, unsigned(sizeof(text) - 1));return Result::UnsupportedFeature;}
	if ((agreed & o.required_features) != o.required_features || (o.final_scene && !(agreed & render::kFinalFeature)))
	{const char text[] = "Worker lacks required Render Settings / final scene / region capability. Update plugin and worker together.";if (o.error) o.error(o.context, 5, text, unsigned(sizeof(text) - 1));return Result::UnsupportedFeature;}
	bool lightDesc = false, pause_capability = false, curveDesc = false, volumeDesc = false, metal_backend = false;
	unsigned materialNodes = 0;
	if (agreed & identity::kFeature)
	{
		if (!Receive(identity::kMessage, 1, size) || !size || size >= sizeof(response) || response[size - 1] != 0) return Result::ProtocolFailed;
		lightDesc = delta::lighting::HasCapability(reinterpret_cast<const char *>(response), size - 1);
		curveDesc = delta::curves::HasCapability(reinterpret_cast<const char *>(response), size - 1);
		volumeDesc = delta::volumes::HasCapability(reinterpret_cast<const char *>(response), size - 1);
		materialNodes = delta::material::NodesCapability(reinterpret_cast<const char *>(response), size - 1);
		pause_capability = preview_control::HasCapability(reinterpret_cast<const char *>(response), size - 1);
		metal_backend = backend::HasToken(reinterpret_cast<const char *>(response), size - 1, backend::kMetalToken);
		if (o.identity) o.identity(o.context, o.executable, reinterpret_cast<const char *>(response), size - 1, agreed);
	}
	else if (o.identity) o.identity(o.context, o.executable, "unknown", 7, agreed);
	if (requested_device == backend::kMetal && !metal_backend)
	{const char text[] = "Requested render device is unavailable in this worker; select an available backend explicitly.";if (o.error) o.error(o.context, 6, text, unsigned(sizeof(text) - 1));return Result::UnsupportedFeature;}
	if (o.diagnostic && !(agreed & diagnostic::kFeature))
	{const char message[] = "Worker lacks diagnostic capability. Update plugin and worker together.";if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message) - 1));return Result::UnsupportedFeature;}
	if (multi_light && (agreed & 16) == 0) return Result::UnsupportedFeature;
	if (render_tags && (agreed & 32) == 0) return Result::UnsupportedFeature;
	if (shading && (agreed & 64) == 0) return Result::UnsupportedFeature;
	if (principled && (agreed & 128) == 0) return Result::UnsupportedFeature;
	if (area_light && (agreed & 512u) == 0) return Result::UnsupportedFeature;
	if (mapped_scene && (agreed & scene_limits::kFeatureMappedScene) == 0) return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::kFeature) == 0) return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::kFeatureUv) == 0) return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::material::kFeature) == 0) return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::kFeatureObjectProperties) == 0) return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::binding::kFeature) == 0) return Result::UnsupportedFeature;
	if (o.incremental && !(agreed & delta::binding::kNativeShadingFeature))
	{const char message[] = "Worker lacks Flat / scene-linear RGB support. Update plugin and worker together.";if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message) - 1));return Result::UnsupportedFeature;}
	if (o.incremental && (agreed & delta::material::kImageFeature) == 0) return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::material::kContextFeature) == 0) return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::material::kChannelFeature) == 0) return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::material::kLayerFeature) == 0) return Result::UnsupportedFeature;
	if (o.incremental && (agreed & delta::material::kPbrFeature) == 0)
	{const char message[] = "Worker lacks MaterialDesc v6 / extended PBR capability. Update plugin and worker together.";if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message) - 1));return Result::UnsupportedFeature;}
	if (o.incremental && !(agreed & delta::kFeatureCamera))
	{const char message[] = "Worker lacks extended Perspective camera capability. Update plugin and worker together.";if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message) - 1));return Result::UnsupportedFeature;}
	const bool streaming = o.progressive && (agreed & 8) != 0;
	// Bits 0/1 announce device availability (CPU / OptiX) and are validated above for
	// the requested device. A CPU-only or Metal worker legitimately lacks OptiX, so the
	// persistent-IPR requirement covers the remaining legacy bits only. (Windows' own
	// Run() keeps its original 2047 check; its workers always build OptiX.)
	constexpr unsigned kPersistentBits = 2047u & ~3u;
	if (persistent && (agreed & kPersistentBits) != kPersistentBits)
	{const char text[] = "Worker lacks persistent IPR capabilities. Update plugin and worker together.";if (o.error) o.error(o.context, 5, text, unsigned(sizeof(text) - 1));return Result::UnsupportedFeature;}
	const bool pause_control = persistent && o.incremental && pause_capability && o.pause_request && o.pause_applied;
	unsigned long long control_epoch = 0, control_sequence = 0, control_acked = 0, control_request = 0;
	bool control_wanted = false, control_effective = false;
	uint64_t control_deadline = 0;
	Result control_error = Result::Ok;
	auto ServiceControls = [&]() -> bool
	{
		if (Cancel(o)) {control_error = Result::Cancelled;return false;}
		const auto request = o.pause_request ? o.pause_request(o.context) : 0ull;
		const bool wanted = (request & 1) != 0;
		if (!pause_control)
		{
			if (request)
			{
				const char text[] = "Worker/route lacks PreviewControl=1; Pause is unavailable. Update plugin and worker together.";
				if (o.error) o.error(o.context, 5, text, unsigned(sizeof(text) - 1));
				control_error = Result::UnsupportedFeature;return false;
			}
			return true;
		}
		const auto now = pl::NowMilliseconds();
		const auto epoch = o.payload_size >= delta::kHeader ? Get64(o.payload + 32) : 0;
		if (!epoch) {control_error = Result::ProtocolFailed;return false;}
		if (control_epoch != epoch || control_request != request)
		{
			if (control_sequence == preview_control::kMaxSequence) {control_error = Result::ProtocolFailed;return false;}
			control_epoch = epoch;control_wanted = wanted;control_request = request;++control_sequence;
			control_deadline = now + o.timeout_ms;
			deadline = control_deadline;
			unsigned char packet[preview_control::kBytes];
			preview_control::Encode(packet, epoch, control_sequence, wanted);
			if (!t.Send(preview_control::kRequest, 3, packet, sizeof(packet), o, deadline))
			{control_error = Cancel(o) ? Result::Cancelled : (pl::NowMilliseconds() >= deadline ? Result::Timeout : Result::TransportFailed);return false;}
		}
		if (control_acked != control_sequence && now >= control_deadline)
		{
			const char text[] = "PreviewControl ACK timed out; pause/resume was not confirmed. Reload Scene is required.";
			if (o.error) o.error(o.context, 7, text, unsigned(sizeof(text) - 1));
			control_error = Result::Timeout;return false;
		}
		if (control_wanted && control_acked == control_sequence) deadline = now + o.timeout_ms;
		return true;
	};
	auto PauseHeld = [&]() -> bool
	{
		return pause_control && ((o.pause_request(o.context) & 1) || o.pause_request(o.context) != control_request ||
			control_acked != control_sequence || control_effective);
	};
	auto ControlReply = [&](unsigned bytes) -> bool
	{
		if (!pause_control || !preview_control::Valid(response, bytes)) return false;
		const auto epoch = Get64(response), sequence = Get64(response + 8);
		if (epoch != control_epoch) return true;
		if (sequence > control_sequence) return false;
		if (sequence < control_sequence) return true;
		const bool paused = Get32(response + 16) != 0;
		if (paused != control_wanted) return false;
		if (sequence != control_acked)
		{
			control_acked = sequence;control_effective = paused;
			o.pause_applied(o.context, control_request);
		}
		return true;
	};
	auto SidePacket = [&](unsigned bytes) -> int
	{
		if (header[6] == preview_control::kApplied) return ControlReply(bytes) ? 1 : -1;
		if (header[6] == diagnostic::kMessage)
		{
			if (!(agreed & diagnostic::kFeature) || !diagnostic::Valid(response, bytes) || !o.diagnostic) return -1;
			if (Get64(response + 32) == o.revision) o.diagnostic(o.context, response, bytes);
			return 1;
		}
		if (o.incremental && header[6] == delta::kValidated)
		{
			if (bytes < 32 || bytes > 1056 || Get64(response + 16) != o.revision || Get32(response + 24) > 1 ||
				Get32(response + 28) != bytes - 32 || !o.validated ||
				!o.validated(o.context, Get64(response), Get64(response + 8), Get64(response + 16), Get32(response + 24) != 0,
					reinterpret_cast<const char *>(response + 32), bytes - 32)) return -1;
			return 1;
		}
		if (o.incremental && header[6] == delta::kApplied)
		{
			if (bytes != 24 || Get64(response + 16) != o.revision || !o.applied ||
				!o.applied(o.context, Get64(response), Get64(response + 8), Get64(response + 16))) return -1;
			return 1;
		}
		return 0;
	};
	unsigned long long previous_sequence = 0;
	for (;;)
	{
		if (o.incremental && delta::RequiresCurves(o.payload, o.payload_size) && !curveDesc)
		{const char message[] = "Worker lacks CurveDesc=2. Update plugin and worker together for native curves.";if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message) - 1));return Result::UnsupportedFeature;}
		if (o.incremental && delta::RequiresVolumes(o.payload, o.payload_size) && !volumeDesc)
		{const char message[] = "Worker lacks VolumeDesc=1 (Cycles built without OpenVDB/NanoVDB). Update plugin and worker together for volume grids.";if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message) - 1));return Result::UnsupportedFeature;}
		if (o.incremental && delta::material::RequiredNodesLevel(o.payload, o.payload_size) > materialNodes)
		{const char message[] = "Worker lacks the required MaterialNodes level (extended Principled/Ramp/closures/procedurals; level 2: Gradient Texture, Bump displacement). Update plugin and worker together.";if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message) - 1));return Result::UnsupportedFeature;}
		if (o.incremental && delta::RequiresLightDesc(o.payload, o.payload_size) && !lightDesc)
		{const char message[] = "Worker lacks LightDesc=1 (Spot/Sun/Dome/textures/IES). Update plugin and worker together.";if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message) - 1));return Result::UnsupportedFeature;}
		if (o.incremental && delta::RequiresParticles(o.payload, o.payload_size) && !(agreed & delta::kFeatureParticle))
		{const char message[] = "Worker lacks ParticleSetDesc v1 capability. Update plugin and worker together.";if (o.error) o.error(o.context, 5, message, unsigned(sizeof(message) - 1));return Result::UnsupportedFeature;}
		deadline = pl::NowMilliseconds() + o.timeout_ms;
		unsigned char descriptor[256]{};
		const unsigned char *start_data = o.payload;
		unsigned start_size = o.payload_size;
		const bool map_revision =
			o.payload_size > scene_limits::kInlinePayloadBytes ||
			(!o.incremental && o.payload_size >= 180 && (Get32(o.payload + 172) > 1000000 || Get32(o.payload + 176) > 1000000));
		t.ReleaseScene(); // The previous revision's upload is no longer referenced.
		if (map_revision)
		{
			char name[128]{};
			unsigned name_size = 0;
			const Result uploaded = t.UploadScene(o.payload + 24, o.payload_size - 24, o, deadline, name, name_size);
			if (uploaded != Result::Ok)
				return uploaded;
			for (unsigned i = 0; i < 24; ++i) descriptor[i] = o.payload[i];
			Put32(descriptor + 24, scene_limits::kMappedSchema);
			Put32(descriptor + 28, o.payload_size - 24);
			Put32(descriptor + 32, name_size);
			for (unsigned i = 0; i < name_size; ++i) descriptor[36 + i] = static_cast<unsigned char>(name[i]);
			start_data = descriptor;
			start_size = 36 + name_size;
		}
		if (o.transport_trace)
			o.transport_trace(o.context, 1, o.revision);
		if (!t.Send(o.message_type, 2, start_data, start_size, o, deadline))
			return Cancel(o) ? Result::Cancelled
											 : (pl::NowMilliseconds() >= deadline ? Result::Timeout : Result::TransportFailed);
		if (o.transport_trace)
			o.transport_trace(o.context, 2, o.revision);
		t.Started();
		bool superseded = false;
		for (;;)
		{
			if (!ServiceControls()) return control_error;
			if (persistent)
			{
				for (;;)
				{
					if (Cancel(o))
						return Result::Cancelled;
					if (!ServiceControls()) return control_error;
					const int available = t.Available();
					if (available < 0)
						return Result::TransportFailed;
					if (available)
						break;
					if (!superseded && !PauseHeld() && o.changed(o.context))
					{
						unsigned char cancel[8];
						Put64(cancel, o.revision);
						if (!t.Send(6, 3, cancel, 8, o, deadline))
							return Result::TransportFailed;
						superseded = true;
					}
					if (pl::NowMilliseconds() >= deadline)
						return Result::Timeout;
					pl::SleepMilliseconds(5);
				}
			}
			if (!Receive(9, 2, size))
			{
				if (received_packet)
				{
					const int side = SidePacket(size);
					if (side > 0) continue;
					if (side < 0) return Result::ProtocolFailed;
				}
				if (Cancel(o))
					return Result::Cancelled;
				if (pl::NowMilliseconds() >= deadline)
					return Result::Timeout;
				if (persistent && superseded && received_packet && header[6] == 10 && size >= 8 && response[0] == 9 &&
						response[1] == 0 && response[2] == 0 && response[3] == 0 && Get32(response + 4) == size - 8)
					break;
				return header[6] == 10 ? Result::WorkerFailed : Result::ProtocolFailed;
			}
			const bool aux_frame = size >= 40 && Get32(response + 28) == 2;
			const bool depth_frame = size >= 40 && Get32(response + 28) == 3;
			const unsigned long long expected = static_cast<unsigned long long>(o.width) * o.height * (aux_frame ? 40 : (depth_frame ? 16ull + 4ull * (aov::Channels(o.passes) + o.extra_channels) : 16));
			if (aux_frame && (!(agreed & render::kAuxFeature) || !o.auxiliary)) return Result::ProtocolFailed;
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
			if (!t.AcceptFrameName(name))
				return Result::ProtocolFailed;
			{
				const void *pixels = t.OpenFrame(name, expected);
				if (!pixels)
					return Result::FrameFailed;
				if (streaming && o.revision_progress)
					o.revision_progress(o.context, samples, total, o.revision);
				else if (streaming && o.progress)
					o.progress(o.context, samples, total);
				bool depth_copied = true; // AOV planes first: the IPR attaches them to the RGBA frame it receives next.
				if (depth_frame && o.depth) {const auto *rgba = static_cast<const float *>(pixels);const auto count = static_cast<unsigned long long>(o.width) * o.height;depth_copied = o.depth(o.context, rgba + count * 4, o.width, o.height);}
				const bool copied =
					o.incremental && o.scene_frame
						? o.scene_frame(o.context, static_cast<const float *>(pixels), o.width, o.height,
							o.revision, Get64(response + 48 + name_size + (streaming ? 12 : 0)),
							Get64(response + 48 + name_size + (streaming ? 20 : 8)), Get64(response + 8))
						: o.revision_frame
						? o.revision_frame(o.context, static_cast<const float *>(pixels), o.width, o.height, o.revision)
						: o.frame(o.context, static_cast<const float *>(pixels), o.width, o.height);
				bool aux_copied = true;
				if (aux_frame && o.auxiliary) {const auto *rgba = static_cast<const float *>(pixels);const auto count = static_cast<unsigned long long>(o.width) * o.height;aux_copied = o.auxiliary(o.context, rgba + count * 4, rgba + count * 7, o.width, o.height);}
				t.CloseFrame();
				if (!aux_copied || !depth_copied) return Result::FrameFailed;
				if (!copied)
					return Cancel(o) ? Result::Cancelled : Result::FrameFailed;
			} // Client view is closed before acknowledgement permits worker reuse.
			previous_sequence = Get64(response + 8);
			if (final && o.end_revision && !o.end_revision(o.context)) return Result::FrameFailed;
			if (final && !persistent)
				break;
			unsigned char ack[16];
			Put64(ack, o.revision);
			Put64(ack + 8, previous_sequence);
			if (!t.Send(11, 3, ack, 16, o, deadline))
				return Cancel(o) ? Result::Cancelled : Result::TransportFailed;
			if (final)
				break;
		}
		if (!persistent)
			break;
		const unsigned long long old_revision = o.revision;
		for (;;)
		{
			if (Cancel(o)) return Result::Cancelled;
			if (!ServiceControls()) return control_error;
			if (t.Exited()) return Result::WorkerFailed;
			const int available = t.Available();
			if (available < 0) return Result::TransportFailed;
			if (available)
			{
				deadline = pl::NowMilliseconds() + o.timeout_ms;
				(void)Receive(preview_control::kApplied, 2, size);
				if (received_packet)
				{
					const int side = SidePacket(size);
					if (side > 0) continue;
					if (side < 0) return Result::ProtocolFailed;
				}
				if (Cancel(o)) return Result::Cancelled;
				return received_packet && header[6] == 10 ? Result::WorkerFailed : Result::ProtocolFailed;
			}
			if (!PauseHeld() && o.next(o.context, o)) break;
			if (o.finished && o.finished(o.context)) return Result::Ok;
			if (!PauseHeld() && o.wait_changes) o.wait_changes(o.context, 5);
			else pl::SleepMilliseconds(5);
		}
		if (!o.payload || o.payload_size < 24 || o.payload_size > scene_limits::kMaxSnapshotBytes + 24u ||
				o.revision <= old_revision || Get64(o.payload) != o.revision || !o.width || !o.height ||
				static_cast<unsigned long long>(o.width) * o.height > 16777216)
			return Result::ProtocolFailed;
	}
	unsigned char stop[8];
	Put64(stop, o.revision);
	if (!t.Send(7, 3, stop, 8, o, deadline))
		return Result::TransportFailed;
	if (!t.FinishStop())
		return Result::WorkerFailed;
	t.Finished();
	return Result::Ok;
}
}
