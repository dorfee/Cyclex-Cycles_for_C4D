// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Catalog of pinned Cycles b3f62626... (v5.3.0) scene/pass.cpp. IDs are our UI IDs, not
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
static_assert(kCount<=64,"Pass masks are 64-bit");
// Passes the worker can extract today with plain Cycles pass transport (no extra scene export):
// depth..ao (0-16), motion vector (20, needs motion samples), volume direct/indirect (25-26), denoising albedo/normal (27-28).
// Each index is a bit of render::Job::passes and of the final frame layout (format 3).
inline constexpr bool Connected(unsigned i) { return i<=16||i==20||i==25||i==26||i==27||i==28; }
inline constexpr bool ExportAvailable(unsigned i) { return i<kCount&&Connected(i); }
inline constexpr unsigned long long ConnectedMask() {
 unsigned long long m=0;for(unsigned i=0;i<kCount;++i)if(Connected(i))m|=1ull<<i;return m;
}
// Float channels per pixel of all planes selected by a mask (after RGBA, in catalog order).
inline constexpr unsigned Channels(unsigned long long mask) {
 unsigned c=0;for(unsigned i=0;i<kCount;++i)if(mask&(1ull<<i))c+=catalog[i].channels;return c;
}
// Technical passes (no colour management, raw values); the rest are linear colour.
inline constexpr bool Data(unsigned i) { return i<=4||i==20||i==27||i==28; }
// UI names (Cinema Multi-Pass layer and file suffix use the same text).
inline constexpr const char* Label(unsigned i) {
 constexpr const char* labels[]={"Z","Position","Normal","Roughness","UV","Diffuse Color","Diffuse Direct","Diffuse Indirect",
  "Glossy Color","Glossy Direct","Glossy Indirect","Transmission Color","Transmission Direct","Transmission Indirect",
  "Emission","Background","AO"};
 if(i<sizeof(labels)/sizeof(labels[0]))return labels[i];
 if(i==20)return "Motion Vector";if(i==25)return "Volume Direct";if(i==26)return "Volume Indirect";if(i==27)return "Denoising Albedo";if(i==28)return "Denoising Normal";
 return i<kCount?catalog[i].name:"";
}
// Short default Multi-Pass layer names (the user can rename them in the AOV tab).
inline constexpr const char* ShortLabel(unsigned i) {
 constexpr const char* labels[]={"Z","Pos","N","Rough","UV","DiffCol","DiffDir","DiffInd",
  "GlossCol","GlossDir","GlossInd","TransCol","TransDir","TransInd","Emi","BG","AO"};
 if(i<sizeof(labels)/sizeof(labels[0]))return labels[i];
 if(i==20)return "Vector";if(i==25)return "VolDir";if(i==26)return "VolInd";if(i==27)return "DnAlbedo";if(i==28)return "DnN";
 return i<kCount?catalog[i].name:"";
}
}
