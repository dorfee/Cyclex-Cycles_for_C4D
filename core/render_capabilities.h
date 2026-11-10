// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../shared/render_settings.h"
#include "../shared/scene_limits.h"
namespace cinecycles::capability {
enum class Status {NotImplemented,ImplementedUnverified,Verified};
enum class Feature {Combined,NativeOutputSave,Animation,DistributedFrame,Region,Stereo,UserMultiPass,FrameTimeLimit,InternalDenoise,SyncScript,CommandLine,RenderQueue};
constexpr Status State(Feature f,render::Route route){
 if(f==Feature::Stereo||f==Feature::SyncScript||f==Feature::CommandLine||f==Feature::RenderQueue)return Status::NotImplemented;
 // Cinema Multi-Pass receives Cyclex AOV layers (Post Effect buffers) on the local Picture Viewer route only.
 if(f==Feature::UserMultiPass&&route!=render::PictureViewer)return Status::NotImplemented;
 if(f==Feature::DistributedFrame&&route!=render::TeamSingleFrame)return Status::NotImplemented;
 if(f==Feature::FrameTimeLimit&&route==render::TeamSingleFrame)return Status::NotImplemented;
 return Status::ImplementedUnverified; // No host acceptance has been run for the new routes.
}
enum class Issue {None,Stereo,MultiPass,Subframes,MainThread,DistributedTimeLimit,DistributedDenoiseSize};
struct Request {render::Route route=render::PictureViewer;bool stereo=false,multipass=false,subframes=false,synchronous=false,denoise=false;float timeLimit=0;delta::U64 pixels=0;};
constexpr Issue Validate(const Request& r){
 if(r.stereo)return Issue::Stereo;if(r.multipass&&r.route!=render::PictureViewer)return Issue::MultiPass;if(r.subframes)return Issue::Subframes;if(r.synchronous)return Issue::MainThread;
 if(r.route==render::TeamSingleFrame){if(r.timeLimit>0)return Issue::DistributedTimeLimit;if(r.denoise&&r.pixels>(scene_limits::kMaxSnapshotBytes-48)/40)return Issue::DistributedDenoiseSize;}
 return Issue::None;
}
inline const char* Explain(Issue issue){switch(issue){
 case Issue::Stereo:return "[X] Stereo is not implemented for this route. No mono substitution was made.";
 case Issue::MultiPass:return "[X] Cinema Multi-Pass with Cyclex AOV layers is implemented for local Picture Viewer renders only, not for Team Render. Disable Multi-Pass explicitly for this route.";
 case Issue::Subframes:return "[X] Motion subframes / field rendering are not implemented.";
 case Issue::MainThread:return "Synchronous main-thread rendering is not supported. Use native Picture Viewer or Team Render; no main-thread wait was entered.";
 case Issue::DistributedTimeLimit:return "[X] A frame-wide time budget is not implemented for distributed single-frame rendering. Explicitly set Final Time Limit to 0 for this mode. Other render modes remain available.";
 case Issue::DistributedDenoiseSize:return "Distributed denoise exceeds the bounded assembled-image transport. Reduce output size or explicitly disable denoising for this job.";
 default:return "";
}}
}
