# ADR 0001 — отдельный worker и явный протокол

Принято и реализовано. C4D и Cycles работают в отдельных процессах; через границу
идут только сериализованные LE bytes и идентификаторы owned resources, не pointers,
SDK объекты или сырые C++ structs. Версии/длины/числа/ссылки проверяются до ACK.
HELLO согласует capabilities и actual backend; несовместимая возможность явно
отклоняется до вычислений. Build ID plugin и worker независимы.

Текущие envelope/limits — shared headers и ../reference/sdk-notes.md. Windows
named pipe/shared mapping/scoped handles пока платформенные. macOS adapter
ещё не реализован. Это cooperative same-user IPC, не sandbox для чужого процесса.
Cancel/Stop/process exit и первый device error — часть lifecycle; проблемы
S1–S3 остаются открытыми, а не считаются решёнными самим разделением процессов.
