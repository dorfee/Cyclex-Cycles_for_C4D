# ADR 0008 — большие снимки через shared mapping

Принято и реализовано. Control envelope сохраняет лимит16MiB; большие immutable
scene snapshots передаются через negotiated mapping descriptor, с lifetime
handle до подтверждённого потребления. Общий snapshot budget256MiB остаётся
ограничением, не обходится неограниченной аллокацией.

Counts/strides/overflow проверяются по validated byte extents, до чтения массивов.
Источник проверяет фактическую топологию, receiver — полный candidate state.
Превышение не приводит к тихому обрезанию. Particle и NET auxiliary pipelines
имеют дополнительные явно заданные лимиты. SDK pointers через mapping не идут.
Реализация повторно использует scoped Win32 mapping/transport; upstream не менялся.
Точные descriptor/limits — shared/scene_limits.h и текущие codecs. Ни mapping,
ни ранние standalone кадры не доказывают host/network приёмку нового сценария.
