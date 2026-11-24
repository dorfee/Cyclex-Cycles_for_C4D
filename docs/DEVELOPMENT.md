# Разработка, сборки и локальные материалы

Все команды ниже — справочник. Они не являются разрешением на сборку/тест.
Каждый конкретный запуск отдельно разрешает пользователь; установка — тоже
по команде, после резервной копии и закрытия целевой Cinema.

## Текущее окружение Windows
- SDK 2026.3 + MSVC2022; CMake. Plugin собирается официальным SDK project.
- BUILD_ALL.bat / BUILD_PLUGIN.bat / BUILD_WORKER.bat вызывают
  tools/manual_build.ps1. Они используют существующие build/c4d2026 и
  build/cycles-optix, не запускают тесты/Cinema и не устанавливают пакет.
- CHECK_BUILD_SETUP.bat проверяет пути/конфигурации и pin выбранного Cycles core. tools/check.ps1 и run_tests*
  могут запускать проверки/сборки: не использовать как read-only команду.
- Подготовленный manual_build.ps1 меняет plugin build_version.h на local-timestamp,
  а для Worker/All — CINECYCLES_WORKER_BUILD_ID на local-worker-timestamp.
  Прежние headers сохраняются в логах; параллельная правка header после preflight
  приводит к отказу, не перезаписи. Эти IDs не являются .47 или Git commit.
  Release All20261103-151921-182 выполнен успешно. В PowerShell5 исправлен
  File.Replace: непустой unique backup path вместо $null; side files очищаются
  после публикации. Это не приёмка всех packaging/error-path сценариев.
- tools/build_worker.ps1, в отличие от manual_build, копирует EXE в
  build/cycles-install. Его запуск включает изменение runtime и требует
  соответствующего поручения. Не подменять им «только собрать».
- Результат: build/manual/<run>/build-info.json и одна папка плагина
  `Cyclex-<yyyy.MM.dd-HHmm>` (Cyclex.xdl64, res, VERSION.txt, worker); logs в build/logs/manual.
  При All папка самодостаточна: worker/ = runtime из build/cycles-install (без старых
  cinecycles_worker*.exe и .pdb) + новый cyclex_worker.exe + openvdb.dll. Её копируют в любую
  папку плагинов Cinema (Program Files, AppData, custom) или передают. Plugin-only сборка даёт
  папку без worker/ (копировать поверх установленного Cyclex); Worker-only — build/manual/<run>/worker.
- Плагин ищет воркер только в своей папке: CYCLEX_WORKER_DIR (разработка) → `<плагин>/worker` →
  папка плагина. cinecycles.ini и поле «Worker folder» в IPR удалены (2026-11-19).
- Source-only доработка B1: до компиляции source.zip + source-manifest.json
  фиксируют собственные plugin/source/res/project, core/shared/worker/tools/licenses
  и корневые build files. Сохраняются новые untracked source files; .git/local,
  сцены, prefs, SDK/dependency sources и runtime в архив не попадают. Собственный
  CMakeUserPaths.txt включён: пакет локальный, перед публикацией убрать личные пути.
  Reparse points внутри source scope отклоняются.
- Receipt содержит HEAD как контекст, SHA архива/manifest/outputs, CMake/MSBuild
  и конфигураций. После сборки повторно проверяются observed inputs, их состав,
  HEAD/configs и pinned Cycles tracked core (submodules исключены из этого check).
  Найденная правка/добавление/удаление, неверный SHA или build error оставляют
  complete=false; ранее опубликованный latest.json заменяется атомарно только
  при успехе. CheckOnly не создаёт архив и не меняет build IDs.
- Это существующий configured build с наблюдением до/после, не isolated checkout:
  временная правка с возвратом между сверками может остаться незамеченной;
  внешние headers/submodules/libraries не заморожены. symbols_collected=false,
  matching PDB ещё нужно собирать отдельно. Полный runtime, installer/rollback,
  clean-checkout configure и packaging-приёмка остаются частью B1.
  Release All прошёл; CheckOnly отдельно и error-path acceptance не выполнялись.
- Установка только плоская plugins/Cyclex/Cyclex.xdl64 + res + ini,
  worker в build/cycles-install. До замены — backup и сверка пары/ресурсов.
  Старый plugins/Cinecycles удаляется из каталога загрузки после успешной замены;
  INI и внутренние org.cinecycles.*, asset/port/plugin IDs сохраняются.
  Текущая проверенная процедура сохранена локально в local/legacy-work/build47-particles;
  scripts там исторические, с фиксированными путями/ID. Не запускать их как installer
  новой версии; переиспользуемая процедура ещё задача B1.

## Важное уже внутри репозитория
| Папка | Назначение |
|---|---|
| local/scenes | Личные C4D-сцены и соседние tex/ren; относительная структура сохранена |
| local/legacy-work | Проверенные копии выбранных EXE-материалов: .47 release receipts, Cyclex baseline, P0 dumps/scripts, scene audits |
| local/legacy-plan-review | Старые варианты общего плана, только для восстановления контекста |
| build/backups | Рабочие runtime-откаты и backup документации |
| docs/evidence | Небольшие неизменённые доказательства/manifest из репозитория |

local/ игнорируется Git. Сторонние сцены/текстуры/дампы не публиковать без
отдельного решения и проверки прав. Оригиналы EXE сохранены; новые рабочие данные
размещать здесь. Сводка и полный hash manifest — [миграция](MIGRATION.md).
Legacy patch scripts не являются исходниками продукта и не применяются повторно.
Скрипты MCP могут менять контекст, вызывать StopAllThreads или запускать host:
наличие inspect/read в имени не делает их безопасными для автоматического запуска.

## Приёмка и поставка
Сценарии tests/manual сохранены; старые headless prototype fixtures не доказывают
работу современного Final/CLI. Тип результата фиксировать: source / compile /
install hashes / host scenario + версия. Для рендера показывать картинки пользователю.
PDB и matching build IDs сохранять для разбора. Проваленный запуск не стирать.

Будущий объём build/release/community — [ROADMAP](ROADMAP.md#поставка-и-платформы);
конкретные задачи/приёмка B1–B3 — [TODO](TODO.md).
