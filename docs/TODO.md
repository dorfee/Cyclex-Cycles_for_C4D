# Единая очередь работы

Состояния: **исправить** — дефект; **проверить** — код есть, результат не доказан;
**разработать** — функции нет; **проанализировать** — сначала установить контракт.
Каждая сборка и каждый автоматический запуск — только по отдельной команде.

| ID / приоритет | Действие | Критерий завершения |
|---|---|---|
| S1 P0 | Локализовать CUDA illegal address | Первый отказ + device/driver/VRAM/ring; доказанный trigger, проверенное исправление |
| S2 P0 | Разобрать Cancel/Session::wait hang и teardown | pre-join partial dump, milestones Cleanup, отсутствие зависания/каскада; CPU/OptiX сравниваются только по разрешению |
| S3 P0 | Локализовать execute-null host crash при Asset Browser | Точное действие/asset, matching stack и SDK lifecycle; не обвинять Maxon по одному стеку |
| M1 P1 | Исправить первую загрузку собственных viewport textures | Текстуры появляются без добавления чужого объекта/Reload; правильная инвалидация и освобождение |
| M2 P1 | Найти причину высветления части IPR | Сопоставлены image decode, source color space, linear frame и view transform; без слепой gamma-компенсации |
| M3 P1 | Исправить Corn Plant MissingUv | Путь source → Cloner/cache → binding/UV доказан; нет magenta и потери исходных назначений |
| A1 P1 | Собрать/принять подготовленный Cyclex authoring | Native drop/category EN/RU, Undo/Redo, Asset Browser URL, совместимость .47; [план](plans/authoring.md) |
| R1 P1 | Принять Picture Viewer/Render Settings | CPU/OptiX, settings migration, Region, PNG/EXR Straight Alpha, отмена/закрытие, два Final и Final после IPR |
| R2 P1 | Принять Team Render animation/single-frame | >=2 машины, assets/versions, tile assembly без швов, disconnect/retry/denoise/VRAM |
| P1 P1 | Принять исправления частиц .47 | count/channel removal, tombstone/late ACK, matrix/material/rays, IPR/Final/Undo, старый worker |
| D1 P2 | Уменьшить лишние обновления и Feedback repeats | Объяснены 102 graphs/6490 ops; повторный Draw не создаёт revision; повтор камеры/reflectance не спамит |
| L1 P2 | Перевести согласованные типы native/RS света | L0 inventory → mapping/units/tags → готовые Cycles nodes → адресная приёмка; [план](plans/materials-rendering.md) |
| M4 P2 | Закрыть материалы/проекции/C4D Layers | Livery/Monstera/native↔converted parity, nested shaders, projected Normal/Bump, selection/tag-stack/Undo |
| P2 P2 | Particle Material, UI Color/Alpha и typed User Data | Явный preset варианта A, Scalar/Color/Vector, настоящие defaults, сохранённые IDs |
| P3 P2 | Custom Objects + simulation/cache/Cloner аудит | Native prototype links, group/Cloner conflict, Download On/Auto/Off и render-copy; без молчаливых сфер |
| R3 P2 | Distributed frame-wide Time Limit | Корректный общий бюджет; до этого отклонять только эту опцию задания |
| R4 P2 | Stereo/Multi-Pass/AOV, затем scripts/CLI/Queue | Отдельная реализация и capability/acceptance; сейчас явный отказ, без тихой подмены |
| B1 P2 | Воспроизводимая сборка и community workflow | Чистый checkout, presets/lockfile, общие scripts, PR/review, пакет pair+manifest; [план](plans/platforms-community.md) |
| B3 P2 | Подготовить публичную поставку | Выданные Maxon IDs/совместимая миграция dev IDs, SDK/dependency licensing, подпись и полный runtime package |
| B2 P3 | Аудит macOS Apple Silicon | Платформенный IPC/lifecycle, CPU → Metal → IPR/PV; не объявлять поддержку до Mac-проверок |

Подробные доказательства: [устойчивость](issues/stability.md),
[материалы/viewport](issues/materials-viewport.md). Долгосрочные направления —
[ROADMAP](ROADMAP.md). Выполненные шаги не накапливаются здесь: они в STATE.
