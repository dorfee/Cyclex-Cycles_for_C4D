// SPDX-License-Identifier: GPL-3.0-or-later
// UI patterns: Maxon asynctest.cpp, memstat.cpp and examples_ocio.cpp.
// Scene conversion: existing LuxC4D adaptation in scene_export.cpp.
// See licenses/PROVENANCE.md. No Qt or private Cinema window APIs.
#include "../../core/worker_client.h"
#include "../../core/worker_location.h"
#include "../../core/preview_foundation.h"
#include "maxon/utilities/undef_win_macros.h"
#include "c4d.h"
#include "c4d_shader.h"
#include "c4d_scenehookdata.h"
#include "ddoc.h"
#include "drendersettings.h"
#include "maxon/thread.h"
#include "maxon/gfx_image.h"
#include "maxon/gfx_image_colorprofile.h"
#include "maxon/gfx_image_colorspaces.h"
#include "maxon/gfx_image_pixelformats.h"
#include "plugin_ids.h"
#include "scene_bridge.h"
#include "scene_incremental.h"
#include "render_settings.h"
#include "build_version.h"
#include "feedback.h"
#include "../../shared/build_identity.h"
#include "../res/description/cc_future_ids.h"
#include "lux_parameter_access.h"

namespace cinecycles_legacy
{
using namespace cinecycles;
using namespace cinema;
namespace
{
constexpr Int32 kRender = 2000;
constexpr Int32 kStop = 2001;
constexpr Int32 kDevice = 2002;
constexpr Int32 kSamples = 2003;
constexpr Int32 kImage = 2005;
constexpr Int32 kStatus = 2006;
constexpr Int32 kWorker = 2007;
constexpr Int32 kBrowse = 2008;
constexpr Int32 kLive = 2009;
constexpr Int32 kScale = 2010;
constexpr Int32 kClay = 2011;
constexpr Int32 kReload = 2012, kSync = 2013, kCameraMode = 2014, kCameraSource = 2015;
constexpr Int32 kInteractiveEdge = 2016, kInteractiveSamples = 2017, kQualityInfo = 2018, kValidate = 2019;
constexpr Int32 kInputResolution = 2020;
constexpr Int32 kFeedback = 2021;
constexpr Int32 kTraceMaterialCapture = 70; // detail = descriptor captures, not sent revisions.
constexpr Int32 kTraceDeltaQueued = 40, kTraceApplied = 41, kTraceRegistry = 42, kTraceGeometryCapture = 43;

ULONGLONG
MonotonicUs()
{
	LARGE_INTEGER counter, frequency;
	QueryPerformanceCounter(&counter);
	QueryPerformanceFrequency(&frequency);
	return ULONGLONG(counter.QuadPart / frequency.QuadPart) * 1000000ull +
				 ULONGLONG(counter.QuadPart % frequency.QuadPart) * 1000000ull / ULONGLONG(frequency.QuadPart);
}

Bool
MouseHeld()
{
	return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 || (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0 ||
				 (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
}

// Diagnostic ring. No file/console output from C4D's drawing path.
constexpr Int32 kTraceViewDraw = 1, kTraceTimer = 2, kTracePanelDraw = 3, kTraceCoreMove = 4;
constexpr Int32 kTraceRedrawRequest = 5, kTraceQueue = 6, kTraceTransportNext = 7;
constexpr Int32 kTraceFrame = 8, kTraceProgress = 9;
constexpr Int32 kTraceIpcSendStart = 10, kTraceIpcSendDone = 11;
constexpr Int32 kTraceCameraObserved = 12, kTraceCaptureBegin = 13, kTraceSnapshotReady = 14;
constexpr Int32 kTraceBitmapCommit = 15, kTracePublishSliceBegin = 16, kTracePublishSliceEnd = 17;
constexpr Int32 kTraceFillUs = 44, kTraceColorUs = 45, kTraceBitmapUs = 46, kTracePrepared = 47;
constexpr Int32 kTraceCacheRebuild = 48, kTraceGeometryRetire = 49, kTraceGeometryWaiting = 50, kTraceTopology = 51;
constexpr Int32 kTraceCaptureError = 52;
constexpr Int32 kTraceDocumentSwitch = 53, kTraceStopRequested = 54, kTraceTransportDone = 55;
constexpr Int32 kTracePreparationDone = 56, kTraceCleanupDone = 57, kTraceControlsReady = 58;
constexpr Int32 kTraceEditorStopBegin = 59, kTraceEditorStopEnd = 60;
constexpr Int32 kTraceEvaluationBegin = 61, kTraceEvaluationEnd = 62;
constexpr Int32 kTraceSceneReadBarrier = 63, kTraceMotionPoll = 64;
enum class StopReason { None, User, Reload, DocumentChanged, Close, Failure };
constexpr Int32 kTraceObserve = 32, kTraceDesync = 33, kTraceEpoch = 34;
constexpr Int32 kTraceBudgetOverrun = 35, kTraceCoreChange = 36, kTraceBudgetSlice = 37;
const char *
TraceName(Int32 kind)
{
	switch (kind)
	{
		case kTracePrepared:
			return "display_frame_prepared";
		case kTraceFillUs:
			return "display_fill_us";
		case kTraceColorUs:
			return "display_color_us";
		case kTraceBitmapUs:
			return "display_bitmap_write_us";
		case kTraceViewDraw:
			return "view_draw";
		case kTraceTimer:
			return "dialog_timer";
		case kTracePanelDraw:
			return "panel_draw";
		case kTraceCoreMove:
			return "editor_move";
		case kTraceRedrawRequest:
			return "panel_redraw_request";
		case kTraceQueue:
			return "full_snapshot_queued";
		case kTraceTransportNext:
			return "transport_next";
		case kTraceFrame:
			return "host_frame_received";
		case kTraceProgress:
			return "host_progress";
		case kTraceIpcSendStart:
			return "start_render_send_begin";
		case kTraceIpcSendDone:
			return "start_render_send_end";
		case kTraceCameraObserved:
			return "camera_observed";
		case kTraceDocumentSwitch: return "document_switch";
		case kTraceStopRequested: return "stop_requested";
		case kTraceTransportDone: return "transport_finished";
		case kTracePreparationDone: return "preparation_finished";
		case kTraceCleanupDone: return "cleanup_finished";
		case kTraceControlsReady: return "controls_ready";
		case kTraceEditorStopBegin: return "editor_stop_begin";
		case kTraceEditorStopEnd: return "editor_stop_end";
		case kTraceEvaluationBegin: return "document_evaluation_begin";
		case kTraceEvaluationEnd: return "document_evaluation_end";
		case kTraceSceneReadBarrier: return "scene_read_barrier";
		case kTraceMotionPoll: return "motion_poll";
		case kTraceCaptureError:
			return "capture_error";
		case kTraceCaptureBegin:
			return "capture_begin";
		case kTraceSnapshotReady:
			return "snapshot_ready";
		case kTraceBitmapCommit:
			return "bitmap_commit";
		case kTracePublishSliceBegin:
			return "publish_slice_begin";
		case kTracePublishSliceEnd:
			return "publish_slice_end";
		case kTraceObserve:
			return "foundation_observe";
		case kTraceDesync:
			return "reload_required";
		case kTraceEpoch:
			return "local_epoch_begin";
		case kTraceBudgetOverrun:
			return "display_budget_overrun_us";
		case kTraceCoreChange:
			return "document_change_notification";
		case kTraceBudgetSlice:
			return "display_budget_charge_us";
		case kTraceDeltaQueued:
			return "delta_queued";
		case kTraceMaterialCapture:
			return "material_capture";
		case kTraceApplied:
			return "scene_applied_ack";
		case kTraceRegistry:
			return "registry_poll";
		case kTraceGeometryCapture:
			return "object_geometry_capture";
		case kTraceCacheRebuild:
			return "generator_result_rebuilt";
		case kTraceGeometryRetire:
			return "geometry_entities_retired";
		case kTraceGeometryWaiting:
			return "geometry_cache_pending";
		case kTraceTopology:
			return "object_topology_changed";
		default:
			return "unknown";
	}
}
struct TraceEntry
{
	ULONGLONG ms = 0, us = 0;
	UInt64 epoch = 0, budgetWindowUs = 0, budgetSpentUs = 0, sceneRevision = 0;
	UInt64 view = 0;
	UInt64 revision = 0;
	UInt64 cameraGeneration = 0, cameraFingerprint = 0, frameSequence = 0;
	DWORD thread = 0;
	Int32 kind = 0, mainThread = 0, selectedView = 0, detail = 0;
	Int32 winButtons = 0, sdkButtons = -1;
};
constexpr Int32 kTraceCapacity = 32768;
struct TraceRing
{
	SRWLOCK lock = SRWLOCK_INIT;
	TraceEntry entries[kTraceCapacity]{};
	UInt64 written = 0;
	volatile LONG enabled = 0;
	volatile LONG64 epoch = 0;
	volatile LONG64 sceneRevision = 0;
	volatile LONG64 dropped = 0;
};
TraceRing g_trace;

Int32
WinButtons()
{
	return ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0) |
				 ((GetAsyncKeyState(VK_MBUTTON) & 0x8000) ? 2 : 0) |
				 ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) ? 4 : 0);
}
Int32
SdkButtons()
{
	if (!GeIsMainThread())
		return -1;
	const Int32 channels[3] = { BFM_INPUT_MOUSELEFT, BFM_INPUT_MOUSEMIDDLE, BFM_INPUT_MOUSERIGHT };
	Int32 mask = 0;
	for (Int32 i = 0; i < 3; ++i)
	{
		BaseContainer state;
		if (!GetInputState(BFM_INPUT_MOUSE, channels[i] | BFM_INPUT_DONTDEQUEUE, state))
			return -1;
		if (state.GetInt32(BFM_INPUT_VALUE))
			mask |= 1 << i;
	}
	return mask;
}
void
Trace(Int32 kind,
			BaseDraw *view = nullptr,
			Int32 selected = 0,
			UInt64 revision = 0,
			Int32 detail = 0,
			UInt64 cameraGeneration = 0,
			UInt64 cameraFingerprint = 0,
			UInt64 frameSequence = 0,
			UInt64 epoch = 0,
			UInt64 budgetWindowUs = 0,
			UInt64 budgetSpentUs = 0,
			UInt64 sceneRevision = 0)
{
	if (InterlockedCompareExchange(&g_trace.enabled, 0, 0) == 0)
		return;
	TraceEntry entry;
	entry.ms = GetTickCount64();
	entry.us = MonotonicUs();
	entry.epoch = epoch ? epoch : UInt64(InterlockedCompareExchange64(&g_trace.epoch, 0, 0));
	entry.budgetWindowUs = budgetWindowUs;
	entry.budgetSpentUs = budgetSpentUs;
	entry.sceneRevision =
		sceneRevision ? sceneRevision : UInt64(InterlockedCompareExchange64(&g_trace.sceneRevision, 0, 0));
	entry.thread = GetCurrentThreadId();
	entry.kind = kind;
	entry.view = UInt64(reinterpret_cast<UINT_PTR>(view));
	entry.revision = revision;
	entry.cameraGeneration = cameraGeneration;
	entry.cameraFingerprint = cameraFingerprint;
	entry.frameSequence = frameSequence;
	entry.mainThread = GeIsMainThread() ? 1 : 0;
	entry.selectedView = selected;
	entry.detail = detail;
	entry.winButtons = WinButtons();
	if (entry.mainThread && kind == kTraceViewDraw)
		entry.sdkButtons = SdkButtons();
	if (!TryAcquireSRWLockExclusive(&g_trace.lock))
	{
		InterlockedIncrement64(&g_trace.dropped);
		return;
	}
	g_trace.entries[g_trace.written % kTraceCapacity] = entry;
	++g_trace.written;
	ReleaseSRWLockExclusive(&g_trace.lock);
}
// Main-thread-only diagnostic strings. Worker/Draw trace writers use only the
// numeric ring. Console/file output is deferred to Timer or explicit SaveTrace.
String g_captureErrors;
Int g_captureErrorsPrinted = 0;
Int32 g_captureErrorCount = 0;

void
TraceCaptureFailure(const String& reason)
{
	if (!GeIsMainThread())
		return;
	++g_captureErrorCount;
	Trace(kTraceCaptureError, nullptr, 0, 0, g_captureErrorCount);
	constexpr Int32 limit = 16000;
	if (g_captureErrors.GetLength() >= limit)
		return;
	String entry = String("\r\nerror=") + String::IntToString(g_captureErrorCount) +
		String(" epoch=") + String::IntToString(InterlockedCompareExchange64(&g_trace.epoch, 0, 0)) +
		String(" ms=") + String::IntToString(Int64(GetTickCount64())) +
		String(" us=") + String::IntToString(Int64(MonotonicUs())) + String("\r\n") + reason + String("\r\n");
	const Int available = limit - g_captureErrors.GetLength();
	if (entry.GetLength() > available)
		entry = entry.SubStr(0, available) + String("\r\n[diagnostic text truncated]\r\n");
	g_captureErrors += entry;
}

void
PrintCaptureFailures()
{
	if (!GeIsMainThreadAndNoDrawThread() || g_captureErrorsPrinted >= g_captureErrors.GetLength())
		return;
	GePrint(String("Cyclex capture diagnostic:") + g_captureErrors.SubStr(g_captureErrorsPrinted, g_captureErrors.GetLength() - g_captureErrorsPrinted));
	g_captureErrorsPrinted = g_captureErrors.GetLength();
}

void
SaveCaptureFailures(const wchar_t *csvPath)
{
	if (!GeIsMainThreadAndNoDrawThread() || g_captureErrors.IsEmpty())
		return;
	wchar_t path[MAX_PATH]{};
	if (wcscpy_s(path, csvPath) != 0)
		return;
	wchar_t *extension = wcsrchr(path, L'.');
	if (!extension || wcscpy_s(extension, MAX_PATH - size_t(extension - path), L".log") != 0)
		return;
	HANDLE file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
	{
		GePrint("Cyclex: could not save capture diagnostic sidecar; see Console."_s);
		return;
	}
	// A bounded UTF-32 string requires at most 4 bytes per code point in UTF-8.
	char text[65536]{};
	const Int32 bytes = g_captureErrors.GetCString(text, sizeof(text), STRINGENCODING::UTF8);
	DWORD written = 0;
	const Bool saved = bytes >= 0 && WriteFile(file, text, DWORD(bytes), &written, nullptr) && written == DWORD(bytes);
	CloseHandle(file);
	if (saved)
		GePrint(String("Cyclex capture diagnostic saved: ") + String(reinterpret_cast<const maxon::Utf16Char *>(path)));
	else
		GePrint("Cyclex: could not write capture diagnostic sidecar completely; see Console."_s);
}

void
SaveTrace()
{
	PrintCaptureFailures();
	if (InterlockedExchange(&g_trace.enabled, 0) == 0)
		return;
	wchar_t temp[MAX_PATH]{}, path[MAX_PATH]{};
	const DWORD length = GetTempPathW(MAX_PATH, temp);
	if (!length || length >= MAX_PATH ||
			swprintf_s(path, L"%sCinecycles-IPR-%lu-%llu.csv", temp, GetCurrentProcessId(), GetTickCount64()) < 0)
		return;
	HANDLE file =
		CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return;
	const char header[] = "ms,kind,thread,main,view,selected,win_buttons,sdk_buttons,revision,detail,"
												"camera_generation,camera_fingerprint,frame_sequence,kind_name,epoch,us,budget_"
												"window_us,budget_spent_us,scene_revision\r\n";
	DWORD count = 0;
	WriteFile(file, header, DWORD(sizeof(header) - 1), &count, nullptr);
	UInt64 cursor = 0, end = 0;
	AcquireSRWLockShared(&g_trace.lock);
	end = g_trace.written;
	cursor = end > kTraceCapacity ? end - kTraceCapacity : 0;
	ReleaseSRWLockShared(&g_trace.lock);
	for (; cursor < end; ++cursor)
	{
		TraceEntry entry;
		AcquireSRWLockShared(&g_trace.lock);
		entry = g_trace.entries[cursor % kTraceCapacity];
		ReleaseSRWLockShared(&g_trace.lock);
		char line[512]{};
		const int size =
			sprintf_s(line,
								"%llu,%d,%lu,%d,%llu,%d,%d,%d,%llu,%d,%llu,%llu,%llu,%s,%llu,%llu,%llu,%llu,%llu\r\n",
								entry.ms,
								entry.kind,
								entry.thread,
								entry.mainThread,
								entry.view,
								entry.selectedView,
								entry.winButtons,
								entry.sdkButtons,
								entry.revision,
								entry.detail,
								entry.cameraGeneration,
								entry.cameraFingerprint,
								entry.frameSequence,
								TraceName(entry.kind),
								entry.epoch,
								entry.us,
								entry.budgetWindowUs,
								entry.budgetSpentUs,
								entry.sceneRevision);
		if (size > 0)
			WriteFile(file, line, DWORD(size), &count, nullptr);
	}
	CloseHandle(file);
	SaveCaptureFailures(path);
	GePrint(String("Cyclex IPR trace saved: ") + String(reinterpret_cast<const maxon::Utf16Char *>(path)) +
					String("; dropped=") + String::IntToString(InterlockedCompareExchange64(&g_trace.dropped, 0, 0)));
}

// Main thread prepares/commits bitmaps. A draw thread may read the front bitmap.
// The front buffer is immutable until a short exclusive ownership exchange.
class PreviewArea final : public GeUserArea
{
public:
	AutoAlloc<BaseBitmap> bitmap;
	SRWLOCK bitmapLock = SRWLOCK_INIT;
	UInt64 bitmapRevision = 0, bitmapSequence = 0, bitmapEpoch = 0, bitmapSceneRevision = 0;
	Bool GetMinSize(Int32& w, Int32& h) override
	{
		w = 320;
		h = 200;
		return true;
	}
	void DrawMsg(Int32, Int32, Int32, Int32, const BaseContainer&) override
	{
		AcquireSRWLockShared(&bitmapLock);
		finally
		{
			ReleaseSRWLockShared(&bitmapLock);
		};
		Trace(kTracePanelDraw,
					nullptr,
					0,
					bitmapRevision,
					0,
					0,
					0,
					bitmapSequence,
					bitmapEpoch,
					0,
					0,
					bitmapSceneRevision);
		OffScreenOn();
		SetClippingRegion(0, 0, GetWidth(), GetHeight());
		DrawSetPen(Vector(0.025));
		DrawRectangle(0, 0, GetWidth(), GetHeight());
		if (!bitmap || bitmap->GetBw() <= 0 || bitmap->GetBh() <= 0)
			return;
		const Float scale = Min(Float(GetWidth()) / bitmap->GetBw(), Float(GetHeight()) / bitmap->GetBh());
		const Int32 w = Max(1, Int32(bitmap->GetBw() * scale));
		const Int32 h = Max(1, Int32(bitmap->GetBh() * scale));
		DrawBitmap(bitmap,
							 (GetWidth() - w) / 2,
							 (GetHeight() - h) / 2,
							 w,
							 h,
							 0,
							 0,
							 bitmap->GetBw(),
							 bitmap->GetBh(),
							 BMP_NORMALSCALED);
	}
};

// SPDX-License-Identifier: GPL-3.0-or-later
// Own latest-frame queue; cached CPU profile conversion follows Maxon's
// examples_ocio.cpp. No document, bitmap, camera, or GUI access on this thread.
struct PreparedFrameInfo
{
	Int32 width = 0, height = 0, total = 0;
	UInt64 epoch = 0, scene = 0, render = 0, sequence = 0;
	Bool interactive = true;
};
class DisplayPreparation
{
	SRWLOCK _inputLock = SRWLOCK_INIT, _outputLock = SRWLOCK_INIT;
	HANDLE _event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	maxon::ThreadRef _thread;
	maxon::ColorProfileConvert _converter;
	maxon::BaseArray<Float32> _input;
	maxon::BaseArray<UChar> _output;
	PreparedFrameInfo _inputInfo, _outputInfo;
	volatile LONG _stop = 1, _inputReady = 0, _ready = 0, _failed = 0, _done = 1;
	Bool _started = false, _working = false; // _working is protected by _inputLock.
	Bool Run()
	{
		iferr_scope_handler
		{
			return false;
		};
		maxon::BaseArray<Float32> raw;
		maxon::BaseArray<Vector32> colors;
		maxon::BaseArray<UChar> bytes;
		while (!InterlockedCompareExchange(&_stop, 0, 0))
		{
			if (!InterlockedCompareExchange(&_inputReady, 0, 0))
			{
				WaitForSingleObject(_event, 20);
				continue;
			}
			PreparedFrameInfo info;
			AcquireSRWLockExclusive(&_inputLock);
			const Bool ready = InterlockedExchange(&_inputReady, 0) != 0;
			if (ready)
			{
				maxon::Swap(raw, _input);
				info = _inputInfo;
				_working = true;
			}
			ReleaseSRWLockExclusive(&_inputLock);
			if (!ready)
				continue;
			finally
			{
				AcquireSRWLockExclusive(&_inputLock);
				_working = false; // Publication precedes this handoff, including error exits.
				ReleaseSRWLockExclusive(&_inputLock);
			};
			const ULONGLONG started = MonotonicUs();
			colors.Resize(Int(info.width) * 16) iferr_return;
			bytes.Resize(Int(info.width) * info.height * 3) iferr_return;
			Bool superseded = false;
			for (Int32 row = 0; row < info.height;)
			{
				if (InterlockedCompareExchange(&_stop, 0, 0))
					return true;
				// A new interactive image can preempt an expensive full-size preparation.
				// Interactive images finish, avoiding the former perpetual cancellation.
				if (!info.interactive && InterlockedCompareExchange(&_inputReady, 0, 0))
				{
					AcquireSRWLockShared(&_inputLock);
					superseded = _inputInfo.interactive && _inputInfo.sequence > info.sequence;
					ReleaseSRWLockShared(&_inputLock);
					if (superseded)
						break;
				}
				const Int32 rows = Min(16, info.height - row), count = info.width * rows;
				const Float32 *input = raw.GetFirst() + Int(row) * info.width * 4;
				Vector32 *rgb = colors.GetFirst();
				for (Int32 i = 0; i < count; ++i, input += 4)
				{
					if (!(input[0] > -1e30f && input[0] < 1e30f && input[1] > -1e30f && input[1] < 1e30f &&
								input[2] > -1e30f && input[2] < 1e30f))
						return false;
					rgb[i].x = input[0];
					rgb[i].y = input[1];
					rgb[i].z = input[2];
				}
				const maxon::ImageConstBuffer source(reinterpret_cast<const maxon::Pix *>(rgb),
																						 maxon::PixelFormats::RGB::F32());
				const maxon::ImageMutableBuffer target(
					reinterpret_cast<maxon::Pix *>(bytes.GetFirst() + Int(row) * info.width * 3),
					maxon::PixelFormats::RGB::U8());
				_converter.Convert(source, target, count) iferr_return;
				row += rows;
			}
			if (superseded)
				continue;
			Trace(kTraceColorUs,
						nullptr,
						0,
						info.render,
						Int32(MonotonicUs() - started),
						0,
						0,
						info.sequence,
						info.epoch,
						0,
						0,
						info.scene);
			if (InterlockedCompareExchange(&_stop, 0, 0))
				return true;
			AcquireSRWLockExclusive(&_outputLock);
			maxon::Swap(bytes, _output);
			_outputInfo = info;
			InterlockedExchange(&_ready, 1);
			ReleaseSRWLockExclusive(&_outputLock);
			Trace(kTracePrepared, nullptr, 0, info.render, 0, 0, 0, info.sequence, info.epoch, 0, 0, info.scene);
		}
		return true;
	}

public:
	~DisplayPreparation()
	{
		Shutdown();
		if (_event)
			CloseHandle(_event);
	}
	Bool Start(const maxon::ColorProfileConvert& converter)
	{
		iferr_scope_handler
		{
			return false;
		};
		Shutdown();
		_converter = converter;
		_working = false; // The old job has already joined in Shutdown.
		_input.Reset();
		_output.Reset();
		InterlockedExchange(&_inputReady, 0);
		InterlockedExchange(&_ready, 0);
		InterlockedExchange(&_failed, 0);
		InterlockedExchange(&_stop, 0);
		InterlockedExchange(&_done, 0);
		if (!_event)
			return false;
		_thread = maxon::ThreadRef::Create(
			[this]() -> maxon::Result<void>
			{
				finally
				{
					InterlockedExchange(&_done, 1);
					SpecialEventAdd(kCinecyclesPreviewEventId);
				};
				if (!Run()) InterlockedExchange(&_failed, 1);
				return maxon::OK;
			}) iferr_return;
		_thread.Start() iferr_return;
		_started = true;
		return true;
	}
	Bool Submit(const Float32 *pixels, const PreparedFrameInfo& info)
	{
		iferr_scope_handler
		{
			return false;
		};
		if (InterlockedCompareExchange(&_stop, 0, 0))
			return false;
		maxon::BaseArray<Float32> replacement;
		replacement.Resize(Int(info.width) * info.height * 4) iferr_return;
		CopyMem(pixels, replacement.GetFirst(), replacement.GetCount() * sizeof(Float32));
		AcquireSRWLockExclusive(&_inputLock);
		maxon::Swap(replacement, _input);
		_inputInfo = info;
		InterlockedExchange(&_inputReady, 1);
		ReleaseSRWLockExclusive(&_inputLock);
		SetEvent(_event);
		return true;
	}
	Bool Ready() const
	{
		return InterlockedCompareExchange(const_cast<volatile LONG *>(&_ready), 0, 0) != 0;
	}
	// Only the main/noDraw completion drain calls this. A frame being
	// converted is still pending even though Ready() has not been published.
	Bool HasPendingFrame()
	{
		AcquireSRWLockShared(&_inputLock);
		const Bool pending = _working || InterlockedCompareExchange(&_inputReady, 0, 0);
		ReleaseSRWLockShared(&_inputLock);
		if (pending && (!_thread || _thread.Wait(maxon::Seconds(0))))
		{
			// An SDK-cancelled job may never enter Run/finally. Do not wait
			// forever for its unconsumed input or claim a complete final frame.
			InterlockedExchange(&_failed, 1);
			return Ready();
		}
		return pending || Ready();
	}
	Bool Failed() const
	{
		return InterlockedCompareExchange(const_cast<volatile LONG *>(&_failed), 0, 0) != 0;
	}
	Bool Take(maxon::BaseArray<UChar>& bytes, PreparedFrameInfo& info)
	{
		if (!TryAcquireSRWLockExclusive(&_outputLock))
			return false;
		const Bool ready = InterlockedExchange(&_ready, 0) != 0;
		if (ready)
		{
			maxon::Swap(bytes, _output);
			info = _outputInfo;
		}
		ReleaseSRWLockExclusive(&_outputLock);
		return ready;
	}
	void StopAsync()
	{
		InterlockedExchange(&_stop, 1);
		if (_event)
			SetEvent(_event);
	}
	Bool JoinIfFinished()
	{
		if (!_started)
		{
			_thread = nullptr;
			return true;
		}
		// A SDK-cancelled job may never enter our lambda/finalizer. Its actual
		// completion is authoritative, not the optional _done publication.
		if (_thread && !_thread.Wait(maxon::Seconds(0))) return false;
		_thread = nullptr;
		_started = false;
		return true;
	}
	void Shutdown()
	{
		StopAsync();
		if (_started && _thread)
			_thread.Wait();
		_started = false;
		_thread = nullptr;
		_converter = maxon::ColorProfileConvert();
	}
};

class PreviewDialog final : public GeDialog
{
	PreviewArea _area;
	DisplayPreparation _prepare;
	maxon::BaseArray<UChar> _displayBytes;
	AutoAlloc<BaseBitmap> _backBitmap;
	maxon::ThreadRef _thread;
	Bytes _payload;
	preview::Lifecycle _life;
	delta::Mailbox _mailbox;
	IncrementalScene *_incremental = nullptr;
	Bool _monitor = true, _closing = false;
	volatile LONG64 _ackScene = 0, _ackRender = 0;
	volatile LONG _ackReady = 0;
	Int32 _pixelWidth = 0, _pixelHeight = 0, _displayWidth = 0, _displayHeight = 0, _pixelTotal = 0,
				_displayTotal = 0;
	UInt64 _pixelEpoch = 0, _pixelScene = 0, _displayEpoch = 0, _displayScene = 0;
	UInt64 _incomingEpoch = 0, _incomingScene = 0, _incomingSequence = 0;
	Bool _transportInteractive = true, _pixelInteractive = true, _displayInteractive = true;
	preview::PresentationBudget _displayBudget;
	Bool _reloadRequested = false, _suppressFrames = false, _finalCamera = false;
	Bool _notificationDirty = false;
	volatile LONG64 _wantedRevision = 0;
	UInt64 _revision = 0;
	Bool _inTick = false, _capturing = false;
	const char *_captureStage = "not started";
	maxon::BaseArray<Float32> _pixels, _displayPixels;
	OcioConverter *_ocio = nullptr; // Owned and used only on the main thread.
	maxon::BaseArray<Vector32> _colorRow;
	maxon::ColorProfileConvert _displayConverter;
	maxon::BaseArray<UChar> _byteRow;
	Bool _hasFrame = false;
	Bool _displayActive = false, _displayFailed = false, _joined = false, _stopRequested = false;
	Int32 _displayRow = 0;
	ULONGLONG _lastScenePoll = 0, _lastMotionPoll = 0;
	ULONGLONG _lastRedrawProbe = 0;
	// Main-thread camera observation; independent of render/transport revision.
	UInt64 _cameraGeneration = 0, _cameraFingerprint = 0, _cameraIdentity = 0;
	BaseDraw *_cameraView = nullptr; // Identity only, never dereferenced later.
	UChar _cameraValues[kPreviewCameraBytes]{};
 Char _feedbackDocument[4096]{};
	Bool _cameraObserved = false;
	// Frame metadata follows the same ownership exchange as its pixel buffer.
	UInt64 _receivedSequence = 0, _pixelRevision = 0, _pixelSequence = 0;
	UInt64 _displayRevision = 0, _displaySequence = 0;
	volatile LONG64 _coreMoves = 0, _timerTicks = 0;
	ULONGLONG _cloneMs = 0, _exportMs = 0, _maxDisplayMs = 0, _firstFrameMs = 0, _renderStarted = 0;
	BaseDocument *_scene = nullptr; // Main-thread clone, never read by the worker thread.
	wchar_t _directory[16000]{};
	wchar_t _executable[16384]{};
	Int32 _width = 0, _height = 0;
	client::Result _result = client::Result::LaunchFailed;
	char _workerError[1025]{}; // Published by _workerFault=2; retained until explicit Start/Reload.
	volatile LONG _workerFault = 0; // 0 empty, 1 writing, 2 published.
	Bool _workerFaultShown = false;
	volatile LONG _finished = 0, _acceptCallbacks = 0;
	volatile LONG64 _sessionEpoch = 0;
	BaseDocument *_sessionDocument = nullptr; // Identity only, never dereferenced.
	StopReason _stopReason = StopReason::None;
	ULONGLONG _stopSince = 0, _lastStopReport = 0;
	volatile LONG _frameReady = 0, _samplesDone = 0, _samplesTotal = 0;
	SRWLOCK _pixelLock = SRWLOCK_INIT;
	Bool _pending = false;
	Bool _clay = false;
	Bool _live = false;
	BaseDocument *_sourceDocument = nullptr; // Identity comparison only; never retained for worker access.
	UInt32 _sourceStamp = 0;
	BaseTime _sourceTime;
	static UInt32 Stamp(BaseDocument *doc)
	{
		UInt32 stamp =
			doc->GetHDirty(HDIRTYFLAGS::OBJECT | HDIRTYFLAGS::OBJECT_MATRIX | HDIRTYFLAGS::OBJECT_HIERARCHY |
										 HDIRTYFLAGS::TAG | HDIRTYFLAGS::MATERIAL | HDIRTYFLAGS::SHADER | HDIRTYFLAGS::ANIMATION |
										 HDIRTYFLAGS::RENDERSETTINGS | HDIRTYFLAGS::VP | HDIRTYFLAGS::NBITS);
		// Editor cameras are not necessarily part of the document's object hierarchy.
		if (BaseDraw *view = doc->GetRenderBaseDraw())
		{
			BaseObject *camera = view->GetSceneCamera(doc);
			if (!camera)
				camera = view->GetEditorCamera();
			if (camera)
				stamp = stamp * 31u + camera->GetDirty(DIRTYFLAGS::DATA | DIRTYFLAGS::MATRIX);
		}
		return stamp;
	}

	Bool AcceptCallbacks(UInt64 epoch = 0) const
	{
		return !InterlockedCompareExchange(const_cast<volatile LONG *>(&_workerFault), 0, 0) &&
			InterlockedCompareExchange(const_cast<volatile LONG *>(&_acceptCallbacks), 0, 0) &&
			(!epoch || epoch == UInt64(InterlockedCompareExchange64(const_cast<volatile LONG64 *>(&_sessionEpoch), 0, 0)));
	}
	static bool Cancel(void *context)
	{
		return !static_cast<PreviewDialog *>(context)->AcceptCallbacks() || maxon::ThreadRef::IsCurrentThreadCancelled();
	}
	static void WorkerIdentity(void *context,const wchar_t *executable,const char *text,unsigned size,unsigned features)
 {
  auto& self=*static_cast<PreviewDialog*>(context);
  if (!self.AcceptCallbacks()) return;
  char path[49152]{};WideCharToMultiByte(CP_UTF8,0,executable,-1,path,sizeof(path),nullptr,nullptr);
  char message[53248]{};
  _snprintf_s(message,_TRUNCATE,"%.*s exe=%s agreed_capabilities=0x%08x",int(size),text,path,features);
  FeedbackWorker(message,unsigned(strlen(message)),UInt64(InterlockedCompareExchange64(&self._sessionEpoch,0,0)),false,self._feedbackDocument);
 }
 static void WorkerDiagnostic(void *context,const unsigned char *data,unsigned size)
 {
  auto& self=*static_cast<PreviewDialog*>(context);
  if(!self.AcceptCallbacks(delta::R64(data+16)))return;
  FeedbackWorkerDiagnostic(data,size,self._feedbackDocument);
 }
 static void WorkerError(void *context, unsigned code, const char *text, unsigned size)
	{
		// Cancellation is part of normal latest-wins navigation.
		if (code == 9)
			return;
		auto& self = *static_cast<PreviewDialog *>(context);
		if (!self.AcceptCallbacks() || InterlockedCompareExchange(&self._workerFault, 1, 0)) return;
		const unsigned count = size < 1024 ? size : 1024;
		memcpy(self._workerError, text, count);
		self._workerError[count] = 0;
		InterlockedExchange(&self._workerFault, 2);
		SpecialEventAdd(kCinecyclesPreviewEventId);
		FeedbackWorker(text,size,UInt64(InterlockedCompareExchange64(&self._sessionEpoch,0,0)),true,self._feedbackDocument);
	}
	static void TransportPhase(void *, unsigned phase, unsigned long long revision)
	{
		Trace(phase == 1 ? kTraceIpcSendStart : kTraceIpcSendDone, nullptr, 0, UInt64(revision));
	}
	static bool Changed(void *context)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		return self.AcceptCallbacks() && self._mailbox.Ready();
	}
	static bool Next(void *context, client::Options& options)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		if (!self.AcceptCallbacks() || !self._mailbox.Next())
			return false;
		const delta::Blob *packet = self._mailbox.Packet();
		options.payload = packet->data;
		options.payload_size = packet->size;
		options.width = client::Get32(packet->data + 8);
		options.height = client::Get32(packet->data + 12);
		options.revision = client::Get64(packet->data);
		options.incremental = true;
 options.required_features=render::kSettingsFeature;
		const UInt32 flags = client::Get32(packet->data + 28);
		options.message_type = (flags & delta::kValidateFlag)
														 ? delta::kValidate
														 : ((flags & delta::kFull) ? delta::kLoad : delta::kUpdate);
		self._transportInteractive = (flags & delta::kInteractive) != 0;
		AcquireSRWLockExclusive(&self._pixelLock);
		InterlockedExchange64(&self._wantedRevision, LONG64(options.revision));
		// A newer reset does not invalidate a pending frame of this epoch.
		ReleaseSRWLockExclusive(&self._pixelLock);
		InterlockedExchange(&self._samplesDone, 0);
		InterlockedExchange(&self._samplesTotal, LONG(client::Get32(packet->data + 16)));
		Trace((flags & delta::kFull) ? kTraceQueue : kTraceDeltaQueued,
					nullptr,
					0,
					options.revision,
					Int32(packet->size),
					0,
					0,
					0,
					self._life.epoch,
					0,
					0,
					client::Get64(packet->data + 48));
		return true;
	}
	static bool Applied(void *context,
											unsigned long long epoch,
											unsigned long long scene,
											unsigned long long render)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		if (!self.AcceptCallbacks(epoch)) return true; // Retired session, intentionally ignored.
		if (!self._mailbox.Applied(epoch, scene, render))
			return false;
		InterlockedExchange64(&self._ackScene, LONG64(scene));
		InterlockedExchange64(&self._ackRender, LONG64(render));
		InterlockedExchange64(&g_trace.sceneRevision, LONG64(scene));
		InterlockedExchange(&self._ackReady, 1);
		Trace(kTraceApplied, nullptr, 0, render, 0, 0, 0, 0, epoch, 0, 0, scene);
		return true;
	}
	static bool Validated(void *context,
												unsigned long long epoch,
												unsigned long long scene,
												unsigned long long,
												bool match,
												const char *text,
												unsigned size)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		if (!self.AcceptCallbacks(epoch)) return true;
		if (epoch != self._mailbox.Epoch() || scene != self._mailbox.SceneRevision())
			return false;
		self._mailbox.ValidationFinished(match);
		char report[1025];
		if (size > 1024)
			return false;
		memcpy(report, text, size);
		report[size] = 0;
		printf("Cyclex validation: %s\n", report);
		return true;
	}
	static void WaitChanges(void *context, unsigned timeout)
	{
		static_cast<PreviewDialog *>(context)->_mailbox.Wait(timeout);
	}
	static bool SceneFrame(void *context,
												 const float *pixels,
												 unsigned width,
												 unsigned height,
												 unsigned long long render,
												 unsigned long long epoch,
												 unsigned long long scene,
												 unsigned long long sequence)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		if (!self.AcceptCallbacks(epoch)) return true;
		self._incomingEpoch = epoch;
		self._incomingScene = scene;
		self._incomingSequence = sequence;
		return RevisionFrame(context, pixels, width, height, render);
	}
	static void Progress(void *context, unsigned samples, unsigned total, unsigned long long revision)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		if (!self.AcceptCallbacks()) return;
		self._mailbox.Progress(revision, samples);
		Trace(kTraceProgress, nullptr, 0, UInt64(revision), Int32(samples));
		InterlockedExchange(&self._samplesDone, LONG(samples));
		InterlockedExchange(&self._samplesTotal, LONG(total));
	}
	static bool Frame(void *context, const float *pixels, unsigned width, unsigned height)
	{
		return RevisionFrame(context, pixels, width, height, 0);
	}
	static bool RevisionFrame(void *context,
														const float *pixels,
														unsigned width,
														unsigned height,
														unsigned long long revision)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		if (!self.AcceptCallbacks()) return true;
		if (!pixels) return false;
		const UInt64 sequence = self._incomingSequence ? self._incomingSequence : ++self._receivedSequence;
		Trace(
			kTraceFrame, nullptr, 0, revision, 0, 0, 0, sequence, self._incomingEpoch, 0, 0, self._incomingScene);
		PreparedFrameInfo info;
		info.width = Int32(width);
		info.height = Int32(height);
		info.total = Int32(InterlockedCompareExchange(&self._samplesTotal, 0, 0));
		info.render = revision;
		info.epoch = self._incomingEpoch;
		info.scene = self._incomingScene;
		info.sequence = sequence;
		info.interactive = self._transportInteractive;
		return self._prepare.Submit(pixels, info);
	}

	void Controls(Bool busy)
	{
		const Bool stopping = _stopRequested || _reloadRequested;
		Enable(kRender, !busy && !_live && !stopping);
		Enable(kReload, !stopping);
		Enable(kStop, (busy || _live || _reloadRequested) && !_closing);
		Enable(kLive, !stopping);
		Enable(kDevice, !stopping);
		Enable(kSamples, !stopping);
		Enable(kInteractiveEdge, !stopping);
		Enable(kInteractiveSamples, !stopping);
		Enable(kInputResolution, !stopping);
		Enable(kValidate, busy && !stopping && !_clay && !InterlockedCompareExchange(&_workerFault, 0, 0) && _life.state != preview::State::ReloadRequired);
		Enable(kScale, !stopping);
		Enable(kClay, !stopping && !InterlockedCompareExchange(&_workerFault, 0, 0));
		Enable(kCameraMode, !stopping);
		Enable(kWorker, !busy && !stopping);
		Enable(kBrowse, !busy && !stopping);
		Enable(CC_FUTURE_PREVIEW_DENOISE, false);
		Enable(CC_FUTURE_PREVIEW_NOISE, false);
		Enable(CC_FUTURE_PREVIEW_BOUNCES, false);
	}
	void ShowState()
	{
		const Bool desynced =
			_life.state == preview::State::ReloadRequired || _life.state == preview::State::Failed;
		SetString(kReload, desynced ? "[!] ↻ Reload Scene"_s : "↻ Reload Scene"_s);
		if (desynced)
			SetDefaultColor(kReload, COLOR_TEXT, Vector(1.0, 0.55, 0.1));
		else
			SetDefaultColor(kReload, COLOR_TEXT, COLOR_TEXT);
		String state;
		switch (_life.state)
		{
			case preview::State::Loading:
				state = "Loading snapshot"_s;
				break;
			case preview::State::DisplayingSnapshot:
				state = "Snapshot displayed"_s;
				break;
			case preview::State::Applying:
				state = "Applying changes"_s;
				break;
			case preview::State::Synchronized:
				state = "Synchronized"_s;
				break;
			case preview::State::ReloadRequired:
				state = "Desynchronized: Reload required"_s;
				break;
			case preview::State::Failed:
				state = "Failed: Reload required"_s;
				break;
			default:
				state = "Stopped"_s;
				break;
		}
		if (!desynced && _live && GetIncrementalStats(_incremental).pendingGeometry)
			state = "Waiting for evaluated geometry (auto update)"_s;
		const auto materials = GetIncrementalStats(_incremental);
		if (!_clay && materials.placeholderMaterials)
			state += String(" | [X] material placeholders: ") + String::IntToString(Int64(materials.placeholderMaterials));
		if (!_clay && materials.pendingImages)
			state += String(" | Loading images: ") + String::IntToString(Int64(materials.pendingImages));
		if (_clay) state += " | Clay: user shaders deferred"_s;
		state += " | local epoch "_s;
		state += String::IntToString(Int64(_life.epoch));
		SetString(kSync, state);
		String label = IncrementalCameraLabel(_incremental);
		if (!label.IsPopulated())
			label = _finalCamera ? "Final Camera (Stage, then Render View)"_s : "Render View"_s;
		SetString(kCameraSource, label);
	}
	void RequestStop(StopReason reason)
	{
		if (_stopReason == reason && (_stopRequested || _reloadRequested)) return;
		_stopReason = reason;
		if (!_stopSince) _stopSince = GetTickCount64();
		_reloadRequested = reason == StopReason::Reload;
		_stopRequested = !_reloadRequested;
		_live = false;
		InterlockedExchange(&_acceptCallbacks, 0);
		InterlockedExchange(&_ackReady, 0);
		_suppressFrames = true;
		_displayActive = false;
		_sourceDocument = nullptr;
		if (reason != StopReason::Failure) _life.Stop();
		if (_thread) _thread.Cancel();
		_prepare.StopAsync();
		Trace(kTraceStopRequested, nullptr, 0, _revision, Int32(reason));
		Controls(_pending);
		ShowState();
		SetTimer(30);
		SpecialEventAdd(kCinecyclesPreviewEventId);
	}
	void CheckDocumentIdentity()
	{
		if (!_pending || !_sessionDocument || GetActiveDocument() == _sessionDocument) return;
		if (_stopReason == StopReason::DocumentChanged || _stopReason == StopReason::Close) return;
		Trace(kTraceDocumentSwitch, nullptr, 0, _revision);
		RequestStop(StopReason::DocumentChanged);
		SetString(kStatus, "Document changed; stopping its IPR asynchronously..."_s);
	}
	void ReportStopWait(const char *part)
	{
		const ULONGLONG now = GetTickCount64();
		if (_stopSince && now - _stopSince >= 2000 && now - _lastStopReport >= 1000)
		{
			_lastStopReport = now;
			SetString(kStatus, String("Stopping: waiting for ") + String(part) + String(" (") +
				String::IntToString(Int64(now - _stopSince)) + String(" ms). Resources are retained until completion."));
		}
	}
	void RequireReload(const String& reason)
	{
		if (_life.state == preview::State::ReloadRequired)
			return;
		_life.Invalidate();
		if (_life.state != preview::State::ReloadRequired)
			return;
		Trace(kTraceDesync, nullptr, 0, _revision, 0, _cameraGeneration, _cameraFingerprint);
		RequestStop(StopReason::Failure); // Cancellation only; no join/export in Draw.
		if(GeIsMainThreadAndNoDrawThread())
  {FeedbackContext c;c.epoch=_life.epoch;c.document=String(_feedbackDocument,STRINGENCODING::UTF8);Feedback(FeedbackLevel::Error,"capture.reload_required"_s,reason,c);}
  else
  {Char bytes[16384]{};reason.GetCString(bytes,sizeof(bytes),STRINGENCODING::UTF8);FeedbackWorker(bytes,unsigned(strlen(bytes)),_life.epoch,true,_feedbackDocument);}
  String status = reason;
		status += " Press Reload Scene; automatic full export is disabled."_s;
		SetString(kStatus, status);
		ShowState();
		Controls(_pending);
	}
	void PrintMaterialDiagnostics()
	{
		if (!GeIsMainThreadAndNoDrawThread()) return;
		const String messages = TakeIncrementalMaterialDiagnostics(_incremental);
		if (messages.IsPopulated()) { GePrint(messages);FeedbackContext c;c.epoch=_life.epoch;Feedback(FeedbackLevel::Warning,"material.capture"_s,messages,c); }
	}
	void ReleaseScene()
	{
		PrintMaterialDiagnostics();
		_prepare.Shutdown();
		FreeIncrementalScene(_incremental);
		_displayConverter = maxon::ColorProfileConvert();
		DeleteObj(_ocio);
		BaseDocument::Free(_scene);
	}
	Bool Publish(ULONGLONG allowanceUs)
	{
		const ULONGLONG started = MonotonicUs();
		if (!_displayActive)
		{
			PreparedFrameInfo info;
			if (!_prepare.Take(_displayBytes, info))
				return true;
			if (info.epoch != _life.epoch)
				return true;
			_displayWidth = info.width;
			_displayHeight = info.height;
			_displayRevision = info.render;
			_displayEpoch = info.epoch;
			_displayScene = info.scene;
			_displaySequence = info.sequence;
			_displayInteractive = info.interactive;
			_displayTotal = info.total;
			if (!_backBitmap || _displayBytes.GetCount() != Int(_displayWidth) * _displayHeight * 3)
				return false;
			if ((_backBitmap->GetBw() != _displayWidth || _backBitmap->GetBh() != _displayHeight) &&
					_backBitmap->Init(_displayWidth, _displayHeight, 24) != IMAGERESULT::OK)
				return false;
			_displayRow = 0;
			_displayActive = true;
		}
		Trace(kTracePublishSliceBegin,
					nullptr,
					0,
					_displayRevision,
					_displayRow,
					0,
					0,
					_displaySequence,
					_displayEpoch,
					0,
					0,
					_displayScene);
		finally
		{
			Trace(kTracePublishSliceEnd,
						nullptr,
						0,
						_displayRevision,
						_displayRow,
						0,
						0,
						_displaySequence,
						_displayEpoch,
						0,
						0,
						_displayScene);
		};
		for (; _displayRow < _displayHeight; ++_displayRow)
		{
			if (MonotonicUs() - started >= allowanceUs)
				return true;
			if (!_backBitmap->SetPixelCnt(0,
																		_displayRow,
																		_displayWidth,
																		_displayBytes.GetFirst() + Int(_displayRow) * _displayWidth * 3,
																		3,
																		COLORMODE::RGB,
																		PIXELCNT::NONE))
				return false;
		}
		if (MonotonicUs() - started >= allowanceUs)
			return true;
		if (_displayEpoch != _life.epoch ||
				(_displayEpoch == _area.bitmapEpoch && _displaySequence <= _area.bitmapSequence))
		{
			_displayActive = false;
			return true;
		}
		if (!TryAcquireSRWLockExclusive(&_area.bitmapLock))
			return true;
		BaseBitmap *previous = _area.bitmap.Disconnect();
		_area.bitmap.Assign(_backBitmap.Disconnect());
		_backBitmap.Assign(previous);
		_area.bitmapRevision = _displayRevision;
		_area.bitmapSequence = _displaySequence;
		_area.bitmapEpoch = _displayEpoch;
		_area.bitmapSceneRevision = _displayScene;
		ReleaseSRWLockExclusive(&_area.bitmapLock);
		Trace(kTraceBitmapCommit,
					nullptr,
					0,
					_displayRevision,
					0,
					0,
					0,
					_displaySequence,
					_displayEpoch,
					0,
					0,
					_displayScene);
		_area.Redraw();
		_hasFrame = true;
		_life.SnapshotDisplayed();
		_displayActive = false;
		String quality = _displayInteractive ? "Interactive "_s : "Full "_s;
		quality += String::IntToString(_displayWidth);
		quality += " x "_s;
		quality += String::IntToString(_displayHeight);
		quality += " | "_s;
		quality += String::IntToString(_displayTotal);
		quality += " spp"_s;
		SetString(kQualityInfo, quality);
		ShowState();
		if (!_firstFrameMs)
		{
			_firstFrameMs = GetTickCount64() - _renderStarted;
			SetString(kStatus, "Live IPR active."_s);
		}
		return true;
	}

	Bool Begin()
	{
        PreviewUiPhase(PreviewRoute::Legacy, "capture.begin");
		if (_capturing || _pending || _thread || !GeIsMainThreadAndNoDrawThread())
			return false;
        if(OtherPreviewActive(PreviewRoute::Legacy)) {
            SetString(kStatus,"Stop the other IPR panel before starting this one."_s);return false;
        }
        if(IsFinalRenderActive()){SetString(kStatus,"Final render is active. Start IPR manually after it finishes."_s);return false;}
		_capturing = true;
		_captureStage = "preview settings";
		struct CaptureGuard
		{
			Bool& active;
			Bool refreshEditor = false;
			~CaptureGuard()
			{
				active = false;
				if (refreshEditor)
					EventAdd(); // Resume editor updates after success or capture failure.
			}
		} captureGuard{ _capturing };
		iferr_scope_handler
		{
			if (_thread)
				_thread.Cancel();
			_prepare.StopAsync();
			_live = false;
			_life.Fail();
			ShowState();
			if (!_pending)
				ReleaseScene();
			Controls(_pending);
			SetString(kStatus, String("Preview stage=") + String(_captureStage) + String(": ") + String(err.ToString()));
			return false;
		};
		BaseDocument *active = GetActiveDocument();
		if (!active)
		{
			SetString(kStatus, "Open a scene first."_s);
			return false;
		}
		{
			String folder;
			GetString(kWorker, folder);
			maxon::Utf16CharBuffer wide;
			folder.GetUtf16(wide) iferr_return;
			if (wide.GetCount() >= 16000)
				return false;
			for (Int i = 0; i < wide.GetCount(); ++i)
				_directory[i] = wchar_t(wide[i]);
			_directory[wide.GetCount()] = 0;
			if (!_directory[0] || swprintf_s(_executable, L"%s\\cinecycles_worker.exe", _directory) < 0 ||
					GetFileAttributesW(_executable) == INVALID_FILE_ATTRIBUTES)
			{
				SetString(kStatus, "Select the folder containing cinecycles_worker.exe."_s);
				return false;
			}
			if (!runtime::RememberWorkerFolder(_directory))
				GePrint("Cyclex: could not save the worker folder to Cinecycles/cinecycles.ini. This IPR run still uses the selected folder."_s);
		}
		SyncRenderControls(active);
		Int32 samples = 1024, device = 1, divisor = 2;
		GetInt32(kScale, divisor);
		GetInt32(kSamples, samples); samples = EffectiveIprSamples(active, samples);
		GetInt32(kDevice, device);
		if (samples < 1 || samples > 1048576 || device < 0 || device > 1)
			return false;
		if (divisor != 1 && divisor != 2 && divisor != 4 && divisor != 8)
			return false;
		RenderData *renderData = active->GetActiveRenderData();
		if (!renderData)
			return false;
		const Float xres = lux::Real(*renderData, RDATA_XRES, 640),
								yres = lux::Real(*renderData, RDATA_YRES, 360);
		if (!(xres > 0 && xres <= 1000000 && yres > 0 && yres <= 1000000))
			return false;
		_width = Max(1, Int32(xres / divisor + 0.5));
		_height = Max(1, Int32(yres / divisor + 0.5));
		if (Int64(_width) * _height > 16777216)
		{
			SetString(kStatus,
								"Preview exceeds 16 megapixels. Lower Preview scale or Render Settings resolution."_s);
			return false;
		}
		_life.BeginFullLoad();
		_sessionDocument = active;
		InterlockedExchange64(&_sessionEpoch, LONG64(_life.epoch));
  FeedbackContext feedbackContext;feedbackContext.document=active->GetDocumentName().GetString();feedbackContext.epoch=_life.epoch;
  feedbackContext.document.GetCString(_feedbackDocument,sizeof(_feedbackDocument),STRINGENCODING::UTF8);
  FeedbackSession(feedbackContext.document,feedbackContext.epoch);
  Feedback(FeedbackLevel::Info,"plugin.identity"_s,String("plugin=" CINECYCLES_BUILD_ID " cycles=" CINECYCLES_CYCLES_SHA " protocol=1 MaterialDesc=6 LightDesc=1"),feedbackContext);
  Feedback(FeedbackLevel::Info,String("worker.identity"),String("worker=unknown (awaiting handshake) executable=")+String(reinterpret_cast<const maxon::Utf16Char*>(_executable)),feedbackContext);
		_revision = 0;
		InterlockedExchange64(&g_trace.epoch, LONG64(_life.epoch));
		InterlockedExchange64(&g_trace.sceneRevision, 0);
		_pixelRevision = 0;
		_pixelEpoch = 0;
		_incomingEpoch = 0;
		_receivedSequence = 0;
		InterlockedExchange(&_ackReady, 0);
		InterlockedExchange64(&_ackScene, 0);
		InterlockedExchange64(&_ackRender, 0);
		Trace(kTraceEpoch);
		ShowState();
		const ULONGLONG started = GetTickCount64();
		Trace(kTraceCaptureBegin);
		ReleaseScene();
		_captureStage = "editor task synchronization";
		// Cloning/evaluating must see stable live caches. ExecutePasses rebuilds them. Maxon's SDK requires stopping
		// editor tasks first so a concurrent draw cannot consume a retiring buffer.
		// Begin is restricted to explicit Start/Reload outside any drawing context;
		// this barrier is never part of Draw, Timer polling or camera-only deltas.
		captureGuard.refreshEditor = true;
		ULONGLONG phaseStarted = GetTickCount64();
		Trace(kTraceEditorStopBegin);
		StopAllThreads();
		Trace(kTraceEditorStopEnd, nullptr, 0, 0, Int32(Min(GetTickCount64() - phaseStarted, 2147483647ull)));
		const ULONGLONG cloneStarted = GetTickCount64();
		_captureStage = "document clone";
		_scene = static_cast<BaseDocument *>(active->GetClone(COPYFLAGS::NONE, nullptr));
		_cloneMs = GetTickCount64() - cloneStarted;
		if (!_scene)
			return false;
		_captureStage = "color management";
		if (lux::Integer(*_scene, DOCUMENT_COLOR_MANAGEMENT) == DOCUMENT_COLOR_MANAGEMENT_OCIO)
		{
			_ocio = OcioConverter::Init(_scene) iferr_return;
			if (!_ocio)
				return false;
		}
		// Cached public SDK conversion, as in examples_ocio.cpp::ConvertOcioColorsArbitrarily.
		// One native processor includes source linear RGB -> selected view transform
		// and RGB8 packing. No per-pixel OcioConverter setup on each Draw/Timer.
		const maxon::ColorProfile linearProfile = maxon::ColorSpaces::RGBspace().GetDefaultLinearColorProfile();
		maxon::ColorProfile viewProfile;
		if (_ocio)
		{
			maxon::ColorProfile render, display, thumbnail;
			_scene->GetOcioProfiles(render, display, viewProfile, thumbnail);
		}
		else
		{
			viewProfile = maxon::ColorSpaces::RGBspace().GetDefaultNonlinearColorProfile();
		}
		_displayConverter =
			maxon::ColorProfileConvertInterface::Init(maxon::PixelFormats::RGB::F32(),
																								linearProfile,
																								maxon::PixelFormats::RGB::U8(),
																								viewProfile,
																								maxon::COLORCONVERSIONINTENT::ABSOLUTE_COLORIMETRIC,
																								maxon::COLORCONVERSIONFLAGS::NONE) iferr_return;

		delta::Quality quality;
		if (!ReadQuality(active, quality))
			return false;
		_captureStage = "epoch initialization";
		if (!_mailbox.Begin(_life.epoch, quality))
			return false;
		_captureStage = "document evaluation";
		phaseStarted = GetTickCount64();
		Trace(kTraceEvaluationBegin);
		const Bool evaluated = active->ExecutePasses(nullptr, true, true, true, BUILDFLAGS::NONE);
		Trace(kTraceEvaluationEnd, nullptr, 0, 0, evaluated ? Int32(Min(GetTickCount64() - phaseStarted, 2147483647ull)) : -1);
		if (!evaluated)
			return false;
		String error;
		_captureStage = "initial scene capture";
		_incremental = CreateIncrementalScene(active, _mailbox, _width, _height, _finalCamera, _clay, _ocio, error);
		if (!_incremental)
		{
			SetString(kStatus, error);
			return false;
		}
		PrintMaterialDiagnostics();
		Trace(kTraceSnapshotReady);
		_captureStage = "worker transport startup";
		_sourceDocument = active;
		_exportMs = GetTickCount64() - started - _cloneMs;
		_hasFrame = false;
		_displayActive = _displayFailed = _joined = _stopRequested = false;
		_displayRow = 0;
		_maxDisplayMs = _firstFrameMs = 0;
		_renderStarted = GetTickCount64();
		_workerError[0] = 0;
		_workerFaultShown = false;
		InterlockedExchange(&_workerFault, 0);
		_displayPixels.Reset();
		_displayBytes.Reset();
		_sourceStamp = Stamp(active);
		_sourceTime = active->GetTime();
		_notificationDirty = false;
		_pixels.Reset();
		InterlockedExchange(&_finished, 0);
		InterlockedExchange(&_frameReady, 0);
		InterlockedExchange(&_samplesDone, 0);
		_thread = maxon::ThreadRef::Create(
			[this]() -> maxon::Result<void>
			{
				finally
				{
					InterlockedExchange(&_finished, 1);
					SpecialEventAdd(kCinecyclesPreviewEventId);
				};
				client::Options options{};
				options.executable = _executable;
				options.resources = _directory;
				options.incremental = true;
				options.context = this;
				if (!Next(this, options))
				{
					_result = client::Result::ProtocolFailed;
					return maxon::OK;
				}
				options.progressive = true;
				options.revision_progress = Progress;
				options.transport_trace = TransportPhase;
				options.cancelled = Cancel;
				options.frame = Frame;
				options.revision_frame = RevisionFrame;
				// Capture mode before this thread starts; controls cannot change it while running.
				options.next = Next;
				options.changed = Changed;
				options.applied = Applied;
				options.validated = Validated;
				options.scene_frame = SceneFrame;
				options.wait_changes = WaitChanges;
				options.error = WorkerError;
				options.identity = WorkerIdentity;
                options.diagnostic = WorkerDiagnostic;
				options.context = this;
				_result = client::Run(options);
				return maxon::OK;
			}) iferr_return;
		if (!_prepare.Start(_displayConverter))
			return false;
		InterlockedExchange(&_acceptCallbacks, 1);
		iferr (_thread.Start())
		{
			InterlockedExchange(&_acceptCallbacks, 0);
			_prepare.Shutdown();
			return false;
		}
		_pending = true;
		_suppressFrames = false;
		_cameraObserved = false;
		_lastScenePoll = _lastMotionPoll = _lastRedrawProbe = 0;
		_displayBudget = preview::PresentationBudget{};
		// Establish observation baseline now, not on the first drag Draw.
		ReadCamera(active, active->GetRenderBaseDraw(), false);
		Controls(true);
		SetTimer(30);
		SetString(kStatus, "Cycles rendering..."_s);
		return true;
	}

	void ReadCamera(BaseDocument *document, BaseDraw *view, Bool invalidate)
	{
		UChar values[kPreviewCameraBytes]{};
		UInt64 identity = 0;
		String reason;
		BaseDraw *resolvedView = nullptr;
		if (!ReadPreviewCameraState(document, _width, _height, values, identity, _finalCamera,
				&reason, nullptr, &resolvedView))
		{
			if (invalidate)
				RequireReload(reason);
			return;
		}
		view = resolvedView; // Render View or the explicitly resolved Active View fallback.
		Bool changed = !_cameraObserved || view != _cameraView || identity != _cameraIdentity;
		UInt64 fingerprint = 14695981039346656037ull;
		for (Int32 i = 0; i < kPreviewCameraBytes; ++i)
		{
			changed = changed || values[i] != _cameraValues[i];
			fingerprint = (fingerprint ^ UInt64(values[i])) * 1099511628211ull;
		}
		if (!changed)
			return;
		CopyMem(values, _cameraValues, kPreviewCameraBytes);
		_cameraView = view;
		_cameraIdentity = identity;
		_cameraFingerprint = fingerprint;
		_cameraObserved = true;
		++_cameraGeneration;
		Trace(kTraceCameraObserved, view, 1, _revision, 0, _cameraGeneration, _cameraFingerprint);
		if (invalidate)
			RequireReload("Camera changed; camera deltas are not connected in this foundation slice."_s);
	}
	Bool ReadQuality(BaseDocument *document, delta::Quality& quality)
	{
		if(GeIsMainThreadAndNoDrawThread())SyncRenderControls(document);
		Int32 divisor = 1, samples = 32, device = 0, edge = 192, interactiveSamples = 4;
		GetInt32(kScale, divisor);
		GetInt32(kSamples, samples); samples = EffectiveIprSamples(document, samples);
		GetInt32(kDevice, device);
		GetInt32(kInteractiveEdge, edge);
		GetInt32(kInteractiveSamples, interactiveSamples);
		Int32 inputResolution = 0;
		GetInt32(kInputResolution, inputResolution);
		RenderData *data = document->GetActiveRenderData();
		if (!data)
			return false;
		const Float x = lux::Real(*data, RDATA_XRES, 640), y = lux::Real(*data, RDATA_YRES, 360);
		if ((divisor != 1 && divisor != 2 && divisor != 4 && divisor != 8) ||
				!(x > 0 && x <= 1000000 && y > 0 && y <= 1000000) || samples < 1 || samples > 1048576)
			return false;
		_width = Max(1, Int32(x / divisor + 0.5));
		_height = Max(1, Int32(y / divisor + 0.5));
		if (Int64(_width) * _height > 16777216)
			return false;
		quality.width = unsigned(_width);
		quality.height = unsigned(_height);
		quality.samples = unsigned(samples);
		quality.device = unsigned(device);
		quality.edge = unsigned(edge);
		quality.interactiveSamples = unsigned(interactiveSamples);
		quality.fullResolutionDuringInput = inputResolution == 1 ? 1u : 0u;
		return true;
	}
	void Observe(Int32 source)
	{
		if (InterlockedCompareExchange(&_workerFault, 0, 0) || !_live || !_sourceDocument || _capturing || _reloadRequested || _stopRequested)
			return;
		const ULONGLONG now = GetTickCount64();
		const Bool motionOnly = source == 1 || !GeIsMainThreadAndNoDrawThread();
		auto& lastPoll = motionOnly ? _lastMotionPoll : _lastScenePoll;
		if (now - lastPoll < 80)
			return;
		lastPoll = now;
		BaseDocument *active = GetActiveDocument();
		if (active != _sourceDocument)
		{
			RequestStop(StopReason::DocumentChanged);
			SetString(kStatus, "Document changed; stopping its IPR."_s);
			return;
		}
		if (_life.state == preview::State::ReloadRequired || _life.state == preview::State::Failed)
			return;
		GetBool(kLive, _monitor);
		delta::Quality quality;
		if (!ReadQuality(active, quality))
		{
			RequireReload("Render settings are outside supported ranges."_s);
			return;
		}
		_mailbox.SetQuality(quality); // A busy mailbox is retried on the next observation.
		if (_monitor)
		{
			ReadCamera(active, active->GetRenderBaseDraw(), false);
			const IncrementalStats before = GetIncrementalStats(_incremental);
			String error;
			if (!PollIncrementalScene(_incremental, active, _width, _height, _finalCamera, error, motionOnly))
			{
				TraceCaptureFailure(error);
				RequireReload(error);
				return;
			}
			const IncrementalStats after = GetIncrementalStats(_incremental);
			if (after.materialCaptures != before.materialCaptures)
				Trace(kTraceMaterialCapture, nullptr, 0, _revision, Int32(after.materialCaptures - before.materialCaptures));
			if (after.readBarriers != before.readBarriers)
				Trace(kTraceSceneReadBarrier, nullptr, 0, _revision, Int32(after.readBarriers - before.readBarriers));
			if (after.motionPolls != before.motionPolls)
				Trace(kTraceMotionPoll, nullptr, 0, _revision, Int32(after.motionPolls - before.motionPolls));
			Trace(kTraceRegistry,
						active->GetRenderBaseDraw(),
						1,
						_revision,
						Int32(after.checked - before.checked),
						_cameraGeneration,
						_cameraFingerprint);
			if (after.geometry != before.geometry)
				Trace(kTraceGeometryCapture, nullptr, 0, _revision, Int32(after.geometry - before.geometry));
			if (after.cacheRebuilds != before.cacheRebuilds)
				Trace(kTraceCacheRebuild, nullptr, 0, _revision, Int32(after.cacheRebuilds - before.cacheRebuilds));
			if (after.retiredSurfaces != before.retiredSurfaces)
				Trace(kTraceGeometryRetire, nullptr, 0, _revision, Int32(after.retiredSurfaces - before.retiredSurfaces));
			if (after.pendingGeometry != before.pendingGeometry)
				Trace(kTraceGeometryWaiting, nullptr, 0, _revision, Int32(after.pendingGeometry));
			if (after.topologyChanges != before.topologyChanges)
				Trace(kTraceTopology, nullptr, 0, _revision, Int32(after.topologyChanges - before.topologyChanges));
		}
		else if (!motionOnly && GetIncrementalStats(_incremental).pendingImages)
		{
			// Complete the initial file load even with Live IPR monitoring off;
			// this path reads no camera, transforms, geometry or assignments.
			String error;
			if (!PollIncrementalImageResources(_incremental, error))
			{
				TraceCaptureFailure(error);
				RequireReload(error);
				return;
			}
		}
		if (_prepare.Failed())
		{
			RequireReload("Display preparation failed; Reload Scene is required."_s);
			return;
		}
		if (_mailbox.Failed())
		{
			RequireReload(_mailbox.FailureReason()==2
				? "Scene is too large for one IPR transfer (over 1 GB of geometry/attributes). Hide heavy objects or reduce polygons, then Reload Scene."_s
				: (_mailbox.FailureReason()==3 ? "Worker acknowledgement did not match the sent scene; Reload Scene."_s : "Delta transport state is invalid (allocation failed)."_s));
			return;
		}
		if (_mailbox.HasSceneChanges())
			_life.BeginApply();
		ShowState();
		_notificationDirty = false;
		Trace(kTraceObserve,
					active->GetRenderBaseDraw(),
					1,
					_revision,
					source,
					_cameraGeneration,
					_cameraFingerprint);
	}
	void PumpWorkerFault()
	{
		if (!GeIsMainThreadAndNoDrawThread() || _workerFaultShown || InterlockedCompareExchange(&_workerFault, 0, 0) != 2)
			return;
		_workerFaultShown = true;
		_live = false;
		_suppressFrames = true;
		_life.Fail();
		SetString(kStatus, String("Cycles: ") + String(_workerError) + String(". Reload Scene to retry."));
		ShowState();
		Controls(_pending);
	}
	void ConsumeAck()
	{
		if (!AcceptCallbacks())
		{
			InterlockedExchange(&_ackReady, 0);
			return;
		}
		const int validation = _mailbox.ValidationResult();
		if (validation < 0)
			RequireReload("State validation failed; see console. Reload Scene is required."_s);
		else if (validation == 1)
			SetString(kStatus, "Validation passed: native Cycles state matches a fresh full export."_s);
		else if (validation == 2)
			SetString(kStatus, "Scene changed after reference capture. Retry validation when idle."_s);
		if (InterlockedExchange(&_ackReady, 0) && AcceptCallbacks())
		{
			_revision = UInt64(InterlockedCompareExchange64(&_ackRender, 0, 0));
			_life.WorkerApplied();
			if (_mailbox.HasSceneChanges())
				_life.BeginApply();
			ShowState();
		}
	}
	void PumpPresentation()
	{
		if (InterlockedCompareExchange(&_workerFault, 0, 0) || !_pending || _suppressFrames || _stopRequested || _displayFailed ||
				(!_displayActive && !_prepare.Ready()))
			return;
		const ULONGLONG start = MonotonicUs();
		const ULONGLONG allowance = _displayBudget.Remaining(start, MouseHeld());
		if (!allowance)
			return;
		const Bool ok = Publish(allowance);
		const ULONGLONG spent = MonotonicUs() - start;
		_displayBudget.Charge(spent); // Shared by every Draw and Timer invocation.
		_maxDisplayMs = Max(_maxDisplayMs, (spent + 999) / 1000);
		Trace(kTraceBudgetSlice,
					nullptr,
					0,
					_displayRevision,
					Int32(Min(spent, 2147483647ull)),
					0,
					0,
					_displaySequence,
					_life.epoch,
					_displayBudget.windowStart,
					_displayBudget.spentUs);
		if (spent > allowance)
			Trace(kTraceBudgetOverrun,
						nullptr,
						0,
						_displayRevision,
						Int32(Min(spent - allowance, 2147483647ull)),
						0,
						0,
						_displaySequence);
		if (!ok)
		{
			_displayFailed = true;
			_displayActive = false;
			_suppressFrames = true;
			_life.Fail();
			if (_thread)
				_thread.Cancel();
			_prepare.StopAsync();
			SetString(kStatus, "Preview conversion failed. Reload Scene to retry."_s);
			ShowState();
		}
	}
	void Service(Int32 source)
	{
		if (!GeIsMainThread() || _inTick || _capturing)
			return;
		_inTick = true;
		finally
		{
			_inTick = false;
		};
		CheckDocumentIdentity();
		PumpWorkerFault();
		ConsumeAck();
		Observe(source);
		PumpPresentation();
	}
	void StartExplicit()
	{
        // Reject UI ownership conflicts before changing this backend lifecycle.
        if(OtherPreviewActive(PreviewRoute::Legacy)) {
            SetString(kStatus,"Stop the other IPR panel before starting this one."_s);return;
        }
		GetBool(kLive, _monitor);
		_live = true;
		GetInt32(kCameraMode, _cameraModeValue);
		_finalCamera = _cameraModeValue == 1;
		_reloadRequested = _stopRequested = false;
		_stopReason = StopReason::None;
		_stopSince = _lastStopReport = 0;
		if (!Begin())
		{
			String reason;
			GetString(kStatus, reason);
			if (reason.IsEmpty()) reason = String("Preview failed during ") + String(_captureStage);
			FeedbackContext failure;
			if (BaseDocument *active = GetActiveDocument()) failure.document = active->GetDocumentName().GetString();
			failure.epoch = _life.epoch;
			Feedback(FeedbackLevel::Error, "capture.error"_s, String(_captureStage) + String(": ") + reason, failure);
			if (!_pending)
				Feedback(FeedbackLevel::Info, "worker.identity"_s, "worker=not started (scene preparation failed)"_s, failure);
			TraceCaptureFailure(String("Preview stage=") + String(_captureStage) + String("\n") + reason);
			_live = false;
			InterlockedExchange(&_acceptCallbacks, 0);
			_sessionDocument = nullptr;
			_life.Fail();
			if (_pending)
			{
				// A late Begin error can occur after transport startup. Retain both
				// jobs and their scene until the common asynchronous drain joins them.
				RequestStop(StopReason::Failure);
				SetString(kStatus, reason);
				return;
			}
			_thread = nullptr; // Created but not started; no callbacks can be outstanding.
			ReleaseScene();
			_sourceDocument = nullptr;
			ShowState();
			Controls(false);
			SetTimer(0);
			SaveTrace();
		}
	}
	Int32 _cameraModeValue = 0;

public:
 Bool BackendBusy() const {return _pending || _capturing || bool(_thread);}
 Bool StopForFinal(){if(_pending){Command(kStop,BaseContainer());DrainCompletion();}return !_pending&&!_capturing&&!_thread;}
 void SyncRenderControls(BaseDocument* doc){auto* p=FindRenderSettings(doc);render::Settings s;{BaseContainer defaults;if(!p)InitRenderSettings(defaults);if(!ReadRenderSettings(p?p->GetDataInstanceRef():defaults,true,0,s,false))return;}SetInt32(kSamples,s.i(render::Samples),1,1048576);SetInt32(kDevice,p?p->GetDataInstanceRef().GetInt32(CC_DEVICE,1):1);const Int32 scale=p?p->GetDataInstanceRef().GetInt32(CC_PREVIEW_SCALE,50):50;SetInt32(kScale,scale<=13?8:scale<=25?4:scale<=50?2:1);if(p){const auto& bc=p->GetDataInstanceRef();SetInt32(kInteractiveEdge,bc.GetInt32(kInteractiveEdgeId,192));SetInt32(kInteractiveSamples,bc.GetInt32(kInteractiveSamplesId,4));SetInt32(kInputResolution,bc.GetInt32(kInputResolutionId,0));SetInt32(kCameraMode,bc.GetInt32(kIprCameraId,0));_cameraModeValue=bc.GetInt32(kIprCameraId,0);_finalCamera=_cameraModeValue==1;}}
	// Public CommandData subcommands for reproducible tests and scripting. They
	// use the same UI actions; no renderer work occurs in a Python callback.
	Bool Automation(Int32 subid)
	{
		if (subid >= 1 && subid <= 4)
		{
			const Int32 action[4] = { kRender, kStop, kReload, kValidate };
			return Command(action[subid - 1], BaseContainer());
		}
		wchar_t folder[MAX_PATH]{}, path[MAX_PATH]{};
		if (!GetTempPathW(MAX_PATH, folder))
			return false;
		if (subid == 5)
		{
			swprintf_s(path, L"%sCinecycles-preview-%lu.png", folder, GetCurrentProcessId());
			AcquireSRWLockShared(&_area.bitmapLock);
			finally
			{
				ReleaseSRWLockShared(&_area.bitmapLock);
			};
			return _hasFrame &&
						 _area.bitmap->Save(Filename(String(reinterpret_cast<const maxon::Utf16Char *>(path))),
																FILTER_PNG,
																nullptr,
																SAVEBIT::NONE) == IMAGERESULT::OK;
		}
		if (subid == 6)
		{
			if (_clay)
			{
				GePrint("Cyclex: disable Clay render to capture material references."_s);
				return false;
			}
			Bytes legacy, local;
			String error;
			UInt64 generation = 0;
			if (!ExportSnapshot(GetActiveDocument(), nullptr, _width, _height, legacy, error) ||
					!CaptureIncrementalReference(_incremental, _clay, local, generation, error))
			{
				GePrint(error);
				return false;
			}
			for (Int32 i = 0; i < 2; ++i)
			{
				const Bytes& data = i ? local : legacy;
				swprintf_s(
					path, L"%sCinecycles-reference-%lu-%s.bin", folder, GetCurrentProcessId(), i ? L"local" : L"baked");
				HANDLE file = CreateFileW(
					path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
				if (file == INVALID_HANDLE_VALUE)
					return false;
				DWORD written = 0;
				const Bool ok = WriteFile(file, data.GetFirst(), DWORD(data.GetCount()), &written, nullptr) &&
												written == DWORD(data.GetCount());
				CloseHandle(file);
				if (!ok)
					return false;
			}
			return true;
		}
		if (subid == 7)
		{
			swprintf_s(path, L"%sCinecycles-state-%lu.txt", folder, GetCurrentProcessId());
			FILE *file = nullptr;
			if (_wfopen_s(&file, path, L"wb") || !file)
				return false;
			String status;
			GetString(kStatus, status);
			auto utf8 = status.GetCStringCopy(STRINGENCODING::UTF8);
			fprintf(file,
							"build=%s\nepoch=%llu\nscene=%llu\nrender=%llu\nbitmap_scene=%llu\nbitmap_render=%"
							"llu\nsequence=%llu\npending=%d\nstate=%d\n",
							CINECYCLES_BUILD_ID,
							_life.epoch,
							UInt64(InterlockedCompareExchange64(&_ackScene, 0, 0)),
							_revision,
							_area.bitmapSceneRevision,
							_area.bitmapRevision,
							_area.bitmapSequence,
							Int32(_pending),
							Int32(_life.state));
			if (utf8)
			{
				fprintf(file, "status=%s\n", utf8);
				DeleteMem(utf8);
			}
			fclose(file);
			return true;
		}
		return false;
	}
	void TraceViewport(BaseDocument *, BaseDraw *view, Int32 selected)
	{
		// The hook can service the bound Render View from another visible viewport.
		// It never changes the source camera to the view that happened to call Draw.
		Trace(kTraceViewDraw, view, selected, _revision, 0, _cameraGeneration, _cameraFingerprint);
		Service(1);
		if (!_pending || !_live || !IsOpen() || !MouseHeld())
			return;
		const ULONGLONG now = GetTickCount64();
		if (now - _lastRedrawProbe >= 100)
		{
			_lastRedrawProbe = now;
			Trace(kTraceRedrawRequest, view, selected, _revision, 0, _cameraGeneration, _cameraFingerprint);
			_area.Redraw(false);
		}
	}
	~PreviewDialog()
	{
		Shutdown();
	}
	void Shutdown()
	{
		SaveTrace();
		InterlockedExchange(&_acceptCallbacks, 0);
		_sessionDocument = nullptr;
		_live = false;
		_reloadRequested = false;
		_life.Stop();
		_sourceDocument = nullptr;
		if (IsOpen())
			SetTimer(0);
		if (_thread)
		{
			if (_thread)
				_thread.Cancel();
			_prepare.StopAsync();
			_thread.Wait();
			_thread = nullptr;
		}
		_pending = false;
		_stopRequested = _displayActive = _suppressFrames = false;
		ReleaseScene();
		_pixels.Reset();
		_displayPixels.Reset();
		_displayBytes.Reset();
		_payload.Reset();
	}
	Bool AskClose() override
	{
		if (_pending)
		{
			_closing = true;
			RequestStop(StopReason::Close);
			return true;
		}
		Shutdown();
		return false;
	}
	Bool CreateLayout() override
	{
        PreviewUiPhase(PreviewRoute::Legacy, "layout.enter");
		SetTitle(String("Cyclex IPR | Build " CINECYCLES_BUILD_ID));
		GroupBegin(100, BFH_SCALEFIT, 5, 0, String(), 0);
		AddButton(kRender, BFH_LEFT, 0, 0, "Start / Render"_s);
		AddButton(kStop, BFH_LEFT, 0, 0, "Stop"_s);
		AddButton(kReload, BFH_LEFT, 0, 0, "↻ Reload Scene"_s);
		AddComboBox(kDevice, BFH_LEFT, 100, 0);
		AddChild(kDevice, 0, "CPU"_s);
		AddChild(kDevice, 1, "OptiX"_s);
		AddCheckbox(kLive, BFH_LEFT, 0, 0, "Live IPR"_s);
		AddButton(kFeedback,BFH_LEFT,0,0,"Cyclex Feedback"_s);
		AddStaticText(102, BFH_LEFT, 0, 0, "Samples"_s, 0);
		AddEditNumberArrows(kSamples, BFH_LEFT, 70, 0);
		AddStaticText(106, BFH_LEFT, 0, 0, "Preview scale"_s, 0);
		AddComboBox(kScale, BFH_LEFT, 70, 0);
		AddChild(kScale, 1, "Full"_s);
		AddChild(kScale, 2, "1/2"_s);
		AddChild(kScale, 4, "1/4"_s);
		AddChild(kScale, 8, "1/8"_s);
		AddButton(kClay, BFH_LEFT, 0, 0, "Clay render: OFF"_s);
		GroupEnd();
		GroupBegin(111, BFH_SCALEFIT, 2, 0, String(), 0);
		AddStaticText(112, BFH_LEFT, 0, 0, "IPR camera"_s, 0);
		AddComboBox(kCameraMode, BFH_LEFT, 180, 0);
		AddChild(kCameraMode, 0, "Render View"_s);
		AddChild(kCameraMode, 1, "Final Camera (Stage)"_s);
		GroupEnd();
		AddStaticText(kCameraSource, BFH_SCALEFIT, 0, 0, String(), 0);
		AddStaticText(kSync, BFH_SCALEFIT, 0, 0, String(), 0);
		GroupBegin(113, BFH_SCALEFIT, 5, 0, String(), 0);
		AddStaticText(116, BFH_LEFT, 0, 0, "During mouse movement"_s, 0);
		AddComboBox(kInputResolution, BFH_LEFT, 190, 0);
		AddChild(kInputResolution, 0, "Progressive resolution"_s);
		AddChild(kInputResolution, 1, "Full preview resolution"_s);
		AddStaticText(114, BFH_LEFT, 0, 0, "Interactive edge"_s, 0);
		AddEditNumberArrows(kInteractiveEdge, BFH_LEFT, 70, 0);
		AddStaticText(115, BFH_LEFT, 0, 0, "Interactive samples"_s, 0);
		AddEditNumberArrows(kInteractiveSamples, BFH_LEFT, 50, 0);
		AddButton(kValidate, BFH_LEFT, 0, 0, "Validate Scene State"_s);
		GroupEnd();
		AddStaticText(kQualityInfo, BFH_SCALEFIT, 0, 0, String(), 0);
		AddStaticText(104, BFH_LEFT, 0, 0, "Cycles worker folder"_s, 0);
		GroupBegin(105, BFH_SCALEFIT, 2, 0, String(), 0);
		AddEditText(kWorker, BFH_SCALEFIT, 0, 0);
		AddButton(kBrowse, BFH_LEFT, 0, 0, "Browse..."_s);
		GroupEnd();
		// Visible roadmap controls only; they never enter render options or scene IPC.
		GroupBegin(107, BFH_SCALEFIT, 6, 0, String(), 0);
		AddCheckbox(CC_FUTURE_PREVIEW_DENOISE, BFH_LEFT, 0, 0, "[X] Denoising"_s);
		AddStaticText(108, BFH_LEFT, 0, 0, "[X] Noise threshold"_s, 0);
		AddEditNumberArrows(CC_FUTURE_PREVIEW_NOISE, BFH_LEFT, 70, 0);
		AddStaticText(109, BFH_LEFT, 0, 0, "[X] Bounces"_s, 0);
		AddEditNumberArrows(CC_FUTURE_PREVIEW_BOUNCES, BFH_LEFT, 50, 0);
		GroupEnd();
		AddStaticText(110,
									BFH_SCALEFIT,
									0,
									0,
									"[X] Not connected. Full roadmap in Cyclex render settings and tags."_s,
									0);
		AddUserArea(kImage, BFH_SCALEFIT | BFV_SCALEFIT, 640, 360);
		AttachUserArea(_area, kImage);
		AddStaticText(kStatus, BFH_SCALEFIT, 0, 0, String(), 0);
		return true;
	}
	Bool InitValues() override
	{
        PreviewUiPhase(PreviewRoute::Legacy, "init.enter");
		SetBool(kLive, true);
		SetInt32(kDevice, 1);
		SetInt32(kSamples, 1024, 1, 1048576);
		SetInt32(kScale, 1);
		SetInt32(kInteractiveEdge, 192, 64, 2048);
		SetInt32(kInteractiveSamples, 4, 1, 64);
		SetInt32(kInputResolution, 0);
		SetInt32(kCameraMode, 0);
		_cameraModeValue = 0;
		_finalCamera = false;
		SetString(kClay, _clay ? "Clay render: ON"_s : "Clay render: OFF"_s);
		SetBool(CC_FUTURE_PREVIEW_DENOISE, false);
		SetFloat(CC_FUTURE_PREVIEW_NOISE, 0.01);
		SetInt32(CC_FUTURE_PREVIEW_BOUNCES, 12);

		wchar_t directory[16000]{};
		if (runtime::ResolveWorkerFolder(directory, 16000))
			SetString(kWorker, String(reinterpret_cast<const maxon::Utf16Char *>(directory)));
		Controls(_pending);
		ShowState();
		SetString(kStatus, "Start Live IPR. Reload Scene recovers an unsupported or out-of-sync update."_s);
        PreviewUiPhase(PreviewRoute::Legacy, "init.ready");
		return true;
	}
	Bool Command(Int32 id, const BaseContainer&) override
	{
        if (id == kRender || id == kStop || id == kReload) PreviewUiPhase(PreviewRoute::Legacy, "command", id);
		if (id==kFeedback) return OpenFeedback();
		if (id == kBrowse && !_pending)
		{
			Filename folder;
			if (folder.FileSelect(FILESELECTTYPE::ANYTHING, FILESELECT::DIRECTORY, "Select Cycles worker folder"_s))
				SetString(kWorker, folder.GetString());
		}
		if (id == kRender || id == kReload)
		{
			if (_capturing || _reloadRequested || _stopRequested || (id == kRender && _pending))
				return true;
			if (InterlockedCompareExchange(&g_trace.enabled, 0, 0) == 0)
			{
				AcquireSRWLockExclusive(&g_trace.lock);
				g_trace.written = 0;
				ReleaseSRWLockExclusive(&g_trace.lock);
				g_captureErrors = String();
				g_captureErrorsPrinted = g_captureErrorCount = 0;
				InterlockedExchange64(&g_trace.dropped, 0);
				InterlockedExchange(&g_trace.enabled, 1);
			}
			if (_pending)
			{
				RequestStop(StopReason::Reload);
				SetString(kStatus, "Reload requested; waiting asynchronously for old worker to stop..."_s);
			}
			else
			{
				StartExplicit();
			}
		}
		if (id == kClay && !InterlockedCompareExchange(&_workerFault, 0, 0))
		{
			const Bool next = !_clay;
			if (_pending)
			{
				String error;
				_capturing = true;
				const Bool changed = SetIncrementalClay(_incremental, next, error);
				_capturing = false;
				if (!changed)
				{
					TraceCaptureFailure(error);
					RequireReload(error);
					return true;
				}
			}
			_clay = next;
			SetString(kClay, _clay ? "Clay render: ON"_s : "Clay render: OFF"_s);
			PrintMaterialDiagnostics();
			Controls(_pending);
			ShowState();
		}
		if (id == kCameraMode)
		{
			GetInt32(kCameraMode, _cameraModeValue);
			_finalCamera = _cameraModeValue == 1;
			ShowState();
		}
        if((id==kScale||id==kSamples||id==kDevice||id==kInteractiveEdge||id==kInteractiveSamples||id==kInputResolution||id==kCameraMode)&&GeIsMainThreadAndNoDrawThread()){
          if(auto* p=FindRenderSettings(GetActiveDocument())){Int32 value=0;
            if(id==kSamples){GetInt32(kSamples,value);p->GetDataInstanceRef().SetInt32(CC_PREVIEW_SAMPLES,value);}
            if(id==kDevice){GetInt32(kDevice,value);p->GetDataInstanceRef().SetInt32(CC_DEVICE,value);}
            if(id==kScale){GetInt32(kScale,value);p->GetDataInstanceRef().SetInt32(CC_PREVIEW_SCALE,100/Max(1,value));}
            if(id==kInteractiveEdge){GetInt32(kInteractiveEdge,value);p->GetDataInstanceRef().SetInt32(kInteractiveEdgeId,value);}
            if(id==kInteractiveSamples){GetInt32(kInteractiveSamples,value);p->GetDataInstanceRef().SetInt32(kInteractiveSamplesId,value);}
            if(id==kInputResolution){GetInt32(kInputResolution,value);p->GetDataInstanceRef().SetInt32(kInputResolutionId,value);}
            if(id==kCameraMode){GetInt32(kCameraMode,value);p->GetDataInstanceRef().SetInt32(kIprCameraId,value);}
            p->GetDataInstanceRef().SetInt32(kSettingsSchemaId,1);p->SetDirty(DIRTYFLAGS::DATA);
          }
        }
		if (id == kScale || id == kSamples || id == kDevice || id == kInteractiveEdge ||
				id == kInteractiveSamples || id == kInputResolution || id == kCameraMode)
			_lastScenePoll = 0; // Next allowed observer captures settings/camera, never calls Begin.

		if (id == kValidate && _pending && !_stopRequested && !_reloadRequested && !InterlockedCompareExchange(&_workerFault, 0, 0))
		{
			_capturing = true;
			Bytes reference;
			UInt64 generation = 0;
			String error;
			const Bool captured = CaptureIncrementalReference(_incremental, _clay, reference, generation, error);
			_capturing = false;
			if (captured &&
					_mailbox.RequestValidation(reference.GetFirst(), unsigned(reference.GetCount()), generation))
				SetString(kStatus, "Independent reference captured; validating native Cycles nodes..."_s);
			else
				SetString(kStatus,
									error.IsPopulated() ? error : String("Validation capture was busy. Retry when idle."));
		}
		if (id == kStop)
		{
			RequestStop(StopReason::User);
			SetString(kStatus, _pending ? "Stopping Cycles..."_s : "IPR stopped."_s);
			if (!_pending)
			{
				_stopRequested = false;
				Controls(false);
				SetTimer(0);
				SaveTrace();
			}
		}
		return true;
	}
	Bool CoreMessage(Int32 id, const BaseContainer& message) override
 {
  if(id==kCinecyclesFeedbackEventId && GeIsMainThreadAndNoDrawThread())
  {
   FeedbackFlush();SetString(kFeedback,String("Cyclex Feedback (")+String::IntToString(FeedbackWarnings())+String(")"));
   SetDefaultColor(kFeedback,COLOR_TEXT,FeedbackWarnings()?Vector(1,.55,.1):Vector(.8));return true;
  }
		if (id == kCinecyclesPreviewEventId)
		{
			if (!_inTick && !_capturing && GeIsMainThreadAndNoDrawThread())
			{
				_inTick = true;
				finally { _inTick = false; };
				CheckDocumentIdentity();
				PumpWorkerFault();
				ConsumeAck();
				PumpPresentation();
				DrainCompletion();
			}
			return true;
		}
		// Native edit notifications remain hints, never capture/export here.
		if ((id == EVMSG_CHANGE || id == EVMSG_ASYNCEDITORMOVE) && CheckCoreMessage(message))
		{
			_notificationDirty = true;
			Trace(id == EVMSG_CHANGE ? kTraceCoreChange : kTraceCoreMove);
			if (id == EVMSG_ASYNCEDITORMOVE)
				InterlockedIncrement64(&_coreMoves);
		}
		return GeDialog::CoreMessage(id, message);
	}
	void DrainCompletion()
	{
		if (!_pending || !GeIsMainThreadAndNoDrawThread()) return;
		// Poll real job completion even when an early SDK cancellation skipped
		// the lambda and therefore its _finished publication. Never block.
		if (!_joined)
		{
			if (_thread && !_thread.Wait(maxon::Seconds(0)))
			{
				ReportStopWait("transport thread");
				return;
			}
			if (!InterlockedCompareExchange(&_finished, 0, 0))
				_result = (_stopRequested || _reloadRequested) ? client::Result::Cancelled : client::Result::TransportFailed;
			InterlockedExchange(&_acceptCallbacks, 0);
			InterlockedExchange(&_ackReady, 0);
			_thread = nullptr;
			_joined = true;
			Trace(kTraceTransportDone);
		}
		if (!_suppressFrames && !_displayFailed && !_prepare.Failed() && _result == client::Result::Ok &&
				(_displayActive || _prepare.HasPendingFrame()))
			return; // Drain final conversion without freeing its OCIO/clone.
		_prepare.StopAsync();
		if (!_prepare.JoinIfFinished())
		{
			ReportStopWait("display preparation");
			return;
		}
		if (_prepare.Failed()) _displayFailed = true;
		Trace(kTracePreparationDone);
		_pending = false;
		_live = false;
		if (!_stopRequested && !_reloadRequested && _life.state != preview::State::ReloadRequired)
		{
			if (_displayFailed || _result != client::Result::Ok || !_hasFrame)
			{
				_live = false;
				_life.Fail();
				SetString(kStatus, _workerError[0]
					? String("Cycles: ") + String(_workerError) + String(". Reload Scene to retry.")
					: String("Cycles preview failed (transport/result ") + String::IntToString(Int32(_result)) +
					  String("). Reload Scene to retry."));
			}
			else
			{
				SetString(kStatus, "Snapshot ready; automatic scene export is disabled."_s);
			}
		}
		GePrint(String("Cyclex timing ms: clone=") + String::IntToString(Int64(_cloneMs)) +
						String(" export=") + String::IntToString(Int64(_exportMs)) + String(" first-frame=") +
						String::IntToString(Int64(_firstFrameMs)) + String(" max-display-slice=") +
						String::IntToString(Int64(_maxDisplayMs)));
		_displayActive = false;
		ReleaseScene();
		_displayPixels.Reset();
		_displayBytes.Reset();
		_pixels.Reset();
		_payload.Reset();
		InterlockedExchange(&_frameReady, 0);
		Trace(kTraceCleanupDone, nullptr, 0, _revision, Int32(_stopReason));
		const Bool reload = _reloadRequested && GetActiveDocument() == _sessionDocument;
		_sessionDocument = nullptr;
		if (reload)
		{
			StartExplicit(); // Only a previously pressed Reload reaches this branch.
			return;
		}
		if (_stopReason == StopReason::DocumentChanged)
			SetString(kStatus, "Stopped: document changed. Press Start for the active document."_s);
		else if (_stopReason == StopReason::User || _stopReason == StopReason::Close)
			SetString(kStatus, "Cycles stopped."_s);
		_stopRequested = _reloadRequested = false;
		_stopSince = _lastStopReport = 0;
		ShowState();
		Controls(false);
		Trace(kTraceControlsReady);
		if (!_live)
		{
			SetTimer(0);
			SaveTrace();
			if (_closing)
			{
				_closing = false;
				Close();
			}
		}
	}
	void Timer(const BaseContainer&) override
	{
		FeedbackFlush();
		SetString(kFeedback, String("Cyclex Feedback (")+String::IntToString(FeedbackWarnings())+String(")"));
		SetDefaultColor(kFeedback,COLOR_TEXT,FeedbackWarnings()?Vector(1,.55,.1):Vector(.8));
		Trace(kTraceTimer);
		if (_inTick || _capturing || !GeIsMainThreadAndNoDrawThread())
			return;
		PrintCaptureFailures();
		PrintMaterialDiagnostics();
		_inTick = true;
		finally
		{
			_inTick = false;
		};
		InterlockedIncrement64(&_timerTicks);
		CheckDocumentIdentity();
		PumpWorkerFault();
		ConsumeAck();
		Observe(2); // Data/graphs in no-draw context; motion fallback for hidden viewports.
		PumpPresentation();
		DrainCompletion();
	}
};

PreviewDialog *g_dialog = nullptr;
class PreviewEditorProbe final : public SceneHookData
{
public:
	static NodeData *Alloc()
	{
		return NewObjClear(PreviewEditorProbe);
	}
	Bool Draw(BaseSceneHook *node,
						BaseDocument *document,
						BaseDraw *view,
						BaseDrawHelp *helper,
						BaseThread *thread,
						SCENEHOOKDRAW flags) override
	{
		const Bool main = GeIsMainThread();
		const Int32 selected = !main ? -1 : (document && view && view == document->GetRenderBaseDraw() ? 1 : 0);
		if (main && g_dialog)
			g_dialog->TraceViewport(document, view, selected);
		else
			Trace(kTraceViewDraw, view, selected);
        TraceRenderViewTestViewport(document,view,selected,main);
		return SceneHookData::Draw(node, document, view, helper, thread, flags);
	}
};
class PreviewCommand final : public CommandData
{
	PreviewDialog _dialog;

public:
	PreviewCommand()
	{
		g_dialog = &_dialog;
	}
	~PreviewCommand()
	{
		g_dialog = nullptr;
	}
	Bool Execute(BaseDocument *, GeDialog *) override
	{
        PreviewUiPhase(PreviewRoute::Legacy, "open.request");
		return _dialog.Open(DLG_TYPE::ASYNC, kCinecyclesStatusCommandId, -1, -1, 760, 520);
	}
	Bool ExecuteSubID(BaseDocument *document, Int32 subid, GeDialog *parent) override
	{
		if (!_dialog.IsOpen() && !Execute(document, parent))
			return false;
		return _dialog.Automation(subid);
	}
	Bool RestoreLayout(void *secret) override
	{
        PreviewUiPhase(PreviewRoute::Legacy, "restore.request");
		return _dialog.RestoreLayout(kCinecyclesStatusCommandId, 0, secret);
	}
};
}
Bool
RegisterPreview()
{
	return RegisterCommandPlugin(kCinecyclesStatusCommandId,
															 "Cyclex IPR"_s,
															 0,
															 nullptr,
															 "Open the original Cyclex IPR"_s,
															 NewObjClear(PreviewCommand));
}
Bool
RegisterEditorProbe()
{
	return RegisterSceneHookPlugin(kCinecyclesEditorProbeId,
																 "Cyclex Editor Probe"_s,
																 PLUGINFLAG_HIDE,
																 PreviewEditorProbe::Alloc,
																 EXECUTIONPRIORITY_GENERATOR,
																 1);
}
void
ShutdownPreview()
{
	if (g_dialog)
	{
		g_dialog->Shutdown();
		g_dialog->Close();
	}
}
}

namespace cinecycles_legacy {
 Bool BackendBusy() { return g_dialog && g_dialog->BackendBusy(); }
 Bool StopBackendForFinal() { return !g_dialog || g_dialog->StopForFinal(); }

}
