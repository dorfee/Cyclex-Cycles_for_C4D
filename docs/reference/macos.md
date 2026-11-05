# macOS: platform boundary и dependency receipt

Источник этой границы — `codex/macos` от `5753967`, Apple Silicon / Cinema 2027.
Этапы и приёмка находятся только в [ROADMAP](../ROADMAP.md) / [TODO](../TODO.md).
Здесь описаны технические контракты; наличие исходников не означает поддержку.

## Локальные исходники

| Каталог | Проверенная ревизия | Назначение |
|---|---|---|
| E:/VIBECODE/blender | 3894a0daa57f61a2c73c20156ef50817c1808170 | Reference; не runtime dependency плагина |
| E:/VIBECODE/cycles | c231d5538778e9265800e63342a562c4f4326cf3 | Другой checkout; не подменяет закреплённое ядро |
| E:/VIBECODE/Cinecycles/build/deps/cycles-source | a456b761034dda42c32eef9f4aae0fa5a5c9f604 | Закреплённый официальный Cycles; только чтение из Mac worktree |
| Cycles lib/macos_arm64 | 5a140a8ccc8c070221b1b06e2c6f89f136c5758d | Требуемый LFS gitlink, локально пока не получен |

Для подготовки адаптеров исходников достаточно. Для Mac-сборки нужны Mac,
Xcode/macOS SDK, официальный Cinema SDK и именно закреплённые arm64 библиотеки.
Windows DLL/CUDA/OptiX не являются их заменой. Наш third_party/cycles в отдельном
worktree пока не инициализирован; чужие build/deps здесь не обновляются.

## Process-local primitives

`core/platform/primitives.h` выбирает Windows или POSIX implementation. Это
процессная память и синхронизация mailbox, **не межпроцессная shared memory**.
Интерфейс не требует Cinema SDK/STL и не меняет wire structs или feature bits.

| Операция | Windows | Darwin/POSIX |
|---|---|---|
| Allocate/Reallocate/Deallocate | process Heap | malloc/calloc/realloc/free |
| Atomic32/64 | LONG/LONG64, Interlocked | int32_t/int64_t, __atomic seq_cst |
| RwLock | SRWLOCK | pthread_rwlock_t |
| Event | auto/manual-reset HANDLE | mutex + condition + guarded signaled flag |
| NowMilliseconds | GetTickCount64 | CLOCK_MONOTONIC |

CAS возвращает прежнее значение в обоих случаях. Refcount и revision атомики
сохраняют полный барьер. Память освобождается тем же backend, которым выделена.
Нативные handles и адреса никогда не сериализуются.

Event хранит один сигнал: повторные Notify объединяются. Auto-reset потребляет
его одним успешным Wait; manual-reset хранит до Reset. Wait(0) — poll,
Wait(0xffffffff) — бесконечное ожидание. Ограниченные Darwin waits используют
pthread_cond_timedwait_relative_np и монотонный deadline с повторной проверкой
после spurious wakeup. Linux branch использует condition CLOCK_MONOTONIC.
Инициализация проверяется через Valid; Mailbox::Begin отклоняет неготовый backend.

Владелец завершает transport до Clear/деструктора mailbox и уничтожения event/lock.
API не разрешает разрушать event при живом waiter. Publish сохраняет TryLock
на главном потоке. Алгоритм epoch/revision/ACK/latest-wins и retirement один.

## Transport boundary

`core/worker_client_types.h` содержит прежние callbacks/Options/Result.
`core/worker_client.h` и `core/worker_location.h` выбирают native implementation;
Windows код перенесён в `core/platform/windows` без смены протокола.
Wide path API пока сохранён. Darwin OS foundation описан ниже, но ещё не соединён
с общим протокольным loop и worker main. Вне Windows текущий public Run dispatch
по-прежнему останавливает компиляцию адресно; успешного пустого рендера нет.
Platform=windows в SDK project сохраняется. UTF-8 строки нового слоя не означают,
что все plugin path call sites уже перенесены.

`scene_delta_tests` переведён в общий CMake target с Threads::Threads; добавлен
`platform_primitives_tests` для atomic/event/timeout/concurrent ownership.
Это подготовленные исходники: configure/build/executables не запускались.
Windows transport tests остаются Windows-only. Plugin/worker всё ещё имеют
прямые Win32 sites; перенос одного mailbox не делает их переносимыми целиком.

## Darwin OS foundation (B2.2, source only)

Новые headers core/platform/darwin/ipc.h и process.h не подключают SDK/STL.
Вызовы только с transport thread; не из Draw, Command или host shutdown callback.
Render loop/декодеры/MaterialDesc/GPU backend ими не дублируются.

| Компонент | Контракт |
|---|---|
| Namespace | Host создаёт короткий /tmp/cxl-<token>-XXXXXX, mode0700; worker открывает тот же каталог через O_NOFOLLOW и проверку UID/mode |
| Listener/Socket | Host слушает AF_UNIX до spawn; worker подключается. Обе стороны проверяют UID и ожидаемый PID через public peer APIs |
| Socket Transfer | Nonblocking partial I/O, EINTR/EAGAIN/EOF, deadline/cancel, SO_NOSIGPIPE только на своём socket, без изменения host signal handlers; terminal partial I/O закрывает канал, без повторного чтения с нулевого offset |
| Process | posix_spawn с абсолютными UTF-8 argv, без shell; resources cwd, отдельная process group, явные stdio, CLOEXEC_DEFAULT |
| Mapping | /cx-<session token>-<h/w><counter>, 30 ASCII bytes; O_EXCL0600, fstat UID/permission/exact size до mmap, reader PROT_READ |
| Freeze | mprotect переводит опубликованный producer view в read-only; WritableData после этого не выдаётся |
| Cleanup | Reservation marker создаётся ДО shm_open. После reap host удаляет только имена сессии; чужие entries не удаляются рекурсивно |

Mapping producer удерживает bytes/имя до ACK; reader закрывает view до отправки ACK.
Это контракт верхнего слоя, здесь FrameAck ещё не обрабатывается. Нулевые/слишком
большие mappings, другое namespace/name или несовпавший размер отклоняются.
Проверка fstat не является защитой от намеренного truncate уже открытого mapping:
доверенный producer не меняет размер до ACK; SIGBUS handler в Cinema не ставится.
Registry marker сохраняется при отказе shm_unlink; Close сообщает неуспех и
сохраняет namespace для диагностики/повторной очистки.

WorkerSession задаёт порядок socket close → child stop/reap → listener → namespace.
Startup/I/O/WaitExit ограничены deadline; Stop даёт время на EOF, затем TERM/KILL.
Финальный waitpid после KILL — OS reap на transport thread; его ограниченное
завершение и взаимодействие с host SIGCHLD/reaper НЕ подтверждены. ECHILD не
считается успешным exit code и не приводит к сигналу уже потерянному PID.
Нельзя объявлять bounded C4D shutdown или подключать это к UI до закрытия lifecycle
gate. Cached fault context и crash-time host exit тоже ещё не подключены.

tests/shared/darwin_transport_tests.cpp — подготовленный self-spawned OS fixture:
UTF-8 cwd, peer checks, mapped RGBA bytes/alpha0/0.5/1, закрытие reader до ACK,
неверный namespace/размер, cleanup unpublished/unacknowledged shm, cancel/timeout/EOF,
TERM-resistant child kill/reap и large partial I/O.
Это проверка transport bytes, не рендера/альфы Cinema. APPLE CMake target готов,
в fast CTest автоматически не включён: запускает дочерние процессы и требует
отдельного разрешения. Configure/build/test/host запусков не было.

Изменение cwd разрешается через public addchdir, а на старой системе — public
addchdir_np, с runtime lookup. Отсутствие обоих даёт LaunchFailed; private symbols
и изменение cwd host-процесса не используются, deployment target этим не повышается.

## Синхронизация исходников 2026-11-05

Актуальные изменения claud3 перенесены поверх macOS foundation. Chunked scene
load/FailureReason используют platform primitives; C qsort сохраняет порядок
UnitClass/id/kind/field для POD Sent без STL/SDK зависимости. Windows backend
согласует точный MaterialNodes level через NodesCapability/RequiredNodesLevel.
Darwin Run dispatch и worker loop этим не подключены. Source receipt — STATE;
build/tests/host/install не запускались, поддержка macOS не объявлена.
