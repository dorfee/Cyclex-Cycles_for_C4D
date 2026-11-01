# .32 — ручная приёмка UV Context и Normal/Bump

Статус: сценарии подготовлены, **НЕ ВЫПОЛНЕНЫ**. Выполняет пользователь после
разрешённой общей сборки plugin/worker и установки. Результаты записывать отдельно.
Визуальные/host-прогоны агент не запускает.

| Сценарий | Что проверить |
| --- | --- |
| Старт после .30 crash | Editor Perspective и сценовая камера, Start/движение/переключение, Stop; новый документ/возврат/закрытие. Нет crash и вечного busy; .31 пока требует подтверждения. |
| Оба семейства | Create Cycles B/C и native Add: C. Новый Context подключён к Surface, повторный Add не дублирует Surface. Undo/Redo, save/reopen; старый граф без Context сохраняет изображение. |
| Global/Local | Две Image на одном материале, одна с local Context. Общий Scale/Offset/Rotation/Tiling влияет только на карту без local; одинаковые контексты не применяются дважды. |
| Passthrough | Рисунок F: native Offset/Length/Tiles, включая -1; Context identity совпадает с .29. Затем Context Scale/Offset/Rotation; нет двойного native преобразования. |
| Named UV | Два UVW-тега с разным рисунком: выбор каждого по имени, изменение имени и возврат. Отсутствующее/дублированное имя даёт адресную заглушку только назначения; исправление восстанавливает без Reload. |
| Пустой File | Image с пустым File не делает материал magenta; после выбора файла включается карта. Путь с кириллицей/asset URL сохраняет существующий resolver. |
| Normal | Image Color → Normal Map.Color → B/C.Normal, Auto → Non-Color. Strength 0/1, Tangent/Object/World; OpenGL/DirectX меняет нужную конвенцию, без дополнительного flip V. |
| Bump | Image Value → Bump.Height → Surface.Normal; Distance 0 и 10 cm, Strength 0/1, Invert. NormalMap.Normal → Bump.Base Normal → Surface.Normal объединяет эффекты. |
| UV для Normal | Named UV Context на Normal image, optional NormalMap UV Map пустой/явный. Проверить local override и одинаковый материал на объектах с разным порядком UVW. |
| Зеркальность | Обычный/зеркальный объект и родитель, равномерный/неравномерный масштаб, Phong/NormalTag. Нормали и winding без повторной компенсации; см. прежнюю матрицу 30 случаев. |
| Color + Alpha | Одна Auto Image Color → Base Color и Alpha → Opacity не получает ложный color/data конфликт. RGB одновременно в Base Color и Normal/Bump требует явного Color Space или второй Image. |
| Дельты | Поворот Context, Strength/Distance/Convention: только Material socket fields, меш/нормали не пересылаются. Повторный Draw не создаёт ревизию. Камера остаётся camera-only. |
| Кэш | Серия Offset/Scale/UV-source/Convention правок заменяет прежние Binding Shader slots; число живых вариантов не растёт с историей изменений. |
| Состояние | Вручную Validate Scene State после набора правок: совпадение с независимым полным экспортом, включая UV registry и native values. Команду агент не запускает. |
| Совместимость | Несовместимый старый worker отклоняется до сцены. Offline graph явно сообщает ограничение. Tile Off/проекции вне M6a по-прежнему имеют честную диагностику. |

Результат приёмки: build ID, сцена, выполненные строки, журнал и замечания.
Не считать отсутствие отчёта или наличие готового узла Cycles подтверждением PASS.
