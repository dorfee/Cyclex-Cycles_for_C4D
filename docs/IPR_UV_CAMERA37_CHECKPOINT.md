# .37: UV, новые материалы IPR и скрытая редакторская камера

2026-10-28, Europe/Minsk. **Кандидат только в исходниках. Установлена .36**
(`444DD843ABAB50685EE4F98BA059D3CEEB485D9C24B71D3AB8C16F0F9F7EFD06`).
Прежние исправления конвертера .37 сохранены: [Normal/source backup](CONVERTER37_CHECKPOINT.md).
Исходный build ID текущего кандидата: `2026.10.28.37-materials-camera-uv`.

## Что прочитано через MCP

После подтверждения пользователем нового сеанса прочитан документ `mercedes.c4d`.
Не менялись объекты, камеры, графы, назначения или состояние IPR; рендер не запускался.
Ответы сохранены в `E:/Documents/ChatGPT/EXE/work/uv_camera37/`:
`cameras.json`, `leaf.json`, `leaf_source.json`, `leaf_uses.json`.

### Monstera Deliciosa - Leaf 03 - Front

Есть две одноимённые карточки на двух разных одноимённых объектах. Их различают ID,
а не названия: converted `b025aa5e326b1a0aa347c00700000000`, исходная RS
`b025aa5e326b1a0a7744c00700000000`. Это не два конфликтующих тега одного объекта.
Ограничение обоих назначений — `Leaf 03 Front`, UVW, Tiles=(1,1).

| Файл (query `name` asset URL) | Сейчас в Cycles C | Оценка чтением графа |
| --- | --- | --- |
| `VP_IPII_monstera_leaf_3_basecolor.jpg` | Color → Base Color | Базовое назначение верно. |
| `VP_IPII_monstera_leaf_3_roughness.jpg` | Color → Roughness | Разрешено numeric conversion; Value/Luminance яснее. |
| `VP_IPII_monstera_leaf_3_mask.jpg` | Color → Opacity | Правильно для grayscale JPEG; его Alpha не заменяет маску. |
| `VP_IPII_monstera_leaf_3_normal.jpg` | Color → Normal Map → Normal | Правильная форма цепи; convention/сила требуют пиксельной приёмки. |
| `VP_IPII_monstera_leaf_3_height.jpg` | Color → Bump.Height; выход Bump свободен | Bump не влияет на материал. Совместная цепь: Normal Map.Normal → Bump.Base Normal → Surface.Normal. |

Auto у подключённых data-карт штатно становится Non-Color по роли входа.
В исходном RS графе дополнительно есть RGB curves, color correction, изменение
roughness, bump blender и displacement. Подключение тех же файлов не воспроизводит
эти операции и не обещает идентичный шейдинг.

### Камера

`GetEditorCamera()` во всех четырёх views возвращает `RS Camera`, тип `Orscamera`
1057516, не `Ocamera`. В корневом Object Manager её нет, хотя GetDocument возвращает
текущий документ. При редакторском виде `GetSceneCamera(doc)` может вернуть тот же
указатель, поэтому проверять только nullptr неверно.

У редакторской RS камеры читаются публичные DescID: aperture=36, focal=35,
projection=0/6/3/4, shift=(0,0). CameraObject-методов у неё нет. Сейчас Render View
использует отдельную native `Camera`; сцена не переключалась для эксперимента.

Отказы `Cinecycles-IPR-32324-130864718.log` и `...130866359.log` прямо называют
тип 1057516. Ранее reader запрещал этот тип; причина установлена до worker.

## Правки в исходниках

1. **Камера.** Общий resolver различает editor/scene по идентичности с
   GetEditorCamera, разрешает hidden Orscamera, возвращает BaseObject. Native
   Ocamera использует готовые CameraObject getters; editor RS — публичный
   GetParameter через прежний LuxC4D adapter. Недопустимого downcast нет.
   Authored RS камеры, RS-эффекты/DOF, новые ortho/lens shift не объявлены поддержанными.
   Render View / Final Stage приоритеты сохраняются; скрытого выбора другой камеры нет.
2. **UV.** Нативные corner UV и MikkTSpace/tangent/Phong путь сохранены. Одна готовая
   Cycles Mapping в адаптере изображения преобразует `(u,qv)` в `(u,1-qv)` после
   Material Tag и UV Context. Length/Tiles не применяются повторно. Пиксельный
   OIIO loader закреплённого Cycles использует `flip_y=true`; свой sampler не пишется.
   Это заменяет прежнее допущение об отсутствии преобразования V. Ручной V=-1,
   поставленный именно для компенсации бага, после установки нужно вернуть в +1.
   Авторские отрицательные масштабы автоматически не сбрасываются. F/Clip/normal
   parity ещё должен проверить пользователь; будущие проекции требуют отдельного контракта.
3. **Новые материалы.** Готовый SDK GraphModel.GetModificationStamp определяет правки
   графа и появление собственного space независимо от native DATA. Выбранные в
   Material Manager получают приоритет; остальные — мягкий бюджет 2 мс между материалами, с периодической
   защитной перечиткой 2 с. Материалы проверяются также перед ранним document guard.
   Одна операция перевода графа не прерывается по этому бюджету; жёсткий предел
   времени главного потока этим изменением не обеспечен. Pending image retry сохранён.
   Undo/reinsert ранее удалённого ID публикует полный
   descriptor. Повторные значения по-прежнему отбрасывает прежний delta mailbox.
4. **Назначения.** В безопасном data observer есть recovery-аудит root не чаще 500 мс
   при неизменённом coarse stamp. Он обходит существующие SurfaceNode/BindingFields;
   неизменённые вершины/нормали не сериализуются. Фактический полный sweep больших
   сцен зависит от бюджета/cursor и может быть дольше 500 мс; это не SLA всей сцены.
   Draw остаётся motion-only; graph/tag/mesh capture в него не возвращён.
5. **Конвертер.** Новая опция `Connect unique texture filenames in fallback copies
   (approximate)` по умолчанию выключена. Она работает только в fallback-копиях,
   не перекрывает успешный SDK перевод и не меняет исходные назначения. Один кандидат
   на basecolor/albedo/diffuse, roughness, metalness, opacity/alpha/mask, normal,
   height/bump подключается к готовым B/C нодам. Asset query `name` используется
   для распознавания и подписи. Неоднозначные/неизвестные, packed и displacement
   остаются loose. Height как Bump — явно приблизительный режим, distance=0.1 cm
   требует настройки. Normal+Bump соединяются последовательно. Результат помечен
   `[texture set]`, без притворного перевода чужих curves/слоёв. Старые графы не переписаны.
6. **Диагностика.** CSV kind=70 `material_capture`: detail — число перечитанных
   material descriptors за data poll, а не число изменений/отправленных ревизий.
   Реальная отправка и приём видны прежними delta_queued / scene_applied_ack.

## Отзывчивость по уже записанным логам .36

Анализ чтением, без воспроизведения UI. Пары — epoch+render revision; начальная
полная загрузка не входит в latency дельт. Источник: Temp, файлы ниже; полные
счётчики и метод сохранены в `work/uv_camera37/trace_analysis.json`, `analyze_logs.py`.

| CSV | Длительность | ACK всего | Кадры received / bitmap commit | delta queued → ACK median / p95 / max | queued → первый commit median / p95 / max |
| --- | --- | --- | --- | --- | --- |
| `Cinecycles-IPR-32324-131411781.csv` | 205.20 с | 57 | 295 / 220 | 45.17 / 60.68 / 62.14 мс, n=56 | 164.15 / 648.93 / 1034.64 мс, n=54 |
| `Cinecycles-IPR-32324-131087937.csv` | 216.10 с | 94 | 304 / 196 | 45.13 / 47.20 / 70.15 мс, n=92 | 149.10 / 583.02 / 1321.59 мс, n=76 |

Кадр имеется не у каждой отправленной ревизии: latest-wins/отмена допускают
пропуск промежуточной. Это не PASS свежести конкретного материала: времени ручной
правки и его ID/graph stamp в старом CSV нет. Из чисел нельзя вывести, что capture
не задерживался перед delta_queued. Исправления .37 не измерены в host.

## Что нашлось в пяти папках

Инвентарь `work/uv_camera37/collection_inventory.json` исключает dependencies/.venv.
В C4D_Script доступен один pypv; в C4D_Script_2 доступны каталоги без файлов.
Поэтому их названия не выдаются за изученные реализации. C4D_Script_3: 266 py,
C4D_Script_4: 117 py; читались релевантные материалам/координатам файлы.

- `C4D_Script_3/CV-ConvertToPBR/ConvertToPBR.py`: публичные ReflectionLayer.GetDataID,
  active/diffuse классификация, Color ↔ Reflectance. Это native канал-конвертер,
  не перевод произвольного RS graph. Шаблоны с TODO о владении шейдеров не копировать.
- `C4D_Plugins/TexToMatO_10.2/Salad/utils/{texture_helper,material_maker}.py`:
  поиск ролей карт, Raw для data, готовые renderer helpers и отдельное handling
  normal/bump. Локальная лицензия исходников не установлена; код не копировался.
  Автовыбор первого кандидата и игнорирование bump при наличии normal не перенесены.
- `C4D_Script_{3,4}/AR_Scripts_*/Node Tools/AR_NodeTexPSR.py`: controls координат,
  старый RS/Xpresso API; не универсальный material translator.
- Sketchfab importer `sketchfab/import_gltf.py`: присваивает исходные glTF UVW,
  native Material Tags; это согласуется с конкретной imported сценой, не доказывает
  автоматически конвенцию изображения для любого render API.
- `Poliigon Material Converter` в коллекции содержит доступный version.ini;
  RedshiftWrapper/__init__.py пуст. Pypv/xdl64/архивы не запускались, не вскрывались
  и не объявляются доступными исходниками. Ранее изученный MatConverters сохранён.

База реализации — публичный SDK, существующие LuxC4D routines и готовые Cycles
Mapping/NormalMap/Bump/ImageManager. Никаких сторонних пакетов не установлено;
Hydra H0 no-go не пересматривался.

## Остаётся ручная приёмка после разрешённой сборки

- [ ] Editor Perspective именно hidden RS camera: первый Start и движение; native
  Camera и явный Final Camera/Stage; ortho выдаёт конкретное сообщение.
- [ ] F: Tiles V=+1, Offset/Length, intentional negative Tiles, Clip, named UV/local
  Context и normal/bump на зеркальной геометрии; нет двойной компенсации.
- [ ] Создать B/C во время IPR, назначить, Add graph в старую карточку, изменить
  ноду, Undo/Redo назначения/удаления; обновление без Reload.
- [ ] Повторный Draw без правок не создаёт ревизию; материал/камера не пересылают
  вершины/нормали; отдельная крупная сцена для стоимости recovery-аудита.
- [ ] Converter Analyze/Convert: опция выключена/включена, ambiguous filenames,
  asset name, five maps Monstera, Normal+Bump, все исходные файлы остаются в копии.

Сборка, тесты, converter command, UI/render проверки не выполнялись. Пользователь
проверяет визуально. Установка .37 требует отдельной сборки по разрешению; текущая
открытая сцена и установленная .36 не изменены. P0 стабильности .30/.33 остаётся открытым.
