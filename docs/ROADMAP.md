# Развитие Cyclex

Единственное место для будущего объёма и порядка этапов. Действия, приоритеты и
критерии приёмки — [TODO](TODO.md); реализация, поставка и наблюдения — [STATE](STATE.md).
Описание намерения не означает поддержку или разрешение на сборку/тест.

## Условия перехода

Устойчивость и корректность вывода важнее косметики/FPS. S1–S4 остаются открытыми;
контракт premultiplied/straight на границе Cinema блокирует приёмку альфы.
Уточнение о legacy UI не доказывает причину S4. Новые UI-изменения требуют
учёта этого инцидента; независимая подготовка альфы и чтение исходников допустимы.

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

Один backend, Cyclex / Cycles (Blender), общий reader для IPR и converter.
Довести native/RS/Classic, C4D Layers, normal/UV/projected bindings, image chains,
первую загрузку viewport. Затем Ramp, полный необходимый OpenPBR/узлы;
OSL — отдельный этап. Не объявлять прохождение неизвестных узлов их поддержкой.
Authoring без лишних шагов: создание материала/камеры/света с Cyclex-тегом из
RenderView (Add), теги с категориями-вкладками, точные слайдеры портов, новый
материал без пустого UV Context. Обновления IPR материалов не должны занимать
main thread плановыми полными ре-трансляциями (D1).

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

Apple Silicon: вынести Windows IPC/shared memory/process/events/locks/timers в
platform adapter, затем готовый Cycles CPU → Metal → IPR/PV. На Mac проверить
SDK/Xcode/dylibs/package/signing/lifecycle/цвет. Наличие Metal не портирует IPC.
Intel Mac/Linux — по отдельному решению; своё GPU-ядро/SVM не писать.

## Остальные границы

Volumes/curves/subdivision/motion blur/path guiding/baking — отдельные конвейеры
из готовых Cycles/SDK блоков, не включение UI-заглушек. Статичный GLB/PBR import
остаётся продуктовой целью; объём сверяется с existing importer/cgltf перед работой.
[Feature catalog](reference/cycles-features.json) — инвентарь намерений, его старые
defaults/фазы не являются support matrix.

RS-only чёрный viewport при Cyclex принят пользователем; bridge и массовые
служебные графы не развивать без нового поручения. Hydra migration не ведётся.
Устаревшие OpenCL/branched-path defaults из старых интеграций не наследовать.
