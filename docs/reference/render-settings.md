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

## Один профиль + IPR only (source prepared 2026-11-03, не собрано)

Решение пользователя: один общий профиль — существующие Final IDs (3100+field,
CC_FINAL_SAMPLES). IPR читает его целиком, кроме полей «IPR only», как Viewport/Render
в Blender: Samples, Adaptive, Noise, MinSamples, Denoise, DenoiseStart, DenoiseInputs
(IDs 3300+field, CC_PREVIEW_SAMPLES) и интерактивные IPR Scale/Edge/Samples/
Motion Resolution/Camera Source. `kIprUseFinalId` 3814 «Preview with Final settings»
(missing=false): IPR использует все Final значения, IPR-only значения сохраняются.
`ReadRenderSettings(..., effective)`: true — то, что рендерит worker; false — сохранённый
профиль для controls (иначе правка записала бы Final значение в IPR).

Описание: вкладки без деления Final/IPR; одна группа «IPR only (RenderView) - not used
by Final» во вкладке Sampling. Прежние IPR-копии остальных 47 полей остаются в контейнере
без миграции/удаления, но больше не читаются: **IPR старых сцен, где IPR Light Paths/
Film/Performance отличались от Final, теперь считает с Final значениями.** Final, PV,
Team и Save Here не меняются (всегда effective Final).
OptiX ignores OIDN quality/prefilter settings, so these are not exposed as working controls.
Device is the existing CC_DEVICE frame-envelope word, not an extra float field.
Legacy IDs are retained. Old future/placeholder IDs are not used for activation.


## Native description layout

Source-only I3: top-level Description groups (parent DescLevel0) form Sampling,
Light Paths, Denoising, Film/Alpha, Color/Output, Performance, System. Final/IPR
subgroups share existing SettingId/wire definitions; no document-value migration.
Device remains CC_DEVICE in System, interactive quality/camera in Sampling;
Picture Viewer launch remains in the first tab, Advanced/Team in System.
Old placeholder IDs are not activated. Label is Cyclex. Runtime acceptance is TODO/I3.

Document-only Look flag3910 CorrectionsEnabled defaults true when missing; existing
3901–3908 IDs/defaults stay intact. Readonly processing summary uses existing Info3909. Corrections OFF retains authored Exposure/Gamma/Saturation
and uses neutral adjustment. Native PV and RenderView share the same associated/
straight helper; output view is applied once by the respective public SDK path.

## Cyclex Save Here — compiled/uninstalled, implemented/unverified

Отдельный VideoPost development ID1987654362, ресурс vpcyclexsavehere, регистрация
в renderer.cpp через save_here.inc. Existing IDs/wire/MaterialDesc не меняются.
Effect хранит собственные settings в render document; не меняет Cinema Save.
Renderer preflight делает owned Look snapshot на main/no-draw; frame callback
копирует raw associated Float32 RGBA. Файл кодируется после успешного worker Run,
а не при progressive updates и не из Draw. Нет зависимости от открытого IPR.

| IDs | Содержание |
|---|---|
| 1000–1005 | Save, File, PNG/EXR, depth, embedded Alpha, Straight |
| 1006 | Separate Alpha; grayscale Float32, тот же encoder depth |
| 1007 / 1013 | Dithering / RenderView Post Effects: [X], не подключены |
| 1010–1012 | Маски общих Corrections / Tone / Display; не включают выключенный общий этап |
| 1014 / 1015 | Explicit Overwrite (default OFF) / readonly processing chain |
| 1016 | Output Color (source prepared, не собрано): 0 Auto = EXR → Scene Linear, PNG → Display; 1 Display; 2 Scene Linear |

Source prepared 2026-11-03 (не собрано): **Scene Linear** — общие Corrections без view/
display; для OCIO-документа целевое пространство — OCIO rendering profile документа
(GetOcioProfiles render, напр. ACEScg), иначе Linear Rec.709. Исходным пространством
Cycles по-прежнему считается linear Rec.709 — это допущение (M2), а не доказанный gamut.
Tone/Display в этом режиме неактивны. **EXR всегда associated (premultiplied)** —
конвенция EXR/Nuke; Straight неактивен и не применяется. Профиль, который encoder
не смог встроить, больше не валит запись: файл пишется без него, Feedback
`save_here.profile` сообщает пространство пикселей.
| 2000 / 2100+ | AOV catalog group / disabled requested passes |

PNG8/16, EXR16/32 используют BaseBitmap::Save/SAVEBIT через SDK, RGBf и floating
coverage до encoder. AddChannel(internal,straight) задаёт association; depth guard
не допускает скрытой 8-bit coverage. Реальный GetBt/encoder association ещё не принят.
Separate Alpha использует MultipassBitmap GRAYf/GREYSCALE без Look/color profile.
При отдельной alpha Straight применяется также к RGB без embedded alpha.

File menu использует FILENAME_TOKENPOPUP/FilenameConvertTokens/RenderPathData с
render-doc/time/Take. Реальный signed frame всегда добавляется перед suffix.
Relative path разрешается от document path, unsaved document требует absolute path.
Неизвестные tokens, отсутствующая directory, неподдержанный format/depth и конфликт
output диагностируются до worker. Пока Cinema Save ON требует отдельную directory:
полная native numbering/alias parity не доказана. Overwrite не включается скрыто.

Temporary file рядом с destination получает уникальный marker, SDK encode затем
Windows MoveFileEx публикует один файл. Worker не пишет images. Отказ/cancel не
выдаёт success; прежний destination сохраняется до rename. Beauty/alpha — два rename,
не транзакционная группа. Codec вызов синхронный; отмена проверяется до/после него
и на каждой строке подготовки, но не прерывает внутренний codec вызов.

Текущие ограничения: local full-frame only; Region/NET, Post Effects/dithering и
Tone ON при Display OFF вызывают адресный отказ, если явно запрошены. Каталог
shared/aov.h отражает pinned pass.cpp (включая internal/debug и light group family),
но ExportAvailable=false для всех. Нет новых worker caps, pass requests, buffers
или EXR layers. Это начало R6, не поддержка экспорта. Приёмка только в TODO.
