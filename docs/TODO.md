# Очередь работы

Единая очередь ID, приоритетов и критериев приёмки. Объём и порядок — [ROADMAP](ROADMAP.md), известные дефекты — [KNOWN_ISSUES](KNOWN_ISSUES.md).
Приоритет в таблицах раздела указан в ID; если не указан, берётся приоритет раздела.
Каждая сборка, установка и конкретный автоматический, host или render-запуск требуют отдельной явной команды пользователя; таблицы и сценарии сами по себе этого не разрешают.

## Состояние

- Исходники перенесены из репозитория Cinecycles, коммит `ca96e6b`. Статусы «source / не собрано / установлено / наблюдал пользователь» ниже относятся к исходному репозиторию.
- В этом репозитории (Cyclex) ничего не собрано, не установлено и не проверено.
- Первый шаг — пробная сборка `BUILD_ALL.bat` (RP0) по отдельной команде пользователя.

## P0 — новый репозиторий

| ID | Действие | Критерий |
|---|---|---|
| RP0 P0 | Первая полная сборка через `BUILD_ALL.bat` (вызывает `scripts/build.ps1`) | Пакет `dist\Cyclex-<дата>`: `Cyclex.xdl64`, `res`, worker с `cyclex_worker.exe`, DLL и kernels. Не выполнено |
| RP1 P0 | Прогнать unit-тесты из `tests/` | ctest зелёный. Не запускалось. |
| RP2 P0 | Установить пакет в Cinema 2026.3 и 2027; smoke-проверка IPR и Final на простой тестовой сцене | Plugin и worker ставятся парой; IPR обновляет кадр, Final пишет результат, ошибок в Feedback нет. Не выполнено. |
| B4 P0 (был P3) | Перевести новые версии на Cyclex License 1.0 (черновик в `licenses/`) | Переписать адаптации из LuxC4D (GPL-3.0) и заменить иконки Blender (GPL-2.0) по `licenses/PROVENANCE.md`; юрист проверил текст; LICENSE заменён. Выпущенные версии остаются GPL |
| RP3 P1 | Первая mac-сборка (ветка `macos`): `scripts/macos/preflight.sh` → `BUILD_ALL_macOS.command` → `scripts/macos/install.sh` | Пакет `dist/Cyclex-macos-<дата>`: `Cyclex.xlib`, `res`, `worker` (`cyclex_worker` + `lib`); Cinema 2026/2027 на Apple Silicon загружает плагин, IPR на CPU и Metal. Скрипты перенесены из исходного `tools/*_macos.sh` под новую раскладку, не запускались |
| RP4 P1 | Довести до Mac всё, что реализовано в основной ветке после последней mac-работы (10.11.2026) | См. раздел «macOS: отставание от основной ветки». Каждая группа собирается clang на Mac и проверяется в Cinema на CPU и Metal. Новые коммиты `main` регулярно вливать: `git merge main` в `macos` |

## macOS: отставание от основной ветки

Последняя mac-работа — 10.11.2026 (Ramp, шарики на Metal). Последняя известная сборка на Mac — 6–7.11.2026, правки 9–10.11 на Mac не собирались.
После этого в основной ветке сделано около 60 коммитов: Windows-сборки и проверки агента в Cinema под Windows. Их код уже есть в этой ветке, но **clang на Mac его не компилировал и в Cinema на Mac не запускал**. Ожидаются ошибки компиляции и Windows-only места вне `src/core/platform`.

| Группа (даты в основной ветке) | Что сделано | Что нужно для Mac |
|---|---|---|
| Ноды материалов (10.11–28.11) | Displacement method; Math/Vector Math; Fresnel/Layer Weight/Light Path/Geometry/Object Info; процедурные Checker/Wave/Magic/Brick/White Noise/Gabor, полные Noise/Voronoi; Wireframe; Triplanar; per-BSDF шарики; Vertex Color; исправление winding | Сборка, шарики и IPR на Metal |
| Объёмы V1/V2 (10.11–13.11) | Principled Volume / Scatter / Absorption, Volume Builder/Fog → NanoVDB → Cycles VDB, Pyro Output, Volume Attribute, Volume-группа в теге | Mac worker собирается **без OpenVDB/NanoVDB**: включить их в `scripts/macos/build.sh` (есть ли в `lib/macos_arm64`) или проверить адресный отказ «Worker lacks VolumeDesc=1» |
| Hair / Fur / Curves (12.11, 02.12) | Hair Material, Principled Hair, Cloner-сплайны, Fur, Hair and Fur в стиле Cinema | Сборка, IPR и Final на Metal |
| Subdivision / displacement (G3) | Catmull-Clark через OpenSubdiv, true displacement | Mac worker **без OpenSubdiv**: включить в mac-сборке или проверить отказ |
| Motion blur (17.11) | Shutter sampling, движение камеры/объектов/деформаций, Motion Vector AOV | Сборка, Final на Metal |
| AOV, Light Groups, Puzzle Matte (10.11–17.11) | Z-Depth в Save Here, AOV в IPR, Light Groups (+Remainder), Puzzle Matte | Сборка, IPR/Final |
| Камеры и инстансы (17.11, 01.12) | Проекции/clipping камеры, G1 shared-geometry instances, Multi-Instance, общие клоны, параллельный экспорт мешей | Сборка; память и скорость на unified memory |
| Final render (16.11–17.11) | Ожидание main thread, staged transport >1 ГиБ, пропуск невидимых мешей, освобождение blobs | Проверить на Darwin shm/IPC (`src/core/platform/darwin`) |
| Cyclex IPR / RenderView (11.11–01.12) | Инспектор, IPR Test со всеми вкладками, Final frame, Copy с alpha, Region, низкая задержка навигации, прогресс загрузки с Esc | Сборка, DPI/Retina, копирование в буфер на macOS |
| VP1 viewport IPR (01.12) | IPR прямо во вьюпорте Cinema | Отдельная проверка на Mac (ранее Viewport IPR на Mac не регистрировался) |
| SP1 события сцены (12.11) | Event-driven обновления, idle audit | Сборка |
| Save Here (19.11) | Относительные папки, EXR chromaticities | Пути POSIX, сохранение на Mac |
| Render Settings (17.11) | Use Default Light | Сборка |

Порядок: сначала сборка worker + plugin без ошибок (RP3), затем группы по одной; результаты Mac-проверок записывать в этот раздел и в KNOWN_ISSUES.

## P1 — исправить и принять текущую реализацию

| ID | Действие | Критерий |
|---|---|---|
| M12 | Принять отдельную Triplanar (source) | Image Texture → Triplanar.Image → материал; XYZ/Same Image, Scale/Offset/Rotation, World/Object/Reference, ошибки missing/duplicate/singular. Reference Object — по уникальному имени; chooser не сделан |
| I2 | Принять RGBA/alpha, этап 1 | Восемь сценариев ниже; Save > Alpha Channel даёт прозрачный фон в IPR/PV/файле/Team; Float32 до кодирования; без checker и ошибок ассоциации. Не пройдено |
| I1 | Принять два IPR и PV profiles | Пять сценариев ниже; lifecycle/CM/Undo без stale frame и второго worker |
| M9 | Принять фикс чёрного Base Color при отсоединении Gradient Texture (source) | В живом IPR отсоединение последней текстуры возвращает заданный цвет без Reload; Undo/Redo; общий материал у двух объектов. Не собрано. Причина — KNOWN_ISSUES |
| M1 | Принять source-fix раннего final; локализовать initial texture load | Empty provider poll не финален; текстуры без чужого объекта и Reload; корректная инвалидация и освобождение |
| M2 | Принять source-space handling; объяснить высветление IPR | sRGB/Raw/Linear Rec.709 сохраняются; неподдержанный профиль адресен. Причина найдена (source): повторное кодирование sRGB; приёмка не проведена |
| M3 | Принять UV provenance; исправить Corn Plant MissingUv | Доказан путь source → Cloner/cache → binding/UV; нет magenta и потери назначений |
| A0 | Принять исправление пустых tag descriptions | Три layouts/choices/границы и Undo; numeric IDs сохранены |
| A1 | Принять native drop/category/names | Сценарии authoring ниже; EN/RU; совместимость со старыми сценами |
| A2 | Принять Scene Converter: native макет + Source/Auto (source) | Вкладки и аудит; Source sRGB/Linear/Raw, Auto, Non-Color; Analyze без изменений; Convert с Undo. Известно: Convert вешает Cyclex Object (Volume) на каждый Pyro Output без тега |
| T1 | Принять Camera/Light/Object Override и иконки | Source/OFF → seed/ON → OFF/ON, наследование, анимация, Undo; IPR/Final; три иконки |
| L1 | Принять native/RS Spot/Sun/Dome/IES | Units, projection, resources, generated lights; CPU/OptiX/NET; без повторной отправки geometry |
| L4 | Принять RS-свет: Spread, Portal, Temperature, ray-контрибуции, warnings. Откачено 2026-11-19 | Spread = π·значение; RS Portal как Area Portal; Temperature → Kelvin→RGB; ray-флаги света; Dome grade; прочее — warning. Перед возвратом выяснить, почему IPR слал дельты в статичной сцене. Нужны plugin и worker вместе |
| R1 P1 | Принять Picture Viewer/Render Settings | Output/Region/camera/color/alpha, миграция settings, два Final, отмена и закрытие. Source: ожидание до 120 с, USERBREAK при отмене. Установка и runtime не проверены |
| R2 P1 | Принять Team animation/single-frame | Два и более машин; frames/tiles/assets/version/retry/cancel/denoise/VRAM |
| P1 | Принять PointCloud fixes | Counts/channels/tombstones/late ACK; matrix/material/rays; IPR/Final/.47 |

## P1 — тяжёлые сцены IPR

Перед каждым прогоном сохранить сцену; после блока — Stop в IPR.

| ID | Действие | Критерий |
|---|---|---|
| HV1 | Проверить режим Instance | 500 → 5 тыс. → 20 тыс. клонов: старт, строка состояния, Esc, отказ по памяти; разные объекты, Vertex Color и деформация не склеиваются |
| HV2 | Проверить экспорт геометрии | Phong, Normal tag, scale −1, вырожденные полигоны: IPR и Final как прежде |
| HV3 | Измерить деформацию ~1 млн полигонов | Трасса анимированного Bend до решения о Phong и записи в worker |
| HV4 | Проверить регресс | Reload, Stop во время загрузки, Picture Viewer после IPR, смена документа; Validate |
| HV5 | Вложенный Cloner с Flat на внутреннем | Нет мадженты UnresolvedAxis; Flat на внутреннем и внешнем; Instance и Multi-Instance |
| HV6 | Материал UVW на самом Cloner | Multi-Instance идёт массивом (быстро), вид прежний |
| HV7 | Принять проекции тега в шейдере (source, не собрано) | Flat/Cubic и др. с тега вне меша: единая проекция на все клоны без отдельного меша на клон |
| HV8 | Объединение одинаковых мешей между объектами | Правка или удаление владельца отцепляет остальных; нет чужого меша и stale ACK |
| HV9 | Массив инстансов для Final | Motion blur и Team Render не теряют клоны; память Final ниже |
| HV10 | Live Update при перетаскивании | On Release и Manual действуют в PollMotion; выбранный объект всегда живой |

### Hair/Fur, проекции и служебные меши

До начала сохранить сцену; plugin и worker ставятся парой; после каждого пункта Stop.

| ID | Что проверить | Приёмка |
|---|---|---|
| HF1 | Fur базовый: Sphere + Fur, Hair Material по умолчанию | Мех виден, цвет и толщина как в Cinema |
| HF2 | Укладка Frizz, Curl, Clump, Kink в IPR | Форма Fur и Hair меняется сразу |
| HF3 | Fur: Variation, Randomize, Density, Comb (карты вершин) по одному | Frizz сохраняется (ApplyMaterials); предупреждение о приближении |
| HF4 | 100 тыс. и 1 млн прядей | Время, Esc, память; лимиты дают сообщение, не падение |
| HF5 | Деформер и анимация источника | Пряди следуют; укладка не прыгает |
| HF6 | Fur по выделению полигонов; Fur без источника | Только выделение; без источника предупреждение, рендер идёт |
| HF7 | Hair без тега Cyclex Object | Рендерится с укладкой; тег только уточняет |
| HF8 | Материал Cyclex на Hair/Fur; прозрачность Hair Material | Тег на самом объекте действует; Strand Colour, Alpha |
| HF9 | Скрыть, удалить, Undo; выключить и включить Hair, Fur | Исчезает и возвращается |
| HF10 | Hair внутри меша с материалом (Hairstyle Man; Simple Giraffe) | Цвет из Hair Material, материал родителя не наследуется; IPR и Final |
| HF11 | Cloning: Clone 0 и 3, Set Roots, Root/Tip/Scale/Variation | Цвет и толщина одинаковые, форма меняется; текстура Color повторяется |
| HF12 | Толщина Root/Tip, кривая и Variation, Clone 0 и 3 | Как в рендере Cinema |
| HF13 | Два Hair Material, второй через Hair Selection | Каждый на своих прядях, включая клоны |
| HF14 | Цвет и толщина во время IPR | Обновляется, Cinema не падает; Hair Material не перечитывается раз в 2 с |
| HF15 | Final (Picture Viewer) для Hair и Fur | Как IPR; служебные меши `__hair_dummy_ignore__` не видны |
| HF16 | Яркость волос против Standard (Hairstyle Man) | Отделить свет от Principled Hair; в Cyclex Final волосы темнее |
| PJ1–PJ2 | Simple Giraffe Spherical; Sphere и Cube: Spherical, Cylindrical, Flat, Cubic, Frontal, Shrink, ось повёрнута | Нет мадженты; совпадает с Cinema |
| PJ3–PJ4 | Spherical/Cylindrical Offset U 20%, Tiles 2, отрицательные Tiles; Flat и Cubic на Cloner (Instance, Multi-Instance) | Шов как в Cinema; картинка одинаковая, Multi-Instance быстрый |
| PJ5–PJ7 | Движение Cloner с проекцией; тег на примитиве внутри Cloner; Normal Map с Flat, Cubic, Spherical | Текстура едет с Cloner (плавность оценить); у клонов своя текстура, меш общий; рельеф не вывернут |
| PJ8 | Frontal при повороте камеры | IPR и Final одинаковы |
| DG1 | Разобрать `__hair_dummy_ignore__` | В Final прочитаны как меши с тегом Material (источник не подтверждён); исключить из захвата |
| DG2 | Ошибка IPR при перезапуске (`cuModuleGetGlobal kernel_params: Invalid handle`) | Наблюдалась после остановки IPR; повторить |

## P2–P3 — работа над рендером

| ID | Действие | Критерий |
|---|---|---|
| L5 P2 | Недостающие RS-свет → Cycles (Dome Tex1, Back Plate, Bi-Directional, Area Mesh/Cylinder, Sun Saturation, Horizon) | Include/Exclude → Light/Shadow Linking (уникальные наборы ≤63; нужен object id в проводе); Back Plate как camera-only фон; legacy snapshot-путь без Portal |
| I3 P2 | Принять native tabs, этап 2 (source) | Вкладки и Cyclex без Prototype; только подключённые controls; значения старых сцен сохраняются |
| I4 P2 | Принять общий Look/corrections toggle, этап 3 (source) | Одни настройки и processor документа; Linear/sRGB/OCIO; одно преобразование; alpha неизменна |
| R5 P2 | Принять Save Here, этап 4 (установлено в исходном; source-fixes) | Сохранение `<project>/renhrere/0000.exr`; IPR→EXR с OCIO view; PNG8/16, EXR16/32, Separate Alpha; alpha association gate открыт |
| R6 P2 | Подключить AOV после базового Saver | IPR-просмотр AOV в меню каналов, перезапуск IPR при смене набора; Source: 21 пасс, нативный Cinema AOV. Не подключены ID, cryptomatte, motion, shadow catcher, light groups |
| I6 P2 | HTML inspector спайк | Закрыт: DPI и вёрстка неприемлемы (наблюдение пользователя); выбран нативный UI |
| I7 P2 | RenderView v2 и Post-FX пины | Этап 1 установлен; принять DPI, dock, Look→frame p95 <100 мс на 1920²; этап 2 — Look-цепочка в Render Settings, 3D LUT, пин «в файл» |
| I9 P1 | Принять RenderView v4 | Меню Cyclex/Add/Material; References Over/Under/Wipe, Snapshot A/B; Add Save Here + Undo; show/hide во время IPR; сборка и host не выполнялись |
| I8 P2 | Принять один профиль Render Settings + IPR only (установлено) | Final quality даёт IPR = Final; Final/PV/Team не изменились. Denoise OFF→ON→OFF→ON во время IPR, Pause→Denoise→Resume, Undo — source 2026-11-16, не проверено |
| M5 P1 | Принять фикс чёрного нового материала | Add → Cyclex Material на выделенный куб в живом IPR сразу даёт серый 0.8 без Reload; то же для Particle/pointcloud |
| A3 P2 | Принять Add-кнопки, вкладки тегов, слайдеры нодов | Add: Material, Camera из вида, Area/Dome RS и native fallback; вкладки Emission/Shape в тегах; слайдеры 0.001; UV по умолчанию |
| A4 P2 | Секвенции в Image Texture (группа Animation) | Собрано, не установлено. Mode Off/Once/Loop/Ping-Pong, Timing, Range, Loops, Start Offset; Start=End — автодиапазон по папке; меняется при скрабе таймлайна |
| L6 P1 | Принять RS Sun & Sky → Cycles Sky Texture (source) | Dome-источник с kSky → Sky Texture (Hosek/Preetham/Clear Sky); солнце = связанный RS Sun или Altitude/Azimuth; небо и направление сверены с RS. Пользователь 2026-11-27: работает, но подтормаживает — разобрать, что IPR пересылает при правке. ID повторяется с L2 P2 |
| L2 P2 | Проверить RS Dome с HDRI | Обычная уличная HDRI видна в фоне и освещает; rotation/flip/mirror ball; asset:// URL и локальный EXR |
| I5 P2 | Принять подготовленный Pause/resume Test | Native pause + latest request/ACK; тот же worker/Session/samples; безопасный Stop |
| M4 P2 | Материалы, проекции, C4D Layers | Livery/Monstera/Office; nested shaders; projected Normal/Bump; selection/tag-stack; native↔converted parity |
| D1 P2 | Принять Feedback, polling/readiness и расписание материалов | Adjacent counts/order/severity верны; здоровые материалы не ре-транслируются чаще 30 с; нет IO spin/starvation |
| D2 P2 | Измерить интерактивность IPR | Метрики ниже; P0 важнее FPS. Source: бюджет 6 мс/опрос для тяжёлых анимированных корней; сцена с тяжёлой симуляцией не подвисает. Политики Live Update (Live / On Release / Manual) |
| P2 P2 | Принять Color/Alpha/preset; реализовать typed User Data | Явная команда, Undo, EN/RU; Color/Alpha в IPR/Final. Scalar/Color/Vector User Data не реализованы. Пользователь 2026-11-27: цвет частиц не передаётся; в меню IPR Add нет материала частиц |
| P3 P2 | Custom Objects и cache/Cloner audit | Native prototypes; конфликт Cloner согласован; Download On/Auto/Off и render-copy; нет молчаливых сфер |
| R3 P2 | Distributed frame-wide Time Limit | Общий бюджет кадра; до реализации отклонять только эту опцию |
| R4 P2 | Stereo / штатный Multi-Pass, scripts/CLI/Queue | Отдельный safe capture, capability и acceptance; без тихой подмены Combined |

## P2 — гипотеза parsertest

Объём и границы — ROADMAP (раздел parsertest). Сборки и host-запуски — по отдельной команде.

| ID | Действие | Готово когда |
|---|---|---|
| SP0 | Анализ U-Render и текущего IncrementalScene | Source-анализ записан (live update по EXECUTIONFLAGS, хэш сырых данных, инстансы, вьюпорт через Draw). Baseline D2 не снимался |
| SP1 | Разработать SceneDescription + дифф за флагом | Описание заполняется существующим reader; дифф даёт те же delta keys; incremental == full capture; старый путь по умолчанию |
| SP2 | Разделить Mesh (prototype) и Instance | Один upload geometry; matrix-only без resend vertices; удаление/Undo/negative scale; основа G1 |
| SP3 | Сверка с worker по манифесту | После reconnect/нового epoch досылается только недостающее; нет stale ACK и смешивания эпох |
| SP4 | Политики live-обновления по категориям | Off / After Edit / On для Transforms, Camera, Lights, Materials, Geometry, Instances, Settings; After Edit не теряет правки до ACK |
| VP1 | Спроектировать IPR во вьюпорте C4D (после SP0) | Механизм вывода кадра из публичного SDK; Draw не читает сцену; один worker с RenderView. Source: прототип, цвет и геометрия сетки PASS по одному наблюдению; рендер в размер вьюпорта — source, не собрано |
| SP-gate | Решить go/no-go | D2 не хуже baseline, меньше пересылки geometry, IncrementalScene не усложнился; иначе ветка закрывается без слияния |

## P2–P3 — расширение Blender/Cycles

Сверка и зависимости — ROADMAP (раздел Blender/Cycles). Эта очередь не разрешает сборки и тесты.

| ID | Действие | Критерий / статус |
|---|---|---|
| M6 P2 | Принять source-only Ramp/Noise/Voronoi; продолжить utilities | Gradient→RGBRamp, Noise 3D fBM, Voronoi 3D F1 и capability. Сборки нет. Math/Fresnel и остальные modes — будущие |
| M7 P2 | Принять source-only расширенный Principled | 14 дополнительных inputs, type22/31 sockets; neutral → старый type1/17; old worker отказывает до вычислений. Thin Wall не подключён |
| M8 P3 | Принять source-only Translucent/Glass/Metallic/Toon | Assets и native factories; IPR/Final/CPU/OptiX не проверены. Refraction/Glossy/Holdout — будущие отдельные узлы |
| M13 P3 | Отдельные closures Glossy/Refraction/Sheen/Holdout + Ray Portal BSDF | После M8. Ray Portal отделён от Light Portal; старый worker отклоняет до вычислений. ID повторяет M9 P1 — различать по разделу |
| M10 P2 | Утилиты Advanced Graph: Light Path, Geometry, Math, Vector Math, Fresnel/Layer Weight, Object Info | Math (41 режим) и Vector Math (30) — source+build 2026-11-10, не приняты в host. Fresnel/Light Path/Geometry/Object Info — source+build; CPU-превью для них нет |
| M11 P3 | OSL Script node | Изолированный конвейер с OSL (только CPU, capability OSL); ошибки компиляции в Feedback; при OptiX явный отказ, без CPU fallback |
| N7 P1 | Принять source-only превью текстурных нодов | Image, Gradient→Ramp, Color Ramp, Mix Color, Normal Map, Bump и др. — Solo-превью CPU-evaluator. Пользователь 2026-11-27: превью есть не у всех нод; проверить какие нет |
| N8 P1 | Принять source-only CPU Noise/Voronoi | Порт ядер pinned Cycles в evaluator; превью и вьюпорт вместо константы; по строкам на всех ядрах. При detail 15 редактор не подвисает, отмена работает |
| N12 P1 | Принять source-only процедурные текстуры (MaterialNodes=11) | 8 нод: Noise 1D–4D, Voronoi, Wave, Brick, Gabor; IPR/Final против Blender; старые Noise/Voronoi сцены — прежний вид. Source, не собрано |
| N9 P1 | Принять source-only превью материала шариком (Cycles) | Shaderball рендерится отдельным процессом, по одному рендеру, задержка 300 мс; ошибка → свотч. Пользователь 2026-11-27: шарики в порядке |
| N10 P1 | Мгновенный CPU-шарик (уровень 0), source-only | Миниатюры за доли секунды; металл, глянец, текстура узнаваемы; нет зависаний Material Manager. Normal map не учитывается |
| N11 P1 | Постоянный preview-worker для шарика (уровень 1) + кэш | Одна сессия, закрытие через 30 с простоя; кэш по отпечатку графа; уступка GPU при IPR. Source 2026-11-09/17: приоритет активной сцены. Цель: миниатюра ≤0.3 с после прогрева |
| N13 P3 | Классические шейдеры Cyclex для слотов C4D (Displacer, Fields) | Отложено. Подменю Cyclex: Noise, Voronoi, Checker, Wave и др. Нужны новые plugin ID и ресурсы |
| N14 P3 | Остальные ноды Cycles | Приоритеты внутри: Attribute/Color Attribute (пустое имя — первый Vertex Color; Пользователь 2026-11-27: Vertex Color работает), RGB Curves высокий, остальные средний/низкий. OSL, Raycast — по запросу |
| G3b P1 | Принять ноды смещения и адаптивное подразбиение (MaterialNodes=12) | Пользователь 2026-11-27: Displacement ок, маджента на подразбиваемом меше с UV ок, Dicing Rate «вроде не работает» — разобрать. Source: IPR и Final, Object Tag Subdivision |
| G3 P3 | True displacement + adaptive subdivision | G3a source+build 2026-11-10: Bump/True/Both в Material Output; True перезаливает меш из модели без накопления. G3b — см. выше. Память и время на контрольных сценах |
| LL1 P2 | Light Linking / Shadow Linking (Cycles 3.2+) | В worker нет receiver_light_set/light_set_membership/blocker_shadow_set; нужны UI, поле в delta-протоколе с capability, Final-сверка с Blender. Скрытые меши в Final не экспортируются |
| G1 P2 | Общая geometry и native mesh instances | Этап 1 source, не собрано. Повторный визит полигона = инстанс: Mesh/UV не пересылаются, один ccl::Mesh. Не сделано: дедуп между корнями, Cloner в Instance-режиме |
| C1 P2 | Проекции камеры и клиппинг | Source, не собрано. Perspective, Ortho, Equirectangular, Fisheye, Mirror Ball, Cylindrical; Near/Far → Cycles. Пользователь 2026-11-27: fisheye-камеру исправлять |
| R7 P2 | Cryptomatte Object/Material/Asset | Часть этапа 5 после R6: stable names из C4D; multilayer EXR с манифестом; совместимость с Nuke/AE; не проходит Look и denoise |
| R8 P2 | Motion blur (transform/deformation/camera) + Motion Vector AOV | Source 2026-11-17, не собрано. Final: N захватов в моментах шаттера → Object/Camera motion; IPR без blur. Не подключено: per-object steps, движение света. Приёмка: вращающийся куб, деформер, камера, Rolling Shutter, Vector в EXR |
| R9 P3 | Видео MP4 после покадровой секвенции (Save Here → File) | Галочка (по умолчанию выкл.); кодирование встроенным кодировщиком Cinema, без ffmpeg; при ошибке кадры целы с предупреждением. Не начато |
| R10 P2 | Light Groups + Puzzle Matte (IPR и Final) | Source 2026-11-17, не собрано. Light Group в теге света → `LG_<имя>`; Puzzle Matte 8 слотов по Pass Index; приёмка: 2+ группы и матт в IPR и Final, сумма ≈ Combined. Team не подключён |
| G2 P3 | Scatter на готовых C4D генераторах | После G1/P3: Cloner/Matrix/Custom Objects с density/masks/seed; без дубликатов памяти; публичный evaluated output |
| H1 P2 | Native Spline + Hair → Cycles Curves (CurveDesc=2) | Установлено в исходном репо; Final-рендер Hair через MCP ок; host-приёмка не запускалась; UV/image bindings, cache и attrs не подключены |
| H2 P3 | C4D Hair + Principled Hair Material | H2a–H2c source; Final через MCP ок; IPR-проверка галочки не сделана. Пользователь 2026-11-27: работают не все эффекты Hair tag — составить список и доделать |
| H3 P2 | Принять Cinema Fur (Ofur) и укладку Hair | Source 2026-12-01. Fur на Sphere и деформируемом меше; все каналы Hair Material; ошибка одного объекта не останавливает рендер |
| V1 P3 | Homogeneous volume materials | Principled Volume/Scatter/Absorption + Volume output; source+build 2026-11-10; Attribute/VDB-гриды (V2) не подключены; приёмки нет |
| V2 P3 | VDB / volume grids | Установлено в исходном репо; Volume Builder Fog рендерится через MCP. IPR и приёмка не проверены; готовые Cycles/OpenVDB механизмы, без нового solver |

## B2 — этапы порта macOS

Объём и решения — ROADMAP. Первая цель — arm64 / Cinema 2027; на Mac переносится только RenderView, legacy IPR не собирается. Source-снимок перенесён 2026-11-05; preflight на Mac не выполнялся.

| Этап | Действие | Критерий завершения |
|---|---|---|
| B2 P3 | Порт Apple Silicon / Cinema 2027 | OS adapter → CPU → Metal → OIDN → arm64 package; статусы source/build/install/runtime раздельно; build не принят |
| B2.0 | Зафиксировать sources и Mac preflight | Commit + dirty receipt; chip/RAM/macOS/Xcode/Metal/SDK/CMake/Python/Cinema; pinned libs и deployment target |
| B2.1 | Выделить Windows OS adapter | Windows IPC/ACK/mailbox сохраняются; shared targets без windows.h; проверки только по отдельным командам |
| B2.2 | Darwin transport/OS glue, native CPU build | Запуск, HELLO, scene load, RGBA, ACK; partial I/O, timeout, cancel, EOF, child reap; пути с пробелами и кириллицей |
| B2.3 | Принять локальные CPU IPR/Picture Viewer | Камера/свет/материалы/геометрия, Pause/Resume/Stop/Reload; два Final; checker не попадает в файл |
| B2.4 | Подключить и принять Metal | Device/MetalRT/kernel status, BackendMetal=1; отказ при отсутствии GPU без fallback на CPU; CPU/Metal color и alpha сопоставлены |
| B2.5 | Подключить и принять OIDN | DenoiseOIDN=1; clean/noisy fixtures; alpha неизменна; ошибка видна, без тихого отключения |
| B2.6 | Полный runtime и повторяемый Mac build | arm64 .xlib, worker, dylibs, Metal resources, res, licenses, manifest, dSYM; пакет работает вне build-деревьев; pair install/rollback |

## P3 — поставка

| ID | Действие | Критерий |
|---|---|---|
| B1 P3 | Принять source receipts; продолжить воспроизводимую Windows сборку | Helper source-only: archive/hash/worker ID/input guards. Остаются clean checkout, matching PDB, installer/rollback, presets; CI отдельно |
| B3 P3 | Подготовить публичную поставку | Maxon-issued IDs и совместимая миграция; licensing; подпись; полный runtime package |

## Сценарии приёмки

Общее для всех маршрутов: удаление, смена документа и Stop; совместимость worker и прежних сцен; нет stale ACK и лишней пересылки geometry. Конкретные запуски и численные baseline согласуются отдельно; PASS по этим сценариям не выставлен.

### I2 (alpha)
- Alpha 0 / 0.5 / 1 и текстурный cutout: Float32 без 8-битной ступени; RGB и alpha одного epoch/generation.
- Transparent Background + HDRI: A=0 на фоне, окружение продолжает освещать; края на белом и чёрном без ореолов.
- Cinema PNG8/PNG16/EXR × Straight Alpha ON/OFF отдельно для 2026.3 и 2027; Save во время кадров и после Stop — целая публикация.

### I1 (IPR/PV)
- Два окна и RestoreLayout при одном observer и worker; второй Start отклоняется до cleanup; dock/resize/show-hide при IPR и loading.
- RGB/Alpha/BW, под/над, opacity, cover/contain/stretch, missing/oversized/ICC; пути с пробелами и кириллицей.
- CM из IPR и Render Settings, Undo/Redo, AgX/ACES, display/view OFF; IPR↔PV color parity; последний кадр после Stop без stale generation.

### A0–A2 (authoring, конвертер)
- A0: три descriptions/choices/границы; значения после Undo, save/load.
- A1: PNG/JPEG/EXR drop на canvas; несколько stills с пробелами и кириллицей; UDIM — warning; старая сцена после reopen без изменений ID и links.
- A2: Analyze не меняет сцену; Convert — одна Undo-группа и rollback; скрытые и вложенные объекты; existing Override; renderer OFF/ON; compact dock/DPI.

### T1
- Source/OFF → seed/ON → OFF/ON, наследование, анимация, Undo; lens fit landscape/portrait; Override атомарно заменяет ancestor state.
- Иконки трёх тегов; edits без unchanged geometry; .47 сцены сохраняют animated/native source behavior.

### L1 (свет)
- CPU/OptiX Point/Spot/Area/Sphere/Sun/Dome/Portal/IES; cone, blend, Sun angle и EV сверены с независимой моделью; без скрытой energy compensation.
- Multiple Domes, HDRI rotation, mirror-ball; missing/invalid IO; Stop/cancel/close во время loading.
- Старый worker отклоняет extended revision адресно; Team ≥2 hosts; Override OFF / first ON / Undo / .47.

### M1–M4 (материалы, UV)
- M1: первый TakeOutput до Compute не завершает запрос; последняя iteration и terminal failure завершают; cancel и close без утечек.
- M2/M4: RS image spaces sRGB/Raw, explicit Linear Rec.709; URL и links сохраняются; IPR/native parity без слепого gamma fix.
- M3: на Corn Plant сопоставить object/binding IDs и exported_uv_count; missing tag, count mismatch, non-finite карты; diagnostic packet валиден UTF-8.
- M4 (Livery, Monstera, Office): nested Bitmap/Normal; Flat/Cubic offsets; GetMaterial()/ID вместо index; Undo и live edits. Не обещание полной поддержки промежуточных узлов.

### R1, R2, R5–R6, P2, P1
- R1: settings migration, CPU/OptiX, два Final; close PV, exit и cancel без host-crash; first-error context сохранён.
- R2: frame distribution и tiles без швов и пропусков; retry/disconnect/cancel; без silent fallback.
- R5: Save Here — Stop до/после encoding не даёт false success; temporary files удаляются; пара Beauty/Alpha не атомарна.
- R6: Z/Normal/Emission и 21 AOV без Post Effects; Undo/Off; EXR32 Multi-Layer ON/OFF. Пользователь подтвердил дефект имени `…_aov_1.0001`: проверить отдельные файлы, Unicode и повторный кадр.
- P2 (Color/Alpha): один Undo/Redo, без reassign в обоих меню; Color/Alpha из ParticleGroup в IPR/Final.
- P1 (PointCloud): counts/channels; late ACK; IPR/Final и старый worker.

### D1 и I4 (Feedback, polling, Look)
- Feedback: одинаковые code/text/context с новой серьёзностью дают новый entry; repeats не чаще 1 с/entry; Export JSONL сохраняет counts.
- Material polling: selected + registry обрабатывают материал один раз за проход; ready-карты будят ожидающие; expired material освобождает pending counter.
- I4: OCIO config failure или пустой required profile — адресный отказ до публикации Look; Display OFF с недоступным config даёт linear target.

### I5 (Pause/Resume)
- CPU и OptiX: пауза на loading и между samples; быстрые Pause→Resume→Pause; duplicate/unknown ACK не показывает новое намерение выполненным.
- Камера, материал, свет меняются во время паузы без capture и resend; после Resume применено текущее состояние.
- Stop, Reload, close, выход из паузы: cancel будит wait, cleanup освобождает ресурсы; старый worker без PreviewControl — Pause недоступен, IPR работает.

### D2 (метрики)
- Цели, не измеренные результаты: warm observation→ACK P95 ≤150 мс; ≥5 кадров/с; при drag ≥2 новых кадра за 2 с.
- Burst, Undo, Stop, Reload и IPC loss не теряют данные до ACK; incremental scene совпадает с independent full capture.
- Process.Responding и повтор старого кадра не доказывают отзывчивость.

### N1–N6 (ноды, source)
- N1: Asset Browser — Cyclex в Nodes, 6 подкатегорий EN/RU. N2: Standard Surface → Output; пресеты Toon/Glass/Metallic/Translucent.
- N3: группы портов сворачиваются; старые материалы без потерь. N4: Gradient → Ramp Fac; Noise следует tiling и проекции тега.
- N5: Glass/Metallic во вьюпорте приближённо. N6: Noise/Image → Displacement даёт Bump; старый worker (MaterialNodes=1) отклоняет адресно.

### M6–M8 (материалы, source)
- Ramp Fac от Image/Noise/Voronoi; hard stops, 1/64 knots, nonfinite и truncated payload; LUT quantization на резких переходах.
- Principled: neutral → старый type1/17; каждый extra → type22/31; defaults, копирование, converter preserve; SSS units, anisotropy, coat normal.
- Старый worker отклоняет новый граф до вычислений; Stop, удаление и Undo без stale кадров и утечек.

### H1 (Curves)
- Curves OFF на старых сценах — прежний вид; open/closed, Bezier/B-Spline, углы, negative и nonuniform scale.
- Удаление тега, смена документа, Undo — retirement, VRAM на плато; malformed, NaN, truncated данные — нет partial ACK и out-of-bounds.
- Runtime не принят; host-приёмка не запускалась.

### Приёмка 2026-11-10 (M2, G3a, M10, V1)
- M2: тёмная sRGB-текстура не светлее прежнего вида в IPR и Final; Linear/Raw/ACEScg и HDRI без изменений.
- G3a: Displacement True/Both на плотном меше; правка Scale 5–10 раз не накапливает; возврат в Bump восстанавливает меш.
- M10 и V1: Math, Vector Math, Fresnel, Layer Weight, Light Path, Object Info; Principled Volume — туман внутри куба; Emission/Blackbody светятся; старые сцены не меняются.

### B1, B2 (упаковка и macOS)
- B1: CheckOnly не меняет package и IDs; неверный pin или compiler failure — нет complete=true, прежние пара и latest.json целы; matching PDB проверяется отдельно.
- B2: local IPR/PV — первый gate; Mac NET не объявлять поддержанным до отдельных запусков; статусы Windows и macOS раздельно.
