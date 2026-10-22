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
