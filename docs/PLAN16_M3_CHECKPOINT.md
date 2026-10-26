# PLAN-16 M3 — Object Tag: исходники подготовлены

Дата: 2026-10-25. Исходный Build ID: `2026.10.25.21-object-m3`.
Главный план: `E:\VIBECODE\plans\PLAN-16-materials-tags.md`.

Сборки и тесты не запускались; M1/M2a/M3 не установлены. На диске установлена r7
`2026.10.25.18-selection-r7`. Её креш 22:39 сохранён в `docs/CRASH_LOG.md` и
`docs/crashes/2026-10-25_2239-r7/README.md`; этот этап не является исправлением креша.
Перед каждой конкретной сборкой и запуском тестов нужно отдельное разрешение.
Пиксели проверяет пользователь, автоматических визуальных проверок не выполнять.

## Поведение в подготовленном коде

- Шесть штатных групп C4D Description: Visibility, Matte, Geometry, Object ID,
  Motion Blur, Exclusion. У групп есть Override; Motion Blur пока [X], disabled.
- Активные поля: Camera/Diffuse/Glossy/Transmission/Volume/Shadow rays, Holdout,
  Pass Index, Shadow Terminator Geometry/Shading Offset, Exclude.
  Поля группы доступны только при включённых Enable и Override этой группы.
- Одна группа берётся целиком у ближайшего включённого тега с её Override.
  Тег без Override или с выключенным Enable не блокирует поиск предка.
  Дочерний Visibility Override может вернуть Camera=true под родительским
  Camera=false. Дочерний Exclusion Override=false может снять родительский Exclude.
  Нативные render dots и Layer render остаются отдельными C4D-гейтами.
- Источник и generated cache разрешаются через GetUp/GetCacheParent; корневое
  состояние передаётся как fallback при обходе кэша. Смешивания флагов через OR нет.
- Инициализация новых тегов: все Override выключены, все rays=true, Holdout=false,
  Pass Index=0, geometry offset=0.1, shading offset=0 — defaults закреплённого Cycles.
- В UI сохранены старые ID Enable=2000, Exclude=2001. `CC_OBJECT_TAG_VERSION=2002`,
  текущая версия=2. Для активных свойств новые ID, прежние CC_FUTURE_* не читаются.
- Миграция после MSG_MULTI_DOCUMENTIMPORTED/MSG_MENUPREPARE на главном потоке
  сохраняет Enable/Exclude. Legacy Exclude=true включает Override Exclusion;
  legacy false не сбрасывает родительский Exclude. Остальные новые Override=false.
  ReadObjectOverride умеет legacy без мутации тега в экспортере. Нет custom
  HyperFile payload, параметрами контейнера управляет штатная сериализация C4D.

## Транспорт и worker

Capability `kFeatureObjectProperties = 1 << 15` (32768). Новый incremental клиент
требует её до начала рендера. Новый worker принимает старый клиент без этих полей
и использует прежние Cycles defaults. Неподтверждённые новые поля отклоняются.

| Object field | Абсолютное значение, little endian |
| --- | --- |
| 0 | Прежний presence u32 |
| 1 | Прежняя transform matrix 48 bytes |
| 2 | Прежний native visibility / effective Exclusion gate u32 bool |
| 3 | ray categories u32, биты Camera=1, Diffuse=2, Glossy=4, Transmission=8, Volume=16, Shadow=32 |
| 4 | Holdout u32 bool |
| 5 | Pass Index u32, 0–32767 |
| 6 | Shadow Terminator Geometry Offset Float32, 0–1 |
| 7 | Shadow Terminator Shading Offset Float32, 0–1 |

Начальный набор 3–7 полный, дальше — независимые дельты по реальным изменениям.
Старая модель без всего набора допустима. Unknown bits, NaN и выход за границы
отклоняются. Existing epoch/base/ACK/mailbox не заменяются.

Worker переводит portable rays в реальные PATH_RAY_VISIBILITY_* из закреплённого
Cycles (Shadow управляет обоими shadow bits, служебный Raycast сохраняется).
Используются готовые set_visibility, set_use_holdout, set_pass_id,
set_shadow_terminator_* и Object::tag_update. Mesh::tag_update из ветки свойств
не вызывается. Native validation сравнивает реальные свойства Cycles Object.
Trace `object_properties_changed`: число затронутых Objects за ревизию в колонке
`samples` (здесь счётчик, не render samples). При правке камеры ожидается 0.

Tag dirty для Cinecycles Object/Compositing исключён из geometry/shading stamp.
Сами свойства опрашиваются штатным существующим CheckRoot/SurfaceNode. Native DATA
и замена generated cache могут всё ещё создать кандидата Geometry; неизменный blob
mailbox не передаёт, но отсутствие CPU-работы на любых генераторах не доказано.

## Compositing Tag

Он не управляет Cycles и не конвертируется. На исходных объектах сравниваются
основные flags ray/shadow/matte/background, AA Override и enable Object Buffers
с новым нативным Tcompositing. Стандартный пустой тег предупреждения не даёт.
Для нестандартного — одно сообщение за тег/сеанс IPR; BaseLink сохраняет личность
тега без удержания сырого указателя на удалённый объект. Default tag принадлежит
IncrementalScene и освобождается вместе с ней.

Это ограниченный детектор: numeric GI/AA параметры, in/exclusion lists и внутренние
настройки C4D пока не сравниваются. Произвольные Compositing values в IPC не попадают.

## Что остаётся [X] и границы

- Shadow Catcher: native setter существует, но правильная интеграция Film и passes
  ещё не подключена. Старый disabled ID остаётся заглушкой, в worker не передаётся.
- Caustics Cast/Receive: нужны настройки интегратора. Motion Blur: нужны временные
  transform/deformation samples. Light/shadow linking и displacement остаются [X].
- Pass Index сохранён в Cycles Object, Object Index AOV пока не выводится.
- Holdout передан как готовый флаг Cycles, отдельного Redshift Matte shader нет.
  RGBA/Film и видимый результат нужно проверить пользователю после разрешённой сборки.
- Расширенные свойства относятся к Live IPR. Legacy offline snapshot не имеет
  per-object records: при нестандартных значениях на экспортируемом polygon mesh
  выдаётся явная ошибка вместо тихого игнорирования. Exclusion продолжает работать.
- Несколько одинаковых Cinecycles Object Tag на одном объекте: как раньше,
  используется первый GetTag. Не заявлять поддержку их стекового смешивания.
- Реальная сериализация старых сцен, Undo/Redo, clone и cache inheritance в Cinema
  не проверялись. Отсутствие миграции на фоновой загрузке компенсируется read-only
  legacy view, но отображение/сохранение версии 2 требует host-проверки.

## Проверки и продолжение

Прочитаны реальные заголовки SDK 2026.3 и локальные Blender/Cycles API, просмотрен
diff. Подготовлены исходники ObjectContract в существующем scene_delta_tests.cpp:
nearest groups, disabled/no-override, legacy Enable/Exclude combinations, single
ray delta без mesh copy, repeated values, negotiation, malformed values/partial block.
Их компиляция и выполнение не производились. Это не BUILD/TEST/HOST PASS.

После отдельного разрешения: сборка одной версии plugin+worker и согласованный
запуск unit; затем пользовательские сцены 1–2 (parent/child overrides) и открытие
старой r7-сцены. Проверить native validation и trace без mesh upload.
Следующий отдельный исходный этап — M4a: Material Tag/Selection → UVW binding,
далее M5/M6; оставшиеся [X] включать только с их backend/Film/data.

Предыдущие исходники и SHA256:
`E:\Documents\ChatGPT\EXE\work\plan16-m3-object\original` и `original-hashes.json`.
Подготовленные — в соседней `prepared`. Установленные DLL/worker не менялись,
файлы официальной Cinema/SDK/upstream не редактировались.
