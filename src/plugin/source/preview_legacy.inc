// SPDX-License-Identifier: GPL-3.0-or-later
// UI patterns: Maxon asynctest.cpp, memstat.cpp and examples_ocio.cpp.
// Scene conversion: existing LuxC4D adaptation in scene_export.cpp.
// See licenses/PROVENANCE.md. No Qt or private Cinema window APIs.
#include "../../core/worker_client.h"
#include "../../core/worker_location.h"
#include "../../core/preview_foundation.h"
#include "../../core/platform/primitives.h"
#include "maxon/utilities/undef_win_macros.h"
#include "c4d.h"
#include "c4d_shader.h"
#include "customgui_bitmapbutton.h"
#include "c4d_scenehookdata.h"
#include "ddoc.h"
#include "drendersettings.h"
#include "description/vpbase.h"
#include "maxon/thread.h"
#include "maxon/parallelfor.h"
#include "maxon/gfx_image.h"
#include "maxon/gfx_image_colorprofile.h"
#include "maxon/gfx_image_colorspaces.h"
#include "maxon/gfx_image_pixelformats.h"
#include "plugin_ids.h"
#include "plugin_icons.h"
#include "scene_objects.h"
#include "scene_bridge.h"
#include "scene_incremental.h"
#include "render_settings.h"
#include "preview_display.h"
#include "save_here.h"
#include "extra_layout.h"
#include "build_version.h"
#include "feedback.h"
#include "diagnostic_file.h"
#include "../../shared/build_identity.h"
#include "../res/description/cc_future_ids.h"
#include "lux_parameter_access.h"
#include "olight.h"
#include "orslight.h"
#include "ttexture.h"

namespace cinecycles_legacy
{
using namespace cinecycles;
using namespace cinema;
namespace cxplat = ::cinecycles::platform;
// Native worker path text (UTF-16 on Windows, UTF-8 elsewhere) for UI/Feedback only.
inline String PathText(const client::PathChar* path)
{
	if (!path)
		return String();
#if defined(_WIN32)
	return String(reinterpret_cast<const maxon::Utf16Char*>(path));
#else
	String text;
	text.SetCString(path, -1, STRINGENCODING::UTF8);
	return text;
#endif
}
namespace
{
constexpr Int32 kRender = 2000;
constexpr Int32 kStop = 2001;
constexpr Int32 kDevice = 2002;
constexpr Int32 kSamples = 2003;
constexpr Int32 kImage = 2005;
constexpr Int32 kStatus = 2006;
// 2007/2008: retired worker-folder field and browse button (the worker ships in Cyclex/worker).
constexpr Int32 kLive = 2009;
constexpr Int32 kScale = 2010;
constexpr Int32 kClay = 2011;
constexpr Int32 kReload = 2012, kSync = 2013, kCameraMode = 2014, kCameraSource = 2015;
constexpr Int32 kInteractiveEdge = 2016, kInteractiveSamples = 2017, kQualityInfo = 2018, kValidate = 2019;
constexpr Int32 kInputResolution = 2020;
constexpr Int32 kFeedback = 2021;
constexpr Int32 kSavePreview=2022,kChannel=2023,kZoomMode=2024,kZoom=2025,kDenoise=2026,kToggleSidebar=2027,kFit=2028,kOriginal=2029;
constexpr Int32 kChannelMode=2050,kBlackWhite=2051;
constexpr Int32 kViewBody=120,kRightPanel=121,kCorrections=2054,kPause=2055,kHistogram=2061;
constexpr Int32 kIprUseFinal=2062,kNoise=2063,kOpenRenderSettings=2064;
constexpr Int32 kAddMaterial=2065,kAddCamera=2066,kAddArea=2067,kAddDome=2068,kSceneConverter=2069;
constexpr Int32 kAttrColor=2090,kAttrAov=2091,kFileResult=2093; // native attribute panels, "what is written" card
constexpr Int32 kChipColor=2094,kChipAov=2095,kChipReferences=2096,kChipRender=2097; // inspector switch buttons
constexpr Int32 kRegion=2100; // toolbar: IPR region toggle (before the Final frame button)
constexpr Int32 kFinalFrame=2098,kScaleBar=2099; // toolbar: Final frame button (icon 12099), preview scale (linked to kScale)
constexpr Int32 kFreezeGeometry=2083,kFreezeInstances=2084,kFreezeMaterials=2085; // toolbar: Live Update freeze toggles
constexpr Int32 kLightTree=2086; // IPR-only Light Tree checkbox (Render Settings IPR id)
constexpr Int32 kReadout=2082; // footer readouts (state, spp, progress, time); 2081 is kAddSunSky
constexpr Int32 kAddSpot=2070,kAddSun=2071,kAddObjectTag=2072,kAddLightTag=2073,kAddCameraTag=2074,kCopyImage=2075,kImageSplit=2076,kSnapshot=2077,kConfigSource=2078,kSaveHereInfo=2079,kAddSaveHere=2080,kAddSunSky=2081;
constexpr Int32 kDisplayEnabled=2030,kToneEnabled=2031,kDisplayName=2032,kViewName=2033;
constexpr Int32 kExposure=2034,kGamma=2035,kSaturation=2036,kColorSummary=2037,kConfig=2038,kDocumentConfig=2039;
constexpr Int32 kLoadImage=2040,kClearImage=2041,kImagePosition=2042,kImageOpacity=2043,
 kRenderOpacity=2044,kUseAlpha=2045,kImageEnabled=2046,kRenderEnabled=2047,kImageFit=2048,kImageName=2049;
constexpr Int32 kTraceMaterialCapture = 70; // detail = descriptor captures, not sent revisions.
constexpr Int32 kTraceDeltaQueued = 40, kTraceApplied = 41, kTraceRegistry = 42, kTraceGeometryCapture = 43;

UInt64
MonotonicUs()
{
	return cxplat::NowMicroseconds();
}

Int32 SdkButtons();
Bool
MouseHeld()
{
#if defined(_WIN32)
	return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 || (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0 ||
				 (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
#else
	return SdkButtons() > 0;
#endif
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
constexpr Int32 kTraceViewportDrawUs = 65, kTraceViewportPrepareUs = 66;
// Diagnostic for live geometry during mouse drags (2026-12-15): the editor probe records each
// document evaluation (Execute after generators) and each view draw with the thread context, the held
// mouse and the active object's dirty counters. selected = priority (-1 = Draw); detail bit 0 main
// thread, bit 1 main thread without draw thread, bit 2 mouse held, bits 8+ = EXECUTIONFLAGS or
// SCENEHOOKDRAW; revision = object DATA dirty, camera_generation = object CACHE dirty,
// camera_fingerprint = cache DATA|CACHE dirty, frame_sequence = document HDirty(OBJECT).
constexpr Int32 kTraceProbeExecute = 71, kTraceProbeDraw = 72;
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
		case kTraceViewportDrawUs: return "viewport_ipr_draw_us";
		case kTraceViewportPrepareUs: return "viewport_ipr_prepare_us";
		case kTraceProbeExecute: return "probe_execute";
		case kTraceProbeDraw: return "probe_draw";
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
	UInt64 ms = 0, us = 0;
	UInt64 epoch = 0, budgetWindowUs = 0, budgetSpentUs = 0, sceneRevision = 0;
	UInt64 view = 0;
	UInt64 revision = 0;
	UInt64 cameraGeneration = 0, cameraFingerprint = 0, frameSequence = 0;
	UInt64 thread = 0;
	Int32 kind = 0, mainThread = 0, selectedView = 0, detail = 0;
	Int32 winButtons = 0, sdkButtons = -1;
};
constexpr Int32 kTraceCapacity = 32768;
struct TraceRing
{
	cxplat::RwLock lock;
	TraceEntry entries[kTraceCapacity]{};
	UInt64 written = 0;
	volatile cxplat::Atomic32 enabled = 0;
	volatile cxplat::Atomic64 epoch = 0;
	volatile cxplat::Atomic64 sceneRevision = 0;
	volatile cxplat::Atomic64 dropped = 0;
};
TraceRing g_trace;

Int32
WinButtons()
{
#if defined(_WIN32)
	return ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0) |
				 ((GetAsyncKeyState(VK_MBUTTON) & 0x8000) ? 2 : 0) |
				 ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) ? 4 : 0);
#else
	return -1; // No asynchronous global button state outside Win32; see sdk_buttons.
#endif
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
	if (cxplat::CompareExchange(&g_trace.enabled, 0, 0) == 0)
		return;
	TraceEntry entry;
	entry.ms = cxplat::NowMilliseconds();
	entry.us = MonotonicUs();
	entry.epoch = epoch ? epoch : UInt64(cxplat::CompareExchange64(&g_trace.epoch, 0, 0));
	entry.budgetWindowUs = budgetWindowUs;
	entry.budgetSpentUs = budgetSpentUs;
	entry.sceneRevision =
		sceneRevision ? sceneRevision : UInt64(cxplat::CompareExchange64(&g_trace.sceneRevision, 0, 0));
	entry.thread = cxplat::CurrentThreadId();
	entry.kind = kind;
	entry.view = UInt64(reinterpret_cast<uintptr_t>(view));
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
	if (!g_trace.lock.TryLock())
	{
		cxplat::Increment64(&g_trace.dropped);
		return;
	}
	g_trace.entries[g_trace.written % kTraceCapacity] = entry;
	++g_trace.written;
	g_trace.lock.Unlock();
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
		String(" epoch=") + String::IntToString(cxplat::CompareExchange64(&g_trace.epoch, 0, 0)) +
		String(" ms=") + String::IntToString(Int64(cxplat::NowMilliseconds())) +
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
SaveCaptureFailures(const String& logPath)
{
	if (!GeIsMainThreadAndNoDrawThread() || g_captureErrors.IsEmpty())
		return;
	diagnostics::File file;
	if (!file.Open(logPath, true))
	{
		GePrint("Cyclex: could not save capture diagnostic sidecar; see Console."_s);
		return;
	}
	// A bounded UTF-32 string requires at most 4 bytes per code point in UTF-8.
	char text[65536]{};
	const Int32 bytes = g_captureErrors.GetCString(text, sizeof(text), STRINGENCODING::UTF8);
	const Bool saved = bytes >= 0 && file.Write(text, bytes);
	file.Close();
	if (saved)
		GePrint(String("Cyclex capture diagnostic saved: ") + logPath);
	else
		GePrint("Cyclex: could not write capture diagnostic sidecar completely; see Console."_s);
}

void
SaveTrace()
{
	PrintCaptureFailures();
	if (cxplat::Exchange(&g_trace.enabled, 0) == 0)
		return;
	const String temp = diagnostics::TempDirectory();
	if (temp.IsEmpty())
		return;
	const String stem = temp + String("Cyclex-IPR-") + String::IntToString(Int64(cxplat::CurrentProcessId())) +
		String("-") + String::IntToString(Int64(cxplat::NowMilliseconds()));
	const String path = stem + String(".csv");
	diagnostics::File file;
	if (!file.Open(path, true))
		return;
	const char header[] = "ms,kind,thread,main,view,selected,win_buttons,sdk_buttons,revision,detail,"
												"camera_generation,camera_fingerprint,frame_sequence,kind_name,epoch,us,budget_"
												"window_us,budget_spent_us,scene_revision\r\n";
	file.Write(header, Int(sizeof(header) - 1));
	UInt64 cursor = 0, end = 0;
	g_trace.lock.LockShared();
	end = g_trace.written;
	cursor = end > kTraceCapacity ? end - kTraceCapacity : 0;
	g_trace.lock.UnlockShared();
	for (; cursor < end; ++cursor)
	{
		TraceEntry entry;
		g_trace.lock.LockShared();
		entry = g_trace.entries[cursor % kTraceCapacity];
		g_trace.lock.UnlockShared();
		char line[512]{};
		const int size =
			snprintf(line,
								sizeof(line),
								"%llu,%d,%llu,%d,%llu,%d,%d,%d,%llu,%d,%llu,%llu,%llu,%s,%llu,%llu,%llu,%llu,%llu\r\n",
								(unsigned long long)entry.ms,
								entry.kind,
								(unsigned long long)entry.thread,
								entry.mainThread,
								(unsigned long long)entry.view,
								entry.selectedView,
								entry.winButtons,
								entry.sdkButtons,
								(unsigned long long)entry.revision,
								entry.detail,
								(unsigned long long)entry.cameraGeneration,
								(unsigned long long)entry.cameraFingerprint,
								(unsigned long long)entry.frameSequence,
								TraceName(entry.kind),
								(unsigned long long)entry.epoch,
								(unsigned long long)entry.us,
								(unsigned long long)entry.budgetWindowUs,
								(unsigned long long)entry.budgetSpentUs,
								(unsigned long long)entry.sceneRevision);
		if (size > 0)
			file.Write(line, Int(size < int(sizeof(line)) ? size : int(sizeof(line)) - 1));
	}
	file.Close();
	SaveCaptureFailures(stem + String(".log"));
	GePrint(String("Cyclex IPR trace saved: ") + path +
					String("; dropped=") + String::IntToString(cxplat::CompareExchange64(&g_trace.dropped, 0, 0)));
}

// Main thread prepares/commits bitmaps. A draw thread may read the front bitmap.
// The front buffer is immutable until a short exclusive ownership exchange.
// Square native UserArea buttons. No theme radio dots, rounded bitmap-button
// frame, CustomGui pointer or synchronous layout mutation from an input callback.
// Toolbar toggle/push button: Selected = pressed (mint frame + glyph), disabled = dim,
// clicks ignored. Glyphs are drawn with lines so no font/icon file is required.
class SquareViewButton final : public GeUserArea {
public:
    enum class Glyph { None, Play, Pause, Stop, Reload, Copy, Region };
private:
    String _label;
    AutoAlloc<BaseBitmap> _off,_on;
    Bool _selected=false,_hasIcon=false,_enabled=true,_primary=false,_tab=false;
    Int32 _action=0; // command sent on click; 0 = this area's own id
    String _tooltip;
    Bool _shiftClick=false;
    // Prototype SVG icons pre-rendered at 2x per tone (res/icons/transport/<glyph>_<tone>.png).
    // Two slots: Play/Pause share one button. Loaded on the main thread in SetGlyph.
    enum Tone { Muted, Text, Ink, Accent, Off, ToneCount };
    AutoAlloc<BaseBitmap> _icons[2][ToneCount];
    Glyph _iconGlyph[2]={Glyph::None,Glyph::None};
    Bool _iconOk[2]={false,false};
    static const char* GlyphName(Glyph glyph) {
        switch(glyph){case Glyph::Play:return "play";case Glyph::Pause:return "pause";case Glyph::Stop:return "stop";
            case Glyph::Reload:return "reload";case Glyph::Copy:return "copy";case Glyph::Region:return "region";default:return nullptr;}
    }
    void LoadGlyphIcons(Glyph glyph) {
        if(_iconGlyph[0]==glyph || _iconGlyph[1]==glyph || !GlyphName(glyph))return;
        const Int slot=_iconGlyph[0]==Glyph::None?0:1;
        static const char* const tones[ToneCount]={"muted","text","ink","accent","off"};
        const Filename folder=GeGetPluginPath()+"res"_s+"icons"_s+"transport"_s;
        Bool ok=true;
        for(Int t=0;t<ToneCount;++t)
            ok=ok && _icons[slot][t] && _icons[slot][t]->Init(folder+(String(GlyphName(glyph))+String("_")+String(tones[t])+String(".png")))==IMAGERESULT::OK;
        _iconGlyph[slot]=glyph;_iconOk[slot]=ok;
    }
    BaseBitmap* GlyphIcon(Tone tone) {
        for(Int slot=0;slot<2;++slot)if(_iconGlyph[slot]==_glyph && _iconOk[slot])return _icons[slot][tone];
        return nullptr;
    }
    Glyph _glyph=Glyph::None;
    void Triangle(Int32 x0,Int32 y0,Int32 x1,Int32 cy) { // right-pointing, filled by scanlines
        for(Int32 x=x0;x<=x1;++x){const Int32 half=Int32(Float(x1-x)*(cy-y0)/Max(1,x1-x0)+.5);DrawLine(x,cy-half,x,cy+half);}
    }
    // Icons follow the RenderView prototype (16-unit viewBox, ~14 px at 28 px).
    Int32 U(Float units,Int32 center) const {return center+Int32((units-8)*Float(Min(GetWidth(),GetHeight()))/32+(units>=8?.5:-.5));}
    void Box(Float x0,Float y0,Float x1,Float y1) {const Int32 cx=GetWidth()/2,cy=GetHeight()/2;DrawRectangle(U(x0,cx),U(y0,cy),U(x1,cx)-1,U(y1,cy)-1);}
    void Stroke(Float x0,Float y0,Float x1,Float y1) { // ~1.5 px line
        const Int32 cx=GetWidth()/2,cy=GetHeight()/2,a=U(x0,cx),b=U(y0,cy),c=U(x1,cx),d=U(y1,cy);
        DrawLine(a,b,c,d);DrawLine(a+1,b,c+1,d);DrawLine(a,b+1,c,d+1);
    }
    void DrawGlyph(const Vector& color) {
        const Int32 cx=GetWidth()/2,cy=GetHeight()/2;
        DrawSetPen(color);
        switch(_glyph) {
            case Glyph::Play: Triangle(U(5,cx),U(3.2,cy),U(12.6,cx),U(8,cy)); break;
            case Glyph::Pause: Box(4.5,3,6.9,13);Box(9.1,3,11.5,13); break;
            case Glyph::Stop: Box(4,4,12,12); break;
            case Glyph::Reload: {
                // Arc r=5 from 0 deg clockwise to ~314 deg, arrow corner at its open end.
                Float px=13,py=8;
                for(Int32 step=1;step<=24;++step) {
                    const Float a=PI*2*(314.0/360)*step/24,x=8+5*Cos(a),y=8+5*Sin(a);
                    Stroke(px,py,x,y);px=x;py=y;
                }
                Stroke(13,2.5,13,5.5);Stroke(10,5.5,13,5.5);
                break;
            }
            case Glyph::Copy: Box(3,5,4.4,13);Box(3,5,10,6.4);Box(6,8,13,9.4);Box(6,12,13,13.4);Box(6,8,7.4,13.4);Box(11.6,8,13,13.4); break;
            default: break;
        }
    }
    // Filled face with 1-2 px corner steps (prototype radius 3 px).
    // Fills the whole area with 1-2 px corner steps; no edge ring is left in the clear colour.
    void RoundFace(const Vector& color) {
        const Int32 x1=GetWidth()-1,y1=GetHeight()-1;
        DrawSetPen(color);DrawRectangle(2,0,x1-2,y1);DrawRectangle(0,2,x1,y1-2);DrawRectangle(1,1,x1-1,y1-1);
    }
public:
    Bool ShiftClick() const { return _shiftClick; }
    void Label(const String& text){_label=text;}
    void Tab(Bool value){_tab=value;}
    void SetGlyph(Glyph glyph){_glyph=glyph;LoadGlyphIcons(glyph);}
    void Primary(Bool value){_primary=value;} // Play/Pause toggle: green Play, grey Pause
    void Action(Int32 id){_action=id;}
    void Selected(Bool value){_selected=value;}
    Bool IsSelected() const {return _selected;}
    void Enabled(Bool value){_enabled=value;}
    Bool LoadIcon(const Filename& off,const Filename& on) {
        _hasIcon=_off && _on && _off->Init(off)==IMAGERESULT::OK && _on->Init(on)==IMAGERESULT::OK;
        if(_hasIcon)_label=String();return _hasIcon;
    }
    Bool GetMinSize(Int32& w,Int32& h) override {w=_hasIcon || _glyph!=Glyph::None?28:Max(44,Int32(_label.GetLength()*8+12));h=_tab?22:28;return true;}
    void DrawMsg(Int32,Int32,Int32,Int32,const BaseContainer&) override {
        if(GetWidth()<4 || GetHeight()<4)return;
        OffScreenOn();SetClippingRegion(0,0,GetWidth(),GetHeight()); // (x,y,w,h): full area, no stale last row/column
        if(_glyph!=Glyph::None) {
            // Transport icons as in the prototype: no frame on the panel background.
            // Primary: accent face + dark ink; running: raised face; toggled: soft accent.
            const Vector accent(0,1,.7686),accentInk(.012,.153,.122),accentSoft(.118,.243,.231),raised(.184,.204,.227),
                         textCol(.89,.906,.918),muted(.635,.675,.706),off(.29,.322,.353);
            DrawSetPen(COLOR_BG);DrawRectangle(0,0,GetWidth()-1,GetHeight()-1);
            Vector ink=_enabled?muted:off;Tone tone=_enabled?Muted:Off;
            if(_primary&&_glyph==Glyph::Pause){RoundFace(raised);ink=_enabled?textCol:off;tone=_enabled?Text:Off;}
            else if(_primary&&_enabled){RoundFace(accent);ink=accentInk;tone=Ink;}
            else if(_selected&&_enabled&&!_primary){RoundFace(accentSoft);ink=accent;tone=Accent;}
            if(BaseBitmap* icon=GlyphIcon(tone)) { // antialiased prototype icon, 16 pt from a 2x bitmap
                const Int32 size=16;
                DrawBitmap(icon,(GetWidth()-size)/2,(GetHeight()-size)/2,size,size,0,0,icon->GetBw(),icon->GetBh(),BMP_NORMALSCALED|BMP_ALLOWALPHA);
            } else DrawGlyph(ink); // vector fallback if res/icons/transport is missing
            return;
        }
        if(_tab) { // Attribute Manager tab tiles: Cinema's own quick-tab colours, so the strip follows the UI theme.
            // Every tile is filled (inactive = lighter quick-tab face, not the panel background), and the
            // label is drawn on that same face, so no dark text box is left under inactive tabs.
            const Int32 face=Int32(_selected?COLOR_QUICKTAB_BG_ACTIVE:COLOR_QUICKTAB_BG_INACTIVE);
            DrawSetPen(COLOR_BG);DrawRectangle(0,0,GetWidth()-1,GetHeight()-1);
            DrawSetPen(face);DrawRectangle(0,0,GetWidth()-2,GetHeight()-1); // 1 px gap = tile separator
            DrawSetTextCol(Int32(_selected?COLOR_QUICKTAB_TEXT_ACTIVE:COLOR_QUICKTAB_TEXT_INACTIVE),face);
            DrawText(_label,(GetWidth()-1)/2,GetHeight()/2,DRAWTEXT_HALIGN_CENTER|DRAWTEXT_VALIGN_CENTER);
            return;
        }
        // Toggle labels (Final, Denoise, Log): off = panel background + muted text, no frame;
        // on = dark grey face (darker than the panel) + accent text; disabled = dim text.
        const Vector mint(0,1,.7686),accentSoft(.118,.125,.137),text(.635,.675,.706),dim(.29,.322,.353);
        DrawSetPen(COLOR_BG);DrawRectangle(0,0,GetWidth()-1,GetHeight()-1);
        const Bool lit=_selected&&_enabled;
        if(lit)RoundFace(accentSoft);
        const Vector ink=!_enabled?dim:(lit?mint:text);
        if(_hasIcon) {
            BaseBitmap* bitmap=_selected?_on:_off;
            const Int32 size=Min(20,Min(GetWidth()-4,GetHeight()-4));
            // Alpha keeps the face (panel background or the pressed dark grey) around the icon.
            DrawBitmap(bitmap,(GetWidth()-size)/2,(GetHeight()-size)/2,size,size,0,0,bitmap->GetBw(),bitmap->GetBh(),BMP_NORMALSCALED|BMP_ALLOWALPHA);
        } else {
            if(lit)DrawSetTextCol(ink,accentSoft);else DrawSetTextCol(ink,COLOR_TRANS);
            DrawText(_label,GetWidth()/2,GetHeight()/2,DRAWTEXT_HALIGN_CENTER|DRAWTEXT_VALIGN_CENTER);
        }
    }
    void Tooltip(const String& text){_tooltip=text;}
    Int32 Message(const BaseContainer& msg,BaseContainer& result) override {
        if(msg.GetId()==BFM_GETCURSORINFO && _tooltip.IsPopulated()){result.SetId(BFM_GETCURSORINFO);result.SetString(RESULT_BUBBLEHELP,_tooltip);return true;}
        return GeUserArea::Message(msg,result);
    }
    Bool InputEvent(const BaseContainer& message) override {
        if(message.GetInt32(BFM_INPUT_DEVICE)!=BFM_INPUT_MOUSE || message.GetInt32(BFM_INPUT_CHANNEL)!=BFM_INPUT_MOUSELEFT)return false;
        if(!_enabled)return true;
        _shiftClick=(message.GetInt32(BFM_INPUT_QUALIFIER)&QSHIFT)!=0;
        BaseContainer action(BFM_ACTION);action.SetInt32(BFM_ACTION_ID,_action?_action:GetId());SendParentMessage(action);return true;
    }
};

// Display-referred RGB histogram of the published frame. Bins are owned values set
// on main/noDraw after publication; DrawMsg never reads frames, bitmaps or settings.
// Transport readouts as in the RenderView prototype footer: state dot + label,
// "done / total spp", thin progress bar, elapsed time and ETA. Values are owned copies
// set on the main thread; DrawMsg only paints them.
class ReadoutArea final : public GeUserArea {
public:
    enum class State { Idle, Loading, Rendering, Paused, Done, Failed };
    State state=State::Idle; Int32 done=0,total=0; UInt64 elapsedMs=0,etaMs=0; Bool timed=false;
    static String Clock(UInt64 ms) { // m:ss.t
        const UInt64 tenths=ms/100,seconds=tenths/10,minutes=seconds/60;
        const Int32 s2=Int32(seconds%60);
        return String::IntToString(Int64(minutes))+String(":")+String(s2<10?"0":"")+String::IntToString(s2)+String(".")+String::IntToString(Int32(tenths%10));
    }
    Bool GetMinSize(Int32& w,Int32& h) override {w=600;h=24;return true;}
    void DrawMsg(Int32,Int32,Int32,Int32,const BaseContainer&) override {
        OffScreenOn();SetClippingRegion(0,0,GetWidth(),GetHeight());
        const Vector accent(0,1,.7686),warn(.91,.741,.471),muted(.635,.675,.706),quiet(.447,.494,.529),textCol(.89,.906,.918),track(.208,.231,.259),fail(.95,.42,.42);
        DrawSetPen(COLOR_BG);DrawRectangle(0,0,GetWidth()-1,GetHeight()-1);
        const Int32 cy=GetHeight()/2;Int32 x=2;
        const Vector dot=state==State::Rendering||state==State::Done?accent:state==State::Paused||state==State::Loading?warn:state==State::Failed?fail:quiet;
        DrawSetPen(dot);DrawRectangle(x+1,cy-3,x+5,cy+3);DrawRectangle(x,cy-2,x+6,cy+2); // 7 px dot
        x+=14;
        const char* label=state==State::Rendering?"Rendering":state==State::Paused?"Paused":state==State::Loading?"Loading":state==State::Done?"Done":state==State::Failed?"Failed":"Idle";
        const auto text=[&](const String& value,const Vector& color){DrawSetTextCol(color,COLOR_TRANS);DrawText(value,x,cy,DRAWTEXT_HALIGN_LEFT|DRAWTEXT_VALIGN_CENTER);x+=DrawGetTextWidth(value);};
        text(String(label),textCol);x+=14;
        if(total>0){
            text(String::IntToString(done),textCol);text(String(" / ")+String::IntToString(total)+String(" "),muted);text("spp"_s,quiet);x+=12;
            // Thin progress bar: accent while rendering, warn when paused, dim when done.
            const Int32 barW=110,barX=x,barY=cy-1;
            DrawSetPen(track);DrawRectangle(barX,barY,barX+barW-1,barY+2);
            const Int32 filled=Int32(Float(barW)*Float(Min(done,total))/Float(total)+.5);
            if(filled>0){DrawSetPen(state==State::Paused?warn:state==State::Done?Vector(0,.55,.42):accent);DrawRectangle(barX,barY,barX+filled-1,barY+2);}
            x+=barW+14;
        }
        if(timed){
            text("Time "_s,quiet);text(Clock(elapsedMs),textCol);x+=12;
            if(state==State::Rendering && etaMs){text("ETA "_s,quiet);text(Clock(etaMs),muted);}
        }
    }
};

// Status line (Live IPR active, Cycles stopped, errors) drawn right-aligned so it sits
// against the resolution readout; a message wider than the area starts at the left edge.
class StatusArea final : public GeUserArea {
public:
    String text;
    Bool GetMinSize(Int32& w,Int32& h) override {w=120;h=24;return true;}
    void DrawMsg(Int32,Int32,Int32,Int32,const BaseContainer&) override {
        OffScreenOn();SetClippingRegion(0,0,GetWidth(),GetHeight());
        DrawSetPen(COLOR_BG);DrawRectangle(0,0,GetWidth()-1,GetHeight()-1);
        if(text.IsEmpty())return;
        DrawSetTextCol(Vector(.635,.675,.706),COLOR_TRANS);
        const Bool fits=DrawGetTextWidth(text)<=GetWidth()-4;
        DrawText(text,fits?GetWidth()-2:2,GetHeight()/2,(fits?DRAWTEXT_HALIGN_RIGHT:DRAWTEXT_HALIGN_LEFT)|DRAWTEXT_VALIGN_CENTER);
    }
};

class HistogramArea final : public GeUserArea {
public:
	// No window (viewport IPR without the dialog): nothing to redraw.
	void Redraw(Bool threaded=false) { GeDialog* dialog=GetDialog(); if(dialog && dialog->IsOpen())GeUserArea::Redraw(threaded); }
    static constexpr Int32 kBins=128;
    UInt32 bins[3][kBins]{};
    Float clipLow=0,clipHigh=0;
    Bool valid=false;
    void Clear(){valid=false;clipLow=clipHigh=0;}
    static String Percent(Float v) {
        const Int32 tenths=Int32(v*10+.5);
        return String::IntToString(tenths/10)+String(".")+String::IntToString(tenths%10);
    }
    // RGB8 display pixels (after view transform); sampled to <=128K pixels.
    void Update(const UChar* rgb,Int pixels) {
        for(Int32 c=0;c<3;++c)for(Int32 k=0;k<kBins;++k)bins[c][k]=0;
        Int64 low=0,high=0,count=0;
        const Int step=Max(Int(1),pixels/131072);
        for(Int i=0;i<pixels;i+=step) {
            const UChar* p=rgb+i*3;
            for(Int32 c=0;c<3;++c)++bins[c][p[c]>>1];
            if(Max(p[0],Max(p[1],p[2]))>=254)++high;
            if(Max(p[0],Max(p[1],p[2]))<=1)++low;
            ++count;
        }
        clipLow=count?Float(low)*100/Float(count):0;clipHigh=count?Float(high)*100/Float(count):0;valid=count>0;
    }
    Bool GetMinSize(Int32& w,Int32& h) override {w=200;h=92;return true;}
    void DrawMsg(Int32,Int32,Int32,Int32,const BaseContainer&) override {
        const Int32 w=GetWidth(),h=GetHeight();
        if(w<8 || h<8)return;
        OffScreenOn();SetClippingRegion(0,0,w,h);
        DrawSetPen(Vector(.098,.11,.122));DrawRectangle(0,0,w-1,h-1);
        DrawSetPen(Vector(.17,.185,.2));
        for(Int32 q=1;q<4;++q)DrawLine(q*(w-1)/4,0,q*(w-1)/4,h-1);
        if(!valid) {
            DrawSetTextCol(Vector(.45,.49,.53),Vector(.098,.11,.122));
            DrawText("No frame yet"_s,w/2,h/2,DRAWTEXT_HALIGN_CENTER|DRAWTEXT_VALIGN_CENTER);return;
        }
        // Ignore the end bins for the scale so clipped black/white does not flatten the shape.
        UInt32 peak=1;
        for(Int32 c=0;c<3;++c)for(Int32 k=1;k<kBins-1;++k)peak=Max(peak,bins[c][k]);
        const Float top=2,height=Float(h-1)-top;
        auto level=[&](Int32 c,Float x)->Int32 {
            const Float u=x/Float(Max(1,w-1))*(kBins-1);const Int32 k=Int32(u);const Float f=u-k;
            const Float v=bins[c][k]*(1-f)+bins[c][Min(kBins-1,k+1)]*f;
            return Int32(Float(h-1)-Sqrt(Min(Float(1),v/peak))*height);
        };
        // Luminance-like fill (max of channels), then the three channel outlines.
        DrawSetPen(Vector(.2,.22,.24));
        for(Int32 x=0;x<w;++x){Int32 y=h-1;for(Int32 c=0;c<3;++c)y=Min(y,level(c,Float(x)));DrawLine(x,h-1,x,y);}
        const Vector colors[3]={Vector(.92,.35,.37),Vector(.35,.82,.55),Vector(.37,.55,.94)};
        for(Int32 c=0;c<3;++c) {
            DrawSetPen(colors[c]);
            Int32 previous=level(c,0);
            for(Int32 x=1;x<w;++x){const Int32 y=level(c,Float(x));DrawLine(x-1,previous,x,y);previous=y;}
        }
        String clip;
        if(clipLow>.05)clip+=String("Low ")+Percent(clipLow)+String("%  ");
        if(clipHigh>.05)clip+=String("High ")+Percent(clipHigh)+String("%");
        if(clip.IsPopulated()) {
            DrawSetTextCol(Vector(.91,.74,.47),Vector(.098,.11,.122));
            DrawText(clip,w-4,2,DRAWTEXT_HALIGN_RIGHT|DRAWTEXT_VALIGN_TOP);
        }
    }
};

struct PreparedFrameInfo
{
	Int32 width = 0, height = 0, total = 0;
	UInt64 epoch = 0, scene = 0, render = 0, sequence = 0, presentation = 0;
	Bool interactive = true;
};
// Immutable after preparation: display RGB and associated RGBA share all frame IDs.
struct PreparedPreviewFrame {
 PreparedFrameInfo info;
 maxon::BaseArray<UChar> rgb;
 maxon::BaseArray<Float32> view; // Display RGB as float, only while IPR (Viewport) is on.
 maxon::BaseArray<Float32> rgba;
 maxon::BaseArray<Float32> render; // Render-only display RGBA, kept only while a reference is composited (Snapshot source).
};

// PNG remains the existing 8-bit preview export. Quantize only at the SDK encoder
// boundary; never read the display bitmap/checker. Cinema owns final PNG16/EXR.
Bool SavePreparedPng(const maxon::StrongRef<PreparedPreviewFrame>& frame,const Filename& file) {
 iferr_scope_handler{return false;};
 if(!frame || frame->info.width<1 || frame->info.height<1 ||
    frame->rgba.GetCount()!=Int(frame->info.width)*frame->info.height*4)return false;
 AutoAlloc<BaseBitmap> bitmap;
 if(!bitmap || bitmap->Init(frame->info.width,frame->info.height,24)!=IMAGERESULT::OK)return false;
 // Public SDK straight flag describes these unassociated RGB values to the saver.
 BaseBitmap* alpha=bitmap->AddChannel(true,true);if(!alpha)return false;
 maxon::BaseArray<UChar> rgb,coverage;
 rgb.Resize(Int(frame->info.width)*3) iferr_return;
 coverage.Resize(frame->info.width) iferr_return;
 for(Int32 y=0;y<frame->info.height;++y) {
  for(Int32 x=0;x<frame->info.width;++x) {
   const Float32* p=frame->rgba.GetFirst()+(Int(y)*frame->info.width+x)*4;
   const Float a=presentation::Unit(p[3]);coverage[x]=UChar(a*255+.5);
   for(Int32 c=0;c<3;++c)rgb[Int(x)*3+c]=UChar(presentation::Unit(a>0?Float(p[c])/a:0)*255+.5f);
  }
  if(!bitmap->SetPixelCnt(0,y,frame->info.width,rgb.GetFirst(),3,COLORMODE::RGB,PIXELCNT::NONE) ||
     !alpha->SetPixelCnt(0,y,frame->info.width,coverage.GetFirst(),1,COLORMODE::GRAY,PIXELCNT::NONE))return false;
 }
 return bitmap->Save(file,FILTER_PNG,nullptr,SAVEBIT::ALPHA)==IMAGERESULT::OK;
}

// Final frame (toolbar button with the Render to Picture Viewer icon 12099): the complete Cyclex
// Final route (Final settings, motion blur) through the public RenderDocument on an owned clone,
// into an 8-bit display bitmap that the view shows. A plain click renders to the Picture Viewer; Shift+click renders here.
class FinalFrameThread final : public C4DThread
{
public:
	BaseDocument *document = nullptr; // Owned clone.
	BaseContainer rdata;
	AutoAlloc<BaseBitmap> bitmap;
	RENDERRESULT result = RENDERRESULT::OK;
	~FinalFrameThread() { End(true); BaseDocument::Free(document); }
	void Main() override
	{
		result = document && bitmap ? RenderDocument(document, rdata, nullptr, nullptr, bitmap, RENDERFLAGS::EXTERNAL | RENDERFLAGS::NODOCUMENTCLONE, Get()) :
			RENDERRESULT::OUTOFMEMORY;
	}
	const Char *GetThreadName() override { return "Cyclex Final Frame"; }
};

// IPR region of interest in IPR frame pixels (top-down, x1/y1 exclusive). Inactive = whole frame.
struct IprRegion
{
	Bool active = false;
	Int32 x0 = 0, y0 = 0, x1 = 0, y1 = 0;
	Int32 fw = 0, fh = 0; // whole-frame size these pixels refer to
};
// Keeps the same part of the picture when the IPR frame size changes (IPR scale, resolution).
inline void RescaleRegion(IprRegion& r, Int32 fw, Int32 fh)
{
	if (r.active && (r.fw != fw || r.fh != fh))
	{
		if (r.fw < 1 || r.fh < 1) { r = IprRegion(); return; }
		const Float sx = Float(fw) / r.fw, sy = Float(fh) / r.fh;
		r.x0 = ClampValue(Int32(r.x0 * sx + .5), Int32(0), fw - 1); r.x1 = ClampValue(Int32(r.x1 * sx + .5), r.x0 + 1, fw);
		r.y0 = ClampValue(Int32(r.y0 * sy + .5), Int32(0), fh - 1); r.y1 = ClampValue(Int32(r.y1 * sy + .5), r.y0 + 1, fh);
		r.fw = fw; r.fh = fh;
	}
}
inline Bool SameRegion(const IprRegion& a, const IprRegion& b)
{
	return a.active == b.active && (!a.active || (a.x0 == b.x0 && a.y0 == b.y0 && a.x1 == b.x1 && a.y1 == b.y1));
}

Bool ViewportIprEnabled(); // viewport_ipr.inc
class PreviewArea final : public GeUserArea
{
public:
	// No window (viewport IPR without the dialog): nothing to redraw.
	void Redraw(Bool threaded=false) { GeDialog* dialog=GetDialog(); if(dialog && dialog->IsOpen())GeUserArea::Redraw(threaded); }
	AutoAlloc<BaseBitmap> bitmap;
	IprRegion region;              // committed region (what the IPR session renders)
	Bool regionMode = false;       // Region toolbar toggle: the next left drag selects a region
	IprRegion shown;               // region the running IPR session renders (set by the dialog at session start)
	Bool regionDragging = false;   // left drag in progress (overlay only)
	Float dragX0 = 0, dragY0 = 0, dragX1 = 0, dragY1 = 0; // local view pixels while dragging
 maxon::StrongRef<PreparedPreviewFrame> frame; // Protected/published with bitmapLock.
	cxplat::RwLock bitmapLock;
	UInt64 bitmapRevision = 0, bitmapSequence = 0, bitmapEpoch = 0, bitmapSceneRevision = 0, bitmapPresentation=0;
 Int32 zoomMode=0;
 Float zoom=1,panX=0,panY=0;
    // Caller holds bitmapLock. Only owned presentation data is inspected.
    Float ImageScale() {
        if(!bitmap || bitmap->GetBw()<1 || bitmap->GetBh()<1)return 1;
        const Float fit=Min(Float(GetWidth())/bitmap->GetBw(),Float(GetHeight())/bitmap->GetBh());
        const Float fill=Max(Float(GetWidth())/bitmap->GetBw(),Float(GetHeight())/bitmap->GetBh());
        return zoomMode==0?fit:zoomMode==1?fill:zoom;
    }
    void NotifyViewChange() {
        BaseContainer action(BFM_ACTION);action.SetInt32(BFM_ACTION_ID,GetId());
        SendParentMessage(action);
    }
    // Maps the dragged view rectangle to IPR frame pixels through the shown image. The image shows
    // `shown` (the whole frame when inactive) at its own pixel size, so bitmap px * (shown size / bitmap size).
    void CommitRegion() {
        bitmapLock.LockShared();
        if(bitmap && bitmap->GetBw()>0 && bitmap->GetBh()>0) {
            const Float scale=ImageScale();
            const Int32 w=Max(1,Int32(bitmap->GetBw()*scale)),h=Max(1,Int32(bitmap->GetBh()*scale));
            const Float ox=Float(Int32((GetWidth()-w)/2+panX)),oy=Float(Int32((GetHeight()-h)/2+panY));
            const Float bw=Float(bitmap->GetBw()),bh=Float(bitmap->GetBh());
            const Float baseX=Float(shown.active?shown.x0:0),baseY=Float(shown.active?shown.y0:0);
            // Never the bitmap size: interactive frames are smaller than the IPR frame.
            const Int32 fw=shown.fw>0?shown.fw:bitmap->GetBw(),fh=shown.fh>0?shown.fh:bitmap->GetBh();
            const Float baseW=Float(shown.active?shown.x1-shown.x0:fw),baseH=Float(shown.active?shown.y1-shown.y0:fh);
            const auto toX=[&](Float view)->Int32 {const Float px=ClampValue((view-ox)/scale,Float(0),bw);return Int32(baseX+px*baseW/bw+.5f);};
            const auto toY=[&](Float view)->Int32 {const Float px=ClampValue((view-oy)/scale,Float(0),bh);return Int32(baseY+px*baseH/bh+.5f);};
            IprRegion next;next.active=true;next.fw=fw;next.fh=fh;
            next.x0=toX(Min(dragX0,dragX1));next.x1=toX(Max(dragX0,dragX1));
            next.y0=toY(Min(dragY0,dragY1));next.y1=toY(Max(dragY0,dragY1));
            const Bool whole=next.x0<=Int32(baseX) && next.y0<=Int32(baseY) && next.x1>=Int32(baseX+baseW) && next.y1>=Int32(baseY+baseH);
            if(whole){if(!shown.active)region=IprRegion();} // everything shown selected: nothing to crop
            else if(next.x1-next.x0>=2 && next.y1-next.y0>=2)region=next; // tiny drags are ignored
        }
        bitmapLock.UnlockShared();
    }
    // Pointer in view pixels. MouseDrag only paces the drag and reports Escape: the sign of its deltas
    // in a user area is not documented, and adding them drew the region mirrored.
    Bool DragPosition(Int32 channel,Float& x,Float& y) {
        BaseContainer state;
        if(!GetInputState(BFM_INPUT_MOUSE,channel,state))return false;
        Int32 px=state.GetInt32(BFM_INPUT_X),py=state.GetInt32(BFM_INPUT_Y);Global2Local(&px,&py);
        x=Float(px);y=Float(py);return true;
    }
    Bool InputEvent(const BaseContainer& msg) override {
        if(msg.GetInt32(BFM_INPUT_DEVICE)!=BFM_INPUT_MOUSE)return false;
        const Int32 channel=msg.GetInt32(BFM_INPUT_CHANNEL);
        if(channel==BFM_INPUT_MOUSELEFT && regionMode && bitmap && bitmap->GetBw()>0) {
            // Region select: drag a rectangle over the shown image; the IPR restarts with it on release.
            Int32 sx=msg.GetInt32(BFM_INPUT_X),sy=msg.GetInt32(BFM_INPUT_Y);Global2Local(&sx,&sy);
            dragX0=dragX1=Float(sx);dragY0=dragY1=Float(sy);regionDragging=true;
            MouseDragStart(channel,msg.GetInt32(BFM_INPUT_X),msg.GetInt32(BFM_INPUT_Y),MOUSEDRAGFLAGS::DONTHIDEMOUSE);
            Float dx=0,dy=0;
            while(MouseDrag(&dx,&dy,nullptr)==MOUSEDRAGRESULT::CONTINUE) {if(DragPosition(channel,dragX1,dragY1))Redraw();}
            const Bool cancelled=MouseDragEnd()==MOUSEDRAGRESULT::ESCAPE;
            regionDragging=false;
            if(!cancelled)CommitRegion();
            Redraw();return true;
        }
        if(channel==BFM_INPUT_MOUSEWHEEL) {
            Int32 x=msg.GetInt32(BFM_INPUT_X),y=msg.GetInt32(BFM_INPUT_Y);Global2Local(&x,&y);
            bitmapLock.LockShared();const Float oldScale=ImageScale();bitmapLock.UnlockShared();
            const Float next=ClampValue(oldScale*Pow(1.1,msg.GetFloat(BFM_INPUT_VSCROLL)/120),Float(.1),Float(8));
            const Float ratio=oldScale>0?next/oldScale:1;
            panX=ClampValue(x-GetWidth()*.5-(x-GetWidth()*.5-panX)*ratio,Float(-1000000),Float(1000000));
            panY=ClampValue(y-GetHeight()*.5-(y-GetHeight()*.5-panY)*ratio,Float(-1000000),Float(1000000));
            zoomMode=2;zoom=next;Redraw();NotifyViewChange();return true;
        }
        if(channel==BFM_INPUT_MOUSEMIDDLE || channel==BFM_INPUT_MOUSERIGHT) {
            const Float previousX=panX,previousY=panY;
            Int32 startX=msg.GetInt32(BFM_INPUT_X),startY=msg.GetInt32(BFM_INPUT_Y);Global2Local(&startX,&startY);
            // SDK drag tracking waits for movement/cancellation; no manual input
            // busy-polling, sleeps, document access or render control is introduced.
            MouseDragStart(channel,msg.GetInt32(BFM_INPUT_X),msg.GetInt32(BFM_INPUT_Y),MOUSEDRAGFLAGS::DONTHIDEMOUSE);
            Float dx=0,dy=0;
            while(MouseDrag(&dx,&dy,nullptr)==MOUSEDRAGRESULT::CONTINUE) {
                Float x=0,y=0;
                if(!DragPosition(channel,x,y))continue;
                panX=ClampValue(previousX+x-startX,Float(-1000000),Float(1000000));
                panY=ClampValue(previousY+y-startY,Float(-1000000),Float(1000000));Redraw();
            }
            if(MouseDragEnd()==MOUSEDRAGRESULT::ESCAPE){panX=previousX;panY=previousY;}
            Redraw();return true;
        }
        return false;
    }
	Bool GetMinSize(Int32& w, Int32& h) override
	{
		w = 320;
		h = 200;
		return true;
	}
	void DrawMsg(Int32, Int32, Int32, Int32, const BaseContainer&) override
	{
		bitmapLock.LockShared();
		finally
		{
			bitmapLock.UnlockShared();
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
		// IPR (Viewport) owns the session: the window shows no image, so it does not scale and redraw
		// every frame a second time. Render in the window takes the IPR back.
		if (ViewportIprEnabled())
		{
			DrawSetTextCol(Vector(0.55), COLOR_TRANS);
			DrawText("Cyclex IPR is shown in the viewport. Press Render here to show it in this window."_s,
				GetWidth() / 2, GetHeight() / 2, DRAWTEXT_HALIGN_CENTER | DRAWTEXT_VALIGN_CENTER);
			return;
		}
		if (!bitmap || bitmap->GetBw() <= 0 || bitmap->GetBh() <= 0)
			return;
        const Float scale=ImageScale();
		const Int32 w = Max(1, Int32(bitmap->GetBw() * scale));
		const Int32 h = Max(1, Int32(bitmap->GetBh() * scale));
		// The sampled scaler is slow and runs on the main thread at every panel redraw. Navigation
		// frames are replaced within tens of ms, so they take the fast system filter; settled
		// frames and 1:1 drawing keep the sampled one.
		const Bool navigation = frame && frame->info.interactive;
		const Int32 filter = navigation || (w == bitmap->GetBw() && h == bitmap->GetBh()) ? BMP_NORMAL : BMP_NORMALSCALED;
		DrawBitmap(bitmap,
							 Int32((GetWidth() - w) / 2 + panX),
							 Int32((GetHeight() - h) / 2 + panY),
							 w,
							 h,
							 0,
							 0,
							 bitmap->GetBw(),
							 bitmap->GetBh(),
							 filter);
		if (regionDragging) { // selection rectangle in the mint accent (#00ffc4), 1 px
			DrawSetPen(Vector(0, 1, 0.769));
			const Int32 l = Int32(Min(dragX0, dragX1)), r = Int32(Max(dragX0, dragX1));
			const Int32 t = Int32(Min(dragY0, dragY1)), b = Int32(Max(dragY0, dragY1));
			DrawRectangle(l, t, r, t); DrawRectangle(l, b, r, b); DrawRectangle(l, t, l, b); DrawRectangle(r, t, r, b);
		}
	}
};

// SPDX-License-Identifier: GPL-3.0-or-later
// Own latest-frame queue; cached CPU profile conversion follows Maxon's
// examples_ocio.cpp. No document, bitmap, camera, or GUI access on this thread.
struct RawPreviewFrame {
 maxon::BaseArray<Float32> pixels;
 PreparedFrameInfo info;
 maxon::BaseArray<Float32> planes; // IPR AOV planes of `passes` in aov catalog order (worker format 3), top-down
 UInt64 passes=0;
 UInt32 extraPlanes=0,extraGroups=0; // Light Group (first extraGroups) / Puzzle Matte planes after the AOV planes, 3 floats each
};
// Enabled Cyclex AOVs that the IPR can preview: fixed per IPR session (worker passes are per session).
inline UInt64 IprAovMask(BaseDocument* doc){
 const BaseVideoPost* node=FindRenderSettings(doc);
 return node?save_here::MultiPassMask(node->GetDataInstanceRef())&aov::ConnectedMask():0;
}
inline Int32 AovCount(UInt64 mask){Int32 n=0;for(UInt i=0;i<aov::kCount;++i)if(mask&(UInt64(1)<<i))++n;return n;}
// Light Group / Puzzle Matte planes of the IPR session (same Render Settings node as IprAovMask).
inline void IprExtra(BaseDocument* doc,save_here::ExtraLayout& out){
 const BaseVideoPost* node=FindRenderSettings(doc);
 if(!node){out.spec={};out.labels.Reset();out.layers.Reset();out.buffers.Reset();return;}
 iferr(save_here::BuildExtra(node->GetDataInstanceRef(),doc,out)){out.spec={};out.labels.Reset();}
}
Bool ViewportIprEnabled(); // viewport_ipr.inc
class DisplayPreparation
{
	cxplat::RwLock _inputLock, _outputLock;
	cxplat::Event _event{false, false};
	maxon::ThreadRef _thread;
	maxon::StrongRef<presentation::Snapshot> _view;
 maxon::StrongRef<RawPreviewFrame> _input, _latest;
	maxon::StrongRef<PreparedPreviewFrame> _output;
	PreparedFrameInfo _inputInfo;
	volatile cxplat::Atomic32 _stop = 1, _inputReady = 0, _ready = 0, _failed = 0, _done = 1;
	Bool _started = false, _working = false; // _working is protected by _inputLock.
	// A newer Look snapshot always preempts (latest wins while dragging); a newer
	// interactive image preempts a full one. Same-view interactive images finish,
	// avoiding the former perpetual cancellation.
	// Run-thread only. Bounded Look preemption: at most kMaxViewPreemptions frames in
	// a row are dropped for a newer Look, then one is always published, so a fast
	// slider drag still updates the image instead of cancelling forever.
	static constexpr UInt32 kMaxViewPreemptions = 2;
	UInt32 _viewPreemptions = 0;
	volatile cxplat::Atomic64 _dropFull = 0; // Full frames up to this sequence lost their camera.
	volatile cxplat::Atomic64 _interactiveNsPerPixel = 0; // colour cost of the last interactive frame
	// 0 keep going, 1 newer interactive image (unbounded, as before), 2 newer Look (bounded).
	Int32 Superseded(const PreparedFrameInfo& info, const maxon::StrongRef<presentation::Snapshot>& view, Bool allowView)
	{
		if (!info.interactive && info.sequence <= UInt64(cxplat::CompareExchange64(&_dropFull, 0, 0)))
			return 1;
		if (!cxplat::CompareExchange(&_inputReady, 0, 0))
			return 0;
		_inputLock.LockShared();
		const Bool newerView = allowView && _view && view && _view->generation != view->generation;
		const Bool newerImage = !info.interactive && _inputInfo.interactive && _inputInfo.sequence > info.sequence;
		_inputLock.UnlockShared();
		return newerImage ? 1 : (newerView ? 2 : 0);
	}
	Bool Run()
	{
		iferr_scope_handler
		{
			return false;
		};
		maxon::StrongRef<RawPreviewFrame> raw;
		maxon::BaseArray<Vector32> colors,converted;
		while (!cxplat::CompareExchange(&_stop, 0, 0))
		{
			if (!cxplat::CompareExchange(&_inputReady, 0, 0))
			{
				_event.Wait(20);
				continue;
			}
			PreparedFrameInfo info;
            maxon::StrongRef<presentation::Snapshot> view;
			_inputLock.Lock();
			const Bool ready = cxplat::Exchange(&_inputReady, 0) != 0;
			if (ready)
			{
				raw = _input; _input=nullptr;
				info = _inputInfo; view=_view; info.presentation=view?view->generation:0;
				_working = true;
			}
			_inputLock.Unlock();
			if (!ready || !raw || !view)
				continue;
			finally
			{
				_inputLock.Lock();
				_working = false; // Publication precedes this handoff, including error exits.
				_inputLock.Unlock();
			};
			const UInt64 started = MonotonicUs();
			const Int pixels = Int(info.width) * info.height;
			// Frame-sized scratch reused across frames: each parallel band owns its slice.
			// Shrink after a much larger frame so a one-off full preview does not keep
			// hundreds of MB for the dialog's lifetime.
			if (colors.GetCount() < pixels || colors.GetCount() > pixels * 2)
			{
				colors.Reset(); converted.Reset();
				colors.Resize(pixels) iferr_return;
				converted.Resize(pixels) iferr_return;
			}
			const Bool allowViewPreemption = _viewPreemptions < kMaxViewPreemptions;
            maxon::StrongRef<PreparedPreviewFrame> prepared=NewObj(PreparedPreviewFrame) iferr_return;
            prepared->info=info;
            prepared->rgb.Resize(pixels*3) iferr_return;
            prepared->rgba.Resize(pixels*4) iferr_return;
            const Bool keepView=ViewportIprEnabled();
            if(keepView){prepared->view.Resize(pixels*3) iferr_return;}
            const Bool keepRender=view->imageEnabled && view->reference;
            if(keepRender){prepared->render.Resize(pixels*4) iferr_return;}
			// 0 running, 1 stop, 2 superseded by image, 3 non-finite input, 4 superseded by Look.
			volatile cxplat::Atomic32 outcome = 0;
			constexpr Int32 bandRows = 8;
			const Int32 bands = (info.height + bandRows - 1) / bandRows;
			const Float32* rawPixels = raw->pixels.GetFirst();
			Vector32* colorBase = colors.GetFirst();
			Vector32* convertedBase = converted.GetFirst();
			// IPR AOV channel (>=3): the selected plane replaces the beauty before the Look. Data passes
			// (Z/Position/Normal/Roughness/UV/denoising) skip the view transform; Z-like single channels are
			// normalized by the frame maximum (background depth excluded) for display only.
			const Float32* plane = nullptr; Int32 planeChannels = 0; Bool planeData = false; Float32 planeScale = 1;
			if (view->channel >= 3 && (raw->passes || raw->extraPlanes))
			{
				const Int32 wanted = view->channel - 3; Int32 slot = 0; Int offset = 0;
				const Int32 extraSlot = wanted - AovCount(raw->passes);
				if (extraSlot >= 0 && extraSlot < Int32(raw->extraPlanes))
				{
					const Int extraOffset = Int(pixels) * (Int(aov::Channels(raw->passes)) + Int(extraSlot) * 3);
					if (raw->planes.GetCount() >= extraOffset + Int(pixels) * 3) { plane = raw->planes.GetFirst() + extraOffset; planeChannels = 3; planeData = UInt32(extraSlot) >= raw->extraGroups; }
				}
				else
				for (UInt i = 0; i < aov::kCount; ++i)
					if (raw->passes & (UInt64(1) << i))
					{
						const Int32 count = Int32(aov::catalog[i].channels);
						if (slot == wanted)
						{
							if (raw->planes.GetCount() >= offset + Int(pixels) * count) { plane = raw->planes.GetFirst() + offset; planeChannels = count; planeData = aov::Data(unsigned(i)); }
							break;
						}
						offset += Int(pixels) * count; ++slot;
					}
				if (plane && planeChannels == 1)
				{
					Float32 maximum = 0;
					for (Int p = 0; p < pixels; ++p) { const Float32 v = plane[p]; if (v > maximum && v < 1e9f) maximum = v; }
					planeScale = maximum > 0 ? 1 / maximum : 1;
				}
			}
			static const Float32 opaque[4] = { 0, 0, 0, 1 };
			// Pure per-pixel work; the converter is a MAXON_REFERENCE_CONST processor
			// with a const Convert, shared read-only by the bands.
			maxon::ParallelFor::Dynamic(Int32(0), bands, [&](Int32 band) -> maxon::Result<void>
			{
				iferr_scope;
				if (cxplat::CompareExchange(&outcome, 0, 0))
					return maxon::OK;
				if (cxplat::CompareExchange(&_stop, 0, 0))
				{
					cxplat::CompareExchange(&outcome, 1, 0);
					return maxon::OK;
				}
				if (const Int32 reason = Superseded(info, view, allowViewPreemption))
				{
					cxplat::CompareExchange(&outcome, reason == 2 ? 4 : 2, 0);
					return maxon::OK;
				}
				const Int32 row = band * bandRows, rows = Min(bandRows, info.height - row), count = info.width * rows;
				const Int first = Int(row) * info.width;
				const Float32 *input = rawPixels + first * 4;
				Vector32 *rgb = colorBase + first;
				for (Int32 i = 0; i < count; ++i, input += 4)
				{
					if (!(input[0] > -1e30f && input[0] < 1e30f && input[1] > -1e30f && input[1] < 1e30f &&
								input[2] > -1e30f && input[2] < 1e30f && input[3] > -1e30f && input[3] < 1e30f))
					{
						cxplat::CompareExchange(&outcome, 3, 0);
						return maxon::OK;
					}
					if (plane)
					{
						const Float32* src = plane + (first + i) * planeChannels;
						Vector32 v = planeChannels == 1 ? Vector32(src[0] * planeScale) : Vector32(src[0], src[1], src[2]);
						for (Int32 k = 0; k < 3; ++k) if (!(v[k] > -1e30f && v[k] < 1e30f)) v[k] = 0;
						rgb[i] = planeData ? v : presentation::AdjustLinear(*view, v);
						continue;
					}
					// Cycles Combined is associated. Transform straight RGB, preserve raw alpha.
                    rgb[i]=presentation::PrepareStraight(*view,input);
				}
				const maxon::ImageConstBuffer source(reinterpret_cast<const maxon::Pix *>(rgb),
																						 maxon::PixelFormats::RGB::F32());
				const maxon::ImageMutableBuffer target(
					reinterpret_cast<maxon::Pix *>(convertedBase + first),
					maxon::PixelFormats::RGB::F32());
                if (view->identity || (plane && planeData)) CopyMem(rgb, convertedBase + first, count * SIZEOF(Vector32));
                else if (view->lut) view->lut->Apply(rgb, convertedBase + first, count);
                else { view->converter.Convert(source, target, count) iferr_return; }
                for(Int32 i=0;i<count;++i) {
                    const Int32 y=row+i/info.width,x=i%info.width;
                    const Int pixel=first+i;
                    const Float32* inputPixel=plane?opaque:rawPixels+pixel*4;
                    Float32* rgba=prepared->rgba.GetFirst()+pixel*4;
                    presentation::ComposeRgba(*view,convertedBase[pixel],inputPixel,x,y,info.width,info.height,rgba);
                    if(keepRender) { // same SDR clamp and render alpha as ComposeRgba, without the reference
                        Float32* own=prepared->render.GetFirst()+pixel*4;
                        const Float32 ra=view->renderEnabled?presentation::Unit(view->renderOpacity*(view->useAlpha?presentation::Unit(inputPixel[3]):1)):0;
                        for(Int32 k=0;k<3;++k)own[k]=presentation::Unit(convertedBase[pixel][k])*ra;own[3]=ra;
                    }
                    const Vector32 shown=presentation::DisplayColor(*view,convertedBase[pixel],inputPixel,rgba,x,y);
                    UChar* bytes=prepared->rgb.GetFirst()+pixel*3;
                    for(Int32 k=0;k<3;++k)bytes[k]=UChar(shown[k]*255+.5f);
                    if(keepView){Float32* out=prepared->view.GetFirst()+pixel*3;for(Int32 k=0;k<3;++k)out[k]=shown[k];}
                }
				return maxon::OK;
			}) iferr_return;
			const cxplat::Atomic32 result = cxplat::CompareExchange(&outcome, 0, 0);
			if (result == 1)
				return true;
			if (result == 3)
				return false;
			if (result == 2 || result == 4)
			{
				if (result == 4) ++_viewPreemptions;
				continue;
			}
			const UInt64 colorUs = MonotonicUs() - started;
			if (info.interactive && pixels > 0)
				cxplat::Exchange64(&_interactiveNsPerPixel, cxplat::Atomic64(colorUs * 1000 / UInt64(pixels)));
			Trace(kTraceColorUs,
						nullptr,
						0,
						info.render,
						Int32(colorUs),
						0,
						0,
						info.sequence,
						info.epoch,
						0,
						0,
						info.scene);
			if (cxplat::CompareExchange(&_stop, 0, 0))
				return true;
			_outputLock.Lock();
			_viewPreemptions = 0; // a frame was published
			maxon::Swap(prepared, _output);
			cxplat::Exchange(&_ready, 1);
			_outputLock.Unlock();
			SpecialEventAdd(kCinecyclesPreviewEventId); // Present now instead of at the next timer tick.
			Trace(kTracePrepared, nullptr, 0, info.render, 0, 0, 0, info.sequence, info.epoch, 0, 0, info.scene);
		}
		return true;
	}

public:
	~DisplayPreparation()
	{
		Shutdown();
	}
	UInt64 InteractiveNsPerPixel() const
	{
		return UInt64(cxplat::Load64(&_interactiveNsPerPixel));
	}
	Bool Start(const maxon::StrongRef<presentation::Snapshot>& view, Bool keepFrame=false)
	{
		iferr_scope_handler
		{
			return false;
		};
		Shutdown();
		_view = view;
		_working = false; // The old job has already joined in Shutdown.
		_input=nullptr; if(!keepFrame)_latest=nullptr;
		_output=nullptr;
		cxplat::Exchange64(&_dropFull, 0);
		cxplat::Exchange(&_inputReady, 0);
		cxplat::Exchange(&_ready, 0);
		cxplat::Exchange(&_failed, 0);
		cxplat::Exchange(&_stop, 0);
		cxplat::Exchange(&_done, 0);
		if (!_event.Valid())
			return false;
		_thread = maxon::ThreadRef::Create(
			[this]() -> maxon::Result<void>
			{
				finally
				{
					cxplat::Exchange(&_done, 1);
					SpecialEventAdd(kCinecyclesPreviewEventId);
				};
				if (!Run()) cxplat::Exchange(&_failed, 1);
				return maxon::OK;
			}) iferr_return;
		_thread.Start() iferr_return;
		_started = true;
		return true;
	}
	Bool Submit(const Float32 *pixels, const PreparedFrameInfo& info, const Float32* planes=nullptr, UInt64 passes=0, UInt32 extraPlanes=0, UInt32 extraGroups=0)
	{
		iferr_scope_handler
		{
			return false;
		};
		if (cxplat::CompareExchange(&_stop, 0, 0))
			return false;
		maxon::StrongRef<RawPreviewFrame> replacement=NewObj(RawPreviewFrame) iferr_return;
        replacement->pixels.Resize(Int(info.width)*info.height*4) iferr_return;
        replacement->info=info;
        CopyMem(pixels,replacement->pixels.GetFirst(),replacement->pixels.GetCount()*sizeof(Float32));
        if(planes&&(passes||extraPlanes)){
            replacement->planes.Resize(Int(info.width)*info.height*(Int(aov::Channels(passes))+3*Int(extraPlanes))) iferr_return;
            CopyMem(planes,replacement->planes.GetFirst(),replacement->planes.GetCount()*sizeof(Float32));
            replacement->passes=passes;replacement->extraPlanes=extraPlanes;replacement->extraGroups=extraGroups;
        }
		_inputLock.Lock();
		_input=replacement; _latest=replacement;
		_inputInfo = info;
		cxplat::Exchange(&_inputReady, 1);
		_inputLock.Unlock();
		_event.Notify();
		return true;
	}
	// The camera moved: stop converting full frames received so far. Frames received later are not affected.
	void DropFullFrames()
	{
		_inputLock.LockShared();
		cxplat::Exchange64(&_dropFull, cxplat::Atomic64(_inputInfo.sequence));
		_inputLock.UnlockShared();
	}
    void ClearFrame() {
        _inputLock.Lock();_input=nullptr;_latest=nullptr;cxplat::Exchange(&_inputReady,0);_inputLock.Unlock();
        _outputLock.Lock();cxplat::Exchange(&_ready,0);_output=nullptr;_outputLock.Unlock();
    }
    Bool SetView(const maxon::StrongRef<presentation::Snapshot>& view) {
        // Main/noDraw only. Snapshot refs are immutable and captured with each input.
        if(cxplat::CompareExchange(&_stop,0,0)) {
            if(!JoinIfFinished())return false;
        }
        if(!_started && !Start(view,true))return false;
        _inputLock.Lock();
        _view=view;
        cxplat::Exchange64(&_dropFull, 0); // A Look change redraws whatever frame is current.
        if(_latest){_input=_latest;_inputInfo=_latest->info;cxplat::Exchange(&_inputReady,1);}
        _inputLock.Unlock();
        _event.Notify();return true;
    }
	Bool Ready() const
	{
		return cxplat::CompareExchange(const_cast<volatile cxplat::Atomic32 *>(&_ready), 0, 0) != 0;
	}
	// Only the main/noDraw completion drain calls this. A frame being
	// converted is still pending even though Ready() has not been published.
	Bool HasPendingFrame()
	{
		_inputLock.LockShared();
		const Bool pending = _working || cxplat::CompareExchange(&_inputReady, 0, 0);
		_inputLock.UnlockShared();
		if (pending && (!_thread || _thread.Wait(maxon::Seconds(0))))
		{
			// An SDK-cancelled job may never enter Run/finally. Do not wait
			// forever for its unconsumed input or claim a complete final frame.
			cxplat::Exchange(&_failed, 1);
			return Ready();
		}
		return pending || Ready();
	}
	Bool Failed() const
	{
		return cxplat::CompareExchange(const_cast<volatile cxplat::Atomic32 *>(&_failed), 0, 0) != 0;
	}
	Bool Take(maxon::StrongRef<PreparedPreviewFrame>& frame)
	{
		if (!_outputLock.TryLock())
			return false;
		const Bool ready = cxplat::Exchange(&_ready, 0) != 0;
		if (ready)
		{
			maxon::Swap(frame, _output);
		}
		_outputLock.Unlock();
		return ready;
	}
	void StopAsync()
	{
		cxplat::Exchange(&_stop, 1);
		_event.Notify();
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
		_view=nullptr;
	}
};

// Identity of the image last copied for the editor view (viewport_ipr.inc).
struct ViewportFrameKey
{
	UInt64 epoch = 0, sequence = 0, presentation = 0;
	const void *frame = nullptr;
	Bool valid = false;
	Bool operator==(const ViewportFrameKey& other) const
	{
		return valid == other.valid && epoch == other.epoch && sequence == other.sequence &&
			presentation == other.presentation && frame == other.frame;
	}
};

// Defined in viewport_ipr.inc. Size of the rendered frame in the editor view while IPR (Viewport) is on.
Bool ViewportIprSize(BaseDocument *document, Int32& width, Int32& height);
Bool ViewportIprEnabled();
void SetViewportIpr(const BaseDocument *owner); // viewport_ipr.inc; null switches the mode off

class PreviewDialog final : public GeDialog
{
	// IPR (Viewport) can run this backend while the window is closed. Then gadgets are not touched and
	// the session controls keep the values written by SyncRenderControls.
	Bool _headless = false;
	Bool _startingForViewport = false; // Command(kRender) issued by IPR (Viewport), not by the window.
	Int32 _controls[7] = { 0, 1, 1, 1024, 192, 4, 0 };
	Int32 *ControlValue(Int32 id)
	{
		static constexpr Int32 ids[7] = { kCameraMode, kDevice, kScale, kSamples, kInteractiveEdge, kInteractiveSamples, kInputResolution };
		for (Int32 i = 0; i < 7; ++i)
			if (ids[i] == id) return &_controls[i];
		return nullptr;
	}
	template <typename... A> Bool SetInt32(Int32 id, Int32 value, A... rest)
	{
		if (Int32 *control = ControlValue(id)) *control = value;
		return _headless ? false : GeDialog::SetInt32(id, value, rest...);
	}
	Bool GetInt32(Int32 id, Int32& value)
	{
		if (!_headless) return GeDialog::GetInt32(id, value);
		const Int32 *control = ControlValue(id);
		if (control) value = *control;
		return control != nullptr;
	}
	Bool GetBool(Int32 id, Bool& value) { return _headless ? false : GeDialog::GetBool(id, value); }
	template <typename... A> Bool SetBool(Int32 id, A... rest) { return _headless ? false : GeDialog::SetBool(id, rest...); }
	template <typename... A> Bool SetFloat(Int32 id, A... rest) { return _headless ? false : GeDialog::SetFloat(id, rest...); }
	Bool SetString(Int32 id, const String& text) { return _headless ? false : GeDialog::SetString(id, text); }
	Bool Enable(Int32 id, Bool enabled) { return _headless ? false : GeDialog::Enable(id, enabled); }
	Bool FreeChildren(Int32 id) { return _headless ? false : GeDialog::FreeChildren(id); }
	Bool AddChild(Int32 id, Int32 child, const String& text) { return _headless ? false : GeDialog::AddChild(id, child, text); }
	void SetTimer(Int32 timer) { if (!_headless) GeDialog::SetTimer(timer); }

	PreviewArea _area;
 HistogramArea _histogram;
 ReadoutArea _readout;
 StatusArea _statusArea;
 String _statusText; // last status message; kStatus is the StatusArea
 UInt64 _histogramTick=0;
 UInt64 _histogramPresentation=0;
 Bool _histogramPending=false; // a throttled frame still needs its histogram
 SquareViewButton _settingsButton,_playButton,_stopButton,_reloadButton,_copyButton,_regionButton,_finalButton,_denoiseButton,_feedbackButton;
	// Live Update freeze toggles (geometry, particles/cloner/instances, materials/textures): pressed = Manual.
	SquareViewButton _freezeButtons[3];
	Int32 _thawPolicy[3] = { 0, 0, 0 }; // Policy restored when a category is unfrozen (Live or On Release).
 // Native Attribute Manager panels (owned by the dialog; slot 0 Color / Output, slot 1 AOV), the tab each
 // shows, and the node/document they currently show.
 DescriptionCustomGui* _attr[2]={nullptr,nullptr};Int32 _attrTab[2]={0,0};BaseDocument* _attrDocument=nullptr;BaseList2D* _attrNode=nullptr;
 // Inspector switch buttons (Color / Output, AOV, References, Render): multi-select, one section each.
 SquareViewButton _chipColor,_chipAov,_chipReferences,_chipRender;
 Bool _chipOn[4]={true,false,false,false};
 // Column weights of the image | panel split; the splitter is dragged by the user and kept while the plugin lives.
 BaseContainer _bodyWeights;Bool _bodyWeightsSet=false;
 Bool _denoise=false; // Mirrors render::Denoise of the active Cyclex settings (toolbar toggle).
 Float _imageSplit=.5; // Reference wipe position, 0..1 of the image width.
 Int32 _selectedChannel=2; // presentation::Snapshot channel: 0 RGB, 1 Alpha, 2 RGBA, 3+k AOV k of _aovMask
 Bool _blackWhite=false;
 UInt64 _aovMask=0; // IPR AOV set of the running session (Render Settings > AOV, enabled passes)
 IprRegion _regionSession; // IPR region of the running session: fixed per session like _aovMask
 save_here::ExtraLayout _extraLayout; // Light Group / Puzzle Matte planes of the running session (after the AOV planes)
 maxon::BaseArray<Float32> _pendingPlanes; // transport thread: planes of the frame delivered next
 Bool _pendingPlanesValid=false; UInt32 _pendingPlanesW=0,_pendingPlanesH=0;
 Bool _wantedPanelVisible=true,_panelLayoutPending=false,_panelLayoutInitialized=false;
	DisplayPreparation _prepare;
	maxon::StrongRef<PreparedPreviewFrame> _displayFrame;
	FinalFrameThread _finalFrame;Bool _finalFrameRunning=false,_finalShown=false; // _finalShown: the view shows the Final frame
	AutoAlloc<BaseBitmap> _backBitmap;
	maxon::ThreadRef _thread;
	Bytes _payload;
	preview::Lifecycle _life;
	delta::Mailbox _mailbox;
	IncrementalScene *_incremental = nullptr;
	Bool _monitor = true, _closing = false;
	volatile cxplat::Atomic64 _ackScene = 0, _ackRender = 0;
	volatile cxplat::Atomic32 _ackReady = 0;
	Int32 _pixelWidth = 0, _pixelHeight = 0, _displayWidth = 0, _displayHeight = 0, _pixelTotal = 0,
				_displayTotal = 0;
	UInt64 _pixelEpoch = 0, _pixelScene = 0, _displayEpoch = 0, _displayScene = 0;
	UInt64 _incomingEpoch = 0, _incomingScene = 0, _incomingSequence = 0;
	Bool _transportInteractive = true, _pixelInteractive = true, _displayInteractive = true;
	preview::PresentationBudget _displayBudget;
	Bool _reloadRequested = false, _suppressFrames = false, _finalCamera = false;
	Bool _notificationDirty = false;
	volatile cxplat::Atomic64 _wantedRevision = 0;
	UInt64 _revision = 0;
	Bool _inTick = false, _capturing = false;
	const char *_captureStage = "not started";
	maxon::BaseArray<Float32> _pixels, _displayPixels;
	OcioConverter *_ocio = nullptr; // Owned and used only on the main thread.
	maxon::BaseArray<Vector32> _colorRow;
	maxon::StrongRef<presentation::Snapshot> _view;
 presentation::Options _viewOptions;
 maxon::StrongRef<presentation::Reference> _reference;
 maxon::BaseArray<maxon::CString> _displays,_views;
 UInt64 _viewGeneration=0,_displayPresentation=0,_viewDocumentStamp=0;
 Bool _rightPanelVisible=true; // UI state only; never enters scene/settings/IPC.
 BaseDocument* _viewDocument=nullptr; // identity only, reacquired before access
 Filename _referenceFile;
	maxon::BaseArray<UChar> _byteRow;
	Bool _hasFrame = false;
	Bool _displayActive = false, _displayFailed = false, _joined = false, _stopRequested = false;
	Int32 _displayRow = 0;
	UInt64 _lastScenePoll = 0, _lastMotionPoll = 0;
	UInt64 _heldSince = 0; // Mouse-held start or last On Release refresh while held (ms).
	UInt64 _lastRedrawProbe = 0;
	// Main-thread camera observation; independent of render/transport revision.
	UInt64 _cameraGeneration = 0, _cameraFingerprint = 0, _cameraIdentity = 0;
	BaseDraw *_cameraView = nullptr; // Identity only, never dereferenced later.
	UChar _cameraValues[kPreviewCameraBytes]{};
 Char _feedbackDocument[4096]{};
	Bool _cameraObserved = false;
	// Frame metadata follows the same ownership exchange as its pixel buffer.
	UInt64 _receivedSequence = 0, _pixelRevision = 0, _pixelSequence = 0;
	UInt64 _displayRevision = 0, _displaySequence = 0;
	volatile cxplat::Atomic64 _coreMoves = 0, _timerTicks = 0;
	UInt64 _cloneMs = 0, _exportMs = 0, _maxDisplayMs = 0, _firstFrameMs = 0, _renderStarted = 0;
	BaseDocument *_scene = nullptr; // Main-thread clone, never read by the worker thread.
	client::PathChar _directory[16000]{};
	client::PathChar _executable[16384]{};
	Int32 _width = 0, _height = 0;
	client::Result _result = client::Result::LaunchFailed;
	char _workerError[1025]{}; // Published by _workerFault=2; retained until explicit Start/Reload.
	volatile cxplat::Atomic32 _workerFault = 0; // 0 empty, 1 writing, 2 published.
	volatile cxplat::Atomic64 _pauseRequest = 0, _pauseAck = 0; // Packed UI generation + desired flag.
	volatile cxplat::Atomic32 _pauseAvailable = 0, _pauseUiDirty = 0;
	Bool _workerFaultShown = false;
	volatile cxplat::Atomic32 _finished = 0, _acceptCallbacks = 0;
	volatile cxplat::Atomic64 _sessionEpoch = 0;
	BaseDocument *_sessionDocument = nullptr; // Identity only, never dereferenced.
	StopReason _stopReason = StopReason::None;
	UInt64 _stopSince = 0, _lastStopReport = 0;
	volatile cxplat::Atomic32 _frameReady = 0, _samplesDone = 0, _samplesTotal = 0;
	// Wall clock of the current revision: set when it is queued, closed when samples reach total.
	volatile cxplat::Atomic64 _revisionStartMs = 0, _revisionEndMs = 0;
	// Main thread only: time spent paused in the current revision, excluded from Time/ETA.
	UInt64 _clockRevisionStart = 0, _pausedMs = 0, _pauseSinceMs = 0;
	cxplat::RwLock _pixelLock;
	Bool _pending = false;
	Bool _clay = false;
	Bool _iprUseFinal = false; // Mirrors kIprUseFinalId of the active Cyclex settings.
	Bool _iprAdaptive = true; // IPR Adaptive Sampling: Noise threshold is editable only while it is on.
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
		return !cxplat::CompareExchange(const_cast<volatile cxplat::Atomic32 *>(&_workerFault), 0, 0) &&
			cxplat::CompareExchange(const_cast<volatile cxplat::Atomic32 *>(&_acceptCallbacks), 0, 0) &&
			(!epoch || epoch == UInt64(cxplat::CompareExchange64(const_cast<volatile cxplat::Atomic64 *>(&_sessionEpoch), 0, 0)));
	}
	Bool PauseHeld() const
	{
		const auto request=UInt64(cxplat::CompareExchange64(const_cast<volatile cxplat::Atomic64 *>(&_pauseRequest),0,0));
		return (request&1) || request!=UInt64(cxplat::CompareExchange64(const_cast<volatile cxplat::Atomic64 *>(&_pauseAck),0,0));
	}
	static unsigned long long RequestedPause(void *context)
	{
		auto& self=*static_cast<PreviewDialog*>(context);
		return UInt64(cxplat::CompareExchange64(&self._pauseRequest,0,0));
	}
	static void AppliedPause(void *context, unsigned long long request)
	{
		auto& self=*static_cast<PreviewDialog*>(context);
		if(!self.AcceptCallbacks())return;
		cxplat::Exchange64(&self._pauseAck,cxplat::Atomic64(request));
		cxplat::Exchange(&self._pauseUiDirty,1);
		SpecialEventAdd(kCinecyclesPreviewEventId);
	}
	void PumpPause()
	{
		if(!GeIsMainThreadAndNoDrawThread() || !cxplat::Exchange(&_pauseUiDirty,0))return;
		Controls(_pending);ShowState();
	}
	static bool Cancel(void *context)
	{
		return !static_cast<PreviewDialog *>(context)->AcceptCallbacks() || maxon::ThreadRef::IsCurrentThreadCancelled();
	}
	static void WorkerIdentity(void *context,const client::PathChar *executable,const char *text,unsigned size,unsigned features)
 {
  auto& self=*static_cast<PreviewDialog*>(context);
  if (!self.AcceptCallbacks()) return;
  cxplat::Exchange(&self._pauseAvailable,preview_control::HasCapability(text,size)?1:0);
  cxplat::Exchange(&self._pauseUiDirty,1);SpecialEventAdd(kCinecyclesPreviewEventId);
#if defined(_WIN32)
  char path[49152]{};WideCharToMultiByte(CP_UTF8,0,executable,-1,path,sizeof(path),nullptr,nullptr);
#else
  const char* path=executable?executable:"";
#endif
  char message[53248]{};
  snprintf(message,sizeof(message),"%.*s exe=%s agreed_capabilities=0x%08x",int(size),text,path,features);
  FeedbackWorker(message,unsigned(strlen(message)),UInt64(cxplat::CompareExchange64(&self._sessionEpoch,0,0)),false,self._feedbackDocument);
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
		if (!self.AcceptCallbacks() || cxplat::CompareExchange(&self._workerFault, 1, 0)) return;
		const unsigned count = size < 1024 ? size : 1024;
		memcpy(self._workerError, text, count);
		self._workerError[count] = 0;
		cxplat::Exchange(&self._workerFault, 2);
		SpecialEventAdd(kCinecyclesPreviewEventId);
		FeedbackWorker(text,size,UInt64(cxplat::CompareExchange64(&self._sessionEpoch,0,0)),true,self._feedbackDocument);
	}
	static void TransportPhase(void *, unsigned phase, unsigned long long revision)
	{
		Trace(phase == 1 ? kTraceIpcSendStart : kTraceIpcSendDone, nullptr, 0, UInt64(revision));
	}
	static bool Changed(void *context)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		self._mailbox.DisplayCost(self._prepare.InteractiveNsPerPixel());
		return self.AcceptCallbacks() && !self.PauseHeld() && self._mailbox.Ready();
	}
	static bool Next(void *context, client::Options& options)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		if (!self.AcceptCallbacks() || self.PauseHeld() || !self._mailbox.Next())
			return false;
		const delta::Blob *packet = self._mailbox.Packet();
		options.payload = packet->data;
		options.payload_size = packet->size;
		options.width = client::Get32(packet->data + 8);
		options.height = client::Get32(packet->data + 12);
		options.revision = client::Get64(packet->data);
		options.incremental = true;
 options.required_features=render::kSettingsFeature|((self._aovMask||!extra::Empty(self._extraLayout.spec))?render::kDepthFeature:0u)|(self._regionSession.active?render::kWindowFeature:0u);
		const UInt32 flags = client::Get32(packet->data + 28);
		options.message_type = (flags & delta::kValidateFlag)
														 ? delta::kValidate
														 : ((flags & delta::kFull) ? delta::kLoad : delta::kUpdate);
		self._transportInteractive = (flags & delta::kInteractive) != 0;
		self._pixelLock.Lock();
		cxplat::Exchange64(&self._wantedRevision, cxplat::Atomic64(options.revision));
		// A newer reset does not invalidate a pending frame of this epoch.
		self._pixelLock.Unlock();
		cxplat::Exchange(&self._samplesDone, 0);
		cxplat::Exchange(&self._samplesTotal, cxplat::Atomic32(client::Get32(packet->data + 16)));
		cxplat::Exchange64(&self._revisionStartMs, cxplat::Atomic64(cxplat::NowMilliseconds()));
		cxplat::Exchange64(&self._revisionEndMs, 0);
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
		cxplat::Exchange64(&self._ackScene, cxplat::Atomic64(scene));
		cxplat::Exchange64(&self._ackRender, cxplat::Atomic64(render));
		cxplat::Exchange64(&g_trace.sceneRevision, cxplat::Atomic64(scene));
		cxplat::Exchange(&self._ackReady, 1);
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
		cxplat::Exchange(&self._samplesDone, cxplat::Atomic32(samples));
		cxplat::Exchange(&self._samplesTotal, cxplat::Atomic32(total));
		if (total && samples >= total) cxplat::CompareExchange64(&self._revisionEndMs, cxplat::Atomic64(cxplat::NowMilliseconds()), 0);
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
		// A newer scene is waiting: do not copy and convert a full-resolution frame that it replaces.
		// The last frame of a revision is kept, nothing may follow it.
		if (!self._transportInteractive && self._mailbox.Ready() &&
				cxplat::CompareExchange(&self._samplesDone, 0, 0) < cxplat::CompareExchange(&self._samplesTotal, 0, 0))
		{
			self._pendingPlanesValid = false;
			return true;
		}
		PreparedFrameInfo info;
		info.width = Int32(width);
		info.height = Int32(height);
		info.total = Int32(cxplat::CompareExchange(&self._samplesTotal, 0, 0));
		info.render = revision;
		info.epoch = self._incomingEpoch;
		info.scene = self._incomingScene;
		info.sequence = sequence;
		info.interactive = self._transportInteractive;
		// AOV planes of this frame arrived just before it (client calls the depth callback first).
		const Bool planes = self._pendingPlanesValid && self._pendingPlanesW == width && self._pendingPlanesH == height;
		self._pendingPlanesValid = false;
		return self._prepare.Submit(pixels, info, planes ? self._pendingPlanes.GetFirst() : nullptr, planes ? self._aovMask : 0,
			planes ? extra::Planes(self._extraLayout.spec) : 0u, extra::ColorPlanes(self._extraLayout.spec));
	}
	// Transport thread: worker frame format 3 delivers the AOV planes of _aovMask before the RGBA callback.
	static bool AovPlanes(void *context, const float *planes, unsigned width, unsigned height)
	{
		auto& self = *static_cast<PreviewDialog *>(context);
		if (!self.AcceptCallbacks()) return true;
		self._pendingPlanesValid = false;
		if (!planes || (!self._aovMask && extra::Empty(self._extraLayout.spec))) return true;
		const Int count = Int(width) * height * (Int(aov::Channels(self._aovMask)) + Int(extra::Channels(self._extraLayout.spec)));
		iferr (self._pendingPlanes.Resize(count)) return false;
		CopyMem(planes, self._pendingPlanes.GetFirst(), count * SIZEOF(Float32));
		self._pendingPlanesW = width; self._pendingPlanesH = height; self._pendingPlanesValid = true;
		return true;
	}

    void LogPresentationInputs(BaseDocument* doc) {
        if (!doc || !GeIsMainThreadAndNoDrawThread()) return;
        static Int32 reports = 0;
        if (reports >= 16) return;
        ++reports;
        String types = String("document color-management datatype=") +
            String::IntToString(doc->GetDataInstanceRef().GetType(DOCUMENT_COLOR_MANAGEMENT));
        if (auto* settings = FindRenderSettings(doc)) {
            const auto& data = settings->GetDataInstanceRef();
            for (Int32 id = presentation::DisplayEnabled; id <= presentation::CorrectionsEnabled; ++id)
                types += String(" | ") + String::IntToString(id) + String("=") + String::IntToString(data.GetType(id));
        }
        FeedbackContext context; context.path = "Cyclex IPR"_s;
        Feedback(FeedbackLevel::Info, "preview.ui.color_types"_s, types, context);
    }
    void SyncColorControls() {
        SetBool(kDisplayEnabled,_viewOptions.display);SetBool(kToneEnabled,_viewOptions.tone);SetBool(kCorrections,_viewOptions.corrections);
        SetFloat(kExposure,_viewOptions.exposure,-20,20,.1);SetFloat(kGamma,_viewOptions.gamma,.1,4,.05);
        SetFloat(kSaturation,_viewOptions.saturation,0,2,.05);
        const Bool ocio=_view && _view->ocio;
        Enable(kToneEnabled,_viewOptions.display && ocio);Enable(kDisplayName,_viewOptions.display && ocio);
        Enable(kViewName,_viewOptions.display && _viewOptions.tone && ocio);
        Enable(kExposure,_viewOptions.corrections);Enable(kGamma,_viewOptions.corrections);Enable(kSaturation,_viewOptions.corrections);
        Int32 display=0,view=0;
        for(Int i=0;i<_displays.GetCount();++i)if(String(_displays[i])==_viewOptions.displayName)display=Int32(i+1);
        for(Int i=0;i<_views.GetCount();++i)if(String(_views[i])==_viewOptions.viewName)view=Int32(i+1);
        SetInt32(kDisplayName,display);SetInt32(kViewName,view);
        SetString(kColorSummary,_view?_view->summary:String("Display not ready"));
        SyncConfigSource();
    }
    void ColorLists(BaseDocument* doc) {
        PreviewUiPhase("color.lists.enter");
        iferr_scope_handler {SetString(kColorSummary,String("OCIO: ")+String(err.ToString()));return;};
        _displays.Reset();_views.Reset();FreeChildren(kDisplayName);FreeChildren(kViewName);
        AddChild(kDisplayName,0,"Document display"_s);AddChild(kViewName,0,"Document view"_s);
        SetInt32(kDisplayName,0);SetInt32(kViewName,0);
        if(!_viewOptions.display || !_view || !_view->ocio) {
            PreviewUiPhase("color.lists.ready");return;
        }
        AutoAlloc<BaseDocument> scratch;
        presentation::Configure(doc,_viewOptions,scratch) iferr_return;
        if(scratch->GetDataInstanceRef().GetInt32(DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO) {
            _displays.CopyFrom(scratch->GetOcioDisplayColorSpaceNames()) iferr_return;
            _views.CopyFrom(scratch->GetOcioViewTransformNames()) iferr_return;
            for(Int i=0;i<_displays.GetCount();++i)AddChild(kDisplayName,Int32(i+1),String(_displays[i]));
            for(Int i=0;i<_views.GetCount();++i)AddChild(kViewName,Int32(i+1),String(_views[i]));
        }
        Int32 display=0,view=0;
        for(Int i=0;i<_displays.GetCount();++i)if(String(_displays[i])==_viewOptions.displayName)display=Int32(i+1);
        for(Int i=0;i<_views.GetCount();++i)if(String(_views[i])==_viewOptions.viewName)view=Int32(i+1);
        SetInt32(kDisplayName,display);SetInt32(kViewName,view);
        PreviewUiPhase("color.lists.ready");
    }
    Bool RefreshPresentation(BaseDocument* doc,Bool resubmit=true) {
        iferr_scope_handler {
            SetString(kColorSummary,String("Display error: ")+String(err.ToString()));
            FeedbackDeferred(FeedbackLevel::Error,"preview.display"_s,String(err.ToString()));return false;
        };
        auto* settings=FindRenderSettings(doc);
        const auto options=presentation::Read(settings?settings->GetDataInstance():nullptr);
        if(!presentation::Valid(options))return false;
        const Bool sameProfile=_view && doc==_viewDocument && presentation::SameProfile(options,_viewOptions) &&
            presentation::DocumentStamp(doc)==_viewDocumentStamp;
        maxon::StrongRef<presentation::Snapshot> next;
        if(sameProfile) {
            next=NewObj(presentation::Snapshot) iferr_return;
            next->converter=_view->converter;next->lut=_view->lut;next->lutError=_view->lutError;next->lutShare=_view->lutShare;next->identity=_view->identity;next->viewProfile=_view->viewProfile;next->displayProfile=_view->displayProfile;
            next->displayLabel=_view->displayLabel;next->viewLabel=_view->viewLabel;next->ocio=_view->ocio;
            presentation::UpdateAdjustments(*next,options);
        } else {
            LogPresentationInputs(doc);
            PreviewUiPhase("color.profile.enter");
            next=presentation::Make(doc,options) iferr_return;
            PreviewUiPhase("color.profile.ready");
        }
        _viewOptions=options;
        // Image layers are preview-only and are not passed to the worker or PV.
        if(_view && doc==_viewDocument) {
            next->channel=_view->channel;next->blackWhite=_view->blackWhite;next->position=_view->position;next->fit=_view->fit;next->split=_view->split;
            next->imageOpacity=_view->imageOpacity;next->renderOpacity=_view->renderOpacity;
            next->imageEnabled=_view->imageEnabled;next->renderEnabled=_view->renderEnabled;next->useAlpha=_view->useAlpha;
        } else {
            _reference=nullptr;_referenceFile=Filename();SetString(kImageName,"No image"_s);
            _prepare.ClearFrame();_displayActive=false;_hasFrame=false;_histogram.Clear();_histogram.Redraw();
            _displayFrame=nullptr;
            _area.bitmapLock.Lock();_area.frame=nullptr;if(_area.bitmap)_area.bitmap->FlushAll();_area.bitmapLock.Unlock();
            _area.Redraw();
            SelectChannel(2);SetInt32(kImagePosition,1);SetInt32(kImageFit,0);
            SetBool(kImageEnabled,true);SetBool(kRenderEnabled,true);SetBool(kUseAlpha,true);
            SetFloat(kImageOpacity,50,0,100,1);SetFloat(kRenderOpacity,100,0,100,1);
        }
        next->reference=_reference;next->generation=++_viewGeneration;_view=next;_viewDocument=doc;_viewDocumentStamp=presentation::DocumentStamp(doc);
        SyncColorControls();
        if(!sameProfile)ColorLists(doc);
        if(resubmit) {
            _displayActive=false;
            if(!_prepare.SetView(_view))return false;
            SetTimer(20);
        }
        return true;
    }
    // Channel menu order RGBA, RGB, Alpha -> Snapshot channel 2, 0, 1. Greyscale lives in Look > Preview.
    // Items 3+ are the enabled IPR AOVs (Snapshot channel 3+k, same number as the menu item).
    static Int32 ChannelOfMenu(Int32 item){return item==1?0:(item==2?1:(item>=3?item:2));}
    static Int32 MenuOfChannel(Int32 channel){return channel==0?1:(channel==1?2:(channel>=3?channel:0));}
    // Light Group names or Puzzle Matte slots changed: a new Cycles pass set needs a fresh IPR session.
    Bool ExtraChanged(BaseDocument* doc){save_here::ExtraLayout now;IprExtra(doc,now);return !extra::Same(now.spec,_extraLayout.spec);}
    void SelectChannel(Int32 channel) {
        _selectedChannel=ClampValue(channel,Int32(0),Int32(2+AovCount(_aovMask)+Int32(extra::Planes(_extraLayout.spec))));
        if(IsOpen())SetInt32(kChannelMode,MenuOfChannel(_selectedChannel));
    }
    void RebuildChannelMenu() {
        FreeChildren(kChannelMode);
        AddChild(kChannelMode,0,"RGBA"_s);AddChild(kChannelMode,1,"RGB"_s);AddChild(kChannelMode,2,"Alpha"_s);
        Int32 item=3;
        for(UInt i=0;i<aov::kCount;++i)if(_aovMask&(UInt64(1)<<i))AddChild(kChannelMode,item++,String("AOV: ")+String(aov::Label(unsigned(i))));
        for(const String& label:_extraLayout.labels)AddChild(kChannelMode,item++,label);
        if(_selectedChannel>2+AovCount(_aovMask)+Int32(extra::Planes(_extraLayout.spec)))_selectedChannel=2;
        SetInt32(kChannelMode,MenuOfChannel(_selectedChannel));
    }
    void SetBlackWhite(Bool value) {
        _blackWhite=value;if(IsOpen())SetBool(kBlackWhite,value);
    }
    // Zoom combo: Fit, Fill, fixed presets and, after a wheel zoom, the current percent.
    static constexpr Int32 kCustomZoom=99;
    void ZoomChoices() {
        static constexpr Int32 presets[]={25,50,100,200,400};
        FreeChildren(kZoomMode);AddChild(kZoomMode,0,"Fit"_s);AddChild(kZoomMode,1,"Fill"_s);
        const Int32 percent=Int32(_area.zoom*100+.5);Int32 selected=_area.zoomMode==2?kCustomZoom:_area.zoomMode;
        for(Int32 p:presets){AddChild(kZoomMode,100+p,String::IntToString(p)+String("%"));if(_area.zoomMode==2 && p==percent)selected=100+p;}
        if(selected==kCustomZoom)AddChild(kZoomMode,kCustomZoom,String::IntToString(percent)+String("%"));
        SetInt32(kZoomMode,selected);
    }
    // Config source: 0 document, 1 Cinema 4D / Redshift (ACES), 2 bundled Blender / Cycles, 3 custom.
    void SyncConfigSource() {
        const Filename& config=_viewOptions.config;
        SetInt32(kConfigSource,!config.IsPopulated()?0:config==presentation::CinemaConfig()?1:config==presentation::BlenderConfig()?2:3);
        Enable(kConfigSource,_viewOptions.display);
    }
    // Final output: Save Here is the first tab of the active Cyclex Render Settings.
    BaseVideoPost* FindSaveHere(BaseDocument* doc) {return FindRenderSettings(doc);}
    void UpdateSaveHere() {
        auto* doc=GetActiveDocument();BaseVideoPost* vp=FindSaveHere(doc);
        String text;
        if(!vp)text="Cyclex is not the active renderer; Save Here is in its Render Settings."_s;
        else if(!vp->GetDataInstanceRef().GetBool(save_here::Save,false))text="Save Here is off (Render Settings > Cyclex > Save Here)."_s;
        else {const Filename file=vp->GetDataInstanceRef().GetFilename(save_here::File);
            text=String("Save Here: ")+(file.IsPopulated()?file.GetString():String("no path (set it in Render Settings > Cyclex > Save Here)"));}
        SetString(kSaveHereInfo,text);Enable(kAddSaveHere,vp!=nullptr);
        // What the file contains vs. what this view shows (same Look = identical picture).
        if(!vp)SetString(kFileResult,"Cyclex is not the active renderer."_s);
        else {
            const auto& b=vp->GetDataInstanceRef();
            SetString(kFileResult,(b.GetBool(save_here::Save,false)?String():String("Save Here is off. If enabled, the file would be: "))+
                save_here::WritesText(b,doc)+String("\n")+save_here::VsIprText(b));
        }
    }
    Bool AddSaveHere() {
        // Turns Save Here on in the Cyclex Render Settings (Undo-able).
        auto* doc=GetActiveDocument();BaseVideoPost* vp=FindSaveHere(doc);
        if(!doc||!vp){UpdateSaveHere();return true;}
        if(!doc->StartUndo()){SetStatus("Cannot start Undo; Save Here was not changed."_s);return false;}
        doc->AddUndo(UNDOTYPE::CHANGE,vp);
        vp->GetDataInstanceRef().SetBool(save_here::Save,true);
        doc->EndUndo();EventAdd();
        UpdateSaveHere();SetStatus("Save Here enabled; set the path in Render Settings > Cyclex > Save Here."_s);
        return true;
    }
    // Add Object / Light / Camera tag: the existing tag commands (selected objects, one Undo).
    Bool AddTag(Int32 id) {
        CallCommand(id==kAddObjectTag?kCinecyclesObjectCommandId:id==kAddLightTag?kCinecyclesLightCommandId:kCinecyclesCameraCommandId);
        return true;
    }
    // Copy the displayed frame (display-referred RGB, what the viewer shows) to the clipboard.
    Bool CopyImage() {
        if(_finalShown && !_finalFrameRunning && _finalFrame.bitmap && _finalFrame.bitmap->GetBw()>0) {
            // The Final frame as rendered, including its alpha channel when the render has one.
            CopyToClipboard(_finalFrame.bitmap,kCinecyclesStatusCommandId);
            const Bool alpha=_finalFrame.bitmap->GetInternalChannel()!=nullptr;
            SetStatus(String("Copied ")+String::IntToString(_finalFrame.bitmap->GetBw())+String("x")+String::IntToString(_finalFrame.bitmap->GetBh())+
                String(alpha?" Final frame (RGBA) to the clipboard.":" Final frame to the clipboard."));
            return true;
        }
        const auto frame=PublishedFrame();
        if(!_hasFrame || !frame){SetStatus("No preview frame to copy."_s);return false;}
        const Int32 w=Int32(frame->info.width),h=Int32(frame->info.height);
        if(frame->rgb.GetCount()!=Int(w)*h*3){SetStatus("No preview frame to copy."_s);return false;}
        AutoAlloc<BaseBitmap> bitmap;
        if(!bitmap || bitmap->Init(w,h,24)!=IMAGERESULT::OK){SetStatus("Cannot allocate the clipboard image."_s);return false;}
        for(Int32 y=0;y<h;++y)bitmap->SetPixelCnt(0,y,w,const_cast<UChar*>(frame->rgb.GetFirst()+Int(y)*w*3),3,COLORMODE::RGB,PIXELCNT::NONE);
        CopyToClipboard(bitmap,kCinecyclesStatusCommandId);
        SetStatus(String("Copied ")+String::IntToString(w)+String("x")+String::IntToString(h)+String(" preview to the clipboard."));
        return true;
    }
    // Reference snapshot: the current composited display frame becomes the reference.
    Bool SnapshotReference() {
        const auto frame=PublishedFrame();
        if(!_hasFrame || !frame){SetStatus("Render a frame before taking a snapshot."_s);return false;}
        const Int32 w=Int32(frame->info.width),h=Int32(frame->info.height);
        const Bool own=frame->render.GetCount()==Int(w)*h*4;
        if(!own && frame->rgba.GetCount()!=Int(w)*h*4)return false;
        iferr_scope_handler{SetStatus(String(err.ToString()));return false;};
        maxon::StrongRef<presentation::Reference> reference=NewObj(presentation::Reference) iferr_return;
        reference->width=w;reference->height=h;reference->rgba.Resize(Int(w)*h*4) iferr_return;
        const Float32* source=own?frame->render.GetFirst():frame->rgba.GetFirst();Float32* target=reference->rgba.GetFirst();
        for(Int i=0;i<Int(w)*h;++i) { // associated display RGBA -> straight, as LoadReference stores
            const Float32 a=source[i*4+3];
            for(Int32 c=0;c<3;++c)target[i*4+c]=a>0?source[i*4+c]/a:0;
            target[i*4+3]=a;
        }
        _reference=reference;_referenceFile=Filename();
        SetString(kImageName,String("Snapshot ")+String::IntToString(w)+String("x")+String::IntToString(h));
        return true;
    }
    Bool SetRightPanelVisible(Bool visible) {
        if(!GeIsMainThreadAndNoDrawThread())return false;
        _wantedPanelVisible=visible;_panelLayoutPending=true;
        _settingsButton.Selected(visible);
        if(IsOpen())_settingsButton.Redraw();
        // Input handler returns before the native layout tree is touched.
        SetTimer(20);SpecialEventAdd(kCinecyclesPreviewEventId);return true;
    }
    // Shows the active document's Cyclex Render Settings in the native parameter panel, on its
    // Color tab. Rebinds only when the node or document changed, so scrolling/focus survive ticks.
    // The values are the node's own: edits here and in Render Settings are the same parameters.
    void BindAttributes() {
        if(!IsOpen() || !GeIsMainThreadAndNoDrawThread())return;
        auto* doc=GetActiveDocument();BaseList2D* node=FindRenderSettings(doc);
        if(node==_attrNode && doc==_attrDocument)return;
        _attrNode=node;_attrDocument=doc;
        for(Int slot=0;slot<2;++slot) {
            if(!_attr[slot])continue;
            if(node) {
                _attr[slot]->SetObject(node);
                _attr[slot]->SetActiveTabPage(DescID::Create(DescLevel(_attrTab[slot],DTYPE_GROUP,0)));
            } else {
                AutoAlloc<AtomArray> none;
                if(none)_attr[slot]->SetObjectList(*none);
            }
        }
    }
    void SyncChips() {
        SquareViewButton* chips[4]={&_chipColor,&_chipAov,&_chipReferences,&_chipRender};
        for(Int i=0;i<4;++i)ToolState(*chips[i],true,_chipOn[i]);
    }
    void ApplyPendingPanelLayout() {
        if(_headless || !_panelLayoutPending || !GeIsMainThreadAndNoDrawThread())return;
        _panelLayoutPending=false;
        {   // Switch buttons: each pressed button shows its section (Color / Output, AOV, References, Render).
            static constexpr Int32 sections[4]={140,186,141,142};
            Bool changed=false;
            for(Int i=0;i<4;++i)if(HideElement(sections[i],!_chipOn[i]))changed=true;
            if(changed)LayoutChanged(kRightPanel);
        }
        if(_panelLayoutInitialized && _rightPanelVisible==_wantedPanelVisible)return;
        PreviewUiPhase("sidebar.apply.enter", kToggleSidebar);
        if(!HideElement(kRightPanel,!_wantedPanelVisible))return;
        _rightPanelVisible=_wantedPanelVisible;_panelLayoutInitialized=true;
        LayoutChanged(kViewBody);_area.Redraw();
        PreviewUiPhase("sidebar.apply.ready", kToggleSidebar);
    }
    Bool AddSettingsToggle() {
        const Filename icons=GeGetPluginPath()+"res"_s+"icons"_s;
        _settingsButton.Label("Settings"_s);
        if(!_settingsButton.LoadIcon(icons+"cyclex_preferences_off.png"_s,icons+"cyclex_preferences_on.png"_s))
            FeedbackDeferred(FeedbackLevel::Warning,"renderview.icon"_s,"Cannot load preferences icon; showing a square text button."_s);
        _settingsButton.Selected(_wantedPanelVisible);
        if(!AddUserArea(kToggleSidebar,BFH_RIGHT|BFV_CENTER,28,28))return false;
        AttachUserArea(_settingsButton,kToggleSidebar);return true;
    }
    maxon::StrongRef<PreparedPreviewFrame> PublishedFrame() {
        _area.bitmapLock.LockShared();
        auto frame=_area.frame;
        _area.bitmapLock.UnlockShared();return frame;
    }
    // ---- Scene authoring shortcuts: main/noDraw, explicit user action, Undo. ----
    Bool AddCyclexMaterial() {
        auto* doc=GetActiveDocument();if(!doc)return false;
        AutoAlloc<AtomArray> selected;if(!selected)return false;
        doc->GetActiveObjects(*selected,GETACTIVEOBJECTFLAGS::NONE);
        BaseMaterial* before=doc->GetFirstMaterial();
        // Existing native Add path: graph, end node, validation and its own Undo.
        CallCommand(kCinecyclesStandardMaterialCommandId);
        if(GetActiveDocument()!=doc){SetStatus("Document changed; material was not assigned."_s);return true;}
        BaseMaterial* material=doc->GetFirstMaterial();
        if(!material || material==before){SetStatus("Cyclex material was not created; see Cyclex Feedback / console."_s);return false;}
        if(!selected->GetCount()){SetStatus(String("Created '")+material->GetName()+String("'. Select objects before Add to assign it."));return true;}
        if(!doc->StartUndo()){SetStatus("Cannot start Undo; material was created but not assigned."_s);return false;}
        Int32 assigned=0;
        for(Int32 i=0;i<selected->GetCount();++i) {
            auto* object=static_cast<BaseObject*>(selected->GetIndex(i));
            if(!object)continue;
            auto* tag=static_cast<TextureTag*>(object->MakeTag(Ttexture,object->GetLastTag()));            if(!tag)continue;
            tag->SetMaterial(material);
            tag->SetParameter(ConstDescIDLevel(TEXTURETAG_PROJECTION),GeData(Int32(TEXTURETAG_PROJECTION_UVW)),DESCFLAGS_SET::NONE);
            doc->AddUndo(UNDOTYPE::NEWOBJ,tag);++assigned;
        }
        doc->EndUndo();EventAdd();
        SetStatus(String("Created '")+material->GetName()+String("' and assigned it to ")+String::IntToString(assigned)+String(" object(s)."));
        return true;
    }
    Bool AddSceneObject(Int32 id) {
        const AddKind kind=id==kAddCamera?AddKind::Camera:id==kAddArea?AddKind::Area:id==kAddSpot?AddKind::Spot:
            id==kAddSun?AddKind::Sun:id==kAddSunSky?AddKind::SunSky:AddKind::Dome;
        String status;
        const Bool created=AddCyclexObject(GetActiveDocument(),kind,status);
        SetStatus(status);
        return created;
    }
    void UpdateHistogram() {
        // Main/noDraw after publication; at most ~10 Hz while samples stream in.
        const UInt64 now=cxplat::NowMilliseconds();
        const auto frame=PublishedFrame();
        if(!frame || frame->rgb.GetCount()!=Int(frame->info.width)*frame->info.height*3){_histogramPending=false;return;}
        const Bool newLook=frame->info.presentation!=_histogramPresentation;
        if(!newLook && now-_histogramTick<100){_histogramPending=true;SetTimer(20);return;} // Timer catches up the last frame
        _histogramTick=now;_histogramPresentation=frame->info.presentation;_histogramPending=false;
        _histogram.Update(frame->rgb.GetFirst(),Int(frame->info.width)*frame->info.height);
        _histogram.Redraw();
    }
    Bool SavePreview() {
        // Pin before FileSelect: incoming frames or Stop cannot change this image.
        const auto frame=PublishedFrame();
        if(!_hasFrame || !frame){SetStatus("No preview frame to save."_s);return false;}
        Filename file("Cyclex-preview.png"_s);
        if(!file.FileSelect(FILESELECTTYPE::IMAGES,FILESELECT::SAVE,"Save Cyclex preview PNG (.png)"_s))return true;
        if(file.GetSuffix()!="png"_s && file.GetSuffix()!="PNG"_s){SetStatus("Choose a .png filename to save the preview."_s);return false;}
        if(!SavePreparedPng(frame,file)) {
            SetStatus("Cannot save preview RGBA PNG."_s);return false;
        }
        SetStatus(String("Preview saved: ")+file.GetString());return true;
    }
    Bool PresentationCommand(Int32 id) {
        if(!GeIsMainThreadAndNoDrawThread())return false;
        if(_stopRequested || _reloadRequested){SetStatus("Wait for the current worker to stop before changing the preview."_s);return true;}
        if(id==kSavePreview)return SavePreview();
        if(id==kZoomMode || id==kZoom) {
            // Combo ids: 0 Fit, 1 Fill, 100+percent presets, kCustomZoom = current wheel zoom.
            Int32 item=0;GetInt32(kZoomMode,item);
            if(item==0 || item==1)_area.zoomMode=item;
            else if(item>100){_area.zoomMode=2;_area.zoom=Float(item-100)/100;}
            _area.panX=0;_area.panY=0;ZoomChoices();
            _area.Redraw();return true;
        }
        auto* doc=GetActiveDocument();
        if(!doc)return false;
        if(id==kLoadImage) {
            Filename file;if(!file.FileSelect(FILESELECTTYPE::IMAGES,FILESELECT::LOAD,"Load preview image layer"_s))return true;
            if(GetActiveDocument()!=doc){SetStatus("Document changed; image layer was not applied."_s);return false;}
            iferr(_reference=presentation::LoadReference(file)) {SetStatus(String(err.ToString()));return false;}
            _referenceFile=file;SetString(kImageName,file.GetFileString());SetBool(kImageEnabled,true);
        }
        if(id==kClearImage){_reference=nullptr;_referenceFile=Filename();SetString(kImageName,"No image"_s);}
        if(id==kSnapshot){if(!SnapshotReference())return false;SetBool(kImageEnabled,true);}
        if(id==kImageSplit){Float split=50;GetFloat(kImageSplit,split);_imageSplit=ClampValue(split/100,Float(0),Float(1));}
        if((id>=kDisplayEnabled && id<=kDocumentConfig) || id==kCorrections || id==kConfigSource) {
            auto options=_viewOptions;
            GetBool(kDisplayEnabled,options.display);GetBool(kToneEnabled,options.tone);GetBool(kCorrections,options.corrections);
            GetFloat(kExposure,options.exposure);GetFloat(kGamma,options.gamma);GetFloat(kSaturation,options.saturation);
            Int32 index=0;
            if(id==kDisplayName){GetInt32(kDisplayName,index);options.displayName=index>0 && index<=_displays.GetCount()?String(_displays[index-1]):String();options.viewName=String();}
            if(id==kViewName){GetInt32(kViewName,index);options.viewName=index>0 && index<=_views.GetCount()?String(_views[index-1]):String();}
            if(id==kConfig){Filename file;if(!file.FileSelect(FILESELECTTYPE::ANYTHING,FILESELECT::LOAD,"Select OCIO config (Cancel keeps document config)"_s))return true;
                if(GetActiveDocument()!=doc){SyncColorControls();SetString(kColorSummary,"Document changed; OCIO config was not applied."_s);return false;}
                options.config=file;options.displayName=options.viewName=String();}
            if(id==kDocumentConfig){options.config=Filename();options.displayName=options.viewName=String();}
            if(id==kConfigSource) { // 0 document, 1 Cinema 4D / Redshift, 2 bundled Blender / Cycles, 3 custom file
                Int32 source=0;GetInt32(kConfigSource,source);
                if(source==1 || source==2) {
                    const Filename config=source==1?presentation::CinemaConfig():presentation::BlenderConfig();
                    if(!GeFExist(config)){SyncColorControls();SetString(kColorSummary,String(source==1?"Cinema 4D / Redshift OCIO config not found: ":"Bundled Blender OCIO config is missing: ")+config.GetString());return false;}
                    options.config=config;
                } else if(source==3) {
                    Filename file;if(!file.FileSelect(FILESELECTTYPE::ANYTHING,FILESELECT::LOAD,"Select OCIO config"_s)){SyncColorControls();return true;}
                    if(GetActiveDocument()!=doc){SyncColorControls();SetString(kColorSummary,"Document changed; OCIO config was not applied."_s);return false;}
                    options.config=file;
                } else options.config=Filename();
                options.displayName=options.viewName=String();
            }
            // Validate before publishing settings or replacing the last good preview.
            if(!presentation::Valid(options)){SyncColorControls();SetString(kColorSummary,"Invalid exposure/gamma/saturation."_s);return false;}
            if(!presentation::SameProfile(options,_viewOptions)) {
                iferr(auto candidate=presentation::Make(doc,options)) {SyncColorControls();SetString(kColorSummary,String(err.ToString()));return false;}
            }
            auto* settings=FindRenderSettings(doc);
            if(!settings){SyncColorControls();SetString(kColorSummary,"Select Cyclex in Render Settings to store color settings."_s);return false;}
            if(!doc->StartUndo()){SyncColorControls();SetString(kColorSummary,"Cannot start color settings Undo; settings retained."_s);return false;}
            if(!doc->AddUndo(UNDOTYPE::CHANGE,settings)) {
                doc->EndUndo();SyncColorControls();SetString(kColorSummary,"Cannot record color settings Undo; settings retained."_s);return false;
            }
            presentation::Write(settings->GetDataInstanceRef(),options);settings->SetDirty(DIRTYFLAGS::DATA);doc->EndUndo();EventAdd();
        }
        if(!RefreshPresentation(doc,false))return false;
        // New snapshot is still private to the main thread until SetView.
        _view->channel=_selectedChannel;_view->blackWhite=_blackWhite;_view->split=_imageSplit;GetInt32(kImagePosition,_view->position);GetInt32(kImageFit,_view->fit);
        GetBool(kImageEnabled,_view->imageEnabled);GetBool(kRenderEnabled,_view->renderEnabled);GetBool(kUseAlpha,_view->useAlpha);
        Float opacity=100;GetFloat(kImageOpacity,opacity);_view->imageOpacity=opacity/100;
        GetFloat(kRenderOpacity,opacity);_view->renderOpacity=opacity/100;
        _displayActive=false;if(!_prepare.SetView(_view))return false;SetTimer(20);return true;
    }
	Bool StartFinalFrame()
	{
		if (_finalFrameRunning || !GeIsMainThreadAndNoDrawThread()) return true;
		BaseDocument *doc = GetActiveDocument();
		RenderData *rd = doc ? doc->GetActiveRenderData() : nullptr;
		if (!rd || rd->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE) != kCinecyclesRendererId)
		{
			Feedback(FeedbackLevel::Error, "renderview.final"_s, "Select Cyclex in Render Settings before rendering a Final frame."_s);
			return false;
		}
		if (_pending) { Command(kStop, BaseContainer()); DrainCompletion(); } // one worker on the device at a time
		BaseDocument *clone = static_cast<BaseDocument *>(doc->GetClone(COPYFLAGS::DOCUMENT, nullptr));
		if (!clone) return false;
		// Display only: no Save Here / native file output from this frame.
		if (BaseVideoPost *settings = FindRenderSettings(clone)) settings->GetDataInstanceRef().SetBool(save_here::Save, false);
		BaseContainer rdata = rd->GetDataInstanceRef();
		rdata.SetInt32(RDATA_FRAMESEQUENCE, RDATA_FRAMESEQUENCE_CURRENTFRAME);
		rdata.SetBool(RDATA_SAVEIMAGE, false);
		rdata.SetBool(RDATA_MULTIPASS_SAVEIMAGE, false);
		// OCIO documents: bake the view transform into the 8-bit result (display-referred, as the Picture
		// Viewer shows it). Without it the bitmap holds raw render-space values and the view looks wrong.
		rdata.SetBool(RDATA_BAKE_OCIO_VIEW_TRANSFORM_RENDER, true);
		const Int32 width = rdata.GetInt32(RDATA_XRES), height = rdata.GetInt32(RDATA_YRES);
		if (width < 1 || height < 1 || !_finalFrame.bitmap || _finalFrame.bitmap->Init(width, height, 24) != IMAGERESULT::OK)
		{
			BaseDocument::Free(clone);
			return false;
		}
		// Film > Transparent: render and keep straight alpha (copied with the frame).
		render::Settings film;
		if (ReadDocumentRenderSettings(doc, false, film) && film.b(render::Transparent))
		{
			rdata.SetBool(RDATA_ALPHACHANNEL, true);
			if (!_finalFrame.bitmap->AddChannel(true, true)) { BaseDocument::Free(clone); return false; }
		}
		_finalFrame.document = clone;
		_finalFrame.rdata = rdata;
		if (!_finalFrame.Start())
		{
			BaseDocument::Free(_finalFrame.document);
			return false;
		}
		_finalFrameRunning = true;
		SetStatus("Rendering Final frame (Final settings, motion blur)..."_s);
		SetTimer(100);
		return true;
	}
	void FinishFinalFrame()
	{
		_finalFrameRunning = false;
		_finalFrame.End(true);
		BaseDocument::Free(_finalFrame.document);
		if (_finalFrame.result != RENDERRESULT::OK)
		{
			SetStatus(String("Final frame failed (render result ") + String::IntToString(Int32(_finalFrame.result)) + String("). Details in Feedback."));
			return;
		}
		_area.bitmapLock.Lock();
		_area.frame = nullptr; // the IPR frame is no longer what the view shows
		if (_area.bitmap) { _finalFrame.bitmap->CopyTo(_area.bitmap); _area.shown.active = false; } // a Final frame is whole
		_area.bitmapLock.Unlock();
		_finalShown = true;
		_area.Redraw();
		SetStatus("Final frame (Final settings, motion blur). Play restarts IPR; click without Shift renders to Picture Viewer."_s);
	}
	void SetStatus(const String& text)
	{
		_statusText = text; _statusArea.text = text;
		if (IsOpen()) _statusArea.Redraw();
	}
	void UpdateReadout()
	{
		const Int32 done = Int32(cxplat::CompareExchange(&_samplesDone, 0, 0)), total = Int32(cxplat::CompareExchange(&_samplesTotal, 0, 0));
		const UInt64 start = UInt64(cxplat::CompareExchange64(&_revisionStartMs, 0, 0)), end = UInt64(cxplat::CompareExchange64(&_revisionEndMs, 0, 0));
		const Bool paused = (cxplat::CompareExchange64(&_pauseRequest, 0, 0) & 1) != 0;
		ReadoutArea::State state = ReadoutArea::State::Idle;
		if (_life.state == preview::State::Failed) state = ReadoutArea::State::Failed;
		else if (_pending || _live)
			state = paused ? ReadoutArea::State::Paused : (total > 0 && done >= total) ? ReadoutArea::State::Done : done > 0 ? ReadoutArea::State::Rendering : ReadoutArea::State::Loading;
		else if (_hasFrame) state = ReadoutArea::State::Done;
		const UInt64 now = cxplat::NowMilliseconds();
		if (start != _clockRevisionStart) { _clockRevisionStart = start; _pausedMs = 0; _pauseSinceMs = 0; } // new revision
		const Bool clockPaused = state == ReadoutArea::State::Paused;
		if (clockPaused && !_pauseSinceMs) _pauseSinceMs = now;
		if (!clockPaused && _pauseSinceMs) { _pausedMs += now - _pauseSinceMs; _pauseSinceMs = 0; }
		const UInt64 stop = end ? end : (_pauseSinceMs ? _pauseSinceMs : now);
		_readout.state = state; _readout.done = done; _readout.total = total;
		_readout.timed = start != 0;
		_readout.elapsedMs = start && stop > start + _pausedMs ? stop - start - _pausedMs : 0;
		_readout.etaMs = (done > 0 && total > done && start) ? _readout.elapsedMs * UInt64(total - done) / UInt64(done) : 0;
		if (IsOpen()) _readout.Redraw();
	}
	void ToolState(SquareViewButton& button, Bool enabled, Bool pressed)
	{
		button.Enabled(enabled);button.Selected(pressed);
		if (IsOpen()) button.Redraw();
	}
	void UpdateFeedbackButton()
	{
		const Int32 warnings=Int32(FeedbackWarnings());
		_feedbackButton.Label(warnings ? String("Log ")+String::IntToString(warnings) : "Log"_s);
		_feedbackButton.Selected(warnings>0);if (IsOpen()) _feedbackButton.Redraw();
	}
	void Controls(Bool busy)
	{
		const Bool stopping = _stopRequested || _reloadRequested;
		const Bool held = PauseHeld();
		// kRender is the Play/Pause toggle; its own enabled state is drawn, the gadget stays clickable.
		Enable(kReload, !stopping);
		Enable(kStop, (busy || _live || _reloadRequested) && !_closing);
		const Bool paused=(cxplat::CompareExchange64(&_pauseRequest,0,0)&1)!=0;
		// One transport toggle as in the RenderView prototype: green Play starts (kRender)
		// or resumes (kPause); while rendering it becomes Pause on a grey face (kPause).
		const Bool pauseEnabled=busy && _live && !stopping && !_closing && cxplat::CompareExchange(&_pauseAvailable,0,0) &&
			!cxplat::CompareExchange(&_workerFault,0,0) && _life.state!=preview::State::ReloadRequired;
		const Bool idle=!busy && !_live && !stopping;
		_playButton.SetGlyph(idle || paused || stopping ? SquareViewButton::Glyph::Play : SquareViewButton::Glyph::Pause);
		_playButton.Action(idle ? kRender : kPause);
		ToolState(_playButton,idle || pauseEnabled,false);
		ToolState(_stopButton,(busy || _live || _reloadRequested) && !_closing,false);
		ToolState(_reloadButton,!stopping,_reloadButton.IsSelected());
		ToolState(_copyButton,true,false); // CopyImage reports "No preview frame" itself
		UpdateReadout();
		Enable(kClay,!stopping && !held && !cxplat::CompareExchange(&_workerFault, 0, 0));SetBool(kClay,_clay);
		Enable(kLive, !stopping);
		Enable(kDevice, !stopping);
		Enable(kSamples, !stopping && !_iprUseFinal);
		Enable(kNoise, !stopping && !_iprUseFinal && _iprAdaptive);
		Enable(kLightTree, !stopping && !_iprUseFinal);
		ToolState(_denoiseButton,!_iprUseFinal,_denoise);ToolState(_finalButton,true,_iprUseFinal);
		Enable(kInteractiveEdge, !stopping);
		Enable(kInteractiveSamples, !stopping);
		Enable(kInputResolution, !stopping);
		Enable(kValidate, busy && !stopping && !held && !_clay && !cxplat::CompareExchange(&_workerFault, 0, 0) && _life.state != preview::State::ReloadRequired);
		Enable(kScale, !stopping); Enable(kScaleBar, !stopping);
		Enable(kClay, !stopping && !held && !cxplat::CompareExchange(&_workerFault, 0, 0));
		Enable(kCameraMode, !stopping);
		Enable(CC_FUTURE_PREVIEW_DENOISE, false);
		Enable(CC_FUTURE_PREVIEW_NOISE, false);
		Enable(CC_FUTURE_PREVIEW_BOUNCES, false);
	}
	void ShowState()
	{
		const Bool desynced =
			_life.state == preview::State::ReloadRequired || _life.state == preview::State::Failed;
		// Reload is highlighted (pressed look) while the scene must be reloaded.
		_reloadButton.Selected(desynced);if (IsOpen()) _reloadButton.Redraw();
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
		if(!desynced && _live)
		{
			const auto request=UInt64(cxplat::CompareExchange64(&_pauseRequest,0,0));
			const auto ack=UInt64(cxplat::CompareExchange64(&_pauseAck,0,0));
			const Bool wanted=(request&1)!=0;
			if(request!=ack)state+=wanted?" | Pause requested (waiting for worker)"_s:" | Resume requested (waiting for worker)"_s;
			else if(wanted)state+=" | Paused (current Cycles work may finish)"_s;
		}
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
		if (!_stopSince) _stopSince = cxplat::NowMilliseconds();
		_reloadRequested = reason == StopReason::Reload;
		_stopRequested = !_reloadRequested;
		_live = false;
		cxplat::Exchange(&_acceptCallbacks, 0);
		cxplat::Exchange64(&_pauseRequest,0);cxplat::Exchange64(&_pauseAck,0);
		cxplat::Exchange(&_pauseAvailable,0);cxplat::Exchange(&_pauseUiDirty,1);
		cxplat::Exchange(&_ackReady, 0);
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
		SetStatus("Document changed; stopping its IPR asynchronously..."_s);
	}
	void ReportStopWait(const char *part)
	{
		const UInt64 now = cxplat::NowMilliseconds();
		if (_stopSince && now - _stopSince >= 2000 && now - _lastStopReport >= 1000)
		{
			_lastStopReport = now;
			SetStatus(String("Stopping: waiting for ") + String(part) + String(" (") +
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
		SetStatus(status);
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
        // Keep the owned presentation snapshot/raw frame for stopped-IPR edits.
		DeleteObj(_ocio);
		BaseDocument::Free(_scene);
	}
	Bool Publish(UInt64 allowanceUs)
	{
		const UInt64 started = MonotonicUs();
		if (!_displayActive)
		{
			if (!_prepare.Take(_displayFrame))
				return true;
            if(!_displayFrame)return false;
            const PreparedFrameInfo info=_displayFrame->info;
			if (info.epoch != _life.epoch)
				return true;
			_displayWidth = info.width;
			_displayHeight = info.height;
			_displayRevision = info.render;
			_displayEpoch = info.epoch;
			_displayScene = info.scene;
			_displaySequence = info.sequence;
			_displayInteractive = info.interactive;
			_displayTotal = info.total; _displayPresentation=info.presentation;
            if(!_view || info.presentation!=_view->generation)return true;
			if (!_backBitmap || _displayFrame->rgb.GetCount() != Int(_displayWidth) * _displayHeight * 3 ||
                _displayFrame->rgba.GetCount() != Int(_displayWidth) * _displayHeight * 4)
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
																		_displayFrame->rgb.GetFirst() + Int(_displayRow) * _displayWidth * 3,
																		3,
																		COLORMODE::RGB,
																		PIXELCNT::NONE))
				return false;
		}
		if (MonotonicUs() - started >= allowanceUs)
			return true;
		if (_displayEpoch != _life.epoch ||
				(_view && _displayPresentation!=_view->generation) ||
                (_displayEpoch == _area.bitmapEpoch && _displaySequence <= _area.bitmapSequence &&
                 _displayPresentation<=_area.bitmapPresentation))
		{
			_displayActive = false;
			return true;
		}
		if (!_area.bitmapLock.TryLock())
			return true;
		BaseBitmap *previous = _area.bitmap.Disconnect();
		_area.bitmap.Assign(_backBitmap.Disconnect());
		_backBitmap.Assign(previous);
        maxon::Swap(_area.frame,_displayFrame);
		_area.shown = _regionSession; // what this frame covers
		_area.bitmapRevision = _displayRevision;
		_area.bitmapSequence = _displaySequence;
		_area.bitmapEpoch = _displayEpoch;
		_area.bitmapSceneRevision = _displayScene; _area.bitmapPresentation=_displayPresentation;
		_area.bitmapLock.Unlock();
        _displayFrame=nullptr; // Release the previous RGBA outside the drawing lock.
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
		UpdateHistogram();
		_life.SnapshotDisplayed();
		_displayActive = false;
		String quality = _displayInteractive ? "Interactive "_s : "Full "_s;
		quality += String::IntToString(_displayWidth);
		quality += " x "_s;
		quality += String::IntToString(_displayHeight);
		SetString(kQualityInfo, quality);
		UpdateReadout();
		ShowState();
		if (!_firstFrameMs)
		{
			_firstFrameMs = cxplat::NowMilliseconds() - _renderStarted;
			SetStatus("Live IPR active."_s);
		}
		return true;
	}

	Bool Begin()
	{
        PreviewUiPhase("capture.begin");
		SetStatus(String()); // a failure below must not reuse an older status text
		if (_capturing || _pending || _thread || !GeIsMainThreadAndNoDrawThread())
		{
			SetStatus("Previous IPR session is still active or closing."_s);
			return false;
		}
        if(IsFinalRenderActive()){SetStatus("Final render is active. Start IPR manually after it finishes."_s);return false;}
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
			SetStatus(String("Preview stage=") + String(_captureStage) + String(": ") + String(err.ToString()));
			return false;
		};
		BaseDocument *active = GetActiveDocument();
		if (!active)
		{
			SetStatus("Open a scene first."_s);
			return false;
		}
		{
			// The worker ships inside the plugin folder (Cyclex/worker); nothing to choose here.
#if defined(_WIN32)
			if (!runtime::ResolveWorkerFolder(_directory, 16000) ||
					swprintf_s(_executable, L"%s\\cyclex_worker.exe", _directory) < 0)
#else
			if (!runtime::ResolveWorkerFolder(_directory, sizeof(_directory)) ||
					!runtime::WorkerExecutablePath(_directory, _executable, sizeof(_executable)))
#endif
			{
				SetStatus("Cyclex worker not found: the plugin folder must contain worker/. Reinstall the complete Cyclex folder."_s);
				return false;
			}
		}
		SyncRenderControls(active);
		Int32 samples = 1024, device = 1, divisor = 2;
		GetInt32(kScale, divisor);
		GetInt32(kSamples, samples); samples = EffectiveIprSamples(active, samples);
		GetInt32(kDevice, device);
		if (samples < 1 || samples > 1048576)
		{
			SetStatus(String("IPR samples out of range: ") + String::IntToString(samples));
			return false;
		}
		if (device != cinema::Int32(cinecycles::backend::kCpu) && device != cinema::Int32(cinecycles::backend::kGpu))
		{
			SetStatus(String("Select a render device (CPU or ") + String(cinecycles::backend::kGpuName) + String("); stored device=") + String::IntToString(device));
			return false;
		}
		if (divisor != 1 && divisor != 2 && divisor != 4 && divisor != 8)
		{
			SetStatus(String("Invalid IPR scale divisor: ") + String::IntToString(divisor));
			return false;
		}
		RenderData *renderData = active->GetActiveRenderData();
		if (!renderData)
		{
			SetStatus("The document has no active Render Settings."_s);
			return false;
		}
		const Float xres = lux::Real(*renderData, RDATA_XRES, 640),
								yres = lux::Real(*renderData, RDATA_YRES, 360);
		if (!(xres > 0 && xres <= 1000000 && yres > 0 && yres <= 1000000))
		{
			SetStatus("Render Settings resolution is out of range."_s);
			return false;
		}
		_width = Max(1, Int32(xres / divisor + 0.5));
		_height = Max(1, Int32(yres / divisor + 0.5));
		if (!_area.region.active)
			ViewportIprSize(active, _width, _height);
		if (Int64(_width) * _height > 16777216)
		{
			SetStatus(
								"Preview exceeds 16 megapixels. Lower Preview scale or Render Settings resolution."_s);
			return false;
		}
		_life.BeginFullLoad();
		_sessionDocument = active;
		cxplat::Exchange64(&_sessionEpoch, cxplat::Atomic64(_life.epoch));
  FeedbackContext feedbackContext;feedbackContext.document=active->GetDocumentName().GetString();feedbackContext.epoch=_life.epoch;
  feedbackContext.document.GetCString(_feedbackDocument,sizeof(_feedbackDocument),STRINGENCODING::UTF8);
  FeedbackSession(feedbackContext.document,feedbackContext.epoch);
  Feedback(FeedbackLevel::Info,"plugin.identity"_s,String("plugin=" CINECYCLES_BUILD_ID " cycles=" CINECYCLES_CYCLES_SHA " protocol=1 MaterialDesc=6 LightDesc=1"),feedbackContext);
  Feedback(FeedbackLevel::Info,String("worker.identity"),String("worker=unknown (awaiting handshake) executable=")+PathText(_executable),feedbackContext);
		_revision = 0;
		cxplat::Exchange64(&g_trace.epoch, cxplat::Atomic64(_life.epoch));
		cxplat::Exchange64(&g_trace.sceneRevision, 0);
		_pixelRevision = 0;
		_pixelEpoch = 0;
		_incomingEpoch = 0;
		_receivedSequence = 0;
		cxplat::Exchange(&_ackReady, 0);
		cxplat::Exchange64(&_ackScene, 0);
		cxplat::Exchange64(&_ackRender, 0);
		Trace(kTraceEpoch);
		ShowState();
		const UInt64 started = cxplat::NowMilliseconds();
		Trace(kTraceCaptureBegin);
		ReleaseScene();
		_captureStage = "editor task synchronization";
		// Cloning/evaluating must see stable live caches. ExecutePasses rebuilds them. Maxon's SDK requires stopping
		// editor tasks first so a concurrent draw cannot consume a retiring buffer.
		// Begin is restricted to explicit Start/Reload outside any drawing context;
		// this barrier is never part of Draw, Timer polling or camera-only deltas.
		captureGuard.refreshEditor = true;
		UInt64 phaseStarted = cxplat::NowMilliseconds();
		Trace(kTraceEditorStopBegin);
		StopAllThreads();
		Trace(kTraceEditorStopEnd, nullptr, 0, 0, Int32(Min(cxplat::NowMilliseconds() - phaseStarted, 2147483647ull)));
		StatusSetText("Cyclex: preparing the scene..."_s);
		finally { StatusClear(); };
		const UInt64 cloneStarted = cxplat::NowMilliseconds();
		_captureStage = "document clone";
		_scene = static_cast<BaseDocument *>(active->GetClone(COPYFLAGS::NONE, nullptr));
		_cloneMs = cxplat::NowMilliseconds() - cloneStarted;
		if (!_scene)
			return false;
		_captureStage = "color management";
		if (lux::Integer(*_scene, DOCUMENT_COLOR_MANAGEMENT) == DOCUMENT_COLOR_MANAGEMENT_OCIO)
		{
			_ocio = OcioConverter::Init(_scene) iferr_return;
			if (!_ocio)
				return false;
		}
        if(!RefreshPresentation(active,false))return false;

		// The region is fixed for the session: the request and the worker window both come from it.
		RescaleRegion(_area.region, _width, _height);
		_regionSession = _area.region;
		_regionSession.fw = _width; _regionSession.fh = _height;
		delta::Quality quality;
		if (!ReadQuality(active, quality))
			return false;
		_captureStage = "epoch initialization";
		if (!_mailbox.Begin(_life.epoch, quality))
			return false;
		_captureStage = "document evaluation";
		phaseStarted = cxplat::NowMilliseconds();
		Trace(kTraceEvaluationBegin);
		const Bool evaluated = active->ExecutePasses(nullptr, true, true, true, BUILDFLAGS::NONE);
		Trace(kTraceEvaluationEnd, nullptr, 0, 0, evaluated ? Int32(Min(cxplat::NowMilliseconds() - phaseStarted, 2147483647ull)) : -1);
		if (!evaluated)
			return false;
		String error;
		_captureStage = "initial scene capture";
		_aovMask = IprAovMask(active); // fixed for this session; Observe restarts the IPR when it changes
		IprExtra(active, _extraLayout);
		_pendingPlanesValid = false;
		RebuildChannelMenu();
		UChar iprWindow[cinecycles::render::kJobBytes]{};
		const UChar* windowBytes = nullptr;
		if (_regionSession.active)
		{
			// Worker window: the camera keeps the full IPR frame (fullWidth/fullHeight), Cycles renders x/y/width/height.
			cinecycles::render::Job window;
			window.route = cinecycles::render::Ipr;
			window.fullWidth = unsigned(_width);
			window.fullHeight = unsigned(_height);
			window.x = unsigned(_regionSession.x0);
			window.y = unsigned(_regionSession.y0);
			window.width = unsigned(_regionSession.x1 - _regionSession.x0);
			window.height = unsigned(_regionSession.y1 - _regionSession.y0);
			if (!cinecycles::render::Encode(window, iprWindow, sizeof(iprWindow)))
			{
				SetStatus("Invalid IPR region; restart the IPR without a region."_s);
				return false;
			}
			windowBytes = iprWindow;
		}
		_incremental = CreateIncrementalScene(active, _mailbox, _width, _height, _finalCamera, _clay, _ocio, error, _aovMask, &_extraLayout.spec, windowBytes);
		if (!_incremental)
		{
			SetStatus(error);
			return false;
		}
		PrintMaterialDiagnostics();
		Trace(kTraceSnapshotReady);
		_captureStage = "worker transport startup";
		_sourceDocument = active;
		_exportMs = cxplat::NowMilliseconds() - started - _cloneMs;
		_hasFrame = false;
		_displayActive = _displayFailed = _joined = _stopRequested = false;
		_displayRow = 0;
		_maxDisplayMs = _firstFrameMs = 0;
		_renderStarted = cxplat::NowMilliseconds();
		_workerError[0] = 0;
		_workerFaultShown = false;
		cxplat::Exchange(&_workerFault, 0);
		cxplat::Exchange64(&_pauseRequest,0);cxplat::Exchange64(&_pauseAck,0);
		cxplat::Exchange(&_pauseAvailable,0);cxplat::Exchange(&_pauseUiDirty,1);
		_displayPixels.Reset();
		_displayFrame=nullptr;
		_sourceStamp = Stamp(active);
		_sourceTime = active->GetTime();
		_notificationDirty = false;
		_pixels.Reset();
		cxplat::Exchange(&_finished, 0);
		cxplat::Exchange(&_frameReady, 0);
		cxplat::Exchange(&_samplesDone, 0);
		_thread = maxon::ThreadRef::Create(
			[this]() -> maxon::Result<void>
			{
				finally
				{
					cxplat::Exchange(&_finished, 1);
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
                options.pause_request = RequestedPause;options.pause_applied = AppliedPause;
				if (_aovMask || !extra::Empty(_extraLayout.spec)) { options.depth = AovPlanes; options.passes = _aovMask; options.extra_channels = extra::Channels(_extraLayout.spec); } // IPR AOV preview (format 3 frames)
				options.context = this;
				_result = client::Run(options);
				return maxon::OK;
			}) iferr_return;
		if (!_prepare.Start(_view))
			return false;
		cxplat::Exchange(&_acceptCallbacks, 1);
		iferr (_thread.Start())
		{
			cxplat::Exchange(&_acceptCallbacks, 0);
			_prepare.Shutdown();
			return false;
		}
		_pending = true;
		_suppressFrames = false;
		_cameraObserved = false;
		_lastScenePoll = _lastMotionPoll = _lastRedrawProbe = _heldSince = 0;
		_displayBudget = preview::PresentationBudget{};
		// Establish observation baseline now, not on the first drag Draw.
		ReadCamera(active, active->GetRenderBaseDraw(), false);
		Controls(true);
		SetTimer(30);
		SetStatus("Cycles rendering..."_s);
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
		if (!_regionSession.active) // Region coordinates belong to the Render Settings size.
			ViewportIprSize(document, _width, _height);
		if (Int64(_width) * _height > 16777216)
			return false;
		// The request is the region when one is rendered; the scene and camera stay on the full frame.
		quality.width = unsigned(_regionSession.active ? _regionSession.x1 - _regionSession.x0 : _width);
		quality.height = unsigned(_regionSession.active ? _regionSession.y1 - _regionSession.y0 : _height);
		quality.samples = unsigned(samples);
		quality.device = unsigned(device);
		quality.edge = unsigned(edge);
		quality.interactiveSamples = unsigned(interactiveSamples);
		quality.fullResolutionDuringInput = inputResolution == 1 ? 1u : 0u;
		quality.automaticEdge = inputResolution == 2 ? 1u : 0u;
		return true;
	}
	void Observe(Int32 source)
	{
		if(PauseHeld())return; // Resume observes current document; no hidden capture/reset while paused.
		if (cxplat::CompareExchange(&_workerFault, 0, 0) || !_live || !_sourceDocument || _capturing || _reloadRequested || _stopRequested)
			return;
		const UInt64 now = cxplat::NowMilliseconds();
		const Bool motionOnly = source == 1 || !CaptureContext();
		auto& lastPoll = motionOnly ? _lastMotionPoll : _lastScenePoll;
		// Camera and matrices follow every clock tick; the data/graph pass stays at 80 ms.
		if (now - lastPoll < (motionOnly ? 10u : 80u))
			return;
		lastPoll = now;
		BaseDocument *active = GetActiveDocument();
		if (active != _sourceDocument)
		{
			RequestStop(StopReason::DocumentChanged);
			SetStatus("Document changed; stopping its IPR."_s);
			return;
		}
		if (_life.state == preview::State::ReloadRequired || _life.state == preview::State::Failed)
			return;
		if (!motionOnly && !SameRegion(_area.region, _regionSession))
		{
			// The worker window is fixed per session: a new IPR region needs a fresh session.
			RequestStop(StopReason::Reload);
			SetStatus("IPR region changed; restarting the IPR..."_s);
			return;
		}
		if (!motionOnly && (IprAovMask(active) != _aovMask || ExtraChanged(active)))
		{
			// Cycles creates passes with the session: a new AOV set needs a fresh IPR session.
			RequestStop(StopReason::Reload);
			SetStatus("AOV set changed; restarting the IPR..."_s);
			return;
		}
		GetBool(kLive, _monitor);
		delta::Quality quality;
		if (!ReadQuality(active, quality))
		{
			RequireReload("Render settings are outside supported ranges."_s);
			return;
		}
		if (_regionSession.active && (_regionSession.fw != _width || _regionSession.fh != _height))
		{
			// The worker window belongs to the old frame size: restart with the region rescaled.
			RequestStop(StopReason::Reload);
			return;
		}
		_mailbox.SetHeld(MouseHeld());
		_mailbox.SetQuality(quality); // A busy mailbox is retried on the next observation.
        // Follow scene edits controls scene capture, not the IPR render controls.
        // Denoise and the other settings must still reach the running worker.
        if (!motionOnly && !_monitor)
        {
            String error;
            if (!PollIncrementalRenderSettings(_incremental, error))
            {
                TraceCaptureFailure(error);
                RequireReload(error);
                return;
            }
        }
		if (_monitor)
		{
			const UInt64 cameraBefore = _cameraGeneration;
			ReadCamera(active, active->GetRenderBaseDraw(), false);
			if (cameraBefore && cameraBefore != _cameraGeneration)
				_prepare.DropFullFrames();
			if (BaseVideoPost *liveNode = FindRenderSettings(active))
			{
				const BaseContainer& policy = liveNode->GetDataInstanceRef();
				// On Release defers while the mouse is held; a long hold still refreshes the
				// deferred categories once per interval on a data pass (0 = only on release).
				const Bool held = MouseHeld();
				Bool interacting = held;
				if (!held)
					_heldSince = 0;
				else if (!_heldSince)
					_heldSince = now;
				else if (!motionOnly)
				{
					const Int32 refresh = policy.GetInt32(kLiveReleaseRefreshId, 1000);
					if (refresh > 0 && now - _heldSince >= UInt64(refresh))
					{
						interacting = false;
						_heldSince = now;
					}
				}
				SetIncrementalLivePolicy(_incremental, policy.GetInt32(kLiveGeometryId, 0), policy.GetInt32(kLiveInstancesId, 0),
					policy.GetInt32(kLiveMaterialsId, 0), interacting);
			}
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
		if (!GeIsMainThreadAndNoDrawThread() || _workerFaultShown || cxplat::CompareExchange(&_workerFault, 0, 0) != 2)
			return;
		_workerFaultShown = true;
		_live = false;
		_suppressFrames = true;
		_life.Fail();
		SetStatus(String("Cycles: ") + String(_workerError) + String(". Reload Scene to retry."));
		ShowState();
		Controls(_pending);
	}
	void ConsumeAck()
	{
		if (!AcceptCallbacks())
		{
			cxplat::Exchange(&_ackReady, 0);
			return;
		}
		const int validation = _mailbox.ValidationResult();
		if (validation < 0)
			RequireReload("State validation failed; see console. Reload Scene is required."_s);
		else if (validation == 1)
			SetStatus("Validation passed: native Cycles state matches a fresh full export."_s);
		else if (validation == 2)
			SetStatus("Scene changed after reference capture. Retry validation when idle."_s);
		if (cxplat::Exchange(&_ackReady, 0) && AcceptCallbacks())
		{
			_revision = UInt64(cxplat::CompareExchange64(&_ackRender, 0, 0));
			_life.WorkerApplied();
			if (_mailbox.HasSceneChanges())
				_life.BeginApply();
			ShowState();
		}
	}
	void PumpPresentation()
	{
		if (cxplat::CompareExchange(&_workerFault, 0, 0) || (_suppressFrames && _pending) || _stopRequested || _displayFailed ||
				(!_displayActive && !_prepare.Ready()))
			return;
		const UInt64 start = MonotonicUs();
		const UInt64 allowance = _displayBudget.Remaining(start, MouseHeld());
		if (!allowance)
			return;
		const Bool ok = Publish(allowance);
		const UInt64 spent = MonotonicUs() - start;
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
			SetStatus("Preview conversion failed. Reload Scene to retry."_s);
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
		PumpPause();
		Observe(source);
		PumpPresentation();
	}
	void StartExplicit()
	{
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
			reason = _statusText;
			if (reason.IsEmpty()) reason = String("Preview failed during ") + String(_captureStage);
			FeedbackContext failure;
			if (BaseDocument *active = GetActiveDocument()) failure.document = active->GetDocumentName().GetString();
			failure.epoch = _life.epoch;
			Int32 chosenDevice = -1;
			GetInt32(kDevice, chosenDevice);
			const String workerFolder = PathText(_directory);
			Feedback(FeedbackLevel::Error, "capture.error"_s, String(_captureStage) + String(": ") + reason +
				String(" | device=") + String::IntToString(chosenDevice) + String(" worker folder=") + (workerFolder.IsEmpty() ? String("(empty)") : workerFolder) +
				String(" render settings=") + (FindRenderSettings(GetActiveDocument()) ? String("Cyclex") : String("none (Cyclex is not the active renderer)")), failure);
			if (!_pending)
				Feedback(FeedbackLevel::Info, "worker.identity"_s, "worker=not started (scene preparation failed)"_s, failure);
			TraceCaptureFailure(String("Preview stage=") + String(_captureStage) + String("\n") + reason);
			_live = false;
			cxplat::Exchange(&_acceptCallbacks, 0);
			_sessionDocument = nullptr;
			_life.Fail();
			if (_pending)
			{
				// A late Begin error can occur after transport startup. Retain both
				// jobs and their scene until the common asynchronous drain joins them.
				RequestStop(StopReason::Failure);
				SetStatus(reason);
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
	// Device chosen in this panel when the document has no Cyclex render settings to store it.
	Int32 _deviceChoice = cinema::Int32(cinecycles::backend::kDefault);

public:
 enum class ViewportCopy { Empty, Busy, Same, Copied };
 // IPR (Viewport), main thread without a draw thread.
 String StatusText() const { return _statusText; }
 Bool Headless() const { return _headless; }
 Bool SessionLive() const { return _live && _pending && !_stopRequested && !_reloadRequested; }
 // Follows the window: gadgets are bypassed only while it is closed.
 void SyncHeadless() { _headless = !IsOpen(); }
 void StartForViewport()
 {
  SyncHeadless();
  SyncRenderControls(GetActiveDocument());
  _startingForViewport=true;
  Command(kRender,BaseContainer());
  _startingForViewport=false;
 }
 // IPR (Viewport) was switched on. A session running in the window restarts at the view size and the
 // window stops showing it, so the same frames are not converted and drawn twice.
 void HandOverToViewport()
 {
  if(!GeIsMainThreadAndNoDrawThread())return;
  if(IsOpen())_area.Redraw();
  if(_headless || !SessionLive())return;
  RequestStop(StopReason::Reload);
  SetStatus("Cyclex IPR moved to the viewport."_s);
 }
 // Live geometry during a drag: called by the editor probe while Cinema evaluates the document with
 // EXECUTIONFLAGS::INMOVE on the main thread. One scene poll (80 ms throttle in Observe) reads the
 // edited geometry before the views draw.
 void ServiceDuringMove()
 {
  if(!SessionLive() || _inTick || _capturing)return;
  MoveEvaluationFlag()=true;
  finally {MoveEvaluationFlag()=false;};
  Service(2);
 }
 // IPR (Viewport) was switched off: the window shows its image again.
 void RedrawImage() { if(IsOpen() && GeIsMainThreadAndNoDrawThread())_area.Redraw(); }
 // The window owns its session; without a window the viewport stops what it started.
 void StopForViewport() { if(_headless && _pending)Command(kStop,BaseContainer()); }
 // Cyclex IPR menu of the view panel. Same handlers as the toolbar; no gadget is read.
 Bool SessionPaused() const { return (cxplat::CompareExchange64(const_cast<volatile cxplat::Atomic64 *>(&_pauseRequest),0,0)&1)!=0; }
 Bool PauseAvailable() const {
  return SessionLive() && cxplat::CompareExchange(const_cast<volatile cxplat::Atomic32 *>(&_pauseAvailable),0,0) &&
   !cxplat::CompareExchange(const_cast<volatile cxplat::Atomic32 *>(&_workerFault),0,0) && _life.state!=preview::State::ReloadRequired;
 }
 Bool ClayAvailable() const {
  return SessionLive() && !PauseHeld() && !cxplat::CompareExchange(const_cast<volatile cxplat::Atomic32 *>(&_workerFault),0,0);
 }
 Bool Clay() const { return _clay; }
 Bool Greyscale() const { return _blackWhite; }
 Int32 Channel() const { return _selectedChannel; }
 Bool HasImage() const { return _hasFrame; }
 void ViewportCommand(Int32 action)
 {
  if(_inTick || _capturing || !GeIsMainThreadAndNoDrawThread())return;
  SyncHeadless();
  switch(action) {
   case kViewportPause: Command(kPause,BaseContainer());break;
   case kViewportReload: Command(kReload,BaseContainer());break;
   case kViewportStop: Command(kStop,BaseContainer());break;
   case kViewportClay: Command(kClay,BaseContainer());break;
   case kViewportCopyImage: CopyImage();StatusSetText(_statusText);break;
   case kViewportRgba: case kViewportRgb: case kViewportAlpha: case kViewportGreyscale:
   {
    BaseDocument *doc=GetActiveDocument();
    if(!doc || !SessionLive() || doc!=_sourceDocument || !RefreshPresentation(doc,false))break;
    if(action==kViewportGreyscale)SetBlackWhite(!_blackWhite);
    else SelectChannel(action==kViewportRgba?2:action==kViewportRgb?0:1);
    _view->channel=_selectedChannel;_view->blackWhite=_blackWhite;
    _displayActive=false;
    if(_prepare.SetView(_view))SetTimer(20);
    break;
   }
   default: break;
  }
 }
 void HeadlessTick() { if(_headless && BackendBusy())Timer(BaseContainer()); }
 // Same cleanup as closing the window, once the viewport session has ended.
 void FinishHeadless() { if(!_headless || BackendBusy())return; Shutdown();_headless=false; }
 // Main thread. Copies the finished image only; no scene access and no waiting.
 // frame: display floats of the shown image (no copy); null = target holds the 8-bit bitmap.
 ViewportCopy CopyForViewport(const ViewportFrameKey& last,ViewportFrameKey& next,BaseBitmap& target,maxon::StrongRef<PreparedPreviewFrame>& frame,
  const BaseDocument*& document,const BaseDraw*& view,Float& x0,Float& y0,Float& x1,Float& y1) {
  if(!_area.bitmapLock.TryLockShared())return ViewportCopy::Busy;
  finally {_area.bitmapLock.UnlockShared();};
  if(!_pending || !_hasFrame || !_sourceDocument || !_cameraView || !_area.bitmap || _area.bitmap->GetBw()<=0 || _area.bitmap->GetBh()<=0)
   return ViewportCopy::Empty;
  next.epoch=_area.bitmapEpoch;next.sequence=_area.bitmapSequence;next.presentation=_area.bitmapPresentation;
  next.frame=_area.frame?static_cast<const void*>(&*_area.frame):nullptr;next.valid=true;
  if(next==last && document==_sourceDocument && view==_cameraView)return ViewportCopy::Same;
  frame=nullptr;
  if(_area.frame && _area.frame->view.GetCount()==Int(_area.frame->info.width)*_area.frame->info.height*3)frame=_area.frame;
  else if(!_area.bitmap->CopyTo(&target))return ViewportCopy::Empty;
  document=_sourceDocument;view=_cameraView;
  x0=y0=0;x1=y1=1;
  // A Final frame (no IPR frame object) is always full size.
  // The region of the image itself: during a restart the session already belongs to the next one.
  const IprRegion& shown=_area.shown;
  if(_area.frame && shown.active && shown.fw>0 && shown.fh>0) {
   x0=Float(shown.x0)/shown.fw;x1=Float(shown.x1)/shown.fw;
   y0=Float(shown.y0)/shown.fh;y1=Float(shown.y1)/shown.fh;
  }
  return ViewportCopy::Copied;
 }
 // A frame is ready: the message path of IPR (Viewport), with or without the window.
 void PresentForViewport() {
  if(_inTick || _capturing || !_pending || !GeIsMainThreadAndNoDrawThread())return;
  _inTick=true;
  finally {_inTick=false;};
  ConsumeAck();
  PumpPresentation();
 }
 Bool BackendBusy() const {return _pending || _capturing || bool(_thread);}
 Bool StopForFinal(){if(_pending){Command(kStop,BaseContainer());DrainCompletion();}return !_pending&&!_capturing&&!_thread;}
 // Controls edit the stored IPR-only values (raw profile), never the effective
 // Final-preview copy; otherwise a later edit would write Final values into IPR.
 // Pressed = the category is frozen (Live Update = Manual); tooltips name the current policy.
 void SyncFreezeButtons(BaseVideoPost* p){
  static const char* const names[3]={"Geometry / Deformers","Particles / Cloner / Instances","Materials / Textures"};
  static const char* const policies[3]={"Live","On Release","Manual (frozen)"};
  for(Int32 i=0;i<3;++i){
   const Int32 policy=p?ClampValue(p->GetDataInstanceRef().GetInt32(kLiveGeometryId+i,0),Int32(0),Int32(2)):0;
   _freezeButtons[i].Tooltip(String("Live Update: ")+String(names[i])+String(" - ")+String(policies[policy])+
     String(policy==2?"<br>Click: update live again":"<br>Click: freeze (keep the IPR as it is until unfrozen or Reload)"));
   ToolState(_freezeButtons[i],p!=nullptr,policy==2);
  }
 }
 void SyncRenderControls(BaseDocument* doc){
  auto* p=FindRenderSettings(doc);render::Settings s;
  if(p){if(!ReadRenderSettings(p->GetDataInstanceRef(),true,0,s,false))return;}
  else{BaseContainer defaults;InitRenderSettings(defaults);if(!ReadRenderSettings(defaults,true,0,s,false))return;}
  SetInt32(kSamples,s.i(render::Samples),1,1048576);_denoise=s.b(render::Denoise);ToolState(_denoiseButton,!_iprUseFinal,_denoise);
  SetFloat(kNoise,s.values[render::Noise],0,1,.001,FORMAT_FLOAT);_iprAdaptive=s.b(render::Adaptive);
  _iprUseFinal=p && p->GetDataInstanceRef().GetBool(kIprUseFinalId,false);ToolState(_finalButton,true,_iprUseFinal);ToolState(_denoiseButton,!_iprUseFinal,_denoise);
  Enable(kNoise,!(_stopRequested||_reloadRequested) && !_iprUseFinal && _iprAdaptive); // follow the Adaptive Sampling checkbox at once
  SetBool(kLightTree,s.b(render::LightTree));Enable(kLightTree,!(_stopRequested||_reloadRequested) && !_iprUseFinal);
  SetInt32(kDevice,p?cinema::Int32(cinecycles::backend::Local(unsigned(p->GetDataInstanceRef().GetInt32(CC_DEVICE,cinema::Int32(cinecycles::backend::kDefault))))):_deviceChoice);
  const Int32 scale=p?p->GetDataInstanceRef().GetInt32(CC_PREVIEW_SCALE,50):50;{const Int32 divisor=scale<=13?8:scale<=25?4:scale<=50?2:1;SetInt32(kScale,divisor);SetInt32(kScaleBar,divisor);}
  SyncFreezeButtons(p);
  if(p){const auto& bc=p->GetDataInstanceRef();SetInt32(kInteractiveEdge,bc.GetInt32(kInteractiveEdgeId,192));SetInt32(kInteractiveSamples,bc.GetInt32(kInteractiveSamplesId,4));SetInt32(kInputResolution,bc.GetInt32(kInputResolutionId,2));SetInt32(kCameraMode,bc.GetInt32(kIprCameraId,0));_cameraModeValue=bc.GetInt32(kIprCameraId,0);_finalCamera=_cameraModeValue==1;}
  Controls(_pending);
  UpdateSaveHere();
 }
	// Public CommandData subcommands for reproducible tests and scripting. They
	// use the same UI actions; no renderer work occurs in a Python callback.
	Bool Automation(Int32 subid)
	{
		if (subid >= 1 && subid <= 4)
		{
			const Int32 action[4] = { kRender, kStop, kReload, kValidate };
			return Command(action[subid - 1], BaseContainer());
		}
		const String folder = diagnostics::TempDirectory();
		if (folder.IsEmpty())
			return false;
		const String pid = String::IntToString(Int64(cxplat::CurrentProcessId()));
		if (subid == 5)
		{
			const String path = folder + String("Cyclex-preview-") + pid + String(".png");
            return _hasFrame && SavePreparedPng(PublishedFrame(),Filename(path));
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
				const String path = folder + String("Cyclex-reference-") + pid + String(i ? "-local.bin" : "-baked.bin");
				diagnostics::File file;
				if (!file.Open(path, false) || !file.Write(data.GetFirst(), Int(data.GetCount())))
					return false;
			}
			return true;
		}
		if (subid == 7)
		{
			const String path = folder + String("Cyclex-state-") + pid + String(".txt");
			diagnostics::File file;
			if (!file.Open(path, false))
				return false;
			String status;
			status = _statusText;
			char text[1024]{};
			const int size = snprintf(text,
							sizeof(text),
							"build=%s\nepoch=%llu\nscene=%llu\nrender=%llu\nbitmap_scene=%llu\nbitmap_render=%"
							"llu\nsequence=%llu\npending=%d\nstate=%d\n",
							CINECYCLES_BUILD_ID,
							(unsigned long long)_life.epoch,
							(unsigned long long)UInt64(cxplat::CompareExchange64(&_ackScene, 0, 0)),
							(unsigned long long)_revision,
							(unsigned long long)_area.bitmapSceneRevision,
							(unsigned long long)_area.bitmapRevision,
							(unsigned long long)_area.bitmapSequence,
							Int32(_pending),
							Int32(_life.state));
			if (size <= 0 || !file.Write(text, Int(size < int(sizeof(text)) ? size : int(sizeof(text)) - 1)))
				return false;
			const String line = String("status=") + status + String("\n");
			char utf8[16384]{};
			const Int32 bytes = line.GetCString(utf8, sizeof(utf8), STRINGENCODING::UTF8);
			return bytes >= 0 && file.Write(utf8, bytes);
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
		const UInt64 now = cxplat::NowMilliseconds();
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
		cxplat::Exchange(&_acceptCallbacks, 0);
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
        _prepare.ClearFrame(); // Closing releases CPU frames; Stop keeps them for saving.
        _view=nullptr;_reference=nullptr;_viewDocument=nullptr;
		_pixels.Reset();
		_displayPixels.Reset();
		_displayFrame=nullptr;
        _hasFrame=false;
        _area.bitmapLock.Lock();
        _area.frame=nullptr;if(_area.bitmap)_area.bitmap->FlushAll();
        _area.bitmapLock.Unlock();
		_payload.Reset();
	}
	Bool AskClose() override
	{
		if (_finalFrameRunning) { _finalFrame.End(true); _finalFrameRunning = false; BaseDocument::Free(_finalFrame.document); }
		if (_pending && ViewportIprEnabled())
		{
			_headless = true; // IPR (Viewport) continues this session without the window.
			return false;
		}
		if (_pending)
		{
			_closing = true;
			RequestStop(StopReason::Close);
			return true;
		}
		Shutdown();
		return false;
	}
    Bool CreateLayout() override {
        _headless=false;
        PreviewUiPhase("layout.enter");
        SetTitle("Cyclex IPR"_s);
        _panelLayoutInitialized=false;
        // Native C4D layout (Cyclex RenderView v4): menu bar / toolbar / image + inspector /
        // status. Inspector = histogram + Look | References | Render tabs of label/control
        // rows. No web view or foreign window toolkit; Cinema owns DPI, theme and docking.
        // Width 0 = fit the text: the grid column takes the longest label (a fixed 92 px clipped "Interactive ...").
        const auto label=[this](Int32 id,const maxon::String& text){AddStaticText(id,BFH_LEFT|BFV_CENTER,0,0,text,0);};
        const auto rows=[this](Int32 id){GroupBegin(id,BFH_SCALEFIT,2,0,String(),0);GroupBorderSpace(6,6,6,6);GroupSpace(8,5);};

        // Dialog menu bar next to the docker handle (≡ itself belongs to Cinema).
        // Scene authoring (one Undo step each, nothing created implicitly by rendering),
        // converter and file actions live here instead of the toolbar.
        MenuFlushAll();
        MenuSubBegin("Cyclex"_s);
        MenuAddString(kSceneConverter,"Scene Converter..."_s);
        MenuAddString(kSavePreview,"Save Image..."_s);
        MenuAddString(kFeedback,"Feedback / Log..."_s);
        MenuAddSeparator();
        MenuAddCommand(kCyclexSupportCommandId);
        MenuAddCommand(kCyclexSendDiagnosticsCommandId);
        MenuAddCommand(kCyclexAboutCommandId);
        MenuSubEnd();
        MenuSubBegin("Add"_s);
        MenuAddString(kAddCamera,"Camera"_s);
        MenuAddString(kAddArea,"Area Light"_s);MenuAddString(kAddSpot,"Spot Light"_s);
        MenuAddString(kAddSun,"Sun"_s);MenuAddString(kAddSunSky,"Sun and Sky"_s);MenuAddString(kAddDome,"Dome Light"_s);
        MenuAddSeparator();
        MenuAddString(kAddObjectTag,"Add Object tag"_s);MenuAddString(kAddLightTag,"Add Light tag"_s);
        MenuAddString(kAddCameraTag,"Add Camera tag"_s);
        MenuSubEnd();
        MenuSubBegin("Material"_s);
        MenuAddString(kAddMaterial,"Cyclex Material"_s);
        MenuAddCommand(kCyclexToonMaterialCommandId);MenuAddCommand(kCyclexGlassMaterialCommandId);
        MenuAddCommand(kCyclexMetallicMaterialCommandId);MenuAddCommand(kCyclexTranslucentMaterialCommandId);
        MenuAddSeparator();
        MenuAddCommand(kCyclexVolumeMaterialCommandId);MenuAddCommand(kCyclexVolumeScatterMaterialCommandId);
        MenuAddCommand(kCyclexVolumeAbsorptionMaterialCommandId);MenuAddCommand(kCyclexPrincipledHairMaterialCommandId);MenuAddCommand(kCyclexHairBsdfMaterialCommandId);
        MenuSubEnd();
        MenuFinished();

        // Layer 1 - toolbar. Transport + copy first (top-left, as in other renderers),
        // then render toggles, then viewer-only settings that are never baked in.
        GroupBegin(132,BFH_SCALEFIT,0,1,String(),0);GroupBorderSpace(4,3,4,3);GroupSpace(6,0);
        GroupBegin(136,BFH_LEFT|BFV_CENTER,6,1,String(),0);GroupSpace(2,0);
        const struct { Int32 id; SquareViewButton* button; SquareViewButton::Glyph glyph; } transport[] = {
            {kRender,&_playButton,SquareViewButton::Glyph::Play},
            {kStop,&_stopButton,SquareViewButton::Glyph::Stop},{kReload,&_reloadButton,SquareViewButton::Glyph::Reload},
            {kCopyImage,&_copyButton,SquareViewButton::Glyph::Copy},
            {kRegion,&_regionButton,SquareViewButton::Glyph::Region}};
        _playButton.Primary(true);
        for(const auto& t:transport){t.button->SetGlyph(t.glyph);AddUserArea(t.id,BFH_LEFT|BFV_CENTER,28,28);AttachUserArea(*t.button,t.id);}
        {
            BaseContainer b;b.SetBool(BITMAPBUTTON_BUTTON,true);b.SetInt32(BITMAPBUTTON_ICONID1,12099);b.SetInt32(BITMAPBUTTON_FORCE_SIZE,20);
            b.SetInt32(BITMAPBUTTON_BORDER,BORDER_NONE);b.SetBool(BITMAPBUTTON_NOBORDERDRAW,true); // no frame padding: keeps the toolbar height
            b.SetString(BITMAPBUTTON_TOOLTIP,"Render Final frame to Picture Viewer<br>Shift+click: render it here, in the IPR view (Final settings, motion blur)"_s);
            AddCustomGui(kFinalFrame,CUSTOMGUI_BITMAPBUTTON,String(),BFH_LEFT|BFV_CENTER,0,0,b);
        }
        GroupEnd();
        AddSeparatorV(20,BFV_CENTER);
        AddComboBox(kDevice,BFH_LEFT|BFV_CENTER,80,0);AddChild(kDevice,0,"CPU"_s);AddChild(kDevice,cinema::Int32(cinecycles::backend::kGpu),String(cinecycles::backend::kGpuName));
        GroupBegin(138,BFH_LEFT|BFV_CENTER,2,1,String(),0);GroupSpace(2,0);
        _finalButton.Label("Final"_s);AddUserArea(kIprUseFinal,BFH_LEFT|BFV_CENTER,52,28);AttachUserArea(_finalButton,kIprUseFinal);
        _denoiseButton.Label("Denoise"_s);AddUserArea(kDenoise,BFH_LEFT|BFV_CENTER,68,28);AttachUserArea(_denoiseButton,kDenoise);
        GroupEnd();

        AddSeparatorV(20,BFV_CENTER);
        AddComboBox(kChannelMode,BFH_LEFT|BFV_CENTER,80,0);
        AddChild(kChannelMode,0,"RGBA"_s);AddChild(kChannelMode,1,"RGB"_s);AddChild(kChannelMode,2,"Alpha"_s);
        AddSeparatorV(20,BFV_CENTER);
        AddComboBox(kCameraMode,BFH_LEFT|BFV_CENTER,150,0);AddChild(kCameraMode,0,"Render View"_s);AddChild(kCameraMode,1,"Final Camera (Stage)"_s);
        {
            // Live Update freeze toggles, the same settings as Render Settings > Live Update.
            static const char* const kinds[3]={"geometry","particles","materials"};
            GroupBegin(144,BFH_LEFT|BFV_CENTER,3,1,String(),0);GroupSpace(2,0);
            const Filename icons=GeGetPluginPath()+"res"_s+"icons"_s;
            for(Int32 i=0;i<3;++i){
                _freezeButtons[i].LoadIcon(icons+(String("cyclex_freeze_")+String(kinds[i])+String("_off.png")),
                    icons+(String("cyclex_freeze_")+String(kinds[i])+String("_on.png")));
                AddUserArea(kFreezeGeometry+i,BFH_LEFT|BFV_CENTER,28,28);AttachUserArea(_freezeButtons[i],kFreezeGeometry+i);
            }
            GroupEnd();
        }
        AddStaticText(134,BFH_SCALEFIT,0,0,String(),0);
        AddComboBox(kZoomMode,BFH_RIGHT|BFV_CENTER,80,0);ZoomChoices();
        AddButton(kOriginal,BFH_RIGHT|BFV_CENTER,0,0,"1:1"_s);
        // Preview scale: the same value as Render > Preview scale (Command keeps both in sync).
        AddComboBox(kScaleBar,BFH_RIGHT|BFV_CENTER,64,0);
        AddChild(kScaleBar,1,"Full"_s);AddChild(kScaleBar,2,"1/2"_s);AddChild(kScaleBar,4,"1/4"_s);AddChild(kScaleBar,8,"1/8"_s);
        AddSeparatorV(20,BFV_CENTER);
        if(!AddSettingsToggle())return false;
        GroupEnd();

        // Layer 2 - image and inspector. kRightPanel is the element the toggle hides.
        // The body is a weighted group: drag the splitter between image and panel to resize the panel.
        GroupBegin(kViewBody,BFH_SCALEFIT|BFV_SCALEFIT,2,0,String(),BFV_GRIDGROUP_ALLOW_WEIGHTS);
        AddUserArea(kImage,BFH_SCALEFIT|BFV_SCALEFIT,640,360);AttachUserArea(_area,kImage);
        GroupBegin(kRightPanel,BFH_SCALEFIT|BFV_SCALEFIT,1,0,String(),0);GroupBorderSpace(6,0,4,0);GroupSpace(0,6);
        AddUserArea(kHistogram,BFH_SCALEFIT|BFV_TOP,160,96);AttachUserArea(_histogram,kHistogram);
        // Preview: viewer-only inspection (Greyscale) and the IPR material override (Clay); always visible.
        rows(177);
        label(178,"Greyscale"_s);AddCheckbox(kBlackWhite,BFH_SCALEFIT,0,0,"Show luminance"_s);
        label(179,"Clay render"_s);AddCheckbox(kClay,BFH_SCALEFIT,0,0,"Override materials (IPR)"_s);
        GroupEnd();
        // Switch buttons (multi-select like the Attribute Manager tabs): each shows or hides its section.
        // Tab strip in the Attribute Manager style: flat tabs, no gaps, active tab marked.
        GroupBegin(139,BFH_SCALEFIT|BFV_TOP,4,1,String(),0);GroupSpace(0,0);GroupBorderSpace(0,2,0,2);
        for(SquareViewButton* chip:{&_chipColor,&_chipAov,&_chipReferences,&_chipRender})chip->Tab(true);
        _chipColor.Label("Color / Output"_s);AddUserArea(kChipColor,BFH_LEFT|BFV_CENTER,104,22);AttachUserArea(_chipColor,kChipColor);
        _chipAov.Label("AOV"_s);AddUserArea(kChipAov,BFH_LEFT|BFV_CENTER,48,22);AttachUserArea(_chipAov,kChipAov);
        _chipReferences.Label("References"_s);AddUserArea(kChipReferences,BFH_LEFT|BFV_CENTER,88,22);AttachUserArea(_chipReferences,kChipReferences);
        _chipRender.Label("Render"_s);AddUserArea(kChipRender,BFH_LEFT|BFV_CENTER,68,22);AttachUserArea(_chipRender,kChipRender);
        GroupEnd();
        ScrollGroupBegin(143,BFH_SCALEFIT|BFV_SCALEFIT,SCROLLGROUP_VERT|SCROLLGROUP_AUTOVERT,160,0);
        // Sections fill the panel height: the native attribute panels (Color / Output, AOV) grow with the
        // window and scroll inside themselves; References / Render stay top-anchored (BFV_TOP).
        GroupBegin(135,BFH_SCALEFIT|BFV_SCALEFIT,1,0,String(),0);GroupSpace(0,6);

        // Native parameter panel (Attribute Manager widgets, right-click reset, Undo) bound to the
        // Cyclex Render Settings node, restricted to one tab: every other tab is hidden, so the
        // only switch buttons are the ones above.
        const auto attributePanel=[this](Int32 slot,Int32 gadget,Int32 tab){
            BaseContainer attr;attr.SetBool(DESCRIPTION_ALLOWFOLDING,true);
            attr.SetInt32(DESCRIPTION_HIDE_TOP_GROUP_TITLE,DESCRIPTION_HIDE_TOP_GROUP_TITLE_ALWAYS);
            _attr[slot]=static_cast<DescriptionCustomGui*>(AddCustomGui(gadget,CUSTOMGUI_DESCRIPTION,String(),BFH_SCALEFIT|BFV_SCALEFIT,160,200,attr));
            _attrTab[slot]=tab;
            if(!_attr[slot]){FeedbackDeferred(FeedbackLevel::Warning,"renderview.attributes"_s,"Cannot create the native attribute panel."_s);return;}
            iferr(_attr[slot]->ModifyDescription(maxon::Delegate<void(GeListNode*,Description&,DESCFLAGS_DESC)>([tab](GeListNode*,Description& description,DESCFLAGS_DESC){
                const Int32 tabs[]={ID_VIDEOPOSTPROPERTIES,kTabPaths,kTabDenoising,kTabFilm,kTabMotion,presentation::Group,kTabPerformance,kTabSystem,CC_TAB_SAVEHERE,CC_TAB_AOV};
                for(const Int32 other:tabs)
                    if(BaseContainer* group=description.GetParameterI(DescID::Create(DescLevel(other,DTYPE_GROUP,0)),nullptr))group->SetBool(DESC_HIDE,other!=tab);
            }))) {
                FeedbackDeferred(FeedbackLevel::Warning,"renderview.attributes"_s,String("Cannot restrict the attribute panel to one tab: ")+String(err.ToString()));
            }
        };
        _attrDocument=nullptr;_attrNode=nullptr;

        // Color / Output (the shared Look) and what the file will contain.
        GroupBegin(140,BFH_SCALEFIT|BFV_SCALEFIT,1,0,String(),0);
        attributePanel(0,kAttrColor,presentation::Group);
        GroupEnd(); // Color / Output

        // AOV: the node's AOV tab.
        GroupBegin(186,BFH_SCALEFIT|BFV_SCALEFIT,1,0,String(),0);
        attributePanel(1,kAttrAov,CC_TAB_AOV);
        GroupEnd();

        // References: a still image (file or a snapshot of the current render) shown over,
        // under or beside the render (wipe). Viewer-only: never sent to the worker or PV.
        GroupBegin(141,BFH_SCALEFIT|BFV_TOP,1,0,String(),0);
        rows(148);
        label(158,"Reference"_s);AddCheckbox(kImageEnabled,BFH_SCALEFIT,0,0,"Show reference"_s);
        label(159,"Source"_s);AddStaticText(kImageName,BFH_SCALEFIT,0,0,"No image"_s,0);
        label(160,String());
        GroupBegin(127,BFH_SCALEFIT,3,1,String(),0);GroupSpace(4,0);
        AddButton(kLoadImage,BFH_SCALEFIT,0,0,"Load image..."_s);AddButton(kSnapshot,BFH_SCALEFIT,0,0,"Snapshot"_s);
        AddButton(kClearImage,BFH_SCALEFIT,0,0,"Clear"_s);
        GroupEnd();
        label(161,"Mode"_s);AddComboBox(kImagePosition,BFH_SCALEFIT,160,0);
        AddChild(kImagePosition,1,"Over render"_s);AddChild(kImagePosition,0,"Under render"_s);AddChild(kImagePosition,2,"Wipe (reference | render)"_s);
        label(180,"Wipe %"_s);AddEditSlider(kImageSplit,BFH_SCALEFIT,160,0);
        label(162,"Fit"_s);AddComboBox(kImageFit,BFH_SCALEFIT,160,0);AddChild(kImageFit,0,"Fill / Cover"_s);AddChild(kImageFit,1,"Fit / Contain"_s);AddChild(kImageFit,2,"Stretch"_s);
        label(128,"Opacity %"_s);AddEditSlider(kImageOpacity,BFH_SCALEFIT,160,0);
        label(163,"Render"_s);AddCheckbox(kRenderEnabled,BFH_SCALEFIT,0,0,"Show render layer"_s);
        label(129,"Opacity %"_s);AddEditSlider(kRenderOpacity,BFH_SCALEFIT,160,0);
        label(164,"Alpha"_s);AddCheckbox(kUseAlpha,BFH_SCALEFIT,0,0,"Use render alpha"_s);
        GroupEnd();
        AddStaticText(181,BFH_SCALEFIT,0,0,"Snapshot keeps the current frame for A/B comparison."_s,0);
        GroupEnd(); // References

        GroupBegin(142,BFH_SCALEFIT|BFV_TOP,1,0,String(),0);
        GroupBegin(130,BFH_SCALEFIT|BFV_TOP,1,0,String(),0);GroupSpace(0,6);GroupBorderSpace(0,6,0,0);
        // Shared profile (light paths, film, denoise inputs, performance, output).
        GroupBegin(173,BFH_SCALEFIT,2,1,String(),0);GroupBorderSpace(6,0,6,0);GroupSpace(6,0);
        AddButton(kOpenRenderSettings,BFH_LEFT,0,0,"Render Settings..."_s);
        AddStaticText(174,BFH_SCALEFIT,0,0,"Shared with Final"_s,0);
        GroupEnd();
        // IPR-only values: explicitly separated, never read by Final/PV/Team/Save.
        // Device, Final quality and Denoise are on the toolbar and not repeated here.
        GroupBegin(169,BFH_SCALEFIT,1,0,"IPR only - not used by Final"_s,0);
        GroupBorder(UInt32(BORDER_GROUP_IN|BORDER_WITH_TITLE));GroupBorderSpace(4,4,4,4);
        rows(165);
        label(102,"Samples"_s);AddEditNumberArrows(kSamples,BFH_SCALEFIT,80,0);
        label(170,"Noise threshold"_s);AddEditNumberArrows(kNoise,BFH_SCALEFIT,80,0);
        label(183,"Light Tree"_s);AddCheckbox(kLightTree,BFH_SCALEFIT,0,0,"Many-light sampling"_s);
        label(106,"Preview scale"_s);AddComboBox(kScale,BFH_SCALEFIT,80,0);
        AddChild(kScale,1,"Full"_s);AddChild(kScale,2,"1/2"_s);AddChild(kScale,4,"1/4"_s);AddChild(kScale,8,"1/8"_s);
        label(167,"Resolution"_s);AddComboBox(kInputResolution,BFH_SCALEFIT,160,0);AddChild(kInputResolution,2,"Automatic"_s);AddChild(kInputResolution,0,"Progressive"_s);AddChild(kInputResolution,1,"Full preview"_s);
        label(114,"Interactive edge"_s);AddEditNumberArrows(kInteractiveEdge,BFH_SCALEFIT,80,0);
        label(115,"Interactive spp"_s);AddEditNumberArrows(kInteractiveSamples,BFH_SCALEFIT,80,0);
        label(166,"Live IPR"_s);AddCheckbox(kLive,BFH_SCALEFIT,0,0,"Follow scene edits"_s);
        GroupEnd();
        GroupEnd();
        // Final output file: Save Here tab of the Cyclex Render Settings.
        GroupBegin(182,BFH_SCALEFIT,1,0,"Output (Final)"_s,0);
        GroupBorder(UInt32(BORDER_GROUP_IN|BORDER_WITH_TITLE));GroupBorderSpace(6,4,6,6);GroupSpace(0,4);
        AddStaticText(kSaveHereInfo,BFH_SCALEFIT,0,0,String(),0);
        AddButton(kAddSaveHere,BFH_LEFT,0,0,"Enable Save Here"_s);
        GroupEnd();
        AddSeparatorH(0,BFH_SCALEFIT);
        GroupBegin(133,BFH_SCALEFIT,1,0,String(),0);GroupBorderSpace(6,4,6,6);GroupSpace(0,4);
        AddStaticText(kCameraSource,BFH_SCALEFIT,0,0,String(),0);AddStaticText(kSync,BFH_SCALEFIT,0,0,String(),0);
        AddButton(kValidate,BFH_LEFT,0,0,"Validate scene state"_s);
        GroupEnd();
        GroupEnd(); // 130
        GroupEnd(); // Render

        GroupEnd();GroupEnd(); // 135 (sections), scroll
        GroupEnd(); // right panel
        // Column weights: image flexible, panel starts at 320 px; the user drags the splitter (BFM_WEIGHTS_CHANGED).
        if(!_bodyWeightsSet) {
            _bodyWeights.SetInt32(GROUPWEIGHTS_PERCENT_W_CNT,2);
            _bodyWeights.SetFloat(GROUPWEIGHTS_PERCENT_W_VAL+0,1);
            _bodyWeights.SetFloat(GROUPWEIGHTS_PERCENT_W_VAL+1,-320);
            _bodyWeights.SetInt32(GROUPWEIGHTS_PERCENT_H_CNT,1);
            _bodyWeights.SetFloat(GROUPWEIGHTS_PERCENT_H_VAL+0,1);
            _bodyWeightsSet=true;
        }
        GroupWeightsLoad(kViewBody,_bodyWeights);
        GroupEnd(); // body

        // Layer 3 - one status line: state/messages left, quality (spp, time, device) right.
        GroupBegin(137,BFH_SCALEFIT,4,1,String(),0);GroupBorderSpace(8,2,8,3);GroupSpace(12,0);
        AddUserArea(kReadout,BFH_LEFT|BFV_CENTER,600,24);AttachUserArea(_readout,kReadout);
        AddUserArea(kStatus,BFH_SCALEFIT|BFV_CENTER,120,24);AttachUserArea(_statusArea,kStatus); // right-aligned against the resolution
        AddStaticText(kQualityInfo,BFH_RIGHT|BFV_CENTER,200,0,String(),0);
        _feedbackButton.Label("Log"_s);AddUserArea(kFeedback,BFH_RIGHT|BFV_CENTER,64,24);AttachUserArea(_feedbackButton,kFeedback);
        GroupEnd();
        return true;
    }
	Bool InitValues() override
	{
        PreviewUiPhase("init.enter");
		SelectChannel(2);ZoomChoices();SetBool(kBlackWhite,_blackWhite);SetFloat(kImageSplit,_imageSplit*100,0,100,1);
        SetBool(kImageEnabled,true);SetBool(kRenderEnabled,true);SetBool(kUseAlpha,true);
        SetInt32(kImagePosition,1);SetInt32(kImageFit,0);SetFloat(kImageOpacity,50,0,100,1);SetFloat(kRenderOpacity,100,0,100,1);
        LogPresentationInputs(GetActiveDocument());
        RefreshPresentation(GetActiveDocument(),_pending);
        SetBool(kLive, true);
		SetInt32(kDevice, 1);
		SetInt32(kSamples, 1024, 1, 1048576);
		SetInt32(kScale, 1); SetInt32(kScaleBar, 1);
		SetInt32(kInteractiveEdge, 192, 64, 2048);
		SetInt32(kInteractiveSamples, 4, 1, 64);
		SetInt32(kInputResolution, 2);
		SetInt32(kCameraMode, 0);
		_cameraModeValue = 0;
		_finalCamera = false;
		SetBool(kClay,_clay);
        SyncRenderControls(GetActiveDocument());
        SetRightPanelVisible(_rightPanelVisible);
        BindAttributes();
        SyncChips();_panelLayoutPending=true;SetTimer(20); // apply the section visibility after the first layout
        UpdateFeedbackButton();

		Controls(_pending);
		ShowState();
		SetStatus("Start Live IPR. Reload Scene recovers an unsupported or out-of-sync update."_s);
        PreviewUiPhase("init.ready");
        { // Cinema's ACES config used as the Look default.
            const Filename cinemaConfig=presentation::CinemaConfig();
            Feedback(FeedbackLevel::Info,"color.cinema_config"_s,(cinemaConfig.IsPopulated()?String("found ")+cinemaConfig.GetString():String("NOT FOUND (no Redshift folder in the Cinema install)"))+
                String(" | startup=")+GeGetStartupPath().GetString()+String(" | look source=")+String::IntToString(_viewOptions.config.IsPopulated()?(_viewOptions.config==cinemaConfig?1:2):0));
        }
		return true;
	}
	Bool Command(Int32 id, const BaseContainer&) override
	{
        if(id==kRender)_finalShown=false; // Play returns the view to IPR frames
        if(id==kRegion)
        {
            // Region toggle: with a region shown it returns to the whole frame; otherwise it arms
            // selection (the next left drag). Observe restarts the IPR when the region changes.
            if(_area.region.active){_area.region=IprRegion();_area.regionMode=false;}
            else _area.regionMode=!_area.regionMode;
            _regionButton.Selected(_area.regionMode||_area.region.active);
            _regionButton.Redraw();
            return true;
        }
        if(id==kFinalFrame)
        {
            BaseContainer state;
            const Bool shift=GetInputState(BFM_INPUT_KEYBOARD,BFM_INPUT_QUALIFIER,state) && (state.GetInt32(BFM_INPUT_QUALIFIER)&QSHIFT);
            return shift?StartFinalFrame():RequestPictureViewer(GetActiveDocument());
        }
        // Toolbar preview scale mirrors Render > Preview scale; both run the kScale path below.
        if(id==kScaleBar){Int32 value=1;GetInt32(kScaleBar,value);SetInt32(kScale,value);id=kScale;}
        if(id==kScale){Int32 value=1;GetInt32(kScale,value);SetInt32(kScaleBar,value);}
        if (id == kRender || id == kPause || id == kStop || id == kReload || id == kToggleSidebar || (id >= kDisplayEnabled && id <= kDocumentConfig)) PreviewUiPhase("command", id);
        if(id==kPause)
        {
            if(!_pending || !_live || _stopRequested || _reloadRequested || !AcceptCallbacks() ||
                !cxplat::CompareExchange(&_pauseAvailable,0,0) || _life.state==preview::State::ReloadRequired)
            {SetStatus("Pause is unavailable for the current worker/session."_s);return true;}
            const auto previous=UInt64(cxplat::CompareExchange64(&_pauseRequest,0,0));
            if((previous>>1)==preview_control::kMaxSequence)
            {SetStatus("Pause request sequence exhausted; Reload Scene is required."_s);return true;}
            const Bool wanted=(previous&1)==0;
            const UInt64 request=(((previous>>1)+1)<<1)|(wanted?1ull:0ull);
            cxplat::Exchange64(&_pauseRequest,cxplat::Atomic64(request));
            cxplat::Exchange(&_pauseUiDirty,1);
            if(!wanted){_lastScenePoll=0;_notificationDirty=true;}
            PumpPause();SetTimer(20);return true;
        }
        if(PauseHeld() && (id==kClay || id==kValidate))
        {if(id==kClay)SetBool(kClay,_clay);SetStatus("Resume IPR before changing Clay or validating the scene."_s);return true;}
        if(id==kImage) {
            ZoomChoices();return true;
        }
        if(id==kChannelMode){Int32 item=0;GetInt32(kChannelMode,item);SelectChannel(ChannelOfMenu(item));return PresentationCommand(kChannel);}
        if(id==kBlackWhite){Bool value=false;GetBool(kBlackWhite,value);SetBlackWhite(value);return PresentationCommand(kChannel);}
        if(id==kToggleSidebar)return SetRightPanelVisible(!_wantedPanelVisible);
        if(id==kChipColor || id==kChipAov || id==kChipReferences || id==kChipRender) {
            const Int i=id==kChipColor?0:id==kChipAov?1:id==kChipReferences?2:3;
            const Bool shift=id==kChipColor?_chipColor.ShiftClick():id==kChipAov?_chipAov.ShiftClick():id==kChipReferences?_chipReferences.ShiftClick():_chipRender.ShiftClick();
            if(shift) {
                Int shown=0;for(Bool on:_chipOn)shown+=on?1:0;
                if(_chipOn[i] && shown==1)return true; // keep one section visible
                _chipOn[i]=!_chipOn[i];
            } else {
                for(Int n=0;n<4;++n)_chipOn[n]=n==i;
            }
            SyncChips();
            _panelLayoutPending=true; // layout is changed on the timer, never inside the click
            SetTimer(20);SpecialEventAdd(kCinecyclesPreviewEventId);return true;
        }
        if(id==kFit || id==kOriginal) {
                        _area.zoomMode=id==kFit?0:2;_area.zoom=1;_area.panX=_area.panY=0;ZoomChoices();_area.Redraw();return true;
        }
        if (id==kFeedback) return OpenFeedback();
        if(GeIsMainThreadAndNoDrawThread()) {
            if(id==kAddMaterial)return AddCyclexMaterial();
            if(id==kAddCamera || id==kAddArea || id==kAddSpot || id==kAddSun || id==kAddSunSky || id==kAddDome)return AddSceneObject(id);
            if(id==kAddObjectTag || id==kAddLightTag || id==kAddCameraTag)return AddTag(id);
            if(id==kAddSaveHere)return AddSaveHere();
            if(id==kCopyImage)return CopyImage();
            if(id==kSceneConverter){CallCommand(kCinecyclesConvertMaterialCommandId);return true;}
        }
        if(id==kDenoise && GeIsMainThreadAndNoDrawThread()) {
            auto* doc=GetActiveDocument();auto* settings=FindRenderSettings(doc);
            if(!settings){SetStatus("Select Cyclex in Render Settings to change denoising."_s);return true;}
            const Bool enabled=!_denoise;
            doc->StartUndo();doc->AddUndo(UNDOTYPE::CHANGE,settings);
            settings->GetDataInstanceRef().SetBool(SettingId(render::Denoise,true),enabled);settings->GetDataInstanceRef().SetInt32(kSettingsSchemaId,1);
            settings->SetDirty(DIRTYFLAGS::DATA);doc->EndUndo();EventAdd();_lastScenePoll=0;_denoise=enabled;ToolState(_denoiseButton,!_iprUseFinal,_denoise);return true;
        }
        if(id==kCorrections || id==kSavePreview || id==kChannel || id==kZoomMode || id==kZoom ||
           (id>=kDisplayEnabled && id<=kDocumentConfig) || (id>=kLoadImage && id<=kImageName) || id==kImageSplit || id==kSnapshot || id==kConfigSource)return PresentationCommand(id);
		if (id == kRender && !_startingForViewport && ViewportIprEnabled())
		{
			// Render in the window takes the IPR back from the viewport: viewport mode off, a running
			// session restarts at the window size.
			_headless = false;
			SetViewportIpr(nullptr);
			_area.Redraw();
			if (_pending)
			{
				if (!_capturing && !_reloadRequested && !_stopRequested)
				{
					RequestStop(StopReason::Reload);
					SetStatus("Cyclex IPR moved from the viewport to this window."_s);
				}
				return true;
			}
		}
		if (id == kRender || id == kReload)
		{
			if (_capturing || _reloadRequested || _stopRequested || (id == kRender && _pending))
				return true;
			if (cxplat::CompareExchange(&g_trace.enabled, 0, 0) == 0)
			{
				g_trace.lock.Lock();
				g_trace.written = 0;
				g_trace.lock.Unlock();
				g_captureErrors = String();
				g_captureErrorsPrinted = g_captureErrorCount = 0;
				cxplat::Exchange64(&g_trace.dropped, 0);
				cxplat::Exchange(&g_trace.enabled, 1);
			}
			if (_pending)
			{
				RequestStop(StopReason::Reload);
				SetStatus("Reload requested; waiting asynchronously for old worker to stop..."_s);
			}
			else
			{
				StartExplicit();
			}
		}
		if (id == kClay && !cxplat::CompareExchange(&_workerFault, 0, 0))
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
			SetBool(kClay,_clay);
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
        if(id>=kFreezeGeometry && id<=kFreezeMaterials && GeIsMainThreadAndNoDrawThread()){
          BaseDocument* doc=GetActiveDocument();
          BaseVideoPost* p=FindRenderSettings(doc);
          if(!doc || !p){SetStatus("Choose Cyclex in Render Settings to use Live Update."_s);return true;}
          const Int32 i=id-kFreezeGeometry,key=kLiveGeometryId+i;
          BaseContainer& bc=p->GetDataInstanceRef();
          const Int32 policy=bc.GetInt32(key,0);
          doc->StartUndo();doc->AddUndo(UNDOTYPE::CHANGE,p);
          if(policy==2)bc.SetInt32(key,_thawPolicy[i]);
          else{_thawPolicy[i]=policy;bc.SetInt32(key,2);}
          bc.SetInt32(kSettingsSchemaId,1);p->SetDirty(DIRTYFLAGS::DATA);doc->EndUndo();
          SyncFreezeButtons(p);_lastScenePoll=0;EventAdd();
          return true;
        }
        if(id==kDevice)GetInt32(kDevice,_deviceChoice);
        if((id==kScale||id==kSamples||id==kNoise||id==kLightTree||id==kIprUseFinal||id==kDevice||id==kInteractiveEdge||id==kInteractiveSamples||id==kInputResolution||id==kCameraMode)&&GeIsMainThreadAndNoDrawThread()){
          if(auto* p=FindRenderSettings(GetActiveDocument())){Int32 value=0;
            if(id==kSamples){GetInt32(kSamples,value);p->GetDataInstanceRef().SetInt32(CC_PREVIEW_SAMPLES,value);}
            if(id==kNoise){Float noise=.01;GetFloat(kNoise,noise);p->GetDataInstanceRef().SetFloat(SettingId(render::Noise,true),ClampValue(noise,Float(0),Float(1)));}
            if(id==kLightTree){Bool on=false;GetBool(kLightTree,on);p->GetDataInstanceRef().SetBool(SettingId(render::LightTree,true),on);}
            if(id==kIprUseFinal){_iprUseFinal=!_iprUseFinal;p->GetDataInstanceRef().SetBool(kIprUseFinalId,_iprUseFinal);Controls(_pending);}
            if(id==kDevice){GetInt32(kDevice,value);p->GetDataInstanceRef().SetInt32(CC_DEVICE,value);}
            if(id==kScale){GetInt32(kScale,value);p->GetDataInstanceRef().SetInt32(CC_PREVIEW_SCALE,100/Max(1,value));}
            if(id==kInteractiveEdge){GetInt32(kInteractiveEdge,value);p->GetDataInstanceRef().SetInt32(kInteractiveEdgeId,value);}
            if(id==kInteractiveSamples){GetInt32(kInteractiveSamples,value);p->GetDataInstanceRef().SetInt32(kInteractiveSamplesId,value);}
            if(id==kInputResolution){GetInt32(kInputResolution,value);p->GetDataInstanceRef().SetInt32(kInputResolutionId,value);}
            if(id==kCameraMode){GetInt32(kCameraMode,value);p->GetDataInstanceRef().SetInt32(kIprCameraId,value);}
            p->GetDataInstanceRef().SetInt32(kSettingsSchemaId,1);p->SetDirty(DIRTYFLAGS::DATA);
          }
        }
		if (id == kScale || id == kSamples || id == kNoise || id == kLightTree || id == kIprUseFinal || id == kDevice || id == kInteractiveEdge ||
				id == kInteractiveSamples || id == kInputResolution || id == kCameraMode)
			_lastScenePoll = 0; // Next allowed observer captures settings/camera, never calls Begin.

        if(id==kOpenRenderSettings){CallCommand(12161);return true;} // Edit Render Settings: shared profile
		if (id == kValidate && _pending && !_stopRequested && !_reloadRequested && !cxplat::CompareExchange(&_workerFault, 0, 0))
		{
			_capturing = true;
			Bytes reference;
			UInt64 generation = 0;
			String error;
			const Bool captured = CaptureIncrementalReference(_incremental, _clay, reference, generation, error);
			_capturing = false;
			if (captured &&
					_mailbox.RequestValidation(reference.GetFirst(), unsigned(reference.GetCount()), generation))
				SetStatus("Independent reference captured; validating native Cycles nodes..."_s);
			else
				SetStatus(
									error.IsPopulated() ? error : String("Validation capture was busy. Retry when idle."));
		}
		if (id == kStop)
		{
			RequestStop(StopReason::User);
			SetStatus(_pending ? "Stopping Cycles..."_s : "IPR stopped."_s);
			if (!_pending)
			{
				_stopRequested = false;
				Controls(false);
				if (!_finalFrameRunning) SetTimer(0);
				SaveTrace();
			}
		}
		return true;
	}
	Int32 Message(const BaseContainer& msg, BaseContainer& result) override
	{
		// The user dragged the splitter between the image and the inspector: remember the weights.
		if(msg.GetId()==BFM_WEIGHTS_CHANGED && msg.GetInt32(BFM_WEIGHTS_CHANGED)==kViewBody)GroupWeightsSave(kViewBody,_bodyWeights);
		return GeDialog::Message(msg,result);
	}
	Bool CoreMessage(Int32 id, const BaseContainer& message) override
 {
  if(id==kCinecyclesFeedbackEventId && GeIsMainThreadAndNoDrawThread())
  {
   FeedbackFlush();UpdateFeedbackButton();return true;
  }
  if(id==EVMSG_CHANGE && GeIsMainThreadAndNoDrawThread()) {
   if(!_pending)UpdateSaveHere(); // cheap: one video post list walk
   BindAttributes();
   // An edit in the native panel (or in Render Settings) changes the node: let the timer refresh the preview.
   auto* doc=GetActiveDocument();auto* settings=FindRenderSettings(doc);
   if(doc && !(presentation::Read(settings?settings->GetDataInstance():nullptr)==_viewOptions))SetTimer(20);
  }
		if (id == kCinecyclesPreviewEventId)
		{
			if (!_inTick && !_capturing && GeIsMainThreadAndNoDrawThread())
			{
				_inTick = true;
				finally { _inTick = false; };
                ApplyPendingPanelLayout();
				CheckDocumentIdentity();
				PumpWorkerFault();
				ConsumeAck();
				PumpPause();
				PumpPresentation();
				DrainCompletion();
			}
			return true;
		}
		// Native edit notifications remain hints, never capture/export here.
		if ((id == EVMSG_CHANGE || id == EVMSG_ASYNCEDITORMOVE) && CheckCoreMessage(message))
		{
			_notificationDirty = true;
            SetTimer(20); // Shared color settings may change while the worker is idle.
			Trace(id == EVMSG_CHANGE ? kTraceCoreChange : kTraceCoreMove);
			if (id == EVMSG_ASYNCEDITORMOVE)
				cxplat::Increment64(&_coreMoves);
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
			if (!cxplat::CompareExchange(&_finished, 0, 0))
				_result = (_stopRequested || _reloadRequested) ? client::Result::Cancelled : client::Result::TransportFailed;
			cxplat::Exchange(&_acceptCallbacks, 0);
			cxplat::Exchange(&_ackReady, 0);
			cxplat::Exchange64(&_pauseRequest,0);cxplat::Exchange64(&_pauseAck,0);
			cxplat::Exchange(&_pauseAvailable,0);cxplat::Exchange(&_pauseUiDirty,1);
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
				{
					// Same text as the status line, plus the transport result name, in Feedback.
					static const char* const kResultNames[] = {"Ok","Cancelled","LaunchFailed","TransportFailed","ProtocolFailed",
						"WorkerFailed","FrameFailed","Timeout","UnsupportedFeature"};
					const Int32 code = Int32(_result);
					FeedbackContext failure;
					if (BaseDocument *active = GetActiveDocument()) failure.document = active->GetDocumentName().GetString();
					failure.epoch = _life.epoch;
					Feedback(FeedbackLevel::Error, "transport.result"_s,
						String("result=") + String(code >= 0 && code < 9 ? kResultNames[code] : "unknown") + String(" (") + String::IntToString(code) +
						String(") frame received=") + String(_hasFrame ? "yes" : "no") + String(" display failed=") + String(_displayFailed ? "yes" : "no") +
						(_workerError[0] ? String(" worker: ") + String(_workerError) : String()), failure);
				}
				SetStatus(_workerError[0]
					? String("Cycles: ") + String(_workerError) + String(". Reload Scene to retry.")
					: String("Cycles preview failed (transport/result ") + String::IntToString(Int32(_result)) +
					  String("). Reload Scene to retry."));
			}
			else
			{
				SetStatus("Snapshot ready; automatic scene export is disabled."_s);
			}
		}
		GePrint(String("Cyclex timing ms: clone=") + String::IntToString(Int64(_cloneMs)) +
						String(" export=") + String::IntToString(Int64(_exportMs)) + String(" first-frame=") +
						String::IntToString(Int64(_firstFrameMs)) + String(" max-display-slice=") +
						String::IntToString(Int64(_maxDisplayMs)));
		_displayActive = false;
		ReleaseScene();
		_displayPixels.Reset();
		_displayFrame=nullptr;
		_pixels.Reset();
		_payload.Reset();
		cxplat::Exchange(&_frameReady, 0);
		Trace(kTraceCleanupDone, nullptr, 0, _revision, Int32(_stopReason));
		const Bool reload = _reloadRequested && GetActiveDocument() == _sessionDocument;
		_sessionDocument = nullptr;
		if (reload)
		{
			StartExplicit(); // Only a previously pressed Reload reaches this branch.
			return;
		}
		if (_stopReason == StopReason::DocumentChanged)
			SetStatus("Stopped: document changed. Press Start for the active document."_s);
		else if (_stopReason == StopReason::User || _stopReason == StopReason::Close)
			SetStatus("Cycles stopped."_s);
		_stopRequested = _reloadRequested = false;
		_stopSince = _lastStopReport = 0;
		ShowState();
		Controls(false);
		Trace(kTraceControlsReady);
		if (!_live)
		{
			if (!_finalFrameRunning) SetTimer(0);
			SaveTrace();
			if (_closing)
			{
				_closing = false;
				Close();
			}
		}
	}
	// Cinema status bar between the scene capture and the first frame (transfer, textures, kernels, BVH).
	void UpdateLoadStatus()
	{
		const Bool wait = _pending && !_hasFrame && !_stopRequested && !cxplat::CompareExchange(&_workerFault, 0, 0);
		if (wait && !_loadStatus)
			StatusSetText("Cyclex: Cycles is loading the scene. Stop in Cyclex IPR cancels it."_s);
		if (wait)
			StatusSetSpin();
		else if (_loadStatus)
			StatusClear();
		_loadStatus = wait;
	}
	Bool _loadStatus = false;
	void Timer(const BaseContainer&) override
	{
		if (_finalFrameRunning && !_finalFrame.IsRunning() && GeIsMainThreadAndNoDrawThread()) FinishFinalFrame();
		FeedbackFlush();
		UpdateFeedbackButton();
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
        ApplyPendingPanelLayout();
		cxplat::Increment64(&_timerTicks);
		CheckDocumentIdentity();BindAttributes();
		PumpWorkerFault();
		ConsumeAck();
		PumpPause();
		if(_pending || _live) UpdateReadout(); // clock and progress between frames
		if(_histogramPending)UpdateHistogram();
		if(auto* doc=GetActiveDocument()) {
            auto* settings=FindRenderSettings(doc);
            const auto options=presentation::Read(settings?settings->GetDataInstance():nullptr);
            if(doc!=_viewDocument || !(options==_viewOptions) || presentation::DocumentStamp(doc)!=_viewDocumentStamp)RefreshPresentation(doc);
        }
        UpdateLoadStatus();
        Observe(2); // Data/graphs in no-draw context; motion fallback for hidden viewports.
		PumpPresentation();
        DrainCompletion();
        if(!_pending && !_stopRequested && !_displayActive && !_histogramPending && !_prepare.HasPendingFrame()) {
            _prepare.StopAsync();if(_prepare.JoinIfFinished() && !_finalFrameRunning)SetTimer(0);
        }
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
        PreviewUiPhase("open.request");
		return _dialog.Open(DLG_TYPE::ASYNC, kCinecyclesStatusCommandId, -1, -1, 1280, 780);
	}
	Bool ExecuteSubID(BaseDocument *document, Int32 subid, GeDialog *parent) override
	{
		if (!_dialog.IsOpen() && !Execute(document, parent))
			return false;
		return _dialog.Automation(subid);
	}
	Bool RestoreLayout(void *secret) override
	{
        PreviewUiPhase("restore.request");
		return _dialog.RestoreLayout(kCinecyclesStatusCommandId, 0, secret);
	}
};
}
// Entry points used by preview.cpp; prototypes for -Wmissing-prototypes.
Bool RegisterPreview();
void ShutdownPreview();
Bool StopBackendForFinal();
Bool
RegisterPreview()
{
    // Menu and palette icon: res/icons/cyclex_ipr.png.
    AutoAlloc<BaseBitmap> icon;
    BaseBitmap* menuIcon=nullptr;
    if(icon && cinecycles::LoadCyclexIcon(icon,"cyclex_ipr"_s))menuIcon=icon;
    else FeedbackDeferred(FeedbackLevel::Error,"preview.icon"_s,"Cyclex IPR: menu icon cyclex_ipr.png is unavailable."_s);
	return RegisterCommandPlugin(kCinecyclesStatusCommandId,
															 "Cyclex IPR"_s,
															 0,
															 menuIcon,
															 "Open Cyclex IPR"_s,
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

namespace cinecycles_legacy {
// The editor probe services the IPR and draws its image from Draw of the editor views.
#include "viewport_ipr.inc"
namespace
{
void TraceEvaluation(Int32 kind, BaseDocument *document, Int32 priority, Int32 flags)
{
	if (cxplat::CompareExchange(&g_trace.enabled, 0, 0) == 0 || !document)
		return;
	const Bool main = GeIsMainThread();
	const Bool safe = GeIsMainThreadAndNoDrawThread();
	const Int32 buttons = main ? SdkButtons() : -1;
	UInt64 data = 0, cacheDirty = 0, cache = 0;
	if (main)
		if (BaseObject *object = document->GetActiveObject())
		{
			data = UInt64(object->GetDirty(DIRTYFLAGS::DATA));
			cacheDirty = UInt64(object->GetDirty(DIRTYFLAGS::CACHE));
			if (const BaseObject *built = object->GetCache())
				cache = UInt64(built->GetDirty(DIRTYFLAGS::DATA | DIRTYFLAGS::CACHE));
		}
	const Int32 detail = (main ? 1 : 0) | (safe ? 2 : 0) | (buttons > 0 ? 4 : 0) | (flags << 8);
	Trace(kind, nullptr, priority, data, detail, cacheDirty, cache, UInt64(document->GetHDirty(HDIRTYFLAGS::OBJECT)));
}
}
class PreviewEditorProbe final : public SceneHookData
{
public:
	static NodeData *Alloc() { return NewObjClear(PreviewEditorProbe); }
	// Diagnostic: one execution point right after the generators of the pipeline.
	Bool AddToExecution(BaseSceneHook *node, PriorityList *list) override
	{
		if (!list)
			return false;
		list->Add(node, EXECUTIONPRIORITY_GENERATOR + 1, EXECUTIONFLAGS::NONE);
		return true;
	}
	EXECUTIONRESULT Execute(BaseSceneHook *, BaseDocument *document, BaseThread *, Int32 priority, EXECUTIONFLAGS flags) override
	{
		TraceEvaluation(kTraceProbeExecute, document, priority, Int32(flags));
		// Live geometry while the mouse drags in the editor: the generators have run, the views
		// draw after this evaluation. Never for renders or other documents.
		if ((flags & EXECUTIONFLAGS::INMOVE) && !(flags & EXECUTIONFLAGS::RENDER) && GeIsMainThread() &&
				g_dialog && document && document == GetActiveDocument())
			g_dialog->ServiceDuringMove();
		return EXECUTIONRESULT::OK;
	}
	Bool Draw(BaseSceneHook *node,BaseDocument *document,BaseDraw *view,BaseDrawHelp *helper,BaseThread *thread,SCENEHOOKDRAW flags) override
	{
		const Bool main = GeIsMainThread();
		const Int32 selected = !main ? -1 : (document && view && view == document->GetRenderBaseDraw() ? 1 : 0);
		if (main && g_dialog)
			g_dialog->TraceViewport(document, view, selected);
		else
			Trace(kTraceViewDraw, view, selected);
		const Bool result = SceneHookData::Draw(node, document, view, helper, thread, flags);
		if (flags & SCENEHOOKDRAW::DRAW_PASS)
			TraceEvaluation(kTraceProbeDraw, document, -1, Int32(flags));
		DrawViewportIpr(document, view, flags);
		return result;
	}
};
Bool RegisterEditorProbe();
Bool RegisterEditorProbe()
{
	return RegisterSceneHookPlugin(kCinecyclesEditorProbeId,"Cyclex Editor Probe"_s,PLUGINFLAG_HIDE,PreviewEditorProbe::Alloc,EXECUTIONPRIORITY_GENERATOR,1);
}
 Bool StopBackendForFinal() { return !g_dialog || g_dialog->StopForFinal(); }
}
