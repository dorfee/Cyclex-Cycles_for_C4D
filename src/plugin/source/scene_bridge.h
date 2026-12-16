// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "c4d_videopostdata.h"
#include "maxon/basearray.h"
#include "../../shared/render_settings.h"

namespace cinecycles
{
using Bytes = maxon::BaseArray<cinema::UChar>;
// Live geometry during mouse drags. While the user drags a handle, a polygon or a copy, Cinema
// evaluates the document on the main thread (EXECUTIONFLAGS::INMOVE) and draws the views only after
// that evaluation; GeIsMainThreadAndNoDrawThread() is false there although the caches are complete.
// The editor probe sets this flag for one scene poll at that point (after the generators), so the
// capture may read geometry without the StopDrawViewsThread barrier. Measured on macOS 2026-12-15.
inline cinema::Bool& MoveEvaluationFlag() { static cinema::Bool active = false; return active; }
// Context in which scene/geometry capture may run: the usual main thread outside Draw, or the
// move evaluation above.
inline cinema::Bool CaptureContext()
{
	return cinema::GeIsMainThreadAndNoDrawThread() || (cinema::GeIsMainThread() && MoveEvaluationFlag());
}
struct PreviewSceneCache;
// Main-thread observation only. Reuses the exporter's explicit camera-mode
// selection and wire conversion. No scene evaluation, geometry or graph capture.
// Complete explicit wire state: matrix/FOV/projection, viewplane+pixel aspect+fit, DOF, lens/f-number.
inline constexpr cinema::Int32 kPreviewCameraBytes=148; // +40: Camera field 8 lens (projection extras, clipping)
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
// extraSpec: Light Group / Puzzle Matte planes of the local final frame (null or empty = none).
cinema::Bool CaptureFinalScene(cinema::BaseDocument*,const render::Settings&,const render::Job&,Bytes&,cinema::String&,cinema::OcioConverter*,void*&,cinema::Bool&,const extra::Spec* extraSpec=nullptr,cinema::Bool allowStaged=false);
// Next part of a staged final scene (CaptureFinalScene with allowStaged); false when no part is left.
cinema::Bool NextFinalSceneChunk(void* capture,const cinema::UChar** data,unsigned* size);
void FreeFinalSceneCapture(void*);
// N9 material preview. Job thread; takes ownership of the material clone. Renders
// res/preview/Shaderball.c4d with it into scene-linear RGBA (associated alpha).
// N11: one persistent preview worker for all shader balls. Tasks are rendered one after
// another as full LoadScene revisions; OptiX/process stay warm until 30 s idle.
struct MaterialBallTask
{
	virtual ~MaterialBallTask() = default;
	// Main thread: returns a clone owned by the session (nullptr = material gone).
	virtual cinema::BaseMaterial* CloneMaterial() = 0;
	// Main thread: document that owns the material (nullptr = material or document gone).
	virtual const cinema::BaseDocument* Document() { return nullptr; }
	maxon::AtomicBool otherDocument; // set by the session on the main thread: not the active scene, waits
	// Session thread, after rgba/ok are final and before done is set (cache, refresh).
	virtual void Completed() {}
	maxon::AtomicBool cancelled, done;
	cinema::Bool ok = false;
	cinema::Int32 width = 0, height = 0;
	cinema::Bool heavy = false;     // last render of this material was slow (learned, no graph walk)
	cinema::Bool inHeavyLane = false; // session bookkeeping
	cinema::Float64 renderMs = 0;   // measured by the session: capture + render
	cinema::Bool urgent = false;    // interactive request (Node Editor): front of the queue
	cinema::Int32 retries = 0;      // session bookkeeping: re-queued after a worker error
	maxon::BaseArray<cinema::Float32> rgba; // top-down RGBA, scene linear
};
maxon::Result<void> SubmitMaterialBall(const maxon::StrongRef<MaterialBallTask>& task);
void ShutdownMaterialBallSession();
// Soft yield owned by the preview providers: false while CPU-ball requests are still
// arriving (150 ms quiet), so the instant round stays ahead of Cycles. Never blocks.
cinema::Bool MaterialBallsMayRender();
// Main thread, shader ball capture only: owner document folder for the clone's relative images
// (empty Filename clears it).
void SetBallImageDirectory(const cinema::Filename& directory);
cinema::Bool RenderMaterialBall(cinema::BaseMaterial* material,cinema::Int32 width,cinema::Int32 height,
	cinema::Bool (*cancelled)(void*),void* owner,maxon::BaseArray<cinema::Float32>& rgba,cinema::String& error,
	cinema::Int32 maxSamples=0); // 0: 32/64 by size; >0: quick pass cap
cinema::RENDERRESULT
RenderWithWorker(cinema::BaseVideoPost *node, cinema::VideoPostStruct *vps, const cinema::Int32* aovLayers);
}
