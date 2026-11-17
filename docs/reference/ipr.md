# IPR, RenderView и RGBA: технический контракт

Здесь устройство данных и интерфейса. Статус поставки/наблюдений — [STATE](../STATE.md),
действия и приёмка — [TODO](../TODO.md), будущие этапы — [ROADMAP](../ROADMAP.md).
Наличие контракта в исходниках не означает runtime PASS.

## Lifecycle и ревизии

- ACK означает применение сцены worker. Latest wins; stale epoch/base/ACK/кадры
  отбрасываются. Reload — явное восстановление, device error не перезапускает worker.
- Scene revision меняется по данным сцены, render revision — также по качеству/settle.
  Повторный Draw не создаёт revision; matrix-only update не пересылает geometry.
- Capture читает SDK вне Draw; Draw использует готовые bitmap/owned snapshots и
  разрешённые transforms. Timer работает без Draw; симуляция/ExecutePasses ради
  observer не запускается. Final использует вычисленный render document.
- Камера по умолчанию Render View; Stage используется в явном Final Camera.
  Normal/UV/selection/material slots и отрицательный/nonuniform scale сохраняются.

## Два интерфейса

| Команда | Stable ID | Владение |
|---|---|---|
| Cyclex IPR | 1987654321 | Legacy UI/display/lifecycle, прежний RestoreLayout |
| Cyclex RenderView (Test) | 1987654360 | Собственный диалог/RestoreLayout/frames и display task |

Фасад preview.cpp регистрирует preview_legacy.inc и preview_test.inc. Низкоуровневые
capture/worker APIs общие, UI/mailbox/owned scene независимы. Один editor observer
обслуживает обе панели. Begin отклоняет второй IPR, пока первый захватывает сцену,
рендерит или завершает cleanup. Final останавливает оба, auto-resume нет.

Test — native modeless/dockable GeDialog/GeUserArea, начальный размер 1280×780,
три слоя по Cinecycles/Cyclex-RenderView-v2.html (source prepared, не собрано):
toolbar просмотра (каналы, камера, zoom/Fit/1:1, Add: Cyclex Material / Camera / Area Light / Dome Light / Converter..., Save PNG, toggle inspector);
изображение | inspector (гистограмма + вкладки Look/Layers/Render, строки
label|control, scroll только при нехватке места); transport снизу (Start/Pause/Stop/
Reload, Device/Denoise/Clay, качество/spp, Feedback) и строка статуса. Control IDs и
обработчики прежние. Denoise редактирует настоящий IPR-профиль. Wheel zoom, MMB/RMB pan
используют public MouseDrag; Fit и 1:1 сбрасывают pan.

Гистограмма: 128 bins display RGB8 опубликованного кадра (в RGBA с checker), считается
main/noDraw после публикации (≤10 Гц, сразу при новом Look), DrawMsg рисует только
owned bins. Подготовка кадра: ParallelFor полосами по 8 строк, общий const
ColorProfileConvert, frame-sized scratch; новый Look snapshot прерывает начатую
подготовку (latest wins), новый interactive кадр — только full. Интерактивность
не измерена. HTML-inspector (I6) удалён: мост 3–5 мс, но DPI/вёрстка неприемлемы.

Квадратные channel/settings UserArea-кнопки владеют bitmap как members; до Attach
Redraw не вызывается. Клик меняет желаемую видимость, HideElement/LayoutChanged
отложены до Timer/CoreMessage под reentry guard. Нет пересоздания controls,
CustomGui pointer или bitmap/file/scene чтения из Draw. Sidebar state живёт в
диалоге; недоступная иконка даёт квадратный text fallback и диагностику.
HTML не встроен в Cinema.
Pause/resume для Test собран в непоставленном пакете20261103-151921-182; shared wire tests PASS, host не принят. Python UI bridge не подключён.

## Pause/Resume RenderView Test

Native button2055 переключает volatile UI request (generation + desired flag),
не пишет документ/Undo и не меняет renderer settings. Applied snapshot отделён
от желания; быстрые Pause→Resume до первого ACK получают отдельные generations,
а не ложное «уже возобновлено». UI controls обновляются main/noDraw через event/
Timer, worker callbacks читают/пишут только owned atomics. Синхронизация сцены и
пауза — отдельные состояния, SceneApplied ACK не считается Pause ACK.

При наличии `PreviewControl=1` существующий transport отправляет request21 и
проверяет Applied22 с epoch/sequence/desired state; [wire](../../shared/protocol_v1.md#previewcontrol-v1-source-prepared).
Все32 feature bits заняты либо retired: именованная capability следует готовому
LightDesc pattern. Старая пара не получает неизвестные команды, Pause `[X]`
выключена; остальной IPR доступен. Legacy UI/Final/Team не запрашивают этот control.

Только render thread активной revision вызывает Cycles Session::set_pause.
Session/Scene/Progress/sample accumulation остаются прежними: Pause сама по себе
не отменяет revision, не пересоздаёт worker/Session и не пересылает геометрию.
ACK подтверждает применение native флага; текущая порция Cycles work может ещё
завершиться. В idle worker подтверждает политику, которую соблюдает перед стартом
следующей работы; это не обещание остановки компиляции или дренажа CUDA queue.
При отмене выполняются обе смены pause flag после progress cancellation, чтобы
разбудить condition variable независимо от предыдущего пользовательского флага.

Пока Pause запрошена/подтверждена либо Resume ждёт ACK, capture/Next/cancel-for-delta
удерживаются. Resume наблюдает текущее состояние документа обычным observer;
готовый ранее mailbox packet остаётся owned/допустимым, последующие изменения
применяются через существующий latest-wins/ACK. Clay/Validate на паузе недоступны.
Цвет/слои/zoom/PNG и поступление уже подготовленного кадра остаются доступны.
Stop/Reload/document switch/close/Final имеют приоритет и используют прежний cleanup.

Подтверждённая пауза не расходует frame receive timeout. Каждый command ACK имеет
отдельное ограниченное ожидание; пропущенный ACK даёт адресную ошибку и явный Reload,
не автоматический restart. Idle после финального preview frame продолжает читать
control/diagnostics/SceneApplied/Validated через общий side-packet handler, а signalled mailbox не создаёт tight loop при удержании паузы.
Приёмка I5 и существующие P0 отдельно в TODO; здесь нет runtime PASS.

## Цвет и слои

Поля VideoPost3901–3908 (и additive CorrectionsEnabled3910, missing=true): Display/Tonemap, config/display/view names, Exposure EV,
Gamma/Saturation. Color Corrections OFF сохраняет значения и использует neutral adjustment.
Пустые имена/config означают документ. Только реальные SDK views;
AgX/ACES/Filmic доступны при наличии в конфиге. Используются public CopyLinearWorkflow
и отдельный color-only document → UpdateOcioColorSpaces/SetParameter/GetOcioProfiles,
без изменения исходного документа и private OcioConfig factories.

Exposure/Gamma/Saturation работают в linear RGB до view; нейтральные значения
сохраняют signed RGB. Затем view/display применяется один раз; alpha не является
цветом. Отдельного нового Look-процессора и HDR GeUserArea здесь нет.

Image layer: Load/Clear, under/over, cover/contain/stretch, image/render visibility,
независимые opacity и use-alpha. Alpha inspection обходит цвет/слои; RGB/BW
показывают рендер. Эти каналы — инспекция, не новый export mode.

**AOV в IPR (RenderView Test, source 2026-11-13):** если в Render Settings > AOV
режим Enabled, включённые подключённые пассы (маска `save_here::MultiPassMask` ∩
`aov::ConnectedMask`) добавляются в меню каналов после RGBA/RGB/Alpha как
«AOV: <Label>». Маска фиксируется на сессию IPR: плагин публикует её один раз
полем `Settings/kIprPassesField` (8 байт, U64 LE), worker создаёт Cycles-пассы
`cx_<name>` вместе с сессией и отдаёт кадры формата 3 (RGBA + плоскости в
порядке каталога). Клиент вызывает AOV-callback до RGBA-кадра; RenderView
прикрепляет плоскости к этому кадру. Смена набора галочек перезапускает IPR
(Reload), потому что набор пассов живой сессии не меняется. Показ: data-пассы
(Z/Position/Normal/Roughness/UV/denoising) без view transform; одноканальные
нормируются по максимуму кадра (фон глубины исключён); цветовые пассы идут через
Look и view. AOV-канал показывается непрозрачным, без шахматки. Это только
просмотр: экспорт AOV — Final/Save Here (R6). То же подключено в «Cyclex IPR» (`preview_legacy.inc`).

**Light Groups / Puzzle Matte в IPR (source 2026-11-17, R10):** после AOV в меню
добавляются «Light Group: <имя>» и «Puzzle Matte k: R a G b B c». Раскладка
(`save_here::BuildExtra`) фиксируется на сессию и публикуется полем
`Settings/extra::kField` (=5): version, groups, mattes, remainder, хеши групп (FNV-1a имени,
по возрастанию), R/G/B ID маттов. Хеш группы идёт в Object field 8 и Light
field 16; worker называет группу `lg<hex>`. Кадр формата 3: после AOV-плоскостей
по 3 float на пиксель для каждой группы, затем каждого матта (`Options::extra_channels`).
Матты — data (без view transform), группы — цвет через Look. Смена имён групп или
слотов перезапускает IPR.
Owned raw frame и immutable presentation snapshot переживают Stop; смена вида
повторно готовит этот же frame на preparation thread с новым generation. Старый
generation не публикуется, geometry/worker/revision не меняются. Закрытие
освобождает CPU frames. Reference decode вызывается из UI-команды, предел16MP /
8192px; существующий ICC→sRGB processor сохраняется, стоимость загрузки не измерена.

PV GetColorProfileInfo передаёт rendering/view/display profiles. При CM-полях
Frame выдаёт adjusted associated linear RGB + alpha, Cinema выполняет view/output/save;
старые сцены без полей сохраняют прежний путь. Runtime callback order, Save/baking,
external OCIO/LUT assets на NET требуют отдельной приёмки по TODO.

## Feedback: очередь и журнал

Публикация/UI/file IO остаются main/noDraw. Deferred сохраняет owned bounded
UTF-8/context в ring128 под lock, без SDK scene pointers. Только соседние equal
local payloads (включая severity и весь адрес) объединяются с occurrence count;
A/B/A и worker observations сохраняют порядок. Counter насыщается вместо overflow.
Переход empty→nonempty будит pump; drain имеет reentry guard и одно итоговое
UI-событие. Обрабатывается только prefix очереди на входе; обычный dequeue имеет
кооперативную цель4ms между сообщениями, остаток ставит продолжение. Отдельный
SDK/file вызов не прерывается, это не обещание измеренного total latency.
Export/shutdown принудительно обрабатывают entry prefix. Severity change — новое
событие, а не повтор старого уровня.

UI xN обновляется при публикации. JSONL хранит cumulative repeat, агрегируя
повторы с интервалом1s; message/resolved немедленны, final counts принудительно
сбрасываются при export/trim/штатном shutdown. Idle flush не сканирует entries без
невыведенных repeats. Distinct queue overflow по-прежнему диагностируется; полный
поток worker fault events/first-error policy не заменяется этой агрегацией.

Native Look config использует checked Set/GetParameter и сохраняет обнаруженный
string/filename datatype. GetColorConverter по SDK всегда возвращает объект,
включая dummy при ошибке: dummy и пустые required OCIO profiles дают адресный отказ,
а не фиктивный готовый view. Display OFF использует linear target без загрузки
неиспользуемого config/списков, сохраняя значения для следующего ON. При отказе
переключения Look контролы восстанавливаются из последнего принятого состояния;
Undo проверяется до записи. После image/config FileSelect проверяется, что активный
документ не изменился. Это контракт error path, не диагноз S4.

## RGBA и граница сохранения

- **Источник прозрачности (source prepared 2026-11-03, не собрано).** Раньше Save >
  Alpha Channel не был связан с Cycles: при выключенном Film > Transparent Background
  фон рендерился непрозрачным и файл получал alpha=1. Теперь `ApplyHostAlpha`
  (render_settings.h), как у Standard/Redshift: Film Transparent включается, если
  включены Film > Transparent Background, **или** Save > Alpha Channel эффективных
  RenderData, **или** активный Cyclex Save Here с Alpha. Правило общее для IPR/RenderView
  (ReadDocumentRenderSettings), локального Final, Team server и Team client — хэш
  настроек совпадает. Final пишет Feedback `render.alpha_source` с причиной и режимом
  Straight/premultiplied. Мир продолжает освещать сцену; Transparent Glass отдельно.
- Чтением проверено: `render::Transparent` → worker `IntegratorSettings` →
  Cycles `Background::transparent`. Граф World/BackgroundLight и его strength
  не выключаются. `transparent_glass` остаётся отдельной существующей опцией.
- Native Alpha → OPACITY, RS opacity_color / geometry_opacity / Sprite и свои
  Surface.Alpha → Principled Alpha / Transparent используют существующий reader
  и socket map MaterialDesc6. Image Alpha Mode остаётся у ImageManager.
  Составная alpha classic shader и часть RS Color Layer по-прежнему приближённые
  либо неподдержанные и диагностируются; новый foreign shader support не добавлен.
- Worker Combined и transport — associated (premultiplied) Float32 RGBA.
  RenderView преобразует straight RGB существующим color processor и ассоциирует
  один раз при композиции; цветовые операции не преобразуют alpha.
- `PreparedPreviewFrame` владеет Float32 RGBA без checker и отдельным экранным
  RGB8. Одна immutable запись несёт epoch, scene/render revision, sequence и
  presentation generation. Bitmap и RGBA публикуются одной заменой под lock;
  сохранение удерживает ссылку, без копирования/файлового IO под draw lock.
- Два слоя используют premultiplied alpha-over: `A = Atop + Abottom*(1-Atop)`;
  visibility/opacity и use-alpha остаются прежними. Шахматка добавляется только
  при построении экранного RGB. RGB/Alpha/BW остаются инспекцией экрана и не
  заменяют сохраняемый RGBA-композит. Существующие display transform,
  exposure/gamma/saturation и SDR clamp сохранены.
- Подложка/верхнее изображение читаются штатным SDK loader в native bitmap и
  через RGBf/GRAYf scanlines в Float32. Убраны 8-bit GetPixel/GetAlphaPixel и
  деление на255; alpha 16/32-bit источника не округляется до 8-bit до композиции.
  Alpha не проходит ICC; существующее RGB profile conversion сохраняется.
- Save Preview PNG и Test automation subcommand 5 сохраняют закреплённый
  опубликованный RGBA: unassociate один раз → публичный SDK
  `AddChannel(true, true)` (straight) → PNG saver с `SAVEBIT::ALPHA`.
  PNG этой кнопки остаётся 8-bit; рабочая alpha до границы кодирования Float32.
  FileSelect открывается после закрепления кадра, новые публикации/Stop его
  не меняют. После Stop последний кадр сохраняется; закрытие освобождает frames.
- PV сохраняет существующий контракт associated RGB + отдельный Float32
  VPBUFFER_ALPHA; если Combined имеет 4 компоненты, alpha записывается и туда.
  Размер/тип alpha проверяются до worker, ошибка записи не игнорируется.
  Team frame связывает master alpha также для уже созданного слоя.
  Изображение/PNG16/EXR и Straight Alpha ON/OFF пишет/обрабатывает Cinema Save.
  Никакой preview checker/reference не передаётся в Final.
- `VPBuffer::SetLine` в SDK2026.3 описывает тип/глубину, но не устанавливает
  premultiplied/straight. Поэтому native association не переключалась по
  предположению. **Подтверждение этой границы в Cinema — блокер приёмки**;
  `render.alpha_contract` записывает выбранный контракт и RGB depth. Наличие
  кода не доказывает правильность PNG/EXR краёв или Straight Alpha в host.

Представление SetLine не объявлено доказанным поведением Cinema: соответствующая
проверка блокирует приёмку I2. [Восемь сценариев](../TODO.md#приёмка-альфы-i2).


Native PV и RenderView используют общие PrepareStraight/PrepareAssociated;
processor/checkbox общий с Render Settings. Alpha не проходит эти операции.
Native settings выводят readonly processing chain; Test summary содержит фактические
profile labels. Basic без OCIO не выдаёт стандартное sRGB encoding за tonemapper.

RGBA source follow-up: общий inverse-alpha теперь double и использует a>0 без
порога1e-8; очень малая positive coverage не стирает straight RGB заранее.
Save Here берёт отдельный raw Final RGBA, не опубликованный checker/inspection
кадр RenderView. Его код/ограничения — render-settings.md; экспорт слоёв RenderView
пока [X]. Это не подтверждение alpha association Cinema и не host PASS.

Source-only regression preparation: tests/shared/protocol_v1_tests.cpp содержит
независимый literal 24-byte PreviewControl fixture, invalid length/epoch/sequence/
reserved/pause values и exact BuildInfo token cases. Это проверяет wire boundary,
а не Session/ACK order, UI, CUDA drain, долгую Pause или teardown. По разрешению
один shared прогон2026-11-03 прошёл190 checks/0 failures. Реальная Pause остаётся
не принятой; новые запуски отдельно.

Настройки рендера IPR (включая Denoise) продолжают передаваться через прежний
Settings delta при выключенном Follow scene edits. Отдельный settings-only путь
не обходит сцену; busy mailbox сохраняет пакет до следующего main/noDraw poll.
На Pause значение сохраняется в документе и передаётся после Resume. Final
использует прежний отдельный профиль; режим Final quality сохраняет свой контракт.

Worker на каждой ревизии выставляет режим именованного Combined-пасса по
effective Denoise: ON → DENOISED, OFF → NOISY. Это восстанавливает желаемый
режим после понижения в Film::finalize_passes при OFF в persistent IPR.

## Cycles IPR (test), source 2026-11-16

Прежняя тестовая команда RenderView (Test) сохраняет command ID и RestoreLayout,
но отображается как Cycles IPR (test). preview_test.inc — отдельный клон текущего
Cyclex IPR с native DescriptionCustomGui, собственной route и состоянием backend.
Правая панель изначально скрыта: публичные GroupBeginInMenuLine + native
BitmapButtonCustomGui, HideElement и GroupWeights управляют только UI.
View > Settings panel — клавиатурная альтернатива. Native TabGroup переключает
Color / Output, AOV, References, Render. Наша HistogramArea остаётся в kRightPanel
над вкладками и скрывается вместе с ней; кадры/scene/settings не принадлежат панели.
Иконка команды использует существующий RGB24 + alpha loader Cyclex Object.
Внутренний sidebar toggle Node Editor не вызывается: он не предоставлен публичным
GeDialog API; для кнопки используются системные стрелки Cinema.
