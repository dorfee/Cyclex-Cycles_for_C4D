# Cyclex (репозиторий Cinecycles)

Плагин Cycles для Cinema 4D. Целевые версии: C4D 2026.3/2027, Windows x64,
CPU/OptiX. SDK-база 2026.3. Лицензия собственного кода GPL-3.0-or-later.

Установлена .47 с исправлениями частиц; в исходниках подготовлены native image
drop, категория и видимые имена Cyclex / Cycles (Blender). Они ещё не собраны.
Материалы не diffuse-only: есть собственные графы, native/RS reader и конвертер.
При этом новые маршруты Picture Viewer/Team Render и ряд функций ещё требуют
приёмки; сборка не равна подтверждённой поддержке.

- [Документация: начать здесь](docs/README.md)
- [Сделано и установленная версия](docs/STATE.md)
- [Что исправить, проверить и разработать](docs/TODO.md)
- [Архитектура](docs/ARCHITECTURE.md) · [Сборка и разработка](docs/DEVELOPMENT.md)
- [Правила агента](AGENTS.md) · [Лицензии и заимствования](licenses/PROVENANCE.md)

Рабочие папки: plugin, worker, core, shared, tools, tests. Cycles закреплён
в third_party; внешние SDK/референсы не включены в поставку. local/ и build/
не предназначены для Git. Никаких автоматических сборок/тестов по факту открытия.
