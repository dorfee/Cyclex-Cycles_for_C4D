// SPDX-License-Identifier: GPL-3.0-or-later
// UI patterns: Maxon asynctest.cpp, memstat.cpp and examples_ocio.cpp.
// Scene conversion: existing LuxC4D adaptation in scene_export.cpp.
// See licenses/PROVENANCE.md. No Qt or private Cinema window APIs.
#include "../../core/worker_client.h"
#include "maxon/utilities/undef_win_macros.h"
#include "c4d.h"
#include "c4d_shader.h"
#include "c4d_scenehookdata.h"
#include "ddoc.h"
#include "drendersettings.h"
#include "maxon/thread.h"
#include "plugin_ids.h"
#include "scene_bridge.h"
#include "build_version.h"
#include "../res/description/cc_future_ids.h"
#include "lux_parameter_access.h"

namespace cinecycles
{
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

Bool MouseHeld()
{
	return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 ||
		(GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0 ||
		(GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
}

// Diagnostic ring. No file/console output from C4D's drawing path.
constexpr Int32 kTraceViewDraw = 1, kTraceTimer = 2, kTracePanelDraw = 3, kTraceCoreMove = 4;
constexpr Int32 kTraceRedrawRequest = 5, kTraceQueue = 6, kTraceTransportNext = 7;
constexpr Int32 kTraceFrame = 8, kTraceProgress = 9;
constexpr Int32 kTraceIpcSendStart = 10, kTraceIpcSendDone = 11;
constexpr Int32 kTraceCameraObserved = 12, kTraceCaptureBegin = 13, kTraceSnapshotReady = 14;
constexpr Int32 kTraceBitmapCommit = 15, kTracePublishSliceBegin = 16, kTracePublishSliceEnd = 17;
const char *TraceName(Int32 kind)
{
	switch (kind)
	{
		case kTraceViewDraw: return "view_draw";
		case kTraceTimer: return "dialog_timer";
		case kTracePanelDraw: return "panel_draw";
		case kTraceCoreMove: return "editor_move";
		case kTraceRedrawRequest: return "panel_redraw_request";
		case kTraceQueue: return "full_snapshot_queued";
		case kTraceTransportNext: return "transport_next";
		case kTraceFrame: return "host_frame_received";
		case kTraceProgress: return "host_progress";
		case kTraceIpcSendStart: return "start_render_send_begin";
		case kTraceIpcSendDone: return "start_render_send_end";
		case kTraceCameraObserved: return "camera_observed";
		case kTraceCaptureBegin: return "capture_begin";
		case kTraceSnapshotReady: return "snapshot_ready";
		case kTraceBitmapCommit: return "bitmap_commit";
		case kTracePublishSliceBegin: return "publish_slice_begin";
		case kTracePublishSliceEnd: return "publish_slice_end";
		default: return "unknown";
	}
}
struct TraceEntry
{
	ULONGLONG ms = 0;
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
	volatile LONG64 dropped = 0;
};
TraceRing g_trace;

Int32 WinButtons()
{
	return ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0) |
		((GetAsyncKeyState(VK_MBUTTON) & 0x8000) ? 2 : 0) |
		((GetAsyncKeyState(VK_RBUTTON) & 0x8000) ? 4 : 0);
}
Int32 SdkButtons()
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
void Trace(Int32 kind, BaseDraw *view = nullptr, Int32 selected = 0,
	UInt64 revision = 0, Int32 detail = 0, UInt64 cameraGeneration = 0,
	UInt64 cameraFingerprint = 0, UInt64 frameSequence = 0)
{
	if (InterlockedCompareExchange(&g_trace.enabled, 0, 0) == 0)
		return;
	TraceEntry entry;
	entry.ms = GetTickCount64();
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
void SaveTrace()
{
	if (InterlockedExchange(&g_trace.enabled, 0) == 0)
		return;
	wchar_t temp[MAX_PATH]{}, path[MAX_PATH]{};
	const DWORD length = GetTempPathW(MAX_PATH, temp);
	if (!length || length >= MAX_PATH ||
		swprintf_s(path, L"%sCinecycles-IPR-%lu-%llu.csv", temp, GetCurrentProcessId(), GetTickCount64()) < 0)
		return;
	HANDLE file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return;
	const char header[] = "ms,kind,thread,main,view,selected,win_buttons,sdk_buttons,revision,detail,"
		"camera_generation,camera_fingerprint,frame_sequence,kind_name\r\n";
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
		char line[384]{};
		const int size = sprintf_s(line, "%llu,%d,%lu,%d,%llu,%d,%d,%d,%llu,%d,%llu,%llu,%llu,%s\r\n",
			entry.ms, entry.kind, entry.thread, entry.mainThread, entry.view,
			entry.selectedView, entry.winButtons, entry.sdkButtons, entry.revision, entry.detail,
			entry.cameraGeneration, entry.cameraFingerprint, entry.frameSequence, TraceName(entry.kind));
		if (size > 0)
			WriteFile(file, line, DWORD(size), &count, nullptr);
	}
	CloseHandle(file);
	GePrint(String("Cinecycles IPR trace saved: ") +
		String(reinterpret_cast<const maxon::Utf16Char *>(path)) +
		String("; dropped=") + String::IntToString(InterlockedCompareExchange64(&g_trace.dropped, 0, 0)));
}

// Owned exclusively by the main thread. Only DrawMsg calls drawing APIs.
class PreviewArea final : public GeUserArea
{
public:
	AutoAlloc<BaseBitmap> bitmap;
	UInt64 bitmapRevision = 0, bitmapSequence = 0;
	Bool GetMinSize(Int32& w, Int32& h) override
	{
		w = 320;
		h = 200;
		return true;
	}
	void DrawMsg(Int32, Int32, Int32, Int32, const BaseContainer&) override
	{
		Trace(kTracePanelDraw, nullptr, 0, bitmapRevision, 0, 0, 0, bitmapSequence);
		OffScreenOn();
		SetClippingRegion(0, 0, GetWidth() - 1, GetHeight() - 1);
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

class PreviewDialog final : public GeDialog
{
	PreviewArea _area;
	AutoAlloc<BaseBitmap> _backBitmap;
	maxon::ThreadRef _thread;
	Bytes _payload;
	Bytes _queued, _sending; // Main->transport mailbox; newest complete snapshot wins.
	SRWLOCK _updateLock = SRWLOCK_INIT;
	volatile LONG _updateReady = 0;
	volatile LONG64 _wantedRevision = 0;
	UInt64 _revision = 0;
	Bool _inTick = false, _capturing = false;
	maxon::BaseArray<Float32> _pixels, _displayPixels;
	OcioConverter *_ocio = nullptr; // Owned and used only on the main thread.
	maxon::BaseArray<Vector> _colorRow;
	maxon::BaseArray<UChar> _byteRow;
	Bool _hasFrame = false;
	Bool _displayActive = false, _displayFailed = false, _joined = false, _stopRequested = false;
	Int32 _displayRow = 0;
	ULONGLONG _lastScenePoll = 0;
	ULONGLONG _lastEditorMove = 0;
	ULONGLONG _lastCaptureTick = 0;
	ULONGLONG _lastRedrawProbe = 0;
	// Main-thread camera observation; independent of render/transport revision.
	ULONGLONG _lastCameraObservation = 0;
	UInt64 _cameraGeneration = 0, _cameraFingerprint = 0, _cameraIdentity = 0;
	BaseDraw *_cameraView = nullptr; // Identity only, never dereferenced later.
	UChar _cameraValues[56]{};
	Bool _cameraObserved = false;
	// Frame metadata follows the same ownership exchange as its pixel buffer.
	UInt64 _receivedSequence = 0, _pixelRevision = 0, _pixelSequence = 0;
	UInt64 _displayRevision = 0, _displaySequence = 0;
	volatile LONG64 _coreMoves = 0, _timerTicks = 0;
	ULONGLONG _cloneMs = 0, _exportMs = 0, _maxDisplayMs = 0, _firstFrameMs = 0, _renderStarted = 0;
	BaseDocument *_scene = nullptr; // Main-thread clone, never read by the worker thread.
	PreviewSceneCache *_sceneCache = nullptr;
	Bool _reusedGeometry = false;
	wchar_t _directory[16000]{};
	wchar_t _executable[16384]{};
	Int32 _width = 0, _height = 0;
	client::Result _result = client::Result::LaunchFailed;
	volatile LONG _finished = 0;
	volatile LONG _frameReady = 0, _samplesDone = 0, _samplesTotal = 0;
	SRWLOCK _pixelLock = SRWLOCK_INIT;
	Bool _pending = false;
	Bool _clay = false;
	Bool _live = false, _restart = false;
	BaseDocument *_sourceDocument = nullptr; // Identity comparison only; never retained for worker access.
	UInt32 _sourceStamp = 0, _changedAt = 0, _firstChangeAt = 0;
	BaseTime _sourceTime;
	static UInt32 Stamp(BaseDocument *doc)
	{
		UInt32 stamp =
			doc->GetHDirty(HDIRTYFLAGS::OBJECT | HDIRTYFLAGS::OBJECT_MATRIX | HDIRTYFLAGS::OBJECT_HIERARCHY |
										 HDIRTYFLAGS::TAG | HDIRTYFLAGS::MATERIAL | HDIRTYFLAGS::SHADER | HDIRTYFLAGS::ANIMATION |
										 HDIRTYFLAGS::RENDERSETTINGS | HDIRTYFLAGS::VP);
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

	static bool Cancel(void *)
	{
		return maxon::ThreadRef::IsCurrentThreadCancelled();
	}
	static void TransportPhase(void *, unsigned phase, unsigned long long revision)
	{
		Trace(phase == 1 ? kTraceIpcSendStart : kTraceIpcSendDone,
			nullptr, 0, UInt64(revision));
	}
	static bool Changed(void *context)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		return InterlockedCompareExchange(&self._updateReady, 0, 0) != 0;
	}
	static bool Next(void *context, client::Options& options)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		Bytes retired;
		if (!TryAcquireSRWLockExclusive(&self._updateLock))
			return false;
		const Bool ready = InterlockedExchange(&self._updateReady, 0) != 0;
		if (ready)
		{
			maxon::Swap(self._queued, self._sending);
			maxon::Swap(self._queued, retired);
		}
		ReleaseSRWLockExclusive(&self._updateLock);
		if (!ready)
			return false;
		options.payload = self._sending.GetFirst();
		options.payload_size = unsigned(self._sending.GetCount());
		options.revision = client::Get64(options.payload);
		options.width = client::Get32(options.payload + 8);
		options.height = client::Get32(options.payload + 12);
		Trace(kTraceTransportNext, nullptr, 0, options.revision);
		// Initial capture is no longer referenced after the first replacement.
		// Main thread does not touch it while the transport is running.
		self._payload.Reset();
		return true;
	}
	static void Progress(void *context, unsigned samples, unsigned total, unsigned long long revision)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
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
		iferr_scope_handler
		{
			return false;
		};
		auto& self = *static_cast<PreviewDialog *>(context);
		if (!pixels)
			return false;
		const UInt64 sequence = ++self._receivedSequence; // Transport thread only.
		Trace(kTraceFrame, nullptr, 0, UInt64(revision), 0, 0, 0, sequence);
		if (revision &&
				revision != static_cast<UInt64>(InterlockedCompareExchange64(&self._wantedRevision, 0, 0)))
			return true; // Consume/ack a stale frame without displaying it.
		// Copy into privately owned storage; the UI never waits for this full-frame copy.
		maxon::BaseArray<Float32> replacement;
		replacement.Resize(Int(width) * height * 4) iferr_return;
		for (unsigned y = 0; y < height; ++y)
		{
			if (Cancel(nullptr))
				return false;
			CopyMem(pixels + Int(y) * width * 4,
							replacement.GetFirst() + Int(y) * width * 4,
							Int(width) * 4 * sizeof(Float32));
		}
		AcquireSRWLockExclusive(&self._pixelLock);
		if (!revision ||
				revision == static_cast<UInt64>(InterlockedCompareExchange64(&self._wantedRevision, 0, 0)))
		{
			maxon::Swap(self._pixels, replacement);
			self._pixelRevision = UInt64(revision);
			self._pixelSequence = sequence;
			InterlockedExchange(&self._frameReady, 1);
		}
		ReleaseSRWLockExclusive(&self._pixelLock);
		return true;
	}
	void Controls(Bool busy)
	{
		Enable(kRender, !busy && !_live && !_restart);
		Enable(kStop, busy || _live || _restart);
		Enable(kLive, !busy && !_live && !_restart);
		busy = busy || _live || _restart;
		Enable(kDevice, !busy);
		Enable(kSamples, !busy);
		Enable(kScale, !busy || _sourceDocument != nullptr);
		Enable(kClay, !busy || _sourceDocument != nullptr);
		Enable(kWorker, !busy);
		Enable(kBrowse, !busy);
		Enable(CC_FUTURE_PREVIEW_DENOISE, false);
		Enable(CC_FUTURE_PREVIEW_NOISE, false);
		Enable(CC_FUTURE_PREVIEW_BOUNCES, false);
	}
	void ReleaseScene()
	{
		FreePreviewSceneCache(_sceneCache);
		DeleteObj(_ocio);
		BaseDocument::Free(_scene);
	}
	Bool Publish()
	{
		iferr_scope_handler
		{
			return false;
		};
		const ULONGLONG displayStarted = GetTickCount64();
		if (!_displayActive)
		{
			// Only the ownership exchange is locked. Convert a bounded number of rows per tick.
			// Blender draw path uses try_lock: defer this tick instead of waiting.
			if (!TryAcquireSRWLockExclusive(&_pixelLock))
				return true;
			const Bool ready = InterlockedExchange(&_frameReady, 0) != 0;
			if (ready)
			{
				maxon::Swap(_pixels, _displayPixels);
				_displayRevision = _pixelRevision;
				_displaySequence = _pixelSequence;
			}
			ReleaseSRWLockExclusive(&_pixelLock);
			if (!ready)
				return _hasFrame;
			if (!_scene || !_area.bitmap || !_backBitmap || _displayPixels.GetCount() != Int(_width) * _height * 4)
				return false;
			if ((_backBitmap->GetBw() != _width || _backBitmap->GetBh() != _height) &&
					_backBitmap->Init(_width, _height, 24) != IMAGERESULT::OK)
				return false;
			_colorRow.Resize(_width) iferr_return;
			_byteRow.Resize(Int(_width) * 3) iferr_return;
			_displayRow = 0;
			_displayActive = true;
		}
		Trace(kTracePublishSliceBegin, nullptr, 0, _displayRevision, _displayRow, 0, 0, _displaySequence);
		finally
		{
			Trace(kTracePublishSliceEnd, nullptr, 0, _displayRevision, _displayRow, 0, 0, _displaySequence);
		};
		for (; _displayRow < _height;)
		{
			const Int32 y = _displayRow;
			for (Int32 x = 0; x < _width; ++x)
			{
				const Float32 *p = _displayPixels.GetFirst() + (Int(y) * _width + x) * 4;
				_colorRow[x] = Vector(p[0], p[1], p[2]);
			}
			if (_ocio)
			{
				// Ready Maxon bulk API: two calls per scanline instead of per pixel.
				_ocio->TransformColors(
					_colorRow.GetFirst(), _width, COLORSPACETRANSFORMATION::OCIO_LINEAR_TO_RENDERING);
				_ocio->TransformColors(
					_colorRow.GetFirst(), _width, COLORSPACETRANSFORMATION::OCIO_RENDERING_TO_VIEW);
			}
			else
			{
				BasicTransformColors(_colorRow.GetFirst(), _width, COLORSPACETRANSFORMATION::LINEAR_TO_SRGB);
			}
			for (Int32 x = 0; x < _width; ++x)
			{
				const Vector& color = _colorRow[x];
				for (Int32 channel = 0; channel < 3; ++channel)
				{
					const Float value = color[channel];
					if (!(value > -1.0e30 && value < 1.0e30))
						return false;
					_byteRow[x * 3 + channel] = UChar(Clamp01(value) * 255.0 + 0.5);
				}
			}
			if (!_backBitmap->SetPixelCnt(0, y, _width, _byteRow.GetFirst(), 3, COLORMODE::RGB, PIXELCNT::NONE))
				return false;
			++_displayRow;
			if (_displayRow < _height && GetTickCount64() - displayStarted >= 4)
			{
				_maxDisplayMs = Max(_maxDisplayMs, GetTickCount64() - displayStarted);
				return true; // Yield to Cinema input/viewport; resume on the next timer event.
			}
		}
		BaseBitmap *previous = _area.bitmap.Disconnect();
		_area.bitmap.Assign(_backBitmap.Disconnect());
		_backBitmap.Assign(previous);
		_area.bitmapRevision = _displayRevision;
		_area.bitmapSequence = _displaySequence;
		Trace(kTraceBitmapCommit, nullptr, 0, _displayRevision, 0, 0, 0, _displaySequence);
		_area.Redraw();
		_hasFrame = true;
		_displayActive = false;
		_maxDisplayMs = Max(_maxDisplayMs, GetTickCount64() - displayStarted);
		if (!_firstFrameMs)
		{
			_firstFrameMs = GetTickCount64() - _renderStarted;
			if (_live)
				SetString(kStatus, "Live IPR active; scene edits update the current Cycles session."_s);
		}
		return true;
	}
	Bool Begin()
	{
		if (_capturing)
			return false;
		_capturing = true;
		struct CaptureGuard
		{
			Bool& active;
			~CaptureGuard()
			{
				active = false;
			}
		} captureGuard{ _capturing };
		iferr_scope_handler
		{
			if (_thread)
				_thread.Cancel();
			_live = _restart = false;
			if (!_pending)
				ReleaseScene();
			Controls(_pending);
			SetString(kStatus, "Could not allocate or start preview."_s);
			return false;
		};
		const Bool updating = _pending && _live;
		if (_pending && !updating)
			return false;
		BaseDocument *active = GetActiveDocument();
		if (!active)
		{
			SetString(kStatus, "Open a scene first."_s);
			return false;
		}
		if (!updating)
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
		}
		Int32 samples = 32, device = 0, divisor = 1;
		GetInt32(kScale, divisor);
		GetInt32(kSamples, samples);
		GetInt32(kDevice, device);
		if (samples < 1 || samples > 4096 || device < 0 || device > 1)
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
		const ULONGLONG exportStarted = GetTickCount64();
		Trace(kTraceCaptureBegin, nullptr, 0, _revision + 1, 0, _cameraGeneration, _cameraFingerprint);
		Bytes snapshot;
		_reusedGeometry =
			updating && RefreshPreviewSnapshot(_sceneCache, active, _width, _height, _clay, snapshot);
		_cloneMs = 0;
		if (!_reusedGeometry)
		{
			// Only invalidated geometry/dependencies require a new evaluated clone.
			ReleaseScene();
			const ULONGLONG cloneStarted = GetTickCount64();
			_scene = static_cast<BaseDocument *>(active->GetClone(COPYFLAGS::NONE, nullptr));
			_cloneMs = GetTickCount64() - cloneStarted;
			if (!_scene)
				return false;
			_sceneCache = _live ? CreatePreviewSceneCache(active, _scene) : nullptr;
			String error;
			ExportOptions exportOptions;
			exportOptions.clay = _clay;
			exportOptions.cache = _sceneCache;
			if (!ExportSnapshot(_scene, nullptr, _width, _height, snapshot, error, exportOptions))
			{
				ReleaseScene();
				SetString(kStatus, error);
				return false;
			}
			if (lux::Integer(*_scene, DOCUMENT_COLOR_MANAGEMENT) == DOCUMENT_COLOR_MANAGEMENT_OCIO)
			{
				_ocio = OcioConverter::Init(_scene) iferr_return;
				if (!_ocio)
				{
					ReleaseScene();
					return false;
				}
			}
		}
		Trace(kTraceSnapshotReady, nullptr, 0, _revision + 1, _reusedGeometry ? 1 : 0,
			_cameraGeneration, _cameraFingerprint);
		_sourceDocument = active;
		_lastCaptureTick = GetTickCount64();
		_exportMs = GetTickCount64() - exportStarted - _cloneMs;
		GePrint(String("Cinecycles capture: ") +
						(_reusedGeometry ? String("cached geometry") : String("full evaluated scene")) +
						String("; clone ms=") + String::IntToString(Int64(_cloneMs)) + String("; export ms=") +
						String::IntToString(Int64(_exportMs)));
		_hasFrame = false;
		_displayActive = _displayFailed = _joined = _stopRequested = false;
		_displayRow = 0;
		_maxDisplayMs = _firstFrameMs = 0;
		_renderStarted = GetTickCount64();
		_displayPixels.Reset();
		_sourceStamp = Stamp(active);
		_sourceTime = active->GetTime();
		_restart = false;
		Bytes nextPayload;
		nextPayload.Resize(24 + snapshot.GetCount()) iferr_return;
		UChar *bytes = nextPayload.GetFirst();
		ClearMem(bytes, nextPayload.GetCount());
		client::Put64(bytes, ++_revision);
		client::Put32(bytes + 8, unsigned(_width));
		client::Put32(bytes + 12, unsigned(_height));
		client::Put32(bytes + 16, unsigned(samples));
		client::Put32(bytes + 20, unsigned(device));
		CopyMem(snapshot.GetFirst(), bytes + 24, snapshot.GetCount());
		AcquireSRWLockExclusive(&_pixelLock);
		InterlockedExchange64(&_wantedRevision, LONG64(_revision));
		InterlockedExchange(&_frameReady, 0);
		ReleaseSRWLockExclusive(&_pixelLock);
		if (updating)
		{
			Trace(kTraceQueue, nullptr, 0, _revision);
			AcquireSRWLockExclusive(&_updateLock);
			maxon::Swap(_queued, nextPayload);
			InterlockedExchange(&_updateReady, 1);
			ReleaseSRWLockExclusive(&_updateLock);
			InterlockedExchange(&_samplesDone, 0);
			SetString(kStatus,
								_reusedGeometry ? "Updating controls; evaluated geometry reused..."_s
																: "Updating Cycles session; full scene export..."_s);
			return true;
		}
		maxon::Swap(_payload, nextPayload);
		Trace(kTraceQueue, nullptr, 0, _revision);
		_pixels.Reset();
		InterlockedExchange(&_finished, 0);
		InterlockedExchange(&_frameReady, 0);
		InterlockedExchange(&_samplesDone, 0);
		InterlockedExchange(&_samplesTotal, samples);
		_thread = maxon::ThreadRef::Create(
			[this, persistent = _live]() -> maxon::Result<void>
			{
				client::Options options{};
				options.executable = _executable;
				options.resources = _directory;
				options.payload = _payload.GetFirst();
				options.payload_size = unsigned(_payload.GetCount());
				options.width = client::Get32(options.payload + 8);
				options.height = client::Get32(options.payload + 12);
				options.revision = client::Get64(options.payload);
				options.progressive = true;
				options.revision_progress = Progress;
				options.transport_trace = TransportPhase;
				options.cancelled = Cancel;
				options.frame = Frame;
				options.revision_frame = RevisionFrame;
				// Capture mode before this thread starts; controls cannot change it while running.
				options.next = persistent ? Next : nullptr;
				options.changed = persistent ? Changed : nullptr;
				options.context = this;
				_result = client::Run(options);
				InterlockedExchange(&_finished, 1);
				return maxon::OK;
			}) iferr_return;
		_thread.Start() iferr_return;
		_pending = true;
		Controls(true);
		SetTimer(16);
		SetString(kStatus, "Cycles rendering..."_s);
		return true;
	}

public:
	void TraceViewport(BaseDocument *document, BaseDraw *view, Int32 selected)
	{
		// Called only on C4D's main thread. Duplicate Draw calls do not allocate,
		// traverse geometry or turn a diagnostic generation into a render request.
		if (selected == 1 && _pending && _live && !_capturing && document == _sourceDocument &&
			InterlockedCompareExchange(&g_trace.enabled, 0, 0) != 0)
		{
			const ULONGLONG now = GetTickCount64();
			if (now - _lastCameraObservation >= 16)
			{
				_lastCameraObservation = now;
				UChar values[56]{};
				UInt64 identity = 0;
				if (ReadPreviewCameraState(document, _width, _height, values, identity))
				{
					Bool changed = !_cameraObserved || view != _cameraView || identity != _cameraIdentity;
					UInt64 fingerprint = 14695981039346656037ull;
					for (Int32 i = 0; i < 56; ++i)
					{
						changed = changed || values[i] != _cameraValues[i];
						fingerprint = (fingerprint ^ UInt64(values[i])) * 1099511628211ull;
					}
					if (changed)
					{
						CopyMem(values, _cameraValues, 56);
						_cameraView = view;
						_cameraIdentity = identity;
						_cameraFingerprint = fingerprint;
						_cameraObserved = true;
						++_cameraGeneration;
						Trace(kTraceCameraObserved, view, 1, _revision, 0, _cameraGeneration, _cameraFingerprint);
					}
				}
				else
				{
					_cameraObserved = false;
					_cameraFingerprint = 0;
				}
			}
		}
		Trace(kTraceViewDraw, view, selected, _revision, 0,
			selected == 1 ? _cameraGeneration : 0, selected == 1 ? _cameraFingerprint : 0);
	}
	void ProbePanelRedraw(BaseDocument *document, BaseDraw *view)
	{
		if (!_pending || !_live || !IsOpen() || document != _sourceDocument ||
			!view || view != document->GetRenderBaseDraw() || !MouseHeld())
			return;
		const ULONGLONG now = GetTickCount64();
		if (now - _lastRedrawProbe < 100)
			return;
		_lastRedrawProbe = now;
		Trace(kTraceRedrawRequest, view, 1,
			UInt64(InterlockedCompareExchange64(&_wantedRevision, 0, 0)), 0,
			_cameraGeneration, _cameraFingerprint);
		_area.Redraw(false); // SDK: false is valid on C4D's main thread only.
	}
	~PreviewDialog()
	{
		Shutdown();
	}
	void Shutdown()
	{
		SaveTrace();
		_live = false;
		_restart = false;
		_sourceDocument = nullptr;
		if (IsOpen())
			SetTimer(0);
		if (_thread)
		{
			if (_thread)
				_thread.Cancel();
			_thread.Wait();
			_thread = nullptr;
		}
		_pending = false;
		ReleaseScene();
		_pixels.Reset();
		_payload.Reset();
		_queued.Reset();
		_sending.Reset();
		InterlockedExchange(&_updateReady, 0);
	}
	Bool AskClose() override
	{
		Shutdown();
		return false;
	}
	Bool CreateLayout() override
	{
		SetTitle(String("Cinecycles Preview | Build " CINECYCLES_BUILD_ID));
		GroupBegin(100, BFH_SCALEFIT, 4, 0, String(), 0);
		AddButton(kRender, BFH_LEFT, 0, 0, "Start / Render"_s);
		AddButton(kStop, BFH_LEFT, 0, 0, "Stop"_s);
		AddComboBox(kDevice, BFH_LEFT, 100, 0);
		AddChild(kDevice, 0, "CPU"_s);
		AddChild(kDevice, 1, "OptiX"_s);
		AddCheckbox(kLive, BFH_LEFT, 0, 0, "Live IPR"_s);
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
									"[X] Not connected. Full roadmap in Cinecycles render settings and tags."_s,
									0);
		AddUserArea(kImage, BFH_SCALEFIT | BFV_SCALEFIT, 640, 360);
		AttachUserArea(_area, kImage);
		AddStaticText(kStatus, BFH_SCALEFIT, 0, 0, String(), 0);
		return true;
	}
	Bool InitValues() override
	{
		SetBool(kLive, true);
		SetInt32(kDevice, 0);
		SetInt32(kSamples, 32, 1, 4096);
		SetInt32(kScale, 1);
		SetString(kClay, _clay ? "Clay render: ON"_s : "Clay render: OFF"_s);
		SetBool(CC_FUTURE_PREVIEW_DENOISE, false);
		SetFloat(CC_FUTURE_PREVIEW_NOISE, 0.01);
		SetInt32(CC_FUTURE_PREVIEW_BOUNCES, 12);

		wchar_t directory[16000]{};
		if (GetEnvironmentVariableW(L"CINECYCLES_WORKER_DIR", directory, 16000) < 16000)
			SetString(kWorker, String(reinterpret_cast<const maxon::Utf16Char *>(directory)));
		Controls(_pending);
		SetString(kStatus, "Live IPR tracks scene edits. Start to render; Stop ends monitoring."_s);
		return true;
	}
	Bool Command(Int32 id, const BaseContainer&) override
	{
		if (id == kBrowse && !_pending)
		{
			Filename folder;
			if (folder.FileSelect(FILESELECTTYPE::ANYTHING, FILESELECT::DIRECTORY, "Select Cycles worker folder"_s))
				SetString(kWorker, folder.GetString());
		}
		if (id == kRender)
		{
			_cameraObserved = false;
			_cameraGeneration = _cameraFingerprint = _cameraIdentity = 0;
			_cameraView = nullptr;
			_lastCameraObservation = 0;
			AcquireSRWLockExclusive(&g_trace.lock);
			g_trace.written = 0;
			ReleaseSRWLockExclusive(&g_trace.lock);
			InterlockedExchange64(&g_trace.dropped, 0);
			InterlockedExchange(&g_trace.enabled, 1);
			GetBool(kLive, _live);
			if (!Begin())
			{
				SaveTrace();
				_live = false;
				Controls(false);
				SetTimer(0);
			}
		}
		if (id == kClay)
		{
			_clay = !_clay;
			SetString(kClay, _clay ? "Clay render: ON"_s : "Clay render: OFF"_s);
		}
		if ((id == kScale || id == kClay) && (_pending || _live || _restart) && _sourceDocument)
		{
			// Repeated edits overwrite the pending request; Live IPR retains its worker.
			_changedAt = UInt32(GeGetTimer());
			if (!_restart)
				_firstChangeAt = _changedAt;
			_restart = true;
			if (_pending && !_live && _thread)
				_thread.Cancel();
			Controls(_pending);
			SetTimer(16);
			SetString(kStatus, id == kClay ? "Updating Clay render..."_s : "Updating preview scale..."_s);
		}
		if (id == kStop)
		{
			SaveTrace();
			_stopRequested = true;
			_displayActive = false;
			_live = false;
			_restart = false;
			_sourceDocument = nullptr;
			if (_pending)
			{
				if (_thread)
					_thread.Cancel();
				SetString(kStatus, "Stopping Cycles..."_s);
				Enable(kStop, false);
				Enable(kScale, false);
				Enable(kClay, false);
			}
			else
			{
				SetTimer(0);
				Controls(false);
				SetString(kStatus, "IPR stopped."_s);
			}
		}
		return true;
	}
	Bool CoreMessage(Int32 id, const BaseContainer& message) override
	{
		// C4D may deliver this while its viewport tool owns a mouse drag. The
		// callback must never enter Begin/Publish (clone, export or bitmap work).
		// The regular timer checks document dirtiness when Cinema yields again.
		if (id == EVMSG_ASYNCEDITORMOVE && CheckCoreMessage(message))
		{
			Trace(kTraceCoreMove);
			_lastEditorMove = GetTickCount64();
			InterlockedIncrement64(&_coreMoves);
		}
		return GeDialog::CoreMessage(id, message);
	}
	void Timer(const BaseContainer&) override
	{
		Trace(kTraceTimer);
		if (_inTick || _capturing || !GeIsMainThreadAndNoDrawThread())
			return;
		_inTick = true;
		struct TickGuard
		{
			Bool& active;
			~TickGuard()
			{
				active = false;
			}
		} guard{ _inTick };
		InterlockedIncrement64(&_timerTicks);
		const Bool editorMoving = MouseHeld() ||
			(_lastEditorMove && GetTickCount64() - _lastEditorMove < 180);
		if ((_live || _restart) && GetTickCount64() - _lastScenePoll >= 50)
		{
			_lastScenePoll = GetTickCount64();
			BaseDocument *active = GetActiveDocument();
			if (!active || active != _sourceDocument)
			{
				_live = false;
				_restart = false;
				_sourceDocument = nullptr;
				_stopRequested = true;
				_displayActive = false;
				if (_pending)
				{
					if (_thread)
						_thread.Cancel();
				}
				else
				{
					SetTimer(0);
					Controls(false);
					SetString(kStatus, "Document changed; IPR stopped."_s);
				}
			}
			else
			{
				const UInt32 stamp = Stamp(active);
				if (stamp != _sourceStamp || active->GetTime() != _sourceTime)
				{
					_sourceStamp = stamp;
					_sourceTime = active->GetTime();
					_changedAt = UInt32(GeGetTimer());
					if (!_restart)
						_firstChangeAt = _changedAt;
					_restart = true;
					// Keep rendering the last scene while the next complete snapshot is prepared.
				}
			}
		}
		// Let each submitted revision produce/display a first frame before replacing it.
		// Like Cycles' ready_to_reset policy, this prevents navigation from starving all samples.
		if (_pending && _live && _restart && _hasFrame && !editorMoving &&
				(UInt32(UInt32(GeGetTimer()) - _changedAt) >= 80 ||
				 UInt32(UInt32(GeGetTimer()) - _firstChangeAt) >= 150))
		{
			if (!Begin())
			{
				_live = _restart = false;
				_stopRequested = true;
				if (_thread)
					_thread.Cancel();
			}
		}
		if (_pending)
		{
			if ((_restart && !_live) || _stopRequested)
				_displayActive = false;
			if ((!_restart || _live) && !editorMoving && !_stopRequested && !_displayFailed &&
					(_displayActive || InterlockedCompareExchange(&_frameReady, 0, 0) != 0))
			{
				if (!Publish())
				{
					_displayFailed = true;
					_displayActive = false;
					_live = false;
					if (_thread)
						_thread.Cancel();
					SetString(kStatus, "Preview conversion failed; stopping."_s);
				}
			}
			if (InterlockedCompareExchange(&_finished, 0, 0) == 0)
				return;
			if (!_joined)
			{
				_thread.Wait();
				_thread = nullptr;
				_joined = true;
			}
			if (_stopRequested)
				_result = client::Result::Cancelled;
			// Keep clone/converter alive until the sliced final conversion finishes.
			// At most one 4ms conversion slice is executed per timer callback.
			if (_result == client::Result::Ok && !_restart && !_displayFailed &&
					(_displayActive || InterlockedCompareExchange(&_frameReady, 0, 0) != 0))
				return;
			_pending = false;
			if (_displayFailed)
			{
				_live = _restart = false;
				SetString(kStatus, "Frame conversion failed."_s);
			}
			else if (_result == client::Result::Ok && !_restart)
			{
				if (_hasFrame)
				{
					SetString(kStatus,
										_live ? "IPR ready; waiting for scene edits. Stop ends IPR."_s : "Cycles frame ready."_s);
				}
				else
				{
					_live = false;
					SetString(kStatus, "No displayable frame received."_s);
				}
			}
			else if (_result == client::Result::Cancelled)
			{
				SetString(kStatus, _restart ? "Updating scene..."_s : "Cycles stopped."_s);
			}
			else if (_result != client::Result::Ok)
			{
				_live = _restart = false;
				SetString(kStatus,
									_result == client::Result::UnsupportedFeature
										? "Update Cycles worker for this scene version."_s
										: "Cycles worker failed."_s);
			}
			String timing = "Cinecycles timing ms: clone="_s;
			timing += String::IntToString(Int64(_cloneMs));
			timing += " export="_s;
			timing += String::IntToString(Int64(_exportMs));
			timing += " first-frame="_s;
			timing += String::IntToString(Int64(_firstFrameMs));
			timing += " max-display-slice="_s;
			timing += String::IntToString(Int64(_maxDisplayMs));
			GePrint(timing);
			_displayActive = false;
			ReleaseScene();
			_displayPixels.Reset();
			_pixels.Reset();
			_payload.Reset();
			_queued.Reset();
			_sending.Reset();
			InterlockedExchange(&_updateReady, 0);
			Controls(false);
		}
		// Coalesce edits, but never require an indefinitely long quiet interval.
		if (!_pending && _restart && !editorMoving &&
				(UInt32(UInt32(GeGetTimer()) - _changedAt) >= 80 ||
				 UInt32(UInt32(GeGetTimer()) - _firstChangeAt) >= 150))
		{
			if (!Begin())
			{
				_live = false;
				_restart = false;
				Controls(false);
			}
		}
		if (!_live && !_pending && !_restart)
			SetTimer(0);
	}
};

PreviewDialog *g_dialog = nullptr;
class PreviewEditorProbe final : public SceneHookData
{
public:
	static NodeData *Alloc() { return NewObjClear(PreviewEditorProbe); }
	Bool Draw(BaseSceneHook *node, BaseDocument *document, BaseDraw *view,
		BaseDrawHelp *helper, BaseThread *thread, SCENEHOOKDRAW flags) override
	{
		const Bool main = GeIsMainThread();
		const Int32 selected = !main ? -1 :
			(document && view && view == document->GetRenderBaseDraw() ? 1 : 0);
		if (main && g_dialog)
			g_dialog->TraceViewport(document, view, selected);
		else
			Trace(kTraceViewDraw, view, selected);
		if (main && selected == 1 && g_dialog)
			g_dialog->ProbePanelRedraw(document, view);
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
		return _dialog.Open(DLG_TYPE::ASYNC, kCinecyclesStatusCommandId, -1, -1, 760, 520);
	}
	Bool RestoreLayout(void *secret) override
	{
		return _dialog.RestoreLayout(kCinecyclesStatusCommandId, 0, secret);
	}
};
}
Bool
RegisterPreview()
{
	return RegisterCommandPlugin(kCinecyclesStatusCommandId,
															 "Cinecycles Preview"_s,
															 0,
															 nullptr,
															 "Open Cinecycles preview"_s,
															 NewObjClear(PreviewCommand));
}
Bool
RegisterEditorProbe()
{
	return RegisterSceneHookPlugin(kCinecyclesEditorProbeId, "Cinecycles Editor Probe"_s,
		PLUGINFLAG_HIDE, PreviewEditorProbe::Alloc, EXECUTIONPRIORITY_GENERATOR, 1);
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
