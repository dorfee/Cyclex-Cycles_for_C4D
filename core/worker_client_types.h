// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Existing callback/options boundary. No SDK or OS headers. Path arguments remain
// the existing Windows wide API until the explicit UTF-8 path migration in B2.2.
namespace cinecycles::client
{
using Cancelled = bool (*)(void *);
using Frame = bool (*)(void *, const float *, unsigned, unsigned);
using Progress = void (*)(void *, unsigned, unsigned);
using RevisionProgress = void (*)(void *, unsigned, unsigned, unsigned long long);
using TransportTrace = void (*)(void *, unsigned, unsigned long long);
struct Options;
// Called only on the transport thread. Returned payload stays alive until the next call.
using Next = bool (*)(void *, Options&);
using Changed = bool (*)(void *);
using RevisionFrame = bool (*)(void *, const float *, unsigned, unsigned, unsigned long long);
using Applied = bool (*)(void *, unsigned long long, unsigned long long, unsigned long long);
using SceneFrame = bool (*)(void *, const float *, unsigned, unsigned, unsigned long long, unsigned long long, unsigned long long, unsigned long long);
using Validated = bool (*)(void*, unsigned long long, unsigned long long, unsigned long long, bool, const char*,unsigned);
using WaitChanges = void (*)(void *, unsigned);
using Identity = void (*)(void *, const wchar_t *, const char *, unsigned, unsigned);
using Error = void (*)(void *, unsigned, const char *, unsigned);
using AuxFrame=bool (*)(void*,const float*,const float*,unsigned,unsigned);
using EndRevision=bool (*)(void*);
using Finished=bool (*)(void*);
using Diagnostic = void (*)(void *, const unsigned char *, unsigned);
using PauseRequest = unsigned long long (*)(void *);
using PauseApplied = void (*)(void *, unsigned long long);
struct Options
{
	const wchar_t *executable;
	const wchar_t *resources;
	const unsigned char *payload;
	unsigned payload_size;
	unsigned width, height;
	unsigned long long revision;
	unsigned timeout_ms = 120000;
	Cancelled cancelled = nullptr;
	Frame frame = nullptr;
	bool progressive = false;
	Progress progress = nullptr;
	RevisionProgress revision_progress = nullptr;
	TransportTrace transport_trace = nullptr; // Optional diagnostic; transport thread only.
	void *context = nullptr;
	Next next = nullptr;
	Changed changed = nullptr;
	RevisionFrame revision_frame = nullptr;
	bool incremental = false;
	unsigned message_type = 3;
	unsigned required_features=0;
	bool final_scene=false;
	AuxFrame auxiliary=nullptr;
	EndRevision end_revision=nullptr;
	Finished finished=nullptr;
	Applied applied = nullptr;
	Validated validated = nullptr;
	SceneFrame scene_frame = nullptr;
	WaitChanges wait_changes = nullptr;
	Error error = nullptr;
	Identity identity = nullptr;
	Diagnostic diagnostic = nullptr;
	PauseRequest pause_request = nullptr; // Atomic UI generation<<1 | desired flag.
	PauseApplied pause_applied = nullptr; // Latest command ACK; not a GPU drain barrier.
};
enum class Result
{
	Ok,
	Cancelled,
	LaunchFailed,
	TransportFailed,
	ProtocolFailed,
	WorkerFailed,
	FrameFailed,
	Timeout,
	UnsupportedFeature
};
}
