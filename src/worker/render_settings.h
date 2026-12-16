// SPDX-License-Identifier: GPL-3.0-or-later
// Adapter to the pinned public Cycles APIs; Blender sync/session and CCSycles
// Integrator/Film supply the same settings. No new integrator or scheduler.
#pragma once
#include <algorithm>
#include "shared/render_settings.h"
#include "shared/scene_delta_model.h"
#include "scene/integrator.h"
#include "scene/light.h"
#include "scene/film.h"
#include "scene/background.h"
#include "scene/scene.h"
#include "scene/camera.h"
#include "session/session.h"
#include "device/denoise.h"
namespace cinecycles::worker {
// Same split as Blender: the OptiX denoiser with the OptiX backend (Windows),
// OpenImageDenoise on macOS CPU/Metal (Cycles picks OIDN's Metal or CPU device).
#if defined(__APPLE__)
inline constexpr ccl::DenoiserType Denoiser(){return ccl::DENOISER_OPENIMAGEDENOISE;}
inline constexpr const char kDenoiserMissing[]="Selected device cannot run the requested OpenImageDenoise denoiser; no fallback";
#else
inline constexpr ccl::DenoiserType Denoiser(){return ccl::DENOISER_OPTIX;}
inline constexpr const char kDenoiserMissing[]="Selected device cannot run the requested OptiX denoiser; no fallback";
#endif
inline render::Settings RenderSettings(const delta::Model* m,int samples){
 render::Settings s;s.values[render::Samples]=float(samples);
 if(m)if(const auto* b=m->Get(delta::Settings,1,render::kSettingsField))
  if(!render::Decode(b->data(),unsigned(b->size()),s))throw std::runtime_error("Invalid render settings");
 s.values[render::Samples]=float(samples);return s;
}
inline render::Job RenderJob(const delta::Model* m,int w,int h){
 render::Job j;j.fullWidth=j.width=unsigned(w);j.fullHeight=j.height=unsigned(h);
 if(m)if(const auto* b=m->Get(delta::Settings,1,render::kJobField))
  if(!render::Decode(b->data(),unsigned(b->size()),j))throw std::runtime_error("Invalid render job");
 // Interactive IPR frames are scaled down by the mailbox: scale the region window with them.
 if(j.route==render::Ipr&&w>0&&h>0&&unsigned(w)<=j.width&&unsigned(h)<=j.height){
  const auto scale=[](unsigned v,unsigned n,unsigned d){return unsigned((delta::U64(v)*n+d/2)/d);};
  const unsigned fw=scale(j.fullWidth,unsigned(w),j.width),fh=scale(j.fullHeight,unsigned(h),j.height);
  j.x=std::min(scale(j.x,unsigned(w),j.width),fw-unsigned(w));j.y=std::min(scale(j.y,unsigned(h),j.height),fh-unsigned(h));
  j.fullWidth=fw;j.fullHeight=fh;j.width=unsigned(w);j.height=unsigned(h);
 }
 if(j.width!=unsigned(w)||j.height!=unsigned(h))throw std::runtime_error("Render window differs from transport extent");
 return j;
}
inline void SessionSettings(const render::Settings& s,ccl::SessionParams& p,ccl::SceneParams& q,bool final){
 using namespace render;
 if(s.i(Threads))p.threads=s.i(Threads);
 p.time_limit=final?s.f(TimeLimit):0;p.use_auto_tile=final&&s.b(AutoTile);p.tile_size=s.i(TileSize);
 p.use_sample_subset=s.b(Subset);p.sample_subset_offset=s.i(SubsetOffset);p.sample_subset_length=s.i(SubsetLength);
 q.texture_resolution=1.0f/s.f(TextureResolution);q.texture_limit=s.i(TextureLimit);
 q.use_texture_cache=s.b(TextureCache);q.auto_texture_cache=false;
 q.use_bvh_spatial_split=s.b(SpatialSplit);q.use_bvh_compact_structure=s.b(CompactBvh);q.use_bvh_unaligned_nodes=s.b(UnalignedBvh);q.hair_subdivisions=s.i(CurveSubdivisions);
}
// Motion blur (Final only; the IPR captures one time sample). Motion vectors without blur use
// samples at frame -1, 0, +1, i.e. a 2-frame shutter, as Blender does for the Vector pass.
inline void MotionSettings(const render::Settings& s,ccl::Scene& scene,bool final,bool vectorPass){
 using namespace render;
 const bool blur=final&&s.b(MotionBlur);
 scene.integrator->set_motion_blur(blur);
 auto* c=scene.camera;
 c->set_shuttertime(blur||!vectorPass?s.f(ShutterTime):2.0f);
 c->set_motion_position(blur?ccl::MotionPosition(s.i(MotionPosition)):ccl::MOTION_POSITION_CENTER);
 c->set_rolling_shutter_type(blur&&s.i(RollingShutter)?ccl::Camera::ROLLING_SHUTTER_TOP:ccl::Camera::ROLLING_SHUTTER_NONE);
 c->set_rolling_shutter_duration(s.f(RollingDuration));
}
inline void IntegratorSettings(const render::Settings& s,ccl::Scene& scene){
 using namespace render;auto* i=scene.integrator;
 i->set_min_bounce(std::min(s.i(MinBounce),s.i(MaxBounce)));i->set_max_bounce(s.i(MaxBounce));
 i->set_max_diffuse_bounce(s.i(DiffuseBounce));i->set_max_glossy_bounce(s.i(GlossyBounce));i->set_max_transmission_bounce(s.i(TransmissionBounce));
 i->set_transparent_min_bounce(std::min(s.i(TransparentMin),s.i(TransparentBounce)));i->set_transparent_max_bounce(s.i(TransparentBounce));
 i->set_max_volume_bounce(s.i(VolumeBounce));i->set_volume_step_rate(s.f(VolumeStepRate));i->set_volume_max_steps(s.i(VolumeMaxSteps));i->set_volume_ray_marching(s.b(VolumeBiased));
 i->set_sample_clamp_direct(s.f(ClampDirect));i->set_sample_clamp_indirect(s.f(ClampIndirect));i->set_filter_glossy(s.f(FilterGlossy));
 i->set_caustics_reflective(s.b(ReflectCaustics));i->set_caustics_refractive(s.b(RefractCaustics));
 i->set_seed(s.i(Seed));i->set_sampling_pattern(ccl::SamplingPattern(s.i(Pattern)));i->set_scrambling_distance(s.f(Scrambling));
 i->set_aa_samples(s.i(Samples));i->set_use_sample_subset(s.b(Subset));i->set_sample_subset_offset(s.i(SubsetOffset));i->set_sample_subset_length(s.i(SubsetLength));
 i->set_use_adaptive_sampling(s.b(Adaptive));i->set_adaptive_min_samples(s.i(MinSamples));i->set_adaptive_threshold(s.f(Noise));
 // Cycles keeps the light-tree choice in the light manager: a toggle on a reused scene must tag it,
 // otherwise the kernel keeps the previous sampling (warm final worker, live IPR toggle).
 if(i->get_use_light_tree()!=s.b(LightTree)){i->set_use_light_tree(s.b(LightTree));scene.light_manager->tag_update(&scene,ccl::LightManager::UPDATE_ALL);}
 i->set_light_sampling_threshold(s.f(LightThreshold));
 i->set_use_direct_light(s.b(Direct));i->set_use_indirect_light(s.b(Indirect));i->set_use_diffuse(s.b(Diffuse));i->set_use_glossy(s.b(Glossy));i->set_use_transmission(s.b(Transmission));i->set_use_emission(s.b(Emission));
 i->set_ao_bounces(s.i(AoBounces));i->set_ao_factor(s.f(AoFactor));i->set_ao_distance(s.f(AoDistance));i->set_ao_additive_factor(s.f(AoAdditive));
 i->set_use_denoise(s.b(Denoise));i->set_denoiser_type(Denoiser());i->set_denoise_start_sample(s.i(DenoiseStart));
 i->set_denoiser_passes(s.i(DenoiseInputs)==0?ccl::DENOISER_PASS_NONE:s.i(DenoiseInputs)==1?ccl::DENOISER_PASS_ALBEDO:ccl::DENOISER_PASS_ALBEDO|ccl::DENOISER_PASS_NORMAL);
 i->tag_update(&scene,ccl::Integrator::UPDATE_NONE);
 scene.film->set_exposure(s.f(Exposure));scene.film->set_filter_type(ccl::FilterType(s.i(Filter)));scene.film->set_filter_width(s.f(FilterWidth));
 scene.background->set_transparent(s.b(Transparent));scene.background->set_transparent_glass(s.b(TransparentGlass));scene.background->set_transparent_roughness_threshold(s.f(TransparentRoughness));
}
// G3b: subdivision dices against the render camera (Blender's default Dicing Camera). Only
// differing sockets are copied, so an unchanged camera leaves the dicing camera untouched;
// meshes are re-diced only when their geometry is rebuilt, as in Blender.
inline void SubdivisionCamera(const render::Settings& s,ccl::Scene& scene){
 auto* c=scene.camera;c->set_offscreen_dicing_scale(s.f(render::OffscreenDicing));
 auto* d=scene.dicing_camera;if(!d)return;
 for(const ccl::SocketType& socket:c->type->inputs)if(!d->equals_value(*c,socket))d->set_value(socket,*c,socket);
}
} // namespace cinecycles::worker
