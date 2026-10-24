# Cinecycles: отзывчивость Preview и следующий этап шейдинга

## Кандидатная сборка Preview

Подготовлена отдельно от установленной версии; новая DLL пока не загружена в Cinema.

- Готовые `OcioConverter::TransformColors` и `BasicTransformColors` SDK Maxon обрабатывают строку целиком. Вместо 2×width×height OCIO-вызовов выполняется 2×height. Порядок преобразований scene-linear → rendering → view сохранён; приближённый LUT не используется.
- Преобразователь OCIO создаётся один раз на снимок сцены и освобождается до удаления клона. Ранее Init вызывался для каждого публикуемого кадра без освобождения полученного объекта.
- Фоновая копия пикселей выполняется до блокировки. Под блокировкой только обмен владельцами массивов и флаг готовности. Цвет и SDK/UI вызываются после её снятия.
- Два BaseBitmap переиспользуются. После полной успешной конвертации меняется владелец через штатные AutoAlloc::Disconnect/Assign; полное CopyTo и повторное выделение bitmap на каждый кадр исключены. Последний исправный кадр сохраняется при ошибке.
- Финальный кадр не преобразуется повторно, если уже был показан через промежуточное обновление.
- Preview scale Full/½/¼/⅛ уменьшает вычисляемые размеры кадра. При делении обеих сторон на 2 пикселей в 4 раза меньше; это не обещание четырёхкратного ускорения времени. Default Full сохраняет прежнее качество.
- Журнал одного запуска показывает clone/export/first-frame/max-display в миллисекундах. В first-frame входит ожидание UI и преобразование; это задержка первого отображения, а не чистое время tracing.

Проверки: чистая сборка SDK2026.3 без предупреждений, shared CTest3/3 PASS. Изменены только Preview и документация; IPC/worker/schema не менялись. Замеры ускорения, визуальное сравнение цвета и UI/Stop новой версии требуют загрузки DLL внутри C4D. Standalone тесты не подтверждают эти изменения UI.

Проверка после установки: на сохранённой копии одной сцены сравнить одинаковые CPU/OptiX, samples, размер и цветовое управление. Отдельно Full и ½. Измерить 5 запусков, медиану и максимальный display; исключить первый прогрев из сравнения. Проверить Stop во время рендера, ожидания Live и перемещения объектов; переключение документа, закрытие панели, ошибку worker и повторный Start. Проверить OCIO и classic, в том числе значения HDR/отрицательные, на визуальное совпадение с прежним transform. Проверить 640/2048 и разные пропорции кадра. Оригинальную сцену не перезаписывать.

Полный экспорт/новый процесс Cycles после правок пока сохраняются. Этот срез ускоряет выдачу изображения и позволяет снизить стоимость preview; он не реализует reuse GPU/session или обновления отдельных объектов.

## Штатный Phong-tag: определённый путь реализации

Использовать существующий Phong-tag Cinema; отдельный дублирующий тег Cinecycles не создавать. Это геометрические нормали для сглаживания, а не отдельный Phong BSDF.

1. Адаптировать готовый LuxC4D `src/luxapiconverter.cpp::convertAndCacheObject`, SHA7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164: `PolygonObject::CreatePhongNormals()`. По SDK2026.3 это 4 нормали на полигон; память принадлежит вызывающему и освобождается DeleteMem. Углы и разрывы сглаживания должен вычислять C4D, а не новый алгоритм Cinecycles. Отдельно проверить приоритет явного NormalTag; не утверждать, что CreatePhongNormals автоматически покрывает его.
2. Сериализовать нормали углов треугольника, а не одну усреднённую нормаль на точку. При триангуляции quad и перестановке winding переставлять те же corner-индексы. Нормали переводить inverse-transpose мировой линейной матрицы с нормализацией; вырожденную матрицу отклонять. Сверить знак с существующим Lux winding и проверить зеркальные/неравномерные масштабы.
3. Адаптировать готовый Blender→Cycles `intern/cycles/blender/mesh.cpp` SHA3894a0daa57f61a2c73c20156ef50817c1808170: `ATTR_STD_CORNER_NORMAL`, `packed_normal`, три записи на треугольник. Этот интерфейс уже есть в закреплённом Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604. Не требуется дублировать вершины ради жёстких рёбер. Для поверхностей без сглаживания сохранять flat shading; одного smooth=true без передачи разрывов недостаточно.
4. Добавить согласуемую возможность IPC и проверяемое расширение снимка; старый worker обязан объяснимо отказаться от сглаженных данных. Проверять размер, числа/диапазоны, индексы и атомарный отказ до выделений. Старые схемы не менять.

Приёмка: сфера с/без тега, куб с лимитом угла и без него, разорванные рёбра, quad→tri, NormalTag, cache/generator/instance, зеркальный и неравномерный scale. CPU/OptiX должны сохранять одинаковые сглаженные и жёсткие границы. C4D2026/2027 проверяются отдельно. Пока это план: Phong экспорт не включён в текущий кандидат.

## Шейдеры: порядок следующего среза

Сначала исправить нынешнее ограничение одного общего diffuse-цвета: таблица материалов и material-index на треугольник, сохранение наследования TextureTag и назначений через polygon selections. Повторно использовать LuxC4D exporter/material selection; исходные материалы документа не заменять.

После этого использовать готовые ShaderGraph/DiffuseBsdfNode/PrincipledBsdfNode Cycles. Legacy diffuse остаётся совместимым; Principled подключать только для явно поддержанных параметров. Первым отображаемым подмножеством выбрать base color, один поддержанный слой отражения с roughness/IOR, затем emission. Неподдержанные слои/узлы сообщать явно; не выдавать approximation за полную конвертацию.

Для чтения graph/портов и asset-текстур вернуться к renderEngine (прямое поручение пользователя), ревизия64e28354ab6324d4832317968c2a4484dc49e800. Конкретные блоки, MIT-декларация и ограничения уже записаны в REUSE_MAP. UV, цветовые пространства карт, alpha, bump/normal и отдельный редактор узлов — следующие самостоятельные этапы, не часть текущей оптимизации.

## Источники и лицензии

Собственный код Cinecycles остаётся GPL-3.0-or-later (GNU GPL v3 или более поздняя версия). Заимствования сохраняют собственные уведомления. Для PrevizRender пока использованы только принципы; разрешение на перенос собственного кода приложения не найдено, выбор GPL для Cinecycles его не заменяет.

Ускорение использует готовые публичные SDK2026.3 `c4d_shader.h`, `ge_autoptr.h` и пример Maxon `examples_ocio.cpp` из Cinema-4D-Cpp-API-Examples SHA55bd2ff16df7e4ade24c5aed9aba8433dbfb5432. SDK и upstream не изменялись. Буфер/синхронизация/тайминги — собственная адаптация Cinecycles.

## Build2026.10.23.02 — Phong/Clay candidate, not installed

User confirmed Phong-related darkening. Fixed two source paths: SDK face-normal
reference now aligns transformed Phong/NormalTag normals with emitted winding,
including mirrors; worker fills flat corners with geometric normals when a mixed
mesh has ATTR_STD_CORNER_NORMAL. Priorities and authored corner differences retained.

Added Clay render ON/OFF button, default OFF. ExportOptions.clay overrides all
geometry assignments with linear0.8 diffuse / zero emission before material and
selection validation. No document/prefs/material edits. Existing light/camera/
normal behavior preserved. Reuses Scale's cancel/join/coalesced restart; Stop clears
restart and disables the button until completion. VideoPost defaults remain non-Clay.
No IPC/schema change. Header build ID2026.10.23.02.

SDK2026.3 plugin build PASS, no project warnings in output. Matching native worker
build PASS, candidate cinecycles_worker_phong-clay.exe. Focused black-box mixed-normal
fixture: prior installed worker FAIL relative L1=0.5000110498893544; candidate CPU
PASS L1=0, OptiX PASS L1=1.0003473519231812e-7. Two frames per backend, existing
test_worker IPC client reused. Initial sandbox run could not connect to the named
pipe; actual scoped native checks ran successfully outside that restriction.
No full suite, no live Cinema requests, no host/UI/exporter runtime PASS claimed.

Cinema was running PID102440 during preparation: installed plugin and default
worker hashes remain the build2026.10.23.01 values. Only build outputs and sources
changed. Staged matching plugin/resources/worker plus manifest, rollback originals
in build/backups/source-before-phong-clay-2026.10.23.02. Update both after Cinema
is closed; never modify installation/prefs/other plugins or auto-launch Cinema.

Manual next check: one scene with the same objects with/without Phong, explicit
NormalTag/hard edge, negative and nonuniform scale; Clay on/off while active and
Stop during pending restart. Export orientation, UI responsiveness and C4D2026/2027
host behavior remain unverified. Then shared PBR -> Cycles Principled, bounded
Redshift StandardMaterial adapter, UV/image textures and separate OpenPBR reader.

## Build2026.10.23.03 — own Principled material candidate, not installed

User confirmed installed .02 Phong and Clay working in C4D; this overrides the
earlier pending-host note for those reported behaviors (not a complete SDK matrix).
User clarified that authoring must not require buying or installing Redshift.
Own native Cinecycles Node Space now takes priority; RS/OpenPBR conversion optional
later. See ADR0007 for exact scope/contract.

Implemented Cinecycles > Materials > Cinecycles Principled, ordinary C4D node
material, own registered JSON descriptions, native Node Editor/AM data and Undo.
Nine real inputs; native viewport approximation and fast color swatches (sphere
previews not implemented). Uniform parameter export to ready Cycles Principled
node through schema5/feature128. Preserves native uniform Standard/Clay/material
slots/Phong. Rejects unsupported linked inputs and other node spaces explicitly.
No RS API/asset/license/render calls; no conversion or edits of existing materials.

SDK2026.3 plugin built warning-free after correcting version/API differences from
the public Maxon example; matching worker built. Shared unit3/3 PASS. Small real
worker checks6 PASS (CPU dielectric/metal/roughness/emission, OptiX, feature refusal).
Exact C++ client progressive schema5 PASS; old .02 worker refusal PASS. No full
legacy suite or live Cinema requests. Node Space/UI/Save/Undo and host2026/2027
behavior remain UNVERIFIED. Installed .02 binaries unchanged, hashes checked.

Candidate .03 staged with matching worker, full res/nodes, original Apache notices,
manifest and package. Cinema was running PID101460; no install, launch, kill or
prefs/installation changes. User must close Cinema before scoped update. Temporary
development plugin command IDs still require official allocation before publishing.

Next: short user check of menu/material creation, Node Editor/AM, assignment and
live scalar changes, save/reopen/Undo and Clay; then UV/image texture graph using
ready Cycles nodes and Maxon examples. Add optional RS/OpenPBR converter after own
authoring works independently. P0 persistent session/geometry deltas still pending.

## Build 2026.10.23.04 — Material Manager creation and degenerate Phong geometry

User reported Invalid evaluated surface normal and requested material creation in
Material Manager > Create. Read-only live C4D 2027 inspection found Monstera
Deliciosa: 11656 triangles, 2201 with zero world-space area. All 28365 corners
of its surviving 9455 triangles had valid Phong normals. Four other evaluated
meshes (13199 triangles) had valid areas/normals. Scene was not modified.

Exporter now computes geometric Ng from the actual emitted winding before corner
normal access, skips zero-area triangles (even with distinct point indices), and
falls back to normalized Ng only for invalid corners on a valid surface. Existing
SDK Phong/NormalTag values, winding/mirror correction, material indices and all
other valid corners are retained. Non-finite area still fails with object/face
context. No worker/schema/BSDF change. Cycles Triangle::compute_normal is the
existing reference; normal evaluation remains SDK CreatePhongNormals/NormalTag.

Reused existing Maxon menu registration and material command. Live resource IDs
M_MATERIAL_MANAGER / IDS_MATERIAL_MANAGER_FILE identify Materials > Create;
Cinecycles submenu inserts once, containing Cinecycles Principled. Top Cinecycles
menu remains available. No menu layout/prefs files edited.

SDK2026.3 Release build PASS, no warnings. Focused live geometry diagnosis and
diff whitespace check PASS. No broad repeated worker tests (worker unchanged).
New DLL staged, NOT INSTALLED; Cinema is running. User must close it before
replacement. Host new-menu/render verification and C4D2026 check remain pending.

## Build 2026.10.23.05 — large scene transport; .04 normals/menu retained

Installed binary at diagnosis was still .03 (SHA 2cc0c97d25f3b985f4e972b3605ba97133b3ecd54f83c755a317ba290f49d407).
Thus repeated Invalid evaluated surface normal was from the old exporter; .04 was
staged only. No active document was available for a new scene census this turn.
.05 retains .04's zero-area rejection, Ng fallback for invalid surviving corners,
and Material Manager > Create > Cinecycles > Cinecycles Principled.

Removed prototype 1,000,000 point/triangle cap and faces*2 pre-estimate. Exporter
counts actual emitted triangles and bounds serialized data with a shared 256 MiB
snapshot budget. Decoder validates 64-bit byte extents before allocation. New
optional feature 1<<8 carries large scene snapshots through an immutable Windows
mapping. Control packets remain limited to 16 MiB. Client first negotiates support;
old worker returns UnsupportedFeature before mapping/send. Small snapshots retain
the prior inline path. Mapping lifetime/cleanup reuse existing Win32 frame transport
patterns. Rendering, mesh build, BSDF and core Cycles sources remain unchanged.

Ready references inspected: SDK2026.3 CreatePhongNormals/CalcFaceNormal and Blender
intern/cycles/blender/mesh.cpp corner-normal/native-triangle mapping. Existing Lux
Hierarchy stays. c4d_shader_introspect remains a material/port data reference, not a
geometry transport implementation. New scene envelope glue is own GPL3+ code.
See ADR0008 for negotiated descriptor/ownership/bounds.

Verification: plugin SDK2026.3 and worker builds PASS without warnings; shared unit
3/3 PASS including >1M vertices/triangles and truncation. Exact C++ client rendered
1,065,800 triangles / 534,361 points (66,097,380 snapshot bytes) on CPU, PASS. Large
progressive cancellation PASS, old .03 worker refusal PASS, small inline schema5
progressive render PASS. Seven malformed/unnegotiated/unavailable mapping cases
PASS. First test attempt in restricted environment could not launch worker;
approved standalone retry passed. No GUI/CLI Cinema launch, scene mutation, or
full repeated renderer suite. Host scene/menu verification remains pending.

Candidate staged, not yet installed at this entry. Next: scoped plugin+worker
replacement with previous hashes guarded and backups, user manual check in C4D.
Persistent Cycles session, geometry deltas/instancing and faster main-thread export
remain future work; 256 MiB is a bounded snapshot budget, not unlimited geometry.

## Build 2026.10.23.06 — connected constants and viewport error isolation

User confirmed progress with .05, but connecting Color to Base Color triggered the
blanket connected-input rejection and reported a frozen/empty native viewport,
including after closing/reopening the document. Read-only inspection of the live
user graph confirmed SDK effective Base Color correctly resolved the connection:
(0.04490261524915695, 0.005140915047377348, 0.0015098644653335214). The Color node
output is ColorA; SDK propagated/converts to Color at the Principled input.

Removed the blanket wire rejection. Reuse GraphNode::GetEffectivePortValue<T>()
for direct values and SDK-resolvable constant node connections, per SDK graph.h
1820-1850 and official Maxon viewport example. Missing/nonconstant values still
produce an explicit render-export error; no fake texture evaluation or manual
shader implementation. Worker/schema/BSDF unchanged.

MaterialViewport::GetMaterialParameters previously propagated the same ReadNode
error to Cinema's viewport exchange. Adapted the official Maxon
NodeSpaceViewportMaterialExample::GetMaterialParameters iferr handler to return
MaterialExchangeInterface::LoadMaterialDefaults(_type) on failure (without demo
DbgStop). This isolates transient/unsupported graph errors from viewport material
queries. MaterialSwatch initialization also returns a safe bounded neutral swatch
on graph errors. Export stays strict. This is a concrete fault in the viewport
error path; it is not yet proof that it is the sole cause of the reported persistent
viewport freeze. User must check close/reopen and redraw after loading .06.

SDK2026.3 Release build PASS without warnings; diff check PASS. Live graph read
verified connected effective value, not new-DLL rendering. No repeated worker
suite: transport/shading unchanged. No edits to working scene/materials, no Cinema
launch or restart. Candidate staged; installation deferred while Cinema runs.
Retains .05 large-scene transport, .04 normal fix and material-creation menu.

## 2026.10.23.07 SOURCE ONLY — native Area, Render Settings dimensions, IPR scheduling

User requested Area Light using native C4D controls, removal of Preview Width,
Blender-based responsiveness improvements, and reported material color range error.
Source changes prepared; NOT built, NOT tested, NOT installed. Explicit user
permission is required before any new build/testing; installed .06 remains intact.

Native Olight Area Rectangle/Disc maps to existing Cycles AreaLight, using C4D
color/brightness, native dimensions, transform and Show in Render. Disc uses native
Size X as diameter (LuxC4D reference); object X/Y scale can make an ellipse. Existing
Cycles multiplier applies; new native tag angle CC_LIGHT_SPREAD is area-only,
default pi. Omni radius is Omni-only. Other volumetric/object/line area shapes,
Spot/Sun and full native lighting equivalence remain unsupported. Photometric
energy calibration and direction must be checked in host; current numeric energy
convention follows existing Omni bridge. No custom light object or emitter mesh.

Schema6 extends light stride 28->84 bytes: legacy pos/strength/radius at 0..27,
type u32 at28, unit basis u/v/normal float3 at32/44/56, sizeU/V/spread float at68/72/76,
visible u32 at80. Schema5 material stride52 and corner normals retained. HELLO flag
1<<9 required in addition to Principled support, old worker refused before send.
Mapped scenes from .05 remain supported. Decoder checks lengths/types/finite unit
basis/sizes/spread/visibility; reference-based area adapter uses ready Cycles class.

Width widget removed. Preview reads both RDATA_XRES/YRES divided by Preview scale;
shared 16-megapixel frame bound retained with actionable message. Native non-square
pixel aspect remains unsupported by scene bridge.

IPR Publish uses TryAcquireSRWLockExclusive, deferring a busy frame (Blender draw
try_lock principle). Replaced indefinitely renewed 350ms quiet debounce with 80ms
quiet interval or 150ms since first pending edit, after current worker joins.
This cannot prove live updates inside a C4D modal mouse drag: native dialog timers
may be delayed. Full clone/export and worker startup remain and can dominate.
Blender's decisive path uses persistent Session, sync_recalc, ready_to_reset,
scene mutex try_lock, Session::reset/start and set_navigating. Persistent worker,
transform/camera delta messages and a safe host update hook remain next work.
No viewport/document API calls are moved into a worker thread.

Material export now validates finite bounded values before limiting linear
reflectance to [0,1] and negative emission channels to zero; HDR emission retained.
This handles out-of-gamut OCIO channels/overbright reflectance without aborting,
but the screenshot's exact source material was not inspected and cause is not
confirmed. Clipping alters out-of-range colors; NaN/Inf still fail with material name.

References read locally: SDK olight.h, LuxC4D area shape export, pinned Blender
intern/cycles/blender/light.cpp and session.cpp, pinned Cycles scene/light.h/.cpp.
Prepared focused schema6 unit cases and worker Rectangle/Disc/refusal harness; none
executed. Build number in source .07 is a candidate, not an installed binary.

## 2026.10.23.08 — persistent IPR source candidate

.07 was subsequently built/installed and the user confirmed it works. Next source
candidate removes worker recreation for ordinary Live IPR edits and selects the
ready Cycles viewport scheduler (early display interval ~0.1s, versus background
1-2s; this is scheduler policy, not measured end-to-end latency). Camera/light-only
worker updates preserve mesh; stable topology uses native BVH update. Main-thread
capture still clones/exports the full scene. Native editor-move notifications and
first-frame backpressure supplement timer scheduling. See
[ADR0009](adr/0009-persistent-ipr.md) for ownership and pending tests.
No .08 build/tests/install yet; ask the user first.
## .09: подготовлен кеш захвата (ещё не собран)

Камера, штатный свет, поддерживаемые трансформации и текущие параметры
шейдеров могут использовать уже вычисленную геометрию без GetClone/Hierarchy.Run.
Материалы получают стабильные слоты по исходному материалу. Нормали при
трансформациях преобразуются обратной транспонированной матрицей.
Условия допуска, ограничения и проверки: `adr/0010-preview-capture-cache.md`.
Передача полного снимка пока остаётся; компактные обновления IPC — следующий
этап. Скорость и корректность в C4D ещё не проверены. Нужны разрешение на сборку
и показ пользователю всех визуальных результатов.
