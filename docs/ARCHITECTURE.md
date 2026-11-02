# Архитектура и границы

`C4D evaluated scene → plugin capture/reader → versioned IPC → Cycles worker →
shared memory frames → Preview / native Picture Viewer`.

| Модуль | Ответственность |
|---|---|
| plugin/source | SDK регистрация, NodeSpace/viewport, общий reader/converter, main-thread capture, Preview/Feedback, VideoPost/NET |
| core | SDK-независимые клиент, mailbox/ACK, render capabilities и lifecycle; Windows transport пока платформенный |
| shared | Явные LE wire-форматы, версии/лимиты/capabilities; plugin-facing заголовки без STL/SDK |
| worker | Native scene/shader dispatch, Cycles Session, device/render/output, diagnostics и state validation |
| third_party | Закреплённые исходники; Cycles kernel/SVM не меняются |

Live и Final используют общие компоненты IncrementalScene; Final читает render
document Cinema, а не подставляет editor document. Draw читает только разрешённые
матрицы/owned snapshots; графы/массивы захватываются вне Draw. Worker не обращается
к C4D. Ожидания main-thread requests ограничены и отменяемы.

Scene epoch/base/revision/ACK предотвращают смешивание старого состояния. Изменение
материала/камеры не должно пересылать неизменённую geometry. Последний готовый shader
сохраняется при загрузке ресурса. Ошибки памяти/протокола не маскируются fallback.

Protocol envelope v1, MaterialDesc v6 (чтение v5), Settings v1, ParticleSetDesc v1.
Согласуются capabilities и фактические независимые build IDs; совпадения номера
версии недостаточно. Details: shared headers и [SDK/wire](reference/sdk-notes.md).

Cycles ShaderGraph/SVM, BSDF, ImageManager/OIIO, MikkTSpace, PointCloud, Session,
denoiser используются готовыми. Оригинальный код проекта связывает их с SDK/IPC.
Цветовые/data images различаются; display transform ровно один раз.

Архитектурные решения — [ADR](adr/README.md). Их старые схемы — исторический
контекст; актуальные размеры/версии определяются shared/ и текущим reference.
Hydra H0 дал no-go для текущей миграции: второй scene translator не оправдан;
решения Hydra можно заимствовать точечно. Ни Metal, ни macOS IPC ещё не портированы.
