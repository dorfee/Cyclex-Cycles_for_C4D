# Cyclex (Cycles renderer port for cinema 4d)

Плагин Cycles для Cinema4D, целевые C4D2026.3/2027 Windows x64 и CPU/OptiX,
SDK-база2026.3. Собственный код GPL-3.0-or-later, готовое закреплённое ядро Cycles.

- [Документация: где что хранится](docs/README.md)
- [Текущая реализация/поставка/наблюдения](docs/STATE.md)
- [Единая очередь и приёмка](docs/TODO.md) · [Направления и этапы](docs/ROADMAP.md)
- [Архитектура](docs/ARCHITECTURE.md) · [Разработка](docs/DEVELOPMENT.md)
- [Правила агента](AGENTS.md) · [Происхождение/лицензии](licenses/PROVENANCE.md)

Исходники: plugin, worker, core, shared; инструменты: tools/tests. third_party
содержит закреплённые зависимости. local/build не для Git. Поставка и состояние
не дублируются здесь. Открытие проекта не запускает автоматические сборки/тесты.
