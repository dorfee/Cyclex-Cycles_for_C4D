# Viewport V0: один пассивный запуск, 2026-10-31

Пользователь отдельно разрешил один запуск на 60 секунд. MCP session
`60382b1e435f`, C4D 2027.0, plugin `2026.10.31.43-viewport-v0`.
Перед запуском активным оказался Untitled 1 (RS); через SetActiveDocument выбран
согласованный Untitled 2 (Cinecycles), затем один раз вызвана команда 1987654355.
Новых материалов/графов, транзакций и изменения настроек не выполняли. Рендер,
IPR, принудительную перерисовку и foreign exchange не запускали. MCP сообщил
общий dirty-warning после переключения документа; сохранность dirty/Undo-состояния
этот запуск не доказывает.

## Наблюдение

- `begin.ms=40907125`, `summary.ms=40967140`: окно 60 015 мс, capture=1,
  штатное завершение таймером. Повторного старта/ручной остановки не было.
- Документ Untitled 2, renderer=1987654322. В момент begin глобальное активное
  Node Space оставалось RS, а не Cinecycles; его не меняли.
- Осмотрены все 12 Hydrangea-материалов. Для каждого Cinecycles HasSpace=0,
  GetGraph -> Invalid Space. RS и Standard графы доступны, end paths есть.
  Собственных B/C-материалов для контрольного сравнения в документе нет.
- Cinecycles registry: exchange `org.cinecycles.class.viewportmaterial`, bundle
  `net.maxon.nodespace.exchange.bundle.viewportmaterial`, renderer=1987654322.
- RS registry: exchange `com.redshift3d.redshift4c4d.class.materialexchange`,
  bundles viewportmaterial и redshift, renderers 1036219/300001061.
- Счётчики нашего exchange initialize/query/parameters/defaults/configure и
  provider initialize/fallback/decode/compute/output/cancelled/failure — все 0.
  В журнале нет события отказа нашего texture provider.

**Вывод ограничен:** наш адаптер в этом окне не вызывался. Это не доказывает
внутреннюю причину чёрного fallback или невозможность публичного RS delegation:
кэш мог не запрашиваться, B/C-контроль отсутствует, Node Space оставался RS.
Полную матрицу V0, V1 и viewport исправление не считать завершёнными.

Исходный журнал: `C:/Users/Feodor/AppData/Local/Temp/Cinecycles-Feedback-26132-40597031.jsonl`.
[Сохранённые V0 события](diagnostics/viewport-v0-20261031-capture1.json).

## Отдельная причина потери карт в IPR

Read-only MCP чтение bl_04 установило реальную цепочку:
`output.surface <- Sprite.input <- Ray Switch.cameracolor <- OpenPBR.outcolor`.
У Ray Switch включён cameraswitchfrontback с отдельным задним OpenPBR;
reflection/refraction/GI override выключены. Sprite mode=1, threshold=0.5,
tex0/path указывает на bl_04_bc_fr.png. Семантику численного enum mode следует
подтвердить по публичному описанию порта, а не угадывать по порядку пунктов.

Установленный общий reader (`material_reader_rs.inc`, AuditRsGraph) после output
принимает только непосредственный Standard/OpenPBR и останавливается на Sprite.
Feedback для 9 материалов цветов/листьев сообщает unsupported Surface и карты
unused. Это установленный пропуск reader, но степень его вклада в общую темноту
кадра без отдельной проверки не измерена. Он отличается от маршрута viewport.

Готовые блоки для исправления: реальные shader links RS, существующий общий
reader и expression IR, Image Alpha, Math/Cycles closure nodes. Sprite требует
жёсткого порога и маски, Ray Switch — стороны поверхности/типов лучей; простое
удаление обёрток потеряет семантику. Чёрный fallback не подменять произвольной
первой текстурой и не выдавать front-only approximation за полную поддержку.
Справка Sprite: [Maxon](https://help.maxon.net/c4d/en-us/Content/html/COM_REDSHIFT3D_REDSHIFT4C4D_NODES_CORE_SPRITE-NET_MAXON_NODE_BASE_GROUP_INPUTS.html).
В DunHouGo renderEngine/Redshift/material.py AddSprite используются те же
публичные sprite.input/outcolor IDs; сторонний код не исполнялся.

## TODO и следующий срез

- [x] Один согласованный пассивный V0 запуск, журнал сохранён.
- [ ] B/C-контроль с запросами параметров/текстур и жизненным циклом — отдельный запуск.
- [ ] V1: подготовить минимальный эксперимент публичного RS exchange, затем
  отдельно согласовать его сборку и запуск на тестовой копии; bridge пока не нужен.
- [ ] Общий reader: Sprite mask/cutoff и Ray Switch front/back; IPR и converter
  должны использовать одинаковый перевод, неподдержанные ray overrides адресно отмечать.
- [ ] Визуально подтвердить viewport и IPR раздельно; пока неисправность открыта.

В этом запуске сборок/установки, автоматических рендеров и нового исходного патча нет.
