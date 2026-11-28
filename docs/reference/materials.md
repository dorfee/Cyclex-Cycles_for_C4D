# Материалы, назначения и Scene Converter: контракт

Реализация/поставка — [STATE](../STATE.md), критерии M4/A2 — [TODO](../TODO.md).
Здесь техническое поведение, а не параллельная очередь задач.

## Источник и reader

Один Cycles backend и два authoring семейства Cyclex / Cycles (Blender names), прежние
IDs. Общий reader для временного IPR descriptor и редактируемого converter result.
Приоритет: собственный авторский граф → поддержанный RS граф → classic/PBR;
открытый Node Editor space не определяет источник. Исходные graphs/tags/UV не
меняются автоматическим IPR. Немодальный converter с 3 Result и единым Undo уже есть.

Поддерживаемая часть PBR включает Base Color/Weight, Roughness, Metalness, IOR,
Opacity, Normal+Bump, Transmission, Emission, Coat/Sheen. Приближения адресно
диагностируются; это не объявление полного OpenPBR/процедурного RS.

- Classic enabled Color имеет приоритет; выключенный не блокирует верхний активный
  Lambertian/Oren–Nayar. Glossy/base/coat выбираются по активным слоям, Metallic —
  по Fresnel Conductor/Dielectric, не имени. Диагностика содержит Layer/Data ID/reason.
- Layer/Filter/Colorizer/Fusion обходятся публичными links/Layer Shader API с
  depth/cycle guards. Сохраняется image→цепь→port; неоднозначность даёт константу
  входа и диагностику, а не произвольный первый Bitmap.
- Inventory отделён от used graph. Loose images сохраняются конвертером как nodes,
  но не грузятся worker. Filename guessing — явная опция.
- Назначение определяется TextureTag::GetMaterial()/ID, не именем/индексом.
  SDK Flat/Cubic/generated UV создаются приватно, source tags/UV/selection не меняются.
  Projected Normal/Bump имеют отдельные ограничения. C4D Layers, Reflectance и
  Layer Shader — разные механизмы. [Известные проблемы](../issues/materials-viewport.md).

## Смена шейдера слота в IPR

При замене Shader в used_shaders меш помечает shader socket через штатный Cycles
Mesh::tag_shader_modified(), даже если номера слотов треугольников не изменились.
Это обновляет device tri_shader при переходе binding variant ↔ основной shader;
Geometry::tag_update(scene,false) самостоятельно этого не делает. Сохранённые
значения портов и топология меша остаются прежними. Статус реализации/приёмки — M9.

## Адресная UV provenance диагностика

Capture сохраняет owned текстовый audit вместе с native UV snapshot: polygon count,
число UVW tags/captured maps, первые8 ordinals/names/data counts и причины no_data /
polygon_domain_mismatch / non_finite / captured. Диагностика не читает UV arrays
повторно. При MissingUv/UnresolvedUv `binding.uv_source` Info добавляет object/binding,
выбранный тег и его владельца/домен, chosen_on_mesh и linked_tag/cache_path identity.
Это наблюдение capture, а не утверждение, что descriptor уже дошёл до worker или
материал действительно использует эти координаты. Постоянный текст подавляется;
после восстановления координат Info разрешается. Код выполняется main/noDraw,
не в reference-only capture; scene pointers остаются только в текущем вызове.

Worker предупреждает только по своей существующей binding applicability. Текст
содержит именованные flags, selected/requested UV availability/ordinal, последний
неразрешённый coordinate_node/type, exported_uv_count, первые8 internal attributes
и authored names; duplicate names явно ambiguous. Labels ограничены48 UTF-8 bytes
по существующему diagnostic validator. Packet/capability/2048-byte limit прежние.
Изменение текста inventory может обновить warning без смены flags; одинаковый текст
подавляется. Это не выбор fallback UV, не изменение shading и не новая wire-схема.

## Изображения: пространство и фильтрация

RS texture sampler сохраняет Raw и sRGB независимо от регистра имени. Explicit
Linear Rec.709/sRGB передаётся как существующий `linear_srgb` (wire option3),
без sRGB decode. Generic Linear не приравнивается к Rec.709: RS working space
может иметь другие primaries. Неизвестный named profile получает адресную Issue;
изображение/связь сохраняются с прежним adapter fallback, gamut не угадывается.
Cubic и Smart сохраняются в редактируемом результате, как и в portable IPR reader.
Это контракт reader/converter; причина M2 и parity требуют отдельной приёмки.

## Наблюдение материала и готовность ресурсов

IncrementalScene использует публичные DATA dirty + GraphModel modification stamp
и существующий рекурсивный stamp classic shaders. Внутри одного PollMaterials
pass выбранный материал и rotating registry проверяют запись один раз; первая
translation сохраняет stamp вместе с descriptor. Forced/full capture и резервное
перечитывание через2s сохраняются, в том числе для восстановления внешних assets
и изменений, которые не дали ожидаемого DATA stamp.

Один main-thread scan существующего owned imagePaths cache наблюдает acquire-ready
переходы и увеличивает локальную revision. Pending material сохраняет revision
ДО translation; следующая completion не маскируется окончанием текущего чтения.
Пока нет completion/dirty/stamp/force/recovery, ожидание IO само по себе не запускает
полное чтение графа. Completion общей карты может пробудить несколько pending
материалов; после готового descriptor обычные материалы от неё не перечитываются.
Job/cache pins, IO queue4 и failure retry5s остаются прежними; если очередь занята
чужим документом, продвижение также страхуется sweep2s. Completion bookkeeping
сбрасывается при создании нового request, данные request после ready не меняются.

Этот gate общий для IPR, resource-only Live OFF и one-shot Final. Worker, geometry,
shader/wire IDs и готовый fallback при pending не меняются. materialCaptures считает
actual translations, включая initial/resource-only/Final, а не stamp checks.
Фоновый cursor получает хотя бы одну ещё не проверенную запись после selected
части. Бюджет2ms — cooperative target: один SDK call/capture не прерывается,
сканирование duplicates/cache не является доказательством hard UI latency.
Graph transaction observers и отсутствие остальных rereads здесь не заявляются.

## Scene Converter: defaults и публикация

Defaults по скриншоту пользователя: Cyclex / Cinema-RS style, все материалы
документа, graph inside source; filename guessing и Apply guessed PBR включены,
strict и reconvert retained source выключены. Options и InitValues используют
единый набор defaults. Lights, Cameras и Switch to Cyclex Renderer по умолчанию включены.
Панель и команда называются Cyclex Scene Converter / Convert Scene to Cyclex.

- Lights добавляет отсутствующий Cyclex Light tag всем авторским native/RS light
  objects и native Sky; Cameras — всем native/RS Camera objects в иерархии
  текущего документа. Эти опции не зависят от Materials Selected/All.
- Переключение checkbox только меняет параметры операции. Analyze считает new /
  existing tags, не создаёт даже detached tags и не начинает Undo. Convert готовит
  отсутствующие теги, затем публикует их вместе с материалами в одной Undo group.
- Переиспользуются IsSceneLight и существующие TagData::Init / InitCameraTag /
  InitLightTag. Новые теги enabled, с текущей settings version; все Override OFF,
  seeded groups=0. Они читают исходные свойства; первый ON позже использует
  существующий seeding. Исходные объекты, их параметры и анимация не переписываются.
- Существующие теги и их Override не сбрасываются, дубликаты не добавляются.
  Hidden/disabled author objects также обходятся; editor camera и generated caches
  не меняются. Нулевой material scope допускает tags-only операцию без NodeSpace
  и asset inventory. Если выбраны материалы и NodeSpace недоступен, операция
  отказывает до любых изменений, как прежде.
- Switch to Cyclex Renderer применяется только на Convert и только к активным
  Render Settings. Существующий Cyclex VideoPost сохраняет свои параметры;
  недостающий узел готовится через BaseVideoPost::Alloc / существующий renderer
  Init и вставляется через InsertVideoPostLast. Выключенный Cyclex VideoPost
  включается с BITS Undo. RDATA_RENDERENGINE меняется с CHANGE_SMALL Undo, чтобы
  не клонировать/пересоздавать дерево VideoPost. Переключение, узел настроек,
  материалы и теги входят в одну publication/rollback group; Analyze только
  сообщает план. Галочка OFF сохраняет выбранный renderer.
- Все BaseTag::Alloc и BaseVideoPost::Alloc выполняются до StartUndo; publication использует InsertTag /
  AddUndo(NEWOBJ). Ошибка откатывает только эту группу; detached allocations
  освобождаются, повторная пустая операция не создаёт Undo. Документ берётся
  заново при каждом нажатии modeless панели; указатели не хранятся между событиями.

## Связанные адаптеры

[Свет и ресурсы](light-settings.md), [Camera/Light/Object Override](tag-settings.md),
[Render Settings](render-settings.md), [Final/NET API](sdk-notes.md#final--net),
[IPR/RGBA](ipr.md). Эти документы задают технические границы, не runtime PASS.
RS Perspective/hidden editor использует готовую Cycles camera: matrix/framing/shift/
pixel aspect, DOF/f-number, focus target+offset, bokeh. Autofocus использует saved
manual distance с предупреждением; exposure/post/distortion/new projections не переводятся.

## MaterialNodes=1: подготовленные исходники

Статус 2026-11-04: authoring/capture/wire/worker source prepared, **не собиралось и
не проверялось в Cinema**. Приёмка M6–M8 находится только в TODO. Обычный reader
RS/classic/конвертер сохраняет прежние границы поддержки, новые foreign mappings
не обещаются. Существующие собственные графы конвертер сохраняет.

### Типы, совместимость и единицы

Envelope1/MaterialDesc6/field stride32 остаются прежними. IDs1–21 и существующие
asset/port IDs не меняются. Новые `org.cinecycles.node.*` assets находятся в Cyclex;
отдельный Material Output получает Shader. BuildInfo `MaterialNodes=1` проверяется
клиентом до каждой graph revision; старые графы не требуют этого расширения.

| Wire ID | Asset / параметры | Native Cycles |
|---|---|---|
| 22 | Существующие principled / standard_surface при использовании extras, 31 параметр | PrincipledBsdfNode |
| 23 | translucent: Color, Normal | TranslucentBsdfNode |
| 24 | glass: Color, Roughness, IOR, Normal, Film thickness/IOR | GlassBsdfNode |
| 25 | metallic: Base/Edge, Roughness, Anisotropy/Rotation, Normal/Tangent, Film, eta/k, Fresnel model | MetallicBsdfNode, F82/physical conductor |
| 26 | toon: Color, Size, Smooth, Normal, Diffuse/Glossy | ToonBsdfNode |
| 27 | noise: Vector, Scale, Detail, Roughness, Lacunarity, Distortion, Normalize, Dimensions, Type, W, Offset, Gain (MaterialNodes=11) | NoiseTextureNode, 1D–4D, fBM/Multifractal/Hybrid/Ridged/Hetero Terrain |
| 28 | voronoi: Vector, Scale, Detail, Roughness, Lacunarity, Randomness, Dimensions, Feature, Metric, Normalize, W, Smoothness, Exponent; outputs Distance/Color/Position/W/Radius (MaterialNodes=11) | VoronoiTextureNode, 1D–4D, F1/F2/Smooth F1/Distance to Edge/N-Sphere Radius, Euclidean/Manhattan/Chebychev/Minkowski |
| 29 | color_ramp: Fac, RGBA table, Interpolate; outputs Color/Alpha | RGBRampNode |

Extended Principled параметры1–17 имеют прежние names/types/defaults. Дополнение:

| Socket | Port | Default / смысл |
|---|---|---|
| 18–23 | subsurface, radius, scale, ior, anisotropy, method | 0; (1,.2,.1) отношения; .005 **м**; 1.4; 0; Random Walk |
| 24–26 | anisotropy, anisotropy_rotation, tangent | 0; 0 **оборотов**; (0,0,0), штатный LINK_TANGENT |
| 27–28 | thin_film_thickness, thin_film_ior | 0 **нм**; 1.33 |
| 29–31 | specular_tint, diffuse_roughness, coat_normal | white; 0; (0,0,0), штатный LINK_NORMAL |

Методы SSS: Burley, Random Walk, Skin, Legacy — enum закреплённого ядра. Старый
граф без новых портов и нейтральный граф остаются type1/17. Сравнение defaults
в Float32 (точность wire) исключает ложный переход из-за Vector/Float64 округления;
связь на extra всё равно требует type22. Thin Wall не добавлен: последний slot31
занят; за границу stride не выходить. Полный OpenPBR этим не реализован.

### Ramp и координаты процедурных текстур

Ресурс `org.cinecycles.datatype.portbundle.gradient` — адаптация public Maxon
example.nodes, complex gradient GUI200001011. DescriptionFinalizers задаёт новым
экземплярам black→white с alpha1/linear, не выполняет миграцию документа. Поддержаны
1–64 фиксированных узла gradient, позиции/bias/alpha0..1 и native interpolation
None/Linear/Smooth/Blend/Cubic/CubicBias. Вариация цвета каждого knot внешним shader
не поддержана; варьируемый Fac поддержан. Ошибки адресны, источник не переписывается.

GradientSampler Maxon выдаёт256 RGBA Float32 samples; `FloatTable=7`, 4096B данных
после прежнего16B value header с generation. Wire проверяет точный размер, finite
RGB и alpha0..1. Scene adapter применяет прежний document→linear только к RGB,
alpha не преобразует. Cycles RGBRamp получает отдельные native color/alpha arrays;
clone/readback/hash учитывают обе. Интерполяция baked table линейная: узкие hard
stops/кривые ограничены разрешением256, точное равенство исходному gradient между
отсчётами не обещано. Preview bar учитывает SDK URANGE/TEXTURESIZE (width≤4096),
в texture job нет document/graph pointers.

Noise/Voronoi/Gradient Vector без связи (N4, MaterialNodes=2) получает те же
координаты, что Image Texture: UvMap("") тега/проекции + Mapping UV Context (вход
`context` нода, иначе Material Output/global), без image-only OIIO V-flip.
Подключённый Vector используется как есть; Generated Cycles по умолчанию больше не
применяется. UV Context не перезаписывает UV тега: passthrough берёт UV, которые
даёт тег (UVW или проекция), и применяет scale/offset/rotation/tiling поверх;
режим uv_map выбирает UVW-тег по имени. Ядро и SVM не менялись.

### Атрибуты меша MaterialNodes=14

Mesh field 8 (`kAttributeField`, `ValidAttributes`): заголовок version, triangles,
topology u64, count, 0; запись — kind (1 float, 2 RGBA), name_bytes, непустое уникальное
UTF-8 имя тега, затем triangles×3 углов по 1 или 4 Float32. Источник — все Vertex Color
(per-point и per-polygon) и Vertex Map теги меша в порядке тегов; пустое имя, повтор
имени, несовпадение числа данных — тег пропущен с GePrint. count 0 снимает прежние.
Worker: CORNER-атрибуты с именем тега, первый цветной ещё и `cinecycles_vertex_color`.

| Wire ID | Asset | Параметр (Utf8) | Выходы |
|---|---|---|---|
| 76 VertexAttribute | `attribute` | `attribute_name` = имя тега | color, vector, fac, alpha |
| 77 ColorAttribute | `color_attribute` | `attribute_name`, пусто = первый Vertex Color | color, alpha |

### Процедурные текстуры MaterialNodes=11

Все — native Cycles nodes, своего ядра нет; вход Vector без связи получает
UV тега/проекции + UV Context, как Noise (IsProceduralTexture). Word-сокеты —
enum в порядке UI Cyclex, worker отображает в enum Cycles. Порядок сокетов wire
(1 — Vector):

| Wire ID | Asset (`org.cinecycles.node.*`) / сокеты | Выходы |
|---|---|---|
| 54 | checker: Vector, Color1, Color2, Scale | Color, Fac |
| 55 | wave: Vector, Scale, Distortion, Detail, Detail Scale, Detail Roughness, Phase Offset; words Type (Bands/Rings), Bands Direction (X/Y/Z/Diagonal), Rings Direction (X/Y/Z/Spherical), Profile (Sine/Saw/Triangle) | Color, Fac |
| 56 | magic: Vector, Scale, Distortion; word Depth 0..10 | Color, Fac |
| 57 | brick: Vector, Color1, Color2, Mortar, Scale, Mortar Size, Mortar Smooth, Bias, Brick Width, Row Height, Offset*, word Offset Frequency 1..99, Squash*, word Squash Frequency 1..99 | Color, Fac |
| 58 | white_noise: Vector, W; word Dimensions | Value, Color |
| 59 | gabor: Vector, Scale, Frequency, Anisotropy, Orientation 2D (рад; в ноде градусы), Orientation 3D; word Type 2D/3D | Value, Phase, Intensity |

\* Brick Offset/Squash — свойства ноды Cycles, не входные сокеты: InputType
Invalid, связь не принимается, worker ставит их set_offset/set_squash. Noise 8–9 и
Voronoi 7–10 — words (Dimensions 0=1D..3=4D, Type, Feature, Metric, Normalize).
Порт Voronoi Distance сохраняет id `factor`, W-выход — `out_w`. Ресурсы нод
создаёт `tools/nodes_procedural_textures.py` (идемпотентно, клон блока Voronoi).
Старый worker (<11) эти типы и Noise/Voronoi нового формата не получает.

Gradient Texture (N4) — native Cycles GradientTextureNode: Linear, Quadratic,
Easing, Diagonal, Spherical, Quadratic Sphere, Radial (wire Word 0..6 в порядке UI
Blender, worker отображает в enum Cycles), выходы Color/Fac (saturate). Тип
GradientTexture=30 требует MaterialNodes=2.

Displacement (G3/G3b, MaterialNodes=12, source only 2026-11-26). Как в Blender:
Material Output `displacement` — векторный вход, `displacement_method` Bump/True/Both
(ccl::Shader displacement_method). Ноды категории Vector:
- **Displacement [Cyclex]** (`org.cinecycles.node.displacement`, wire Displacement=31):
  Height, Midlevel (0.5), Scale, Normal (не подключён — нормаль шейдинга), Space
  Object/World → native DisplacementNode, выход `displacement`;
- **Vector Displacement [Cyclex]** (`org.cinecycles.node.vector_displacement`,
  VectorDisplacement=60): Vector (цветовой сокет Cycles, данные — роль data, без
  цветового преобразования), Midlevel (0), Scale, Space Tangent/Object/World → native
  VectorDisplacementNode; Tangent берёт касательные UV по умолчанию (первый UVW).
Scale задаётся в сантиметрах C4D (по умолчанию 10 см) и переводится в метры worker
(×0.01, как Bump Distance); подключённый к Scale сигнал не пересчитывается.
Корень DisplacementOutput=61 (VectorMath ADD, Vector1 → output Displacement) несёт
слово метода: ValidGraph допускает один такой нод, он ничему не подаётся. Высота
(value/colour), подключённая прямо в Material Output, получает Displacement по
умолчанию (Midlevel 0.5, Scale 10 см). Порты Material Output
`displacement_midlevel`/`displacement_scale` удалены (`tools/nodes_displacement.py`).
True/Both двигают вершины: плотность — меш C4D или адаптивное подразбиение Cycles
(Object Tag → Subdivision, см. geometry.md «Subdivision»).

Wireframe (MaterialNodes=13, source only 2026-11-26). **Wireframe [Cyclex]**
(`org.cinecycles.node.wireframe`, категория Input, wire Wireframe=62) → native
WireframeNode: Size (см C4D → метры worker ×0.01; с Pixel Size — пиксели без
пересчёта), Pixel Size (слово `use_pixel_size`), выход `factor` = Fac. На адаптивно
подразбитом меше показывает треугольники после dicing. Ресурсы — `tools/nodes_wireframe.py`.

MaterialNodes=13 (source only 2026-11-26, не собрано). Новые wire-типы 63..75:
HueSaturation, BrightContrast, GammaNode, InvertNode, MapRange, ClampNode, SeparateColor,
CombineColor, AmbientOcclusion, Bevel, DiffuseBsdf, GlossyBsdf, Holdout → native
HSVNode, BrightContrastNode, GammaNode, InvertNode, MapRangeNode, ClampNode,
SeparateColorNode, CombineColorNode, AmbientOcclusionNode, BevelNode, DiffuseBsdfNode,
GlossyBsdfNode, HoldoutNode. UI-ноды для существующих wire-типов MaterialNodes=10:
Texture Coordinate, Separate/Combine XYZ, Vector Transform, Mapping (Vector не
подключён — UV тега, как у процедурных текстур); UV Map (UvMap, имя тега UVW, пусто —
UV назначения Material Tag); Emission и Add Shader (исходные типы Emission/AddClosure,
Add Shader требует оба входа). Выходы, совпадающие по id со входом, названы
`out_color` (HSV, Bright/Contrast, Gamma, Invert, AO), `out_vector` (Vector Transform,
Mapping), `out_normal` (Bevel); Map Range/Clamp — `result`.
Единицы: AO Distance и Bevel Radius — сантиметры C4D → метры worker ×0.01; Mapping
Rotation — градусы → радианы; Mapping Location и Texture Coordinate Object/Generated —
метры worker (1 = 100 см). Категории: Input (Texture Coordinate, UV Map, AO, Bevel,
Wireframe), Color (HSV, Bright/Contrast, Gamma, Invert, Separate/Combine Color), Vector
(Map Range, Clamp, Separate/Combine XYZ, Vector Transform, Mapping), Shader (Diffuse,
Glossy, Emission, Add Shader, Holdout). Ресурсы — `tools/nodes_batch13.py`.

Capability: worker сообщает `MaterialNodes=2`; клиент сравнивает уровень графа
(RequiredNodesLevel: 1 — прежние новые ноды, 2 — Gradient, 12 — Displacement/Vector Displacement/DisplacementOutput) с уровнем
worker и отклоняет граф до вычислений адресной ошибкой.

Native viewport умеет Ramp через owned table и прежний image/provider путь, а
также Gradient (формулы kernel/svm/gradient.h по u,v или подключённому вектору).
Noise/Voronoi и текстуры MaterialNodes=11 считает CPU-порт ядер Cycles
(`material_viewport_noise.inc`, N8; см. «Процедурные текстуры MaterialNodes=11»).
Glass/Metallic/Toon/Translucent на end-пути (N5) приближаются Principled exchange:
color, roughness (Glass/Metallic), Metallic→metal, Glass→transmission/IOR, с Info
`viewport.closure.approximation`. Solo BSDF и extras Principled (SSS/anisotropy/
thin film) точным viewport BRDF не объявляются.
IPR/Final используют единый native Cycles shader path; их runtime-приёмка открыта.

## Converter texture input policy

Source-only implementation: material_converter_color.inc; интерфейс —
material_converter_dialog.inc. [Макет](../../prototypes/converter/Cyclex-Converter.html)
остаётся автономным demo, не мостом в Cinema. Native GeDialog использует тот же
Convert/Fill и общую Undo publication. Профиль задаётся на запуск в панели;
существующие графы не мигрируют и не перезаписываются.

- From source node (default): sRGB / Linear sRGB / Raw из RS/classic/SDK reader;
  отсутствующее пространство → Auto. Explicit unsupported или конфликт source
  profiles при fallback пропускает этот материал, адресно предлагая Auto или
  поддержанный source profile. Исходник/назначения такого материала сохраняются.
- Auto: color maps → Image Texture Auto; это явная потеря source profile в пользу
  его детектирования, не gamut-конвертер. Во всех режимах data maps → Non-Color.
- Field хранит исходную строку профиля/unsupported отдельно от нормализованного
  decode. Перед images-only fallback метаданные сохраняются в owned SourceImage.
  При одном URL в color/data контекстах активные Field остаются отдельными;
  единственный loose inventory node предпочитает color-use. Неоднозначность
  разных color-use не разрешается произвольным выбором. Filename Base Color
  теперь Auto, а не принудительный sRGB; известный source восстанавливается.
- Policy применяется к прямым inputs, image expressions и loose inventory.
  Линки и multiplier/offset chains остаются прежними. Shared reader runtime
  IPR по этой опции не меняется; она материализуется в созданных Image Texture.
- Analyze/Convert публикуют source→target/decision в Log и таблицу (до2000 inputs,
  остальные в Console); summary содержит counts/skipped/cancel/publication.
  Таблица владеет строками; pointers документа/графа между событиями не хранит.
  Параметры и EVMSG_CHANGE делают отчёт устаревшим, без повторного захвата.

Pixel gamma/exposure/view transform не добавляются. Это не доказательство причины
высветления: нужны отдельные разрешённые source/converted comparisons. Native
panel/Undo/source policy/иконки ещё не собраны и не проверены в Cinema.

### Compact converter / scene options

Image texture profile is the visible Source/Auto label. Native layout has no
heading/document row or vertically stretched field groups. Advanced and Report
are independent folds. New scene option Object tags imports only objects with
one non-animated Trsobject and without a Cyclex Object tag. Type is public SDK
Trsobject; parameter IDs verified against installed2026/2027 Redshift
res/description/trsobject.h:1999/1000 ObjectID,2999/2000/2001/2002/2006/2007/2010
visibility. Public GetParameter with integer datatype/range checks is used.
Primary→Camera, Secondary gates Diffuse/Glossy/Transmission/Volume, Reflection/
Refraction/GI visible bits refine masks, Shadow Caster→Shadow. This is explicitly
approximate. Matte/shadowcatcher is not guessed as Holdout. Geometry, motion,
trace sets, curves/particles and per-lobe caster/receiver are not translated.
Original RS tags and existing Cyclex tags remain; imported groups are seeded.

Render Settings default Copy + activate uses public GetClone(NO_HIERARCHY),
InsertRenderDataLast and SetActiveRenderData. Existing Output/Save/frame values
and VideoPost branches are SDK cloned, source active bit has BITS Undo before
NEWOBJ publication. Detached copies/VP/tags are cleaned on failure; publication
rollback restores previous active profile. Current mode retains old in-place
behavior. Analyze never inserts a copy. Inherited RenderData and Take behavior,
Undo/Redo/activation/clone branches require explicit host acceptance.


## Отдельная Triplanar (source only)

Image Texture сохраняет прежний интерфейс, filename/color/alpha/UV Context и
пять wire-параметров с Vector socket=6. Projection/Blend в неё не добавляются.
Авторская схема: `Image Texture.Color → Triplanar.Image X → Material.Base Color`.
При Same Image OFF подключаются дополнительные Image Texture к Image Y/Z.
Triplanar ищется как `Triplanar [Cyclex]` в категории Cyclex Texture. В data _info
обязательны classification=node и org.cinecycles.nodes.descriptionprocessor;
GUI menu category и localized net.maxon.object.base.name описываются отдельно.

Triplanar (`org.cinecycles.node.triplanar`) — авторский macro поверх native
Mapping/Vector Transform/Math/Image Texture/Mix Color. Same Image On Each Axis
использует Image X трижды, иначе используются независимые X/Y/Z. Поддержанные
texture/color цепи захватываются заново для каждой оси; координаты image и
процедурных текстур переопределяются проекцией. Собственный UV Context
этих текстур не накладывается повторно внутри Triplanar. Цветовое пространство, фильтрация,
extension и alpha проходят обычным image reader. Constants тоже поддержаны.

Scale задаёт частоту, Offset — сдвиг после Scale/Rotation, Rotation — XYZ Euler
в градусах (Rz*Ry*Rx). Scale/Offset/Rotation доступны как vector inputs; нулевые компоненты
константного масштаба отклоняются. World Space Unit задаётся в сантиметрах:
worker Position (метры) умножается на 100/unit, затем применяется Mapping.
При unit=1, scale=.01 период составляет 100 см. Object использует native
world-to-object point/normal transform; World сохраняет мировую систему.
Reference Object разрешается по точному уникальному имени в текущем документе;
Manual Reference хранит Position (см), Rotation (градусы), Scale. Для reference
point применяется inverse frame, для нормали — inverse transpose. Матрица
опорного объекта включена в stamp; чтение документа только main/noDraw.
Переименование объекта требует обновить имя в ноде.

Нормали после перехода в выбранное пространство проходят normal Mapping с теми
же Scale/Rotation. Из abs(normal), нормализованной по сумме XYZ, строятся веса:
`w_i = pow(max((n_i - max(n) + width) / width, 0), curve)`, затем нормируются.
`width=max(Blend Amount, 1e-6)`, curve ограничена .01..64. Amount=0 выбирает
доминирующую ось; при равенстве веса равны. Это контракт macro, не точное
воспроизведение математической кривой Redshift или native Box Blend.
Разворот противоположных граней повторяет ориентацию Cycles Box; C4D/OIIO
row conversion применяется один раз к image UV. Выход — Color; tangent normal
maps не получают автоматического triplanar reorientation.

Wire MaterialDesc остаётся v6. Старый ImageTexture (пять параметров, Vector=6)
не менялся. Внутренние appended типы: ImageTextureProjected (params 1..5 прежние,
projection Word=6, blend Scalar=7, Vector link=8; сохранён в worker, но не
выводится в авторский Image Texture), VectorTransform,
TextureCoordinate, SeparateXYZ, CombineXYZ, MappingTyped. Все требуют
MaterialNodes>=10; парсер capabilities поддерживает многозначный уровень.
Старый worker получает ранний отказ capability вместо несовместимого графа.
Сохраняются общие bounds 255 nodes/1024 links; слишком большой macro даёт
адресный отказ. Ядро/SDK/third_party не изменены.

Превью ноды использует условную XY-плоскость и единичный world/object frame.
Reference Object вне main/noDraw недоступен для thumbnail и даёт диагностику.
Native viewport texture exchange не содержит frame поверхности: spatial graph
отклоняется, сохраняется штатный fallback. IPR/Final используют native Cycles
surface coordinates. Сборка и runtime-поведение новой реализации не проверены.

Описание полей на референсе сопоставлено с [Maxon TriPlanar Inputs](https://help.maxon.net/c4d/en-us/Content/html/COM_REDSHIFT3D_REDSHIFT4C4D_NODES_CORE_TRIPLANAR-NET_MAXON_NODE_BASE_GROUP_INPUTS.html).
Reference здесь — выбранный frame, без Redshift Object Tag/rest-position snapshot.
Image Y/Z и reference-поля в текущем native UI остаются видимыми: capture
использует их по Same Image / Reference Mode, динамическое enabling не подключено.
