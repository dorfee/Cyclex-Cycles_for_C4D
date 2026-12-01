// SPDX-License-Identifier: GPL-3.0-or-later
// Cyclex IPR: window, backend and viewport mode (preview_legacy.inc, viewport_ipr.inc).
#include "../../core/worker_client.h"
#include "maxon/utilities/undef_win_macros.h"
#include "preview_routes.h"
#if !defined(_WIN32)
#include "../../core/platform/win32_compat.h"
#endif
#include "preview_legacy.inc"
namespace cinecycles {
// Entry points called from main.cpp and other routes; prototypes for -Wmissing-prototypes.
Bool RegisterPreview();
Bool RegisterEditorProbe();
void ShutdownPreview();
Bool RegisterPreview() {
 if(!cinecycles_legacy::RegisterPreview())return false;
#if defined(_WIN32)
 // Optional prototype: its failure must not remove the renderer.
 if(!cinecycles_legacy::RegisterViewportIpr())GePrint("Cyclex: IPR (Viewport) is unavailable."_s);
#endif
 return true;
}
Bool RegisterEditorProbe() {
#if defined(_WIN32)
 return cinecycles_legacy::RegisterEditorProbe();
#else
 return true; // macOS: camera and scene are observed by the window timer, as before.
#endif
}
void ShutdownPreview() {
 cinecycles_legacy::ShutdownViewportIpr();cinecycles_legacy::ShutdownPreview();
}
void PreviewUiPhase(const char* phase, cinema::Int32 control) {
 if (!GeIsMainThreadAndNoDrawThread()) return;
 static Int32 phaseCount = 0;
 if (phaseCount >= 256) return;
 ++phaseCount;
 FeedbackContext context;
 context.path = "Cyclex IPR"_s;
 context.parameter = control;
 Feedback(FeedbackLevel::Info, "preview.ui.phase"_s,
  String("build=" CINECYCLES_BUILD_ID " | ") + String(phase), context);
}
Bool StopPreviewForFinal() { return cinecycles_legacy::StopBackendForFinal(); }
Bool PreviewIsStoppedForFinal() { return StopPreviewForFinal(); }
}
