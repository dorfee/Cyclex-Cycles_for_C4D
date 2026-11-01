# PLAN-16 M0 — фактическое состояние материалов и тегов

## 2026-10-28 — .34 M8a, только исходники

Для обоих семейств B/C подготовлены общие Mix Color/Mask Multiply/Mix Shader,
Transparent Shader/Material Output и независимый Image Coverage. Переносится весь
поддержанный closure-граф, а не единственный Principled №1. Используются готовые
узлы/Clip/ImageManager Cycles; MaterialDesc v5, capability bit21.
[Срез и ограничения](NODE_DECALS34_CHECKPOINT.md),
[ручная приёмка](../tests/manual/node-decals34.md).
**Не собрано, не установлено, проверки не запускались.** Установлена .33.
M8/M4b целиком и C4D Layers не закрыты; P0 crash .33 открыт. Hydra остаётся no-go.

## Обновление 2026-10-27 — текущие исходники .32

Исторический аудит M0 ниже сохранён. Актуальный срез:
[UV Context M6a + Normal/Bump M7](UV_CONTEXT_NORMAL32_CHECKPOINT.md).
Для обоих семейств B/C подготовлены Context Passthrough/named UV и native
Mapping/NormalMap/Bump, MaterialDesc v3 и дельты; **собрано и установлено .32, автоматические тесты не запускались,
ручная приёмка впереди**. Это не host PASS и не завершение всего M6/M8/C4D Layers.

Дата: 2026-10-25. База: исходники `2026.10.25.18-selection-r7`.
Cycles: `a456b761034dda42c32eef9f4aae0fa5a5c9f604` (проверен локальный HEAD).
SDK: `E:\VIBECODE\Cinema_4D_CPP_SDK_2026_3_0`.

Статус: статический аудит завершён. Отчёт основан на чтении кода, ресурсов и
заголовков. Никакие сборки, unit/render/host/UI-тесты не запускались. Сцены и
бинарники не менялись. Присутствие API в исходниках не означает host PASS.

## 1. Что уже работает и сохраняется

| Область | Факт по исходникам | Основание |
| --- | --- | --- |
| Нативные ноды | Свой node space `org.cinecycles.nodespace`, asset `org.cinecycles.node.principled`; граф создаётся в проекте C4D | `plugin/source/material_nodes.cpp:26,109,156` |
| Значения Principled | Base Color, Roughness, Metallic, IOR, Specular IOR Level, Transmission, Alpha, Emission Color/Strength | `material_nodes.cpp:44`; ресурсы `plugin/res/nodes/org.cinecycles.nodes.module.db*.json` |
| Константные соединения | `GetEffectivePortValue<T>` принимает вычисляемые константы, включая поддержанные преобразования; произвольный граф не сериализуется | `material_nodes.cpp:30` |
| Старые материалы C4D | Только uniform diffuse/emission без shader-графа; это не полный конвертер Standard/Redshift | `plugin/source/scene_export.cpp:198` |
| Назначение по полигонам | `FaceMaterials`: родители раньше детей, теги слева направо, Selection по имени, `BaseSelect::GetRange`; отсутствующее/пустое выделение не назначает материал | `scene_export.cpp:282`; `docs/SELECTION_TAGS.md` |
| Источник Selection | Сначала evaluated mesh, затем cache/source-эквиваленты с тем же polygon domain; не индексы обычного родителя | `scene_export.cpp:319` |
| Нормали | Приоритет NormalTag, иначе SDK CreatePhongNormals; corner normals и существующая перестановка углов сохраняются | `scene_export.cpp:495–614` |
| Локальные меши | Экспорт evaluated mesh с единичной матрицей; мировая матрица передаётся отдельно | `plugin/source/scene_incremental.inc:217,309` |
| Worker по ID | Отдельные `ccl::Mesh`/`ccl::Object`; трансформация через `set_tfm`; matrix-only ветка не вызывает Mesh::tag_update | `worker/delta_scene.h:177–282` |
| Материальные дельты | Обновляют setters существующего Principled; граф пересоздаётся при смене модели. Это частный адаптер, а не общий MaterialDesc | `worker/delta_scene.h:96–175` |
| Синхронизация | ID/epoch/base/revision, транзакции, фактический ACK и ValidateNative уже есть | `shared/scene_delta_model.h`; `worker/main.cpp:232–264`; `worker/delta_scene.h:394` |
| Транспорт | Один постоянный IPC-клиент, большие ревизии используют уже существующие Windows mappings | `core/worker_client.h:307–409` |
| IPR | Существуют ограниченный опрос из главного потока и Timer fallback; новый цикл синхронизации для материалов не нужен | `plugin/source/preview.cpp:1287,1424,1800` |

Описание старого `shared/scene_snapshot.h` не является спецификацией актуального
IPR. Offline/старый snapshot-путь сохраняется отдельно и требует отдельного учёта
совместимости при расширении материалов.

## 2. Матрица Redshift/C4D → Cycles → статус → будущая проверка

«Есть в backend» означает наличие готового API Cycles, а не поддержку Cinecycles.
Все проверки ниже запланированы, не выполнены этим аудитом.

| Параметр/возможность | Источник C4D/Redshift | Cycles | Статус Cinecycles | Проверка |
| --- | --- | --- | --- | --- |
| Основные PBR-скаляры | Собственный Principled | PrincipledBsdfNode setters | Уже подключены | Дельты равны полной модели |
| Emission | Color × Strength собственного узла | emission_color, strength | Уже подключён, сила свёрнута в цвет | Сохранить результат при MaterialDesc |
| Color/Value upstream | Effective port value | Значение сокета | Только константная оценка | Константа/конверсия; unsupported varying |
| Image Texture | Новый собственный asset | ImageTextureNode + ImageManager/OIIO | Адаптер отсутствует | Путь, цвет, альфа, отсутствие файла |
| Интерполяция/Extension | Параметры Image Texture | Closest/Linear/Cubic/Smart; Repeat/Extend/Clip/Mirror | Backend есть | Пограничные UV и фильтрация |
| Именованные UV | Нужный UVWTag назначения | Float2, ATTR_ELEMENT_CORNER | Нет в IPC | F, несколько UVW, UV-only дельта |
| Material Tag + Selection | Native TextureTag/SelectionTag | material ID каждого треугольника | Подключено | Порядок/наследование/пустое выделение |
| Ось/проекция назначения | TextureTag::GetMl + матрица носителя | Mapping и готовые проекции | Ещё не экспортируется | Два назначения одного материала |
| Flat/Cubic/Sphere/Cylinder | Проекции C4D | Flat/Box/Sphere/Tube | Backend есть, соответствие C4D не проверено | Оси, швы, масштаб, GenerateUVW |
| Общий/локальный UV Context | Новый типизированный Context | Адаптер к готовым координатам/Mapping/проекциям | Ни asset, ни транслятор ещё не существуют | Локальный заменяет общий; общий не меняет локальную карту |
| Normal Map | Новый собственный asset + Non-Color по умолчанию | NormalMapNode, OpenGL/DirectX | Backend есть, адаптера нет | UV-швы, зеркальные UV/объект, Phong/NormalTag |
| Bump | Height/Strength/Distance/Invert | BumpNode | Backend есть, адаптера нет | NormalMap → Bump → Principled |
| Phong/corner normals | Native Phong/NormalTag | ATTR_STD_CORNER_NORMAL | Подключены | Сохранить существующую матрицу 30 случаев |
| Enabled/Exclude | Cinecycles Object Tag | Текущий visibility all/none | Работают, Exclude наследуется OR | Миграция и локальный Override |
| Visibility по лучам | Будущие параметры Object Tag | Object.visibility ray mask | UI [X], wire пока только bool | Независимые Camera/Diffuse/Glossy/Transmission/Volume/Shadow |
| Holdout/Shadow Catcher | Будущая Matte-группа | Object.use_holdout/is_shadow_catcher | [X]; Film/alpha/passes ещё нужны | Полный эффект функции, не только setter |
| Object ID | Будущая Object ID-группа | Object.pass_id | Не подключён, вывод проходов отдельный | Состояние + соответствующий pass |
| Motion blur/Geometry | Будущие группы | motion, terminator, subdivision | [X], отдельные Object не означают готовый motion blur | После поддержки времени/геометрии |
| Omni/Area | Native light + Cinecycles Light | PointLight/AreaLight | Omni, Area Rectangle/Disc; multiplier/radius/spread | Сохранить текущий свет |
| IES/единицы | Native LIGHT_PHOTOMETRIC_* | Готовые узлы/параметры после адаптера | Не подключены | Не дублировать существующие поля C4D |
| Камера | Native Render View/явный Stage; Camera Tag panorama | Camera | Текущий ограниченный набор | Сохранить выбор Render View |
| DOF/лепестки | Native CAMERAOBJECT_APERTURE_* | Параметры камеры | Не объявлены поддержанными | Читать native C4D, не плодить поля в теге |
| Декали | Явные mask/Mix/Mix Shader | MixNode/MixClosureNode | Будущий срез | Покрытие отдельно от alpha, без скрытых Mix |
| Displacement | Граф + будущие Geometry-параметры | Shader.displacement_method, Mesh.subdivision_type | Позднее | Камерозависимость и цена обновления |

## 3. Проверенные API SDK и Cycles

### C4D

- `graph.framework/source/maxon/graph.h:700,791,897`: GetModificationStamp,
  GetModificationsSince, GetConnections. Stamp увеличивается также при изменении
  user state; нельзя считать каждую транзакцию правкой рендера. Сначала кандидат,
  затем сравнение экспортируемых значений и хэша структуры без GUI-атрибутов.
- `cinema.framework/source/c4d_basetag.h:447–559`: UVWTag::GetDataAddressR и
  UVWTag::Get(ConstUVWHandle, polygonIndex, UVWStruct). UVWStruct содержит углы
  полигона. В треугольники UV переводятся той же перестановкой, что shading/normals.
  Нельзя считать первую UVW-карту единственной картой объекта.
- `c4d_basetag.h:859–911`: TextureTag::GetMaterial, GetPos/GetScale/GetRot/GetMl.
  GetMl — ось тега, не готовая мировая матрица всех наследуемых назначений.
  Для evaluated cache использовать уже вычисленную мировую матрицу поверхности,
  а не заново угадывать её через виртуальный объект.
- `c4d_baseobject.h:3044–3054`: GenerateUVW(op, opmg, textureTag, texopmg, view).
  Возвращённый тег принадлежит вызывающему; nullptr означает уже UV или ошибку.
  В UV-режиме нужный существующий UVWTag разрешается отдельно. Тег не вставляется
  в документ/кэш. По заголовку нельзя доказать включение Offset/Length/Tiles.
- `description/ttexture.h`: Projection, Side, Restriction, Tile, Seamless, Mix,
  Offset/Length и виртуальные TilesX/Y присутствуют. В закреплённом заголовке
  2026.3 нет доказательства Material Tag Hex/Tri-Planar; это не повод переносить
  параметры узла Redshift в native tag.
- `description/ocamera.h:193–199`: aperture shape/blades/angle уже нативные.
  `description/olight.h:131–140`: IES file и фотометрические единицы тоже нативные.
- `plugins/example.assets/source/asset_api_examples/examples_metadata.cpp:44–56`:
  SDK различает raw asset URL и AssetInterface::GetAssetUrl. Ни один такой URL
  нельзя безусловно превратить в путь обычного файла; локализация требует адаптера.

### Cycles (тот же закреплённый checkout)

- `src/scene/shader_nodes.cpp:261–282`: готовые interpolation/extension/projection
  ImageTextureNode. Box blend не гарантирует совпадения с Tri-Planar Redshift.
- `src/scene/attribute.cpp:791–830`: ATTR_STD_UV — TypeFloat2,
  ATTR_ELEMENT_CORNER. У именованных UV сохраняется тот же face-varying domain.
- `src/scene/mesh.cpp:819`, `mesh.h:208`: публичный Mesh::update_tangents использует
  готовый MikkTSpace; wrapper учитывает corner normals. Метод генерирует только
  затребованные отсутствующие tangent/sign атрибуты. При изменении UV/нормалей
  старые соответствующие tangent-атрибуты надо инвалидировать. Собственный Mikk
  и дополнительные инверсии знака не писать.
- `src/scene/shader_nodes.cpp:7208–7227`: Bump имеет входы Height и Normal и выход
  Normal. `:7703–7730`: Normal Map имеет Color/Strength, выход Normal и встроенный
  Convention OpenGL/DirectX; входа Normal у Normal Map нет. Поэтому совместная
  цепочка только NormalMap.Normal → Bump.Normal → Principled.Normal.
- `src/scene/image.h:149–180`: ImageManager::add_image, device_update, tag_update;
  ImageHandle управляет ссылками. Нового декодера изображений не нужно.
  В этой версии нет публичного `tag_reload_image`: Reload должен действительно
  освободить/инвалидировать соответствующие ресурсы и перечитать файл, а не просто
  ещё раз передать такое же имя. `ImageHandle::clear` только уменьшает refcount;
  удаление выполняется позднее (`src/scene/image.cpp:82,664`).
- `src/util/colorspace.cpp:24–28`: auto/data/scene_linear/scene_linear_srgb/
  __builtin_srgb — внутренние имена закреплённого Cycles. Named spaces используют
  текущую OCIO-config и роль scene_linear. В `worker` нет явной настройки общей
  с C4D config; совпадение пространств не доказано.
- `src/scene/shader.h:89`: displacement_method на Shader.
  `src/scene/mesh.h:139,165`: subdivision_type/subd_dicing_rate на Mesh.

## 4. Что именно расширять в M1/M2

1. Сохранять `shared/scene_delta_wire.h`/`scene_delta_model.h` как действующую основу.
   Object field 1 = матрица из 12 Float32, field 2 = bool all/none. Нельзя молча
   превратить bool в маску лучей, сохранив старый флаг совместимости.
2. Material fields 1–9 = модель, color, emission и шесть скаляров. Новый MaterialDesc
   — версионированное расширение с собственными проверками возможностей и размера.
   Дельты сокетов привязаны к поколению структуры; старый сокет не применяется к
   заменённому графу. Существующие asset/port ID Cinecycles сохраняются.
3. Mesh field 1 = 16-byte header + позиции + индексы + shading (material ID u64,
   smooth u32, три Float3 corner normals); field 2 = абсолютные диапазоны. В UV нужны
   самостоятельные именованные corner-данные с проверкой topology hash/domain.
   Изменение UV не должно повторно сериализовать позиции, а правка материала — UV.
   Отсутствие UV диагностируется только для ветки, которая их потребляет;
   uniform-материал и сама геометрия не требуют фиктивной нулевой UV-карты.
4. Переиспользовать текущий mapped transport для больших пакетов. Пара plugin/worker
   без нужных capabilities получает явную ошибку до применения. Epoch/base/ACK и
   минимальный прогресс первого семпла не обходятся ради новой функции.
5. У назначения нужен собственный стабильный ID Material Tag/привязки. Один материал
   допускает разные UV/оси у разных назначений. Worker-варианты шейдера допустимы;
   новые авторские материалы C4D на каждый объект не создаются.
6. Context содержит источник/проекцию/transform/UV-or-object reference, это не Vector.
   Авторский asset Context адаптируется в готовые узлы Cycles; общий Context на
   Principled наследуется вверх по входным веткам, прямой локальный заменяет общий.
   Для общей Texture в разных контекстах нужны backend-варианты, а не один mutable
   Mapping для всего материала/всех объектов.

## 5. Исправления плана по результату M0

- Старая Snapshot-схема заменена ссылками на фактический delta-путь r7.
- UV Context исправлен с Vector на Context; определён первый Surface-срез.
- Убраны скрытые Mix с константой на каждой связи; смешивание декали явно в графе.
- Исправлена Normal/Bump-цепочка; используется готовый Convention OpenGL/DirectX.
- Ручной Color Space приоритетен; Auto не переписывает общую текстуру по очередному
  подключению в несовместимой роли.
- «Один drag = одна revision» заменено на одну revision на опубликованный набор
  реальных правок с ограниченной частотой, latest-wins и trailing.
- Object Tag не является зависимостью matrix-only пути: он уже работает.
  Миграция не активирует старые [X], не теряет действующий Exclude.
- Compositing Tag — только адресная диагностика, согласно выбранному собственному
  Cinecycles Object. Пустой Compositing Tag не порождает предупреждений.
- Расширенные проекции не блокируют первый UVW/PBR/Context/Normal/Bump срез.
- Визуальные тесты выполняет пользователь; список сцен не является разрешением.

## 6. Не проверено запуском / задачи до заявления о поддержке

| Факт | Что ещё нужно | Блокирует |
| --- | --- | --- |
| V и ориентация изображения | Асимметричная F-карта в C4D и Cycles, единый флаг ориентации | Host-приёмку M1, не описание wire |
| GenerateUVW и Offset/Length/Tiles | Отдельная разрешённая проба на плоскости | Включение соответствующего projection adapter |
| Flat/Box/Sphere/Tube соответствуют C4D | Оси, размеры, швы и наследуемый тег; считать гипотезой до проверки | M4b, не базовый UVW |
| Нормали + tangent sign при зеркалах | Старая матрица 30 случаев плюс UV-seams/mirrored UV | Host-приёмку M7 |
| Graph stamp во время drag параметров | Лог/численные счётчики до отпускания, без GUI-only revisions | Host-приёмку M2 |
| Большие UV, delta/frame lifetime | Bounds/overflow/epoch/topology/native-state проверки после отдельного разрешения | Приёмку M1/M2 |
| Цвет/OCIO | Явно зафиксировать working space/config worker, проверить преобразование из C4D | Заявление о named OCIO-профилях в M5 |
| Asset Browser/OIIO форматы | Рабочий resolver и фактическое чтение нужных форматов | Поддержку конкретного пути/формата, не локального PNG/EXR адаптера как задачи |
| Generated cache/Cloner | Реальные теги/источник/UV и ID при перестройке; структура неоднозначна → Reload Required | Соответствующие generated случаи |
| Save/load Context и новые capabilities | Реальные графы C4D и совместимость plugin/worker | Host-приёмку нового графа |

До M5 сохраняется текущий linear RGB путь старых значений и однократный display
transform. Переключать всё на ACEScg ради сходства с Redshift без согласованного
преобразования нельзя. Настройка OCIO — техническая задача, а не повод заново
спрашивать уже выбранный общий/локальный UV Context.

## 7. Следующий рабочий срез

Текущая подготовка — M8a .34 (ссылка в начале файла). После отдельной сборки и
ручной приёмки продолжить M4b/M6: оси/проекции, Object/Flat для декали, затем
Backfacing и шаблон M8. Не терять M5 Asset/профили, C4D Layers и P0 .33; весь
PLAN-16 не объявлен завершённым. Исторические матрицы M0 выше — исходный аудит,
а не текущий перечень уже реализованных узлов .34.

Файл не разрешает сборку или запуск тестов. Каждая такая операция согласуется
отдельно. Установка C4D, SDK и upstream не изменяются; заимствованный код при
реализации отражается в `licenses/PROVENANCE.md`.
