# ADR 0011 — приоритет viewport input и безопасный capture

Принято: нельзя выполнять тяжёлый export/graph traversal в ответ на каждый Draw
или синхронно из повторяющихся UI notifications. C4D evaluated state читается
в разрешённом контексте с ограниченным бюджетом; UI/transport используют owned
snapshots и краткие locks. Busy transport ownership сохраняет последнее ready
представление до следующего data poll.

Matrix-only observer не читает mesh/UV/material/particle arrays и не останавливает
задачи ради Draw. Timer/event queue обеспечивают обновление без Draw; отмена и
ограниченное ожидание не заменяются ручным pump UI/GeSleep/StopAllThreads.
Повторные viewport notifications не должны умножать конвертацию и revisions.
Используются существующие capture/mailbox/native SDK механизмы. Текущие цели
latency/FPS и непроверенные сценарии — [TODO/D2](../TODO.md#метрики-интерактивности-d2),
контракт — [IPR](../reference/ipr.md), доказательства — issues/.
