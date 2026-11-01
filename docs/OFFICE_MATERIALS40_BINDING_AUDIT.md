# .40 — read-only аудит 22 не-UVW назначений

Оба документа прочитаны через TextureTag.GetMaterial(). GUID взят из C4D UniqueID,
проверены равенство ссылки параметру тега, принадлежность документу и уникальность GUID внутри документа.
Материалы не выбирались по имени или порядковому номеру. В JSON сохранены все 44 строки с GUID тегов.

Назначения совпали: **True**. CC: **13 без зависимости от координат, 9 с такой зависимостью**.
Проекция сама по себе не обязана делать magenta все 22 назначения: worker возвращает материал при !hasBindings,
а неэффективные назначения/пустые Selection могут не породить render-slot.

Ниже «≥flags» — нижняя граница по коду при условии, что назначение попало в metadata.
Это НЕ прочитанные wire flags. MissingUv/UnresolvedUv/UnresolvedAxis/invalid transform могут добавить биты.
Прогноз CC предполагает принятый граф без fallback, действующее назначение, Clay OFF и текущие Passthrough contexts.
Принятые worker flags и фактический шейдер отсутствуют в сохранённых логах — они неизвестны для всех строк.

| Назначение (объект / tag ordinal) | Проекция | Материал / GUID | ≥flags условно | CC требует binding | Flags worker | Magenta worker |
| --- | --- | --- | --- | --- | --- | --- |
| /0:On Desk/1:Clipboard/2:Pencil - Natural/0:Graphite Top / #1 | Cylindrical (1) | Pencil - Graphite / `107b4492dff618087e591f0300000000` | 2 | нет | неизвестны | неизвестно |
| /0:On Desk/1:Clipboard/2:Pencil - Natural/1:Graphite / #4 | Cylindrical (1) | Pencil - Graphite / `107b4492dff618087e591f0300000000` | 2 | нет | неизвестны | неизвестно |
| /0:On Desk/1:Clipboard/3:Pencil - Colorful 01/1:Graphite / #4 | Cylindrical (1) | Pencil - Graphite / `107b4492dff618087e591f0300000000` | 2 | нет | неизвестны | неизвестно |
| /0:On Desk/1:Clipboard/3:Pencil - Colorful 01/2:Rubber / #4 | Cubic (3) | Pencil - Rubber / `107b4492dff618087f591f0300000000` | 2 | нет | неизвестны | неизвестно |
| /0:On Desk/3:Over Ear Headphones.1/1:Headphone - Left/2:Hinge/2:Connector 01 / #2 | Flat (2) | Aluminium / `107b4492dff618089b591f0300000000` | 2 | нет | неизвестны | неизвестно |
| /0:On Desk/3:Over Ear Headphones.1/2:Headphone - Right/2:Hinge/2:Connector 02 / #2 | Flat (2) | Aluminium / `107b4492dff618089b591f0300000000` | 2 | нет | неизвестны | неизвестно |
| /1:Lamps and Lights/2:Lamp Bench/0:Ceiling Light - Retro 03/1:Rod / #2 | Cylindrical (1) | Ceiling Light - Retro 03 - Threads and Nuts / `107b4492dff61808075a1f0300000000` | 2 | нет | неизвестны | неизвестно |
| /1:Lamps and Lights/3:Arm Lamp/1:1st Hinge/0:1st Arm/1:2nd Hinge/0:2nd Arm/0:3th Hinge/0:Shade Hinge/0:Shade Arm/0:Light Shade/1:Bulp Socket/0:Light Bulb - Classic / #4 | Cylindrical (1) | Bulb -  Fillament  / `107b4492dff61808105a1f0300000000` | 2 | нет | неизвестны | неизвестно |
| /1:Lamps and Lights/3:Arm Lamp/1:1st Hinge/0:1st Arm/1:2nd Hinge/0:2nd Arm/0:3th Hinge/0:Shade Hinge/0:Shade Arm/0:Light Shade/1:Bulp Socket/0:Light Bulb - Classic/1:Bulb / #2 | Cubic (3) | Bulb - Glass / `107b4492dff61808115a1f0300000000` | 2 | нет | неизвестны | неизвестно |
| /2:Ground Floor Furniture/8:Office Desk 03 - Cabinet/0:Feet / #5 | Cubic (3) | Office Desk 03 - Brushed / `107b4492dff61808345a1f0300000000` | 2 | нет | неизвестны | неизвестно |
| /3:Computers/0:Multifunctional Printer/2:Control Panel / #7 | Flat (2) | Printer - Control / `107b4492dff61808b6591f0300000000` | 6 | да | неизвестны | неизвестно |
| /3:Computers/5:Mini PC/3:Button / #5 | Flat (2) | Mini PC IO / `107b4492dff6180837591f0300000000` | 6 | нет | неизвестны | неизвестно |
| /3:Computers/6:Mini PC/3:Button / #5 | Flat (2) | Mini PC IO / `107b4492dff6180837591f0300000000` | 6 | нет | неизвестны | неизвестно |
| /3:Computers/15:Laptop/2:Keyboard / #4 | Flat (2) | Laptop - Keyboard / `107b4492dff61808d9581f0300000000` | 2 | да | неизвестны | неизвестно |
| /3:Computers/15:Laptop/3:Screen open - rotate me/0:Hinge/0:Screen / #7 | Flat (2) | Laptop - Screen / `107b4492dff61808e4581f0300000000` | 2 | да | неизвестны | неизвестно |
| /4:Pictures/0:Picture_4.1/1:Picture / #5 | Flat (2) | Picture / `107b4492dff61808195a1f0300000000` | 6 | да | неизвестны | неизвестно |
| /4:Pictures/1:Picture_4/1:Picture / #5 | Flat (2) | Picture / `107b4492dff61808175a1f0300000000` | 6 | да | неизвестны | неизвестно |
| /4:Pictures/2:Picture_4.2/1:Picture / #5 | Flat (2) | Picture / `107b4492dff61808185a1f0300000000` | 6 | да | неизвестны | неизвестно |
| /9:1st Floor Furniture/0:Coffee Table 12/0:Screws/0:Screw_0 / #2 | Cubic (3) | Coffee Table 12 Iron Rough / `107b4492dff61808c7591f0300000000` | 2 | нет | неизвестны | неизвестно |
| /10:Plants/3:Echeveria/1:Soil / #4 | Flat (2) | Echeveria - Soil / `107b4492dff6180802591f0300000000` | 2 | да | неизвестны | неизвестно |
| /10:Plants/4:Snake Plant - Sansevieria trifasciata/1:Soil / #4 | Flat (2) | Sansevieria - Soil / `107b4492dff61808ef581f0300000000` | 2 | да | неизвестны | неизвестно |
| /11:Interiour/6:Decoration Wall / #4 | Flat (2) | Ceiling Light - Modern 01 - Wood / `107b4492dff618083a5a1f0300000000` | 2 | да | неизвестны | неизвестно |

## Предел проверки runtime

В JSONL нет per-binding flags. Worker CSV фиксирует только суммарное число binding_metadata_changed,
не payload. CINECYCLES_WORKER_TRACE_DIR у текущего процесса не установлен; новый запуск не выполнялся.
Launcher не перенаправляет stderr в файл/Feedback и не наследует standard handles.
Поэтому прежние flags/итоговый shader нельзя восстановить из этих файлов без нового источника данных.

Старые worker CSV, revision1: Cinecycles-worker-95696.csv: delta_validated=20378, binding_metadata_changed=1071; Cinecycles-worker-104388.csv: delta_validated=20382, binding_metadata_changed=1071.
Полные события сохранены в binding-audit.json; суммарный счётчик не раскрывает flags отдельного назначения.

При этом CC-граф и render-копия различаются: карты сохраняются в авторском CC-графе,
а BindingShader может отбросить их только в своей отдельной render-копии. Это разные стадии.

Исследование не меняло сцены/C++/DLL, не выполняло сборку, render или новые тесты.
