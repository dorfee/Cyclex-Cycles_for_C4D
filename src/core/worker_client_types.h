// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Existing callback/options boundary. No SDK or OS headers. Path arguments are
// the native OS path type: unchanged wchar_t (UTF-16) on Windows, UTF-8 char on POSIX.
namespace cinecycles::client
{
#if defined(_WIN32)
using PathChar = wchar_t;
#else
using PathChar = char;
#endif
using Cancelled = bool (*)(void *);
using Frame = bool (*)(void *, const float *, unsigned, unsigned);
using Progress = void (*)(void *, unsigned, unsigned);
using RevisionProgress = void (*)(void *, unsigned, unsigned, unsigned long long);
using TransportTrace = void (*)(void *, unsigned, unsigned long long);
struct Options;
// Called only on the transport thread. Returned payload stays alive until the next call.
using Next = bool (*)(void *, Options&);
using Changed = bool (*)(void *);
// Staged final scene: returns the next part after Options::payload (each non-last part has delta::kPartial set).
// The part stays valid until the next call. Transport thread only.
using Chunk = bool (*)(void *, const unsigned char **, unsigned *);
using RevisionFrame = bool (*)(void *, const float *, unsigned, unsigned, unsigned long long);
using Applied = bool (*)(void *, unsigned long long, unsigned long long, unsigned long long);
using SceneFrame = bool (*)(void *, const float *, unsigned, unsigned, unsigned long long, unsigned long long, unsigned long long, unsigned long long);
using Validated = bool (*)(void*, unsigned long long, unsigned long long, unsigned long long, bool, const char*,unsigned);
using WaitChanges = void (*)(void *, unsigned);
using Identity = void (*)(void *, const PathChar *, const char *, unsigned, unsigned);
using Error = void (*)(void *, unsigned, const char *, unsigned);
using AuxFrame=bool (*)(void*,const float*,const float*,unsigned,unsigned);
// AOV planes (format 3, kDepthFeature): the planes of Options::passes in aov catalog order,
// aov::catalog[i].channels floats per pixel each, top-down, worker units. Pointer = first plane.
using DepthFrame=bool (*)(void*,const float*,unsigned,unsigned);
using EndRevision=bool (*)(void*);
using Finished=bool (*)(void*);
using Diagnostic = void (*)(void *, const unsigned char *, unsigned);
using PauseRequest = unsigned long long (*)(void *);
using PauseApplied = void (*)(void *, unsigned long long);
struct Options
{
	const PathChar *executable;
	const PathChar *resources;
	const unsigned char *payload;
	unsigned payload_size;
	unsigned width, height;
	unsigned long long revision;
	unsigned timeout_ms = 120000;
	Cancelled cancelled = nullptr;
	Frame frame = nullptr;
	bool progressive = false;
	// Final render the user is waiting for: the worker keeps the normal process priority.
	// Without it a progressive worker (IPR, shader balls) runs below normal (Windows).
	bool foreground = false;
	Progress progress = nullptr;
	RevisionProgress revision_progress = nullptr;
	TransportTrace transport_trace = nullptr; // Optional diagnostic; transport thread only.
	void *context = nullptr;
	Next next = nullptr;
	Changed changed = nullptr;
	Chunk chunk = nullptr; // Only for final_scene LoadScene staged in several delta::kPartial parts.
	RevisionFrame revision_frame = nullptr;
	bool incremental = false;
	unsigned message_type = 3;
	unsigned required_features=0;
	bool final_scene=false;
	AuxFrame auxiliary=nullptr;
	DepthFrame depth=nullptr;
	unsigned long long passes=0; // AOV mask sent in render::Job; defines the format-3 frame size
	unsigned extra_channels=0; // Light Group / Puzzle Matte floats per pixel after the AOV planes (extra::Channels)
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
