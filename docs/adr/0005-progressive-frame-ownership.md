# ADR 0005 — progressive frames и подтверждённое владение

Принято и реализовано через готовые Cycles Session/OutputDriver и CCSycles
PassBuffer, с project IPC/UI glue. Render thread пишет свои данные; transport
публикует immutable frame/mapping. Память нельзя перезаписывать/освобождать до
нужного подтверждения чтения/завершения. Неверный ACK не освобождает mapping.

Согласуются streaming/frame format и monotonically increasing sequences;
epoch/scene/render/frame identities не дают показать старый кадр новой сцены.
UI получает owned pixels/snapshots и применяет display transform один раз.
Join/teardown предшествует освобождению scene/buffers; backlog и frame ACK
не должны блокировать отмену. Точные packet fields — shared/protocol_v1.h,
core/worker_client.h и текущий worker, не старый одноразовый prototype.
Host Stop/close/exit/color и CUDA hang требуют актуальной приёмки (S1–S3/R1).
