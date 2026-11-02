# Упорядочение документации и материалов — 2026-11-02

## Что изменено
- Единые root AGENTS и docs/README/STATE/TODO; старые инструкции, экспорт чата,
  повторные plans/checkpoints и противоречивые build narratives убраны.
- Детали распределены по plans, issues, reference, releases, adr и evidence.
- Лицензионное происхождение сохранено; его ссылки обновлены. Продуктовый код,
  идентификаторы, installed runtime и пользовательские иконки не изменялись.
- Новая очередь сохраняет открытые P0, viewport/color/UV, свет, PV/NET, частицы,
  authoring, платформы/community. Готовое не смешано с неподтверждённой приёмкой.

## Копии важных материалов EXE
Скопировано и сверено по SHA-256: 19 папок, 1003 файлов.
Сцены/tex/ren — local/scenes; выбранные инженерные материалы — local/legacy-work;
ранний план — local/legacy-plan-review. local игнорируется Git.
Из EXE ничего не удалено/не перемещено: автоматическая проверка отклонила широкий
перенос, поэтому выполнена более узкая копия. Посторонние проекты оставлены.
Legacy scripts имеют historical absolute paths; не запускать их повторно как
актуальные инструменты. Current build tools остаются tools/.

## Восстановление и проверка
Перед удалением создана резервная копия:
`build/backups/20261102-125756-documentation-cleanup` — docs/.agents/plans/README/BUILD_INSTRUCTIONS/.gitignore/
PROVENANCE, manifest.json и migration.json. Манифест миграции содержит каждый
source/destination/size/hash, originals сохранены. Git history тоже остаётся.
Таблица удалённых документов и замен находится рядом в documentation-map.json.
Откат runtime .46.1/.47 не изменён; [текущая поставка](releases/current.md).
В этом поручении не выполнялись сборки, тесты, host/MCP/render или установка.
