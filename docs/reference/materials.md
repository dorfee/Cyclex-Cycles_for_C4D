# Материалы, назначения и Scene Converter: контракт

Реализация/поставка — [STATE](../STATE.md), критерии M4/A2 — [TODO](../TODO.md).
Здесь техническое поведение, а не параллельная очередь задач.

## Источник и reader

Один Cycles backend и два authoring семейства Cyclex / Cycles (Blender), прежние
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
