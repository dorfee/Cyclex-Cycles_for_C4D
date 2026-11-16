# Развитие Cyclex

Единственное место для будущего объёма и порядка этапов. Действия, приоритеты и
критерии приёмки — [TODO](TODO.md); реализация, поставка и наблюдения — [STATE](STATE.md).
Описание намерения не означает поддержку или разрешение на сборку/тест.

## Условия перехода

Устойчивость и корректность вывода важнее косметики/FPS. S1–S4 остаются открытыми;
контракт premultiplied/straight на границе Cinema блокирует приёмку альфы.
Уточнение о legacy UI не доказывает причину S4. Новые UI-изменения требуют
учёта этого инцидента; независимая подготовка альфы и чтение исходников допустимы.

## Нативная тестовая панель IPR — решение 2026-11-16

Эксперименты интерфейса ведутся в Cycles IPR (test), клоне текущего Cyclex IPR
на прежнем test command ID. Первый шаг — native menu-line переключатель,
скрываемая панель с нашей гистограммой и штатными вкладками/параметрами Cinema.
Приёмка и дальнейшие действия — TODO I9; основной Cyclex IPR сохраняет свой UI.

## Этапы RenderView и сохранения

Нумерация единая, задачи ссылаются на неё; отдельного PLAN-15/16 или второй очереди нет.
Автономное поручение разрешило выбирать исходные задачи без сборок/тестов/host;
фактический прогресс — STATE/TODO. Порядок этапов остаётся зависимостью функций.
Команда пользователя разрешила исходную реализацию альфы и Save Here/AOV параллельно
подготовленной приёмке. Это не снимает alpha/Look release gates и не объявляет
неподключённые проходы поддержанными. Сборки, установка и конкретные проверки отдельно.

| Этап | Результат | Задача |
|---|---|---|
| 1 | RGBA и прозрачность от worker до RenderView/PV/файла | I2 |
| 2 | Порядок в Render Settings, название Cyclex без Prototype | I3 |
| 3 | Общий Look RenderView/Render Settings | I4 |
| 3б | RenderView v2 по макету, Post-FX в Render Settings с пинами в файл | I6 (закрыт) → I7 |
| 3в | Один профиль Render Settings + IPR only, Alpha Channel → прозрачный фон | I8, I2 |
| 4 | Cyclex Save Here для Beauty и секвенции | R5 |
| 5 | AOV после базового Saver | R6 |

### Этап 2 — Render Settings

Штатные кнопки-вкладки Sampling, Light Paths, Denoising, Film/Alpha, Color/Output,
Performance, System. Только реально подключённые worker controls, честные зависимости
и диагностика недоступного устройства; свойства старых сцен не менять неожиданно.

### Этап 3 — общий Look

Одни настройки документа и общий обработчик для RenderView и финального вывода:
Linear/sRGB, Tone Mapping, Exposure/Gamma/Saturation, OCIO из реального конфига.
Никакой слепой gamma-компенсации и двойного display transform. Alpha — data,
не объект цветокоррекции. Настройки работают без открытого окна IPR.

### Этап 3б — RenderView v2 и закрепление Post-FX

Макет Cinecycles/Cyclex-RenderView-v2.html: toolbar (Channel/Compare/zoom/Save),
transport (state/spp/Time/ETA/Noise, Full/Compact/Minimal), inspector Look·Layers·Render
с гистограммой. Цепочка Look: White balance → Exposure & tone → Color wheels →
View transform → Curves → Creative look (LUT) → Vignette. Все регулировки хранятся
в Cyclex Render Settings документа, RenderView их только редактирует.

Решение пользователя 2026-11-03: **пин «в файл» на каждой стадии**. Scene-linear
стадии пишутся в linear buffer до view transform Cinema. Если запинена хотя бы
одна display-referred стадия (Curves/Look/Vignette), view transform запекается в
файл, а Cinema получает display-профиль, чтобы не применить его второй раз.
Render Settings явно показывает режим и фактическую цепочку файла, включая
незапиненные (только просмотр) стадии.

Inspector нативный: спайк I6 (HtmlViewerCustomGui) показал быстрый мост, но
неприемлемые DPI/вёрстку. Look — нативные controls/DescriptionCustomGui, кривые SplineData.

Этап 3б-1 установлен (I7): раскладка v2, гистограмма, параллельная подготовка с
прерыванием, Add-кнопки. Этап 3б-2: цепочка Look в Render Settings с пинами, сведение
всей цепочки в один 3D LUT (тот же LUT — для RenderView и запекания в файл), колёса
и SplineData. GPU-вывод (своё D3D/GL окно через private GetWindowHandle) отложен:
снова «чужое окно» (DPI/dock/фокус); вернуться, если после LUT p95 > 100 мс.

### Этап 3в — один профиль Render Settings (I8, установлено)

Как в Blender Viewport/Render: общий профиль (Final), отдельно только качество/шум
IPR в группе «IPR only». «Final quality» — быстрый просмотр финального качества в IPR.
Save > Alpha Channel — запрос прозрачного фона, как у штатных рендереров.

### Этап 4 — Cyclex Save Here

Отдельный VideoPost-эффект с привычным Cinema Save интерфейсом: Save, File/меню
токенов, Format, Depth/параметры кодировщика, Alpha Channel, Straight Alpha,
Separate Alpha, Dithering там, где формат это поддерживает. Использовать публичные
SDK controls и готовые кодировщики, без приватного диалога Cinema/собственного codec.
Штатный Save независим; включение Save Here не меняет его автоматически. Совпадение
разрешённых путей с учётом токенов/кадра/AOV диагностируется до записи.

Явные переключатели: Color Corrections, Tone Mapping, Display / Output Transform,
RenderView Post Effects. Последний включает подложку/верхнее изображение, их
видимость и opacity; alpha-over сохраняется. Отключение output transform оставляет
linear output. Несовместимость настроек с форматом объясняется до записи.
Текстовая цепочка показывает фактические операции и пропуски, например:
**Scene Linear → Color Corrections → AgX → sRGB → Straight RGBA → PNG16**.
AgX/ACES и другие views доступны только при наличии в используемом конфиге.

Настройки/ссылки на слои хранятся в документе. Каждый новый кадр секвенции получает
общий Look/композицию, без подмены сохранённым кадром IPR. Сохраняемый состав:
RAW / Цветокоррекция / Весь композит; по умолчанию **Цветокоррекция**, слои выключены.
Шахматка/checker, HUD, inspection RGB/Alpha/BW, zoom/pan окна не запекаются.
До отдельной реализации этого этапа Final-файлы продолжает писать Cinema Save.

### Этап 5 — AOV

Каталог закреплённого Cycles: световые составляющие, technical data, поддержанные
ID/маски, Cryptomatte, пользовательские AOV и Light Groups. Список в духе Redshift
AOV: галочки, имя, тип данных, параметры сохранения. Для каждого прохода показывать
фактическую доступность и зависимости; отсутствие motion/geometry/export pipeline
не выдавать за рабочий канал. Неподдержанный выбранный проход диагностируется
до вычисления; все AOV по умолчанию выключены.

Вывод — multilayer EXR или отдельные EXR; Beauty может иметь другой формат.
Technical AOV не проходят tonemapping/display transform/композицию или правила
ассоциации Beauty. Цветовые AOV сохраняются linear. Denoise buffers внутренние,
пока пользователь явно не запросил их экспорт. Worker capabilities/transport
и доступность каждого маршрута подключать вместе с реализацией, не обещать по UI.

Pause/resume RenderView — отдельная I5. Python frontend потребует отдельно
согласованного command/status/owned-frame bridge; переписывание renderer/IPC
на Python не выбрано и не входит в эти этапы.

## Материалы и authoring

Один backend, Cyclex / Cycles (Blender names), общий reader для IPR и converter.
Довести native/RS/Classic, C4D Layers, normal/UV/projected bindings, image chains,
первую загрузку viewport. Затем Ramp, полный необходимый OpenPBR/узлы;
OSL — отдельный этап. Не объявлять прохождение неизвестных узлов их поддержкой.
Authoring без лишних шагов: создание материала/камеры/света с Cyclex-тегом из
RenderView (Add), теги с категориями-вкладками, точные слайдеры портов, новый
материал без пустого UV Context. Обновления IPR материалов не должны занимать
main thread плановыми полными ре-трансляциями (D1).

## Blender/Cycles: материалы, Hair, Curves и scatter

Сверка 2026-11-03, source follow-up 2026-11-04: portable reader/worker сопоставлен с **закреплённым
Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604** и локальным Blender source.
Это инвентаризация исходников, не новая сборка или runtime-приёмка. Наличие узла
в Blender/ядре не означает доступность узла, геометрии или канала в Cyclex.
Материал, генератор сцены и тип рендер-геометрии рассматриваются раздельно.

### Что уже подключено и чего не хватает

| Область | Готово в закреплённом Cycles / Blender | Текущее подключение Cyclex | Следующий объём |
|---|---|---|---|
| Основной PBR | Principled BSDF | Сохранены прежние17 входов; source-only подготовлены14 дополнительных входов обоих существующих семейств. Установленная пара их ещё не содержит | M7: сборка/приёмка optional type22, затем оставшиеся параметры; один PBR backend |
| Базовые shader closures | Diffuse, Emission, Transparent, Mix/Add Shader | Подключены portable nodes и worker factories | Сохранить совместимость reader/converter и текущие назначения |
| SSS / кожа / воск, анизотропный металл, плёнка | Principled Subsurface, Anisotropic/Rotation/Tangent, Thin Film; отдельный SubsurfaceScattering | Source-only подключены SSS method/radius/scale/IOR/anisotropy, anisotropy/tangent, thin film через native Principled; runtime не проверен | M7: принять inputs/units/defaults; Thin Wall и расширенный OpenPBR mapping отдельно |
| Дополнительные поверхностные материалы | Translucent, Metallic, Glossy, Glass, Refraction, Sheen | Source-only подготовлены Translucent/Metallic/Glass; остальные отдельные closures пока отсутствуют | M8: явные узлы там, где отдельный closure даёт нужный контроль; Translucent полезен для листьев/тонких поверхностей |
| Ramp / процедурные / управляющие узлы | RGBRamp, Math/Vector Math, Noise, Voronoi, Gabor, Wave, Fresnel/Layer Weight, Object/Hair/Point Info | Есть прежние Images/Mapping/UV/Normal/Bump/ColorAdjust/Mix/Mask/Particle; source-only добавлены Ramp, Noise 3D fBM и Voronoi 3D F1. Все режимы Blender не обещаны | M6: Ramp и общие утилиты первыми; атрибуты по доступности экспорта |
| Волосы / мех / трава прядями | Hair/Principled Hair (Chiang/Huang), HairInfo и native Hair geometry | Hair closure и strand geometry в worker/IPC не подключены | H1 → H2: сначала общий Curves transport, затем evaluated Hair + Hair Material |
| Рендер сплайнов без Sweep | Native curves: Rounded Ribbons / 3D Curves, также Linear 3D Curves | Source-only подготовлен opt-in Spline→CurveDesc1→native Cycles Hair, три формы/радиусы/closed. Установленная пара прежняя; Sweep остаётся отдельным mesh path, UV/strand attrs и instances не подключены | H1: сегменты/точки/радиусы/taper, материал/атрибуты и трансформ; открытые/замкнутые сплайны |
| Частицы | PointCloud + атрибуты | Подключён ParticleSetDesc1: позиции/радиусы/RGBA/материал/visibility; режимы0/1 — native сферы. Color/Alpha assets и явный Particle Material есть | P1/P2 — текущая приёмка; typed User Data и P3 Custom Objects остаются открыты |
| Инстансы / большие клоны | Cycles Object с общим Geometry, Blender evaluated instances | Текущий mesh path создаёт отдельные Mesh/Object на entity. Polygon caches обходятся; отдельный Instance/Multi-Instance registry с общей geometry не реализован. Специальный адаптер инстанс-света не доказывает поддержку mesh-инстансов | G1: общий prototype registry/instances; P3 переиспользует его для частиц |
| Scatter объектов | Blender Geometry Nodes: Distribute Points → Instance on Points, seed/density/selection/rotation/scale | Своего scatter-генератора нет. Чтение polygon cache генератора не равно сохранению instancing и памяти | G1/P3 → G2: использовать evaluated Cloner/Matrix/Multi-Instance/Custom Objects C4D, до своего генератора |
| Туман / дым / огонь | Principled Volume, Volume Scatter/Absorption, VolumeInfo и volume geometry/grids | Material graph соединяет только Surface; volume closure, grid transport и VDB export не подключены. Наличие Volume Bounce в настройках этого не меняет | V1: volume внутри замкнутой mesh; V2: VDB/grids и анимация, готовые загрузчики |
| Специальные эффекты | Toon, Holdout shader, Ray Portal BSDF | Toon source-only подключён; Holdout/Ray Portal узлов нет. Object holdout существует отдельно в тегах/descriptor | M8 после основных задач, затем M9 (Glossy/Refraction/Sheen/Holdout/Ray Portal). Ray Portal BSDF не путать с light portal |
| Управляющие узлы Advanced Graph | Light Path, Geometry, Math/Vector Math, Fresnel/Layer Weight, Object Info | Используются только внутри worker для света; пользовательских узлов нет | M10 после M6 |
| Программируемые шейдеры | OSL (только CPU) | Зарезервирован ID CC_FUTURE_OSL, конвейера нет | M11: отдельная сборка Cycles с OSL/LLVM в worker |
| Displacement / subdivision / motion blur | Displacement True/Both, adaptive subdivision, motion steps | Bump через Material Output (N6, source-only) | G3, R8 |

### Порядок и границы

После приёмки текущего P0/материалов/частиц — M6 (Ramp/утилиты) и M7
(SSS/расширение Principled). Геометрия: **G1 → P3/G2** для scatter и Custom Objects;
**H1 → H2** для сплайнов/волос; **V1 → V2** для объёмов. M8 — отдельные closures
по практической необходимости, не обязательное дублирование каждого Blender node.
Приоритет текущего Look/IPR и P0 этим инвентарём не меняется.

- Hair и Spline используют одну готовую Cycles curve geometry. Нужен публичный
  SDK capture evaluated render strands, не только guides; GetGuides сам по себе
  не подтверждает экспорт итогового groom. Для сплайнов сохраняются границы
  сегментов, cyclic/closed поведение, единицы и радиус корня/кончика. Трава может
  идти прядями H1/H2 или mesh-инстансами G1 — это разные маршруты.
- Сначала проверять стабильные Rounded Ribbons/3D Curves CPU/OptiX. Linear 3D
  Curves имеют документированные различия между устройствами; отдельная capability
  и сетевой режим, без обещания одинакового результата на смешанной ферме.
- Scatter — задача генерации/инстансинга, а не новый вид материала или отдельное
  ядро Cycles. Переиспользовать Cloner/Matrix, effectors/fields и публичные evaluated
  caches C4D. Не переносить Blender Geometry Nodes runtime и не вводить собственную
  симуляцию. Сторонние scatter-плагины проверять по их публичному выходу отдельно.
- Инстансы сохраняют stable ID, prototype link, matrix, material overrides,
  per-instance color/random и visibility. Mesh загружается один раз; перемещение
  инстанса не дублирует vertices/BVH. Nested instances, удаления, отрицательный
  scale и анимация требуют приёмки. P3 и Cloner не должны создавать двойные объекты.
- Volume Scatter означает рассеяние в объёме, не размещение объектов на поверхности.
  Для volume нужны отдельный output/domain, density/temperature/flame grids,
  bounds/transform/units и сетевые assets. Свою smoke/fluid simulation не писать.
- Новые узлы и geometry descriptors потребуют согласованного расширения portable
  схемы/capabilities; старые IDs/MaterialDesc6/envelope1 сохраняются для старого
  маршрута. Нельзя переиспользовать retired bits или включать неизвестный worker
  молча. OSL, true displacement, subdivision и motion blur остаются отдельными
  конвейерами, даже если готовые Cycles узлы уже найдены. Bump displacement через
  Material Output подготовлен (N6, MaterialNodes=2); true/both требуют subdivision
  и displacement_method в настройках материала — следующий этап.

### Сверка с исследовательской заметкой 2026-11-09

Заметка «newCycles Plugin for Cinema 4D» (Obsidian) сверена с текущим объёмом.
Добавлены M9–M11, R7, G3, R8; остальное уже покрыто M6–M8, L1/L2, T1, R6, G1, H1/H2, V1/V2.
Сознательно не принято из заметки:
- Cycles как DLL с C-API внутри процесса Cinema — выбран отдельный worker + IPC/shared
  memory (изоляция Boost/OIIO/LLVM и падений), прямой проброс указателей невозможен.
- Видимость лучей через Light Path + Transparent в конце графа — используются флаги
  visibility ccl::Object из Object Tag: без лишних closures и Transparent Bounces.
- Собственный ObjectData «Cycles Light» — используются native/RS lights + Cyclex Light Tag
  (Override), чтобы сцены оставались штатными и конвертируемыми.

### Основания сверки

- Текущая allowlist/17 входов: [material_graph_wire.h](../shared/material_graph_wire.h);
  worker factories/Surface output и Mesh/Object: [delta_scene.h](../worker/delta_scene.h).
- Геометрические kinds и Particle modes: [scene_delta_wire.h](../shared/scene_delta_wire.h);
  polygon cache traversal: [scene_incremental.inc](../plugin/source/scene_incremental.inc).
- Закреплённые готовые closures/procedurals: [shader_nodes.cpp](../third_party/cycles/src/scene/shader_nodes.cpp);
  пряди/радиусы: [hair.h](../third_party/cycles/src/scene/hair.h).
- [Blender Curves](https://docs.blender.org/manual/en/5.0/render/cycles/render_settings/hair.html),
  [Principled Hair](https://docs.blender.org/manual/en/5.0/render/shader_nodes/shader/hair_principled.html),
  [Instances / Geometry Nodes](https://docs.blender.org/manual/en/latest/modeling/geometry_nodes/instances.html).
  Руководство объясняет устройство Blender; support определяется нашим закреплённым
  исходником и подключённым адаптером, не номером latest manual.

## Свет, камеры, Final и сеть

Согласовать native/RS mapping, units/normalization и теги, принять текущие
Point/Spot/Area/Sun/IES/World. RS Perspective/DOF — отдельная приёмка; новые
проекции/distortion/post effects не обещаются текущим адаптером.
Picture Viewer/Region/alpha/native Save → Team animation и single-frame с
>=2 машинами → distributed time budget → Stereo/штатный Multi-Pass и безопасные
scripts/RenderDocument/CLI/Queue. Saver/AOV — этапы4/5 выше, не третья очередь.

## Частицы

После PointCloud acceptance — явный Particle Material (выбран вариант A):
Particle Color→Base Color, Particle Alpha→Principled Alpha; скрытую подстановку
не вводить. Затем UI Color/Alpha и typed User Data Color/Scalar/Vector с
пресетами/каналами/defaults; зарезервированный ID21 не считать рабочим узлом.

Аудит SDK GetAttributeChannelIds/GetAttributeChannel, colorspace, Download
Particles On/Auto/Off, render-copy/cache. Свежесть GPU data не доказывается
наличием pointer; missing/stale cache на кадре диагностировать.
Custom Objects — native prototype links + instance registry, Sequential/Random,
deterministic IDs; приоритет с Cloner Object-on-group сначала согласовать,
не создавать дубликаты. Point/Quad/legacy/volume/liquid/motion blur — отдельные
режимы, без молчаливой замены на сферы и без своей симуляции.

## Поставка и платформы

Сначала воспроизводимая Windows сборка из чистого checkout: общая orchestration,
CMakePresets, ignored UserPresets/SDK paths, SDK CMake/Cycles hook, отдельные
build/test/package/install. BAT/.command только запускают общий процесс.
Закреплённые SDK/toolchain/Cycles/dependencies, cache OS/arch/compiler/SHA,
пересборка plugin/worker по зависимостям (shared учитывается обоими).

Пакет platform/arch содержит совместимую пару plugin/worker, resources/licenses,
manifest/build IDs/protocol/caps/Git SHA/hashes; installer проверяет закрытие
Cinema, плоский layout и rollback. Stable/Preview отдельно, несовместимые части
не обновлять поодиночке или при работающей Cinema. Перед публичной поставкой:
SDK/dependency licensing, выданные Maxon IDs и совместимая миграция временных IDs,
подпись/notarization как отдельный release шаг.

Один main, короткие PR, CONTRIBUTING/CODEOWNERS/templates, bug form с IDs/C4D/OS/
GPU/log/minimal scene, небольшие разрешённые fixtures без личных assets/dumps.
Сначала ручной workflow_dispatch по команде пользователя; auto build/test на
push/PR требует отдельного изменения политики. Недоверенный PR не выполняется
на личном runner с SDK/ключами. Update-check UI/copy diagnostics — будущие функции.

### B2 — Cyclex для Apple Silicon / Cinema 4D 2027

Цель первой поставки: нативная пара arm64 plugin/worker, CPU и готовый Metal
backend закреплённого Cycles, локальные IPR/Picture Viewer, существующие scene/
material/light/camera/particle/CurveDesc данные и ресурсы. Работа ведётся отдельно
в codex/macos (Mac: /Users/laptop/Dev/Cyclex-Cycles_for_C4D; прежний Windows worktree
E:/VIBECODE/Cyclex-macos) от 5753967. Исправления Windows
интегрируются контрольными коммитами, без редактирования чужого checkout.
HTML RenderView остаётся отдельным UI-этапом; первый порт использует текущий
native UI: только Cyclex RenderView, legacy Cyclex IPR на Mac не включается. Intel/universal и сетевые маршруты требуют отдельной приёмки.

#### Среда и граница Windows/macOS

Под Windows готовим исходники/adapters/scripts/manifest и по отдельным командам
проверяем Windows regression. WSL/Linux не доказывает сборку для Darwin.
Поддерживаемая сборка .xlib/arm64 worker, Metal, codesign и host-приёмка выполняются
на macOS с Xcode. С Windows можно инициировать их на удалённом Mac; это всё равно
Mac-сборка. Не вводить osxcross/перенос Apple SDK на Windows как release toolchain.

SDK 2026.3 и его официальный Xcode preset сохраняются; архитектура явно arm64.
Внешние frameworks не менять. SDK2027 документирует общий ABI2026000 с2026;
runtime приёмка2027 обязательна. Read-only preflight Mac фиксирует chip/RAM/
macOS/Xcode/macOS SDK/Metal tools/CMake/Python/Cinema/свободное место и architecture.
Поддерживаемые SDK сочетания: macOS15 + Xcode16 или macOS26 + Xcode26; точные
tool versions и общий deployment target фиксируются после preflight и проверки
минимумов Cinema/закреплённых библиотек. До этого не объявлять минимум macOS.
Нужны CMake3.30.x, Python3 под командой python, Git/Git LFS; исходники/build вне
iCloud. SDK загружается отдельно, персональные пути остаются ignored.

Cycles сохраняется на a456b761034dda42c32eef9f4aae0fa5a5c9f604. Его gitlink
lib/macos_arm64 — 5a140a8ccc8c070221b1b06e2c6f89f136c5758d: брать этот LFS checkout,
а не текущий main. Windows DLL/CUDA/OptiX runtime на Mac не копируются.

Ядро, Metal backend и OIDN берём из Cycles
a456b761034dda42c32eef9f4aae0fa5a5c9f604; arm64 библиотеки — из его gitlink
5a140a8ccc8c070221b1b06e2c6f89f136c5758d. Выбор устройства и MetalRT, статусы
первой компиляции ядер, доступные бюджеты/показатели памяти и ошибки устройства —
наш worker glue через public Cycles API. Kernels/SVM не переписываются.
Blender BLI_subprocess/BLI_mmap — только reference поведения/ограничений, их код
не копируется. BLI_mmap — файловый mmap; владение/очистку shm проектируем отдельно.
Сверка конкретных API, лицензий и границ — reference/reuse.md, раздел B2.

#### Последовательность реализации

1. Изолировать OS primitives без изменения Windows поведения: process, channel,
   mapped buffers, mutex/event, refcount/allocation, monotonic time, paths/files и
   diagnostics. Общие IPC/mailbox/capture/render algorithms остаются одними.
   SDK-free core не получает Maxon/std objects на wire; plugin остаётся без нового
   STL, worker использует существующие Cycles/std и системные API.
2. Реализовать Darwin adapter: posix_spawn без shell, AF_UNIX control connection,
   shm_open/mmap для scene/frame bytes, pthread synchronization и monotonic clock.
   Socket помещается в короткий private temp directory0700, shm names короткие,
   уникальные, exclusive-create0600; ресурсы принадлежат конкретной сессии.
   Read/write учитывают partial I/O/EINTR/EOF/SIGPIPE, ожидания ограничены deadline
   и cancellation. ACK/revision/generation/latest-wins и владение mapped buffers
   сохраняются; закрытие/ошибка/выход host освобождают child и только свои ресурсы.
3. Перенести все прямые Win32 usages в обеих IPR-панелях, Final/NET glue,
   Feedback/watchdog, материал/provider callbacks, Save Here и path resolver.
   Границы файловых путей — UTF-8 с явной Windows UTF-16 conversion; без assumptions
   о sizeof(wchar_t), drive letters, backslash, .exe и регистре путей.
   Существующие public SDK/Maxon thread/time/path/file APIs переиспользовать там,
   где есть эквивалент, не читать SDK из Draw/transport callbacks.
4. Добавить платформенные CMake profiles и разделённые prepare/configure/build/
   package/install commands. Сначала получить Mac CPU worker и native .xlib,
   затем принять HELLO/scene/frame/Stop и IPR/PV. До этого GPU не является gate CPU.
5. Подключить ccl::DEVICE_METAL через готовый Cycles Session/Device; не менять
   kernels/SVM. Отдельно связать actual device/MetalRT с поддержкой выбранного GPU,
   передать статусы первой загрузки/компиляции ядер и device errors, установить
   доступные memory metrics/budget без неподтверждённых жёстких лимитов.
   Заменить bool optix общим backend выбором: CPU=0, OptiX=1,
   Metal=2. Металл согласуется named BuildInfo capability BackendMetal=1:
   32-bit feature mask занят, биты и retired16 не переиспользовать. Старому worker
   Metal request не отправлять. Envelope1, MaterialDesc6, текущие asset/port/plugin
   IDs и прежние CPU/OptiX значения сохраняются; validators обновляются с обеих сторон.
6. После CPU/Metal подключить готовый OIDN из pinned arm64 libs. Существующий
   Denoise toggle хранит прежнее boolean значение; фактический метод показывается
   явно: OptiX на соответствующем Windows backend, OIDN на Mac CPU/Metal.
   OIDN согласуется DenoiseOIDN=1; до его реализации/при недоступности requested
   denoise отклоняется адресно, без тихого отключения или подмены backend.
7. Упаковать arm64 .xlib, worker, res, зависимые dylibs/Metal resources и licenses.
   Использовать upstream install layout и относительные loader paths/rpath;
   build checkout/Homebrew не нужны конечному пользователю. Manifest связывает
   source snapshot/dirty+untracked files/SDK/toolchain/dependency SHA/build IDs/
   protocol/capabilities/hashes; сохраняются matching dSYM и rollback.

Новые Mac документы после этапаCPU получают CPU; после доступного Metal — Metal.
Сохранённые Windows CPU/OptiX значения не переписываются: unavailable backend
показывается явно и требует выбора пользователя. Device error сохраняет первый
отказ/контекст и останавливает отправку; auto-restart нет. Mac memory observations
описывают unified memory/доступные metrics, не выдают отсутствие NVML за нулевую VRAM.
Watchdog использует готовый синхронизированный контекст, без GPU queries.

Local development signing и публичная Developer ID/notarization — отдельные шаги
на Mac; подписи host/prefs не меняются. Сертификаты не требуются для подготовки
исходников и не копируются в репозиторий. Конкретные сборки, tests, host/render,
установка и remote/CI запуск разрешаются пользователем отдельно. Критерии — TODO/B2.

Основания: Maxon SDK2026.3 page_requirements/manual_quickstart_osx и SDK2027
page_requirements; pinned Cycles CMake/device sources/.gitmodules; Apple
Notarizing macOS software before distribution. Их наличие не является Mac PASS.

## Гипотеза parsertest: описание сцены + дифф

Ветка `parsertest`, эксперимент с go/no-go, не замена IncrementalScene заранее.
Идея взята из статического разбора U-Render (заметки — `local/research/urender/`,
сторонний код не копируется): между C4D и delta-транспортом стоит SDK-независимое
описание сцены — таблицы Mesh (prototype, content hash), Instance (mesh id + матрица +
binding), Material, Light, Camera, Settings со стабильными ID и хэшем содержимого.
Delta = дифф двух описаний, а не набор ручных stamps на entity.

Ожидаемая польза: один upload geometry на prototype и matrix-only изменения (часть G1),
сверка с worker по манифесту (id, hash) после reconnect/epoch без полного resend,
отдельные политики live-обновления Off/After Edit/On по категориям, проверяемое
равенство incremental и full capture.

Границы: это не второй translator (Hydra H0) — описание заполняет существующий
общий reader/Exporter; IPC, epoch/revision/ACK и mailbox не меняются; plugin без
нового std. Порядок: SP0 анализ → SP1 описание + дифф за флагом → SP2 Mesh/Instance →
SP3 манифест → SP4 политики. Отдельно VP1: IPR прямо во вьюпорте C4D, как у U-Render
(ViewportRenderThread/Swapchain/Presenter, HUD, Start/Pause) — сначала разбор SP0 Q5 и
дизайн на публичном SDK, затем решение о реализации; RenderView остаётся. Если SP1 не даёт выигрыша по D2 или усложняет
IncrementalScene, гипотеза закрывается без слияния.

## Остальные границы

Volumes/curves/subdivision/motion blur/path guiding/baking — отдельные конвейеры
из готовых Cycles/SDK блоков, не включение UI-заглушек. Статичный GLB/PBR import
остаётся продуктовой целью; объём сверяется с existing importer/cgltf перед работой.
[Feature catalog](reference/cycles-features.json) — инвентарь намерений, его старые
defaults/фазы не являются support matrix.

RS-only чёрный viewport при Cyclex принят пользователем; bridge и массовые
служебные графы не развивать без нового поручения. Hydra migration не ведётся.
Устаревшие OpenCL/branched-path defaults из старых интеграций не наследовать.


Triplanar: отдельная macro-нода после неизменённой Image Texture, с XYZ,
координатными пространствами и Reference manual/object. Source
подготовлен; native object chooser остаётся отдельным улучшением (сейчас unique
name), сборка/runtime приёмка — M12 в TODO. Ядро Cycles не расширяется.
