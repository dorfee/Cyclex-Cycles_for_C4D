# Текущее состояние — 2026-11-03

Только факты реализации/поставки и наблюдения с указанием источника. Задачи и
приёмка — [TODO](TODO.md), будущие этапы — [ROADMAP](ROADMAP.md). Наличие кода,
успешная сборка, установка и подтверждённый host-сценарий — разные статусы.

## Установленная пара

- Plugin **local-20261102-213406-080**, worker **2026.11.02.worker-lights-v1**.
  Plugin Release exit0 на SDK2026.3; 29 файлов поставки сверены SHA-256,
  заменена только DLL, worker/INI прежние. Полный откат, source manifest и
  matching PDB сохранены. Пути/хэши/пакет — [отчёт установки](releases/current.md).
- Поставка содержит **Cyclex IPR** (1987654321, legacy code пакета171814) и
  **Cyclex RenderView (Test)** (1987654360), отдельные UI/frames/lifecycle,
  общие capture/worker, один observer, запрет второго worker до cleanup.
  Final останавливает оба. [Контракт](reference/ipr.md).
- Включены прежние image drop/category/visible names, Scene Converter с
  Lights/Cameras/Renderer ON, Camera/Light/Object Override, ресурсы tag descriptions
  и иконок, native/RS light adapter и PointCloud fixes. Их наличие в поставке
  не означает подтверждённую правильность каждого сценария.
- Цели: C4D2026.3/2027 Windows x64, CPU/OptiX; SDK2026.3. Cycles закреплён на
  a456b761034dda42c32eef9f4aae0fa5a5c9f604, kernel/SVM не изменялись.
  Git HEAD на начало упорядочения был583eff1; local build ID не является commit.

## Подготовленные изменения — собраны, не установлены

- Автономное поручение2026-11-03: выбирать и реализовывать исходные задачи без
  build/test/host запусков, остановиться до остатка5% пятичасового окна. Backup
  исходного рабочего дерева: build/backups/20261103-autonomous-source-before.
- I3 подготовлен: семь native Description tabs Sampling/Light Paths/Denoising/
  Film-Alpha/Color-Output/Performance/System, название Cyclex без Prototype.
  Saved setting/plugin IDs и значения не мигрируются. IPR Reset Samples теперь
  имеет согласованный default1024, Final4096. Picture Viewer — первая вкладка.
- I4 подготовлен: общий PrepareStraight/PrepareAssociated для линейной коррекции
  RenderView и native PV, document flag CorrectionsEnabled3910 (missing=true),
  checkbox в обоих интерфейсах, сохранение ручных значений при OFF, readonly
  processing chain. OCIO-only controls выключаются в Basic/linear режимах;
  display conversion остаётся у preview converter/Cinema, alpha не меняется.

- P2 Color/Alpha/preset подготовлен: два typed output assets в категории Cyclex,
  UTF8 fixed names → existing AttributeNode19/20; явная команда1987654361 создаёт
  связанный материал без переназначений, один проверяемый Undo. Uniform viewport
  white/opaque помечен как приближение. Старые IDs/wire/worker не менялись.
  Общая команда создания также проверяет StartUndo/AddUndo и вызывает native
  Update(false,true) после вставки. Typed User Data не реализован.
- M1 source follow-up: empty TakeOutput до первой итерации больше не объявляет
  final; отдельный terminal failure завершает ошибку подготовки. Диагностика
  fallback/provider видна также вне V0. Локальные файлы читаются напрямую через
  SDK IsAccessible; virtual URL cache pin удерживается до конца decode. Initial
  texture load пользователя не принят.
- M2/M4 source follow-up: RS sRGB/Raw сравниваются без регистра, явный Linear
  Rec.709/sRGB сохраняется как linear_srgb в IPR и конвертере; Cubic/Smart не
  заменяются на Linear. Неизвестные explicit profiles диагностируются, ссылки
  остаются. Конверсия gamut ACEScg и причина высветления сцены не заявляются.
- D1 source follow-up: Feedback учитывает severity при повторе; соседние равные
  local messages занимают одну queue entry с occurrences, worker payloads не
  объединяются. Wakeup — empty→nonempty, один drain — одно итоговое UI-событие,
  защита от reentry. Drain ограничен entry prefix и кооперативным dequeue target4ms,
  продолжение ставится событием; export/shutdown форсируют entry prefix. JSONL
  repeat aggregates1s/entry и итоговые counts при
  resolve/export/trim/shutdown; active warning count не меняется при failed trim.
  Host/performance-приёмка D1 остаётся открыта.
- D1 material polling подготовлен: соседние selected/background checks одного
  материала объединяются в проходе PollMaterials; первая capture сохраняет stamp.
  Ожидающий IO граф перечитывается после нового ready в существующем owned cache,
  а не на каждом poll. Этот gate общий для IPR, Live OFF resource completion и
  Final. Dirty/graph stamps, forced capture и резервный sweep2s сохранены.
  Rotating registry получает хотя бы одну ещё не проверенную запись даже после
  дорогого selected capture; 2ms остаётся кооперативной целью, не hard latency.
  materialCaptures учитывает фактические translations во всех маршрутах.
  Это не доказанное устранение M1/S1–S4 и не полное устранение graph rereads.
- I5 Pause/Resume подготовлен только для RenderView Test: native button2055,
  owned atomic request generation/ACK, общий transport с named PreviewControl=1,
  новые control messages21/22 без смены envelope1/MaterialDesc6/feature bits.
  Worker render thread использует public Cycles Session::set_pause; idle хранит
  политику. Capture/deltas удерживаются до Resume ACK, кадр/Look/PNG доступны.
  Stop будит wait-for-work переходами флага после cancel; bounded ACK timeout
  адресен, долгий confirmed pause не считается frame timeout. Ни lifecycle,
  ни S2 исправлением не объявлены: CPU/OptiX/host приёмки не было; Release ниже.
- M3 UV provenance подготовлен: source binding.uv_source Info показывает
  выбранный тег/владельца, linked/cache identity, polygon domain и причины
  отбрасывания первых8 native UV maps. Worker binding warning содержит имена
  flags, node/type последнего UV failure, статус selected/requested UV и
  ограниченный inventory attributes/authored names. Изменённый inventory
  обновляет warning даже при прежних flags; одинаковый текст не повторяется.
  UTF-8 labels не режутся внутри символа. Wire/выбор UV/shading не меняются;
  потеря UV Corn Plant не локализована и не объявляется исправленной.
- I4 error-path follow-up: checked native OCIO mode/config Set/GetParameter,
  string/filename datatype allowlist, отказ при documented dummy converter или
  отсутствующих required profiles. Display OFF не грузит unused config/списки;
  отказ смены Look восстанавливает controls, Undo проверяется до записи, после
  FileSelect проверяется active document. Расчёт профилей не меняет исходный
  документ; worker/wire не меняются;
  прежний S4 не объявляется локализованным/исправленным.
- Этап1 RGBA: Float32 RGBA отдельно от экранного checker/RGB8, атомарная
  публикация frame IDs, PNG с настоящей alpha и закреплением кадра до FileSelect,
  alpha-over слоёв. Reference читается SDK native loader через RGBf/GRAYf без
  8-bit промежуточной alpha. PV проверяет Float32 alpha buffer/ошибки записи,
  Team связывает master alpha также для существующего слоя.
- Bounded preview.ui.phase и preview.ui.color_types в существующем Feedback
  JSONL для расследования S4. Это диагностика, не доказанное исправление crash.
- B1 source-only: manual_build.ps1 подготовлен для source.zip/manifest, SHA
  outputs/configs/tools, отдельного local-worker ID, guard observed inputs/HEAD/
  Cycles core pin и атомарного receipt/latest. Отказ оставляет complete=false и
  partial package; версии headers не затирают замеченную параллельную правку.
  Release All helper выполнен; исправлена передача backup path в File.Replace
  под Windows PowerShell. CheckOnly/error-path suite не запускались. Это не
  isolated build/full runtime/matching PDB: эти части B1 открыты. Границы — DEVELOPMENT.
- I2/R5 source follow-up: common inverse-alpha сохраняет positive a<1e-8;
  отдельный Save Here VideoPost1987654362, EN/RU/native token UI, owned final RGBA,
  common Look masks, PNG8/16/EXR16/32 и Separate Alpha подготовлены. Encoding после
  worker success; files — temporary/rename, existing output требует explicit
  Overwrite. Alpha allocation/association требуют host-приёмки: иной depth даёт
  отказ без записи. Region/NET/post layers/dithering не подключены.
- R6 начат только catalog/dependencies pinned Cycles; все export routes=false,
  галочки [X]. Worker pass requests/transport/EXR layers не реализованы. No wire/
  MaterialDesc/feature mask изменения; нельзя объявлять AOV рабочими.
- По команде приёмки I3/I4/I5/P2/M1/D1 прослежены source paths Description→saved
  profiles, common Look→presentation, request/ACK→native Pause, Color/Alpha→preset,
  provider TakeOutput/readiness и queue/severity/journal Feedback. Это чтение,
  не доказательство правильности в host. Новые literal/malformed PreviewControl
  cases добавлены в protocol_v1_tests; target собран, один прогон190 checks/0 failures.
- Эти изменения **не входят в установленную DLL**, но вошли в непоставленный
  Release package local-20261103-151921-182 / local-worker-20261103-151921-182.
  Установки/Cinema/worker/GPU/render запусков агентом не было.

## Разрешённая сборка и shared-тесты

- 2026-11-03: пользователь отдельно разрешил Release Plugin+Worker, сборку и один
  прогон ровно шести shared targets без установки и host/render.
- Успешный пакет: build/manual/20261103-151921-182-all, compile/package exit0,
  complete=true; все34 output files и source archive/manifest сверены SHA-256.
  HEAD из receipt: 74035f183b8d8ef88d8f9361594472203e96b18a; commit агентом не создавался.
- Plugin SHA D7B19237D41C25DB2173188363D61FC6C9E2A1BE94F07CE8BD34279FB38581F6;
  worker SHA 9711BE0F9DCA91E223169666A9967C7A63519E5CDC5C1747EAEB5CACB96548EA.
- Один CTest invocation: protocol_v1/pass_buffer/scene_snapshot/preview_foundation/
  scene_delta/render_settings — 6/6 PASS, 0 failures. Protocol190 checks/0 failures.
  Это wire/model/CPU-buffer tests без worker/host/GPU; они не подтверждают реальную
  Pause/OCIO/Description/viewport/particle/Feedback работу в Cinema.
- Receipt/JUnit/full test log: build/acceptance/20261103-151921-182/.
  Build logs: build/logs/manual/20261103-151921-182-all. Неудачные попытки151228-959,
  151412-359 и151615-504 сохранены как incomplete; последняя с успешной компиляцией,
  но отказом упаковки. Причины исправлены: iferr block, SDK namespace/DescLevel/
  const/String/integer overloads, constant /WX test expressions и File.Replace.
- Installed DLL/runtime worker хэши повторно прочитаны и совпадают с прежним
  installation receipt. Не устанавливалось. Symbols в новом helper не собраны;
  style/compiler warnings сохраняются в логах. S1–S4 и host acceptance открыты.
  После сборки исправлены только CRCRLF в helper и документация; product sources
  не менялись. Package source archive хранит точный исходный снимок успешной сборки.

## Наблюдения пользователя и границы доказательств

- **Ручное сообщение пользователя:** повтор вылета22:01 на213406; позднее
  уточнено действие в старом интерфейсе. В native report тот же fault site
  Cinema4D.exe+0x33DC3/null read0x20 и12 BaseContainer CRITICAL. Это один открытый
  инцидент S4, но общая причина и её исключительная связь с legacy не доказаны.
  [Факты и гипотезы](issues/stability.md).
- **Ручное сообщение пользователя:** новый RenderView Test сейчас работает;
  цветовой интерфейс требует доработки. Это первичное положительное наблюдение,
  не PASS пяти сценариев I1 и не закрытие S4.
- **Чтение MCP более ранней161804:** NodeSpace доступен, tag layouts ещё пустые;
  затем исправления ресурсов собраны/установлены. Три текущих tag layouts/icons
  формально не приняты. [Диагноз](issues/materials-viewport.md).
- **Агент:** чтение исходников/SDK/native reports и diff; при установке213406
  сверены артефакты. Runtime-приёмка I1/I2/Final/NET не выполнялась агентом.
  Пользовательские ручные наблюдения этому утверждению не противоречат.

## Реализованный объём и технические границы

- Persistent worker/IPR/deltas/epoch/ACK/shared memory, evaluated geometry/cache,
  normals/UV/Phong/assignments, transforms и generated objects.
- Own Cyclex / Cycles (Blender) graphs, native/RS/classic reader и немодальный
  Scene Converter. [Материалы/конвертер](reference/materials.md),
  [NodeSpace/drop/category](reference/node-authoring.md).
- SDK viewport provider своих графов, Feedback/JSONL/identity/binding diagnostics.
- Native/RS light types и LightDesc1, Camera/Object overrides;
  [свет](reference/light-settings.md), [теги](reference/tag-settings.md).
  Units/projections частично приблизительны, host/NET-приёмка открыта.
- Render Settings54 поля, общий Final capture, PV/Advanced/Team adapters;
  [поля/API](reference/render-settings.md), [матрица](reference/render-compatibility.json).
- PointCloud/ParticleSetDesc1 с typed RGBA, limits/tombstones/visibility/material;
  [wire и текущие режимы](reference/particles.md).

## Что не принято

Открыты CUDA/Stop/host crashes, first viewport texture load, высветление части
IPR и Corn Plant MissingUv. Не подтверждены native alpha association/Straight
Alpha/PNG16/EXR, Region/teardown/VRAM и Team Render на двух машинах.
Source prepared и implemented_unverified не означают verified. Все критерии
собраны в TODO; список намерений и этапы2–5 находятся только в ROADMAP.


## Продолжение автономной работы

Текущая команда — приёмка I3/I4/I5/P2/M1/D1. Разрешённый compile/shared этап
завершён: Release pair + 6/6 shared PASS. Выше точные package/IDs/hashes/logs.
Предыдущие source-правки сохранены; R6 export не подключён. M3 отложена, UV
диагностика получила только необходимые compile-time integer casts; выбор UV
и причина Corn Plant MissingUv не менялись. Новых installation/host/render/GPU
разрешений нет; user scenes/prefs не менялись. Установленная пара прежняя.
Diff --check без замечаний; это не runtime acceptance шести UI/render функций.

Пятичасовое окно обновилось между поручениями. Последняя проверка: использовано
35%, осталось65%; порог5% не затронут. Для продолжения прочитать STATE/TODO,
новые сборки/тесты отдельно и не приписывать compile/shared PASS причине S1–S4.

Последний совокупный source snapshot:
build/backups/20261103-acceptance-built/
(prepared.zip, manifest.json, changes.diff, scope.json). Baselines текущего
продолжения: acceptance-source-before, acceptance-compile-before,
acceptance-compile-sdk-before и acceptance-receipt-before (в build/backups).
Предыдущие совокупные пакеты: build/backups/20261103-acceptance-source-prepared,
build/backups/20261103-savehere-source-prepared,
build/backups/20261103-build-receipt-source-prepared,
build/backups/20261103-pause-source-prepared,
build/backups/20261103-uv-provenance-source-prepared,
build/backups/20261103-material-poll-source-prepared,
build/backups/20261103-feedback-source-prepared и
build/backups/20261103-autonomous-source-prepared. Исходные baseline сохранены
рядом с суффиксом source-before. Все снимки вне plugins.

Следующие незавершённые части: приёмка D1 и дальнейший graph observer/host-perf,
alpha gateI2, native tabs/Look/Particle acceptance, реальные причины S1–S4 и M1/M2/M3;
typed User Data/Custom Objects не реализованы; I5 подготовлен и требует приёмки.
Следующее по текущей команде: отдельная installation/host приёмка шести блоков,
с сохранением rollback и согласованными конкретными сценариями. Compile/shared
этап закрыт; эти тесты не закрывают GPU/host/visual критерии.
Далее открыты Float32 alpha encoder/association gate, R5 post layers/dithering/
codec settings и реальный R6 pass transport/EXR export.
До отдельного разрешения продолжать только исходники; после source diff сохранить
checkpoint до5% остатка. R5/R6 не приняты. Каждая сборка, установка и конкретный запуск
требуют отдельной команды; тесты/сценарии TODO не являются разрешением.
