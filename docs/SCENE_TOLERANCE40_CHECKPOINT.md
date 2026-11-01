# .40 — продолжение IPR при неподдержанном свете

2026-10-29. **.40 собрана и установлена: Release exit0, попыток 1.**
Отдельное разрешение на сборку/замену получено после закрытия Cinema. Сверены
22 runtime-файла, заменена только DLL; worker совместим и прежний.
.39 сохранена для отката. Сцены, материалы, выбор и активный документ не менялись;
агент не запускал Cinema, worker, IPR, render, ExecutePasses или тесты.
Результат в Cinema ещё проверяет пользователь. [Сборка/пути/SHA](BUILD_2026_10_29_40.md).

## Доказанная причина отсутствия кадров .39

Пользователь прислал Feedback для `Downtown_Office_rs.c4d`, epoch7: 1262 записи,
804 Info / 458 Warning; Error в этом экспорте нет. Worker только awaiting handshake.
Это неполная картина отказа: отдельные диагностики epoch3 и epoch8 содержат
одну и ту же блокирующую ошибку первоначального захвата:

`Unsupported Area shape on 'Light'. Use Rectangle or Disc.`

Объект: `Lamps and Lights/Lamp Bench/Ceiling Light - Retro 03/RS Area Light`,
root entity157, source type1036751. В последнем CSV — capture_begin, editor stop,
document evaluation и capture_error примерно через 2.26 с; нет snapshot_ready,
worker startup/ACK/frames. Worker не запускался, окно Cinema отвечает.
Source `LightFields` передавал capability-отказ `Exporter::Do` как fatal capture.

MCP session `4e3659f8ed54`, Cinema2027.0, процесс38240. Активен `Cycloid.c4d`,
офис открыт вторым документом. Read-only просмотр всех открытых документов
подтвердил у указанного RS-света TYPE=3 Area (parameter10000),
AREA_GEOMETRY=4 Mesh (parameter11010). В офисе также есть RS Point, две другие
Area, Portal, Dome и Infinite; они этим чтением не получили renderer PASS.
В Cycloid один native Omni, выключен. Генераторные light caches фонового офиса
при чтении отсутствуют; заново вычислять сцену агент не стал.

Подтверждения сохранены в workspace `E:/Documents/ChatGPT/EXE/work/ipr40`:
`ping.result.json`, `lights-read.result.json`, `rs-lights-read.result.json`,
`pasted-log-summary.json`, копии CSV/LOG отказа. Оригиналы:
[capture log](C:/Users/Feodor/AppData/Local/Temp/Cinecycles-IPR-38240-201067203.log),
[CSV](C:/Users/Feodor/AppData/Local/Temp/Cinecycles-IPR-38240-201067203.csv).

## Подготовленный законченный срез

- `Exporter` выдаёт отдельный typed capability refusal только для известного
  неподдержанного типа/Area shape, с parameter ID и фактическим числом. Invalid
  data/allocation/protocol ошибки не превращаются в такой отказ.
- IPR `LightFields` удаляет только неподдержанную light entity из render-state,
  устанавливает on=false и выводит `Warning [light.unsupported]`: документ, epoch,
  entity, параметр, источник/путь генератора и причина. Остальной capture продолжается.
  Повторный poll того же отказа не повторяет предупреждение и tombstone.
- Обычные и generated lights используют один путь. При возвращении к поддержанному
  виду тот же стабильный ID заново получает create+полный record; предупреждение
  помечается resolved. Retire/delete тоже разрешает предупреждение. Skipped lights
  не считаются включённым светом и не подавляют существующий camera auto-light.
- Draw не публикует предупреждения и не создаёт новые сущности. Смена capability
  ждёт прежний безопасный data observer; старый свет сохраняется до его прохода.
  Geometry export/BVH, worker, протокол и asset IDs не меняются.
- `StartExplicit` теперь публикует **любой** неуспешный Begin в Error Feedback,
  включая обычный return false после CreateIncrementalScene, а не только Result-error.
  Причина, документ/epoch и JSONL сохраняются; незапущенный worker больше не
  остаётся помеченным awaiting handshake после проваленной подготовки.
- Исправлена независимая ошибка статуса изображений: inventory хранил absolute URL,
  reader сравнивал его с relative URL. Общая SourceImageReference использует готовый
  GenerateTexturePath, а Portable сохраняет authoring URL ↔ emitted node ID.
  `connected` получают только изображения, оставшиеся после Finish; asset URL не
  путается с путём к кэшу. Pending/missing тоже сравниваются в одной системе имён.
  Loose-инвентарь не загружается и не отправляется worker ради отчёта.

## Границы и следующие задачи

«Всеядный IPR» закреплён как политика изоляции известных неподдержанных элементов:
адресный fallback/skip и продолжение поддержанной сцены. Дальше расширяем адаптеры
с готовыми SDK/LuxC4D/Blender/Cycles блоками, постепенно уменьшая число приближений.
Этот срез не добавляет физическую эмуляцию Mesh/Dome/Portal/Infinite или точное
совпадение RS и Cycles и не объявляет все аварийные состояния восстановимыми.
Legacy offline-path сохраняет прежний строгий отказ; текущая задача — IPR.

- [x] Проверить лог/CSV и реальные source-параметры по MCP, без сценоизменений.
- [x] Подготовить typed light fallback, lifecycle восстановления, fatal Feedback,
  canonical image status. Проверить SDK/исходники и diff чтением.
- [x] Отдельно разрешённая сборка и установка .40; .39 сохранена для отката.
- [ ] Ручная проверка офиса: capture завершается, worker handshake и кадры;
  Mesh-свет перечислен среди skipped, остальные источники работают.
- [ ] Shape supported→unsupported→supported, delete/Undo, Cloner/Symmetry,
  повторный Draw без revision и Validate Scene State — ручные/разрешённые проверки.
- [ ] RS свет: отдельный аудит Dome/Portal/Infinite/IES и прямого source adapter;
  предупреждать о реальном покрытии и использовать готовые Cycles nodes/geometry.
- [ ] RS material backlog по присланному логу: Color Layer 114 предупреждений,
  Maxon Noise35, IOR-to-Metal-Tints26, Tiles8, Invert Color7, Mix/Mod/Switch и
  групповые/пустые asset IDs. Узлы добавлять по реальным связям и публичным
  портам, через существующий нейтральный reader для IPR и converter, без выбора
  произвольной картинки. Дешёвый ближайший срез — Invert/простые Mix/Color Layer.
- [ ] Проверить `connected/loading/missing/unused` для relative, absolute, asset,
  discarded/disabled branches. Исправление статуса не доказывает загрузку пикселей.
- [ ] Остальные P0 стабильности, нормали/viewport .39, C4D Layers/Tile Off и
  offline adapter остаются в прежней приёмке.

[Ручные сценарии NOT RUN](../tests/manual/scene-tolerance40.md),
[STATE](STATE.md), [PLAN-16](../../plans/PLAN-16-materials-tags.md).
