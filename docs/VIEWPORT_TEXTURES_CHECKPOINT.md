# .39 — Phong, Normal Tag и текстуры обычного вьюпорта

2026-10-29. **.39 собрана и установлена: Release exit0, 2 попытки.**
22 runtime-файла сверены по SHA256, изменена только DLL; worker .38 совместим
и сохранён без пересборки/замены. .38.1 сохранена для отката. Сцена не менялась.
Тесты, Cinema/worker и render агентом не запускались; ручная приёмка впереди.
[Пути, обе попытки, SHA и backup](BUILD_2026_10_29_39.md).

## Что установлено по двум Porsche

Предшествующее read-only MCP-чтение `test-sketchfab_0002.c4d`, session
`7948692318e7`: Object_25 и Object_25.1 имеют одинаковые 46 913 точек,
72 673 треугольника, хэши вершин/полигонов, пяти UVW и Normal Tag. Phong у обоих:
Angle Limit OFF, Use Edge Breaks ON, breaks=0; матрицы без зеркальности.
Нормали ненулевые и почти единичные; 14 авторских угловых значений направлены
против своей грани одинаково у обоих объектов. Это не основание массово менять их знак.

Материалы различаются. У native `EXT_Carpaint_Inst.1` Color/Normal/Bump OFF,
Reflectance ON; основной conductor GGX имеет Layer Mask Amount=0.5
(публичный parameter 526930), дополнительный dielectric GGX — mask=1.
До .39 reader превращал conductor в Metallic=1 и пропускал маску.
У converted Cycles C в прочитанной сцене Metallic=0, Coat=0; Normal Map отсутствует.
Image подключён в Base Color, несмотря на старую подпись «Unconnected».
Разницу картинок нельзя считать доказательством повреждения Normal Tag.
Пиксельное сравнение при одинаковых материалах ещё требуется.

## Подготовленные изменения

- **Phong/Normal Tag:** Normal Tag используется только при наличии Phong,
  как в Cinema. При обоих тегах приоритет остаётся у авторских угловых нормалей;
  без Normal Tag работает готовый `CreatePhongNormals`, без Phong — плоские грани.
  Сохранены inverse-transpose, winding и компенсация отрицательного determinant.
  Dirty-счётчик `GetPhongBreak()` включён в существующий hash геометрического
  состояния; при отсутствии propagated dirty изменение ловит прежний recovery audit
  (интервал 500 мс, плюс планирование host). Регрессионная матрица 30 случаев
  получила правильное ожидание для Normal-only, но **не запускалась**.
- **Native Reflectance:** общий reader IPR/конвертера читает публичные Layer Mask
  Color/Amount/Texture/Mix и включает их в вес Coat/диэлектрического отражения либо
  Metallic conductor. Для constant mask 0.5 conductor с Reflection=1 даёт Metallic=0.5
  по коду. Текстурная маска использует существующий нейтральный expression IR и
  готовый Cycles VectorMath Multiply Add (нулевой offset), без новых узлов worker.
  Процедурный Fresnel убирает
  также связанное выражение Metallic. Это **приближение PBR lobe coverage** с
  предупреждением, а не точная эмуляция композиции Reflectance или C4D Layers.
- **Viewport B/C:** `MaterialViewport` публикует константы и immutable snapshot
  отдельных входов. `ConfigureTextureProviderRequest` только передаёт копию плана;
  `ViewportTextureProvider` не хранит и не читает документ, граф, материалы или теги.
  Разрешение относительного пути выполняется в exchange callback только если
  доступен разрешённый главный non-Draw контекст и документ; иначе fallback канала.
- **Карты:** Base Color, Roughness, IOR, Alpha, Emission Color/Strength,
  Transmission; Metallic приближён через diffuse/specular weights и постоянный TYPE.
  Tangent Normal Map: strength, OpenGL/DirectX, оба native normal-канала.
  Отдельный ALPHA управляет прозрачностью; alpha Base Color не подключается скрыто.
- **Простые цепочки:** используются прежний GraphCapture/portable nodes, UV Context
  scale/offset/rotation/tiling, Image color/value/alpha/RGB/coverage, ColorAdjust,
  Mix Color и Mask Multiply. Известный solo-узел показывается unlit через Emission.
  Неизвестная ветвь получает константу своего входа, а не случайную картинку.
- **Ресурсы:** штатные UrlFileCache, ImageTexture и GetPixelHandler/RGBA F32.
  Цветовые карты приводятся в linear RGB готовым profile conversion; data-карты
  читаются без gamma conversion. Closest/linear, repeat/extend/clip/mirror.
  OIIO-компенсация V остаётся только в IPR; SDK сам обслуживает FLIPVERTICALLY
  вывода viewport. Нового глобального flip UV/нормалей нет.
- **Владение/отмена:** новые immutable buffers на итерацию, strong const refs,
  размеры/индексы проверяются, cancel на строках decode/bake. Stamp включает
  структуру, параметры, пути/options и доступный filesystem mtime, без node positions.
  Shared DAG-выход вычисляется один раз на texel; прогрессивное разрешение и
  размеры ограничены. Глобального неограниченного texture cache нет.

## Что берём готовым

Основной каркас — Maxon SDK2026.3
`example.nodes/source/space/nodespaceviewportmaterial_impl.cpp` и
`viewporttextureprovider_impl.cpp`, API MaterialExchange/PreviewImageProvider.
Image loading/profile/row access — `example.image/source/examples_color_management.cpp`.
Наш новый glue — immutable snapshot, bounded UV sampler portable подмножества и
mapping входов B/C в native viewport bundle: готового evaluator Cycles-графа в этом
SDK bundle нет, worker нельзя вызывать из Draw. Native shading, проекции Material Tag,
UV-инструменты, выделение, overlays и manipulators остаются за Cinema.
LuxC4D `CreatePhongNormals`/обход сохраняются; Cycles ImageManager/normal kernels и
worker не переписываются. Три SDK example-файла прочитаны из установленного SDK;
их точные SHA256 записаны в provenance, upstream/examples/license сохранены.

## Ограничения и открытые TODO

- [x] Отдельно разрешённая сборка plugin .39 и установка; worker прежний.
- [ ] Ручная проверка загрузки, материала и отмены; IPC/MaterialDesc/asset IDs прежние.
- [ ] Ручная проверка нормалей, mask=0/0.5/1 и native/converter parity.
- [ ] C4D2026.3 и 2027: фактические viewport цвета, ориентация, alpha, Normal,
  Solo, Undo/Redo, удаление материала и смена документа. Пока нет PASS.
- [ ] Повторный Draw, потребление памяти/задержка и внешняя замена файла измерить
  в host. Mtime проверяется при exchange query, watcher не добавлен; точность
  SDK timestamp — секунды. Текстурная сборка может потребоваться после host refresh.
- Decode cache максимум 8 уникальных URL+colorspace, edge<=1024; output edge<=2048
  и 128 MiB pending. Наш decode cache<=128 MiB; внутренние SDK decoder/cache и
  удерживаемые host предыдущие итерации в этот лимит не входят. LoadTexture/URL I/O
  нельзя принудительно прервать внутри самого API; cancel проверяется до/после строк.
- TYPE viewport статический: смешанный Metallic, specular tint, Transmission и
  обработка цветов могут отличаться от Cycles. Auto/sRGB используют профиль
  изображения; отдельное принудительное переопределение необычного ICC не реализовано.
  Cubic/Smart приближены bilinear. Вывод не является render parity.
- Bump сохраняет подключённый Base Normal; height bump без surface derivatives,
  named UV sets, spatial/Object/World/Triplanar, mixed shader closures, Coat/Sheen/SSS,
  displacement, procedural textures и полноценные swatches — дальнейшие задачи.
  Unsupported viewport-канал получает константу; поддержка в IPR этим не меняется.
- Filename guessing уже является отдельной опцией конвертера; ручной редактор правил
  include/exclude и расширение эвристики не включены в этот срез.
- Для диагностики dynamic viewport можно отключить до запуска Cinema переменной
  `CINECYCLES_VIEWPORT_TEXTURES=0`; constant material exchange останется доступен.

[Ручная приёмка — не выполнена](../tests/manual/viewport39.md).
[STATE](STATE.md), [основной PLAN-16](../../plans/PLAN-16-materials-tags.md).
