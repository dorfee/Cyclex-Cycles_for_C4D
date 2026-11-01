# .45 — Material Converter: modeless panel и три Result

## Обновление выпуска

2026-10-31: по отдельной команде пользователя .45 **собрана и установлена** вместе
с изменённым worker. [Отчёт/откат](BUILD_2026_10_31_45.md). Ниже сохранён исторический
checkpoint подготовки; runtime-тесты пока не выполнялись, причина CUDA открыта.


Подготовлено в той же .45 `2026.10.31.45-device-diagnostics`, поверх P0 CUDA.
**Не собрана/не установлена; runtime не проверен.** Установленная .44 не менялась.

## Панель

- Постоянный `GeDialog` принадлежит CommandData, `DLG_TYPE::ASYNC` вместо MODAL;
  штатное floating/docking, RestoreLayout с прежним ID команды. Верхнее меню
  Cinecycles и Material Manager по-прежнему вызывают одну команду/панель.
- Target (Cycles C / Cycles B), Materials (Selected / All) и Result — открытые
  вертикальные AddRadioGroup/AddChild. Точные Result в заданном порядке:
  `«Cyclex» graph inside source`, `«Cyclex» copies only, no reassign`,
  `«Cyclex» copies + reassign Material Tags`. По умолчанию сохранён Copies + reassign.
- На каждом Analyze/Convert берётся активный документ и актуальное выделение.
  Документ/материалы не удерживаются между событиями панели; текущий документ
  подписан. После закрытия последнего документа Analyze/Convert выключены.
- Нет модальной блокировки Cinema на всё время существования панели. Сама
  конвертация остаётся синхронной main/no-draw SDK операцией; перенос чтения графов
  в background не добавлен. Busy guard и finally исключают повторный вход.

## Семантика Result

| Результат | Карточки | Material Tags |
| --- | --- | --- |
| Graph inside source | Cycles B/C в прежней карточке; имя/ID сохраняются; новые карточки/backup не вставляются | Не меняются |
| Copies only | Новые B/C; исходники остаются | Не меняются |
| Copies + reassign | Новые B/C; исходники остаются | Только теги, точно ссылающиеся на соответствующий источник, переводятся на готовую копию |

Source mode preflight строит целевой граф в detached материале, затем публикует
граф в источнике внутри прежнего общего CHANGE Undo. Detached preflight материал
освобождается, не вставляется в документ. При сбое группа откатывается; один запуск
отменяется одним Undo. Существующие foreign node graphs не переписываются.
Добавление графа в classic может переключить его native/node представление;
полное состояние до операции сохраняется в Undo, а не отдельной backup-карточкой.
Undo/Redo и сохранение classic состояния ещё требуют ручного подтверждения.

Готовый Cycles-граф никогда не перезаписывается. Retained-source reconversion
доступна только для Copies и сохраняет прежний граф. В source mode checkbox
отключён/сброшен. Enum/радиокнопки сопоставляются явно, отчёт пишет Result словами.

Images-only без рабочего Surface в source mode **пропускается с пояснением**:
нет скрытой подмены выбранного результата копией или пустым авторским шейдером.
Для сохранения loose images можно выбрать Copies; такие fallback-копии остаются
неназначенными. Угадывание/применение PBR требуют прежних явных опций, затем
подчиняются выбранному Result. Связи, recovery branches, loose images, общий
reader, UV и существующая политика приближений сохранены.
После публикации source/copy вызывается штатный Material::Update(false,true)
и MSG_UPDATE; это не доказательство исправления отдельного P1 viewport loading.

## Переиспользование и проверка

Переиспользованы имеющиеся converter Plan/Fill/Undo/GatherTags и публичные SDK
GeDialog/CommandData. Радиогруппы сверены с SDK2026.3
`plugins/example.main/source/gui/gedialog_gadgets.cpp` и `c4d_gui.h`;
ASYNC/RestoreLayout — существующий Preview/Feedback pattern. Новый UI toolkit,
reader, renderer или protocol не добавлены; исходники SDK/upstream не менялись.

Изменены только `plugin/source/material_converter.inc` и
`plugin/source/material_converter_exchange.inc` (sourceEdited для результата/владения).
P0 CUDA исходники, worker и версия .45 сохранены. Выполнены чтение/API/diff и
whitespace review; **не компиляция, не тесты, не MCP/UI/render запуски**.

## После отдельных разрешений

- Сборка .45 и установка — отдельной командой, включая уже подготовленный P0 worker.
- Визуально: docking/undocking/RestoreLayout, доступность Material Manager при
  открытой панели, переключение/закрытие документа, повторное открытие команды.
- Target B/C × Selected/All × три Result; сравнить число карточек, source IDs,
  точные ссылки TextureTag::GetMaterial, сохранность изображений/графов.
- Source mode: RS/classic, повторный Convert без перезаписи, images-only skip;
  Copies only без reassign; Copies+reassign без изменения посторонних тегов.
- Один Undo/Redo и rollback при отказе, затем сохранение/повторное открытие.
  Эти сценарии пока не выполнялись и не помечаются PASS.
