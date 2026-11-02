# Карта повторного использования

## 2026-11-02 — Cyclex authoring

SDK2026.3 node_spaces.h native IMAGENODEASSETID / ImageNodePortTuple handles
editor drop, connection/Undo and notifications. Existing attributed Maxon
description database/NodeSpace lifecycle, image URL cache, IPR graph reader and
viewport exchange/provider are reused. Public assets.h BuiltinAssetLoadersNew
and CategoryAssetInterface supply a module-owned category; no browser or
user database is implemented. New glue maps existing ports, adds service Int
ports, filters unsupported syntax and provides category metadata. Presentation
changes retain all existing technical IDs/paths.
[Checkpoint](CYCLEX_AUTHORING_CHECKPOINT.md).

## 2026-11-01 — particle review fixes

Готовые Cycles PointCloud::resize/get_shader/tag_update, named typed AttributeSet,
packed_float3 и Blender intern/cycles/blender/pointcloud.cpp. SDK2026.3 public
ParticleGroupObject ...R accessors (positions эквивалентны GetPointR; optional
channel count=0 — не выделен). Материал/visibility и scene lifetime используют
существующие LuxC4D-derived Inheritance/MaterialId и общие IPR/Final/ACK/mailbox.
Новый glue необходим для C4D→worker сериализации ParticleSetDesc v1, bit31,
диагностики и лимитов: у готового Cycles нет C4D/IPC адаптера.
[Объём/ограничения](PARTICLES_REVIEW_FIXES_2026_11_01.md).

## .45 — converter panel

Готовые Maxon GeDialog ASYNC/RestoreLayout из текущих Preview/Feedback,
SDK2026.3 example.main gedialog_gadgets AddRadioGroup/AddChild и существующие
converter Plan/Fill/GatherTags/Undo. Новый glue: modeless ownership, выбор
активного документа на событие, Result mapping/публикация. Без нового reader
или toolkit. [Границы](CONVERTER45_PANEL.md).


## .45 P0 CUDA — observation и first-error policy

Reuse существующих worker CSV, protocol Error1024/Feedback, Cycles Session::wait/
Device error, Preview lifecycle/main-thread event. Public CUEW PCI identity и
опциональный готовый NVIDIA NVML (System32, driver/device memory); не собственный
GPU monitor и не новый barrier. New glue: bounded ring128/last20, JSON отчёт,
first-error latch и UI invalidation. Vendor/SDK/protocol не меняются.
[Объём/пределы](CUDA45_DIAGNOSTICS.md). V1/bridge RS-only viewport остаётся отменённым.


## .44 — сохраняемые связи, готовый reader и RS exchange boundary

Reuse существующего Plan/Expression, ColorAdjust identity/Mix/Multiply/Image
Alpha, Portable connected-root pruning и converter Undo/copy/reassignment.
Generic links: публичные GraphNode connections и native shader links, а не
поиск первого Bitmap. Source-only labels/recovery roots — собственный glue.
RS wrappers: фактические port IDs MCP и reference AddSprite в MatConverters/
DunHouGo--renderEngine/Redshift/material.py; чужой код не исполнялся/не копировался.
V1a использует SDK2026.3 NodeSpaceHelpers/GetNodeSpaceData, Class.Create,
MaterialExchangeInterface и DataDictionaryObjectClass, существующий Feedback.
Новый decoder/растеризатор/worker protocol не создаётся. [Границы](MATERIAL_LINKS44_CHECKPOINT.md).

## Viewport V0 — diagnostic-first, 2026-10-31

Public SDK2026.3 NodeSpaceHelpersInterface::GetNodeSpaceData, NodeMaterial graph/
end/solo accessors, MaterialExchangeInterface/PackedMaterialParameter and existing
PreviewImageProvider lifecycle. Reuse current GeDialog/MessageData/Feedback queue
and menu insertion; no second renderer/decoder, bridge asset or RS class hooks.
Own bounded metadata/trace glue only. RS delegation remains an unexecuted V1
experiment; SDK example.nodes observer is reserved for conditional V2, not copied
or activated speculatively. [Evidence/gates](VIEWPORT_V0_CHECKPOINT.md).

## Object transform tolerance .43 — source preparation

Reuse exact shared ValidScalar and existing SurfaceNode/Object tombstone,
stable IDs and complete reappearance path. No matrix inversion workaround,
worker validation relaxation, scene mutation or new normal/mesh kernel.
SDK GetMg/GetMl cache inspection only. [Evidence](TRANSFORM43_CHECKPOINT.md).


## Missing image assets .42 — source only

Reuse SDK AssetInterface dependency/scope parsing, repository null lookup and
UrlFileCache inside existing asynchronous resolver. Reuse own graph consumer
defaults, foreign reader per-image fallback and Feedback snapshots/recovery.
No second loader, baking, shader kernel, source graph rewrite or filesystem guess.
[Evidence and acceptance](ASSET_IMAGE42_FIX.md).


## Cycles 4D manual — functional reference, 2026-10-30

[Review/local archive](CYCLES4D_MANUAL_REVIEW.md). Public INSYDIUM documentation
is a feature/workflow reference, not open source adapter code. Keep local with
copyright/URL/hash manifest. Implementation remains public SDK and pinned
Cycles/Blender/LuxC4D; reuse present viewport39 and binding/reader/Feedback paths.
Prioritize normal/UV passes, unambiguous tag coordinates, viewport, decal preset,
then PLAN-17 IES/World/units. Old UI/engine limitations need current API checks.


## .42 Office source fixes — compile/host pending

Use LuxPlanarMapping's centered axes/offset convention with existing binding-v2
matrices, pinned Cycles TextureCoordinate/Object + VectorMath/CombineXYZ/Mapping
and public transform_inverse. Kernel closure RGB-domain handling stays in Cycles.
Reuse shared neutral Plan/Mix/Multiply/Add for RS Color Layer and converter Undo/
backup/publication; no evaluator, pixel decoder, custom BSDF or vendor changes.
RS public port facts checked against installed resources, renderEngine, Poliigon
and TexToMatO references; foreign Python was not copied/executed.
[Exact files, limits and acceptance](OFFICE_MATERIALS42_FIXES.md).


## .42 L0 — source ready, compile/host pending

Reuse current IPC handshake/control thread, main Feedback queue/JSONL, stable
binding and incremental entity registries, LuxC4D GetParameter adapter and public
SDK descriptions/GeData. The new glue is bounded diagnostic serialization,
owned path labels and source/translated value reporting; no second scene reader.
Use pinned Cycles OIIOImageLoader virtual API and ImageManager handle ownership:
thin return-value observer, no replacement decoder, color pipeline or shader.
CCSycles/RhinoCycles C# logger references were inspected; they are not this
pinned C++ loader's per-resource failure hook. Blender light sync is the L1 base.
renderEngine is API/port evidence, no unlicensed code copied. rtow4d source not
located by this pass; do not claim reuse. Vendor repos unchanged.
[Evidence and pending acceptance](LIGHTS_L0_CHECKPOINT.md).


## .41: material reader corrections — installed, host pending

Release exit0, 1 attempt(s); 22 runtime hashes verified, only DLL replaced.
Worker unchanged, no tests/host/worker/render launched. [Build/backup](BUILD_2026_10_29_41.md).

Reuse existing RsConstant/RsWeight, neutral Plan, ReadRsNormal/NormalMap+Bump and
SourceImageReference/GenerateTexturePath. No new shader/node evaluator, source
scene conversion, worker kernel, protocol or vendor edit. Public SDK typed Int64
matches the observed RS enum. [Checkpoint](MATERIAL_READER41_CHECKPOINT.md).

## .40: per-entity tolerance, shared diagnostics and image identity — installed, host pending

Release exit0, 1 attempt(s); 22 runtime hashes verified, only DLL replaced.
Worker unchanged, no tests/host/worker/render launched. [Build/backup](BUILD_2026_10_29_40.md).

Reuse existing LuxC4D/SDK Exporter::Do and public light shape enums, native
incremental Light record/tombstone/camera auto-light and generated-light registry.
New glue only classifies known capability refusals, keeps skip/restore state and
publishes existing Feedback. No guessed Area approximation or new emitter kernel.
SDK GenerateTexturePath already normalizes inventory; the same helper now owns
status identity. Portable's existing pruning determines which maps are connected.
Original user RS/C4D data and all reference SDK/LuxC4D/Cycles/Blender sources remain
unchanged. [Checkpoint and pending checks](SCENE_TOLERANCE40_CHECKPOINT.md).

## .39: native viewport texture exchange, Phong and Layer Mask — installed, host pending

Release exit0, 2 попытки; 22 runtime-хэша сверены. Worker прежний, тесты/host
не запускались. [Установка/логи/backup](BUILD_2026_10_29_39.md).

Ready Maxon `nodespaceviewportmaterial_impl` + `viewporttextureprovider_impl`
provide lifecycle/bundle/iteration; ImageTexture/GetPixelHandler/UrlFileCache
provide decoding, profile conversion, pinned resources and image formats.
Reuse our GraphCapture/portable subset for the immutable input snapshot rather
than adding another C4D graph reader. The necessary new glue is bounded UV
sampling/composition into native viewport channels; SDK has no direct evaluator
for our Cycles portable graph. No alternate renderer, C# wrapper, hidden material
or render loop. LuxC4D CreatePhongNormals and native geometry remain in place.
Layer Mask extends the common reader with existing expression Multiply, so IPR
and converter share semantics. Cycles worker/kernel/ImageManager stay unchanged.
First attached note's fallback-material/CCycles/overlay rewrite was not adopted;
the second note's public Maxon exchange path matches the existing architecture.
[Evidence, limits, exact sources and NOT RUN checklist](VIEWPORT_TEXTURES_CHECKPOINT.md).

## .38: общий PBR reader, native containers, Feedback, camera — source only

Готовые public Maxon MaterialExport/StandardSurface defaults, ReflectionLayer,
Layer Shader API и stored graph values/links; LuxC4D GetParameter/screen-window;
Blender/Cycles aperture/viewplane/node API; готовые ImageManager, Mapping,
Principled/NormalMap/Bump/Mix/VectorMath. Для Feedback — штатные GeDialog,
MessageData, clipboard и SpecialEventAdd. CCSycles camera API сверена, не копировалась.

Собственный необходимый glue: нейтральный Plan/expression adapter, предупреждения,
fixed IPC fields/capabilities/BuildInfo и journal UI. Runtime не создаёт C4D графов.
MatConverters использован для сверки public asset/port IDs; vendor scripts не
копировались и не выполнялись. [Полный срез](NATIVE_PBR38_CHECKPOINT.md).

## .37: UV, materials and editor camera — source only

Uses public SDK graph modification stamps and standard camera DescIDs, existing
LuxC4D parameter getters/scene resolver, SurfaceNode/BindingFields, and native Cycles
Mapping/NormalMap/Bump/ImageManager. No alternative renderer, sampler or IPC backend.
Five local collection roots were inventoried; CV-ConvertToPBR/AR/TexToMatO inspected
for public API/design facts only. No third-party scripts were copied or executed.
Our optional filename classifier is bounded glue; existing exporter results win,
unknown/ambiguous files stay loose, approximations never replace source assignments.
[Sources, limits and evidence](IPR_UV_CAMERA37_CHECKPOINT.md).

## Стабилизация .35 — публичные SDK барьеры (исходники)

Переиспользованы StopDrawViewsThread, StopAllThreads, non-draw main-thread check,
GetDirty/GetHDirty, EventAdd(NO_PREPARE_SCENE), матрицы SDK и существующие
CacheTree/SurfaceNode/LightFields/MoData. Нет нового рендер-цикла, IPC, geometry
kernel или второй копии экспортёра. Свой glue разделяет контексты motion/data и
использует прежний mailbox. [Инцидент и границы доказательств](CRASH_2026_10_28_33.md).
Сборка/host/автоматические тесты не выполнялись.

## Фактическая адаптация .34 — M8a (только исходники)

Mix/Math/closures/Transparent и Coverage используют готовые Cycles
MixNode/MathNode/MixClosureNode/TransparentBsdfNode/ImageTextureNode, без нового
kernel/семплера/BSDF. Coverage — native IGNORE alpha + Extension/фильтр; ImageManager
продолжает владеть картами. В Maxon используются существующий ресурсный процессор,
GraphModelHelper/типизированные порты и приоритет MATERIALENDNODEIDS. Своя часть —
allowlist/IPC и обход графа с несколькими B/C Surface. Blender/CCSycles сверены по
аналогичным node mappings, их host API не переносятся. LuxC4D projection path
сохраняется для M4b, этот срез его не заменяет. [Границы .34](NODE_DECALS34_CHECKPOINT.md).
Сборка и автоматические/визуальные проверки не выполнялись.

## Выпуск .33 — 2026-10-28

[Общая пара собрана и установлена](BUILD_2026_10_28_33.md); 22 хэша сверены.
Ни автоматические тесты, ни Cinema/worker не запускались. Ниже — история подготовки.

## Фактическая адаптация .33 — конвертер материалов (исходники)

Публичный Maxon SDK MaterialExportInterface и готовый C++ пример MaterialExportCommand
дают выбор exporter/mapping и Standard Surface/ImageReference. Используем его вместо
нового обхода приватных портов каждого renderer. Графы/Undo/меню — существующие
NodesLib/GraphTransaction/GeDialog и документный SDK. Shader arithmetic/splitting —
готовые Cycles SeparateColorNode и VectorMathNode MULTIPLY_ADD, без разрезания карт,
нового ядра, Python-зависимостей и отдельного material backend.

Из 13 скачанных источников изучены таблицы ролей/портов renderEngine/TexToMatO,
legacy JV/AR scripts, Daz/MMD и glTF packing fal. Код без подтверждённой лицензии и
FabLink с ограничительной лицензией не копируется. Скачать исходники не означает
получить пригодный современный универсальный converter. Точные SHA/файлы/выводы:
[AUDIT.md](../../MatConverters/AUDIT.md). Собственная часть — ограниченный typed
адаптер обменного описания в B/C, отчёт пропусков, options/Undo и IPC allowlist.
[Статус .33](MATERIAL_CONVERTER33_CHECKPOINT.md): не собрана/не проверена в host.

## Фактическая адаптация .32 — M6a/M7

Подключены к исходникам B/C готовые Cycles MappingNode, AttributeNode,
NormalMapNode, BumpNode и автоматический MikkTSpace из Mesh::update_tangents.
Сверены Blender shader.cpp и соответствующие CCSycles ShaderNodes; используется
закреплённый native backend, C#/Blender API в Cinema не переносятся. Тип Context
и порты — публичный Maxon datatype/DescribeIO/GraphNode/description API;
Passthrough Offset/Tiles — существующий адаптер LuxC4D. Собственная часть:
чтение C4D-графа/контекста, portable allowlist/дельты и разрешение binding UV.
[Точный статус и границы](UV_CONTEXT_NORMAL32_CHECKPOINT.md).
[.32 собрана и установлена](BUILD_2026_10_27_32.md); автоматические тесты не запускались, ручная приёмка впереди.

## Решение пользователя 2026-10-27 — максимум готового, два семейства

**МАКСИМАЛЬНО ИСПОЛЬЗУЕМ УЖЕ ГОТОВЫЕ РЕШЕНИЯ, АДАПТИРУЯ ИХ ПОД C4D 2026–2027.**
Это основной способ реализации полного [PLAN-16](../../plans/PLAN-16-materials-tags.md),
а не необязательный справочный поиск.

| Приоритетный локальный источник | Что искать и переиспользовать | Граница адаптации |
| --- | --- | --- |
| [Blender/Cycles](E:/VIBECODE/blender) | `intern/cycles/blender/{sync,mesh,object,camera,light,shader,session}.cpp`; готовые Cycles Session, ShaderGraph, ImageManager, Mapping, Image Texture, Normal Map, Bump, MixClosure, атрибуты и касательные | Blender API/depsgraph заменяет адаптер C4D. Используем API закреплённой версии Cycles; не переносим другой ABI или ядро вслепую. |
| [CCSycles](E:/VIBECODE/CCSycles) | `cycles/src/ccycles/ccsession.cpp`, буферы и прогрессивный вывод; `csycles/ShaderNodes` как карта готовых узлов, параметров и связей | Приоритет готового native Cycles API. C#-обёртка служит источником решений, не поводом вводить .NET/Eto в C4D. |
| [LuxC4D](E:/VIBECODE/LuxC4D) | `src/luxapiconverter.cpp`, `utilities.cpp`, `luxtexturemapping.cpp`, обход/наследование/назначения и адаптеры параметров C4D | Сохраняем пригодные алгоритмы, обновляем SDK-вызовы. LuxRender-specific вывод заменяем описаниями и узлами Cycles. |
| Штатный SDK Maxon 2026.3 и официальные примеры | Node Space, GraphNode, Material/Texture Tag, GetParameter, CameraObject, MoData, Undo, ThreadRef, GeDialog/GeUserArea и OCIO | Используем публичные элементы Cinema 4D и готовые API. |

Таблица задаёт источники для работы, а не утверждает, что каждый перечисленный
узел уже подключён в Cinecycles. Фактические переносы и их версии перечисляются
в [PROVENANCE.md](../licenses/PROVENANCE.md), текущая готовность — в чекпоинтах.

Порядок каждой задачи:

1. Найти готовый модуль/узел/алгоритм в этих исходниках и в уже адаптированном Cinecycles.
2. Применить готовый API либо перенести минимальный пригодный блок с адаптацией.
3. Добавить только необходимую связку C4D → описание/дельта → готовые объекты Cycles.
4. Если своей реализации не избежать, записать, чего именно нет или что несовместимо.
5. Для перенесённого кода сохранить авторство, лицензию, путь и SHA; исходные
   справочные репозитории и SDK не менять. Готовность и факт проверок указывать отдельно.

Не переписываем собственные аналоги готовых BSDF, семплеров, ImageManager,
Mapping/проекций, Normal/Bump, касательных, управления сеансом и вывода тайлов
ради интерфейсных различий. Сначала используем существующие механизмы и адаптеры.
Реестр C4D, epoch/revision/ACK и IPC остаются связующим слоем там, где его требует
архитектура Cinecycles; готовый Blender depsgraph нельзя объявлять готовым C4D API.

Два семейства развиваются одновременно: **Cycles B = Cycles/Blender style**,
**Cycles C = C4D/RS style**, оба исполняются одним Cycles. UV Context, изображения,
Normal/Bump и декали общие; два интерфейса не создают два рендера и две реализации
одной функции. Полезные возможности Cycles не ограничиваются сходством с RS.
Обычные назначения и C4D Layers выбираются Object Tag независимо от семейства.

Работа продолжается по полному PLAN-16. Стабилизация Preview .31 не заменяет
оставшиеся материальные этапы. Сборки и каждый автоматический запуск — только
по отдельному явному разрешению; визуальную приёмку выполняет пользователь.

## История источников и уже выполненных адаптаций

Разделы ниже сохраняют даты/контекст прежних этапов; ранние строки «ещё не
подключено» не являются актуальным статусом .30/.31. За актуальными ограничениями
обращаться к PLAN-16 и соответствующему чекпоинту.

Перенесены Cycles через Git-подмодуль, неизменённый single-header `cgltf`, блоки настроек VideoPost LuxC4D и компонент пиксельного буфера CCSycles. Точные источники и адаптации — `licenses/PROVENANCE.md`.

## LuxC4D (`7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164`, GPL-3.0-or-later)

- `src/luxc4dinit.cpp`: точки запуска/завершения и схема регистрации; адаптировать к SDK 2026.3, не брать старые ID.
- `src/luxc4dexporter.cpp` и `src/luxc4dexporter.h`: обход документа и сущностей сцены. Главный кандидат для адаптации в `core/` и плагинный сборщик снимка.
- `src/luxc4dsettings.cpp`: перенесены Init/GetDDescription; из `res/description/vpluxc4dsettings.res` — структура sampling-группы. Адаптировано к SDK 2026.3; параметры Lux заменены на сохраняемые настройки Cycles, без обещания действующего рендера.
- `src/luxc4dmaterial.cpp` / `.h`: сопоставление C4D-материалов. Lux-специфичный экспортёр и узлы напрямую не переносить.
- `src/luxapiwriter.*`, `src/luxapi*`, текстурные и параметрические структуры: зависят от LuxRender; разбирать только отдельные алгоритмы, если их можно отделить от формата Lux.

## Cycles (`cycles-C4D`, `a456b761034dda42c32eef9f4aae0fa5a5c9f604`, Apache-2.0)

- Использовать официальный исходный код и его CMake/встроенные лицензии как основу worker.
- Проверить официальные интерфейсы session, scene и output driver на конкретном SHA; не переносить код Hydra/Rhino как обязательный слой.
- Для первичной CPU-сборки сначала оставить GPU/OptiX выключенным; позднее добавить только подтверждённые зависимости.

## Cinema 4D API examples (`55bd2ff16df7e4ade24c5aed9aba8433dbfb5432`, Apache-2.0)

- Источники для API-паттернов VideoPost, PluginStart и UI.
- Локальный примерный проект использует `projectdefinition.txt`; собирать его как SDK 2026+ проект нельзя. Сверять символы с CMake SDK, а не копировать систему сборки.

## cgltf (`85cd62382dfea638278962690cf515023f33ed00`, MIT)

- На этапе GLB можно вендорить `cgltf.h` и, если нужен экспорт, `cgltf_write.h`; рядом сохранить исходный MIT `LICENSE` и уведомление о версии.

## CCSycles (вложенный `cycles`, `492e2814a96ff7fbf35db3261c71321fd4926a09`, Apache-2.0)

- `src/ccycles/ccsession.cpp`, `internal_types.h`: перенесена независимая часть CCyclesPassOutput/CCyclesOutputDriver — mutex, float-буфер и копирование тайлов по строкам. `worker/pass_buffer.*` собирается и проверяется отдельно от SDK/Cycles. Добавлены проверки границ/переполнения, RAII и Snapshot.
- Сеанс, OutputDriver API и получение пикселей из настоящего Cycles ещё не подключены. Этот репозиторий интегрирует Cycles с Rhino/.NET; Cinema 4D SDK слой берётся из LuxC4D и официальных Maxon headers.

## Принцип адаптации

Повторно использовать алгоритмы, проверенные схемы и минимальные блоки. Не копировать весь плагин LuxC4D или C4D reference repo: это принесёт устаревшие вызовы, Lux-specific API и ненужные зависимости. Каждую перенесённую часть сопровождать тестом или конкретной записью ручной проверки.


# Источники для следующих этапов Cinecycles

## renderEngine — использовать на этапе материалов и текстур

Прямое поручение пользователя: когда начнём материалы, вернуться к https://github.com/DunHouGo/renderEngine . Проверенная ревизия: `64e28354ab6324d4832317968c2a4484dc49e800`.

- `utils/node_helper.py`: обход GraphNode, порты, связи, операции с графом; `EasyTransaction` как пример транзакций.
- `utils/texture_helper.py`: GetAllAssetsNew, Asset Browser, разрешение asset URL, поиск ресурсов. При экспорте не менять пути пользовательского документа ради удобства worker.
- `utils/_description_helper.py`: промежуточное описание узлов и соединений.
- `Octane/scene.py`: назначение renderer-specific тегов штатным объектам и Undo; наши собственные ID и правила назначения сохраняются.
- Корневой `__init__.py` заявляет MIT и автора DunHou; перед переносом конкретного блока сохранить уведомления и проверить его собственное происхождение. Готового IPR/Cycles-ядра здесь нет. Проверять функции отдельно: GetShaderValue на просмотренной ревизии не возвращает результат GetPortData. Совместимость C4D2026/2027 не считать доказанной.

## PrevizRender — источник идей для Preview и диагностики

https://github.com/hayhamLT/PrevizRender , просмотренная ревизия `8774fd38218861addac52fef6d293c40e590dd2f`.

- `app_qt.py`: `_request_auto_preview`, `_preview_signature`, `_fire_auto_preview`, `_render_preview_frame`. Задержка 700 мс, проверка значимых для изображения настроек, объединение повторных запросов. Полезно для уменьшения лишних перезапусков; точную задержку Cinecycles выбирать по измерениям, а не переносить число вслепую. Наш текущий контроллер уже имеет debounce150мс и один флаг restart; само объединение не является отсутствующей целиком функцией.
- `panels.py`: отдельный render scale Full/1⁄2/1⁄4/1⁄8, Fit/100% и pan. Различать уменьшение вычисляемого кадра и увеличение уже готовой картинки.
- `workers.py`: RenderProgress ограничивает поток строк лога (default1с), подавляет неизменившийся процент; CancellableWorker и PreviewFrameThread отделяют вычисление от Qt UI. В Cinecycles сохранять Maxon ThreadRef/GeDialog, существующий IPC и JobObject вместо внедрения Qt или stdout-парсера для уже структурированных samples.
- `core/metrics.py`: чистые функции средней/медианы/p95, FrameTimer и прогноз времени. Полезный образец для отдельных замеров клонирования, экспорта, запуска, первого кадра, конвертации/публикации и задержки Stop. Их адаптация к C++ сама по себе не ускоряет рендер.
- `core/utils.py` и `tests/test_process.py`: отмена, hard/idle timeout и проверка завершения дочернего процесса. Сравнить с имеющимися deadline/отменой/JobObject; не ослаблять существующее завершение всего собственного дерева процессов.
- `c4d_worker.py`: показывает LUT для упрощённого tone mapping; не подменять им готовое управление цветом Maxon/OCIO. Его C4D-путь использует c4dpy/RenderDocument/Redshift, а наш Preview должен обращаться к native Cycles worker.

Это отдельное Python/PySide-приложение с предварительным рендером кадра в PNG, не готовый встраиваемый progressive Cycles IPR. Собственные файлы проекта не скопированы и не установлены.

Условия: GitHub распознаёт `THIRD_PARTY_LICENSES.md` как Other/NOASSERTION. Это перечень лицензий зависимостей; в нём отдельно указано, что собственный код приложения принадлежит Toy Robot Media и не становится GPL из-за FFmpeg. Явного разрешения свободно копировать собственный код в просмотренной ревизии не найдено. Пока использовать архитектурные идеи и публичные API; прямое включение их кода отложить до выяснения разрешения. MIT/LGPL/GPL зависимостей не распространять автоматически на всё приложение.

Приоритет дальнейшей работы с отзывчивостью: сначала измерить текущие блокировки UI и полный restart, затем выбирать подходящий готовый блок. Эти проекты не доказывают устранение тормозов и совместимость с C4D2027.

## Material references reviewed for the next stage — 2026-10-23

- c4d_shader_introspect, d589458112282ec1565a222e58097948949331c4 (MIT):
  https://github.com/475519905/c4d_shader_introspect . Use verified RS StandardMaterial
  IDs/ports and runtime introspection as references. Dispatch on node space before
  treating Mmaterial as legacy Standard. Do not copy semantic tables blindly:
  native parameter1135 is diffuse-channel roughness, not reflection roughness.
- ShaderBridge-MAYA-TO-C4D, 2691e4a4440d4335cf44bb7077a329cd38470c74 (MIT):
  https://github.com/zhaozun123/ShaderBridge-MAYA-TO-C4D . Useful RS port constants
  and separation of material data from graph building; it converts RS-to-RS,
  not RS-to-Cycles. OpenPBR mapping is not established by the inspected modules.
- CyclesForMaya, b6b86fb605d941185420203b570faf934cb595f1 (MIT):
  https://github.com/rjmercier1/CyclesForMaya . Older DCC integration reference,
  README requires a 2018 Cycles patch. Do not replace our pinned modern core.
- MayaToCycles, 841c0a946f21a1b8c3614f44becbcb53c4864291:
  https://github.com/ShaderManager/MayaToCycles . Inspected render_cmd.cpp assigns
  default_surface; no ready modern material translator found there. Bridge license
  not established in the inspected root, so no code copied.

Next shader slice: shared PBR descriptor -> ready Cycles PrincipledBsdfNode,
bounded modern Redshift StandardMaterial constants first; existing native uniform
color/emission retained. UV/image textures next; OpenPBR and other node spaces
need separate readers. These new references have not been vendored or copied.

## Own material foundation supersedes RS-first authoring — 2026-10-23

Use official Maxon example.nodes, SHA55bd2ff16df7e4ade24c5aed9aba8433dbfb5432,
Apache-2.0, for native Node Space/descriptions/creation/viewport/swatch lifetime.
Use existing Cycles PrincipledBsdfNode for shading, not a new BSDF. No RS runtime
or assets required by our own space. Previously reviewed renderEngine/introspection/
ShaderBridge references remain useful for future optional converters and textures.
Do not vendor legacy patched renderer cores merely to reuse their DCC wrappers.

## Converter .36 — retain source images (2026-10-28, source only)

Keep MaterialExportInterface for shading; use public SDK GetAllAssets/AssetEntry,
BaseShader ownership, Material/ReflectionLayer and stored GraphNode input values
for independent file inventory. Native B/C Image assets/transactions/Undo and
existing Cycles image/color-adjust/normal nodes are reused. This small overlay is
needed because a source exporter may omit inactive/unmapped texture references.
TexToMatO/renderEngine GetAllAssetsNew/path ports and DazToC4D diffuse Reflectance
were reviewed as API references, not copied Python dependencies. Local AR1.72
ExportMat does not collect textures. No new image codec/baking or BSDF implementation.
Details: MATERIAL_IMAGES36_CHECKPOINT.md; no build or automatic tests in this step.

## Converter .37 — repeat reference review and native Normal gate

User md in ObsYan was re-read. Boghma HUB repository is a plugin manager README,
Poliigon official converter creates materials from map sets, and Megascans fixes
target a particular importer. No universal translator is assumed from those titles.
Local Poliigon native normal-presence/enable and Reflectance API usage, plus
renderEngine role-gated graph construction, were reviewed. Poliigon LICENSE.txt
is proprietary: no code copied or imported. Existing SDK parameter reads, ready
Cycles nodes, GetClone/GraphTransaction/Undo reused in our own small fix.
See CONVERTER37_CHECKPOINT.md for paths, evidence, URLs and open acceptance.


## .46 Render Settings and native output routes — source only, 2026-10-31

Pinned Cycles SessionParams/SceneParams/Integrator/Film/Background, BufferParams
crop window, OutputDriver/PassBuffer and Denoiser/RenderBuffers are reused.
Blender sync/session and installed 5.2 Cycles properties/UI, CCSycles Integrator/
Film/Session were consulted; no upstream renderer was replaced or patched.
Maxon 2026.3 Description/DescriptionCustomGui, VideoPost SkipRenderProcess/SetLine,
bitmap progress, Job main queue and lib_net callbacks/assets are the native glue.
The task/attempt/lease adapter is new because Cycles has no C4D Team Render wrapper.
No custom image writer, rasterizer or network sockets. See checkpoint and matrix.


## .46.1 Cubic/final capture source adaptation (2026-10-31)

Cubic uses Maxon public GenerateUVW/UVWTag on a detached native tag clone, then the
existing corner/topology UV serializer and worker binding. Native geometry is not
reimplemented; SDK code is called, not copied. New cache/publication/retry glue is
Cinecycles GPL-3.0-or-later. The published opmg/texopmg contract and actual texture
axis/offset behavior still require host acceptance. No upstream files were modified.
[Details](E:/VIBECODE/Cinecycles/docs/FUNNY_FACE46_CAPTURE_CUBIC.md).
