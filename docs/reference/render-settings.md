# Render Settings v1 — параметры и API (runtime-приёмка открыта)

60 wire fields; integer/boolean values are words, real values are float32; explicit little endian.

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
| MaxBounce | 12 | 0..1024 | Integrator.max_bounce | no |
| DiffuseBounce | 4 | 0..1024 | Integrator.max_diffuse_bounce | no |
| GlossyBounce | 4 | 0..1024 | Integrator.max_glossy_bounce | no |
| TransmissionBounce | 12 | 0..1024 | Integrator.max_transmission_bounce | no |
| TransparentBounce | 8 | 0..1024 | Integrator.transparent_max_bounce | no |
| ClampDirect | 0 | 0..1000000 | Integrator.sample_clamp_direct | no |
| ClampIndirect | 10 | 0..1000000 | Integrator.sample_clamp_indirect | no |
| FilterGlossy | 1 | 0..1000 | Integrator.filter_glossy | no |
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
| CurveSubdivisions | 3 | 0..4 | SceneParams.hair_subdivisions (curve intersection/Embree tessellation; Cycles clamps 1<<n to 16) | yes |
| VolumeBounce | 0 | 0..1024 | Integrator.max_volume_bounce (до V2 не передавался: Cycles брал 7; Blender default 0) | no |
| VolumeStepRate | 1 | 0.01..100 | Integrator.volume_step_rate (множитель шага, авто по voxel size) | no |
| VolumeMaxSteps | 1024 | 2..65536 | Integrator.volume_max_steps | no |
| VolumeBiased | 0 | 0..1 | Integrator.volume_ray_marching (Biased) | no |
| UseDefaultLight | 1 | 0..1 | plugin only (не Cycles): OFF снимает камерный default light (worker light id 1, Present=0); в worker не передаётся как параметр Cycles | no |
| DicingRate | 1 (IPR 8) | 0.1..1000 | Mesh.subd_dicing_rate = rate × Object Tag Dicing Scale (Pixel space); IPR-only поле | no |
| OffscreenDicing | 4 | 1..1000 | Camera.offscreen_dicing_scale (камера и dicing camera) | no |
| MaxSubdivisions | 12 | 0..16 | Mesh.subd_max_level | no |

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

## Cyclex Save Here — перенесён в Render Settings Cyclex (source 2026-11-10, не собрано)

Source fix 2026-11-11 (unbuilt): preserve the full resolved directory by appending the frame filename with Filename operator+. Calling SetFile on GetDirectory() replaces the last directory component and drops renhrere from ./renhrere/$prj. OCIO view selection in Feedback is configuration evidence, not file pixel verification; Save Here bake requires runtime acceptance.

Save Here больше не отдельный VideoPost (ID 1987654362 и ресурс vpcyclexsavehere
удалены; сохранённые сцены со старым эффектом не мигрируются — новый плагин).
Это первая вкладка «Save Here» самого узла Cyclex (CC_TAB_SAVEHERE 4007, группа
первой в vpcinecycles.res), значения лежат в контейнере узла, ID 5000–5299.
Подкатегории (группы): File / Alpha / Color stages / Processing. AOV вынесен в отдельную вкладку (CC_TAB_AOV 4008, вторая после Save Here), см. ниже.
Default Save = OFF (путь не задан). Prepare читает сам узел рендерера.
Путь как в Cinema (source 2026-11-10): относительно файла проекта; папка создаётся
(GeFCreateDirRec); `ren/$prj` → `ren/0001.exr`; литерное имя `shot` → `shot_0001.exr`;
номер кадра 4 цифры; расширение по Format. Компрессия EXR (Zips/ZIP/PIZ/DWAB…) в
публичном SDK не найдена (нет ключа для BaseBitmap::Save) — не реализована.
Source fix 2026-11-11 (unbuilt): Match RenderView uses the same resolved Look converter as IPR. After conversion, the encoder receives Snapshot::displayProfile (the output color space), never Snapshot::viewProfile (the scene-to-display processor). Scene Linear keeps its rendering-space profile via MakeSceneLinear. image_output::Save rejects IsOcioDisplayViewTransform profiles at this baked-pixel boundary. No manual view override is required for saving; parity with IPR is pending an authorized runtime check.

Renderer preflight делает owned Look snapshot на main/no-draw; frame callback
копирует raw associated Float32 RGBA. Файл кодируется после успешного worker Run,
а не при progressive updates и не из Draw. Нет зависимости от открытого IPR.

| IDs | Содержание |
|---|---|
| 5000–5005 | Save, File, PNG/EXR, depth, embedded Alpha, Straight |
| 5006 | Separate Alpha; grayscale Float32, тот же encoder depth |
| 5007 / 5015 | Dithering / RenderView Post Effects: [X], не подключены |
| 5008 | Color of the file: 0 Match RenderView (общий Look как есть, по умолчанию); 1 Scene Linear (raw: без grade/view/display); 2 Custom (Look + маски 5010–5014). Auto удалён. `Effective()` — единственный расчёт для Prepare/Chain/`Describe()` («WRITES: …») |
| 5009 / 5016 | Explicit Overwrite (default OFF) / readonly processing chain |
| 5010–5014 | Маски стадий Exposure / Gamma / Saturation / Tone / Display; активны только в режиме Custom, И-ятся с общей стадией вкладки Color |
| 5300 + 4×index + {0,1,2} | Вкладка AOV (source 2026-11-10, не собрано, не проверено в Cinema): на каждый подключённый пасс каталога (21 шт., `aov::Connected()`) группа со строками Output cycle (0 Off, 1 native Multi-Pass; legacy 2/3 читаются как 1); {1 Format, 2 Depth} зарезервированы и скрыты, формат/глубину задаёт Cinema Save |
| 6000 + index | Группа пасса во вкладке AOV |
| 5000–5599 | Диапазон параметров Save Here / AOV; Mode; прежние Base Filename/Overwrite скрыты; «Z options» — Depth Mode: Normalized auto (min..max кадра, по умолчанию; диапазон меняется по кадрам) / Normalized (Min/Max) / Distance (см, только EXR), Invert; применяется и к файлу, и к слою Multi-Pass |
| — | Не подключённые пассы (ID, cryptomatte, motion, shader AOV, light groups, shadow catcher, mist, bake, guiding, internal): строки `[X] not connected`, свернуты в группу «Not connected yet», только чтение. Удалены: пассовые чекбоксы 5100+, AovBits 5208, AovFormat 5214, AovIgnoreMultiPass 5215 (Ignore Cinema Multi-Pass больше нет) |

**AOV → Cinema Multi-Pass** (Plugin Release local-20261110-233641-287; runtime не принят):
- 21 подключённый пасс, `VPBUFFER_AOV`, sub-ID=index+1, Float32. Post Effects и отдельный AOV writer не используются.
- У каждого пасса галочка и сохраняемое имя. Правка Mode/галочки/имени автоматически синхронизирует родной список Multi-Pass. Кнопка Update удалена, ID 5214 зарезервирован.
- Синхронизация находит RenderData-владельца, включая вложенные presets, и добавляет изменения в существующий Undo-блок параметра. При непустой маске включает Multi-Pass, Layer Name as Suffix и User Defined Layer Name; выключенные пассы/Mode Disabled отключают записи. Пустое имя использует короткое имя по умолчанию.
- Cinema Save > Multi-Pass Image владеет путём, форматом, глубиной, Multi-Layer File и включением записи на диск. Эти параметры синхронизация не меняет, кроме двух флагов имён. Save Here остаётся опциональным beauty writer.
- Чтение совместимо с прежними Output/Format/Depth и Name/Enabled; актуальные поля +2 bool и +3 string описаны ниже. Старые слоты сохраняются.
- AOV не проходят Look/display transform; Z/Position переводятся в см. Для data-pass используйте EXR32; реальные suffix/channel names, CM, Undo/Redo и сохранение/загрузка требуют отдельной host/render-приёмки. Team Render Multi-Pass не поддержан; IPR Combined.

Стадии Color (вкладка Color / Output): Corrections (общий) → Exposure → Gamma →
Saturation → Tone Mapping (view) → Display, у каждой своя галочка (presentation IDs
3912–3914 для Exposure/Gamma/Saturation enabled; отсутствуют = ON). Значение выключенной
стадии сохраняется. Вкладка Color: меню «OCIO config» (presentation 3911: Document /
Cinema 4D·Redshift ACES / Cycles·Blender / Custom file; путь файла активен только для
Custom; Document сбрасывает путь при чтении). Display/View пока строки.
RenderView (source 2026-11-10): секции Look / References / Render — filter chips
(мультипереключатели, минимум одна включена), Look показывает карточку «Written to
file» (`Describe`) и совпадает ли файл с превью.

Source prepared 2026-11-03 (не собрано): **Scene Linear** — общие Corrections без view/
display; для OCIO-документа целевое пространство — OCIO rendering profile документа
(GetOcioProfiles render, напр. ACEScg), иначе Linear Rec.709. Исходным пространством
Cycles по-прежнему считается linear Rec.709 — это допущение (M2), а не доказанный gamut.
Tone/Display в этом режиме неактивны. **EXR всегда associated (premultiplied)** —
конвенция EXR/Nuke; Straight неактивен и не применяется. Профиль, который encoder
не смог встроить, больше не валит запись: файл пишется без него, Feedback
`save_here.profile` сообщает пространство пикселей.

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

### AOV name fields and automatic sync — 2026-11-10, source

The native AOV UI has an enabled checkbox and a stored layer-name field for each pass.
Mode, checkbox and name edits synchronize native Multi-Pass entries immediately; the manual Update button (5214) is retired. Sync finds the owning RenderData (including child presets), not the active preset, and joins the host parameter Undo block. It enables Multi-Pass, Layer Name as Suffix and User Defined Layer Name when at least one AOV is requested; it does not enable disk saving or change paths/format. Mode Disabled and unchecked passes disable matching AOV entries; empty names use short defaults.
Per-pass IDs: base=5300+4*catalogIndex; +2 explicit bool (0/1), +3 name string. Old +2 depth 8/16/32 is treated as unset: fallback reads old +0 Output 0..3 or Claude's +1 checkbox and +0 name string. Editing the new fields preserves the old slots; initial defaults only apply to newly created settings. This section supersedes the manual-button and Output-cycle descriptions above.
Cinema Save owns actual filenames and multilayer packaging. Name persistence, real file suffixes, Undo/Redo, old scenes and multiple presets require separately authorized host/render acceptance.

### Actual render-layer name — 2026-11-10, source fix

Native Zmultipass node names alone do not establish names on plugin-allocated VPBUFFER_AOV bitmaps. At final-render buffer binding, cast VPBuffer to MultipassBitmap (documented SDK representation) and call SetName with PassName from the renderer settings. AllocateBuffers sets RDATA_MULTIPASS_SUFFIX and RDATA_MULTIPASS_USERNAMES on Render::GetRenderData/SetRenderData, preserving the rest of the effective settings and the source document. This covers a loaded scene with an empty native pass list; it does not depend on the UI synchronization callback. Native save remains the only AOV file writer. Source-only: actual file suffixes and multilayer channel naming still need authorized build/render acceptance.
