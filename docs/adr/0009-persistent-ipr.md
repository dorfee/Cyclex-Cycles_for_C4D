# ADR 0009 — persistent IPR, epoch/revision/ACK

Принято и реализовано: один принадлежащий Preview worker/connection поддерживает
последовательность render revisions. Initial capture/full load затем обновляется
дельтами по стабильным entity IDs; worker подтверждает применённую scene revision,
не просто постановку пакета в очередь.

Mailbox объединяет правки относительно ACK; latest wins, stale epoch/base/ACK
отклоняются. После Reload старые пакеты/frames не принадлежат новому epoch.
Scene revision меняется только по данным сцены, render revision может меняться
из-за качества/settle. Повторный Draw не генерирует правку. Transform/material
не пересылают прежнюю geometry. Tombstone освобождает heavy data, поздний ACK
не воскрешает payload. Независимый full capture сравнивает нормализованную сцену.
[Текущий контракт](../reference/ipr.md); performance acceptance и S1/S2 —
[TODO](../TODO.md), доказательства — issues/stability.md.
