// SPDX-License-Identifier: GPL-3.0-or-later
// Stable IPR and experimental RenderView are deliberately separate backends.
// Legacy code is restored from installed local-20261102-171814-090's source.
#include "../../core/worker_client.h"
#include "maxon/utilities/undef_win_macros.h"
#include "preview_routes.h"
#include "preview_legacy.inc"
#include "preview_test.inc"
namespace cinecycles {
Bool RegisterPreview() {
 return cinecycles_legacy::RegisterPreview() && cinecycles_test::RegisterPreview();
}
Bool RegisterEditorProbe() { return cinecycles_legacy::RegisterEditorProbe(); }
void ShutdownPreview() {
 cinecycles_legacy::ShutdownPreview();cinecycles_test::ShutdownPreview();
}
void PreviewUiPhase(PreviewRoute route, const char* phase, cinema::Int32 control) {
 if (!GeIsMainThreadAndNoDrawThread()) return;
 static Int32 phaseCount[2] = {};
 const Int32 slot = route == PreviewRoute::Legacy ? 0 : 1;
 if (phaseCount[slot] >= 256) return;
 ++phaseCount[slot];
 FeedbackContext context;
 context.path = route == PreviewRoute::Legacy ? "Cyclex IPR"_s : "Cyclex RenderView (Test)"_s;
 context.parameter = control;
 Feedback(FeedbackLevel::Info, "preview.ui.phase"_s,
  String("build=" CINECYCLES_BUILD_ID " | ") + String(phase), context);
}
Bool OtherPreviewActive(PreviewRoute route) {
 return route==PreviewRoute::Legacy?cinecycles_test::BackendBusy():cinecycles_legacy::BackendBusy();
}
void TraceRenderViewTestViewport(cinema::BaseDocument* doc,cinema::BaseDraw* view,cinema::Int32 selected,cinema::Bool main) {
 cinecycles_test::TraceBackendViewport(doc,view,selected,main);
}
Bool StopPreviewForFinal() {
 const Bool legacy=cinecycles_legacy::StopBackendForFinal();
 const Bool test=cinecycles_test::StopBackendForFinal();return legacy && test;
}
Bool PreviewIsStoppedForFinal() { return StopPreviewForFinal(); }
}
