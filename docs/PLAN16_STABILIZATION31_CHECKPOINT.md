# .31 — завершение исходников среза стабилизации PLAN-16

2026-10-27. Source ID `2026.10.27.31-startup-safety`. Не собрано, не установлено.
Ни автоматические тесты, ни Cinema/worker агентом не запускались.
Исходники до продолжения: [before](E:/Documents/ChatGPT/EXE/work/finish-plan16-31/before).

## Дополнено после разбора crash .30

- Startup-only StopAllThreads перед ExecutePasses с EventAdd после завершения
  захвата; маркеры kind 59–62. Изменение навигации и частоты camera-only дельт не внесено.
- Поздняя ошибка Begin после публикации pending больше не сбрасывает ThreadRef:
  RequestStop/DrainCompletion сохраняет ресурсы до завершения обоих jobs.
- Нормальное завершение транспорта учитывает кадр в процессе конвертации, а не
  только Ready. Последний кадр успевает опубликоваться; SDK-cancelled preparation
  job не оставляет ожидание необработанного input навсегда. Ошибка подготовки
  не маскируется сообщением Snapshot ready.
- Повторный native Add сохраняет существующий Surface B/C; общий PopulateSurface
  использует SDK GraphModelHelper::FindNodesByAssetId и не добавляет второй end node.
- Явные команды создания материала ограничены main/noDraw и останавливают editor
  tasks перед вставкой в документ. Callback native Add не вызывает StopAllThreads,
  EventAdd, MSG_UPDATE или новую транзакцию внутри предоставленного graph write.
- Resolver проверяет тип BaseObject до приведения к CameraObject. Выбранная сторонняя
  камера отклоняется с type/name/source; Stage также не молча заменяет неподдержанную
  камеру. Поддержка RS Camera не заявляется. Отсутствие камеры — отдельная причина.
- ReadCamera использует фактически разрешённый BaseDraw для Active View fallback.

## Статус принятого среза

| Пункт | Исходники | Приёмка |
| --- | --- | --- |
| Preview stop/document change/cleanup/late callbacks | реализовано, дополнен поздний отказ старта | пользовательская проверка нужна |
| B/C и native Add default C, повторный Add | реализовано | Add/Undo/Redo/сохранение проверить |
| Editor Perspective и общий resolver | реализовано | host-проверка нужна |
| Generated lights/cache/reference, Cloner single-source MoData | реализовано | 3 режима × 3 типа, пользовательская проверка |
| Multi-source Cloner | готовые evaluated references, без угадывания source ID | доступность кэша требует проверки |
| Оба Symmetry | общий light cache и адресный отказ при отсутствии | reflection adapter при отсутствии кэша остаётся отдельной задачей |
| Чужие материалы | точная мета-диагностика, без автоконвертера | converter отдельно |
| Tile Off и материалные расширения | не входят в этот срез стабилизации | UV Context, Normal/Bump и C4D Layers остаются последующими этапами |

Crash .30 пока не объявляется устранённым. [Доказательства](CRASH_2026_10_27_30.md).
Полный материалный PLAN-16 этим срезом не закрыт. Протокол и worker не менялись.

SDK-основа: example.nodes/source/command/create_node_material.cpp (поиск Surface),
c4d_general.h (main/noDraw, StopAllThreads), CameraObject getters и собственный
реестр delta/mailbox. Новая система рендера не создавалась.
