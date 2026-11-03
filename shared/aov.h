// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Catalog of pinned Cycles a456b761... scene/pass.cpp. IDs are our UI IDs, not
// serialized Cycles enum ordinals. Availability requires export AND transport.
namespace cinecycles::aov {
struct Definition { const char* name; unsigned channels; const char* requirement; };
inline constexpr Definition catalog[]={
 {"depth",1,"pass transport"},{"position",3,"pass transport"},{"normal",3,"pass transport"},
 {"roughness",1,"pass transport"},{"uv",3,"pass transport / authored UV"},
 {"diffuse_color",3,"pass transport"},{"diffuse_direct",3,"pass transport"},{"diffuse_indirect",3,"pass transport"},
 {"glossy_color",3,"pass transport"},{"glossy_direct",3,"pass transport"},{"glossy_indirect",3,"pass transport"},
 {"transmission_color",3,"pass transport"},{"transmission_direct",3,"pass transport"},{"transmission_indirect",3,"pass transport"},
 {"emission",3,"pass transport"},{"background",3,"pass transport"},{"ao",3,"pass transport"},
 {"sample_count",1,"pass transport"},{"object_id",1,"pass transport / object IDs"},
 {"material_id",1,"material ID export / pass transport"},{"motion",4,"motion export / pass transport"},
 {"cryptomatte",4,"hash manifests / crypto export / pass transport"},
 {"aov_color",4,"named shader AOV export / pass transport"},{"aov_value",1,"named shader AOV export / pass transport"},
 {"light_groups",3,"light group export / pass transport"},
 {"volume_direct",3,"volume export / pass transport"},{"volume_indirect",3,"volume export / pass transport"},
 {"denoising_albedo",3,"explicit opt-in / pass transport"},{"denoising_normal",3,"explicit opt-in / pass transport"},
 {"combined",4,"Beauty / separate pass export not connected"},
 {"diffuse",3,"derived pass / transport"},{"glossy",3,"derived pass / transport"},{"transmission",3,"derived pass / transport"},
 {"volume",3,"volume export / derived pass / transport"},
 {"volume_scatter",3,"volume export / noisy-mode transport"},{"volume_transmit",3,"volume export / noisy-mode transport"},
 {"motion_weight",1,"internal motion normalization / motion export"},
 {"adaptive_aux_buffer",4,"internal adaptive sampling buffer"},{"mist",1,"mist parameters / transport"},
 {"denoising_specular_albedo",3,"explicit opt-in / pass transport"},
 {"denoising_roughness",1,"explicit opt-in / pass transport"},{"denoising_depth",1,"explicit opt-in / pass transport"},
 {"denoising_backward_motion",3,"motion export / explicit opt-in / transport"},
 {"denoising_specular_motion",3,"motion export / explicit opt-in / transport"},
 {"denoising_previous",3,"temporal history / explicit opt-in / transport"},
 {"volume_majorant",1,"volume pipeline / transport"},{"volume_majorant_sample_count",1,"volume pipeline / transport"},
 {"render_time",1,"kernel instrumentation / transport"},
 {"shadow_catcher",3,"shadow catcher export / transport"},
 {"shadow_catcher_sample_count",1,"internal shadow catcher normalization"},
 {"shadow_catcher_matte",4,"shadow catcher export / transport"},
 {"bake_primitive",3,"baking pipeline"},{"bake_seed",1,"baking pipeline"},{"bake_differential",4,"baking pipeline"},
 {"guiding_color",3,"WITH_CYCLES_DEBUG + guiding pipeline"},
 {"guiding_probability",1,"WITH_CYCLES_DEBUG + guiding pipeline"},
 {"guiding_avg_roughness",1,"WITH_CYCLES_DEBUG + guiding pipeline"}
};
inline constexpr unsigned kCount=sizeof(catalog)/sizeof(catalog[0]);
// Catalog only: no new worker capability is advertised for an unconnected path.
inline constexpr bool ExportAvailable(unsigned) { return false; }
}
