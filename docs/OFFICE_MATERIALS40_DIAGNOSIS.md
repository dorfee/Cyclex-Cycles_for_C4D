# .40: офис до и после конвертации — диагностика по MCP

2026-10-29. Пользователь разрешил read-only проверку двух открытых документов.
Cinema 4D 2027.0, MCP session `0ad060e4000e`, процесс94204. Активный документ
`Downtown_Office_cinecycles-test2.c4d`; второй — `Downtown_Office_rs.c4d`.
Feedback обоих запусков подтверждает plugin `2026.10.29.40-light-fallback`,
worker `2026.10.29.worker-native-pbr-v6`, MaterialDesc6, capabilities0x01fef7ff.
Это не устаревшая DLL. Агент не менял документы, выбор, материалы, теги или
active document, не выполнял evaluation/ExecutePasses, IPR/render, тесты или сборку.
Read-only MCP exec_python автоматически вызывает StopAllThreads в адаптере.

## Что совпало и что действительно проверено

В каждом документе 919 объектов, 1027 авторских Material Tag и 263 материала.
В исходном все 263 имеют RS space; в конвертированном у всех 263 появился CC space,
HasSpace также сообщает RS space. Имена/порядок материалов сохранились.
Свернутые данные иерархии, мировых матриц, ссылок назначений, Selection, параметров
тегов и количества точек/полигонов дали одинаковый SHA256:
`f7f8dcad8ee0f31e9d6dbc1871db424c7fffa885c28ebbfb2c38e1b360062961`.
Это не сравнение всех вершин/UV/normal buffers и не доказательство их равенства.
Полное сравнение сохранённых внутренних RS-графов не выполнено: часть Python
GetGraph/GetRoot чтений возвратила `no target to copy for graphmodel`. Не объявлять
на этом основании повреждение графа или PASS сохранности каждого RS-графа.

## 1. Стена: сильная гипотеза Flat, принятые worker flags пока неизвестны

Первоначальное утверждение «причина подтверждена» было слишком категоричным.
Повторно прочитаны **все 22 не-UVW авторских тега в каждом документе**, непосредственно
через `TextureTag.GetMaterial()`. Проверены равенство SDK-объекта ссылке параметра,
GetDocument, единственный равный материал и единственный такой GUID внутри документа.
Материал не выбирался по имени/индексу. Все 22 записи совпали между документами.

Тег `Interiour/Decoration Wall`: GUID `107b4492dff61808be581f0300000000`.
Прямая ссылка даёт `Ceiling Light - Modern 01 - Wood`, C4D UniqueID creator200000219,
GUID `107b4492dff618083a5a1f0300000000`. Ссылка **SDK-object-equal** материалу тега
Steps в том же документе. Необычное имя действительно принадлежит назначению;
это не ошибка выбора index262. GUID между двумя копиями документов может совпадать,
поэтому проверки уникальности выполнялись отдельно внутри каждого документа.
У стены Flat2, у Steps UVW6. UVW tag у стены есть.

Разделены две стадии:
- Авторский CC-граф сохраняет подключённые roughness/bump maps.
- `BindingShader` создаёт отдельную render-копию и при активных отказавших flags
  заменяет **эту копию**, не изменяя авторский CC-граф. Это не противоречие.

Существенная прежняя недоговорённость: при `!material.hasBindings` worker сразу
возвращает material.shader **до проверки flags**. NeedsBinding требует ImageTexture,
UvMap или NormalMap в принятом дескрипторе. Один UV Context в авторском CC-графе
не означает, что UvMap действительно сериализован: без потребителей он не нужен.
Ещё влияют фактический winning slot/Selection, Clay, fallback и explicit named UV.
Поэтому утверждение «все22 обязаны стать magenta» неверно.

Обход подключённых CC-ветвей всех 18 материалов этих 22 назначений показал:
**13 назначений не зависят от координат, 9 имеют подключённые image maps**.
У последних текущие UV Context — Passthrough; неактивных wires в обходе не было.
Это прогноз по авторским графам, не чтение runtime material.hasBindings.
Для каждой строки указаны условные минимальные биты: ProjectionPending2, плюс
ParametersPending4 при известных Tile/Side/Seamless/Mix. Неэффективный тег может
вообще не попасть в metadata; остальные биты без runtime payload не установлены.

У материала стены исходный RS bump.inputtype=0, datatype Int64. Fallback0 выбирает
здесь тот же height Bump. Баг Int64 реален для normal1 Monstera, но не объясняет
неправильный выбор Normal/Bump у этой стены. Это не исключает все другие проблемы
шейдера, а проверяет именно предложенный второй кандидат.

Старые CSV подтверждают приём metadata для1071 объектов каждым worker в revision1,
но содержат только счётчик. Per-binding flags в JSONL нет; бинарного payload в
этих источниках нет, CINECYCLES_WORKER_TRACE_DIR сейчас не задан. Launcher не
сохраняет stderr/не наследует standard handles. **Нельзя выдать расчётные flags2
за фактически полученные этой BindingShader записью.** Итоговые flags и magenta
помечены неизвестными во всех44 строках; новый renderer/test не запускался.

Отдельно остаются 10 авторских Side/Seamless/Tile Off тегов. Конвертер материалов
не реализует покрытие назначения; generated caches могут добавлять экземпляры.

[Полная таблица и пределы проверки](OFFICE_MATERIALS40_BINDING_AUDIT.md).
Workspace JSON с44 строками, GUID тегов, Selection и условными/наблюдёнными полями:
`E:/Documents/ChatGPT/EXE/work/office-compare40/binding-audit.json`.

## 2. Доказанный баг reader: Int64 путает Normal Map с height Bump

У `Monstera Deliciosa - Leaf 03 - Front` в обоих документах исходные RS BumpMap:
`bumpmap@K0saWz0oAJAvTxE4xH$vUW.inputtype=1` (normal),
`bumpmap@Ol5DgJmhAFuvFtUETSevx3.inputtype=0` (height).
GetPortValue подтвердил **maxon.interface.Int64** у обоих enum.
`RsConstant` поддерживает Int32, но не Int64, поэтому значение1 читается как
fallback0. `ReadRsNormal` считает normal ветвь bump, а следующую height ветвь
пропускает как дополнительную того же вида.

В готовом CC-графе это видно непосредственно: файл `_normal.jpg` подключён выходом
Value к `Height -> Bump`, Normal Map node отсутствует; `_height.jpg` оставлен loose.
Это дефект общего material reader, влияет и на автоматический IPR, и на converter.
Не подменять его правкой Phong/Normal Tag геометрии или угадыванием по filename.

## 3. Доказанный баг reader: неверный ID Base Weight RS Standard

У RS Standard реальный порт — `standardmaterial.base_color_weight`.
На `27" Monitor - Screen` его значение0; на Monstera —1.
`AuditRsGraph` вызывает RsWeight с `base_weight`, что даёт несуществующий порт
и fallback1. Вес базового цвета игнорируется. OpenPBR и Standard должны иметь
отдельные проверенные port mappings; не менять ID по предположению для обоих.

## 4. Большая часть потерь — пока отсутствующие операции RS

В одном исходном запуске epoch4 есть 462 Warning, включая 114 ветвей Color Layer,
35 Maxon Noise, 26 IOR-to-Metal-Tints, 8 Tiles, 7 Invert Color и Mix/Mod/Switch.
Это число сообщений/ветвей, не число уникальных материалов. Ramps/Curves/Color
Correction пропускаются через основной вход; их преобразования не воспроизводятся.
Пять Surface, не распознанных как Standard/OpenPBR, оставлены SDK exchange.

Примеры из реальных графов:
- `Wood Poplar 001 200cm`: Base Color карта есть, но loose; у Surface константа.
  Roughness и normal-image-as-bump соединены. Файл сохранён, исходная композиция нет.
- `Bookcase 02`: три smudge-карты loose, к Surface подключён только UV Context.
- `Ceiling Light - Modern 01 - Wood`: pine Base Color отмечен unused, roughness/bump
  connected; Color Layer над Base Color не переведён.
- `Monstera`: basecolor/roughness/mask соединены, но RGB ramps упрощены, normal/height
  сломаны enum-багом выше; subsurface/displacement не входят в текущую поддержку.

Converter намеренно не выбирает произвольный Bitmap из неподдержанной ветви.
Следующие адаптеры должны читать реальные связи и использовать готовые Cycles
Mix/Math/ColorRamp/RGB Curves узлы и публичный SDK/LuxC4D, а не писать новые kernels.

## 5. Диагностика после конвертации скрывает потерянные операции

В native epoch4 — 817 Info и 462 Warning. В converted epoch5 — 3 Info и 5 Warning
(3 light messages и 2 aggregated material.capture). Объём предупреждений упал,
потому что сохранённый CC-граф уже содержит константы/loose-карты и не запускает
исходный RS reader. Это не доказательство правильной конвертации.
Существующий converter.report содержит исходные notices, но их происхождение
не остаётся активной пометкой потерь у редактируемого CC-материала.

Также одно изображение дублируется connected relative URL и loose absolute URL:
на мониторе обе ссылки ведут к `mxn_27monitor_screen_ srgb.png`. Image cache
converter сравнивает исходные URL без SourceImageReference canonicalization.
Loose карты не нужно отправлять worker; следует убрать ложные дубли/метки unused.

## 6. Отдельные случаи и пределы вывода

- Native Feedback фиксирует magenta-placeholder для Printer Cyan/Magenta:
  `Invalid material node 1 type=1 parameter Base Color [1]`. В converted epoch5
  этого отказа нет. Точное числовое значение после document->linear не измерено;
  не объявлять причиной NaN или конкретную величину. Проверить общий порядок
  преобразования/нормализации и допустимый диапазон до публикации MaterialDesc.
- Экран монитора: карта есть в обоих графах; native Feedback уже пишет connected,
  CC emission_color действительно соединён с тем же файлом и emission_strength=.25.
  По этим данным magenta первого кадра нельзя честно назвать потерей файла.
  Для полной причины различия требуется сравнение реально принятого worker графа/
  binding со снимком CC; такого дампа сейчас нет и новый render агент не запускал.
- Оба запуска пропускают Mesh-формы света и Infinite по принятой политике .40.
  Это объясняет отсутствие полного совпадения освещения с RS; не смешивать с
  отличиями двух кадров между собой. Mesh/Dome/Portal/Infinite не объявлены готовыми.
- Все оставшиеся magenta поверхности не сведены к одному флагу: backend stderr
  о binding flags не попадает в Feedback с полным object/material context.

## TODO — порядок ремонта

- [ ] Сначала RsConstant: Int64 и проверенные enum-типы, Normal -> Bump chain.
- [ ] Раздельные Standard/OpenPBR port IDs, Base Weight и linked weights.
- [ ] Одинаковая нормализация/цвет для автоматического reader и CC; Printer cases.
- [ ] Сравнение принятого MaterialDesc для native/converted, отдельный monitor case.
- [ ] Рабочие Flat/Cubic/Spherical/Cylindrical назначения по LuxC4D/SDK; затем
  Side/Tile Off/Seamless/C4D Layers по прежнему PLAN-16, без скрытия warnings.
- [ ] RS Color Layer/простые Mix/Invert, затем Ramp/Curves/Noise; реальные порты,
  готовые узлы Cycles, один reader IPR/converter.
- [ ] Canonical image identity converter, хранение provenance/loss notices для CC.
- [x] Read-only аудит всех22 не-UVW тегов, GetMaterial/UniqueID и CC dependencies.
- [ ] Binding diagnostics в Feedback: path, material, UV/projection и принятые flags.
  Исторические per-binding flags отсутствуют, утверждение о причине стены условно.

Разрешение на эту диагностику не является разрешением на новую сборку/тесты.
Исходники C++ и установленная .40 данным исследованием не изменялись.

Evidence: `E:/Documents/ChatGPT/EXE/work/office-compare40/mcp-evidence.json`,
`work/office_compare40_focus.json`, `work/office_compare40_feedback.json`.
Оригинальный журнал: Temp/Cinecycles-Feedback-94204-207502031.jsonl.
CSV пользователя: Temp/Cinecycles-IPR-94204-214078015.csv и -214421218.csv.
