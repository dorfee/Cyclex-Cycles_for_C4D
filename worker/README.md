# Native Cycles worker

cinecycles_worker.exe линкуется с закреплённым Cycles и использует Session,
OutputDriver/Combined и готовые shader/geometry/light APIs. Worker не читает C4D;
плагин передаёт сериализованные данные через IPC. [Архитектура](../docs/ARCHITECTURE.md).

Текущий путь поддерживает persistent scene/deltas, epoch/revision/SceneApplied ACK
и progressive RGBA32F frames через shared memory. Клиент подтверждает чтение;
старые поколения не подменяют текущие. Отмена/STOP и освобождение Session — часть
lifecycle, автоматический restart после device error не вводится.
PassBuffer переиспользует атрибутированную основу CCSycles. Numeric contracts
задают shared headers; [SDK/wire](../docs/reference/sdk-notes.md),
[IPR/RGBA](../docs/reference/ipr.md), [envelope](../shared/protocol_v1.md).

## Сборка и диагностика

Текущие команды и их side effects описаны в [DEVELOPMENT](../docs/DEVELOPMENT.md).
manual_build сохраняет отдельный пакет; tools/build_worker.ps1 также меняет
runtime build/cycles-install и не является командой «только собрать».
EXE без библиотек/ядер не является полным runtime. Каждый build/test/render
запускается только по конкретной команде пользователя.

tests/tools могут содержать исторические final-only/side-by-side fixtures;
их наличие не доказывает поддержку современного host/CLI или прохождение приёмки.
Фактическая пара/наблюдения — [STATE](../docs/STATE.md),
[открытые проблемы](../docs/issues/stability.md), [очередь/приёмка](../docs/TODO.md).
Обзорные PNG старых standalone-тестов с тестовым tonemapping не являются OCIO parity.
