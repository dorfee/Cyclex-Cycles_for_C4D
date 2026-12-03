// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../../core/delta_mailbox.h"
#include "maxon/utilities/undef_win_macros.h"
#include "c4d.h"
#include "c4d_shader.h"
#include "scene_bridge.h"

namespace cinecycles
{
struct IncrementalScene;
struct IncrementalStats
{
	cinema::UInt64 checked = 0, geometry = 0, sweepMs = 0, polls = 0;
	cinema::UInt64 motionPolls = 0, readBarriers = 0, materialCaptures = 0;
	cinema::UInt64 cacheRebuilds = 0, retiredSurfaces = 0, topologyChanges = 0, pendingGeometry = 0, instancedSurfaces = 0;
	cinema::UInt64 skippedHidden = 0, skippedHiddenBytes = 0; // Final only: hidden meshes not exported (bytes = rough estimate).
	cinema::UInt64 skippedGeometry = 0; // Geometry() calls avoided because the mesh input hash was unchanged.
	cinema::UInt64 placeholderMaterials = 0, deferredMaterials = 0, pendingImages = 0;
	cinema::UInt64 deferredDynamic = 0; // Polls that ran out of time budget before visiting every animated/simulated root.
};
IncrementalScene *
CreateIncrementalScene(cinema::BaseDocument *source,
											 delta::Mailbox& mailbox,
											 cinema::Int32 width,
											 cinema::Int32 height,
											 cinema::Bool finalCamera,
											 cinema::Bool clay,
											 cinema::OcioConverter *converter,
											 cinema::String& error,
											 cinema::UInt64 iprPasses = 0, // IPR AOV mask, fixed for the session (render::kIprPassesField)
											 const extra::Spec* extraSpec = nullptr, // Light Group / Puzzle Matte planes (extra::kField)
											 const cinema::UChar* iprWindow = nullptr); // IPR region: encoded render::Job (kJobField), fixed for the session
void
FreeIncrementalScene(IncrementalScene *& scene);
cinema::Bool
PollIncrementalScene(IncrementalScene *scene,
										 cinema::BaseDocument *document,
										 cinema::Int32 width,
										 cinema::Int32 height,
										 cinema::Bool finalCamera,
										 cinema::String& error, cinema::Bool motionOnly = false);
cinema::Bool
SetIncrementalClay(IncrementalScene *scene, cinema::Bool clay, cinema::String& error);
// Render controls remain live even when scene edit monitoring is disabled.
cinema::Bool
PollIncrementalRenderSettings(IncrementalScene *scene, cinema::String& error);
cinema::Bool
PollIncrementalImageResources(IncrementalScene *scene, cinema::String& error);
// Main-thread console drain; no I/O is performed by the Draw observer.
cinema::String
TakeIncrementalMaterialDiagnostics(IncrementalScene *scene);
cinema::String
IncrementalCameraLabel(const IncrementalScene *scene);
IncrementalStats
GetIncrementalStats(const IncrementalScene *scene);
// Period of the recovery audit (read barrier + structure/data re-check); 500 ms while editing, longer when idle.
void
SetIncrementalAuditInterval(IncrementalScene *scene, cinema::UInt32 milliseconds);
// Live update policy per category, read from the Render Settings node: 0 Live, 1 On Release (deferred while the
// mouse is held), 2 Manual (frozen until Reload). Selected objects, camera and lights are never deferred; the
// initial/full capture ignores the policy.
void
SetIncrementalLivePolicy(IncrementalScene *scene, cinema::Int32 geometry, cinema::Int32 instances, cinema::Int32 materials, cinema::Bool interacting);
}

namespace cinecycles
{
cinema::Bool
CaptureIncrementalReference(IncrementalScene *, cinema::Bool, Bytes&, cinema::UInt64&, cinema::String&);
}
