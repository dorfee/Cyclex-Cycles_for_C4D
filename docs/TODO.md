# Единая очередь работы

Здесь все действия, приоритеты и критерии приёмки. Будущий объём/порядок —
[ROADMAP](ROADMAP.md), поставка и фактические наблюдения — [STATE](STATE.md).
Слова «исправить / проверить / разработать / проанализировать» различают тип работы.
Таблицы и сценарии не являются разрешением: каждая сборка, установка и конкретный
автоматический/host/render запуск требуют отдельной команды пользователя.

## Сейчас

Установлена пара plugin + worker из сборки **local-20261112-225535-883** (SHA сверены;
откат — build/backups/20261112-before-221412 и 20261112-kernels-before-nanovdb).
Она содержит: Hair → Curves с Hair Material (слои, толщина, прозрачность, Strand
Colour → Principled Hair), Fur-предупреждение вместо падения, исправление вылета
Hair + Curves, V2 объёмы (Volume Builder/Fog → VDB, Volume-only вариант материала)
и обновлённое CUDA-ядро с NanoVDB. Агент проверил через MCP только Final-рендер
тестовых сцен; IPR, host-приёмка и runtime-проверка галочки на лету не сделаны.

Предыдущая установленная пара (2026-11-03, I2–I8/M5/A3) — см. STATE, раздел «Установленная пара».

Следующее: пользователь смотрит демо-сцену `local/scenes/hair_vdb_showcase.c4d`
(Final), затем решает по IPR-проверке объёмов и по приёмке H1/H2. Build/install/host
запуски — только по отдельной команде; MCP Cinema — только разрешённые действия.

## P1 — исправить и принять текущую реализацию

| ID | Действие | Критерий |
|---|---|---|
| M12 | Принять отдельную Triplanar (source only) | Прежний Image Texture UI, видимость Triplanar в поиске/Texture, Image Texture.Color → Triplanar.Image X → материал; XYZ/Same Image, ширина/кривая, Scale/Offset/Rotation, World/Object/Reference manual/object, unit, изменение reference в IPR, missing/duplicate/singular ошибки; старые сцены/старый worker, image color/data, native viewport fallback/plane thumbnail. Reference Object пока по уникальному имени; native chooser не реализован. Сборка/host/render только по отдельной команде |
| I2 | Принять RGBA/alpha, этап1 | Восемь сценариев ниже + Save > Alpha Channel ON сам даёт прозрачный фон (Film Transparent, Feedback render.alpha_source) в IPR/PV/файле/Team; Float32 до кодирования, нет checker/ошибок ассоциации |
| I1 | Принять два IPR и PV profiles | Пять сценариев ниже; lifecycle/CM/Undo, без stale frame и второго worker |
| M9 | Принять исправление чёрного Base Color при отсоединении Gradient Texture (source only) | В живом IPR: заданный цвет → Gradient Color/Fac → отсоединение последней текстуры возвращает заданный цвет без Reload/restart; повторное подключение и Undo/Redo; два объекта с общим материалом, второй материал остаётся прежним; переход при оставшейся texture-ветви; scalar-only правка без лишней замены shader. Сборка и runtime-проверка правки не запускались. Причина/наблюдение: [materials-viewport](issues/materials-viewport.md) |
| M1 | Принять source-fix раннего final; локализовать initial texture load | Empty provider poll не финален; текстуры без чужого объекта/Reload, правильная инвалидация/освобождение |
| M2 | Принять source-space handling и объяснить высветление IPR | sRGB/Raw/Linear Rec.709 сохраняются; unsupported profile адресен; сопоставлены decode/source/working/view, нет слепой gamma-компенсации  **Причина найдена 2026-11-09 (source+build, приёмка не проведена):** после upstream d161ffe7 `ccl::u_colorspace_srgb` кодирует уже sRGB-байты повторно (тёмные текстуры ~10× светлее). Worker теперь передаёт sRGB как `u_colorspace_scene_linear_srgb`, свет — так же, Auto без подсказки файла — роли default_byte=sRGB/default_float=linear |
| M3 | Принять UV provenance и исправить Corn Plant MissingUv | Доказан source→Cloner/cache→binding/UV, нет magenta/потери назначений |
| A0 | Принять исправление пустых tag descriptions | Три layouts/choices/численные границы и Undo, numeric IDs сохранены |
| A1 | Принять native drop/category/names | Сценарии authoring ниже, EN/RU и совместимость .47 |
| A2 | Принять Scene Converter: native макет + Source/Auto (source only) | Панель GeDialog/иконки/сворачивание/три вкладки/2000 audit rows/узкий dock; Source sRGB/Linear/Raw, Auto, data Non-Color, fallback и конфликт профилей без случайного sRGB; skipped/partial/cancel/stale состояния. Defaults, Lights/Cameras/Renderer ON, Analyze/Convert/Undo и scope по сценариям ниже. Сборки/host приёмки этой правки нет. Source-only 2026-11-27: Convert вешает Cyclex Object tag (Volume по умолчанию) на каждый Pyro Output без тега |
| T1 | Принять Camera/Light/Object Override и иконки | Source/OFF→seed/ON→OFF/ON, наследование/анимация/Undo, IPR/Final и три иконки |
| L1 | Принять native/RS Spot/Sun/Dome/IES | Units/projection/resources/generated lights, CPU/OptiX/NET и no geometry resend |
| L4 | Принять RS-свет: Spread, Portal, Temperature, ray-контрибуции, warnings (**откачено 2026-11-19**, патч `local/backup-uncommitted/ipr-unload-hidden-and-dome-grade-20261119.patch`; перед возвратом выяснить, почему IPR слал дельты в статичной сцене) | RS Area/Portal Spread 0..1 → Cycles spread = π·значение (калибровка по картинке); RS Portal берёт PORTAL_SIZEX/Y, Tint/Multiplier/Exposure/Spread и идёт как Area Portal (Rect + Is Portal); Color Mode Temperature / Color+Temperature → Kelvin→RGB (6500 K нейтрален; физ. свет и IES); Diffuse/Reflection/Transmission/Volume scale 0 → ray visibility света (новые флаги kField 64..512, worker LightVisibility, verify в delta_scene), иные значения → warning; warnings: Bi-Directional, Opacity/Alpha, Decay None/Linear, Spot Falloff Curve (Cylinder/Mesh уже отклоняются). Dome (source): kGrade (Light field 17, 16 байт: Hue/Saturation/Gamma → HSV+Gamma ноды только при не-нейтральных значениях), Rotate on Horizon вращает кадр Dome в плагине (знак/единицы проверить глазом), warnings Back Plate/Sun Saturation/Red-Blue/Horizon и Include/Exclude (RS и C4D). Нужны plugin и worker вместе |
| R1 | Принять Picture Viewer/Render Settings | Output/Region/camera/color/alpha, settings migration, два Final/отмена/закрытие. Source 2026-11-16: при задержке главного потока >1 с Final продолжает ожидание в пределах 120 с; отмена Cinema/Maxon даёт USERBREAK, исчерпание лимита — render.main_thread_timeout, другие ошибки показывают исходный текст SDK; до успешной подготовки worker не стартует. Проверить покадровый LAMP_3line, активный/остановленный IPR и отмену во время ожидания; Release All local-20261116-142014-071 собрана, установка/runtime не проверены |
| R2 | Принять Team animation/single-frame | >=2 машины, frames/tiles/assets/version/retry/cancel/denoise/VRAM |
| P1 | Принять PointCloud fixes | Counts/channels/tombstones/late ACK, matrix/material/rays, IPR/Final/.47 |

## P2–P3 —  работа над рендером

| ID / приоритет | Действие | Критерий |
|---|---|---|
| L5 P2 | Недостающие RS-свет → Cycles соответствия (Dome Hue/Saturation/Gamma/Rotate Tex0 и warnings были в L4, откачены вместе с ним) | Include/Exclude → Light/Shadow Linking (Cycles 4+: Object.receiver_light_set/light_set_membership, уникальные наборы ≤63; нужен список object id в проводе и карта object→Cycles Object, включая instances/Cloner); Dome Tex1 и Back Plate (camera-only фон); Area Bi-Directional (два света или двусторонний меш); Area Mesh/Cylinder и Opacity/Alpha через меш-эмиттер; C4D native Falloff и Diffuse/Specular off → ray-флаги света; Sun Saturation/Red-Blue Shift/Horizon Height. Legacy snapshot-путь (scene_snapshot.h/scene_builder.h) без Portal и ray-флагов |
| I3 P2 | Принять подготовленные native tabs, этап2 (source only) | Вкладки и Cyclex без Prototype, только подключённые controls, прежние значения старых сцен |
| I4 P2 | Принять общий Look/corrections toggle, этап3 (source only) | Одни настройки/processor документа, Linear/sRGB/OCIO, одно преобразование и неизменная alpha |
| R5 P2 | Принять Save Here, этап4 (установлено; folder/profile fixes source 2026-11-11) | Подтвердить сохранение ./renhrere/$prj в <project>/renhrere/0000.exr после исправления SetFile; Проверить IPR→EXR после замены viewProfile на выходной displayProfile: текущий OCIO config/view/коррекции сохраняются без ручного выбора другого view; сопоставить Standard/AgX/ACES, Display OFF и Scene Linear, проверить PNG и alpha. Журнал выбора view не является приёмкой файла.  PNG8/16, EXR16/32, Separate Alpha; Color of the file Match RenderView/Scene Linear (OCIO rendering space)/Custom (source 2026-11-10, не собрано в установленное), EXR всегда premultiplied, профиль без отказа; открыто: alpha association gate, post layers/dithering/format options/NET/Region, gamut Cycles→ACEScg (M2) |
| R6 P2 | Подключить AOV после базового Saver | **IPR-просмотр AOV (source 2026-11-13, не собрано):** включённые пассы в меню каналов RenderView (Test), автоперезапуск IPR при смене набора; приёмка — включить AOV + Z/Normal/Diffuse Color, выбрать каждый канал в IPR, переключить галочку (IPR перезапускается), выключить AOV (пункты исчезают). Source 2026-11-10, не собрано, не проверено в Cinema: 21 подключённый пасс (aov::Connected), Output per pass нативный Cinema AOV (`VPBUFFER_AOV`, стабильный sub-ID), Cinema Save владеет файлами; прежние File/Both читаются как native enabled; wire format 3 с маской passes, User Multi-Pass только для локального Picture Viewer. Осталось: приёмка в Cinema; не подключены ID, cryptomatte, motion, shader AOV, light groups, shadow catcher, mist; Team Render Multi-Pass; Multi-Part EXR/compression; RenderView: слои AOV в меню каналов |
| I6 P2 | HTML inspector спайк — **закрыт** | Мост 3–5 мс, но DPI/вёрстка неприемлемы (наблюдение пользователя); HTML удалён, выбран нативный UI |
| I7 P2 | RenderView v2 нативно и Post-FX пины | **Этап1 установлен** (раскладка v2, гистограмма, ParallelFor+preemption, Add). Принять: DPI/второй монитор/dock, Look→frame p95 <100 мс на 1920², все прежние controls работают. **Этап2**: Look-цепочка ROADMAP 3б в Render Settings, DescriptionCustomGui/SplineData, колёса, 3D LUT, пин «в файл» на стадию, файл = RenderView для запиненных, view transform один раз |
| I9 P1 | Принять RenderView v4 | Меню-бар Cyclex/Add/Material; Spot/Sun/теги; ⧉ вставляется в Photoshop/Paint; Final/Denoise toggle; Blender config: AgX/Filmic/False Color видимо меняют кадр; References: Over/Under/Wipe, Snapshot A/B, работают в RGB; Add Save Here + Undo; выключенный Dome при Override не светит; source 2026-11-16: Cycles IPR (test) вместо RenderView (Test), клон Cyclex IPR с прежним test ID/RestoreLayout и иконкой Cyclex Object; native menu-line toggle/View menu, native tabs, гистограмма внутри скрываемой панели. Принять show/hide во время IPR/Pause, dock/RestoreLayout/DPI/клавиатуру, ширину splitter, сохранность параметров и обеих панелей; сборка/host не выполнялись |
| I8 P2 | Принять один профиль Render Settings + IPR only (установлено) | Вкладки без Final/IPR; IPR-only группа; Final quality даёт IPR = Final и блокирует IPR-поля; правка controls не пишет Final в IPR; Final/PV/Team не изменились; старые сцены — документированное изменение IPR без потери значений; source 2026-11-16: Denoise OFF→ON→OFF→ON до и во время IPR с Follow scene edits ON/OFF (Combined переключается между NOISY/DENOISED в persistent session), Pause→Denoise→Resume, busy mailbox, Undo/Redo; IPR Denoise не меняет Final-профиль. Settings-only delta не обновляет геометрию при отключённом слежении; сборка/runtime этой правки не проверены |
| M5 P1 | Принять фикс чёрного нового материала (worker tag_used) | Add → Cyclex Material на выделенный куб в живом IPR сразу даёт серый 0.8 без Reload/правки; то же для Particle/pointcloud; нет лишних рекомпиляций |
| A3 P2 | Принять Add-кнопки, вкладки тегов, слайдеры нодов | Add: Material (+назначение, Undo), Camera из вида, Area/Dome RS и native fallback с Cyclex tag, Converter; вкладки Emission/Shape/… в тегах, старые значения сохранены; слайдеры 0.001 и пределы; новый материал без UV Context, UV по умолчанию |
| A4 P2 | Секвенции в Image Texture (группа Animation) | **Собрано 20261119-160237-972-all (не установлено, не проверено в Cinema).** Порты как у RS Texture: Mode Off/Once/Loop/Ping-Pong, Timing Frame/Time/Range, Range Start/End, Loops, Start/End Frame, Frame Rate, Start Offset; Start=End — автоопределение диапазона по папке ([node-authoring](reference/node-authoring.md)). Приёмка: секвенция `name_00000.png` Loop в IPR меняется при скрабе таймлайна; Final анимации — каждый кадр свой файл; Once держит последний кадр, Ping-Pong обратно; Time при Frame Rate ≠ fps проекта; Range + Loops; Start Offset; пропущенный файл — адресное предупреждение; Off — статичный файл; Asset Browser — предупреждение; вьюпорт Cinema (Viewport Texture Preview) меняет кадр при скрабе и Play без ручного обновления материала, другие материалы не перерисовываются |
| L2 P2 | Проверить RS Dome с HDRI | Обычная уличная HDRI (не студийная) видна в фоне и освещает; rotation/flip/mirror ball; asset:// URL и локальный EXR; при отказе — адресная диагностика worker |
| I5 P2 | Принять подготовленный Pause/resume Test | Native pause + latest request/ACK, тот же worker/Session/samples, current work boundary и безопасный Stop; сценарии ниже |
| M4 P2 | Материалы/проекции/C4D Layers | Livery/Monstera/Office, nested shaders, projected Normal/Bump, selection/tag-stack и native↔converted parity |
| D1 P2 | Принять Feedback, polling/readiness и расписание материалов | Adjacent counts/order/severity/resolve/export верны; здоровые материалы не ре-транслируются чаще 30 с (журнал repeat), правки видны сразу; нет double check/IO spin/starvation; graph ops/rereads измерены |
| D2 P2 | Измерить интерактивность IPR | Метрики и сценарии ниже; P0 важнее FPS. Source 2026-11-12 (не собрано): бюджет 6 мс/опрос для анимированных/симулируемых корней, round-robin; проверить сцену с тяжёлой симуляцией (Cloner/частицы/динамика): UI не подвисает, объекты обновляются без кэша, нет застрявших корней (счётчик deferredDynamic в трассе пока не выводится). Политики Live Update (3 поля в IPR only): Live как раньше; On Release — не выбранные корни категории обновляются после отпускания мыши; Manual — заморозка до Reload; выбранный объект, камера, свет, Reload и первая загрузка всегда обновляются; старый сохранённый документ = Live у всех |
| P2 P2 | Принять подготовленные Color/Alpha/preset; реализовать typed User Data | Явная команда/Undo/EN-RU и Color/Alpha в IPR/Final; Scalar/Color/Vector/defaults пока не реализованы, без скрытой подстановки **Пользователь 2026-11-27:** цвет частиц не передаётся; в меню IPR Add нет материала частиц. |
| P3 P2 | Custom Objects и cache/Cloner audit | Native prototypes, согласован конфликт Cloner, Download On/Auto/Off и render-copy; нет молчаливых сфер |
| R3 P2 | Distributed frame-wide Time Limit | Общий бюджет кадра; до реализации отклонять только эту опцию |
| R4 P2 | Stereo/штатный Multi-Pass, scripts/CLI/Queue | Отдельный safe capture/capability/acceptance; без тихой подмены Combined |
| B1 P3 | Принять source receipts; продолжить воспроизводимую Windows сборку | Helper source-only: archive/hash/worker ID/input guards; остаются clean checkout, matching PDB/full runtime, installer/rollback, presets и приёмка; CI отдельно |
| B3 P3 | Подготовить публичную поставку | Maxon-issued IDs/совместимая миграция, licensing, подпись и полный runtime package |
| B2 P3 | Порт Apple Silicon/Cinema2027 в codex/macos | Актуальный source snapshot claud3 перенесён 2026-11-05; B2.1/B2.2 OS foundation частично подготовлен. OS adapter → CPU → Metal → OIDN → arm64 package; этапы/приёмка ниже; build/runtime не приняты |

## P2 — гипотеза parsertest (ветка `parsertest`)

Объём и границы — [ROADMAP: parsertest](ROADMAP.md#гипотеза-parsertest-описание-сцены--дифф).
Сборки, host-запуски и анализ сторонних бинарников — по отдельной команде.

| ID | Действие | Готово когда |
|---|---|---|
| SP0 | Проанализировать: U-Render  и текущий IncrementalScene | U-Render-часть выполнена 2026-11-09 (Q1–Q6 с адресами — `local/research/urender/README.md`): live update из SceneHook::Execute по EXECUTIONFLAGS с масками категорий, хэш сырых Tpoint/Tpolygon/Tnormal/Tuvw до извлечения, инстансы через Oinstance render-instance mode, вьюпорт через SceneHook Draw + общий WGL context. Карта IncrementalScene записана там же; baseline D2 не снимался. Записано, что U-Render хэширует, как обходит cache/deform/Cloner, что запускает live update и как рисует во вьюпорт; карта текущих Root/Surface/stamps/cursor → таблицы описания; baseline D2 на 2–3 сценах (лёгкая, Cloner, 1–2 млн полигонов) по отдельному разрешению |
| SP1 | Разработать SceneDescription + дифф за флагом | Описание заполняется существующим reader/Exporter; дифф даёт те же delta keys, что текущий путь; на тех же сценах incremental == independent full capture; стоимость хэширования измерена; старый путь по умолчанию |
| SP2 | Разделить Mesh (prototype) и Instance | Instance/Cloner/Multi-Instance: один upload geometry, matrix-only без resend vertices, удаление/Undo/negative scale; основа G1 |
| SP3 | Сверка с worker по манифесту | После reconnect/нового epoch worker сообщает (id, hash); досылается только недостающее, нет stale ACK и смешивания эпох |
| SP4 | Политики live-обновления по категориям | Off/After Edit/On для Transforms/Camera/Lights/Materials/Geometry/Instances/Settings в IPR settings; After Edit не теряет правки до ACK |
| VP1 | Спроектировать IPR прямо во вьюпорте C4D (после SP0 Q5) | Выбран механизм вывода кадра в editor view из публичного SDK (SceneHook/Draw, DrawTexture или иной), камера/размер/DPI вьюпорта, linear вход, HUD-статусы, Start/Pause; Draw не читает сцену (ADR 0011), один worker с RenderView; решение и риски записаны до реализации. Source 2026-12-01: прототип Cyclex IPR (Viewport), цвет и геометрия сетки PASS (124946-107); рендер в размер вьюпорта и старт без окна — source, не собрано — см. STATE |
| SP-gate | Решить go/no-go | D2 не хуже baseline, меньше пересылки geometry, код IncrementalScene не усложнился; иначе ветка закрывается без слияния |

## P1 — тяжёлые сцены IPR (после 306a772; замеры и факты — STATE, 2026-12-01)

Перед каждым прогоном: сохранить сцену; после блока — Stop в IPR (на нём пишется трасса).

| ID | Действие | Готово когда |
|---|---|---|
| HV1 | Проверить режим Instance (пункт 2) | 500 → 5 тыс. → 20 тыс. клонов: старт, строка состояния, Esc, отказ по памяти; разные объекты, Vertex Color и деформация внутри Cloner не склеиваются |
| HV2 | Проверить экспорт геометрии (пункт 4) | Phong, Normal tag, scale −1, вырожденные полигоны: IPR и Final как прежде |
| HV3 | Измерить деформацию ~1 млн полигонов | Трасса анимированного Bend до решения о Phong и записи в worker |
| HV4 | Проверить регресс | Reload, Stop во время загрузки, Picture Viewer после IPR, смена документа; Validate |
| HV5 | Проверить вложенный Cloner с Flat на внутреннем | Нет мадженты UnresolvedAxis; Flat на внутреннем и внешнем, Instance и Multi-Instance |
| HV6 | Проверить материал UVW на самом Cloner | Multi-Instance идёт массивом (быстро), вид прежний |
| HV7 | Принять проекции тега в шейдере (исходники 2026-12-01, не собрано) | Flat/Cubic и др. с тега вне меша: единая проекция на все клоны без отдельного меша на клон; одинаково для Instance и Multi-Instance |
| HV8 | Разработать объединение одинаковых мешей между объектами | Правка или удаление владельца отцепляет остальных; нет чужого меша и stale ACK |
| HV9 | Разработать массив инстансов для Final | Motion blur и Team Render не теряют клоны; память Final ниже |
| HV10 | Проверить политики Live Update при перетаскивании | On Release и Manual действуют в PollMotion, выбранный объект всегда живой |

### Тесты Hair/Fur и проекций (после следующей сборки)

До начала: сохранить сцену; plugin и worker ставить парой; после каждого пункта Stop (трасса пишется только на Stop); в ответ номер, + или −, текст предупреждения.

| ID | Что проверить | Приёмка |
|---|---|---|
| HF1 | Fur: базовый | Sphere + Fur, Hair Material по умолчанию: мех виден, цвет и толщина как в Cinema |
| HF2 | Укладка в IPR | Frizz, Curl, Clump, Kink меняют форму Fur и Hair сразу |
| HF3 | Fur: Variation, Randomize, Density, Comb (карты вершин), по одному | Frizz сохраняется (ApplyMaterials), есть предупреждение о приближении |
| HF4 | 100 тыс. и 1 млн прядей | Время, Esc, память; лимиты дают сообщение, не падение |
| HF5 | Деформер и анимация источника, движение источника и Fur | Пряди следуют, укладка не прыгает |
| HF6 | Fur по выделению полигонов; Fur без источника | Только выделение; без источника предупреждение, рендер идёт |
| HF7 | Hair без тега Cyclex Object | Рендерится с укладкой, тег только уточняет |
| HF8 | Материал Cyclex на Hair/Fur; прозрачность Hair Material | Тег на самом объекте действует; Strand Colour, Alpha |
| HF9 | Скрыть, удалить, Undo; выключить и включить Hair, Fur | Исчезает и возвращается |
| HF10 | Hair внутри меша с материалом (Hairstyle Man: Men Mesh/man; Simple Giraffe) | Цвет из Hair Material, материал родителя не наследуется; IPR и Final |
| HF11 | Cloning: Clone 0 и 3, Set Roots вкл/выкл, Root/Tip/Scale/Variation | Цвет и толщина одинаковые, форма меняется; текстура Color повторяется на клонах |
| HF12 | Толщина Root/Tip, кривая и Variation, Clone 0 и 3 | Как в рендере Cinema |
| HF13 | Два Hair Material, второй через Hair Selection | Каждый на своих прядях, включая клоны |
| HF14 | Менять цвет и толщину во время IPR | Обновляется, Cinema не падает; Hair Material не перечитывается раз в 2 с |
| HF15 | Final (Picture Viewer) для Hair и Fur | Как IPR; служебные меши __hair_dummy_ignore__ не видны |
| HF16 | Сравнить яркость волос с Standard | Hairstyle Man: в Cyclex Final волосы темнее; отделить свет от Principled Hair |
| PJ1 | Simple Giraffe, Spherical | Нет мадженты, рисунок как в Cinema |
| PJ2 | Sphere и Cube: Spherical, Cylindrical, Flat, Cubic, Frontal, Shrink; ось повёрнута | Совпадает с Cinema |
| PJ3 | Spherical и Cylindrical: Offset U 20%, Tiles 2, отрицательные Tiles | Шов как в Cinema |
| PJ4 | Flat и Cubic на Cloner, Instance и Multi-Instance | Картинка одинаковая; Multi-Instance остаётся быстрым |
| PJ5 | Двигать такой Cloner | Текстура едет с ним; оценить плавность (шейдер пересобирается) |
| PJ6 | Тег на примитиве внутри Cloner | У каждого клона своя одинаковая текстура, меш общий |
| PJ7 | Normal Map с Flat, Cubic, Spherical | Рельеф не вывернут |
| PJ8 | Frontal: поворот камеры | IPR и Final одинаковы |
| DG1 | Разобрать __hair_dummy_ignore__ | В Final (MCP 2026-12-01) прочитаны как меши с тегом Material; источник — Hair Render Cinema (не подтверждено); исключить из захвата |
| DG2 | Разобрать ошибку IPR при перезапуске | cuModuleGetGlobal kernel_params: Invalid handle, 2026-12-01 23:22, после остановки IPR; повторить |

## P2–P3 — расширение Blender/Cycles (исходники / будущий объём)

Сверка и зависимости — [ROADMAP: Blender/Cycles](ROADMAP.md#blendercycles-материалы-hair-curves-и-scatter).
Эта очередь не заменяет текущую приёмку и не разрешает сборки/тесты.

| ID / приоритет | Действие | Критерий / зависимость |
|---|---|---|
| M6 P2 | Принять source-only Ramp/Noise/Voronoi; продолжить utilities | Подготовлены native Maxon gradient→RGBRamp, Noise 3D fBM, Voronoi 3D F1 и capability. Сборки/приёмки нет; сценарии ниже. Math/VectorMath/Fresnel, остальные modes/textures и RS/classic converter mappings остаются будущими |
| M7 P2 | Принять source-only расширенный Principled | Подготовлены 14 дополнительных inputs и optional type22/31 sockets; проверить neutral→старый type1/17, units/цвет/data, SSS modes и old worker отказ до вычислений. Thin Wall и расширенный OpenPBR mapping ещё не подключены |
| M8 P3 | Принять source-only Translucent/Glass/Metallic/Toon | Подготовлены assets/native factories и Material Output links; IPR/Final/CPU/OptiX не проверены. Native viewport default явно диагностируется. Refraction/Glossy/Sheen/Holdout/Ray Portal отдельными узлами остаются будущими |
| N7 P1 | Принять source-only превью текстурных нодов | Исходники готовы, не собрано. `ConfigurePreview` (INTENT_NODE2D): Image, Gradient, Color Ramp, Mix Color, Color Adjust, Mask Multiply, RGB→BW, RGB Split, Normal Map, Bump строятся как Solo вьюпорта (`ConfigureNodeTexturePreview`, `material_viewport.inc`) и рисуются CPU-evaluator `ViewportTextureProvider` в режиме одного изображения (`_single`, `SetResult`). Остальные ноды: прежний квадрат, теперь он берёт и порт `color` (Glass/Metallic/Toon/Translucent). Проверить: Image показывает картинку с учётом Color Space (sRGB/Linear/ACEScg/Non-Color); Gradient→Ramp показывает градиент; правка порта обновляет превью; относительный путь картинки виден; превью не тормозит редактор; Noise/Voronoi остаются квадратом до N8 **Пользователь 2026-11-27 (174320-277):** превью в Node Editor есть не у всех нод. Source-only: превью HSV, Bright/Contrast, Gamma, Invert, Map Range, Clamp, Separate/Combine Color (формулы SVM Cycles), а также Separate/Combine XYZ, Mapping, UV Map, Texture Coordinate, Triplanar; проверить, у каких нод превью всё ещё нет. Source-only 2026-11-27: Fresnel/Layer Weight — сфера анфас. Жёсткие границы Fresnel — все грани были обратными (порядок вершин a,c,b), исправлено в `scene_export.cpp`, см. STATE. |
| LL1 P2 | Разработать Light Linking / Shadow Linking (Cycles 3.2+) | В Cycles есть сокеты `Object::light_set_membership`, `receiver_light_set`, `blocker_shadow_set` (`third_party/cycles/src/scene/object.h:73-75`), в Cyclex/worker их нет (grep по plugin/worker пуст). Нужно: UI (Cyclex Light/Object tag: Light Link и Shadow Link списки объектов/групп), поле в delta-протоколе для Light и Object (с capability), сборка light set masks на worker, IPR-обновление, Final + CPU/OptiX/NET сверка с Blender. Учесть скрытое-пропуск Final: Light Link ссылается на объекты, а скрытые меши в Final не экспортируются |
| N8 P1 | Принять source-only CPU Noise/Voronoi | Исходники готовы, не собрано. Порт ядер pinned Cycles (`material_viewport_noise.inc`: Perlin 3D, fBM, distortion, normalize; Voronoi 3D F1 Euclidean fractal) в evaluator: превью нода (выход Fac/Distance) и вьюпорт вместо прежней константы `viewport.procedural.approximation`. Расчёт по строкам на всех ядрах CPU (`maxon::ParallelFor`), включая Image/Ramp и вьюпорт. GPU из API превью Cinema недоступен. Проверить: на плейне рисунок Noise/Voronoi во вьюпорте совпадает с IPR при тех же scale/detail/roughness/lacunarity/distortion/randomness и tiling тега; Color-выходы; при detail 15 редактор не подвисает, отмена работает |
| N12 P1 | Принять source-only процедурные текстуры MaterialNodes=11 | Исходники готовы, не собрано (STATE 2026-11-25). Проверить: 8 нод появляются в категории Texture и создаются; IPR/Final каждой ноды против Blender при тех же параметрах (Noise 1D–4D и 5 типов, Voronoi все Feature/Metric, Wave Bands/Rings/профили, Brick Offset/Squash, Gabor 2D/3D); превью нода и вьюпорт совпадают с IPR; выходы Voronoi Position/W/Radius, Gabor Phase/Intensity связываются; старые сцены с Noise/Voronoi открываются с прежним видом (3D fBM / 3D F1); shared-тесты |
| G3b P1 | Принять source-only ноды смещения и адаптивное подразбиение (MaterialNodes=12) | **Пользователь 2026-11-27 (174320-277):** Displacement ок, маджента на подразбиваемом меше с UV ок, Dicing Rate «вроде не работает». Source-only: Displacement Method по умолчанию Both; смена Offscreen Dicing Scale пересобирает подразбиение. Dicing Rate: IPR берёт своё поле (IPR only, по умолчанию 8 px), Final — Render; действует только при Subdivision ≠ None и Space = Pixel, шаг в пикселях кадра (меньше = мельче). Сборка: первая сборка worker переконфигурирует Cycles с OpenSubdiv. Проверить: Displacement/Vector Displacement в категории Vector; Noise → Displacement → Material Output (Bump/True/Both) в IPR и Final; высота прямо в Material Output работает; Vector Displacement Tangent с картой; Object Tag Subdivision Simple/Catmull-Clark на кубе/плоскости: гладкость Catmull-Clark, рельеф True без Subdivision Surface, Dicing Rate IPR/Final, Pixel/Object, UV Smooth на UV-швах, многоматериальный объект, зеркальный объект, выключение Subdivision возвращает треугольный меш; правка материала/перемещение камеры не ломают IPR. Позже: crease из тега SDS, deformation blur подразбитых мешей, macOS OpenSubdiv. |
| N13 P3 | Классические шейдеры Cyclex для слотов C4D (Displacer, Fields, каналы классических материалов) | Отложено 2026-11-25. Подменю Cyclex в списке шейдеров: Noise, Voronoi, Checker, Wave, Magic, Brick, White Noise, Gabor как ShaderData, выборка через общие ядра `material_viewport_noise.inc`. Открыто: набор шейдеров (все 8 или Noise/Voronoi/Wave/Brick), координаты по умолчанию (UVW или Object). Нужны новые plugin ID, `.res/.h/.str`. Displacer двигает вершины C4D, рендер берёт деформированный меш (`GetDeformCache`); в материалы Cycles не конвертируются. |
| N14 P3 | Остальные ноды Cycles (шейдеры) | Ноды, которых Cyclex ещё нет после пакета MaterialNodes=13; приёмка: нативный Cycles-нод на каждый Cyclex-нод, новый уровень MaterialNodes, UI только English. **Атрибуты:** Attribute и Color Attribute (MaterialNodes=14, Mesh field 8): пользователь 2026-11-27 (174320-277) — Vertex Color/Vertex Map работают, кроме пустого имени. Source-only: пустое имя у обеих нод берёт первый Vertex Color (worker); проверить на Attribute и Color Attribute; Tangent — средний. **Шейдеры:** Subsurface Scattering, Sheen BSDF, Refraction BSDF — средний; Ray Portal BSDF — низкий. **Цвет:** RGB Curves — высокий; Mix Float/Vector — средний; Blackbody, Wavelength — низкий. **Вектор/конвертеры:** Vector Rotate, Normal — средний; Float Curve, Vector Curves — низкий. **Входы:** Camera Data, Light Falloff, Particle Info, Point Info, Volume Info, Scene Time — низкий. **Текстуры:** Sky Texture, Environment Texture — средний; IES Texture — низкий. **По запросу, без приоритета:** OSL Script, Raycast, Radial Tiling, Set Normal, AOV Output |
| N9 P1 | Принять source-only превью материала шариком (Cycles) | Исходники готовы, не собрано. Material Output, корень графа и BSDF-ноды рендерят `plugin/res/preview/Shaderball.c4d` (Backdrop+Checker, Sphere с материалом-заглушкой «Cyclex Preview», RS Sun & Sky, 2 RS Area, RS Camera) отдельным процессом воркера: захват как Final на главном потоке, без остановки IPR, по одному рендеру, задержка 300 мс против частых правок, 32/64 сэмпла. Сначала мгновенный свотч, затем рендер; ошибка → свотч + `preview.material` в логе. BSDF-нода, не подключённая к Surface напрямую (вход Mix Shader), показывает свой шарик (source-only 2026-11-16). Проверить: превью в Material Manager/AM/ноде Output, время, цвета (OCIO), отмена при правке, относительные пути текстур материала (сейчас относительно сцены шарика). **Пользователь 2026-11-27:** шарики в порядке. |
| N10 P1 | Мгновенный CPU-шарик (уровень 0) — source-only | Исходники готовы, не собрано. `material_ball_quick.inc`: каналы PBR из нашего viewport exchange (`MaterialViewport`), динамические Base Color/Metal/Roughness/Emission/Alpha пекутся `ViewportTextureProvider` 64×64; шар — Lambert+GGX в процедурной студии (два софтбокса, размытие по roughness), transmission/alpha поверх шахматки. Первая стадия `ShaderBallPreview`, затем Cycles (N9), который ждёт, пока все запрошенные материалы получат уровень 0 (≤30 с). Normal map не учитывается. Проверить: миниатюры всех материалов появляются за доли секунды, металл/глянец/текстура узнаваемы, относительные пути текстур, нет зависаний Material Manager. Исправлено попутно: шарик Cycles терял diagnostic-пакеты worker (`result=4`), смещение incremental-полей непрогрессивного кадра в worker/клиенте, сцена шарика — свет Area вместо Sun & Sky |
| N11 P1 | Постоянный preview-worker для Cycles-шарика (уровень 1) + кэш | **Source-only 2026-11-09**: `worker_bridge.cpp` SubmitMaterialBall — одна сессия client::Run (persistent), каждый материал = LoadScene с растущими epoch/scene/render, закрытие через 30 с простоя, лог `preview.material.session`; провайдер только опрашивает (слот планировщика не держит). Кэш и уступка GPU при IPR ещё не сделаны. Также N7: Node Editor присылает превью нод с `NODE_ASSET_ID` без SUBJECT — выбор провайдера по asset, новый `NodeTexturePreview`. Цель: Один процесс на сессию: OptiX и сцена шарика/BVH загружены один раз, на материал — только дельта материала (как правка материала в IPR), закрытие после простоя. Кэш по отпечатку графа (память, затем диск). Пока работает IPR/RenderView — уступать GPU (очередь или CPU на миниатюре). Критерий: миниатюра после прогрева ≤0.3 с, без влияния на FPS IPR и без второго worker в IPR. Приоритет активной сцены — source-only 2026-11-17: `RankBalls` (worker_bridge.cpp) перед каждой выборкой помечает шарики других открытых сцен (ждут) и снимает шарики закрытых; порядок: Node Editor → активная сцена → остальные. Проверить: при нескольких открытых сценах миниатюры активной появляются первыми, переключение сцены меняет приоритет. |
| L2 P1 | Принять source-only RS Sun & Sky → Cycles Sky Texture | Сборка 141315-082: Backdrop UV, Dome Texture ок; солнце не следовало вращению — исправлено в исходниках (Viewport Widget: солнце = −Z объекта, обновляется и при перетаскивании), не собрано. Объект RS Sun & Sky (`Orssky` 1036754) — Dome-источник World: поле LightDesc `kSky` (15, 48 байт: модель, Turbidity, Ground Albedo, Ozone, размер/яркость диска, направление на солнце), воркер ставит `SkyTextureNode` вместо картинки Dome. Модели: Hosek-Wilkie → Hosek, Preetham → Preetham, PRG Clear Sky → Multiple Scattering. Направление: связанный RS Sun (тогда диск в небе выключен, солнце даёт Cycles Sun) → Directional Vector → Altitude/Azimuth (Time and Location не вычисляется, предупреждение). Intensity Multiplier → сила World, Background/Camera → видимость камерой. Не переводятся: облака, луна, звёзды, горизонт, цветокоррекция. IPR Add → Sun and Sky. Проверить: небо и направление солнца совпадают с RS (азимут: от +Z к +X — проверить знак), тени Cycles Sun совпадают со свечением неба, правка высоты/азимута обновляет IPR, Hosek/Preetham/Clear Sky переключаются, удаление объекта возвращает прежний World **Пользователь 2026-11-27:** Cyclex Sun & Sky работает, но подтормаживает — разобрать, что IPR пересылает при правке. |
| G1 P2 | Общая geometry и native mesh instances | **Этап 1 source 2026-11-17, не собрано, не проверено в Cinema.** Instance (Render Instance) и Multi-Instance, в т.ч. Cloner/Matrix в режимах Render Instances / Multi-Instance, раньше не экспортировали геометрию вообще — теперь обходят reference (вложенность до 16, до 262144 поверхностей на объект). Повторный визит того же полигона в пределах одного корня = инстанс: Object field 10 = id владельца, Mesh/UV/bindings не пересылаются и не пересчитываются (только матрица и свойства объекта), worker вешает общий `ccl::Mesh` (Cycles не запекает трансформ при >1 пользователе, BVH один раз). Не делятся: другой унаследованный материал, унаследованный native material tag с осями от world (проекции), разные dirty/теги. Изменение reference пересобирает корень-Instance (DataStamp). Не сделано: дедупликация между корнями (отдельные Instance-объекты верхнего уровня каждый со своим мешем), Cloner в режиме Instance (копии кэша — отдельные полигоны), дедуп по содержимому. Приёмка: Multi-Instance 10k кубов — один upload, перемещение Cloner = только матрицы; Undo/удаление reference; отрицательный scale; материал на Instance vs на reference; Render Instance с генератором (Cube) как reference; вложенный Instance в Instance |
| C1 P2 | Проекции камеры и клиппинг | **Source 2026-11-17, не собрано, не проверено в Cinema.** Тег Cyclex Camera > Lens: Perspective, Orthographic (Ortho Width), Panorama Equirectangular (широта/долгота), Fisheye Equidistant (FOV), Fisheye Equisolid (lens mm), Mirror Ball, Central Cylindrical. Override OFF читает источник: Cinema Parallel → Orthographic (ширина кадра 1024/Zoom), Spherical Lat-Long (+ диапазоны) → Equirectangular; RS Orthographic/Spherical/Fisheye/Cylindrical. Near/Far Clipping камеры → Cycles. Final motion blur: изменение FOV в шаттере (zoom blur, Camera field 9). Отказ с сообщением: боковые/аксонометрические виды, кубические сферические раскладки, стерео, RS Cylindrical с вертикальной ортографией. Приёмка: ширина кадра Parallel совпадает с вьюпортом C4D (формула Zoom не проверена в Cinema), RS ortho zoom, 360° сферическая камера, fisheye 180°, clipping режет как в C4D, зум-блюр **Пользователь 2026-11-27:** fisheye-камеру исправлять. |
| G2 P3 | Scatter workflow на готовых C4D генераторах | После G1/P3: Cloner/Matrix/Custom Objects с density/masks/seed/orientation/scale, без дубликатов и flattening памяти; сначала публичный evaluated output, собственный scatter-объект не выбран |
| H1 P2 | Принять Native Spline + Hair → Cycles Curves (CurveDesc=2, root UV, Hair Material, Hair-ноды); cache/instances | Подготовлены CurveDesc1, opt-in Object Tag, SDK spline sampling, native Hair/Object и deltas/retirement; установлено в 225535-883 (Final-рендер Hair через MCP ок), host-приёмка ниже не запускалась; UV/image bindings, cache/instances и attrs ещё не подключены |
| H2 P3 | C4D Hair + Principled Hair Material | H2a–H2c source (Hair→Curves, root UV, Hair Material толщина/цвет, Principled Hair/Hair BSDF/Hair Info/Strand Colour, Curve Subdivisions); слои Hair Material, прозрачность, thickness curve, Cloner-сплайны — source; motion blur ждёт G3/R8; приёмка не запускалась (Hair→Curves через тег, радиусы Root/Tip) установлено в 225535-883; агент проверил через MCP только Final-рендер (галочка Curves, Hair Material, Strand Colour → Principled Hair Direct). Host-приёмка не запускалась. Остаётся: IPR/runtime-проверка галочки на лету. После H1: публичный evaluated groom, guides/render-strands различены; Chiang/Huang, melanin/tint/roughness, root-tip/random/intercept, per-strand attrs; без своей симуляции, missing source адресен **Пользователь 2026-11-27:** работают не все эффекты Hair tag — составить список и доделать. |
| H3 P2 | Принять Cinema Fur (Ofur) и укладку Hair (source only, 2026-12-01) | STATE «Fur и Hair: укладка Cinema». Fur на Sphere и на деформируемом меше, Count/Length/Segments/Variation/Randomize/Comb/Density, все каналы Hair Material, цвет и толщина как в Cinema, IPR и Final, 100 тыс.+ прядей; ошибка одного объекта не останавливает рендер |
| V1 P3 | Homogeneous volume materials | Principled Volume/Scatter/Absorption + Volume output/domain внутри mesh, density/units/step/bounds; IPR/Final, material edits; сами Volume Bounce controls не считаются реализацией  **2026-11-10 source+build:** Principled Volume, Volume Scatter (Henyey-Greenstein), Volume Absorption; Material Output  Volume (корень VolumeOutput, MaterialNodes=6); volume-only материал получает белую Transparent поверхность. Атрибуты/VDB-гриды (V2) не подключены, приёмки нет |
| V2 P3 | VDB / volume grids | После V1: density/temperature/flame/color, transform/frames/assets и NET, missing grids/cancel/cleanup; готовые Cycles/OIIO/OpenVDB механизмы с проверкой build dependencies, не новый solver  **2026-11-12 установлено в 225535-883; Final через MCP — Volume Builder Fog (фигура) рендерится; IPR и приёмка ниже не проверены:** VolumeDesc=1 (Kind=9), Volume Builder/Loader/Filter/Pyro → GetNanoVDBCopy → worker nanoToOpenVDB → VDBImageLoader; Cycles Windows с OpenVDB/NanoVDB ON (пересборка ядер), openvdb.dll в пакете worker; контракт — [geometry](reference/geometry.md). Приёмка: (1) Volume Builder Fog со сферой + материал Principled Volume — дым в форме сферы, IPR реагирует на Voxel Size/радиус; без материала — серый дым по умолчанию; (2) Volume Loader с .vdb (density+temperature), Blackbody Intensity>0 — светится, кадры последовательности меняются; (3) Pyro — дым/огонь по кадрам; (4) SDF Volume Builder — предупреждение volume.capture, не падение; (5) Volume Builder под Volume Mesher — по-прежнему меш; (6) объёмы совпадают по положению/масштабу с вьюпортом при повороте/масштабе объекта; (7) старый worker → адресный отказ VolumeDesc; (8) Volume Attribute [Cyclex] Grid=Flame → Emission Strength Principled Volume — пламя Pyro светится, Grid=Color → Color даёт цвет дыма |
| M9 P3 | Отдельные closures Glossy/Refraction/Sheen (Velvet)/Holdout + Ray Portal BSDF | После M8. Готовые ccl factories, assets EN/RU, Mix/Add-совместимость; Ray Portal: Position/Direction inputs, учёт Max Transparent Bounces, CPU/OptiX; в UI явно отделён от Light Portal (Is Portal в теге света). Старый worker отклоняет до вычислений |
| M10 P2 | Утилиты Advanced Graph: Light Path, Geometry, Math, Vector Math, Fresnel/Layer Weight, Object Info | После M6. Все выходы Light Path (Camera/Diffuse/Glossy/Transmission/Shadow/Singular/Ray Length/Depth) и Geometry (Normal/Incoming/Tangent/Position); все режимы Math/Vector Math из pinned Cycles или адресный отказ неподдержанного режима; вьюпорт — явная константа, не ложное приближение  **2026-11-10 source+build:** Math (41 режим NodeMathType, Clamp) и Vector Math (30 режимов, выходы Vector/Value)  node DB EN/RU, wire MaterialNodes=4, ccl::MathNode/VectorMathNode, CPU-превью нода/вьюпорт (порт svm_math/svm_vector_math), shared tests. Не приняты в host. Fresnel, Layer Weight, Light Path (15 выходов), Geometry (7 выходов; Pointiness/Random Per Island не подключены — их заполняет хост Blender), Object Info  source+build 2026-11-10, MaterialNodes=5; CPU-превью для них нет (зависят от луча/шейдинга, вьюпорт показывает fallback) |
| M11 P3 | OSL Script node | Отдельный конвейер: сборка Cycles с OSL/LLVM изолирована в worker, только CPU, capability OSL; встроенный текст и внешний .osl, компиляция/ошибки адресно в Feedback, при OptiX — явный отказ, без молчаливого CPU fallback |
| R9 P3 | Видео MP4 после покадровой секвенции (Save Here → File) | Галочка «Видео MP4 после секвенции» (по умолчанию выкл.). После последнего кадра плагин читает сохранённые файлы секвенции по порядку и пишет `_<имя>.mp4` в ту же папку через встроенный кодировщик Cinema (`FILTER_MOVIE`, `QTSAVER_*`); ffmpeg не нужен. Покадровая секвенция не меняется. Приёмка: секвенция 0..N + `_имя.mp4` в папке, сортируется первым, воспроизводится; при отмене/ошибке кодирования кадры целы и есть адресное предупреждение; H.264 подобран для Cinema на Windows (не из SDK). Не начато, код не писался |
| R7 P2 | Cryptomatte Object/Material/Asset | Часть этапа5 после R6: stable names из C4D (object/material/asset), multilayer EXR с манифестом, совместимость с Nuke/AE Cryptomatte; levels/accurate mode; не проходит Look/denoise |
| R10 P2 | Light Groups + Puzzle Matte (IPR и Final) | **Source 2026-11-17, не собрано, не проверено в Cinema.** Light Group: имя в теге Cyclex Light (пусто = из Cyclex Object tag > Light Group с Override, наследуется по иерархии; также для эмиссионных мешей и Dome/World). Render Settings > AOV > Light Groups: один Combined-пасс на имя (Cycles lightgroup), слой `LG_<имя>`. Puzzle Matte: 8 слотов R/G/B = Pass Index из Cyclex Object tag, сглаженно по Cryptomatte Object (3 слоя, 6 рангов) в worker. Оба видны в меню каналов IPR после AOV; смена набора перезапускает IPR; кнопка «Refresh Multi-Pass layers». Приёмка: 2+ группы и 1 матт в IPR и в Final (Multi-Pass EXR), сумма LG ≈ Combined без шума/денойза, края матта сглажены, DOF/прозрачность. Light group также у частиц, кривых и объёмов (Particle field 15, Curves/Volumes field 16); Remainder (галка) — всё без группы в слой `LG_Remainder` (`lg_rest`). Не подключено: Team Render (как и все AOV, R6) |
| G3 P3 | True displacement + adaptive subdivision | После N6 bump: displacement_method Bump/True/Both в материале, dicing rate/max subdivisions в Object Tag, Final и IPR; память/время на контрольных сценах, без своей тесселяции  **G3a 2026-11-10 source+build:** Material Output  Displacement method Bump/True/Both (MaterialNodes=3, ccl::Shader displacement_method); True двигает вершины исходного меша (плотность — C4D Subdivision Surface), worker перед повторным смещением перезаливает меш из модели (без накопления), валидация native пропускает смещённые вершины. **G3b 2026-11-26 source:** ноды Displacement/Vector Displacement, Mesh field 7 (полигоны из карты треугольников), Object Tag Subdivision, OpenSubdiv — приёмка в строке G3b P1 |
| R8 P2 | Motion blur (transform/deformation/camera) + Motion Vector AOV | **Source 2026-11-17, не собрано, не проверено в Cinema.** Render Settings > Film > Motion Blur: Motion Blur (Final), Position Start/Center/End, Shutter (кадры), Motion Steps (сэмплы = 2×steps+1, до 15), Deformation Blur, Camera Motion Blur, Rolling Shutter + Duration. Final: владеемый render-документ пересчитывается (SetTime + ExecutePasses EXTERNALRENDERER) в моментах шаттера и снимается тем же экспортёром; совпавшие сущности получают Object 9 / Particle 16 / Curves-Volumes 17 / Camera 7 (N матриц) и Mesh 6 (точки N сэмплов) → Cycles Object::motion, Camera::motion, атрибут позиции с motion steps, integrator motion_blur. Сущности со сменой числа точек/иерархии в шаттере — без motion (Feedback). Тег Cyclex Object > Motion Blur: Override, Transform / Deformation. Motion Vector AOV (каталог 20): без blur — сэмплы кадр −1/0/+1; при включённом blur Cycles вектор не пишет (отдаются нули). IPR без blur (один момент времени). FOV-motion камеры подключён (C1). Не подключено: per-object Motion Steps, движение источников света. Приёмка: вращающийся куб, деформер, движущаяся камера, Start/End, Rolling Shutter, Vector в EXR; время рендера ×N захватов |

Приёмка каждого нового маршрута включает удаление/смену документа/Stop, совместимость
worker и прежних сцен, отсутствие stale ACK и лишней пересылки geometry. Конкретные
host/render/performance запуски и численный memory/latency baseline согласуются
отдельно перед реализацией; PASS по этой сверке не выставлялся.

## B2 — этапы порта macOS (B2.1/B2.2 частично в исходниках)

Объём и решения — ROADMAP/«B2 — Cyclex для Apple Silicon / Cinema 4D 2027».
Первая цель — arm64/2027; рабочая папка Mac /Users/laptop/Dev/Cyclex-Cycles_for_C4D
(прежний Windows worktree E:/VIBECODE/Cyclex-macos). На Mac переносится только
RenderView; legacy Cyclex IPR не собирается. Это очередь
реализации, а не разрешение запусков. Общая Windows рабочая папка другого агента
не меняется; сборки/SDK-generated outputs/установка разделяются между агентами.

| Этап | Действие | Критерий завершения |
|---|---|---|
| B2.0 | Зафиксировать актуальные sources и Mac preflight | Commit+dirty/untracked receipt, chip/RAM/macOS/Xcode/Metal tools/SDK/CMake/Python/Cinema, pinned Mac libs и deployment target; нет незаметного обновления Cycles/main |
| B2.1 | Выделить Windows OS adapter | Windows IPC/ACK/mailbox/lifecycle сохраняются; переносимые shared targets не включают windows.h; concrete Windows build/shared/transport checks по отдельным командам |
| B2.2 | Darwin transport/OS glue, native CPU build | Запуск/HELLO/scene load/RGBA/ACK/large mappings, partial I/O/timeout/cancel/EOF и child reap корректны; UTF-8 пути с пробелами/кириллицей; нет stale/cross-session resources |
| B2.3 | Принять локальные CPU IPR/Picture Viewer | Изменения камеры/света/материалов/геометрии, Pause/Resume/Stop/Reload; два Final, Final после IPR, scene/doc/panel/host close; checker не попадает в PNG/EXR; alpha/straight edges проверены отдельно |
| B2.4 | Подключить и принять Metal | Worker glue device/MetalRT/kernel compilation status/memory metrics/errors, BackendMetal=1/device2, корректный отказ старого worker/отсутствующего GPU, нет fallback на CPU; тот же набор IPR/PV и cold/warm kernels, device error/no auto-restart; CPU/Metal color/alpha сопоставлены |
| B2.5 | Подключить и принять OIDN | DenoiseOIDN=1, реальная доступность/метод в UI; CPU/Metal clean и noisy fixtures, alpha неизменна, auxiliary passes внутренние; unavailable/error без тихого отключения |
| B2.6 | Подготовить полный runtime и повторяемый Mac build | arm64 .xlib+worker+dylibs/Metal resources/res/licenses/manifest/dSYM; package работает вне build/deps/Homebrew, paths/signatures проверены, pair install/rollback не меняют чужие плагины |

B2.0 preflight 2026-11-06 получен (STATE): M5 Max/36 ГБ/macOS 26.6.2. Открыто до
первой сборки: полный Xcode 26, CMake 3.30.x, Git LFS, команда python, checkout
lib/macos_arm64 на 5a140a8 и выбор Cinema SDK (2026.2 установлена, база 2026.3).
B2.0: актуальные исходники claud3 (HEAD + dirty/new files) перенесены 2026-11-05
с сохранением macOS OS foundation; source snapshot/backup receipt указан в STATE.
Локальные revisions сверены, macos_arm64 зависимости ещё не скачаны;
нативный Mac preflight отсутствует. B2.1: подготовлены platform primitives,
общий mailbox, отдельный Windows backend и переносимый scene_delta target.
B2.2: подготовлен OS foundation posix_spawn/socket/shm и отдельный native fixture.
Run/worker loop ещё не соединены с ним. До подключения закрыть bounded teardown,
host SIGCHLD/reap/parent exit и cached fault context; fixture не запускался.
Полного удаления Win32 из plugin/worker ещё нет. Подробности границы —
[macOS contract](reference/macos.md); source/build/install/runtime — STATE.
Сборка и подготовленные проверки не запускались, этап не принят.

Отдельная regression приёмка после refactor: существующие Windows CPU/OptiX и
shared suites; сохранённые сцены/IDs/новые Materials/CurveDesc1 не теряются.
Mac NET не объявлять поддержанным до отдельных client/capability/animation/tile
запусков. Local IPR/PV — первый gate; HTML-прототип не подменяет native acceptance.
Public Developer ID/notarization и CI/удалённый Mac запуск — отдельные команды;
автоматические build/test на push не включать. Статусы source/build/install/runtime
записываются раздельно, результаты Windows не считаются результатами macOS.

## Приёмка H1 native Curves (не запускалась)

Контракт — [geometry](reference/geometry.md#curvedesc1-native-spline-source-prepared).
Подготовлены shared curves contract cases, их запуск/сборка ждут отдельной команды.
На C4D2026.3/2027 и CPU/OptiX проверить отдельно:

- Старые сцены/теги: Curves OFF, прежний вид, без требования CurveDesc capability;
  включение у spline, disabled fields на других объектах, units и Undo/Redo/reopen.
- Open/closed, несколько segments, Bezier/B-Spline/primitive/deformer, углы/швы,
  root/tip0 и ненулевой radius, negative/nonuniform scale, три native shapes.
- Назначенный/inherited solid/procedural material и его live edits; unsupported
  image/UV/Normal binding даёт ошибку до native scene application, без подстановки UV.
- IPR/Final одного render-doc/time, анимация points/deformer/matrix; матрица и
  material edits не пересылают неизменённые curve keys. Проверить geometry trace.
- Удаление/выключение тега/смена документа/Stop, повторное включение/Undo: retirement,
  payload/VRAM выходят на плато; старый worker отклоняет CurveDesc до вычислений.
- Empty/degenerate/NaN, malformed counts/starts/radii/transform/properties/material,
  truncated fields и aggregate budget; нет partial ACK, out-of-bounds и truncation.

H1 runtime не принят. H2 отдельно: evaluated render strands и Principled Hair
Chiang/Huang, attrs/intercept/random/root-tip; не подменять их guides или Sweep.

## Приёмка 2026-11-10 (установлено: plugin+worker 20261110-032159-470)

Пользователь (Cinema 2027, сцена Downtown_Office):
1. sRGB (M2): шарик Cyclex-test тёмно-коричневый, как файл почвы; IPR/Final с jpg/png
   не светлее прежнего вида Cinema; Linear/Raw/ACEScg и HDRI-купол без изменений.
2. G3a: Material Output → Displacement method True/Both на плотном меше (Subdivision
   Surface): рельеф в IPR/Final; правка Scale/Height 5–10 раз подряд не «уплывает»
   (нет накопления); Both = True + bump; возврат в Bump восстанавливает исходный меш.
3. M10 Math / Vector Math: добавляются из категории Vector; режимы меняют IPR и
   превью нода; Clamp; Vector Math выходы Vector и Value; Math → Base Color во вьюпорте.
4. M10 Fresnel / Layer Weight / Light Path / Geometry / Object Info (категория Input):
   Fresnel/Layer Weight → Mix Shader даёт края; Light Path Is Camera Ray прячет объект
   от камеры, но не в отражениях; Geometry Backfacing/Normal, Object Info Random.
5. Выключенный RS Sun & Sky / Dome не светит и не замедляет шарики (Shaderball.c4d).
6. Старые сцены: материалы без новых нодов рендерятся как раньше.
7. V1 объём: куб с Material Output → Volume = Principled Volume (Density 1–10) — туман
   внутри куба, Surface не подключён → прозрачная граница; Volume Scatter + Absorption
   через Add Shader; Emission/Blackbody (Temperature 1500–6000 K) светятся; Volume Bounces
   в настройках влияют; объём в шарике Material Manager.
8. AOV per pass: Cyclex AOV Mode Enabled, Output Off/Multi-Pass, автосинхронизация; путь/формат/глубина/многослойный файл в Cinema Save. Legacy File/Both читаются как native enabled. Z Distance/Normalized/Auto; native buffers вместо Post Effects и private writer. Source only; приёмка R6 ниже и контракт render-settings.

MCP (по команде, Cinema открыта):
- Mix Color белый: `%TEMP%\q9.py` — значения factor/base/layer и связи mix_color;
  сравнить с превью нода и evaluator (`material_viewport.inc` MixColor).
- Feedback: нет `preview.node.skip` для math/vector_math, нет отказов
  `Extended material ... capability` (worker MaterialNodes=5), нет `native validation` fail.
- Шарик Cyclex-test: `%TEMP%\q14.py` → `%TEMP%\ballcheck\ball.png`, средний цвет ≈ текстуре.

Не сделано: G3b adaptive subdivision (нужна передача полигонов вместо треугольников,
subd UV/нормали), CPU-превью для нодов, зависящих от луча (показывают fallback).

## Приёмка нодов N1–N6 (не собиралось)

- Сборка Plugin+Worker и shared scene_delta тест (MaterialNodesLevel2Contract) —
  по команде пользователя.
- N1: Asset Browser — Cyclex в Nodes, 6 подкатегорий EN/RU, имена всех нодов.
- N2: новый Cyclex Material = Standard Surface → Material Output; пресеты Toon/
  Glass/Metallic/Translucent из меню Cyclex и Material Manager Create.
- N3: группы портов сворачиваются, состояние по умолчанию; старые материалы
  открываются без потери значений.
- N4: плейн — Gradient → Ramp Fac даёт градиент; Noise/Gradient следуют tiling/
  проекции тега и UV Context; подключённый Vector имеет приоритет.
- N5: Glass/Metallic во вьюпорте приближённо, Gradient→Ramp виден во вьюпорте.
- N6: Noise/Image → Material Output Displacement даёт Bump в IPR/Final; старый
  worker (MaterialNodes=1) отклоняет граф адресной ошибкой.

## Приёмка материалов M6–M8 (не запускалась)

Контракт/единицы — [materials](reference/materials.md#materialnodes1-подготовленные-исходники).
Следующий разрешаемый шаг — конкретная сборка Plugin+Worker и shared scene_delta
тест; его исходники дополнены schema/capability/Ramp bounds cases, PASS не выставлен.
Host/render запуски согласуются отдельно:

- C4D2026.3 и 2027: поиск всех семи assets/категория Cyclex/EN-RU, Material Output,
  gradient add/remove/move/color/alpha/interpolation, defaults, Undo/Redo и reopen.
- Старый сохранённый Principled и новый с neutral extras → прежний type1/17 и вид;
  каждый extra → type22/31, возвращение defaults, копирование и converter preserve.
- Ramp Fac от Image/Noise/Voronoi, Color и Alpha; hard stops/cubic/bias, 1/64 knots,
  nonfinite/out-of-range/truncated payload и stale generation; LUT quantization явно
  оценить на резких переходах. Цветовые карты vs data, рабочие gamut/alpha.
- SSS modes/radius/scale (метры), anisotropy/tangent/rotation, плёнка (нм), normal
  и coat normal; Metallic F82/physical, Glass/Translucent/Toon и closure mixtures.
- IPR/Final на CPU/OptiX, native Generated vs явно подключённые UV/Mapping; viewport
  Ramp и адресные ограничения Noise/Voronoi/BSDF. Старый worker отклоняет новый
  граф до вычислений, обычный старый граф не требует MaterialNodes.
- Parameter/table edits без geometry resend; смена topology, Stop/удаление material/
  документа/Undo без stale кадров и утечек; mesh binding variants сохраняют таблицы.

## Приёмка альфы I2

Контракт данных — [reference/ipr](reference/ipr.md#rgba-и-граница-сохранения).
Все восемь сценариев требуют отдельных разрешений, сейчас не пройдены.

| № | Сценарий | Проверить |
|---|---|---|
| 1 | Alpha0/0.5/1 и текстурный cutout | Float32 без 8-bit ступени, RGB/alpha одного epoch/revision/generation |
| 2 | Transparent Background + HDRI/World | A=0 на фоне, окружение продолжает освещать/отражаться |
| 3 | Края на белом/чёрном | Нет второго premultiply/ореолов; transmission и denoise ON/OFF |
| 4 | RenderView PNG | Настоящая alpha без checker, сохраняется RGBA независимо от inspection channel |
| 5 | Cinema PNG8/PNG16/EXR × Straight Alpha ON/OFF | Native association/precision и отдельная alpha; C4D2026.3 и 2027 отдельно |
| 6 | Подложка/верхний слой, opacity0/50/100 обоих | Alpha-over, reference alpha8/16/32 без дополнительной 8-bit ступени, visibility/use-alpha |
| 7 | Save во время кадров, после Stop/смены presentation | Закреплённая целая публикация, нет смешения IDs, IO вне draw lock |
| 8 | Закрытие/документ/повторный Start | Нет чужого/неполного кадра, CPU frames освобождаются, legacy IPR сохранён |

## Приёмка IPR I1

1. Два окна/RestoreLayout, один observer/worker, второй Start отклоняется до cleanup;
   Final/закрытие/документы из обоих путей. Test dock/resize/settings show-hide при
   IPR/Stop/loading, controls/scroll/Fit/1:1 без Undo/revision/restart; icon fallback.
2. RGB/Alpha/RGBA/BW, под/над, opacity0/50/100/use-alpha/cover-contain-stretch,
   Clear/missing/oversized/ICC image, PNG с пробелами/кириллицей.
3. CM из IPR/Render Settings, Undo/Redo, document/explicit config, ошибочный view,
   Basic/OCIO и реальные AgX/ACES, display/view OFF; нейтральный Look без скрытой gamma.
4. Последний frame после Stop/completion, быстрые правки/смена документа/повторное
   открытие/память; presentation-only без geometry/revision/restart/stale generation.
5. IPR↔PV color parity, PNG/EXR/Straight Alpha, свой/основной config, два Final;
   GetColorProfileInfo callback order и NET отдельно, профиль применяется один раз.

## Приёмка authoring и конвертера A0–A2

- A0: startup NodeSpace/tag registration, все три descriptions/choices/bounds,
  значения после Undo/save/load, восстановление не маскируется неверным renderer.
- A1: PNG/JPEG/EXR Explorer→canvas/совместимые Color/value ports, URL/options/links;
  несколько unrelated stills, в том числе numbered names, пробелы/кириллица и Undo.
  Asset Browser ready/downloading, viewport/IPR сразу без постороннего объекта/Reload;
  unconnected images не уходят worker. UDIM — warning+constant; секвенции — A4,
  не ложная поддержка. Cyclex category/поиск/EN/RU/оба семейства и старая .47 сцена
  после save/reopen: IDs, links, assignments, custom names без изменений.
- A2: Cyclex/All/inside-source, guessing+guessed PBR ON, strict/reconvert OFF и
  Lights/Cameras/Renderer ON; selected/all materials не ограничивает обход tags.
  Native/RS hidden/nested objects, нулевой scope/tags-only без NodeSpace, existing
  Override ON и disabled/already Cyclex VideoPost, renderer OFF/ON/профили сохранены.
  Analyze не меняет сцену/renderer/Undo, Convert одна Undo/rollback group,
  повторная пустая операция без дублей/Undo, смена документа modeless панели.
  V0/V1a отсутствуют в двух меню; rebuild/Commander и техническая регистрация IDs сохранены.

## Приёмка тегов T1

- Native/RS source OFF edits, первый ON/seed, последующие OFF/ON, Master Enable,
  animation/Undo/Redo/copy/save/load; seed и его Undo в одной parameter edit.
- Lens fit landscape/portrait/pixel aspect/shift, moving focus target, bokeh/aspect,
  DOF не меняет exposure. Матрица остаётся source camera.
- Light type/size/energy и пять Override groups, disabled parent/layer остаётся hidden.
  Object child Override атомарно заменяет inherited ancestor state; rays/holdout/
  terminator/ID/exclusion/particles одинаковы в IPR/Final.
- Edits без unchanged geometry, повторный Draw без revision; иконки трёх тегов и
  обоих меню с alpha/#00FFC4. .47 сцены сохраняют animated/native source behavior.

## Приёмка света L1

1. CPU/OptiX IPR/Final native/RS Point/Spot/Area/Sphere/Sun/Dome/Portal+World/IES,
   смешанные и unsupported-source сцены.
2. Cone/blend/Sun angle/size/normalization/EV/color space/camera visibility,
   сравнение native units без скрытой energy compensation.
3. Axis-marked HDRI/asymmetric IES rotation, mirror-ball/flip, multiple Domes,
   deletion/type changes; Portal не излучает.
4. Image/IES spaces/Cyrillic/relative/asset/NET paths, missing/invalid/delayed IO,
   Stop/cancel/close, generated lights/Cloner и незавершённый Final capture.
5. Override OFF/first ON/animation/Undo/.47, source shaders/assignments без изменений.
6. Draw без revision, правки без geometry resend; pending loading не публикует
   частичный generated light, ready Final не сохраняет camera fill.
7. Старый worker отклонён на первой и последующей extended revision; native
   Spot/Sun/Dome сверены с независимой моделью.
8. Team >=2 hosts, Save Project/relocation/tag paths/native RSFile compound values;
   missing client resources адресно диагностируются.

## Приёмка остальных маршрутов

- M4: Livery.2 Color OFF/Lambertian nested Bitmap/Normal, Monstera Normal Map→
  Bump.Base Normal→Surface.Normal, Office/Sprite/RaySwitch; это не обещание полной
  поддержки промежуточных узлов. Flat/Cubic offsets/axes/tiling/selected UV,
  GetMaterial()/ID вместо index, selection/Side/tag stack/C4D Layers, Undo и live edits.
- M1: первый/повторный TakeOutput до Compute не завершает запрос; последний
  iteration и terminal failure завершают его. Texture load без чужих объектов,
  cancellation/close, диагностика fallback и повторные redraw без revisions.
- M2/M4: RS image spaces sRGB/Raw с разным регистром, explicit Linear Rec.709,
  unknown/ACEScg address; URL/links и Cubic/Smart сохраняются после конвертации,
  IPR/native converted parity без слепого gamma fix.
- P2: явная команда/один Undo/Redo/no reassign в обоих меню, EN/RU assets;
  Color/Alpha0/.5/1 из ParticleGroup в IPR/Final, изменение attrs без topology,
  нейтральное приближение только viewport; missing material предлагает preset.
  Typed User Data отдельно требует реализации, не входит в эту source-приёмку.
- R1: settings save/migration, CPU/OptiX, resolution/pixel aspect/Region borders/
  Stage/RS camera, alpha gateI2, animation camera/geometry/material; denoise passes
  внутренние. Два Final и Final после Stop IPR: процессы/VRAM освобождены и записаны.
  Close PV/exit Cinema/cancel/device error: нет host-crash, first-error context сохранён.
- R2: >=2 машины, frame distribution и single-frame tiles без швов/пропусков,
  job/frame/region/attempt identities/late results/retry/disconnect/cancel,
  full-frame denoise, assets/version/backend checks, без молчаливого fallback.
- P1: 1k/10k/100k, count/position/radius/color/alpha/frame, Field/Noise/Color Mapper/
  Data Mapper/Conditions/Switch Group/multi-group; channel loss/count-only growth,
  Disabled/delete/Undo/late ACK, parent transform/visibility/material/Clay,
  IPR/Final render-doc/old worker, capture/IPC/memory без симуляции ради observer.
- B1/B2/B3: чистый checkout/pair install+rollback/manifest/lock, shared change
  пересобирает обоих; missing SDK/unsupported target адресно, старые сцены/IDs
  сохраняются; Mac-приёмка отдельно, signing/публикация отдельными действиями.
- R5/R6 (после реализации): RenderView↔Beauty/каждый processing toggle, alpha/края/
  Straight Alpha, token/frame/Take/sequence без IPR, collision/error/cancel,
  multilayer/separate EXR names/channels, неизменные technical и linear color AOV,
  реальная доступность и явный denoise export. Сетевые маршруты отдельно.

## Приёмка Feedback D1 и ошибок Look I4

- Одинаковые code/text/context с Warning→Error и Error→Warning дают новую
  серьёзность и правильный active warning count; одинаковая серьёзность — repeats.
- Соседний burst одинаковых local сообщений сохраняет точное число, A/B/A и смена
  severity/document/epoch/entity/path/layer/parameter не переставляют события.
  Проверить полный ring, чередование local/worker/observation и distinct overflow.
- Первый message/resolved записываются сразу; repeat aggregates не чаще1s/entry,
  итоговые counts есть в Export JSONL, resolve, trim и штатном shutdown.
  UI показывает актуальный xN; один drain даёт одно итоговое UI-уведомление.
  Непрерывный producer не продлевает drain бесконечно: entry-prefix/cooperative
  dequeue/continuation, forced prefix при export/shutdown без потери counts.
- Reentrant FeedbackFlush и открытие Feedback по Error не нарушают очередь;
  нет disk/UI работы под queue lock и из Draw. Worker fault ring/первые ошибки
  не объединяются и не заменяются общим счётчиком.
- OCIO config GetParameter failure/неожиданный datatype/dummy converter/пустой
  required profile дают адресный отказ до публикации Look; валидные string/filename
  config, document config и смена display/view работают с прежними данными.
  Display OFF с недоступным config даёт linear target без OCIO списка; ON
  проверяет сохранённый config. При отказе контролы восстановлены, settings/Undo
  не изменены; после FileSelect в другом документе нет записи в прежний документ.
  Последний готовый preview сохраняется; это не проверка причины S4.

## Приёмка material polling D1

Контракт — [материалы и ресурсы](reference/materials.md#наблюдение-материала-и-готовность-ресурсов).

- Selected + registry обрабатывают материал один раз за проход PollMaterials,
  включая новый/ожидающий IO/force. Первая capture сохраняет graph stamp;
  full capture, изменения graph topology/parameters/classic shader/анимации,
  Undo/Redo/delete/reinsert и переключение Clay не теряются.
- Пока image job не готов, нет повторного полного graph capture на каждый poll.
  Новые ready success/failure/retry/shared images пробуждают ожидающие материалы;
  ready на границе capture не теряется. Проверить несколько последовательных
  карт в одном графе, >4 jobs и очередь от другого/закрытого документа.
  Резервный sweep2s остаётся, missing asset retry5s не обходится.
- Те же ресурсы завершаются с Live OFF и в Final; готовый shader сохраняется
  при ожидании новой карты. Expired material освобождает pending counter.
  Снимок ресурсов удерживает файл до teardown, граф/документ не читается из jobs/Draw.
- Дорогой selected material не останавливает вращение background registry;
  бюджет2ms кооперативный, длительность единичного SDK/capture не ограничивается
  этим числом. materialCaptures включает actual initial/resource-only/Final
  translations, а не количество registry visits. Замерять на тех же сценах D2,
  без объявления исправленной причины initial viewport load/CUDA/host crashes.

## Приёмка source-only Save Here R5 и продолжение R6

- Сначала сборка/ресурсы/host только по отдельным командам. I2-gate остаётся
  блокером приёмки: SDK internal alpha allocation должен быть Float32; если
  AddChannel возвращает иной depth, Saver явно отказывает до записи. Нужны
  проверенный public floating-alpha path и Native PNG8/16/EXR16/32 Straight ON/OFF.
- Очень малая positive alpha (включая <1e-8), HDR и negative RGB, alpha0/.5/1;
  Display/Corrections/View один раз, отдельная alpha остаётся grayscale data.
- Effect ON/OFF, один/два enabled instances, без открытого RenderView, секвенция
  с реальным render-doc/time/Take. File tokens, negative frames, relative paths,
  Cyrillic/spaces, unknown token/empty file/missing directory/collision.
- Номер кадра всегда дописывается перед suffix, даже если template содержит
  $frame. При включённом Cinema Save пока требуются разные directories; native
  numbering parity и filesystem aliases отдельно до снятия ограничения.
- Stop до/после encoding, existing file + Overwrite OFF/ON, отказ rename/permissions,
  ошибочный encoder, alpha-file publish failure: нет false success; temporary files
  удаляются. Пара Beauty/Separate Alpha не атомарна как группа: если второй rename
  не удался, уже опубликованный Beauty отмечается неполным кадром.
- Прогрессивные кадры не пишут файлы; сохранение только после успешного worker
  completion/cleanup. При Region/NET Save Here явно отказывает, остальные задания
  доступны после выключения эффекта. Штатный Save не меняется автоматически.
- Следующая исходная работа R5: document-owned RenderView layers + shared composite,
  dithering/codec settings, независимый linear view без output encoding, проверенный
  cancellation-aware codec путь. R6: public Cycles pass extraction, versioned request/
  mapped-frame ownership/ACK/capability, separate/multilayer EXR и границы памяти.
  Каталог и отключённые галочки не являются экспортом AOV; служебные buffers не выходят.

## Приёмка исходной доработки упаковки B1

Release All helper завершился успешно после исправления File.Replace backup path.
Это не PASS всех error-path/CheckOnly/clean-checkout сценариев. По отдельным разрешениям:

- CheckOnly: нет package/архива/смены IDs, проверяется выбранная конфигурация;
  Plugin-only не требует worker cache, Worker-only не требует SDK build cache.
- Plugin/Worker/All: правильные новые IDs и прежние headers в логах; source.zip
  совпадает с manifest, включает untracked shared/preview_control.h/resources;
  SHA outputs/configs/tools и source receipt доступны без предположения о clean HEAD.
- Неверный pin, tracked core patch, reparse point, compiler failure, изменение/
  добавление/удаление исходника или конфигурации: нет complete=true, установленная
  пара и прежний latest.json целы, partial package сохраняется для разбора.
- Совпадение package path и отказ записи receipt не портят прежний package/latest;
  чужая правка version header после preflight не перезаписывается.
- Проверка полной пары/runtime и matching PDB отдельно; symbols_collected=false
  и граница observed inputs/external dependencies не выдаются за reproducible build.

## Приёмка Pause/Resume I5

- CPU и OptiX: пауза на loading/compiling, между samples и после готового preview.
  UI отличает request от Applied, допускает текущую порцию работы; продолжение
  без restart/reset/sample loss, тот же PID/Session и render/scene revisions,
  если документ/quality не менялись. Подтверждённая пауза дольше120s не timeout.
- Быстрые Pause→Resume→Pause, включая возврат к исходному состоянию до первого ACK;
  retired/duplicate ACK, неверный sequence/epoch/state/reserved/length,
  duplicate/conflicting command и исчерпание sequence. Ни один старый ответ
  не показывает новое намерение выполненным; отсутствующий ACK завершается адресно.
- Camera/material/light/settings/анимация меняются во время паузы: нет capture,
  geometry resend или revision от Draw; после Resume применено текущее состояние,
  pre-pause pending mailbox packet не потерян. Clay/Validate заблокированы.
- Stop, Reload, смена/закрытие документа/окна, выход Cinema и Final из паузы:
  cancel будит native wait-for-work, cleanup освобождает callback/frame/worker;
  первый device error сохраняется, авто-restart отсутствует. Это не закрывает S1–S4
  без их собственной приёмки; в fault log остаётся порядок control/cancel/join.
- Last RGBA frame/Save PNG и Look/layers работают на паузе, без checker в файле;
  допустим один завершающий work batch/frame. После полного preview sample limit
  idle продолжает обслуживать control/diagnostics/поздний SceneApplied ACK,
  включая гонку final frame перед ACK; нет spin на ready mailbox.
- Старый worker без точного PreviewControl=1: Pause `[X]`, неизвестные пакеты не
  отправляются, обычный IPR доступен. Legacy IPR/Final/Team не включают этот control;
  протокол envelope1/MaterialDesc6 и прежние serialized IDs сохранены.

## Приёмка UV provenance M3

- На Corn Plant сопоставить object/binding IDs в source binding.uv_source и
  worker.binding: chosen_on_mesh/owner/domain, captured_maps, exported_uv_count,
  selected ordinal и coordinate_node/type. Найти конкретную границу потери UV,
  а не считать само появление диагностического текста исправлением.
- Отдельно missing tag, data count != polygon count, no data и non-finite карты;
  inherited author UV и cache UV с одинаковыми именами. Никакой подмены первым
  доступным UV и изменения polygon/selection/material IDs.
- Named UV отсутствует / имя неоднозначно / выбран другой ordinal / атрибут
  отсутствует; tangent Normal и implicit Image Vector. Текст описывает последний
  неразрешённый coordinate node, не заявляет полный перечень ошибок всех веток.
- Длинные имена и кириллица: весь diagnostic packet валиден UTF-8; inventory
  ограничен8 элементами/список, но UV capture и выбор видят полный набор карт.
- Одинаковые snapshots/Draw/сохранившаяся ошибка не создают поток repeats;
  изменение inventory при тех же flags публикуется, корректный UV resolve закрывает
  source Info/worker Warning. Constant material без координат не получает ложного
  worker placeholder из-за source Info. IPR/Final и Undo/cache rebuild отдельно.

## Метрики интерактивности D2

Цели, не измеренные результаты: тёплая лёгкая сцена observation→SceneApplied ACK
P95≤150ms, raw frame→Draw P95≤150ms, ориентир≥5 новых кадров/с; при drag минимум
два новых camera-кадра за2s до отпускания. Учитывать poll→delta→reset→frame→commit→Draw,
затраты capture/OCIO/display на100ms, memory/VRAM и хвосты ожиданий.
Superseded/no-ACK не удалять из статистики, cold/settle/recovery отдельно.
Burst/ranges/structural edits/Undo/generated caches/Stop/Reload/IPC loss не теряют
данные до ACK; incremental scene совпадает с independent full capture.
Process.Responding и повтор старого frame не доказывают отзывчивость.

### A2 compact converter acceptance (source only, 2026-11-05)

Отдельной командой: native compact/dock/DPI, no title/document rows, Image texture
profile Source/Auto; Advanced/Report independent folds; no stretched rows/buttons.
RS Object: Visibility/ObjectID groups ON/OFF and inheritance, source retained,
existing Cyclex preserved, multiple/animated tags skipped, unsupported sections
reported. Renderer Current/Copy+activate, Output/Save/frame/VP data, inherited
profiles/Takes, active profile Undo/Redo and cancellation/rollback; Analyze makes
no changes. CPU/worker/render запусков этой правкой не разрешено.

### R6: приёмка перехода на нативный Save/Multi-Pass (source 2026-11-10)

Plugin Release local-20261110-223900-087 собран; установка/тесты не выполнялись. По отдельному разрешению: установить; Z/Normal/Emission и все 21 AOV без Post Effects; автосинхронизация/Undo/Off/Mode Disabled; старые File/Both; PV layers и реальные имена/значения EXR32 Multi-Layer ON/OFF; Save выключен; effective Take/Queue; отмена и ошибки отсутствующего буфера; data passes без display transform. API AOV/sub-ID/имен пока не подтверждён runtime. Предыдущие сценарии private AOV File writer заменены этим контрактом.

R6 name-fields acceptance: automatic create/rename/enable/disable without Update button; saved/reopened names; old Output/Format/Depth and Claude Name/Enabled layouts; owner preset vs active preset; Undo/Redo; actual separate-file suffixes and multilayer channel names. Host/render runs require separate authorization.

R6 review build: Plugin local-20261110-233641-287 compiled successfully. Installation and host/render acceptance remain pending; worker was not rebuilt.

R6 filename fallback: пользователь подтвердил дефект предыдущей сборки — Funny_aov_1.0001. Source-fix назначает имя самому MultipassBitmap и ставит native naming flags в effective render. При отдельном разрешении проверить отдельные файлы/многослойный EXR, пустой native list, сохранённую сцену без нового редактирования полей, Unicode и повторный кадр. До новой сборки/рендера не считать исправленным runtime.
