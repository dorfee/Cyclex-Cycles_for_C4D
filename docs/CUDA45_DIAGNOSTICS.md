# P0 CUDA — диагностика .45, исходники, 2026-10-31

## Обновление выпуска

2026-10-31: по отдельной команде пользователя .45 **собрана и установлена** вместе
с изменённым worker. [Отчёт/откат](BUILD_2026_10_31_45.md). Ниже сохранён исторический
checkpoint подготовки; runtime-тесты пока не выполнялись, причина CUDA открыта.


Статус: подготовлен кандидат plugin `2026.10.31.45-device-diagnostics` и независимый
worker `2026.10.31.worker-device-diagnostics`. **Не собраны, не установлены, не запущены.**
Рабочая установка остаётся .44 с прежним worker. Причина illegal address не исправлена
и не объявляется установленной; выполнены наблюдение и защита после отказа.

## Что установлено по сохранённому журналу

Сохранён точный `Cinecycles-worker-56948.csv`, а не журнал другого worker.
SHA256: `201c27a222f9d94f9ab2de8b86a6bbf86afc98aab618ea4d09dc8fed674f605c`. Путь: `build/logs/triage/20261031-cuda44/`;
там же `worker56948-system-evidence.json` с хэшем, исходным путём и строками вокруг отказа.
Host trace48748-76475734 ранее сохранён с SHA256
`d317afb36ec414284d36a81db1a6f9dab05b09d1e4b385ae55b427a1744609b1`.

| tick ms | Событие старого worker |
| --- | --- |
| 76473281 | revision264: frame_progress45, затем code9 Cancelled |
| 76473343 | Start revision265; delta_validated, 5 операций |
| 76473343 | delta_mesh_changed; assignment changes2, binding metadata changes2 |
| 76473343 | material graphs/sockets/object properties changed0; sync_done/reset/start |
| 76473578 | revision265: первый семпл |
| 76473593 | code7 CUDA illegal address; старый worker ошибочно пишет revision0 |

По соседству пользователь менял Light.1 133.273→68.369. Но отказавшая ревизия
**не была доказанно только световой**: журнал отмечает также mesh/assignments/bindings.
В старом CSV нет Cancel/wait/join milestones и точных ключей этих пяти операций.
Нельзя доказать либо опровергнуть мутацию при работающей CUDA очереди по этому файлу.
`copy_from_device` и перечисленные integrator/prefix_sum — контекст обнаружения,
не доказанное исходное ядро повреждения.

Windows System, окно08:08–08:15 UTC (11:08–11:15 +03), содержит два nvlddmkm ID153:
08:11:40.9307336Z и08:11:43.1676213Z, records146933/146934. XML Data:
`\Device\Video8`, `Error occurred on GPUID: 100`; friendly Message недоступен.
В этом ограниченном запросе нет Display4101. Это сопутствующие ошибки драйвера,
**не доказательство TDR и не доказательство причины CUDA**. Другие журналы/дампы
и точное сопоставление времени исходного GPU-сбоя пока не проверены.

Текущий Win32_VideoController: RTX4080 Laptop GPU, Windows driver32.0.15.9144,
также Intel UHD и виртуальные Parsec/SuperDisplay. Cinema PID48748 ещё существует;
worker в момент инвентаризации отсутствует. Это не доказывает, какой GPU использовал
viewport в момент сбоя. Исторические VRAM и совместное использование GPU — unknown.

## Подготовленный код

- `worker/fault_diagnostics.h`: кольцо128 событий; отдельный last20, ограничение
  detail1536 bytes. Эпоха, scene/render revision, GetTickCount64, sequence, stage,
  value и operation keys (kind/id/field/set/delete); длинные списки явно truncated.
  Рутинные sample/frame ACK в кольце объединяются до первого каждого вида на
  ревизию, полный поток milestones остаётся в существующем CSV.
- События: delta decoded/validated отдельно от применённого native scene; Cancel
  received/observed, session cancel requested, wait begin/returned, render done,
  render joined, scene mutation begin, reset, SceneApplied ACK sent, FrameAck,
  error observed/sent и отклонённый запрос после device fault.
- Никакой новый GPU barrier не добавлен. Публичный `Session::wait()` закреплённого
  Cycles ожидает session-thread waiting/ending. Поэтому отчёт **не утверждает
  GPU drain**: нужны корреляция milestones и последующий разрешённый запуск.
- NVML загружается опционально только из System32; готовые NVIDIA APIs для driver
  и device-wide total/free/used VRAM. PCI ID берётся из уже созданного CUDADevice
  до рендера, один раз на Session; NVML index не приравнивается CUDA index.
  До Sync и после render/error снимаются отдельные snapshots. После ошибки не
  вызываются CUDA memory queries и queue synchronization ради диагностики.
  WDDM/отсутствующий NVML/неподдержанное устройство дают status и null, не нули.
  Это память всего устройства, не собственные allocations worker.
- Backend из выбранного устройства (текущий worker предоставляет CPU и OptiX;
  текст CUDA в ошибке OptiX не переименовывает backend). Device name/id, PCI,
  driver, display-device hint; совместное использование Cinema помечено unknown.
- При non-cancel render error: Temp `Cinecycles-worker-fault-PID-tick.json`,
  original first error и отдельная device error, build/SHA/protocol, UTC/ticks,
  memory, reported kernel context, env CUDA_LAUNCH_BLOCKING, history128/last20.
  Отказ записи отчёта не подменяет причину: report=unavailable.
- Контракт Error остаётся1024 bytes/protocol1. `worker.error` содержит исходный
  текст, компактный структурированный ctx с backend/device/driver/free+used
  до/после и путь JSON. Полные20 событий и длинная исходная ошибка — в JSON;
  намеренно не увеличивается packet без capability negotiation.
- Первый fatal сохраняется; Cancel не заменяет уже записанную ошибку. Device
  fault защёлкнут на connection: новые scene commands отклоняются; авто reset/
  restart не добавлены. Pipe остаётся до чтения ошибки клиентом, не закрывается
  немедленно с риском потери ещё не прочитанного сообщения.
- Preview атомарно публикует первую ошибку, сразу блокирует observer/mailbox
  Changed/Next, ACK/frame acceptance; UI в main/no-draw ставит Failed и выделяет
  существующую Reload. Последний показанный кадр сохраняется, автоматического
  перезапуска нет. Сброс — только при явном новом Start/Reload после очистки.

## Переиспользование и предел проверки

Использованы существующие CSV/IPC/Feedback/Preview lifecycle и готовый pinned Cycles
Session/device error state, без изменения upstream. Новый код — ограниченный
диагностический glue; NVML реализует телеметрию, свой GPU monitor не создаётся.
Публичные типы сверены с CUDADevice/OptiXDevice и CUEW, Session::wait() в pinned SHA
`a456b761034dda42c32eef9f4aae0fa5a5c9f604`.
NVML ABI: [Device Queries](https://docs.nvidia.com/deploy/nvml-api/latest/api/group__nvmlDeviceQueries.html),
[System Queries](https://docs.nvidia.com/deploy/nvml-api/latest/api/group__nvmlSystemQueries.html),
[официальный заголовок NVIDIA](https://raw.githubusercontent.com/NVIDIA/go-nvml/main/pkg/nvml/nvml.h).

Выполнено только чтение кода/API/логов и diff/whitespace review. Компиляции,
автоматических/host/GPU/UI-тестов, инъекции ошибки, worker/IPR/Cinema не запускали.
Готовность к runtime/отсутствие compiler warnings пока **не подтверждены**.
Не менялись зависимости, protocol/MaterialDesc, tags/geometry/export,
материалы/цвет/viewport loader и защищённый scene_incremental.inc.
Следующие разрешаемые запуски вынесены в [отдельный план](CUDA45_RUN_PLAN.md).
