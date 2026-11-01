# Viewport V0 — подготовлена диагностика, 2026-10-31

## Первый runtime-результат

2026-10-31 выполнен один отдельно разрешённый пассивный захват на Untitled 2.
Все callback-счётчики 0; 12 материалов без CC-графа, registry обоих exchange есть.
Нет B/C-контроля, active Node Space в begin — RS. Это частичный V0, не viewport PASS
и не доказательство необходимости bridge. [Полный отчёт/TODO](VIEWPORT_V0_RUNTIME_2026_10_31.md).

**Исходники:** plugin `2026.10.31.43-viewport-v0`. Сохраняет .43 transform guard.
**Выполнение:** 2026-10-31 по отдельной команде DLL собрана и установлена,
Release exit0 (4 попытки, исправлены типы SDK);21 runtime-файл сверён, заменена1 DLL.
Worker/ресурсы/ini прежние, .42 сохранена для отката. Тесты/Cinema/worker/IPR/V0,
foreign exchange, preview jobs не запускались, документы не менялись.
[Отчёт](BUILD_2026_10_31_43.md). Сборка не означает устранения черноты.
V1 и V2 остаются за runtime-gate V0, bridge-команд/нового node asset пока нет.

## Что известно

Read-only MCP предыдущего этапа: session421ab821e54b, Untitled4(renderer1987654322)
и Untitled3(RS1036219), по12 Hydrangea материалов, CC HasSpace=false и
GetGraph→Invalid Space, RS/Standard graphs/end paths доступны, viewport textures=1.
Фактический цвет fallback и этап отказа C4D ещё не доказаны.

Публичный SDK2026.3 node_spaces.h:33–41 описывает неоднозначность renderer binding;
GetNodeSpaceData:352–356 возвращает registration dictionary. Каналы viewport
определены в datadescription_node_bundles.h (не только BASE_COLOR): ALPHA,
SPECULAR_ROUGHNESS, BASE/SPECULAR_NORMAL с OpenGL tangent frame. Не обещаем
поддержку всего RS BRDF, texture-driven metalness или named-UV через bundle.

## Что добавлено

- Необязательная команда Viewport Diagnostics V0, ID1987654355, таймер1987654356.
  В основном Cinecycles и Material Manager/Create/Cinecycles; отказ регистрации
  диагностики не отменяет регистрацию renderer или существующих assets.
- Явная команда читает активный документ: build ID, renderer/active-space,
  фактический MATERIALEXCHANGECLASS ID, bundles/renderers/end-assets каждого
  обнаруженного пространства; HasSpace/GetGraph/end/solo/modification stamp.
  Приоритет выбранной карточке, максимум64 подробных материалов и8 пространств
  на карточку, общий inventory count и факт обрезки указаны. Classic без graph-query.
- Пассивная запись60с: initialize/query/returned params/default reason/configure,
  provider initialize, silent fallback bounds, decode/error, compute/output/cancel.
  До8 записей на stage, счётчики всех прошедших через hook вызовов. Собственные
  instance IDs связывают exchange и provider; параметры помечены constant/textured
  и timestamp, выдача содержит число pending/emitted images. Инструментация
  нашего класса не перехватывает методы RS.
- Только строки/числа/копии parameter values идут через новый FeedbackDeferred
  в существующий bounded Feedback pump/Temp JSONL. Публикация UI/file на главном
  non-Draw контексте. Owner разрешается только при безопасном Initialize, сохраняются
  строки, не document pointer. Неизвестный owner не подменяется активным документом.
- Никаких exporter/foreign Initialize/baking/Update/EventAdd/RenderDocument,
  CreateDefaultGraph/graph transactions, авто-конвертации/Undo/bridge creation.
  Capture не требует IPR; завершение по60с/повторной команде/shutdown с итогом.
- Все прежние rendering decisions/fallback behavior сохранены; ошибки только
  наблюдаются. V0 НЕ реализует удержание последнего готового результата V2.

## Как интерпретировать будущий журнал

`HasSpace=false` + GetGraph error доказывает отсутствие графа, не цвет default.
`exchange.query` с `exchange.defaults` показывает штатный default-путь нашего
exchange. `failure` указывает actual SDK error и stage. `provider.fallback`
показывает bounded/invalid program/image-unavailable; `provider.decode` и
`provider.output` отделяют чтение файла от выдачи samples, но не доказывают
появление pixels во вьюпорте. Нулевые счётчики = не наблюдалось в окне;
готовый host cache может не вызвать exchange. Capture номера отдельны от IPR epoch.

## Gates и проверка

Разрешены и выполнены только source reading/diff/публикация исходников и docs.
Компиляция DLL теперь подтверждена отдельной сборкой .43 (отчёт выше).
Host-наблюдение, ABI-загрузка и lifecycle ещё не проверены; это отдельные запуски.

1. Сборка/установка .43 V0 завершены, .42 сохранена для отката.
2. Отдельный V0 запуск: обе Hydrangea копии и существующий B/C, не создавать
   тестовые материалы в рабочем документе. Если нет B/C, использовать тестовую
   копию и явно разрешённое создание. Не угадывать результаты после0 callbacks.
3. V0 runtime report → подготовка/разрешённый запуск V1 delegation на копии.
4. Только доказанный V1 outcome выбирает native path / conditional V2 / marked
   reader approximation; запрещены foreign registration edits/private APIs.

Полный контракт/нагрузка/bridge cleanup: основной PLAN-16, раздел2026-10-31.
Ручной протокол: tests/manual/viewport-v0.md. V1 performance gate требует отдельного
benchmark без включённой V0 трассировки.
