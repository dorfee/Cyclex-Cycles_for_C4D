# Карта готовых решений и собственных адаптеров

Обязательный принцип: сначала готовый SDK/Cycles/существующий проектный API,
затем минимальный glue под C4D 2026.3/2027. Ничего из reference repos не менять.
SHA/лицензии — [dependencies](dependencies.md) и [PROVENANCE](../../licenses/PROVENANCE.md).

| Подсистема | Готовая основа | Наш glue / граница |
|---|---|---|
| UI тегов / Override / иконки | Maxon description/GetDParameter/SetDParameter, AutoBitmap; LuxC4D tag pattern; Blender SVGs | Групповой выбор source/tag, first-enable seed, существующие Cycles camera/Object fields и LightDesc1; [контракт](tag-settings.md) |
| Сцена/теги | LuxC4D Hierarchy, Blender mesh/object/light/camera adapters, Maxon evaluated caches | C4D types/ownership, IDs, normals/UV/assignment maps |
| Сеанс/IPR | Cycles Session/Progress/Scene updates/set_pause, CCSycles pixel accumulator; existing named BuildInfo capability/transport | Persistent IPC/mailbox, epoch/ACK/revision, bounded presentation; optional Test Pause request/ACK with owned atomics, no second renderer/scheduler |
| Материалы | Cycles ShaderGraph/Principled/Diffuse/Transparent/Mix/Normal/Bump, ImageManager/OIIO; public GetDirty/GetModificationStamp + existing owned async URL cache | Общий foreign reader, B/C graph ports, converter; main-thread completion revision, once-per-pass checks, conservative recovery; inventory/approximation diagnostics |
| UV/нормали | SDK Phong/Normal/GenerateUVW на private map, Cycles MikkTSpace; existing UV snapshot/AttributeSet/diagnostic channel | Native tag projection/selected UV binding, coordinate transforms; bounded owned provenance from capture/worker, no guessed replacement map |
| Viewport/authoring | Maxon MaterialExchange/TextureProvider, example.nodes observer, SDK image asset/port tuple | Owned snapshots/provider lifetime/invalidation; native drop service ports |
| Упаковка/установка | Готовый SDK CMake, существующий manual_build.ps1, PowerShell Get-FileHash, .NET ZipArchive/File.Replace и Git read-only commands | Source-only receipt/archive/worker ID и observed input guards; пакет plugin/Cyclex/Cyclex.xdl64, INI/stable IDs прежние. Это не installer/full runtime/matching PDB или isolated build; [границы](../DEVELOPMENT.md) |
| Category/UI | BuiltinAssetLoadersNew CategoryAsset, GeDialog ASYNC/RestoreLayout/DescriptionCustomGui, BaseContainer menu resources | Stable Cyclex category, modeless converter/defaults, скрытые menu entries V0/V1a, Preview/Feedback/Advanced |
| Converter Camera/Light tags | Existing IsSceneLight/TagData::Init, public BaseTag::Alloc/InsertTag, BaseDocument Undo | Обход иерархии native/RS objects, Analyze counts, no duplicates, Override OFF; RenderData/VideoPost и renderer switch в общей Undo publication |
| Камера/свет | Public native/RS SDK params, Cycles Camera/Light nodes | Framing/DOF и tags; native/RS основные lights, IES и World — [source-only](light-settings.md) |
| Свет / HDRI / IES | Cycles Point/Spot/Area/Sun/Background, EnvironmentTexture/IESLightNode/IESFile, Blender light.cpp, SDK drsfile/AssetData | Единый native/RS reader, units/Override, additive World, bounded paths/IES, LightDesc1; без своего парсера/decoder |
| Частицы | Public ParticleGroupObject ...R, Cycles PointCloud/AttributeSet/packed_float3, Blender pointcloud exporter | Versioned LE descriptor, limits/lifetime/material/group controls, fixed Color/Alpha output assets и explicit preset через existing AttributeNode/graph/Undo |
| Final/сеть | VideoPost SkipRenderProcess/INNER, VPBuffer, native NET callbacks/assets/frameBmp, Cycles Denoiser | Render-doc requests, capabilities, task IDs/retry/assembly/private auxiliary buffers |
| Diagnostics | Cycles Device error/Session lifecycle, existing CSV, public CUEW/NVML where available; existing Maxon containers/MessageData and Windows SRW/event/file APIs | Bounded ring/first-error JSON, adjacent local coalescing/cumulative journal, prefix/sliced drain and batch UI notification; worker observations retained |

Не создавать свой image decoder, BSDF/SVM kernel, simulator, rasterizer или
второй scene reader ради адаптации. Color correction/Ramp/Curves passthrough не
равен их поддержке. renderEngine/MatConverters служат источником реальных RS
портов/организации графа; не исполнять сторонние scripts ради чтения.
Hydra H0 no-go относится к миграции backend, а не запрету читать его adapters.

## IPR Color & Layers (source only)

Maxon examples_ocio.cpp и существующий DisplayPreparation: native profile
conversion, owned latest-frame queue, GeDialog/ScrollGroup/GeUserArea и
BaseBitmap PNG saver. Public BaseDocument CopyLinearWorkflow/OCIO names/
GetOcioProfiles и VideoPostData::GetColorProfileInfo адаптированы в
`preview_display.h`, `preview_test.inc`, `render_commands.inc`, `renderer.cpp` и
`worker_bridge.cpp`. Собственный glue — immutable snapshots, generation,
linear exposure/gamma/saturation и обычный alpha-over двух preview слоёв;
никакого нового tonemapper/decoder/worker протокола. Иконки загружаются явным
Filename path в RGB24 + separate alpha по c4d_tagdata.h; SVG источники и PNG
resources прежние. Этот путь собран/установлен 204927; пользовательский crash
открыт как S4, цветовая/host-приёмка не закрыта.

Две команды IPR (собраны/установлены local-20261102-213406-080, host не проверен): прежний GPL-3.0-or-later
`preview.cpp` из source пакета 171814 сохранён в `preview_legacy.inc`; новый
RenderView вынесен в `preview_test.inc`, фасад — `preview.cpp`/`preview_routes.h`.
Каждый backend владеет состоянием отдельно, public GeDialog ASYNC/RestoreLayout
и один existing scene hook остаются основой; добавлен только main-thread routing
и запрет второго IPR. SDK2026.3 GeUserArea DrawRectangle/DrawBitmap/InputEvent/
SendParentMessage используются для квадратных channel/settings-кнопок; layout
HideElement/LayoutChanged отложен до Timer/CoreMessage, без BitmapButtonCustomGui.
Public MouseDrag/DrawBitmap остаются для zoom/pan owned bitmap. No embedded HTML,
private UI API, Python renderer, new worker protocol or scene read in Draw.

UI crash diagnostics follow-up (source only): existing Feedback Info/JSONL API
and BaseContainer::GetType/GetDataPointer public contract reused. Bounded UI
phase publication outside Draw; no additional logger/service, new rendering path
or scene mutation. Local native minidump parsing reads ExceptionInformation only;
no host replay/debuggee/test launched.


## RGBA / альфа — этап 1 (source only, 2026-11-03)

Готовые Cycles Combined, Background::transparent, Principled Alpha и существующий
reader/transport сохраняются. Существующий DisplayPreparation готовит owned
Float32 RGBA и экранный RGB одной immutable публикацией. Собственный glue:
обычный premultiplied alpha-over, pin ссылки до FileSelect, RGB+alpha одного
frame ID. Checker/channel inspection — только display; без нового tonemapper,
image decoder, shader support, worker/wire или режимов вывода.

Public SDK2026.3 c4d_basebitmap.h AddChannel(internal, straight), SetPixelCnt и
SAVEBIT::ALPHA используются существующим PNG8 saver после одного unassociate
на границе кодирования. Public BaseBitmap::Init(BaseBitmap*&, Filename) и GetPixelCnt RGBf/GRAYf также
используются для reference input: native depth, Float32 alpha без GetAlphaPixel8;
существующий ICC processor остаётся прежним. c4d_tools.h VPBuffer::SetLine(Float32) и отдельный
VPBUFFER_ALPHA используются Final; MultipassBitmap::SetMasterAlpha связывает
уже существующую Team alpha. SDK не документирует association SetLine:
контракт associated сохранён, host Straight Alpha/PNG16/EXR приёмка открыта.
Сборка/установка/тесты этой правки не запускались; последующие исходные изменения
отдельно отражены в STATE.


## Готовые API для будущего Saver/AOV

Maxon VideoPost/description, bitmap/media savers (example.main paint_saver_test.cpp /
mediaoutput), existing presentation/Float32 RGBA и pinned Cycles Pass/PassInfo —
кандидаты для повторного использования. Подробности token/EXR metadata/Cryptomatte/
transport сверяются перед реализацией. Объём/defaults — только [ROADMAP](../ROADMAP.md),
действия R5/R6 — только [TODO](../TODO.md); API-инвентарь не является второй очередью.


## Native settings tabs / shared Look

SDK2026.3 Description::SetParameter top-level parent DescLevel0 (Maxon forum
10999, VideoPost tab pattern), lib_description.h group/default contracts and
existing profile converter reused. Original glue groups54 existing worker fields
into native tabs without new wire fields, and shares linear adjustment/association
between RenderView/PV. Additive document3910 is not a worker setting; old IDs and
profiles/defaults remain. No new tonemapper or display renderer.

Viewport completion follows SDK2026.3 example.nodes/viewporttextureprovider_impl.cpp:
final derives from completed iteration count, not an empty pending array.
Public core.framework/urlfile_cache.h IsAccessible pattern avoids copying local
files while pinning virtual URL cache entries through Decode. Original
glue adds terminal error state and reuses FeedbackDeferred for addressed fallback.
Existing image color-space/filter options are preserved by the shared RS Plan,
portable reader and converter; no gamma compensation or gamut conversion is added.

Save Here source-only: public VideoPost/description и FILENAME_TOKENPOPUP/
RenderPathData/FilenameConvertTokens, BaseBitmap::Save/SAVEBIT/AddChannel,
MultipassBitmap::Alloc(GRAYf), existing owned Final frame/common Look; Windows
MoveFileEx для публикации. Собственный glue — preflight, scope/ownership/diagnostics,
без нового codec. AOV catalog берётся из pinned scene/pass.cpp/get_info; renderer
проходов не реализован заново, экспорт пока не подключён.


## Готовые блоки Hair / Curves / instances / volume (инвентарь, не подключение)

Pinned `scene/hair.h/.cpp` содержит общую Hair geometry для прядей и кривых;
`shader_nodes.cpp` — PrincipledHair (Chiang/Huang), HairInfo, RGBRamp,
SubsurfaceScattering, PrincipledVolume/ScatterVolume/AbsorptionVolume и другие
closures. Cycles Object может ссылаться на общую Geometry; это основа будущего
prototype registry, отсутствующего в текущем mesh-per-entity worker path.

Публичные SDK2026.3 `lib_hair.h` (HairObject/HairGuides), SplineObject/
`lib_splinehelp.h`, `lib_instanceobject.h`, MoData и evaluated caches — источники
будущих адаптеров. Hair guides не равны evaluated render strands; наличие API
не доказывает готовность capture. Blender `intern/cycles/blender/{curves,object,volume}.cpp`
сверяется как образец sync, без переноса Geometry Nodes runtime в Cinema.

Здесь ничего не заимствовано в исполняемый код, upstream/SDK не менялись.
Объём/порядок — ROADMAP, задачи M6–M8/G1–G2/H1–H2/V1–V2 — TODO. Лицензии и
фактическое происхождение glue фиксируются при реализации, не по этой инвентаризации.

## M6–M8: native surface nodes и Maxon gradient — source prepared

Существующий GraphCapture/Input/MaterialDesc/scene delta/worker material clone
расширен без второго reader/backend. Pinned Cycles `scene/shader_nodes.{h,cpp}`
даёт Principled/Translucent/Glass/Metallic/Toon/Noise/Voronoi/RGBRamp и native
setters/arrays. Modes/closures/units взяты из реального pinned source; SVM/kernel
не менялись. Процедурный viewport не реализован отдельным самописным noise.

Maxon SDK2026.3 example.nodes `source/space/gradientpreviewprovider.cpp`,
`nodespace_impl.cpp` и gradient bundle в `res/nodes` — основа адаптации native
variadic GUI/default finalizer/GradientSampler/PreviewImageProvider. Собственный
glue: bounded extraction, RGBA LUT transport и capability gate. Alpha не проходит
цветовое преобразование. SDK/upstream только читались; происхождение/условия —
[PROVENANCE](../../licenses/PROVENANCE.md), пределы — [materials](materials.md#materialnodes1-подготовленные-исходники).
Сборка/host/worker/render/tests не запускались.

## H1 native Spline Curves — source only

Public Maxon SDK2026.3 c4d_baseobject.h: GetRealSpline, SplineObject::GetLineObject,
LineObject points/segments/Free and existing tag Description/Undo. Native interpolation
is called, not copied/reimplemented. Existing scene capture/MaterialId, inheritance,
motion noDraw split, delta mailbox/COW retirement and named BuildInfo gates are reused.
Pinned Cycles scene/hair.{h,cpp}, scene/attribute.h, Object and Blender curves.cpp
are API references for native Hair position/radius/curve starts/shader/shape sync.
SDK/upstream untouched; own bounded serialization/state/glue GPL-3.0-or-later.
No strands simulator, Sweep mesh fallback, private APIs or new renderer. Hair
GenerateHair/locking/ownership requires a separate source adapter; guides are not
exported as render hairs. Source review only; no build/host/test/install.

### Converter HTML prototype

prototypes/converter/Cyclex-Converter.html использует стандартные HTML
fieldset/radio/checkbox/details/table/tab semantics и 15 готовых Blender SVG.
Собственный glue — раскладка и локальная имитация отчётов, без SDK/Cinema bridge,
image decoder, renderer или нового runtime toolkit. Оригиналы и происхождение:
[THIRD_PARTY](../../prototypes/converter/THIRD_PARTY.md), assets/icon-sources.json.
Native GeDialog перенесён отдельно (ниже); сам mockup не является
реализованным color-space переключателем или проверенным host UI.

### Native Converter layout and input color policy

GeDialog ASYNC/RestoreLayout, Group/ScrollGroup/TabGroup, SimpleListView and
BitmapButtonCustomGui — public Maxon SDK2026.3. Same existing Convert/Fill,
reader Field/Plan, Image Texture enums/cache and Undo publication are reused.
Own glue is grouping, owned bounded reports, Source/Auto normalization and source
metadata through fallback. No new rasterizer/color transform/worker protocol.
Blender original SVGs and bundled sharp produce packaged PNG assets; resource
copying reuses manual_build.ps1 Copy-Resources. SDK/upstream untouched; source only.

### Compact converter / RS Object / Render Settings clone

Standard native GeDialog controls replace bitmap action buttons and stretched
help fields. Existing Convert/Undo/lifetime wrapper and InitObjectTag reused;
public GetParameter/Trsobject plus installed Redshift description IDs provide
metadata only. RenderData GetClone/Insert/SetActive and BITS/NEWOBJ Undo reused.
Own glue: conservative partial mapping, report diagnostics and detached ownership;
no RS implementation, private API, worker/wire change or renderer kernel copied.
