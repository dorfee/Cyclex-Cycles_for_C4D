// SPDX-License-Identifier: GPL-3.0-or-later
// Stable IPR and experimental RenderView are deliberately separate backends.
// "Cyclex IPR" (preview_legacy.inc, namespace cinecycles_legacy) is, since 2026-11-10, a copy of the
// RenderView code used as a trial bed for the native Attribute Manager panel (tabs + DescriptionCustomGui).
// The former IPR source is kept in git history (installed local-20261102-171814-090 lineage).
#include "../../core/worker_client.h"
#include "maxon/utilities/undef_win_macros.h"
#include "preview_routes.h"
#if defined(_WIN32)
#include "preview_legacy.inc"
#else
#include "../../core/platform/win32_compat.h"
#endif
#include "preview_test.inc"
namespace cinecycles {
// Entry points called from main.cpp and other routes; prototypes for -Wmissing-prototypes.
Bool RegisterPreview();
Bool RegisterEditorProbe();
void ShutdownPreview();
#if defined(_WIN32)
Bool RegisterPreview() {
 if(!cinecycles_legacy::RegisterPreview() || !cinecycles_test::RegisterPreview())return false;
 // Optional prototype: its failure must not remove the renderer.
 if(!cinecycles_legacy::RegisterViewportIpr())GePrint("Cyclex: IPR (Viewport) is unavailable."_s);
 return true;
}
Bool RegisterEditorProbe() { return cinecycles_legacy::RegisterEditorProbe(); }
void ShutdownPreview() {
 cinecycles_legacy::ShutdownViewportIpr();cinecycles_legacy::ShutdownPreview();cinecycles_test::ShutdownPreview();
}
#else
// macOS ships Cycles IPR (test); legacy Cyclex IPR is not built (B2 decision).
Bool RegisterPreview() { return cinecycles_test::RegisterPreview(); }
Bool RegisterEditorProbe() { return true; }
void ShutdownPreview() { cinecycles_test::ShutdownPreview(); }
#endif
void PreviewUiPhase(PreviewRoute route, const char* phase, cinema::Int32 control) {
 if (!GeIsMainThreadAndNoDrawThread()) return;
 static Int32 phaseCount[2] = {};
 const Int32 slot = route == PreviewRoute::Legacy ? 0 : 1;
 if (phaseCount[slot] >= 256) return;
 ++phaseCount[slot];
 FeedbackContext context;
 context.path = route == PreviewRoute::Legacy ? "Cyclex IPR"_s : "Cycles IPR (test)"_s;
 context.parameter = control;
 Feedback(FeedbackLevel::Info, "preview.ui.phase"_s,
  String("build=" CINECYCLES_BUILD_ID " | ") + String(phase), context);
}
Bool OtherPreviewActive(PreviewRoute route) {
#if defined(_WIN32)
 return route==PreviewRoute::Legacy?cinecycles_test::BackendBusy():cinecycles_legacy::BackendBusy();
#else
 return route==PreviewRoute::Legacy?cinecycles_test::BackendBusy():false;
#endif
}
void TraceRenderViewTestViewport(cinema::BaseDocument* doc,cinema::BaseDraw* view,cinema::Int32 selected,cinema::Bool main) {
 cinecycles_test::TraceBackendViewport(doc,view,selected,main);
}
Bool StopPreviewForFinal() {
#if defined(_WIN32)
 const Bool legacy=cinecycles_legacy::StopBackendForFinal();
#else
 const Bool legacy=true;
#endif
 const Bool test=cinecycles_test::StopBackendForFinal();return legacy && test;
}
Bool PreviewIsStoppedForFinal() { return StopPreviewForFinal(); }
}
