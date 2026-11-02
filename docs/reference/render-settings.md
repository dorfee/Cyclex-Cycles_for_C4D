# Render Settings v1 — параметры и API (runtime-приёмка открыта)

54 wire fields; integer/boolean values are words, real values are float32; explicit little endian.

| Field | Default | Range | Pinned API | Recreate Session |
|---|---:|---|---|---|
| Samples | 4096 | 1..1048576 | SessionParams.samples; Integrator.aa_samples; frame envelope | no |
| Adaptive | 1 | 0..1 | Integrator.use_adaptive_sampling | no |
| Noise | 0.01 | 0..1 | Integrator.adaptive_threshold | no |
| MinSamples | 0 | 0..1048576 | Integrator.adaptive_min_samples | no |
| TimeLimit | 0 | 0..604800 | SessionParams.time_limit (Final PV/animation only) | no |
| Seed | 0 | 0..16777215 | Integrator.seed | no |
| AnimatedSeed | 0 | 0..1 | plugin frame-dependent seed normalization | no |
| Pattern | 1 | 0..4 | Integrator.sampling_pattern | no |
| Scrambling | 1 | 0..1 | Integrator.scrambling_distance | no |
| Subset | 0 | 0..1 | SessionParams/Integrator.use_sample_subset | no |
| SubsetOffset | 0 | 0..16777215 | SessionParams/Integrator.sample_subset_offset | no |
| SubsetLength | 1048576 | 1..16777216 | SessionParams/Integrator.sample_subset_length | no |
| MinBounce | 0 | 0..1024 | Integrator.min_bounce | no |
| TransparentMin | 0 | 0..1024 | Integrator.transparent_min_bounce | no |
| MaxBounce | 7 | 0..1024 | Integrator.max_bounce | no |
| DiffuseBounce | 7 | 0..1024 | Integrator.max_diffuse_bounce | no |
| GlossyBounce | 7 | 0..1024 | Integrator.max_glossy_bounce | no |
| TransmissionBounce | 7 | 0..1024 | Integrator.max_transmission_bounce | no |
| TransparentBounce | 7 | 0..1024 | Integrator.transparent_max_bounce | no |
| ClampDirect | 0 | 0..1000000 | Integrator.sample_clamp_direct | no |
| ClampIndirect | 10 | 0..1000000 | Integrator.sample_clamp_indirect | no |
| FilterGlossy | 0 | 0..1000 | Integrator.filter_glossy | no |
| ReflectCaustics | 1 | 0..1 | Integrator.caustics_reflective | no |
| RefractCaustics | 1 | 0..1 | Integrator.caustics_refractive | no |
| LightTree | 1 | 0..1 | Integrator.use_light_tree | no |
| LightThreshold | 0 | 0..1 | Integrator.light_sampling_threshold (Light Tree off) | no |
| Direct | 1 | 0..1 | Integrator.use_direct_light | no |
| Indirect | 1 | 0..1 | Integrator.use_indirect_light | no |
| Diffuse | 1 | 0..1 | Integrator.use_diffuse | no |
| Glossy | 1 | 0..1 | Integrator.use_glossy | no |
| Transmission | 1 | 0..1 | Integrator.use_transmission | no |
| Emission | 1 | 0..1 | Integrator.use_emission | no |
| AoBounces | 0 | 0..1024 | Integrator.ao_bounces | no |
| AoFactor | 0 | 0..1000 | Integrator.ao_factor | no |
| AoDistance | 1000000 | 0..1000000 | Integrator.ao_distance (metres) | no |
| AoAdditive | 0 | 0..1000 | Integrator.ao_additive_factor | no |
| Denoise | 0 | 0..1 | Integrator.use_denoise / OptiX; server postprocess for NET single-frame | no |
| DenoiseStart | 0 | 0..1048576 | Integrator.denoise_start_sample | no |
| DenoiseInputs | 2 | 0..2 | Integrator.denoiser_passes / DenoiseParams.passes | no |
| Exposure | 1 | 0..1000000 | Film.exposure | no |
| Filter | 0 | 0..2 | Film.filter_type | no |
| FilterWidth | 1 | 0.01..100 | Film.filter_width | no |
| Transparent | 0 | 0..1 | Background.transparent | no |
| TransparentGlass | 0 | 0..1 | Background.transparent_glass | no |
| TransparentRoughness | 0 | 0..1 | Background.transparent_roughness_threshold | no |
| Threads | 0 | 0..1024 | SessionParams.threads | yes |
| AutoTile | 0 | 0..1 | SessionParams.use_auto_tile (Final only) | yes |
| TileSize | 2048 | 8..8192 | SessionParams.tile_size | yes |
| TextureResolution | 1 | 1..16 | SceneParams.texture_resolution = 1/divider | yes |
| TextureLimit | 0 | 0..32768 | SceneParams.texture_limit | yes |
| TextureCache | 1 | 0..1 | SceneParams.use_texture_cache (auto generation off) | yes |
| SpatialSplit | 0 | 0..1 | SceneParams.use_bvh_spatial_split | yes |
| CompactBvh | 1 | 0..1 | SceneParams.use_bvh_compact_structure | yes |
| UnalignedBvh | 1 | 0..1 | SceneParams.use_bvh_unaligned_nodes | yes |

Samples default is IPR 1024 / Final 4096 for new documents. Denoise device changes can recreate Session.
OptiX ignores OIDN quality/prefilter settings, so these are not exposed as working controls.
Device is the existing CC_DEVICE frame-envelope word, not an extra float field.
Legacy IDs are retained. Old future/placeholder IDs are not used for activation.
