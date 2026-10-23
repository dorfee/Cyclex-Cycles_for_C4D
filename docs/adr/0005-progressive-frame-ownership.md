# ADR 0005: согласуемые прогрессивные кадры и подтверждение чтения

Дата: 2026-10-22. Статус: реализовано и проверено вне C4D; новая панель скомпилирована, в host не установлена.

## Повторное использование

Использовать существующий Cycles Session/OutputDriver и CCSycles PassBuffer. `update_render_tile` — готовый callback для промежуточного изображения. Локальный Cycles SHA a456b761034dda42c32eef9f4aae0fa5a5c9f604, CCSycles источник/лицензия в PROVENANCE. Собственный glue ограничен публикацией IPC и синхронизацией панели.

## Согласование и wire format

Версия заголовка остаётся 1. HELLO.features bit3 (8) запрашивает streaming. Worker возвращает этот бит только при запросе; остальные возможности сохраняют прежние значения. Если worker не вернул бит, новый клиент принимает прежний финальный FRAME_READY. Без бита worker не отправляет новые поля или промежуточные кадры.

Streaming FRAME_READY сохраняет префикс 48 байт и ASCII name из ADR 0002. frame_revision растёт строго 1,2,... В конец после name добавляются три u32 LE: final (0/1), samples_done, samples_total. Длина строго 48+name_size+12, samples_done<=samples_total; total совпадает с START_RENDER. Request ID связывается с START_RENDER.

FRAME_ACK message_type=11, payload ровно 16 байт: scene_revision:u64, frame_revision:u64. ACK разрешён только для единственного промежуточного кадра в полёте; неверные revision/sequence/size, ACK без negotiation или после final отклоняются ERROR(InvalidMessage). Никакая ошибка ACK не освобождает опубликованный mapping. Для final подтверждением остаётся STOP, как раньше.

## Владение и задержки

Worker создаёт новый уникальный read/write mapping, полностью записывает его до FRAME_READY и затем не меняет. Клиент открывает read-only, копирует private pixels, закрывает view и handle, затем отправляет ACK. Только после ACK worker освобождает свой view/handle и может публиковать новый кадр. Пока ACK не получен, новых дескрипторов нет; PassBuffer хранит последнее вычисленное изображение с ограниченным объёмом. Intermediate snapshots могут быть пропущены. Очередь mapping не растёт.

Cyсles update callback ограничен примерно 200 ms; host Timer 100 ms. Это не обещание 5 fps: обновления зависят от устройства, времени семплов, копирования, цвета и UI. Final публикуется отдельно после полного завершения Cycles; final metadata не предполагается по sample count. Cancellation/STOP/разрыв по-прежнему завершают только собственный worker. Существующий deadline 120 s остаётся ограничением native-сеанса, простой worker/неполный пакет также ограничены.

## Потоки

PassBuffer использует mutex. Generation и samples — атомарные; errors читаются контроллером только после done acquire/join. В progressive-режиме control thread единолично владеет staging bytes/mapping, render thread пишет только PassBuffer. В панели background callback пишет private pixels под exclusive SRWLOCK и выставляет ready. Main Timer читает под shared lock и вызывает только собственные SDK UI/color функции. Завершение задачи подтверждается Wait перед освобождением сцены/массива. Документ C4D не читается worker-потоком и не отправляется в IPC.

## Границы проверки

Standalone streaming 5/5, native client 13/13, legacy IPC/scene 23/23, shared 3/3 PASS. Требуются host-проверки промежуточного вывода, отзывчивости UI, Stop/close/exit и цвета. Смена/дельты сцены, reuse Cycles scene/session между Render, Pause/Resume, AOV ещё не реализованы. Новая панель не закрывает проблему прежнего GUI crash Picture Viewer.
