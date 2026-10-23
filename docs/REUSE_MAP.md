# Карта повторного использования

Перенесены Cycles через Git-подмодуль, неизменённый single-header `cgltf`, блоки настроек VideoPost LuxC4D и компонент пиксельного буфера CCSycles. Точные источники и адаптации — `licenses/PROVENANCE.md`.

## LuxC4D (`7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164`, GPL-3.0-or-later)

- `src/luxc4dinit.cpp`: точки запуска/завершения и схема регистрации; адаптировать к SDK 2026.3, не брать старые ID.
- `src/luxc4dexporter.cpp` и `src/luxc4dexporter.h`: обход документа и сущностей сцены. Главный кандидат для адаптации в `core/` и плагинный сборщик снимка.
- `src/luxc4dsettings.cpp`: перенесены Init/GetDDescription; из `res/description/vpluxc4dsettings.res` — структура sampling-группы. Адаптировано к SDK 2026.3; параметры Lux заменены на сохраняемые настройки Cycles, без обещания действующего рендера.
- `src/luxc4dmaterial.cpp` / `.h`: сопоставление C4D-материалов. Lux-специфичный экспортёр и узлы напрямую не переносить.
- `src/luxapiwriter.*`, `src/luxapi*`, текстурные и параметрические структуры: зависят от LuxRender; разбирать только отдельные алгоритмы, если их можно отделить от формата Lux.

## Cycles (`cycles-C4D`, `a456b761034dda42c32eef9f4aae0fa5a5c9f604`, Apache-2.0)

- Использовать официальный исходный код и его CMake/встроенные лицензии как основу worker.
- Проверить официальные интерфейсы session, scene и output driver на конкретном SHA; не переносить код Hydra/Rhino как обязательный слой.
- Для первичной CPU-сборки сначала оставить GPU/OptiX выключенным; позднее добавить только подтверждённые зависимости.

## Cinema 4D API examples (`55bd2ff16df7e4ade24c5aed9aba8433dbfb5432`, Apache-2.0)

- Источники для API-паттернов VideoPost, PluginStart и UI.
- Локальный примерный проект использует `projectdefinition.txt`; собирать его как SDK 2026+ проект нельзя. Сверять символы с CMake SDK, а не копировать систему сборки.

## cgltf (`85cd62382dfea638278962690cf515023f33ed00`, MIT)

- На этапе GLB можно вендорить `cgltf.h` и, если нужен экспорт, `cgltf_write.h`; рядом сохранить исходный MIT `LICENSE` и уведомление о версии.

## CCSycles (вложенный `cycles`, `492e2814a96ff7fbf35db3261c71321fd4926a09`, Apache-2.0)

- `src/ccycles/ccsession.cpp`, `internal_types.h`: перенесена независимая часть CCyclesPassOutput/CCyclesOutputDriver — mutex, float-буфер и копирование тайлов по строкам. `worker/pass_buffer.*` собирается и проверяется отдельно от SDK/Cycles. Добавлены проверки границ/переполнения, RAII и Snapshot.
- Сеанс, OutputDriver API и получение пикселей из настоящего Cycles ещё не подключены. Этот репозиторий интегрирует Cycles с Rhino/.NET; Cinema 4D SDK слой берётся из LuxC4D и официальных Maxon headers.

## Принцип адаптации

Повторно использовать алгоритмы, проверенные схемы и минимальные блоки. Не копировать весь плагин LuxC4D или C4D reference repo: это принесёт устаревшие вызовы, Lux-specific API и ненужные зависимости. Каждую перенесённую часть сопровождать тестом или конкретной записью ручной проверки.


# Источники для следующих этапов Cinecycles

## renderEngine — использовать на этапе материалов и текстур

Прямое поручение пользователя: когда начнём материалы, вернуться к https://github.com/DunHouGo/renderEngine . Проверенная ревизия: `64e28354ab6324d4832317968c2a4484dc49e800`.

- `utils/node_helper.py`: обход GraphNode, порты, связи, операции с графом; `EasyTransaction` как пример транзакций.
- `utils/texture_helper.py`: GetAllAssetsNew, Asset Browser, разрешение asset URL, поиск ресурсов. При экспорте не менять пути пользовательского документа ради удобства worker.
- `utils/_description_helper.py`: промежуточное описание узлов и соединений.
- `Octane/scene.py`: назначение renderer-specific тегов штатным объектам и Undo; наши собственные ID и правила назначения сохраняются.
- Корневой `__init__.py` заявляет MIT и автора DunHou; перед переносом конкретного блока сохранить уведомления и проверить его собственное происхождение. Готового IPR/Cycles-ядра здесь нет. Проверять функции отдельно: GetShaderValue на просмотренной ревизии не возвращает результат GetPortData. Совместимость C4D2026/2027 не считать доказанной.

## PrevizRender — источник идей для Preview и диагностики

https://github.com/hayhamLT/PrevizRender , просмотренная ревизия `8774fd38218861addac52fef6d293c40e590dd2f`.

- `app_qt.py`: `_request_auto_preview`, `_preview_signature`, `_fire_auto_preview`, `_render_preview_frame`. Задержка 700 мс, проверка значимых для изображения настроек, объединение повторных запросов. Полезно для уменьшения лишних перезапусков; точную задержку Cinecycles выбирать по измерениям, а не переносить число вслепую. Наш текущий контроллер уже имеет debounce150мс и один флаг restart; само объединение не является отсутствующей целиком функцией.
- `panels.py`: отдельный render scale Full/1⁄2/1⁄4/1⁄8, Fit/100% и pan. Различать уменьшение вычисляемого кадра и увеличение уже готовой картинки.
- `workers.py`: RenderProgress ограничивает поток строк лога (default1с), подавляет неизменившийся процент; CancellableWorker и PreviewFrameThread отделяют вычисление от Qt UI. В Cinecycles сохранять Maxon ThreadRef/GeDialog, существующий IPC и JobObject вместо внедрения Qt или stdout-парсера для уже структурированных samples.
- `core/metrics.py`: чистые функции средней/медианы/p95, FrameTimer и прогноз времени. Полезный образец для отдельных замеров клонирования, экспорта, запуска, первого кадра, конвертации/публикации и задержки Stop. Их адаптация к C++ сама по себе не ускоряет рендер.
- `core/utils.py` и `tests/test_process.py`: отмена, hard/idle timeout и проверка завершения дочернего процесса. Сравнить с имеющимися deadline/отменой/JobObject; не ослаблять существующее завершение всего собственного дерева процессов.
- `c4d_worker.py`: показывает LUT для упрощённого tone mapping; не подменять им готовое управление цветом Maxon/OCIO. Его C4D-путь использует c4dpy/RenderDocument/Redshift, а наш Preview должен обращаться к native Cycles worker.

Это отдельное Python/PySide-приложение с предварительным рендером кадра в PNG, не готовый встраиваемый progressive Cycles IPR. Собственные файлы проекта не скопированы и не установлены.

Условия: GitHub распознаёт `THIRD_PARTY_LICENSES.md` как Other/NOASSERTION. Это перечень лицензий зависимостей; в нём отдельно указано, что собственный код приложения принадлежит Toy Robot Media и не становится GPL из-за FFmpeg. Явного разрешения свободно копировать собственный код в просмотренной ревизии не найдено. Пока использовать архитектурные идеи и публичные API; прямое включение их кода отложить до выяснения разрешения. MIT/LGPL/GPL зависимостей не распространять автоматически на всё приложение.

Приоритет дальнейшей работы с отзывчивостью: сначала измерить текущие блокировки UI и полный restart, затем выбирать подходящий готовый блок. Эти проекты не доказывают устранение тормозов и совместимость с C4D2027.

## Material references reviewed for the next stage — 2026-10-23

- c4d_shader_introspect, d589458112282ec1565a222e58097948949331c4 (MIT):
  https://github.com/475519905/c4d_shader_introspect . Use verified RS StandardMaterial
  IDs/ports and runtime introspection as references. Dispatch on node space before
  treating Mmaterial as legacy Standard. Do not copy semantic tables blindly:
  native parameter1135 is diffuse-channel roughness, not reflection roughness.
- ShaderBridge-MAYA-TO-C4D, 2691e4a4440d4335cf44bb7077a329cd38470c74 (MIT):
  https://github.com/zhaozun123/ShaderBridge-MAYA-TO-C4D . Useful RS port constants
  and separation of material data from graph building; it converts RS-to-RS,
  not RS-to-Cycles. OpenPBR mapping is not established by the inspected modules.
- CyclesForMaya, b6b86fb605d941185420203b570faf934cb595f1 (MIT):
  https://github.com/rjmercier1/CyclesForMaya . Older DCC integration reference,
  README requires a 2018 Cycles patch. Do not replace our pinned modern core.
- MayaToCycles, 841c0a946f21a1b8c3614f44becbcb53c4864291:
  https://github.com/ShaderManager/MayaToCycles . Inspected render_cmd.cpp assigns
  default_surface; no ready modern material translator found there. Bridge license
  not established in the inspected root, so no code copied.

Next shader slice: shared PBR descriptor -> ready Cycles PrincipledBsdfNode,
bounded modern Redshift StandardMaterial constants first; existing native uniform
color/emission retained. UV/image textures next; OpenPBR and other node spaces
need separate readers. These new references have not been vendored or copied.

## Own material foundation supersedes RS-first authoring — 2026-10-23

Use official Maxon example.nodes, SHA55bd2ff16df7e4ade24c5aed9aba8433dbfb5432,
Apache-2.0, for native Node Space/descriptions/creation/viewport/swatch lifetime.
Use existing Cycles PrincipledBsdfNode for shading, not a new BSDF. No RS runtime
or assets required by our own space. Previously reviewed renderEngine/introspection/
ShaderBridge references remain useful for future optional converters and textures.
Do not vendor legacy patched renderer cores merely to reuse their DCC wrappers.
