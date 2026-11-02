# Разработка, сборки и локальные материалы

Все команды ниже — справочник. Они не являются разрешением на сборку/тест.
Каждый конкретный запуск отдельно разрешает пользователь; установка — тоже
по команде, после резервной копии и закрытия целевой Cinema.

## Текущее окружение Windows
- SDK 2026.3 + MSVC2022; CMake. Plugin собирается официальным SDK project.
- BUILD_ALL.bat / BUILD_PLUGIN.bat / BUILD_WORKER.bat вызывают
  tools/manual_build.ps1. Они используют существующие build/c4d2026 и
  build/cycles-optix, не запускают тесты/Cinema и не устанавливают пакет.
- CHECK_BUILD_SETUP.bat только проверяет пути. tools/check.ps1 и run_tests*
  могут запускать проверки/сборки: не использовать как read-only команду.
- manual_build.ps1 меняет source build_version.h на local-timestamp и сохраняет
  прежний header в логах. Не выдавать этот ID за .47 или исходный Git commit.
- tools/build_worker.ps1, в отличие от manual_build, копирует EXE в
  build/cycles-install. Его запуск включает изменение runtime и требует
  соответствующего поручения. Не подменять им «только собрать».
- Результат: build/manual/<run>/build-info.json, plugin/Cinecycles и worker;
  logs в build/logs/manual. Worker EXE не является полным Cycles runtime:
  библиотеки/ядра build/cycles-install должны оставаться доступными.
- Установка только плоская plugins/Cinecycles/Cinecycles.xdl64 + res + ini,
  worker в build/cycles-install. До замены — backup и сверка пары/ресурсов.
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

Будущая единая build/release/community схема — [план B1/B2](plans/platforms-community.md).
