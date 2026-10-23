// SPDX-License-Identifier: GPL-3.0-or-later
// UI patterns: Maxon asynctest.cpp, memstat.cpp and examples_ocio.cpp.
// Scene conversion: existing LuxC4D adaptation in scene_export.cpp.
// See licenses/PROVENANCE.md. No Qt or private Cinema window APIs.
#include "../../core/worker_client.h"
#include "maxon/utilities/undef_win_macros.h"
#include "c4d.h"
#include "c4d_shader.h"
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

// Owned exclusively by the main thread. Only DrawMsg calls drawing APIs.
class PreviewArea final : public GeUserArea
{
public:
	AutoAlloc<BaseBitmap> bitmap;
	Bool GetMinSize(Int32& w, Int32& h) override
	{
		w = 320;
		h = 200;
		return true;
	}
	void DrawMsg(Int32, Int32, Int32, Int32, const BaseContainer&) override
	{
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
	maxon::BaseArray<Float32> _pixels, _displayPixels;
	OcioConverter *_ocio = nullptr; // Owned and used only on the main thread.
	maxon::BaseArray<Vector> _colorRow;
	maxon::BaseArray<UChar> _byteRow;
	Bool _hasFrame = false;
	Bool _displayActive = false, _displayFailed = false, _joined = false, _stopRequested = false;
	Int32 _displayRow = 0;
	ULONGLONG _lastScenePoll = 0;
	ULONGLONG _cloneMs = 0, _exportMs = 0, _maxDisplayMs = 0, _firstFrameMs = 0, _renderStarted = 0;
	BaseDocument *_scene = nullptr; // Main-thread clone, never read by the worker thread.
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
		return doc->GetHDirty(HDIRTYFLAGS::OBJECT | HDIRTYFLAGS::OBJECT_MATRIX | HDIRTYFLAGS::OBJECT_HIERARCHY |
													HDIRTYFLAGS::TAG | HDIRTYFLAGS::MATERIAL | HDIRTYFLAGS::SHADER |
													HDIRTYFLAGS::ANIMATION | HDIRTYFLAGS::RENDERSETTINGS | HDIRTYFLAGS::VP);
	}

	static bool Cancel(void *)
	{
		return maxon::ThreadRef::IsCurrentThreadCancelled();
	}
	static void Progress(void *context, unsigned samples, unsigned total)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		InterlockedExchange(&self._samplesDone, LONG(samples));
		InterlockedExchange(&self._samplesTotal, LONG(total));
	}
	static bool Frame(void *context, const float *pixels, unsigned width, unsigned height)
	{
		iferr_scope_handler
		{
			return false;
		};
		auto& self = *static_cast<PreviewDialog *>(context);
		if (!pixels || width != static_cast<unsigned>(self._width) ||
				height != static_cast<unsigned>(self._height))
			return false;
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
		maxon::Swap(self._pixels, replacement);
		InterlockedExchange(&self._frameReady, 1);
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
				maxon::Swap(_pixels, _displayPixels);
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
		_area.Redraw();
		_hasFrame = true;
		_displayActive = false;
		_maxDisplayMs = Max(_maxDisplayMs, GetTickCount64() - displayStarted);
		if (!_firstFrameMs)
			_firstFrameMs = GetTickCount64() - _renderStarted;
		return true;
	}
	Bool Begin()
	{
		iferr_scope_handler
		{
			_thread = nullptr;
			ReleaseScene();
			Controls(false);
			SetString(kStatus, "Could not allocate or start preview."_s);
			return false;
		};
		if (_pending)
			return false;
		BaseDocument *active = GetActiveDocument();
		if (!active)
		{
			SetString(kStatus, "Open a scene first."_s);
			return false;
		}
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
			SetString(kStatus, "Preview exceeds 16 megapixels. Lower Preview scale or Render Settings resolution."_s);
			return false;
		}
		// Clone in the main-thread command. Hierarchy builds evaluated geometry only on this clone.
		_sourceDocument = active;
		const ULONGLONG cloneStarted = GetTickCount64();
		_scene = static_cast<BaseDocument *>(active->GetClone(COPYFLAGS::NONE, nullptr));
		_cloneMs = GetTickCount64() - cloneStarted;
		if (!_scene)
			return false;
		const ULONGLONG exportStarted = GetTickCount64();
		Bytes snapshot;
		String error;
		ExportOptions exportOptions;
		exportOptions.clay = _clay;
		if (!ExportSnapshot(_scene, nullptr, _width, _height, snapshot, error, exportOptions))
		{
			ReleaseScene();
			SetString(kStatus, error);
			return false;
		}
		_exportMs = GetTickCount64() - exportStarted;
		if (lux::Integer(*_scene, DOCUMENT_COLOR_MANAGEMENT) == DOCUMENT_COLOR_MANAGEMENT_OCIO)
		{
			_ocio = OcioConverter::Init(_scene) iferr_return;
			if (!_ocio)
			{
				ReleaseScene();
				return false;
			}
		}
		_hasFrame = false;
		_displayActive = _displayFailed = _joined = _stopRequested = false;
		_displayRow = 0;
		_maxDisplayMs = _firstFrameMs = 0;
		_renderStarted = GetTickCount64();
		_displayPixels.Reset();
		_sourceStamp = Stamp(active);
		_sourceTime = active->GetTime();
		_restart = false;
		_payload.Resize(24 + snapshot.GetCount()) iferr_return;
		UChar *bytes = _payload.GetFirst();
		ClearMem(bytes, _payload.GetCount());
		client::Put64(bytes, 1);
		client::Put32(bytes + 8, unsigned(_width));
		client::Put32(bytes + 12, unsigned(_height));
		client::Put32(bytes + 16, unsigned(samples));
		client::Put32(bytes + 20, unsigned(device));
		CopyMem(snapshot.GetFirst(), bytes + 24, snapshot.GetCount());
		_pixels.Reset();
		InterlockedExchange(&_finished, 0);
		InterlockedExchange(&_frameReady, 0);
		InterlockedExchange(&_samplesDone, 0);
		InterlockedExchange(&_samplesTotal, samples);
		_thread = maxon::ThreadRef::Create(
			[this]() -> maxon::Result<void>
			{
				client::Options options{};
				options.executable = _executable;
				options.resources = _directory;
				options.payload = _payload.GetFirst();
				options.payload_size = unsigned(_payload.GetCount());
				options.width = unsigned(_width);
				options.height = unsigned(_height);
				options.revision = 1;
				options.progressive = true;
				options.progress = Progress;
				options.cancelled = Cancel;
				options.frame = Frame;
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
	~PreviewDialog()
	{
		Shutdown();
	}
	void Shutdown()
	{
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
			GetBool(kLive, _live);
			if (!Begin())
			{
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
			// Read the new scale/material override only after the old worker has joined.
			// Repeated selections overwrite the pending request rather than queueing renders.
			_changedAt = UInt32(GeGetTimer());
			if (!_restart)
				_firstChangeAt = _changedAt;
			_restart = true;
			if (_pending)
				if (_thread)
					_thread.Cancel();
			Controls(_pending);
			SetTimer(16);
			SetString(kStatus, id == kClay ? "Updating Clay render..."_s : "Updating preview scale..."_s);
		}
		if (id == kStop)
		{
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
	void Timer(const BaseContainer&) override
	{
		if ((_live || _restart) && GetTickCount64() - _lastScenePoll >= 100)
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
					if (_pending)
						if (_thread)
							_thread.Cancel();
				}
			}
		}
		if (_pending)
		{
			if (_restart || _stopRequested)
				_displayActive = false;
			if (!_restart && !_stopRequested && !_displayFailed &&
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
			Controls(false);
		}
		// Coalesce edits, but never require an indefinitely long quiet interval.
		if (!_pending && _restart &&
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
