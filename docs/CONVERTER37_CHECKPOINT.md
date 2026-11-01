# .36 — разбор двух Porsche через MCP; кандидат .37

2026-10-28, Europe/Minsk. **Установлена .36. .37 только в исходниках, не собрана.**
Запрос: «не работает, подключись мсп проверь; перечитай md и MatConverters».
Проверка — чтение текущей сцены, графов и ссылок через существующий MCP.
Конвертер, render/host/UI-тесты, IPR и сборка не запускались; сцену не изменяли.

## Наблюдения текущей сцены

Документ `test-sketchfab_0001.c4d`; 285 материалов, 162 имеют Cinecycles space;
304 назначения Material Tag: 153 на Cinecycles и 151 на исходные материалы.
Это инвентарь, не доказательство правильности всех материалов.

| Машина/кузов | Материал | Подтверждено |
| --- | --- | --- |
| `2024 Porsche 992 GT3 R`, Object_70/59/25 | `EXT_Carpaint_Inst.1`, ID b025aa5e326b1a0ac9cded0600000000 | Cinecycles graph отсутствует. Native Reflectance использует Bitmap; IPR legacy reader такие материалы отвергает в адресную magenta-заглушку. |
| `2024 Porsche 992 GT3 R.1`, те же кузовные объекты | `EXT_Carpaint_Inst`, ID b025aa5e326b1a0ac34a790600000000 | Cinecycles graph есть. Image Color подключён к Base Color. Файл существует. Также подключена `Surface Normal` с пустым Color-входом, значение (0,0,0), strength1. |

Файл: `E:/Documents/ChatGPT/EXE/outputs/tex/12_EXT_Carpaint_Inst_baseColor.png`,
3 160 543 байта, в графе URL `file:///E:/Documents/ChatGPT/EXE/outputs/tex/12_EXT_Carpaint_Inst_baseColor.png`.
В исходном native материале один уникальный файл используется тремя Bitmap в
Reflectance (dielectric, metal, Lambertian BaseColor). Normal и Bump выключены,
их shader links отсутствуют. На этом кузове файл уже перенесён и подключён;
повторная обработка image paths сама по себе не устранит неверный normal input.

Сохранённые ответы (read-only):
`E:/Documents/ChatGPT/EXE/work/converter37/{ping,materials,inspect_compact,paint_graph,inspect_paint}.result.json`.
Первый inspect_scene stdout был усечён MCP; для выводов использован компактный повтор.
get_graph_spaces этого MCP не перечисляет наш custom space; наличие/содержимое
подтверждены HasSpace и list_graph_nodes с явным `org.cinecycles.nodespace`.

## Причины и границы доказательств

1. Native материал с картами не является Cycles-графом автоматически. Это
   действующая граница IPR adapter; source-specific conversion — явная команда.
   Новая копия автомобиля использует ещё исходные материалы.
2. ReadMaterial в .36 решает добавить Normal Map по одному значению Standard
   Surface (`value != (0.5,0.5,1)`), не учитывая выключенный native Normal.
   Так constant zero способен стать искусственной tangent normal. Фактический
   граф содержит именно такую пустую ноду. Сырой SDK export в этой проверке не
   запускался; его конкретный return не объявляется измеренным. Влияние на пиксели
   требует отдельной ручной проверки, не выдаётся за пройденный render test.
3. Конвертер пропускает существующий Cinecycles graph. Обновление плагина само
   не меняет уже созданный граф и не удаляет прежнюю ошибочную ноду.
4. У преобразованного материала IsNodeBased=true, native shaders отсутствуют и
   слои отличаются от native версии. По текущему состоянию нельзя восстановить
   историю действий или доказать, что именно CreateEmptyGraph очистил их.
   Однако обещание «native источник всегда остаётся внутри той же карточки»
   нельзя считать обеспеченным: для Add Space нужен отдельный source backup.

## Исправления .37 в исходниках

- Native Normal переводится только при включённом MATERIAL_USE_NORMAL и наличии
  shader link; неактивное placeholder-значение SDK не создаёт Normal Map.
- Нулевой strength и нейтральный constant normal без карты не подключаются;
  в partial mode непереведённый normal shader не становится чёрной нормалью.
  Изображения при этом остаются в общем inventory/неподключённых нодах.
- Готовые Cycles NormalMap/Bump не менялись; обычные реальные normal maps и Green
  flip сохраняют прежний путь. Общая реализация B/C, MaterialDesc v5 без изменений.
- Add Space до изменения карточки готовит полный SDK GetClone источника и
  публикует `[source backup]` в той же Undo group. Ошибка откатывает и backup,
  и текущую конвертацию; обычные Copy/Images Only режимы сохранены.
- SKIP существующего графа прямо сообщает, что обновления нет и нужна исходная
  карточка/backup для новой конвертации. Существующие авторские графы не стираются.

Текущая сцена и старые ошибочные ноды не изменены. Для данной карточки точечный
ремонт — отсоединение пустой `Surface Normal` от Normal; второй автомобиль нужно
конвертировать из исходных материалов. Автоматическое удаление ноды без решения
пользователя, перенос чужих назначений по похожим именам и запуск рендера не делались.

## Повторная проверка предложенных решений

Перечитан `E:/YandexDisk/ObsYan/Cinecycles/Cinema 4D Material Converters.md`.
Он содержит новые/обобщённые ссылки относительно прежнего источника DOWNLOADS.json;
описания не считались подтверждением API или универсальной совместимости.

| Источник | Что проверено и принято |
| --- | --- |
| [Boghma Plugin HUB](https://github.com/DunHouGo/Boghma-Plugin-HUB) | Ссылка ведёт к менеджеру/обновлению плагинов, в открытом репозитории README. Готового общедоступного универсального converter source там не установлено. |
| [Poliigon Material Converter](https://help.poliigon.com/en/articles/2540985-poliigon-material-converter-addon-for-cinema-4d) | Официальное описание — создание материалов из набора текстур. Это не гарантия перевода произвольной сцены. В локальном `importing/p4c_physical_utils.py`: Color в Reflectance; Normal включается при наличии карты, иначе выключается. Публичные API/условия использованы как ориентир; код не копировался. |
| `E:/VIBECODE/MatConverters/poliigon-plugin-cinema4d/LICENSE.txt` | Proprietary / unauthorized copying prohibited. Не включать исходники/модули в Cinecycles. |
| `DunHouGo--renderEngine/utils/material_maker.py` | Подключение Normal/Bump только при существующей карте и через соответствующий typed input. Таблицы портов полезны, универсального lossless shader translator не подтверждают. Код не копировался. |
| `TexToMatO_10.2`, DazToC4D, AR | Используются прежние verified native bitmap/reflection/asset APIs; пакеты не выполнялись и не устанавливались. |
| [Megascans fixes](https://github.com/M-Jigar/MSLiveLink-C4D-Fixes) | README описывает исправление конкретного Megascans importer и Octane customisations, не универсальный material converter. Намеренную замену displacement на bump из customisation не переносить. |

Публичные SDK Material/ReflectionLayer/GraphTransaction/Undo/GetClone остаются
основой. Hydra H0 no-go не переоткрыт: он не исправляет ошибочное создание ноды.

## Открыто / ручная приёмка

- [ ] Native Normal OFF, с сохранённой/без карты → геометрическая normal.
- [ ] Normal ON + Bitmap, Green flip; нулевой strength; B/C.
- [ ] Partial неподдержанный normal: файл loose, чёрная константа не подключена.
- [ ] Copy+Assign конвертирует исходный кузов с тем же реальным PNG.
- [ ] Add Space backup сохраняет native shaders, картинки и предыдущие graphs;
  Undo/Redo и откат ошибки восстановления проверяются пользователем.
- [ ] Отдельная явная политика ремонта/повторного импорта старых графов; без
  автоматического overwriting или поиска оригиналов по имени.
- [ ] Ручное подтверждение причины чёрного изображения; P0 стабильности .30/.33.

Ни один пункт не помечен PASS по чтению/компиляции. Сборка .37 и любые
автоматические тесты — после отдельного разрешения.
