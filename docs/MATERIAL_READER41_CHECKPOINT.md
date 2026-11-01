# .41 — RS material reader fixes

2026-10-29. **.41 собрана и установлена: Release exit0, попыток 1.**
Сверены 22 runtime-файла, заменена только DLL; worker прежний.
.40 сохранена для отката. [Сборка, пути, SHA](BUILD_2026_10_29_41.md).
Пользователь закрыл Cinema и разрешил конкретную сборку/замену. Тесты, host,
IPR и render не запускались; визуальную приёмку выполняет пользователь.

Изменения:
- RsConstant читает maxon::Int64 через публичный GetDataType/Get API. По MCP
  RS Bump.inputtype имеет именно этот тип; normal1 больше не становится fallback0.
  Используются прежние ReadRsNormal, Normal Map -> Bump.Base Normal и Cycles nodes.
- RS Standard Base Weight читается из base_color_weight; OpenPBR сохраняет
  прежний base_weight. Работает прежний RsWeight для констант и linked expressions.
- Converter сравнивает connected-image URL с source inventory через существующий
  SourceImageReference/SDK GenerateTexturePath. Relative и absolute ссылки на один
  файл больше не создают ложную loose-копию. Раздельные color/data image nodes
  остаются раздельными; действительно неиспользуемые карты сохраняются.

Не меняются worker, протоколы, asset/port IDs, source-сцены, назначения/геометрия,
Phong/normals и viewport path. Flat/другие проекции, C4D Layers, RS Color Layer/
Noise/Ramp и принятые runtime binding flags остаются в TODO. Диагноз стены
по-прежнему условный: [аудит22 назначений](OFFICE_MATERIALS40_BINDING_AUDIT.md).

Существующие CC-графы намеренно не переписываются при обновлении DLL. Чтобы
проверить новое преобразование, использовать исходный RS-документ/материалы.
В .40 converter сохраняет существующее CC space и пропускает повторную конвертацию.

Ручная приёмка NOT RUN:
- [ ] Native Monstera: normal1 остаётся Normal Map, height0 остаётся Bump.
- [ ] Новая конвертация Monstera: normal.jpg -> Normal Map -> Bump.Base Normal,
  height.jpg -> Bump.Height; карты Non-Color, alpha и цвет сохраняются.
- [ ] RS Standard Base Weight=0/.5/1 и linked weight; OpenPBR без регрессии.
- [ ] Relative/absolute URL одного connected файла не дают loose-дубликат;
  настоящие loose-карты сохранены, color/data варианты не объединены.
- [ ] Existing CC-графы/Undo/назначения сохранены, без экспорта геометрии при
  material delta. Проверка в Cinema остаётся задачей пользователя.

Источник фактов: read-only MCP Cinema2027 session0ad060e4000e,
[диагноз .40](OFFICE_MATERIALS40_DIAGNOSIS.md), SDK2026.3 и текущий reader/converter.
Новых сторонних исходников не копировалось; никакие vendor sources не менялись.
