# Cinecycles wire protocol v1

> 2026-10-25, PLAN-15 foundation: active source protocol is the preserved .13
> baseline. Optional .14 UpdateCamera/feature 2048 is withdrawn from active source.
> Local UI epoch is not serialized and is not a worker SceneAppliedACK.
> The negotiated epoch/delta extension is still pending; see docs/PLAN-15.md.

Нормативное описание начального протокола между плагином и worker находится в [ADR 0001](../docs/adr/0001-worker-ipc-contract.md). Реализация кодирования заголовка находится в [`protocol_v1.h`](protocol_v1.h).

## Принципы

- Только последовательности байтов с явно заданным порядком little-endian.
- Никаких указателей, C++ object layout, контейнеров Maxon, `std::string` или `sizeof(struct)` на wire.
- Любое поле длины проверяется до чтения, выделения и арифметики смещений.
- В каждом сообщении — версия протокола, тип, размер payload, session ID и request ID.
- Все асинхронные результаты помечаются ревизией сцены/кадра; устаревшие результаты отбрасываются.
- Команды жизненного цикла идемпотентны там, где это возможно: cancel/stop можно повторить.

## План типов

| Тип | Направление | Содержимое |
|---|---|---|
| `HELLO` / `HELLO_ACK` | обе стороны | версия, возможности worker и выбранное устройство |
| `START_RENDER` | plugin → worker | полная сцена, настройки, новая ревизия |
| `UPDATE_SCENE` | plugin → worker | базовая/новая ревизия и изменения объектов |
| `UPDATE_SETTINGS` | plugin → worker | настройки рендера и ревизия настроек |
| `CANCEL` / `STOP` | plugin → worker | отмена запроса или завершение сессии |
| `PROGRESS` | worker → plugin | состояние, samples, тайминг и ревизия |
| `FRAME_READY` | worker → plugin | метаданные и дескриптор разделяемого пиксельного буфера |
| `ERROR` | обе стороны | код, краткое UTF-8 описание, recoverable |

Числа типов и предел control payload (16 MiB) закреплены в ADR. Схема сериализации сцены и точный формат пиксельного буфера определяются до реализации соответствующих сообщений.

В `protocol_v1.h` реализованы кодировщики/декодеры заголовка, handshake и префикса ошибки. Handshake имеет фиксированные 8 байт: минимальная/максимальная версия и битовая маска возможностей (`CPU=1`, `OptiX=2`). Стороны выбирают наибольшую общую версию; при отсутствии пересечения worker отвечает `ERROR(UnsupportedProtocol)` и закрывает канал.

Payload `ERROR` имеет 8-байтовый префикс (код `u16`, recoverable `u8`, reserved `u8`, длина текста `u32`) и UTF-8 текст до 1024 байт. `DecodeErrorPrefix` получает целиком payload, проверяет длину, код, флаги, зарезервированное поле и UTF-8 без аллокации. Сам текст остаётся срезом исходного payload у вызывающей стороны.

Декодер заголовка требует ровно 24 байта и отклоняет неверный magic, неподдерживаемую версию, неизвестный тип и payload свыше 16 MiB. Ошибки возвращаются через `ProtocolError`; функции не выделяют память.
