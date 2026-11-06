// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "c4d_videopostdata.h"
#include "maxon/basearray.h"
#include "../../shared/render_settings.h"

namespace cinecycles
{
using Bytes = maxon::BaseArray<cinema::UChar>;
struct PreviewSceneCache;
// Main-thread observation only. Reuses the exporter's explicit camera-mode
// selection and wire conversion. No scene evaluation, geometry or graph capture.
// Complete explicit wire state: matrix/FOV/projection, viewplane+pixel aspect+fit, DOF, lens/f-number.
inline constexpr cinema::Int32 kPreviewCameraBytes=108;
cinema::Bool
ReadPreviewCameraState(cinema::BaseDocument *document,
											cinema::Int32 width, cinema::Int32 height,
											cinema::UChar (&values)[kPreviewCameraBytes], cinema::UInt64& identity, cinema::Bool useStageCamera = false,
											cinema::String *error = nullptr, cinema::String *label = nullptr,
											cinema::BaseDraw **sourceView = nullptr, cinema::String *warning = nullptr);
PreviewSceneCache *
CreatePreviewSceneCache(cinema::BaseDocument *source, cinema::BaseDocument *clone);
void
FreePreviewSceneCache(PreviewSceneCache *& cache);
// False means full capture is required. Never evaluates the live document hierarchy.
cinema::Bool
RefreshPreviewSnapshot(PreviewSceneCache *cache,
											 cinema::BaseDocument *source,
											 cinema::Int32 width,
											 cinema::Int32 height,
											 cinema::Bool clay,
											 Bytes& output);
struct ExportOptions
{
	cinema::Bool clay = false;
	// Offline rendering retains Stage priority; IPR opts into Render View by default.
	cinema::Bool useStageCamera = true;
	PreviewSceneCache *cache = nullptr;
};
cinema::Bool
ExportSnapshot(cinema::BaseDocument *document,
							 cinema::BaseThread *thread,
							 cinema::Int32 width,
							 cinema::Int32 height,
							 Bytes& output,
							 cinema::String& error,
							 const ExportOptions& options = ExportOptions{});
cinema::Bool CaptureFinalScene(cinema::BaseDocument*,const render::Settings&,const render::Job&,Bytes&,cinema::String&,cinema::OcioConverter*,void*&,cinema::Bool&);
void FreeFinalSceneCapture(void*);
// N9 material preview. Job thread; takes ownership of the material clone. Renders
// res/preview/Shaderball.c4d with it into scene-linear RGBA (associated alpha).
cinema::Bool RenderMaterialBall(cinema::BaseMaterial* material,cinema::Int32 width,cinema::Int32 height,
	cinema::Bool (*cancelled)(void*),void* owner,maxon::BaseArray<cinema::Float32>& rgba,cinema::String& error);
cinema::RENDERRESULT
RenderWithWorker(cinema::BaseVideoPost *node, cinema::VideoPostStruct *vps);
}
