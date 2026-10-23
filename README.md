# Cinecycles

Свободный плагин Cycles для Cinema 4D. План: Cinema 4D 2026.3 и 2027.0, Windows x64, CPU и NVIDIA OptiX.

Собраны native Cycles worker и собственная панель C4D. Пользователь подтвердил кадр в C4D2027; остановка установленной progressive-версии проверена в UI. Новая кандидатная сборка добавляет верхнее меню Cinecycles, теги Camera/Light/Object, несколько Omni и Live IPR с повторным экспортом после изменений. Она ещё не установлена и не проверена в host. Самостоятельные проверки: unit3, native16, IPC23, progressive5, настройки/изображения14 PASS. Подробности: [меню, теги и проверка](docs/MENU_TAGS_PLAN.md), [архитектура](docs/adr/0006-native-tags-live-ipr.md), [статус](docs/STATE.md). Материалы пока diffuse-only, поддерживаемый свет — Omni. Совместимость C4D2026/2027 требует отдельных host-проверок.

- [Полная инструкция агента](.agents/AGENTS.full.md)
- [Полный план](.agents/Cinecycles.full.md)
- [Состояние работ](docs/STATE.md)
- [План возможностей Cycles](docs/CYCLES_ROADMAP.md)
- [Переиспользование исходников](docs/REUSE_MAP.md)
- [Зависимости и ревизии источников](docs/DEPENDENCIES.md)
- [Происхождение заимствований](licenses/PROVENANCE.md)

Лицензия проекта: GPL-3.0-or-later. Для каждого включённого файла учитывается его исходная лицензия и авторство.