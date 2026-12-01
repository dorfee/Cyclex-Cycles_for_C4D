# Текущее состояние — 2026-11-11

## Проекции тега в шейдере (HV7) — 2026-12-01, только исходники, не собрано

- Spherical, Cylindrical, Flat, Cubic, Frontal, Shrink Wrapping считаются на точке шейдинга (`worker/projection_nodes.inc`);
  формулы `ShdProjectPoint` из SDK сверены с `GenerateUVW` в C4D 2026.4 (180 точек на тип, расхождение только u=0/1 на шве).
  Смещение вокруг шва, Frontal и рендер численно не сверены. Spatial и Camera Mapping по-прежнему маджента.
- Ось (`ProjectionAxis`): своя cache-цепочка объекта — локальная, меш разделяется; тег на генераторе или его родителях —
  мировая (binding v3, слово 20): одна проекция на все клоны Instance и Multi-Instance без меша на клон. Движение такого
  владельца пересобирает шейдер. Тег внутри вложенного кэша — прежний меш на размещение.
- Cubic с локальной осью — прежний GenerateUVW; с мировой — шейдер. Tangent Normal Map получает касательные проекции.
- Motion-проход больше не сбрасывает ось тега внутри кэша в единичную.
- Hair/Fur: материал родителя не наследуется; Hair Material не читается как поверхность (было предупреждение и перечитывание
  раз в 2 с); выключенный Hair, Fur или генератор кривых не рендерится. Сборка 222756: выключенный Hair рендерился (пользователь).

## Fur и Hair: укладка Cinema — 2026-12-01, собрано `local-20261201-222756-146`, в Cinema не проверено

- Причина потери цвета (агент, MCP Final на копии Hairstyle Man, сборка 222756, Hair Render убран): с тегом man на родителе Men Mesh волосы серые, без тега при красном градиенте красные. Значит GetColor и шейдер прядей работают, цвет терялся из-за наследования материала родителя (исправлено в исходниках, не собрано). Ранние прогоны того же документа с тегом давали цветные волосы; причина этого различия не установлена.
- Hair (исходники, не собрано): толщина и назначение — из `HairMaterialData`, которое вернул сам `GenerateHair`; цвет — из `InitMaterials` (шейдеры инициализированы для рендера). Fur — прежний путь.
- Hairs > Cloning (исходники, не собрано): без Set Roots Cinema 2026.4 отдаёт клонам корневую UV (0,0); клон k*base+i берёт UV исходной пряди i (проверено чтением GenerateHair, Clone 0..3). Display = Hair Polygons геометрии в кэше не создаёт (пустой Null).
- Проверено агентом в C4D 2026.4 (Python, временный документ): `GenerateHair` без `NO_MATERIAL` применяет каналы Hair Material (frizz: сдвинуто 1400 из 1600 точек, корни на месте); скрытый Hair на копии сетки даёт 100 000 прядей с укладкой за 39 мс. `InitMaterials`/`ApplyMaterials`/`GetThickness`/`GetColor` в Python недоступны и не проверялись.
- Hair: геометрия с каналами материала; толщина и цвет — `HairMaterialData` (вариация, кривые, шейдеры), иначе прежнее приближение. Прозрачность и назначение цвета по тегам — прежние.
- Fur: `FurGeometry` строит пряди скрытым Hair в отдельном документе (корни и Hair Material — Cinema). Length Variation, Randomize, Comb, Density (только vertex map) — приближение с предупреждением. Несколько мешей в источнике: растёт на первом.
- Hair и Fur рендерятся без Cyclex Object tag; ошибка одного объекта — предупреждение, а не остановка. Без материала Cyclex — Principled Hair (Chiang) с цветом прядей, прозрачность через Mix.
- Лимиты Curves: 4 194 304 пряди, 16 777 216 ключей, 512 МиБ (было 262 144 / 1 048 576 / 64 МиБ). Plugin и worker парой.
- Не сделано: Fur > Comb/Density шейдером, текстуры Hair Material, зависящие от объектов сцены, motion blur прядей, Feathers.

## Тяжёлые Cloner и движение камеры — 2026-12-01, собрано (192654-003), проверено пользователем частично

- `SurfaceNode` искал поверхность линейным перебором строк-путей (O(N²) по клонам). Теперь курсор порядка обхода и `Root::surfaceLookup`.
- Поля Object повторяющихся клонов ставятся в очередь только при изменении (`Surface::objectState`).
- Mailbox отправляет по списку изменённых слотов, а не просмотром всей таблицы; протокол прежний.
- Worker: дельта только из полей Camera пропускает полную валидацию модели и обход сущностей (`Model::cameraOnly`, `SyncCamera`). Копия словаря полей модели на каждую дельту осталась.
- `PollMotion`: анимированные и недавно изменённые корни — по кругу под бюджетом 4 мс и с учётом политик Live Update; выбранные объекты без ограничений.
- Отключение денойза при движении отклонено: меняется kernel_features, Cycles заново вызывает load_kernels.
- Проверить: сцены local/research/d2 D–G (make_heavy_scenes.py, trace_cmp.py), удаление/добавление клонов, Undo, видимость и материал клона, reload, отмена во время отправки, рост таблицы слотов (>196 тыс. полей), камера вместе с правкой объекта, Validate, Final. Тесты shared и сборка не запускались.
- Замер «до» (C4D 2026.4, сборка 154428-084, 20k_cloner.c4d: Cloner Multi-Instance 20 000 × 39 тыс. треугольников, трассы в local/research/d2/traces): главный поток стоял 149 из 150 с, обход ~1,8–2,3 с на каждый опрос (пики до 7,5 с), в т.ч. при движении одной камеры с выделенным Cloner; initial snapshot 5,2 с; worker: первая валидация 6,8 с, дельта из одного поля камеры — ~60–80 мс Apply и ~60–80 мс Sync.
- Добавлено по замеру: `LargeRootStamp` (корень > 256 поверхностей не обходится в движении, пока не изменились кэш, владельцы, матрица, время); страховочный аудит дорогого корня не чаще 20 × его стоимость, максимум 15 с; общий меш инстансов проверяется в worker один раз; короткий путь worker также для пустой дельты (смена качества).
- Риск: изменение клонов без роста dirty-счётчиков кэша или владельцев покажется только на аудите, до 15 с.
- Тот же Cloner в режиме Instance: захват 613 с, затем «Initial state publication did not finish» (причина отказа не установлена; предположительно память: одинаковые меши не объединяются). Не исправлено.
- Замер «после» (сборка 185601-237, та же сцена, трасса 30564-31253781): захват 5,24 → 0,14 с; остановки главного потока > 0,5 с: 51 → 5 (максимум 3,5 с); дельт 6 → 52, показов кадра 23 → 188; валидация в worker 6,8 с → ~0,05 с; дельта камеры до ACK ~140 → 30–80 мс (копия словаря полей). Пользователь: Multi-Instance по скорости годится. Правки Seed/материала/видимости отдельно не подтверждены.
- Исходники после замера, не собрано: прогресс чтения сцены в строке состояния Cinema (> 0,5 с; объект, меши, МБ, полоса), Esc отменяет, ранний отказ при нехватке памяти (`LoadTick`), спиннер до первого кадра (`UpdateLoadStatus`). Один `Exporter.Do` не прерывается; клон документа и ExecutePasses без прогресса и отмены. Проверить: Cloner Instance 20k — Esc на старте и при переключении режима в живом IPR, отказ по памяти, Esc в другом приложении не отменяет, строка состояния очищается.
- Сборка 192654-003 (C4D 2026.4, трасса 24912-32448765): отмена Esc сработала в живом IPR через 8,8 с чтения, причина записана. Не подтверждены: отказ по памяти, очистка строки состояния, Esc в другом приложении.
- Исходники, не собрано: Motion Resolution = Automatic (значение 2, по умолчанию; команда 1987654392). Mailbox меряет время от ACK до первого кадра ревизии только с камерой, цель 30 мс (мёртвая зона 18–45), сторона 128–1280 шагом 64. Progressive и Full прежние; сохранённое 0 остаётся Progressive. Проверить: лёгкая и тяжёлая сцена, нет скачков размера, регион, Denoise, вьюпорт, прежние режимы.
- Коммит 306a772. После него только исходники, не собрано:
  - 1в: Object field 11 (`kArrayField`) — массив матриц. Multi-Instance в IPR читает источник один раз, остальные размещения уходят одним полем на поверхность (`MultiInstance`, `Copies`); вложенные инстансы перемножаются, лимит 1 млн. Final и нативные мировые проекции (`perPlacement`) — по-прежнему по объекту на клон. Plugin и worker только парой: старый worker отклонит поле.
  - 2 (внутри одного генератора, только IPR): клоны режима Instance с одинаковыми мешем, тегами и материалом делят один меш (`MeshContentKey`, 64-битный хеш без побайтовой сверки). Между разными объектами не объединяется. Validate на таких сценах расходится с независимым захватом.
  - 4 частично: треугольники, нормали и упаковка меша параллельно, быстрые локальные хеши. `CreatePhongNormals` и запись в worker однопоточные; замера деформации нет.
- Сборка 194851-493 (1в, 2, 4, 5), проверка пользователем в C4D 2026.4: Multi-Instance (клоны, камера, Seed, число клонов, нулевой масштаб, материал/видимость/Undo) — ок; адаптивное разрешение — ок. Пункт 8 (свет внутри Cloner) отмечен как ок. Flat на Cloner — ожидаемое поведение уточняется. Вложенный Cloner с Flat на внутреннем — маджента UnresolvedAxis.
- Собрано `local-20261201-222756-146`, не проверено: ось тега внутри кэша берётся из обхода (`cacheWorld`); материал UVW на Cloner больше не отключает общую геометрию (`worldDependent` только для проекций). Остаток — TODO HV1–HV10.

## Scene Converter: цель Standard Render — 2026-12-01, только исходники, не собрано

- Третий Target в диалоге, `material_converter_standard.inc`. Материалы Cyclex (Surface, Image, Color Ramp, Ramp, Normal/Bump) и остальные через общий reader становятся новыми классическими материалами; RS камеры/лампы/Dome — Cinema Camera/Light/Sky, Cyclex Object tag — Compositing tag (Visibility). Renderer Standard, Auto Light OFF, один Undo.
- In place заменяет материалы новыми: после RemoveGraph бывший node-материал не принимает каналы и shader links (наблюдалось через MCP в C4D 2026.4, рендер чёрный).
- Не переносятся (пишется в отчёт): displacement, UV Context, coat/sheen/SSS, Color Adjust, экспозиция/bokeh RS камеры, значения Light/Camera tags; яркость ламп приближённая. Undo не возвращает внешние ссылки на заменённые камеры/лампы.
- Двойной список Result при Advanced: `ResultLabels()` пересоздавал radio children, удалён; подпись первого режима общая для всех Target.
- Проверить: Advanced/Report без удвоения; три режима Result на сцене Cyclex и RS, параллельная камера с геометрией позади неё, Undo/Redo, откат при ошибке.

## Отсутствующий asset останавливал IPR — 2026-12-01, только исходники, не собрано

- Журнал (сборка 145330-916, CyclexV5.c4d): asset file_HvML... (Flakes34sq.jpg) десятки раз дал предупреждение «Image asset not found», затем «No asset found for Url [asset_scheme.cpp(156)]» остановил IPR, повторный Start отказал на initial capture.
- `ResolveImagePath`: мягкими считались только IoError, IllegalArgument и FunctionNotImplemented. Теперь любой отказ ресурса, кроме OutOfMemory, — предупреждение и константа входа. Класс исходной ошибки Maxon не установлен.
- Проверить: CyclexV5.c4d стартует и работает дольше нескольких минут, предупреждение видно, Reload, Picture Viewer.

## Cyclex > Add — 2026-12-01, только исходники, не собрано

- Подменю Tags в главном меню Cyclex заменено на Add: Camera, Area, Spot, Sun, Sun and Sky, Dome (команды 1987654411–416), затем три команды тегов (переименованы в Add Object/Light/Camera tag, ID прежние). Создание вынесено из окна IPR в `AddCyclexObject` (tags.cpp, scene_objects.h), окно и меню используют одну функцию.
- Панель создания Cinema: в публичном SDK не найдено регистрации объектов под свой рендер (есть только `CreateMaterialWithDataDelegates` для материалов). Команды можно вынести на палитру вручную.
- Проверить: все шесть объектов с тегом, один Undo, положение камеры, меню окна IPR Add, меню Object Manager > Tags > Cyclex.

## Cycles IPR (test) удалён — 2026-12-01, только исходники, не собрано

- По поручению пользователя удалены `preview_test.inc`, команда 1987654360 (ID не переиспользовать), пункт меню, маршрутизация двух панелей. Cyclex IPR — единственное окно.
- macOS теперь собирает Cyclex IPR (`preview_legacy.inc`) вместо тестового окна; сборки и проверки на Mac нет. Viewport IPR и editor probe там не регистрируются.
- Прежние упоминания окна ниже — история.
- Проверить: меню Cyclex, layout с сохранённым тестовым окном, Final останавливает IPR, закрытие Cinema.

## IPR region: рамка и границы тайла — 2026-12-01, только исходники, не собрано

- Пользователь (worker 20261201-135136-259): рамка рисуется зеркально; любой регион → «Invalid output tile bounds».
- Worker: `FrameOutput` вычитал положение региона из `Tile::offset`, но Cycles отдаёт смещение внутри буфера (tile.x + window_x, без full_x/full_y). Вычитание убрано; та же строка обслуживает тайлы Team Render single frame. Текст ошибки содержит числа.
- Окно IPR: рамка и панорамирование (СКМ/ПКМ) идут по абсолютной позиции курсора, без знака дельт MouseDrag.
- Вьюпорт: место картинки берётся из региона показанного кадра, а не новой сессии.
- Проверить: 4 угла и центр, движение камеры (низкое разрешение) и полный кадр — регион стоит на месте, регион внутри региона, сброс, zoom/pan, Escape, AOV и Denoise, регион + вьюпорт, Team Render single frame.

## Меню Cyclex IPR на панели вьюпорта — 2026-12-01, только исходники, не собрано

- `GetMenuResource("M_VIEW_WINDOW")` (имя из c4d_m_viewwindow.res, одинаково в 2026 и 2027), подменю после Panel; только Windows. Команды 1987654377–391 (`ViewportIprAction`, `viewport_ipr.inc`): Pause, Reload, Stop, Final Quality, Denoise, Clay, Channel, Navigation Resolution, Copy; плюс Picture Viewer, окно IPR, Render Settings, Feedback.
- Final Quality, Denoise и Navigation пишутся в Cyclex Render Settings с Undo и доступны без запущенного IPR; остальное — при активной сессии.
- Проверить: меню видно во всех видах, галочки и доступность, работа с окном IPR и без него, Undo, Stop в обоих режимах, Pause в headless, смена документа, повторное перестроение меню без дублей.

## Задержка IPR (Viewport): камера и позиция — 2026-12-01, собрано (worker 20261201-133035-519), проверено пользователем частично

- Трассы Cyclex-IPR-25420-{9432375,9464875} (мышь зажата): дельта раз в 157 мс p50, observe → bitmap_commit p50 127/139 мс, рендер ревизии 14–19 мс.
- Mailbox: пауза 150 мс между ревизиями заменена на 10 мс после первого кадра; защита первого кадра (750 мс / 3 с) сохранена.
- Камера и матрицы: 80 → 10 мс (Draw); выбранные объекты, владельцы и дети 10–80 мс по измеренной стоимости корня; полный обход и данные/графы 80 мс.
- `platform::Waiter` (событие + high-resolution timer) вместо Sleep(5) в worker, клиенте и mailbox.
- Готовый кадр показывается по SpecialEvent; бюджет показа 2 мс/100 мс → 6 мс/33 мс при вводе.
- Вьюпорт берёт float из общего цветового прохода, без 8 бит и второй копии.
- Риск: Cycles прерывается чаще (S1, S2). Доставка SpecialEvent при модальном перетаскивании не проверена. Политики On Release / Manual по-прежнему не действуют в PollMotion.
- Тест PresentationBudget обновлён, не запускался. Проверить: повтор той же трассы, отмена/Stop/закрытие, тяжёлая сцена, цвет вьюпорта на сетке.
- Трассы Cyclex-IPR-14160-{11331281,11418484,11499000} (сборка 133035-519): дельта раз в ~31 мс p50 (было 157), q→ack 4 мс, q→frame 16–21 мс (было 47). Камера → показ при непрерывном ПКМ: p50 61 мс, p90 92; при старте или после паузы >300 мс: p50 150, p90 172 (n=6).
- Пользователь: стало гораздо лучше; камера ещё подтормаживает, особенно Alt+ПКМ; Null с детьми и тяжёлый Cloner — норм; Stop, закрытие и смена документа во время движения — норм; цвет вьюпорта не проверен.
- Причина задержки старта (по трассам): переход в полное разрешение через 300 мс неподвижности и незавершённый полный кадр (рендер, копии, цвет 93–104 мс).
- Исходники 2026-12-01, не собрано: при зажатой кнопке полное качество через 1500 мс вместо 300 (`Mailbox::SetHeld`); worker читает команды раньше публикации кадра и не копирует кадр отменённой ревизии, если её первый кадр уже есть; клиент пропускает промежуточный полный кадр, если ждёт новая сцена; движение камеры прерывает цвет уже полученных полных кадров (`DropFullFrames`).
- Проверить: короткие повторные протягивания Alt+ПКМ, пауза с зажатой кнопкой (через 1,5 с полное качество), отпускание (через 0,3 с), правка Look на неподвижном кадре, последний кадр доходит до конца, тяжёлая сцена.

## VP1: прототип Cyclex IPR (Viewport) — 2026-12-01

- Сборка local-20261201-121018-101 (`4db5950`) в C4D 2026.4. Пользователь: команда, ресайз, выключение, выбор/перемещение — ок; слои — видно то же, что у Redshift. Кадр IPR не проверялся.
- Агент (PrintWindow, 2015×1134): рамка и шахматка 1:1 без смещения — PASS; цвет — FAIL: серый до ~200 точен (±1), выше срезан на 208 (ACES 1.0 SDR).
- Сборка 20261201-123927-597 (OCIO_VIEW_TO_RENDERING → float): цвет FAIL — вьюпорт показал записанные в текстуру числа без view transform (128 → 78, 192 → 191). Float-значения проходят без изменений.
- Сборка 20261201-124546-975 (8 бит без HUD-флагов): цвет FAIL, замер как у 121018-101 (белый 208) — срез даёт сама 8-битная текстура, не флаги; механизм внутри Cinema не установлен.
- Сборка 20261201-124946-107 (float-текстура с экранными значениями v/255, без view/inverse transform): цвет PASS на сетке в C4D 2026.4 (OCIO ACES 1.0 SDR) — серый, G, B ±1 на всём диапазоне, R до ±3, белый 255, шахматка 1:1. Выключение при смене документа — ок (пользователь). Нижняя строка рамки 222 вместо 255 (причина не установлена). Не проверено: кадр IPR, документ без OCIO, другой view transform, скорость.
- Исходники, не собрано: Cyclex > Cyclex IPR (Viewport) (1987654375, pump 1987654376, только Windows) сам запускает IPR без окна Cyclex IPR; размер кадра = safe frame Render View в пикселях (Preview scale и размер Render Settings не используются; при регионе, pixel aspect ≠ 1 и > 16 Мп — прежний размер). Значения полей без окна берутся из Render Settings, таймер даёт pump. Закрытие окна при включённом режиме не останавливает IPR, окно можно открыть поверх идущей сессии. Выключение и смена документа останавливают IPR, если окна нет. Тестовая сетка убрана: без кадра виден обычный вьюпорт. `viewport_ipr.inc`, `preview_legacy.inc`; Draw не читает сцену, состояние не сохраняется.
- Проверить: старт без окна, кадр 1:1 и совпадение с геометрией, ресайз, открытие/закрытие окна, Stop, смена документа, Final во время IPR, регион, плавность.

## Приёмка сборки local-20261127-174320-277 и правки после неё — 2026-11-27

- Пользователь в host: Vertex Color / Vertex Map (Attribute, Color Attribute) работают, кроме пустого имени; шейдербол Aixterior Rock, Wireframe, ноды Displacement, маджента на подразбиваемом меше с UV, Connect без детей (Final), шарики материалов — ок. Cyclex Sun & Sky работает, но подтормаживает. Не всё: превью части нод в Node Editor, эффекты Hair tag, цвет частиц, fisheye; Dicing Rate «вроде не работает».
- Исходники, не собрано:
  - пустое имя у Attribute (раньше только у Color Attribute) берёт первый Vertex Color (`worker/delta_scene.h`, алиас `kDefaultColorAttribute`); статическая причина отказа у Color Attribute не найдена;
  - Material Output > Displacement Method по умолчанию Both (JSON ноды и fallback захвата);
  - смена Offscreen Dicing Scale пересобирает подразбиение (`DicingSettingsChanged`);
  - Scene Converter вешает Cyclex Object tag на каждый Pyro Output без тега (отчёт `[PYRO]`);
  - **порядок вершин треугольников:** экспорт отдавал (a,c,b), как LuxC4D, но без его смены осей, поэтому все грани в Cycles были обратными (SD_BACKFACING): Fresnel, Layer Weight, Glass и спекуляр Principled брали 1/IOR с резкой границей полного внутреннего отражения (наблюдение пользователя: «Fresnel — очень жёсткие границы»). Теперь (a,b,c), с зеркальной матрицей (a,c,b) (`scene_export.cpp`); подразбиение восстанавливает квады по углам, его комментарий теперь совпадает. Проверить: Fresnel/Layer Weight мягкие, как в Blender; Geometry > Backfacing = 0 снаружи; Glass; Displacement с положительной высотой идёт наружу; normal map; зеркальные объекты (scale −1); Principled-блики без жёстких колец;
  - Ramp без подключённых входов в 174320-277 давал мадженту (наблюдение пользователя); статической причины в ветке градиента не нашлось. Переключатель упрощён: Alt Input подключён → красится он, нет → градиент; чтение Source больше не может отклонить материал (Auto при любом другом значении). Если маджента останется — нужна строка причины из консоли Cinema;
  - превью Fresnel и Layer Weight в Node Editor — сфера анфас (только превью ноды, во вьюпорте как раньше);
  - превью в Node Editor: HSV, Bright/Contrast, Gamma, Invert, Map Range, Clamp, Separate/Combine Color — формулы SVM в `material_viewport.inc` (заодно и вьюпорт); список поддерживаемых превью расширен на Separate/Combine XYZ, Mapping, UV Map, Texture Coordinate, Triplanar.

## Cyclex IPR — основной; Ramp Alt Input — 2026-11-27

- Решение пользователя: Cyclex IPR (`preview_legacy.inc`) — основное окно, Cycles IPR (test) позже удаляется. UI-правки идут в Cyclex IPR.
- Сборка с aa116e5 + правкой ширины проверена пользователем в host: Ramp с картинкой в Alt Input работает; иконка меню есть; панель Color / Output / AOV растягивается по высоте; ширина Color / Output без горизонтального скролла; Processing — строки со значениями, следуют переключателям; список масштаба в шапке связан с Render > Preview scale.
- Шапка: кнопка Render Final frame (`kFinalFrame=2098`, иконка 12099, `FinalFrameThread` → RenderDocument на клоне; Copy копирует Final-кадр, Play возвращает IPR). После 1:1 — Full/1/2/1/4/1/8 (`kScaleBar=2099`) ⇄ `kScale`/`CC_PREVIEW_SCALE`.
- Иконка меню Cyclex IPR = cyclex_object.png (`LoadCyclexObjectIcon`).
- Color / Output > Processing: группа `ProcessingGroup=3918`, STATICTEXT `StageRows=3920..3925` (Input, Corrections, View, Display, Channels, Layers), значения из `GetDParameter` (`StageText`/`CorrectionsList`).
- Панель Attribute Manager: группы 135/140/186 `BFV_SCALEFIT`, мин. высота 200; вкладки — цвета `COLOR_QUICKTAB_*`; подписи Color / Output, Processing, AOV сокращены; стартовая ширина панели 320.
- Ramp: константа Alt Input читается только без провода (иначе `GetEffectivePortValue` отклонял материал → маджента).
- Исходники после проверки, не собрано: (1) Final frame — клик → Picture Viewer, Shift+клик → в окно IPR (по просьбе пользователя наоборот). (2) Цвета Final-кадра в окне IPR были неверные: OCIO-документ отдавал в 8-bit bitmap сырые значения render space; теперь `RDATA_BAKE_OCIO_VIEW_TRANSFORM_RENDER=true` в rdata RenderDocument — view transform запекается, как в Picture Viewer. Не проверено, нет ли двойного преобразования. В тестовом окне та же ошибка не исправлялась. (3) Подписи «IPR only» (Noise threshold, Preview scale, Interactive …) больше не обрезаются: ширина `label` по тексту вместо фиксированных 92 px.

## Конвертер RS: группы, Triplanar, Displacement, Invert/Range — 2026-11-26, только исходники, не собрано
- Повод: ассеты Maxon (Untitled 2: Soap, Sandstonewall) — ноды в группах
  `triplanar mix 2.2`/`settings`; ридер не входил в группы → `ambiguous/no linked input`,
  base_color константа, картинки висят отдельно.
- `material_reader_rs.inc`: `RsResolve/RsSource` проходят выход группы → нода внутри,
  вход группы → нода снаружи, `net.maxon.node.type`/`reroute` насквозь; несоединённый
  вход группы = её значение (`RsConstant`). `RsNumber` сворачивает константные
  div/mul/add/sub/inv/range (Scale = 1/Size, радианы → градусы в группе settings).
- Новые ноды: `rscolormix` (Mix; 0/1 выбирает вход), `rsmathinv` (1−x),
  `rsmathrange` (Multiply/Offset; clamp вне 0..1 — предупреждение), RS TriPlanar →
  Cyclex Triplanar (expression kind 10: same/blend/curve/scale/offset/rotation,
  World/Object; Reference → Object и явный World Space Unit — предупреждение).
- RS Output.Displacement (Height Field) → Cyclex Displacement: remap свёрнут в
  Midlevel/Scale, method Both; Vector-карта — предупреждение. Portable (IPR без
  конвертации) строит то же: `TriplanarCore` вынесен из `VisitTriplanar`.
- RS Object tag: Geometry override + Tessellation → Cyclex Subdivision (Smooth →
  Catmull-Clark, Screen Space → pixel dicing = Min Edge Length, иначе object rate).
- Сборка 1943 (установлена пользователем), Untitled 2 переконвертирован: группы,
  Triplanar и Displacement (method Both) подключены. Aixterior Rock → маджента
  `Material exceeds 255 translated nodes` (5 Triplanar × ~55 нод). Исправление
  (не собрано): `TriplanarCore` переиспользует проекцию с одинаковыми настройками
  (`GraphCapture::triplanarFrames`), каждая Triplanar добавляет лишь картинки осей и 2 Mix.
  Soap: displacement 0.06 см на сфере R=100 см — визуально незаметен (так задано в ассете).
  Агент через MCP: тестовая сфера с Subdivision + Displacement 20 см рендерится с рельефом.
- Конвертер: галочка «Subdivide displacement objects» (Scene, по умолчанию ON). Объектам,
  у которых Material Tag ссылается на сконвертированный материал с displacement:
  новый Cyclex Object tag с Subdivision Linear (pixel dicing 1); существующий тег с
  Subdivision None → Linear (в той же Undo); RS-тег с тесселяцией сохраняет свою.
  Только исходники, не собрано.
- Нода Wireframe [Cyclex] (Input, MaterialNodes=13, worker сообщает 13): native
  WireframeNode, Size в см (или px), Pixel Size, выход Fac. Только исходники, не собрано.
- Партия MaterialNodes=13 (только исходники, не собрано): HSV, Bright/Contrast, Gamma,
  Invert, Map Range, Clamp, Separate/Combine Color, AO, Bevel, Diffuse, Glossy, Holdout
  (wire 63..75) + UI-ноды для существующих типов: Texture Coordinate, Separate/Combine
  XYZ, Vector Transform, Mapping, UV Map, Emission, Add Shader. Выходы с тем же id, что
  и вход, названы `out_color`/`out_vector`/`out_normal`. JSON — `tools/nodes_batch13.py`
  (Haiku), контракт — reference/materials.md; остальные ноды — TODO N14.
- Vertex Color / Vertex Map (MaterialNodes=14, worker `MeshAttributes=1`; только исходники,
  не собрано): плагин шлёт Mesh field 8 — именованные per-corner атрибуты по
  triangleSources (Vertex Color RGBA per-point и per-polygon, Vertex Map float); worker
  создаёт `attributes` TypeRGBA/TypeFloat CORNER (+ `subd_attributes` при подразбиении)
  и алиас `cinecycles_vertex_color` для первого Vertex Color. Ноды Attribute (Color/
  Vector/Fac/Alpha) и Color Attribute (Color/Alpha) = ccl::AttributeNode по имени тега;
  во вьюпорте белые. Значения тега без цветового преобразования.
- Шейдербол Aixterior Rock чёрный: worker отклонял транзакцию `Stale or unknown material
  socket delta`. Диагностика (`scene_delta_model.h`, сборка 2255) показала
  `node=2 socket=1 type=37(GeometryInfo) value_type=Color3 0,0,0` — это поле Emission
  нейтрального legacy-дескриптора (пока грузится картинка), оставшееся в той же
  транзакции рядом с настоящим графом. Фикс (не собран): `CommitMaterial` удаляет
  несброшенные graph/socket-поля того же материала перед новым черновиком.
- Вьюпорт: Triplanar давал белый объект (Snapshot отвергает MappingTyped/VectorTransform —
  в UV-запекании нет позиции/нормали). Фикс (не собран): при `viewport` TriplanarCore
  отдаёт вход X по UV материал-тега; Cycles считает настоящую проекцию.
- Triplanar 1:1 с RS **не проверен**: RS в C4D 2027 не рендерит (лог: Maxon App
  2024.1.1 < 2024.5, `No devices available`). Сцена сравнения:
  `local/triplanar-compare/TriplanarCompare.c4d` (куб+сфера, `tri_uv.png`, CamA/CamB);
  Cyclex-рендер CamA сделан агентом, RS — нет.

## G3b: маджента на подразбиваемом меше с UV — 2026-11-26, только исходники, не собрано
- Пользователь: `Sponge 1 Blue - 12 cm Disp 1 mm` на Extrude с Cyclex Object
  (Subdivision Linear) — маджента. Журнал: `MissingUv`, `attribute_absent`,
  при этом `attributes=[cinecycles_uv_0]`.
- Причина: у подразбиваемого меша UV лежат в `subd_attributes`, а проверка
  привязки (`delta_scene.h`) искала только в `mesh->attributes`.
- Исправление: `HasUv` смотрит в оба набора. Подсказка Cyclex Object разбита на 3 строки.

## Сборка local-20261126-170959-161 (All) — 2026-11-26, установлено агентом, не проверено
- Включает фикс пустого генератора (ниже) и G3b. Прошлая сборка падала на LNK1107:
  `opensubdiv/*.lib` были LFS-указателями; скачаны `git lfs pull`, `prepare_cycles.ps1`
  теперь тянет `openvdb/**` и `opensubdiv/**`.

## Final: пустой генератор вешал Preparing — 2026-11-26, собрано, не установлено
- Наблюдение пользователя (Lines_0002.c4d): Final висит на Preparing ~120 с, затем
  `render.capture_timeout`, `geometry=1 path=Connect.1`; IPR рендерит нормально.
  Агент через MCP: `Connect.1` — Connect без детей, `GetCache()==None`.
- Причина: в `CheckRoot` offline-генератор без кэша держал `waitingCache` бесконечно,
  а render-копию между срезами захвата никто не пересчитывает — кэш не появится.
- Исправление (`scene_incremental.inc`): в Final после 1 с без кэша объект считается
  пустым, предупреждение `render.empty_generator`; IPR-путь (250 мс) без изменений.

## Ноды смещения и адаптивное подразбиение Cycles (G3b, MaterialNodes=12) — 2026-11-26, только исходники, не собрано

- Ноды категории Vector: Displacement [Cyclex] (Height, Midlevel, Scale см, Normal, Space Object/World) и
  Vector Displacement [Cyclex] (Vector, Midlevel, Scale см, Space Tangent/Object/World) → native
  `ccl::DisplacementNode`/`VectorDisplacementNode`. Material Output `displacement` стал векторным входом,
  порты Midlevel/Scale удалены; метод Bump/True/Both остался на Material Output и уходит в корень
  DisplacementOutput=61. Высота, подключённая прямо, получает Displacement по умолчанию. JSON нод —
  `tools/nodes_displacement.py` (бэкап build/backups/displacement-nodes). Worker объявляет `MaterialNodes=12`.
- Подразбиение: Object Tag → Subdivision (None/Simple/Catmull-Clark, Pixel/Object, Dicing Scale, Dicing Rate,
  Boundary/UV Smooth); Render Settings → Performance → Subdivision (Dicing Rate Final 1 / IPR 8 px,
  Offscreen Dicing Scale, Max Subdivisions). Wire Mesh field 7 (`shared/subdivision_wire.h`), worker
  `subdivision_scene.inc` собирает subd faces Cycles из треугольников; dicing camera = камера рендера.
  Подразбитый меш пересобирается при любом изменении своих входов и при правках материалов.
- Скрипты сборки Windows включают `WITH_CYCLES_OPENSUBDIV=ON` (рабочий кэш worker переконфигурируется один
  раз — долгая пересборка Cycles). macOS worker пока без OpenSubdiv.
- Shared-тесты Displacement переписаны под DisplacementOutput, не запускались. Сборки, установки и проверки
  в Cinema не было; Object Tag `[X] Subdivision / Displacement Override` убран.

## Процедурные текстуры Cycles (MaterialNodes=11) — 2026-11-25, только исходники, не собрано

- Новые ноды категории Texture: Checker, Wave, Magic, Brick, White Noise, Gabor Texture [Cyclex]
  (`org.cinecycles.node.checker/wave/magic/brick/white_noise/gabor`, wire 54–59) → native
  `ccl::*TextureNode` закреплённого Cycles. Noise и Voronoi получили полный набор Blender: Noise —
  1D–4D, W, Type (fBM/Multifractal/Hybrid/Ridged/Hetero Terrain), Offset, Gain; Voronoi — 1D–4D, W,
  Feature (F1/F2/Smooth F1/Distance to Edge/N-Sphere Radius), Metric (+Exponent), Smoothness,
  Normalize, выходы Position/W/Radius. Порты ресурса создаёт `tools/nodes_procedural_textures.py`
  (3 node DB JSON; блоки Noise/Voronoi переписаны, остальные ноды байт-в-байт; бэкап
  build/backups/procedural-textures). Названия нод: «Noise Texture [Cyclex]», «Voronoi Texture [Cyclex]».
- Wire: Noise 12, Voronoi 13 сокетов (старые индексы сохранены), уровень 11 для всех восьми; worker
  объявляет `MaterialNodes=11`, старый worker эти графы не получает. Brick Offset/Squash — свойства
  ноды (не связываются), Gabor Orientation 2D в ноде в градусах, в wire радианы. Vector без связи —
  UV тега + UV Context, как у Noise.
- Вьюпорт и превью нод: CPU-порт ядер (`material_viewport_noise.inc`) расширен на все режимы и
  новые ноды (обобщённый N-мерный шаблон с теми же хешами/формулами). Совпадение с IPR не проверено.
- Shared-тесты дополнены (`MaterialNodesLevel11Contract`), не запускались. Сборки, установки и
  проверки в Cinema не было.

## Падение Cinema по кнопке Project Color Management; имена Cyclex — 2026-11-19

- Сборка local-20261119-093529-304 (установлена пользователем): ACCESS_VIOLATION в c4d_base, главный поток,
  глубокая рекурсия GUI, кадров Cyclex нет; последний журнал — IPR применил профиль CyclexV2.c4d. Вероятная причина
  (не доказана): `ActiveObjectManager_SetObject(DOCUMENT, …)` из MSG_DESCRIPTION_COMMAND самого AM — SDK запрещает
  SetObject для режимов с hook. Теперь кнопка ставит в очередь главного потока только `ActiveObjectManager_SetMode(DOCUMENT)`.
- Видимые имена без «Cinecycles»: воркер `cyclex_worker(.exe)` (CMake OUTPUT_NAME, цель cinecycles_worker сохранена),
  журналы Temp `Cyclex-Feedback/IPR/state/reference/preview-*`, переменные `CYCLEX_WORKER_DIR`, `CYCLEX_VIEWPORT_TEXTURES`,
  ресурс описания `vpcyclex` (.h/.res/.str). Технические ID org.cinecycles.*, plugin IDs, namespace, макросы
  CINECYCLES_*, имена pipe/shared memory не менялись.

## Воркер только из папки плагина, пакет Cyclex-<версия> — 2026-11-19

- `ResolveWorkerFolder` (Windows/macOS): CINECYCLES_WORKER_DIR → `<плагин>/worker` → папка плагина (macOS ещё
  dev-раскладки checkout). Чтение/запись cinecycles.ini (`RememberWorkerFolder`) удалены; поле «Worker folder» и
  кнопка «...» убраны из Cyclex IPR и Cycles IPR (test); сообщения об отсутствии воркера просят переустановить папку.
- manual_build.ps1: пакет `build/manual/<run>/Cyclex-<yyyy.MM.dd-HHmm>/` с worker/ (runtime build/cycles-install +
  новый exe + openvdb.dll) и VERSION.txt. Синтаксис проверен разбором; сборка не запускалась.
- Текущая установка `…/Maxon Cinema 4D 2027_C7F976AA/plugins/Cyclex` воркера внутри не имеет (брала путь из ini):
  после установки нового плагина её нужно заменить папкой из пакета All.

## Шейдербол: относительные картинки — 2026-11-19, только исходники, не собрано

- Симптом (CyclexV2.c4d, материал BG): шар пурпурный. Image-ноды `relative:///bg_test_v04.png`, файлы лежат в
  `<проект>/tex/`. Шар рендерит клон материала внутри `res/preview/Shaderball.c4d`, и `ResolveImagePath` искал
  относительный путь от папки плагина. В IPR путь идёт от документа сцены, там всё было верно.
- Исправление: `SetBallImageDirectory()` на время `CaptureFinalScene` шара (worker_bridge.cpp, `CaptureBall`) передаёт
  папку документа-владельца (`task.Document()`); `ResolveImagePath` при неудаче от Shaderball.c4d пробует
  `GenerateTexturePath` от неё (папка проекта, `tex/`, пути текстур Cinema). Папка владельца входит в ключ кэша путей.
  Старый одиночный `RenderMaterialBall` не тронут (владелец там неизвестен).

## Look по умолчанию = Document — 2026-11-19, только исходники, не собрано

- Наблюдение: IPR писал в журнал `config=Redshift…config.ocio | view=ACES 1.0 SDR-video`, а проект — ACES 2.0
  SDR-video; штатный Save печёт вид проекта, отсюда разный тон IPR и файла.
- `presentation::Defaults()` теперь пустой config = Document (Project Settings); `SourceOf()` без значения → 0;
  DESC_DEFAULT меню OCIO config = 0. Сохранённые Render Settings с явным выбором (1 = Cinema/Redshift) не меняются.
- Кнопка «Project Color Management...» (`presentation::DocumentSettings=3917`) рядом с OCIO config, активна при
  Document: `ActiveObjectManager_SetObject(DOCUMENT, doc, OPEN, DOCUMENT_COLOR_MANAGEMENT)`.

## Save Here: путь File и тег EXR — 2026-11-19, собрано и установлено пользователем

- Пользователь подтвердил: Save Here пишет правильный цвет. Тег EXR и путь с подпапками агентом не проверялись.

- File: относительный путь с подпапками («ren/new-lines-test/new-lines-test») раскладывается по строке
  (`splitPath`), а не `Filename::GetDirectory()`, терявшим папку: файл идёт в `<проект>/ren/new-lines-test/
  new-lines-test_0000.png`. Подпись поля — просто «File». Набранное расширение отбрасывается.
- Тег EXR переехал из Color / Output в Save Here → File: `save_here::ExrTag=5017` («Tag EXR with its
  color space (chromaticities)», по умолчанию ON, активна при формате EXR). Кодировщик Cinema пишет EXR без тега
  пространства; `exr_tag.h` после записи добавляет атрибут `chromaticities` (ACEScg→AP1, ACES2065→AP0,
  Rec.2020, иначе Rec.709 по имени пространства пикселей) и сдвигает таблицу смещений; при любой
  неожиданности файл не трогается. Только Save Here. Нативный Cinema Save плагин не пишет и не правит.
- Наблюдение пользователя (Lines_0001_0000.exr/png): PNG непрозрачный, фон (34,22,54) + ICC sRGB, совпадает
  с After Effects; Chaos Player светлее; EXR без chromaticities. IPR заметно темнее. Причина разницы IPR/файл
  не установлена; подозрение — IPR по умолчанию берёт OCIO config «Cinema 4D / Redshift», а проект использует
  ACES 2.0 SDR-video (см. Configure: имя вью, которого нет в конфиге, заменяется первым). Не проверено.

## Отдельная Triplanar — 2026-11-16, только исходники

- Image Texture возвращена к прежним data/UI/локализациям; добавленные
  Projection/Blend удалены из её интерфейса и capture. Triplanar — отдельная
  нода: Image Texture.Color → Triplanar.Image X → материал. При Same Image OFF
  доступны отдельные Image Y/Z. Coordinate helpers требуют MaterialNodes=10.
- Исправлен пропуск регистрации Triplanar: в data _info добавлены classification
  node и существующий descriptionprocessor (как у Image/Ramp); EN/RU получили
  стандартный net.maxon.object.base.name = Triplanar [Cyclex]. Категория Texture
  хранится в GUI-описании, а не вместо data-регистрации.
- Triplanar разворачивается в штатный Cycles graph: одна текстура на все оси или
  отдельные X/Y/Z, Blend Amount/Curve, Scale/Offset/Rotation, World/Object/Reference,
  World Space Unit. Reference переключает объект Cinema и ручной frame.
  Объект задаётся уникальным именем: native object-link control в изученной базе
  нод/SDK не найден. Missing/duplicate/singular reference получает явную ошибку;
  его world matrix входит в stamp материала для обновления IPR.
- Node thumbnail иллюстрирует XY-плоскость; пространственный bake в обычный
  viewport отклоняется адресно. Это не подтверждение пространственной проекции
  на модели. Контракт — [materials](reference/materials.md).
- Два GPT-6 Luna агента помогали с wire/worker и JSON-ресурсами; проверка — чтение
  исходников/diff. Сборки, установка, тесты и рендер этой правки не запускались.


## Cycles IPR (test): клон Cyclex IPR, нативная панель — 2026-11-16, только исходники

- По поручению пользователя прежний Cyclex RenderView (Test) заменён клоном
  текущего Cyclex IPR с его native Attribute Manager-панелями. Имя тестовой
  команды/окна — Cycles IPR (test); command ID/RestoreLayout, route и раздельное
  владение backend сохранены. Основной Cyclex IPR этой правкой не менялся.
- Иконка команды берётся из того же cyclex_object.png через существующую
  RGB24 + alpha загрузку иконки тега Cyclex Object.
- Правая панель тестовой копии изначально скрыта; штатный BitmapButtonCustomGui
  размещён справа в menu line, доступен также View > Settings panel. Панель
  скрывается через публичный HideElement, с сохранением ширины splitter.
  Гистограмма остаётся внутри панели; разделы — нативный TabGroup, Color/Output
  и AOV используют DescriptionCustomGui. Скрытие не меняет render settings.
- Публичного API именно внутренней кнопки Node Editor в проверенном SDK нет:
  используется native control с системными стрелками, а не копия её внутренней
  команды/иконки. Подтверждена только структура исходников, не внешний вид в host.
- Сборка, установка, skill audit, UI/host/render и другие тесты не выполнялись.
  Приёмка — TODO I9; layout/Undo/параметры/гистограмма нуждаются в host-проверке.

## IPR Denoise: повторное включение и Follow scene edits — 2026-11-16, только исходники

- Пользователь: Final выключен, Denoise подсвечивается, изображение остаётся
  шумным. Чтением найден обрыв: при Follow scene edits OFF в worker отправлялась
  только Quality без render::Denoise; полный Render Settings delta не обновлялся.
  Состояние Follow scene edits в пользовательском запуске не установлено.
- В worker найден независимый обрыв повторного включения: Cycles Film при OFF
  понижает Combined до NOISY, а persistent IPR сохраняет этот Pass при ON.
  Worker теперь явно восстанавливает режим именованного Combined по effective
  Denoise на каждой ревизии через штатный Pass::set_mode. Cycles не изменялся.
- Добавлена отправка только effective IPR Render Settings независимо от слежения
  за сценой в обеих панелях. Используется прежний mailbox/ACK и повтор busy batch;
  геометрия, материалы и камера при этом не пересчитываются. На паузе обновление
  откладывается до Resume. Final-профиль и режим Final quality не изменены.
- Проверено чтением/diff; сборка, установка и runtime-проверки не выполнялись.
  Приёмка — TODO I8.

## Final: ожидание главного потока — 2026-11-16, собрано, не установлено

- В журнале LAMP_3line.c4d кадры 10/11 завершились result=0; следующая подготовка
  остановилась с render.main_thread через 1000 мс. Пользователь подтвердил:
  остановился только рендер, Cinema продолжила работать.
- Подготовлен retry OperationCancelledError от короткого main-thread запроса
  остановки IPR до общего лимита 120 с, пока Cinema/Maxon не отменили сам рендер.
  Настоящая отмена возвращает USERBREAK; другие ошибки SDK сохраняют исходный
  текст, исчерпание лимита получает render.main_thread_timeout. Worker не
  запускается до успешной остановки IPR и подготовки сцены.
- Исправление: commit 137c79d, отправлен в origin/win. Release All завершилась
  успешно: plugin local-20261116-142014-071 + worker local-worker-20261116-142014-071,
  пакет build/manual/20261116-142014-071-all (complete=true). Установка и тесты
  не выполнялись; runtime-исправление не подтверждено. Приёмка — TODO R1.

## IPR AOV в меню каналов RenderView и Cyclex IPR — 2026-11-13, собрано, не установлено, не проверено

- Сборка **local-20261113-002932-412** (build\manual\20261113-002932-412-all, BUILD OK All). Не установлена; тесты/рендер не запускались (по указанию пользователя).

- Включённые AOV (Render Settings > AOV Enabled + галочки пассов, только подключённые) появляются в меню каналов RenderView (Test) и Cyclex IPR после RGBA/RGB/Alpha и показываются в IPR. Контракт — [ipr](reference/ipr.md).
- Изменения: `shared/render_settings.h` (`kIprPassesField=4`, `ValidIprPasses`), `shared/scene_delta_model.h` (валидация поля), `worker/main.cpp` (kDepthFeature/want_depth для любого progressive клиента; маска IPR из поля 4; проверка размера кадра), клиент Windows/POSIX (AOV-callback до RGBA), `scene_incremental` (маска на сессию, одно поле в первой ревизии), `preview_display.h` (AOV-канал непрозрачный), `preview_test.inc` (плоскости в кадре, выбор плоскости, data-пассы без view, нормировка 1-канальных, меню, автоперезапуск IPR при смене набора).
- Перенесено и в «Cyclex IPR» (`preview_legacy.inc`, тот же код). Не сделано: per-pass Z Near/Far из Save Here в IPR не применяются (нормировка по кадру). Риски: нагрузка — каждый progressive-апдейт копирует все плоскости (много пассов × большое разрешение); кадр > kMaxFrameBytes даёт адресную ошибку worker.

## V2 объёмы (VDB/гриды) — 2026-11-12, установлено, Final проверен агентом через MCP

- **Проверка агентом (MCP, Final, сцена Hair + Volume Builder Fog с Figure, voxel 3 см):** объём рендерится формой фигуры (scratchpad vdb10.png). Найдено и исправлено по пути (сборки 222637 → 224225, worker без отладки — следующая):
  1. **Runtime-ядра не обновлялись:** `build\cycles-install\lib\kernel_sm_89.cubin.zst` был от 2025-10-21 (без NanoVDB) → любая VDB-текстура = IMAGE_MISSING (1,0,1) → однородный «серый бокс». Скопированы ядра из `build\cycles-optix\src\kernel\device\{cuda,optix}` (изменился только cubin); бэкап `build\backups\20261112-kernels-before-nanovdb`. **manual_build их не устанавливает — после пересборки ядер копировать вручную.**
  2. `VolumeSource` отбрасывал Volume Builder в корне сцены: Cinema ставит ему `BIT_CONTROLOBJECT`. Теперь исключаются только входы под генератором-родителем. Пустой кэш даёт предупреждение `volume.capture` вместо молчания.
  3. `VolumeInterface::GetWorldBoundingBox()` отдаёт **индексные** координаты; плагин переводит углы через `GetGridTransform()` → worker распознаёт Z-зеркало копии NanoVDB (было: объём на 5,3 м за сценой).
  4. Worker: объём шейдится вариантом материала только с Volume (Surface-корень, который транслятор подключает всегда, рисовал бокс поверхностью).
- В сцене пользователя Volume Builder был в режиме SDF (не рендерится в Cycles, это ожидаемо) — переключён на Fog, voxel 10→3 см, тег Cyclex Precision=Full. Density 1 даёт тусклый дым; для видимости ~10–20.
- **Pyro Output (2026-11-13, собрано в local-20261113-155023-525, не установлено, не проверено):** MCP на сцене «Dry Ice» (сборка 002932): в редакторе кэш Pyro Output — пустой Null (IPR: «Volume not rendered: no VolumeObject…»), с BUILDFLAGS::EXTERNALRENDERER — Volume Set (Ovolumeset), гриды внутри (`GetVolumeAtIndex`), не дочерние Ovolume. Исправлено: сбор разбирает Volume Set (только активные); IPR для Opyro оценивает копию документа в render-режиме (≈5 мс на тестовой сцене) при смене кадра/dirty и читает гриды там. Риск: на тяжёлых сценах копия документа дорогая (каждая смена кадра в IPR).
  Проверка агентом через MCP на 155023 (установлено): Final кадр 23 — гриды найдены (бледный голубой дым над миской; предупреждение «'density' repeats a grid name» — в Volume Set два грида density, второй пропущен); кадр 61 — даже после прогона симуляции 0..61 копия документа в render-режиме даёт кэш None: состояние симуляции Pyro (Simulation Scene, GPU) в копию документа не переносится. Надёжный путь — кэш Pyro Output в VDB (Cache Paths/Template), тогда гриды есть на любом кадре и в любой копии. Не проверено.
  **Сборка local-20261113-171159-993 (установлена, проверено агентом через MCP, Final/Picture Viewer, кадр 51):** дым Pyro виден формой симуляции (scratchpad pyro_d200.png) при Density материала 200 — плотности Pyro малы, при Density 7 дым невидим. Канал Pyro Output Density: 2 = «On (Export)» даёт гриды только при рендере, 1 = «On» — и в редакторе (IPR берёт живой Volume Set без копии). Копия документа для «On (Export)» в IPR на установленной 155023 съедала VRAM симуляции Pyro (GPU) → минуты на 20 сэмплов и мгновенные «out of memory» у Cinema; в 171159 копия делается только если живого Volume Set нет. Тег Cyclex на Pyro Output имел Step Size 0.2 см (вручную) → многократно медленнее; поставлен 0 (авто). Предупреждение «'density' repeats a grid name»: в Volume Set два грида density, второй пропускается. Шкалы ползунков в нодах (Principled Volume Density/Emission/Temperature и др.) сужены, лимиты ввода прежние — source+сборка 171159.
  **Сборка local-20261113-183842-944 (установлена, проверено агентом через MCP: Final/Picture Viewer, кадр 41):** белый дым Pyro формой симуляции при Density материала 1 (по умолчанию), рендер 7,5 с (scratchpad pyro_units.png). IPR вживую не проверялся (MCP не управляет RenderView).
  **Source после 171159 (2026-11-13), вошло в 183842:** (1) единицы плотности: гриды остаются в см в локальном пространстве, объект Cycles получает масштаб 0.01 → при Space=Object (по умолчанию) Cycles сам умножает плотность на 100 (`object_volume_density`), т.е. плотность на см как в Cinema/Redshift; шаг в Object space — в см. Существующие материалы объёмов станут в 100 раз плотнее. (2) IPR + Pyro Output «On (Export)»: копия документа убрана (дублировала GPU-симуляцию → нехватка VRAM); IPR переключает каналы Density/Color/Fuel/Temperature/Velocity из «On (Export)» в «On» в сцене пользователя (Info `volume.pyro_channels`); Final не меняется.

- **Сборка `local-20261112-215612-339`** (build/manual/20261112-215612-339-all, BUILD OK All, complete=true): Cyclex.xdl64 + cinecycles_worker.exe + openvdb.dll. `build/cycles-optix` переконфигурирован с WITH_CYCLES_OPENVDB/NANOVDB=ON, CUDA sm_89 kernel пересобран; worker объявляет `VolumeDesc=1` и `MaterialNodes=9`. Для линковки в pinned deps `windows_x64` (60d6e96) докачаны LFS-объекты `openvdb/**` (были LFS-указатели). Исправлено при сборке: смешение maxon::String/cinema::String в scene_volumes.inc. Не установлено; shared/host/render-тесты не запускались. При установке `openvdb.dll` кладётся рядом с `cinecycles_worker.exe` (зависит только от tbb12.dll и CRT, они уже в runtime).

- Маршрут: Volume Builder (Fog) / Volume Loader / Volume Filter / Pyro / Ovolume → `VolumeObject::GetVolume` → `VolumeToolsInterface::GetNanoVDBCopy` (FP16 скаляры, Float векторы) → `VolumeDesc=1` (Kind=9, `shared/volume_desc_wire.inc`) → worker `nanoToOpenVDB` → штатный `ccl::VDBImageLoader` в `ccl::Volume` (`worker/volume_scene.inc`). Плагин: `plugin/source/scene_volumes.inc`, ветка в CheckRoot до Curves; volume-корни dynamic (кадр в stamp). Контракт — [geometry](reference/geometry.md).
- **Сборка:** Cycles в worker был собран с `WITH_CYCLES_OPENVDB/NANOVDB=OFF`. `build_cycles.ps1`, `build_worker.ps1` и `manual_build.ps1` теперь включают их (manual_build один раз переконфигурирует `build/cycles-optix`; это пересборка Cycles и CUDA/OptiX-ядер — долго). В пакет worker кладётся `openvdb.dll` из pinned deps: при установке его нужно положить рядом с `cinecycles_worker.exe`. В `projectdefinition.txt` плагина добавлен `volume.framework` — проект плагина, возможно, придётся переконфигурировать SDK CMake. macOS worker без OpenVDB → адресный отказ «Worker lacks VolumeDesc=1».
- Материал без Volume output и Clay → Principled Volume по умолчанию. Principled Volume в материалах теперь читает атрибуты `density`/`temperature` (умолчания Blender). Нет грида `density` → первый скалярный грид подаётся и как density. SDF и не float/vector гриды не рендерятся — предупреждение `volume.capture`.
- Риски без запуска: конструктор `maxon::Volume(const VolumeInterface*)`; версия NanoVDB у Cinema vs 32.9 в deps (несовпадение major → грид пропускается с сообщением в лог worker); пространство копии NanoVDB (SDK говорит про зеркало по XY для векторов) — worker сверяет bbox и разворачивает Z, иначе предупреждает; есть ли у Pyro (Opyro) VolumeObject в cache; распространяются ли `WITH_OPENVDB/WITH_NANOVDB` на цель worker (иначе capability не объявится). Тесты `tests/shared/volumes_tests.inc` добавлены, не запускались.
- **Нода Volume Attribute [Cyclex]** (MaterialNodes=9, `org.cinecycles.node.volume_attribute`, категория Input): enum Grid = density/color/flame/heat/temperature/velocity → `ccl::AttributeNode`, выходы Color/Vector/Fac. Нужна для огня Pyro (flame → Emission Strength) и цвета дыма. Произвольные имена гридов (не стандартные) нодой не выбираются — только через автоподмену density. Ассеты добавлены скриптом в 3 node DB JSON (проверены json-парсером), viewport-превью для ноды нет (прежний fallback). Старый worker с MaterialNodes- Не подключено: velocity/motion blur, Step Size/Clipping/Object Space в UI, ноды Volume Info/Attribute, объёмы внутри Cloner/Instance, NET/Team Render, macOS.lt;9 отказывает адресно.
- **Render Settings → Light Paths → Volumes** (поля 55–58, wire `render::kBytes` вырос — plugin и worker только парой): Volume Bounces (по умолчанию 0, как в Blender; раньше в Cycles не передавался и был 7 — V1-объёмы станут темнее при плотном дыме), Volume Step Rate 1, Volume Max Steps 1024, Biased (ray marching) выкл. Это настройки интегратора, сессию не пересоздают.
- Сверка API (Haiku, только чтение): исправлены `maxon::GRIDCLASS/GRIDTYPE` (в plugin стоит `using namespace cinema`, enum-ы разные) и `GetCString()` без несуществующего `STRINGENCODING::UTF8`; `nanoToOpenVDB` поддерживает Fp16 и Vec3f; NOMINMAX у worker задан. `maxon::Volume(const VolumeInterface*)` идёт через неявный `BaseRef(T*)` — подтвердит только сборка.
- **Тег Cyclex → группа Volume** (ID 3100–3105, активна только на Volume Builder/Loader/Filter/Pyro/Volume): Step Size (0 = авто), Clipping (0.001), Step Space Object/World (Object, как в Blender), Precision Half/Full (Full = Float в GetNanoVDBCopy, вдвое больше памяти). VolumeDesc поле 5 Settings 16B; смена clipping перезагружает гриды в worker.
- Не подключено: velocity/motion blur (по решению пользователя позже), произвольное имя грида в ноде, объёмы внутри Cloner/Instance, NET/Team Render, macOS.

## Hair/Curves: прозрачность, профиль толщины, назначение тегов, Cloner-сплайны — 2026-11-12

Дополнение к разделу «Hair/Fur полный набор» ниже. Собрано: `local-20261112-183648-746` (build\manual\20261112-183648-746-all, BUILD OK All); установка — пользователем; тесты агентом не запускались. Наблюдение пользователя на этой сборке: сцена с Cinema **Fur object** (Ofur) падала целиком (`Curves: generator cache is not ready`) — Fur шёл как генератор с тегом Curves. Проверка через MCP: у Fur нет кэша, Current State to Object даёт пустой Null, SDK API прядей нет.
- **Fur (прежнее состояние, заменено разделом «Fur и Hair: укладка Cinema»):** `CurveSource` исключает Ofur; в `scene_incremental.inc` Fur не рендерится и даёт одно предупреждение `curve.capture` вместо ошибки capture; поля Curves в теге скрыты для Fur. Эмуляция — TODO H3.
- **Установлено `local-20261112-221412-877`** (build\manual\20261112-221412-877-all; включает V2 VDB, исправления Fur/Hair, снятый запрет image/UV-материалов на Curves в `shared/scene_delta_model.h`). Plugin → plugins\Cyclex, worker + openvdb.dll → build\cycles-install, хэши сверены; откат: build\backups\20261112-before-221412 (пара 215612). Проверка агентом через MCP (Final, start_render, сцена Hair + Hair Material + Cyclex tag Curves=on): рендер 1280×720 за 23,7 с без ошибок, пряди видны (scratchpad hair2.png). На 215612 тот же рендер отклонялся worker'ом: «Curves: image/UV/normal material binding is not connected». IPR и переключение галочки вживую не проверялись.
- **Crash Hair + Curves (наблюдение пользователя на 183648, исправлено в source):** Cinema падала (ACCESS_VIOLATION) при старте рендера с Hair object и включённым Curves. Дизассемблер + PDB: `CurveFields` вызывал `SplineObject::GetLineObject` на nullptr — Ohair также несёт `OBJECT_ISSPLINE`, поэтому после hair-ветки выполнялся блок сплайна. Исправлено: `isSpline=!isHair&&…`; в `scene_incremental.inc` Hair снова dynamic (пересчёт по кадрам). Подсказка Curves в теге сокращена (ломала ширину UI).

- **Hair Material как слои по прядям** (`HairGeometry`, `scene_curves.inc`): каждый тег Hair Material → слой; слои применяются по порядку тегов, поздний перекрывает ранний только для свойств, которые его материал включает (Use Thickness/Color/Transparency). Назначение: All; Percent (хэш по индексу пряди, **не** случайный выбор Cinema — предупреждение); Selection (прядь относится к направляющей с минимальным весом интерполяции, нужен Hair Selection tag; предупреждение); Clump и Shader-назначение — тег пропускается с предупреждением. Предупреждения — `curve.capture`, один раз на смену причины.
- **Thickness curve:** `HAIRMATERIAL_THICKNESS_CURVE` (SplineData, 32 точки) умножает линейную толщину root→tip. Variation и shader не читаются (предупреждение при Thickness/Color shaders).
- **Прозрачность:** `HAIRMATERIAL_LIGHTING_TRANSPARENCY` и её градиент → opacity на ключ = 1 − transparency × градиент(t) (формула — предположение). Блок цвета в CurveDesc=2 теперь RGBA (16 Б/ключ, alpha 0..1). Нода **Strand Colour** получила выход Alpha; прозрачность работает только если пользователь соединит Alpha (например, с Mix Shader + Transparent BSDF) — автоматического смешивания нет.
- **Hair BSDF (legacy): вход Tangent** (Vector3, связываемый; по умолчанию 0 = штатный касательный вектор Cycles). Принимает, например, Hair Info → Tangent Normal.
- **Cloner/MoSpline/instances со сплайнами:** тег Curves теперь можно включить на любом генераторе. `GeneratorLines` обходит кэш как `CacheTree` (world = parent × Ml), раскрывает Instance (одиночный и multi-instance через матрицы), собирает все SDK-линии в один Curves-объект; ошибка, если сплайнов нет или превышен бюджет (262144 кривых / 1048576 ключей / 64 МиБ). Корень в dynamicRoots; stamp — dirty/кэш + кадр. Draw ничего не читает.
- **Не сделано — motion blur:** в проекте нет ни motion-шагов у мешей, ни motion-атрибутов в worker (ROADMAP G3/R8); кривые получат его вместе с общим конвейером. Нужны: сэмплирование Hair/Spline на нескольких временах без выполнения документа из Draw, `ATTR_STD_MOTION_VERTEX_POSITION` в worker, motion transform объекта.
- Риски без запуска: `GenerateHair` с `HairInterpolationMap`, `HairSelectionTag::GetSelected`, `SplineData::GetPoint`, `InstanceObject::GetInstanceMatrices`, форма матриц instance (глобальная), совпадение порядка слоёв с Cinema.

## Hair/Fur полный набор — 2026-11-12, source подготовлен, не собран, не проверен

Один проход по цепочке Cinema Hair → Cycles. Всё ниже — только исходники; сборки/тестов/host-запусков не было.

- **CurveDesc=2** (ранее =1, вместе обновляются plugin и worker). Geometry v2: header-слово attrs (bit0 root UV float2/strand, bit1 linear RGB float3/key) + блоки после ключей; контракт — [geometry](reference/geometry.md). Worker всегда создаёт атрибуты Cycles `curve_intercept` / `curve_length` / `curve_random` (Cycles сам их не считает; Blender-эквиваленты), `ATTR_STD_UV` + `cinecycles_uv_0` (root UV), `cyclex_hair_color` (RGBA на ключ). Они питают Hair Info, Random в Principled Hair и новые ноды.
- **Материалы с Image/UV на curves больше не отклоняются:** `CurveBindingShader` в `curve_scene.inc` — вариант материала на кривую: UV Map / Image Texture без связи читают root UV; Normal Map (tangent) деградирует в геометрическую нормаль; нет UV → magenta + диагностика. Тангенциальной проекции тегов у curves нет.
- **Hair Material:** с Hair-объекта читается первый тег Hair Material (Use: All; иначе адресная ошибка) → материал Mhair: Thickness Root/Tip → радиус (толщина считается диаметром — предположение), цвет — gradient `HAIRMATERIAL_COLOR_GRADIENT` × Brightness, 32 точки → цвет на ключ. Не читаются: thickness curve/shader, color shaders/variation/mutant, back color, lighting/specular/transparency, density/length/scale (уже в сгенерированных прядях).
- **Object Tag** (Hair): Hair Thickness From (Root/Tip этого тега | Hair Material, по умолчанию Hair Material), Root UV (вкл), Strand Colour (вкл). Edits Hair Material входят в stamp.
- **Render Settings** (вкладка Performance, группа Curves): Curve Subdivisions 0–4 → `SceneParams.hair_subdivisions` (recreate session).
- **Ноды MaterialNodes=8:** Principled Hair BSDF (18 параметров, Chiang/Huang, Parametrization), Hair BSDF (legacy: Color, Offset, Roughness U/V, Reflection/Transmission), Hair Info (Is Strand, Intercept, Length, Thickness, Tangent Normal, Random), Strand Colour (читает `cyclex_hair_color`). Принцип связи цвета: Strand Colour → Color Principled Hair (Parametrization Direct). Offset в нодах в градусах, в wire — радианы. Не реализованы: Hair Tangent/Tangent override в Hair BSDF, Principled Hair Random как связываемый вход, Hair per-vertex normal для Huang (Aspect Ratio≠1 — риск, см. выше).
- (устарело, см. раздел выше) Не подключены: Hair Material transparency→Cycles transparency, motion blur/deformation motion keys, instancing/cache Cloner-сплайнов, hair shadow transparency, selection/clump-assignment, Hair dynamics-специфичный кэш (читается результат GenerateHair на текущем кадре).
- Цвета gradient читаются как хранятся в description (значения нод Cyclex читаются аналогично); linear/sRGB преобразование Hair Material не проверялось.
- Риски без запуска: `Lock/GenerateHair/ToWorld`, `GetRootUV` внутри Lock, HAIRMATERIAL_* ID в 2026.3/2027, `Gradient::PrepareRenderData()` без InitRenderStruct, TypeRGBA/CURVE_KEY атрибут, JSON assets правились вручную (бэкап build/backups/ph).

## H2a Cinema Hair → Cycles Curves — 2026-11-12, source подготовлен, не собран

- Тот же Object Tag и галочка «Render Spline / Hair as Curves» теперь доступны и на Hair-объекте (Ohair). Source: `scene_curves.inc` `HairGeometry` — Lock → `HairObject::GenerateHair(NO_MATERIAL)` → `ToWorld` → локальные ключи объекта → общий `CurveDesc1` (`PublishCurve`), без нового IPC/worker кода. Hair-объекты всегда в dynamicRoots (опрос по бюджету); stamp = dirty hair/root object + кадр документа.
- Радиус берётся из Root/Tip Radius тега, а не из Hair Material (толщина/цвет/прозрачность Hair Material, UV корня, guides как отдельный слой — не подключены). Нулевой длины пряди пропускаются; сверх 262144 прядей/1048576 ключей — адресная ошибка без усечения.
- Не проверено: `Lock(doc,nullptr,true,0)` и семантика `ToWorld` в 2026.3/2027, освобождение результата GenerateHair — по публичному SDK, без запуска. Сборка/тесты не выполнялись.
- Сплайны (H1): код и галочка тега уже были; не закрыты UV/image-привязки, atributes, cache/instances.
- Principled Hair BSDF — 2026-11-12, source, не собран: новый тип `PrincipledHair` (MaterialNodes=7, worker объявляет =7) в wire/worker/плагине, asset `org.cinecycles.node.principled_hair` («Principled Hair BSDF [Cyclex]», команда ID 1987654373, меню Cyclex-материалов). 18 параметров: Color, Melanin, Melanin Redness, Tint, Absorption Coefficient, Aspect Ratio, Roughness, Radial Roughness, Coat, IOR, Offset, Random Roughness/Color, R/TT/TRT lobes, слова Parametrization (Direct/Melanin/Absorption) и Model (Chiang/Huang, по умолчанию Huang как в Blender). Native `ccl::PrincipledHairBsdfNode`, своего BSDF нет. Offset в ноде в градусах (±90), плагин пишет радианы в wire; связь на Offset несёт градусы и не конвертируется. Random берётся из атрибута Cycles (curve random), не передаётся. Старый worker без =7 этот тип не получает (RequiredNodesLevel). Тесты добавлены в material_nodes_ext_tests.inc, не запускались. Viewport — прежний адресный fallback для closure-нод. Риск без проверки: Huang при Aspect Ratio≠1 запрашивает ATTR_STD_VERTEX_NORMAL, есть ли он у наших curves — неизвестно; при артефактах поставить Aspect Ratio 1 или Chiang. JSON assets правились вручную, бэкап в build/backups/ph.
- Не подключено по-прежнему: Hair Material (толщина/цвет/прозрачность), Root UV, per-strand атрибуты.

## Интерактивность: бюджет времени для симуляций — 2026-11-12, source подготовлен, не собран

- Cyclex читает сцену только в главном потоке уже вычисленной Cinema (GetCache/GetDeformCache), кэш симуляции не нужен. Source: корни с анимацией/симуляцией (`dynamicRoots`) в `scene_incremental.inc` обходятся по кругу под бюджетом 6 мс на опрос (минимум один корень, курсор `dynamicCursor`); остаток обслуживается следующими опросами, счётчик `IncrementalStats::deferredDynamic`. Один тяжёлый корень по-прежнему не делится. Не собрано, не измерено; D2 baseline не менялся.
- Source, там же: политики живого обновления по категориям в группе «IPR only» узла Cyclex Render Settings (ID 3816–3818, только плагин, в воркер не уходят, старых сцен нет): Geometry/Deformers, Particles/Cloner/Instances, Materials/Textures; значения Live / On Release (пока зажата мышь) / Manual (заморожено до Reload). Корень получает категорию после первого CheckRoot (`Root::category`: камеры/свет всегда Live, Ofpgroup/Omgcloner = instances, остальное geometry). Выбранные объекты, их владельцы, камера, свет, первый/полный захват и ожидающие текстуры политикой не откладываются. Политика читается из узла в Observe обоих диалогов (`SetIncrementalLivePolicy`). Не собрано, не проверено; Manual замораживает и трансформации не выбранных объектов этой категории.

## SP1 baseline и аудит read barrier — 2026-11-12, source подготовлен, не собран

- Ручные замеры пользователя, A_light, Live IPR (анализатор d2_trace.py). Билд 004817 (база): observe→queued p95 102 мс, →ACK p95 147, frame→commit p95 178, drag 16–32 кадра/2 с, простой ~1,8 read barrier/с. Билд 011134-022 (опрос Observe 15/250 мс): 114 / 154 / 177 мс, drag 10–32, простой ~1,9/с — без улучшения. Причина: барьеры дают страховочный аудит раз в 500 мс в scene_incremental.inc (CheckRoot/Structure/lastWalk), а не частота Observe.
- Source (не собран): правка Observe откачена; добавлен IncrementalScene::auditMs и SetIncrementalAuditInterval; PreviewDialog ставит 500 мс после EVMSG_CHANGE/ASYNCEDITORMOVE или при зажатой мыши и 2,5 с в простое. Риск: правка без EVMSG_CHANGE появится с задержкой до 2,5 с. План SP1 (EXECUTIONFLAGS/MSG_SCENE hook) не реализован: такого API в SDK нет, scene_events.inc остаётся заглушкой.
- Билд 014905-689 (аудит 500 мс/2,5 с; коммит 98ba70a), установлен, ручной прогон пользователя, трейс 87708-226924562: observe→queued p95 100 мс, →ACK p95 135, frame→commit p95 176, drag 7–29 кадров/2 с; read barriers в простое ~0,4/с (13 за ~34 с, было ~1,8/с). material_capture в простое остаётся ~0,5/с — не устранён. Цели observe→queued <50 мс и frame→commit <150 мс не достигнуты.
- Ветка SP1 закрыта по решению пользователя (2026-11-12). Сравнение с U-Render пользователь счёл бесполезным и не требует.

## Save Here — 2026-11-11, folder and baked-output profile source fixes; runtime open

- Read-only MCP Cinema 2027, Countdown-cx.c4d: Save Here ON, File=./renhrere/$prj, OutputMatch, Tone/Display ON. Existing Feedback resolves ACES 2.0 / sRGB, tone=on, but writes <project>/0000.exr. Document itself uses Basic colour management.
- Folder source fix: append frame filename with Filename operator+; SetFile on GetDirectory() replaced the last directory component. No build/install/render/tests performed.
- Existing Save Here EXR read directly (ZIP Float32): centre RGB=(0.740677,1.640185,0.609983), matching Cinema's decoded values and close to native EXR=(0.738281,1.638672,0.609375). User reports missing tone mapping. This is evidence of the symptom, not proof whether OCIO conversion or encoding loses the view. Pixel conversion/encoder isolation still requires an explicitly authorized diagnostic test.
- Colour source fix: Save Here still uses the shared IPR Look converter, but now tags converted pixels with displayProfile instead of the composite viewProfile. MakeSceneLinear supplies its rendering-space profile through the same field. The encoder rejects a display/view transform as the profile of already baked pixels. This removes an incorrect profile assignment; whether it fully resolves the reported EXR mismatch remains unverified. No build/install/test/render run.
- Corrected render.color_path text: native PV receives linear corrections and separate view/display profiles; it does not receive a baked view. Scene settings were not changed.

## IPR panel polish — 2026-11-11, source only

- Build 20261111-001652-757-plugin failed before linking: missing Cinema namespace qualifiers for file-selection/Undo enums, enum IDs passed where tab drawing requires Vector, and ShiftClick() was private. These source errors have now been corrected; no rebuild or tests have run.

- IPR inspector footer cards for Processing chain and Save Here removed. Tab clicks now select one section; Shift-click retains multi-section toggling and selected tabs use a Cinema-like blue fill. OCIO custom path remains stored in the existing filename field while the UI shows only its basename and a Browse button. Gamma drag range is 0.5–1.5 with the existing typed range 0.1–4 and arrow step .01. These source edits have not been built or tested.


Только факты реализации/поставки и наблюдения с указанием источника. Задачи и
приёмка — [TODO](TODO.md), будущие этапы — [ROADMAP](ROADMAP.md). Наличие кода,
успешная сборка, установка и подтверждённый host-сценарий — разные статусы.

## AOV filename fallback — 2026-11-10, source fix, без новой сборки

- Пользователь на собранной версии наблюдает `Funny_aov_1.0001` вместо имени из поля. Это подтверждённый пользователем runtime-дефект предыдущей правки; исправление ниже не прошло render-приёмку.
- Read-only MCP 2027: Funny.c4d, Multi-Pass и Layer Name as Suffix включены, User Defined Layer Name отсутствует, native Multi-Pass list пуст. Установленная DLL SHA-256 совпадает с Plugin local-20261110-233641-287. Сцена не менялась, рендер не запускался.
- Source: имя из AOV назначается непосредственно render-layer через `MultipassBitmap::SetName`, а не только Zmultipass-настройке. Флаги suffix/usernames выставляются на effective render snapshot в AllocateBuffers; документ не переписывается. SDK-основание: [MultipassBitmap](https://developers.maxon.net/docs/cpp/2027_0_0/classcinema_1_1_multipass_bitmap.html).
- Новая сборка, установка, коммит и тесты не выполнялись. Реальные suffix/channel names остаются неподтверждёнными после исправления.

## AOV names review — 2026-11-10, Plugin Release собран

- Automatic native AOV synchronization replaces the Update button; names/checkboxes are stored, old Output and Claude layouts remain readable. Correct owner preset and parameter Undo records are used. Details: render-settings reference.
- По команде пользователя собран Plugin Release `local-20261110-233641-287`, SDK 2026.3, 4 jobs, exit 0, receipt complete=true. Пакет `build/manual/20261110-233641-287-plugin`; DLL SHA-256 `6B556C192A299D60D0941C57057B60FF4D621B3D62087356EC52DF42206F42C1`. В логе SDK style warnings и прежние C4702 light_source.h. Worker не пересобирался; установка, тесты и рендер не запускались. Пользователь разрешил включить в коммит все текущие изменения win.

## Нативный AOV Save/Multi-Pass — 2026-11-10, Plugin собран, без установки/runtime

- Подготовлен переход с Post Effect buffers и собственного AOV writer на `VPBUFFER_AOV`, стабильные sub-ID и именованные Cinema Multi-Pass entries. File/Both читаются как native enabled; дублирующие настройки файлов скрыты. Контракт — [render-settings](reference/render-settings.md).
- Read-only диагностика MCP Cinema 2027: сохранение Multi-Pass включено, список Multi-Pass пуст; выбраны Z/Normal/Emission. Рендер не запускался, документ не менялся.
- По команде пользователя собран Plugin Release (4 jobs), SDK 2026.3: `local-20261110-223900-087`, штатный `tools/manual_build.ps1 -Target Plugin -Jobs 4`, exit 0, receipt complete=true. Пакет: `build/manual/20261110-223900-087-plugin`, логи: `build/logs/manual/20261110-223900-087-plugin`. DLL SHA-256: `A76FE81088AC4C1091DB84B7EBF777606647C50EEABB63D1371A425C4E5E9025`. Worker не пересобирался. Есть SDK style warnings, C4456 (локальная pass), C4702 (light_source.h). Установка и тесты не выполнялись; AOV/sub-ID, имена, CM и запись слоёв ещё требуют host-приёмки. Ниже прежний source-снимок AOV superseded этим пунктом.

## Save Here в Render Settings, стадии Color — 2026-11-10, source, без сборки

- Save Here перенесён из отдельного VideoPost в первую вкладку «Save Here» узла Cyclex
  (подгруппы File / Alpha / Color stages / AOV / Processing); ID 5000+, старый эффект и
  ресурс vpcyclexsavehere удалены, миграции сохранённых сцен нет. RenderView «Output
  (Final)» теперь только включает Save Here в активных Render Settings.
- Color: у Exposure / Gamma / Saturation отдельные галочки стадий (presentation 3912–3914)
  рядом с Corrections / Tone / Display; те же стадии маскируются в Save Here.
- AOV: 21 подключённый пасс каталога, Output per pass (Off / Multi-Pass / File / Multi-Pass + File); непривязанные — `[X] not connected`, свёрнуты. Source 2026-11-10, не собрано, не проверено в Cinema: Multi-Pass пишет Post Effect слои (нужен «Post Effects» в списке Cinema Multi-Pass), только Cycles-пассы, Team Render отказывает; File пишет после финального рендера. IPR по-прежнему только Combined.
- Не собиралось и не запускалось; контракт — [render-settings](reference/render-settings.md).

## Слияние dev/merge в win — 2026-11-10

- В рабочем дереве win объединены win 1d73833 и dev/merge b074cb5.
  Сохранены Windows-ноды, Volume и displacement; добавлены Ramp, Surface от
  цвета/значения, Solo и исправления превью материалов из dev/merge.
- Конфликты описаний нодов EN/RU и захвата материала разрешены объединением
  возможностей обеих веток. Пользователь разрешил merge-коммит, сборку и замену; публикация не выполнялась.
- До сборки проверены исходники чтением/diff; результат сборки и установки фиксируется отдельно. Тесты не запускались.

## macOS: шарики материалов, Surface ← цвет, Solo — 2026-11-09, ветка macos, без сборки

- Тест пользователя (Cinema 2027, Metal) после коммитов dorfee 0ba7955/6c6aafa: шарики
  материалов не рендерились. Журнал: "Shader ball worker: Requested render device is
  unavailable" (result=8). Причина: res/preview/Shaderball.c4d сохранён с устройством
  OptiX (1); на macOS его нет. Исправление (worker_bridge.cpp BallDevice): на macOS
  OptiX в payload шарика заменяется на Metal; Windows без изменений.
- Material Output Surface принимает цвет/значение: при захвате графа такой провод
  превращается в Emission (сила 1), как в Blender. Чтобы Node Editor разрешил провод,
  MaterialNodeSystem объявляет преобразование Color/Vector/Float → ShaderToken
  (GetConversionFlags/Convert). Не проверено в Cinema.
- Solo ноды в Node Editor: захват рендера (IPR/PV/шарик) берёт soloed-ноду вместо
  Material Output; цвет/значение — через тот же Emission. Не проверено в Cinema.
- Не сделано: квадратное превью вместо шарика при текстуре в Surface; объединение
  Gradient + Color Ramp в Ramp (Source Auto/UV Map/Alt).

## Main / M9 — 2026-11-08

- Пользователь сообщил, что Windows-сборка прошла отлично, и разрешил слияние.
  PR #3 dev/merge → main слит на GitHub, merge commit 1159bf72465736aac6eacba827675aa0139badd4;
  влит собранный HEAD aead9a2. Это пользовательское подтверждение сборки,
  не запись прохождения всех host/render-сценариев агентом.
- M9: подготовлено исправление инвалидации device shader IDs при смене
  used_shaders у меша (worker/delta_scene.h, штатный Cycles tag_shader_modified).
  Наблюдение и причина — [materials-viewport](issues/materials-viewport.md), приёмка — TODO.
  Правка остаётся в локальной dev/merge; в main не включена. После неё сборка,
  запуск Cinema/worker и тесты не выполнялись; номера последней сборки сохранены.

## Windows Release — 2026-11-08, dev/merge, собрано без установки

- Исходники: dev/merge, HEAD aead9a2b56584de356437afbbfb7358e61c71510.
- Штатная сборка tools/manual_build.ps1 -Target All -Jobs 4 завершилась успешно:
  plugin local-20261108-195555-669 (SDK 2026.3),
  worker local-worker-20261108-195555-669 (закреплённый Cycles a456b761).
  Принятая схема нумерации local/local-worker с временной меткой сохранена.
- Пакет: build/manual/20261108-195555-669-all; build-info.json complete=true,
  latest.json обновлён. Исходники в source.zip/source-manifest.json;
  observed inputs/configuration/HEAD/pin неизменны, хэши всех 114 файлов пакета сверены.
- Plugin: plugin/Cyclex/Cyclex.xdl64 + res; worker/cinecycles_worker.exe — только EXE,
  требует отдельного совместимого Cycles runtime. Логи: build/logs/manual/20261108-195555-669-all.
- Установка, Cinema/worker, host/UI/render и другие тесты не запускались.
  Успешная компиляция не подтверждает runtime-приёмку слияния и RenderView.

## Слияние main (PR #2 dorfee) + codex/macos в ветке dev/merge — 2026-11-07, без сборки

- Ветка dev/merge от origin/main 4602e4e, влита codex/macos 4f4644b (--no-ff).
- 21 конфликт. Причина: codex/macos содержит снимок claud3 (= d37e035 dorfee) +
  Mac-слой, а main — тот же код плюс новые коммиты dorfee. Решение: трёхстороннее
  слияние каждого файла с базой «версия dorfee, совпадающая со снимком» (d37e035 /
  032bf25 / 8398601), чтобы применялись только Mac-изменения, а не откат новых правок
  dorfee (проверено: например converter-sources.json сохранил пути licenses/...).
- Ручные решения: .gitignore — версия main + .DS_Store; tags.cpp — SupportCommand
  dorfee + прототипы RegisterTags/BuildMenus; preview_test.inc — id 2081 занят
  kAddSunSky (dorfee), kReadout перенесён на 2082; core/worker_client.h и
  core/delta_mailbox.h — версия codex/macos (разделение Windows/Darwin от dorfee
  df47a9c; правки MaterialNodes level / FailureReason из b12ad32 в ней уже есть).
- Новый код dorfee (превью шара материала, RenderMaterialBall) получил Mac-ветку
  пути воркера (PathChar + WorkerExecutablePath), Windows-строки без изменений.
- Нужно: сборка на Mac (worker + plugin), сборка и проверка на Windows (dorfee),
  затем коммит слияния; в main — только через PR.

## RenderView: подвал, Look, кнопки — 2026-11-07, dev/merge, без сборки

- Time/ETA не идут во время паузы (время паузы вычитается, на каждую ревизию заново).
- Строка состояния (Live IPR active, Cycles stopped, ошибки) — отдельная область,
  текст прижат вправо к разрешению; readouts шире (600), ETA не обрезается.
- Look: новый параметр ConfigSource (3911). Нет записи и нет файла (старые и новые
  сцены) → встроенный ACES; явный выбор Document сохраняется как 0. Поиск конфига в
  установке Cinema/Redshift не нашёл файл на Mac (причина не выяснена) и заменён:
  plugin/res/ocio/aces/config.ocio — официальный ACES CG config OpenColorIO (BSD-3,
  без LUT), вид sRGB / ACES 1.0 - SDR Video как у Cinema + Redshift. Версия
  cg-config-v2.2.0 (профиль OCIO 2.3) в Cinema 2027 не загрузилась ("could not be
  loaded", IPR остановился) — заменена на cg-config-v1.0.0 (профиль 2.1, 19 КБ). Если
  встроенный конфиг не грузится, превью остаётся на цвете документа и не падает.
- Проверка через MCP Cinema 2027 (временные документы, сцены не менялись): оба
  конфига плагина (ACES, Blender) Cinema загружает. Причина отказа: копия документа
  сохраняет имена Cinema по умолчанию (ACEScg / sRGB / ACES 2.0 SDR-video); в ACES-
  конфиге дисплей называется "sRGB - Display", поэтому список view пуст и OCIO-
  конвертер не создаётся. Исправлено в Configure: имя, которого нет в конфиге,
  заменяется первым элементом списка конфига (проверено тем же способом: ACES →
  sRGB - Display / ACES 1.0 - SDR Video, Blender → sRGB / Standard). Cinema 2027 по
  умолчанию использует ACES 2.0 SDR-video (не 1.0).
- Решение пользователя 2026-11-07: встроенный ACES OpenColorIO убран (plugin/res/ocio/aces
  удалён, запись в PROVENANCE снята) — в Picture Viewer вид немного отличался от IPR.
  По умолчанию снова конфиг Redshift из установки Cinema (Redshift/res/core/Data/OCIO/
  config.ocio): с ним IPR и PV совпадали. GeGetStartupPath на macOS 2027 = папка
  установки (проверено MCP), поэтому путь находится; ранее отказ был из-за имени
  дисплея, а не пути. Пункт меню: "Cinema 4D / Redshift (ACES)".
- Журнал цвета: color.profile (Info) — конфиг, OCIO/Basic, display, view, документ при
  каждом построении профиля (IPR и PV); color.fallback (Warning) — если встроенный
  конфиг всё же не загрузился и использован цвет документа. Источники
  ACES/Blender хранятся номером и при чтении указывают на папку плагина этой машины.
- Final/Denoise/Log: включено = тёмно-серая подложка темнее панели + мятный текст;
  подложка на всю площадь кнопки (убрано кольцо 1 px по краю).
- Общий UI-код (preview_test.inc, preview_display.h): изменения видны и на Windows;
  платформенные файлы Windows не затронуты.

## B2.4/B2.5 Metal + OIDN — исходники 2026-11-06, без сборки

- Наблюдение пользователя (Cinema 2026, сборка 20261106-151610): в RenderView только
  CPU/OptiX; новый документ по умолчанию OptiX (CC_DEVICE=1) → worker.error
  "Requested render device is unavailable", IPR не стартует. Предупреждения
  camera/light.approximation (RS камера/свет) — информационные, не причина.
- По ROADMAP B2 п.5–6: значения устройства CPU=0, OptiX=1, Metal=2
  (shared/gpu_backend.h, CC_DEVICE_METAL в vpcinecycles.h/.str). Бит маски не
  занимается: worker на macOS объявляет в BuildInfo "BackendMetal=1" и
  "DenoiseOIDN=1" только если Cycles их реально видит. RunProtocol (только macOS)
  проверяет Metal по BuildInfo, без fallback на CPU.
- Worker: render(device) выбирает ccl::DEVICE_METAL/OPTIX/CPU; на macOS денойзер
  OpenImageDenoise (Cycles сам берёт Metal или CPU OIDN), на Windows прежний OptiX.
  Устройство 2 на Windows-worker → прежний явный отказ "Requested device unavailable".
- Плагин: на macOS список CPU/Metal, по умолчанию для новых документов Metal; на
  Windows значения/подписи/умолчание (1, "OptiX") прежние, Windows Run() не менялся.
  Сохранённое значение 1 на Mac не переписывается — показывается отказ, нужен выбор.
- Сборка пользователем 2026-11-06 (19:39) в Cinema 2027: IPR не стартовал — Begin()
  молча отклонял device=2 (проверка device>1) и показывал устаревший статус
  "Select the folder…". Исправлено (исходники, без сборки): Begin принимает CPU и
  платформенный GPU, каждый отказ пишет свою причину; capture.error дополнен
  device / worker folder / наличием Cyclex Render Settings. Валидаторы device>1 в
  camera_update, scene_delta_model, delta_mailbox расширены до Metal=2 (нужна
  пересборка и worker, и плагина). Выбор устройства без Cyclex Render Settings в
  документе хранится в панели (раньше откатывался на значение по умолчанию).
  Кнопки в стиле прототипа RenderView v2: ▶ и ❚❚ объединены в одну (зелёный Play →
  при рендере Pause на сером фоне → в паузе снова зелёный Play = Resume); ■/⟳ без рамок.
- Сборка пользователем 2026-11-06 (~22:20), Cinema 2027, Metal: первый IPR кадр получен
  (куб, 1024 samples за ~1 с); первая компиляция ядер Metal ~90 с, далее кэш. Логи
  ~/Library/Logs/Cyclex: после смены камеры и при каждом новом запуске плагин
  закрывал транспорт на первом кадре навигации (1 sample) без записи в Feedback.
  Причина: Darwin округляет размер shm до страницы (16 KiB), а Mapping::OpenRead
  требовал точного совпадения st_size — кадры с размером не кратным странице
  отклонялись (FrameFailed). Исправлено (исходники): допускается ровно округление до
  страницы; тест truncated mapping обновлён. Результат транспорта теперь пишется в
  Feedback (transport.result). Graceful Stop шлёт начальную revision — как на Windows,
  worker отвечает "Revision mismatch" и всё равно завершается (не причина).
- Пользователь 2026-11-06 ~23:00 (Cinema 2027, Metal): IPR работает, камера обновляется,
  Picture Viewer рендерит, но цвет в PV неверный (предположительно linear) — не
  разобрано; добавлена диагностика render.color_path (какой цветовой путь пишет
  буфер PV). RenderView: Final/Denoise в выключенном виде без подсветки (стиль
  прототипа), счётчик "N / M spp" во время рендера. Выбор PV Buckets добавлялся и
  убран по решению пользователя (AutoTile/TileSize остаются в Render Settings).
- Пользователь 2026-11-07: render.color_path = "document=Basic, Cyclex Look baked";
  с конфигом Redshift (/Applications/Maxon Cinema 4D 2027/Redshift/res/core/Data/
  OCIO/config.ocio) IPR и PV совпали. Исходники (без сборки):
  * Config source: Document / Cinema 4D / Redshift (ACES) / Blender (AgX, Filmic,
    Standard) / Custom. Путь Cinema берётся из запущенной Cinema (GeGetStartupPath),
    не копируется. Новые Render Settings по умолчанию на конфиге Cinema, если он есть
    (затрагивает и Windows-умолчание для новых документов).
  * Денойзер: на macOS поле Denoise подписано "OpenImageDenoise" и доступно на CPU и
    Metal; отдельная недоступная строка "OptiX (NVIDIA only)". Worker на macOS берёт
    OIDN на Metal, иначе на CPU (как Blender). Windows-поведение прежнее.
  * Подвал RenderView как в прототипе: точка состояния, N / M spp, полоса прогресса,
    время и ETA текущей ревизии; справа разрешение.
  * Иконки ▶ ❚❚ ■ ⟳ copy — SVG прототипа, отрисованы в PNG 2x по тонам
    (plugin/res/icons/transport), векторный fallback оставлен.
  * Render Region в IPR — не начат (нужен Job field в IPR delta и композит региона).
- tools/build_worker_macos.sh: WITH_CYCLES_DEVICE_METAL=ON, WITH_CYCLES_OPENIMAGEDENOISE=ON
  (OIDN из lib/macos_arm64, dylibs ставит upstream install). Не собрано, не запускалось.

## B2.0 Mac preflight — 2026-11-06

- Рабочая копия macOS: /Users/laptop/Dev/Cyclex-Cycles_for_C4D, ветка codex/macos,
  remote github.com/dorfee/Cyclex-Cycles_for_C4D (HEAD e557d70 на момент preflight).
  E:/VIBECODE/Cyclex-macos ниже — прежний Windows worktree этой ветки.
- Read-only `tools/mac_preflight.sh` (запуск пользователем, отчёт в ignored
  local/preflight/mac-preflight-20261106-103055.txt): Apple M5 Max (6P+12E CPU,
  32 GPU cores, Metal 4), 36 ГБ, macOS 26.6.2, диск вне облачной синхронизации.
- Toolchain: только Command Line Tools (macOS SDK 26.5, Apple clang 21);
  **полного Xcode нет** (xcodebuild/metal/metallib недоступны). Нет CMake, Git LFS,
  ninja; Python 3.9.6 только как python3 (команды python нет). Homebrew есть.
- Cinema 4D 2026.2 и 2027.0 (universal x86_64+arm64), sdk.zip в каталоге каждой
  версии. Установленная 2026 — 2026.2, а не базовая 2026.3; выбор SDK для Mac
  (2026.3 отдельно или SDK 2027 с ABI 2026000) не сделан.
- third_party/cycles = a456b76 (верно). Его lib/macos_arm64: gitlink 5a140a8,
  checkout пустой (4 КБ) на 3cc5e2a; остальные lib/* подмодули — посторонние
  ревизии с индексом удалений после копирования. В .git/config локально
  submodule.third_party/cycles.ignore=dirty, чтобы не коммитить этот мусор.
- Обновлено пользователем 2026-11-06: Cinema 4D 2026.3.4 (база SDK 2026.3 сохраняется),
  Xcode установлен, Homebrew git-lfs 3.8.1 и CMake 4.4.5 (SDK preset требует ≥3.30;
  4.x с Cycles/deps ещё не проверялся). SDK 2027 распакован в ~/Dev/c4d-sdk-2027
  (ABI 2026000, preset macos_universal_xcode = Xcode, arm64;x86_64) — для сверки API;
  SDK 2026.3 распакован в ~/Dev/c4d-sdk-2026.3 (ABI 2026000, presets те же, что
  в 2027). SDK ищет Python через find_package(Python3): системный python3 3.9.6
  подходит, отдельная команда python не нужна.
- Повторный preflight 20261106-113346: Cinema 2026.3 подтверждена; cmake/git-lfs
  найдены; xcode-select всё ещё указывает на Command Line Tools (Xcode не выбран);
  lib/macos_arm64 не получен — в Cycles .gitmodules у lib/* стоит update=none.
- Решение пользователя: на macOS переносится только Cyclex RenderView
  (preview_test.inc); legacy Cyclex IPR (preview_legacy.inc) на Mac не собирается.
- Ничего не собиралось/не устанавливалось; Cinema не запускалась.

## B2.2 RenderView: переносимые примитивы — исходники 2026-11-06, без сборки

- preview_test.inc: Interlocked*/LONG/SRWLOCK/CreateEvent/GetTickCount64/QPC
  заменены на core/platform/primitives.h (на Windows те же Interlocked/SRW/Event/
  GetTickCount64/QPC; на POSIX — __atomic/pthread/CLOCK_MONOTONIC). Алгоритмы,
  поля и порядок операций не менялись. В primitives добавлены NowMicroseconds,
  CurrentThreadId, CurrentProcessId для обоих backend.
- Диагностические файлы (IPR trace CSV/.log, Automation 5–7) пишутся через новый
  plugin/source/diagnostic_file.h: UTF-8 String пути; Win32 — прежние CreateFileW/
  GetTempPathW, POSIX — open/write и $TMPDIR. Имя .log теперь строится от того же
  stem, что и .csv (результат прежний). sprintf_s → snprintf.
- MouseHeld/WinButtons: Win32 GetAsyncKeyState сохранён; вне Windows MouseHeld
  берёт SDK GetInputState (только main thread), win_buttons в trace = -1.
- Пути worker: client::PathChar = wchar_t на Windows (без изменений), UTF-8 char на
  POSIX; Options.executable/resources и Identity callback используют его. RenderView
  выбирает путь/имя через #if: Windows-ветка прежняя, macOS — UTF-8 + runtime::HasWorker.
- Новый core/worker_protocol.h: протокол клиента (HELLO/capabilities, mapped scene,
  progressive frames/FrameAck, PreviewControl, side packets, Stop) перенесён из
  windows/worker_client.h Run() без изменения сообщений/проверок/результатов, как
  шаблон поверх транспорта. **Windows его пока не использует** — прежний Run()
  не тронут; переключение Windows на общий шаблон — отдельный шаг с regression.
- core/platform/darwin/worker_client.h: транспорт для шаблона на WorkerSession
  (posix_spawn, AF_UNIX, shm). Scene upload — host Mapping + Freeze, удерживается до
  следующей ревизии; frame — OpenRead + Close до ACK; Stop → EOF → bounded wait,
  exit 0. Приоритет BELOW_NORMAL для progressive на Mac пока не задаётся.
- core/platform/darwin/worker_location.h: тот же порядок, что на Windows
  (CINECYCLES_WORKER_DIR → cinecycles.ini [Cinecycles] WorkerDirectory рядом с
  модулем → worker/, cycles-install/, каталог модуля); имя cinecycles_worker без .exe.
- Агентом в Linux VM (g++ 11, не Darwin): worker_protocol.h компилируется с mock
  transport; posix primitives компилируются и выполняются; darwin/worker_location.h
  проверен на временных файлах (package layout, INI rewrite без дублей с чужими
  секциями, кириллица и пробелы, отказ относительного пути). Darwin headers и
  plugin/worker под Xcode не компилировались; worker/main.cpp ещё без Darwin сервера.
- Ни Windows, ни Mac сборка этих правок не выполнялась; нужна Windows regression.

## B2.2 worker: OS boundary + macOS build script — исходники 2026-11-06

- Новый worker/worker_platform.h: Channel (Windows: прежние CreateNamedPipeA
  PIPE_NOWAIT/ConnectNamedPipe/PeekNamedPipe/ReadFile/WriteFile; macOS: Namespace::
  OpenWorker + Socket::Connect к getppid()), FrameMapping (Windows: Local\\cinecycles-
  frame-pid-seq; macOS: darwin::Mapping worker + Freeze), SceneMapping (Windows: прежняя
  проверка Local\\cinecycles-scene- + OpenFileMappingA; macOS: AcceptsName + OpenRead),
  TempDirectory/NowMs/ProcessId/SleepMs. worker/main.cpp использует его; протокол,
  сообщения, проверки, тексты ошибок и порядок ACK не менялись.
- worker/fault_diagnostics.h: NVML только под _WIN32; на macOS FaultMemory сообщает
  "unavailable", а не нулевую VRAM. Dump: temp/время/CUDA_LAUNCH_BLOCKING через
  переносимый код (Windows — прежний GetSystemTime).
- tools/build_worker_macos.sh: pinned Cycles a456b76 + lib/macos_arm64 5a140a8, upstream
  CMake (Unix Makefiles, arm64, deployment target Cycles по умолчанию 11.2), тот же
  список отключённых WITH_CYCLES_* что в build_cycles.ps1 плюс DEVICE_METAL=OFF (CPU
  gate первым), hook worker/cmake-hook.cmake, install в build/cycles-install-macos.
- Пользователь 2026-11-06 разрешил «подготовку и сборку»; сборку запускает в Терминале
  macOS (агентский shell — Linux VM без Xcode).
- **Собрано пользователем 2026-11-06** (лог build/logs/macos-worker-20261106-133312.log,
  исходники = 9c80393 + незакоммиченные worker/ правки): первая попытка — Cycles собран,
  worker упал на ULONGLONG/alias os (исправлено); вторая — успешно. cinecycles_worker
  Mach-O arm64, SHA-256 b8c52bd05c2a3dd89d24a4ae1a339784c722745c604f1f46c97463ab58172a84,
  CPU only. Зависимости: системные frameworks + @rpath OIIO/OCIO/OpenEXR/Imath/TBB,
  LC_RPATH @loader_path/lib; install-каталог build/cycles-install-macos самодостаточен
  (lib/*.dylib, source/kernel, cycles). Предупреждение одно — прежнее
  scene_delta_model.h:150. Worker не запускался, плагин .xlib ещё не собирался.

## B2.2 плагин macOS: подготовка к первой сборке — исходники 2026-11-06

- core/platform/win32_compat.h (только POSIX; на Windows пуст): GetTickCount64,
  Interlocked*, SRWLOCK (pthread_rwlock), события CreateEventW/SetEvent/WaitFor
  SingleObject/CloseHandle (platform::Event), Sleep, GetCurrentProcessId/ThreadId,
  GetEnvironmentVariableA, strncpy_s(_TRUNCATE), client::Handle. Файлы/пути/pipe
  не эмулируются. Благодаря ему scene_incremental, scene_motion_capture,
  final_capture, material_viewport(_diagnostics), team_render_client на macOS
  компилируются без правок Windows-кода. Проверен g++ в Linux VM.
- Явные #if: feedback.cpp (JSONL журнал через diagnostics::File в $TMPDIR, Export —
  GeFCopyFile), save_here.inc (UTF-8 путь, лексическая нормализация как
  GetFullPathNameW, публикация renamex_np с RENAME_EXCL без Overwrite),
  worker_bridge.cpp (PathChar, cinecycles_worker без .exe), material_nodes.cpp
  (windows.h только _WIN32), preview.cpp (legacy Cyclex IPR не собирается на macOS).
- projectdefinition.txt: Platform=windows;macos.
- tools/build_plugin_macos.sh: SDK 2026.3 (~/Dev/c4d-sdk-2026.3, ABI 2026000), Xcode
  generator, arm64, custom_paths.txt в build/ только с plugin/; пакет
  build/manual-macos/<stamp>/Cyclex/{Cyclex.xlib,res}; без установки. Общий прогресс
  tools/macos_progress.sh.
- Итерации сборки пользователем 2026-11-06: sourceprocessor (скобки в #if), затем
  Maxon clang -Werror (missing-prototypes, shadow, implicit-int-float-conversion).
  Исправлено без изменения поведения: static/прототипы, переименования, явные Float().
  Остальной объём найден агентом g++ -fsyntax-only по заголовкам SDK в Linux VM.
- **Собрано пользователем 2026-11-06, коммит 9aa131d** (лог build/logs/macos-plugin-
  20261106-140929.log): BUILD SUCCEEDED, 0 ошибок; предупреждения — прежние
  (GetUrl deprecated с 2026.2, misleading indentation object_settings.h). Пакет
  build/manual-macos/20261106-140929/Cyclex: Cyclex.xlib universal (x86_64+arm64 —
  SDK собирает обе архитектуры несмотря на CMAKE_OSX_ARCHITECTURES=arm64), SHA-256
  20ef8c601449059c1f15334e2bc42529712f51a3c09350f9827d0f36399e777d, зависимости только
  libc++/libSystem; res/ скопирован. Worker остаётся arm64 only. Не установлено,
  Cinema не запускалась; загрузка плагина и IPR не проверены.

## Синхронизация актуальных исходников в macOS — 2026-11-05

- В E:/VIBECODE/Cyclex-macos перенесён текущий source snapshot из
  E:/VIBECODE/Cinecycles, ветка claud3, HEAD 462e569e04ce,
  включая незакоммиченные изменения и новые исходники. Это обновление рабочего
  дерева codex/macos поверх 5753967b37b9; commit/index не менялись.
- Сохранены macOS CMake, primitives, Darwin foundation и выделенные Windows
  backend/types. Новые chunked scene load/FailureReason используют прежний
  platform adapter; сортировка тех же POD Sent выполняется C qsort вместо
  std::sort, без добавления STL/SDK зависимости. MaterialNodes level 2 negotiation
  перенесён в core/platform/windows/worker_client.h, public dispatch сохранён.
- Предыдущее состояние затронутых файлов и незакоммиченной macOS-работы,
  исходные Git status и SHA-256 находятся в
  `local/source-sync-backups/20261105-165807-utc/manifest.json` (локально, исключено из Git).
- Только перенос, трёхстороннее объединение и сверка исходников/ресурсов.
  Configure/build/tests/host/render/install не запускались. Исторические Windows
  receipts ниже относятся к исходному проекту, не подтверждают эту пару/macOS.
  Darwin Run/worker loop, Metal/OIDN и arm64 package остаются незавершёнными (B2).

## Ветка macOS — B2.1 и B2.2 OS foundation, только исходники

- Worktree E:/VIBECODE/Cyclex-macos, ветка codex/macos от 5753967 (Materials-step2).
  Цель пользователя — Apple Silicon / Cinema4D2027. Другой checkout
  E:/VIBECODE/Cinecycles/claud3, SDK, third_party и установка не изменялись.
- Из mailbox выделены process-local allocation/refcount/RW-lock/event/monotonic
  clock: Windows использует прежние Heap/Interlocked/SRW/Event, POSIX — malloc,
  compiler atomics и pthread. Darwin timed wait относительный; auto-reset/coalescing
  сохранены. Общий алгоритм epoch/revision/ACK/latest-wins не разделялся.
- Windows worker client/location вынесены в core/platform/windows, callback API
  отделён от реализации. Подготовлены Darwin process/channel/mappings: posix_spawn,
  UTF-8 argv/cwd, AF_UNIX peer checks, immutable mmap и registry cleanup после
  аварии child. Это OS foundation; public Run/worker main к нему ещё не подключены,
  вне Windows dispatch сохраняет compile-time отказ. Финальный reap/host SIGCHLD
  требуют lifecycle gate; bounded host shutdown не объявлен готовым.
- Scene delta target подготовлен для POSIX; есть исходники primitives checks и
  отдельного Darwin OS fixture. Configure/build/tests/host/render/install не
  запускались; fixture не включён автоматически в fast CTest.
- Исходники Blender 3894a0d и официальный Cycles a456b76 доступны локально;
  E:/VIBECODE/cycles имеет другую ревизию c231d55 и не заменяет pinned core.
  macos_arm64 libs 5a140a8 пока не скачаны. Mac/Xcode preflight ещё не получен.
- Это частичные B2.1/B2.2, не готовая Mac-сборка: прямые Win32 sites в plugin/worker
  ещё остаются, platform/project enablement/Metal/OIDN не включены. Нет новых
  build/install/runtime результатов или .xlib. Контракт — reference/macos.md,
  критерии — TODO/B2; Windows regression тоже ждёт отдельных команд.

## Converter compact — 2026-11-05, source only

В рабочей claud3 подготовлена компактная GeDialog: без внутренних title/document
строк, стандартные C4D radios/checkbox/buttons, естественная высота строк,
Advanced и Report скрыты отдельно; report widgets110px без BFV_SCALEFIT.
Название поля — Image texture profile; Source/Auto policy прежняя.
RS Object tags — opt-in/OFF, сохранение RS/существующих Cyclex тегов; Visibility
(приближённое соответствие ray masks) и Object ID. Остальные разделы перечисляются
как неперенесённые, animated/multiple RS tags пропускаются. Lights/Cameras OFF
override semantics прежние. Один Undo для всех публикаций.
Renderer: Current settings или Copy + activate (default); public RenderData clone,
Output/Save/frame settings и video posts копируются SDK, исходный профиль сохранён.
Активность старого профиля записывается BITS Undo, копия — NEWOBJ Undo.
Сверка исходников/SDK/diff; сборка, тесты и host не запускались. Undo/Redo,
копирование RenderData branches и RS mappings требуют отдельной host-приёмки.
Чужие конфликты в E:/VIBECODE/Cinecycles не затрагивались; работа в чистом
E:/VIBECODE/Cyclex-converter. Публикация только локально по ответу пользователя.

## Лимит сцены IPR 256 МБ → 1 ГБ — 2026-11-04

- Наблюдение (сборка local-20261104-175141-061, Feedback/IPR trace): документ с
  1,87 млн полигонов (Patio Furniture 2) давал «Delta transport state is invalid»
  до запуска worker — первый пакет превышал `kMaxSnapshotBytes` 256 МБ
  (~48 Б shading + 24 Б UV на треугольник). Не связано с N1–N6.
- `scene_limits::kMaxSnapshotBytes` = 1 ГиБ (shared mapping, 32-битные размеры
  без переполнения). Mailbox различает причину: 2 — переполнение пакета (понятное
  сообщение «Scene is too large…»), 3 — чужой ack, 1 — аллокация.
- Поэтапная загрузка (исходники, без сборки): `Mailbox::LimitToChunk` режет
  ревизию до 256 МБ — сначала камера/материалы/свет/настройки, затем целые
  единицы геометрии (Object+Mesh одного id, Particle/Curves). Невместившиеся слоты
  остаются без ACK, `_deferred` шлёт следующую ревизию сразу после ACK и не
  подтверждает generation до последней части; каждая ревизия проходит
  SceneModel::Validate. Дальше (ROADMAP): компактный shading record.

## Ноды: категории, группы, UV Context — исходники 2026-11-04, без сборки

- Имена категорий: builtin-ассет получает метаданные `strings_en-US`/`strings_ru-RU`
  (DataDescriptionDefinition с `net.maxon.object.base.name`) — формат, который читает
  GetMetaString (проверено MCP: у категории Nodes так же; plain NAME и meta-файлы для
  builtin игнорируются). Узлы Ramp: `exportedstring` имя «Knot/Узел» у бандла.
- Группы портов в теле нода: `ui.base.showgroupinportlist=true` у групп Principled/
  Standard Surface (без него группы только в Attribute Manager).
- UV Context: замок `uniform` + `uniform_scale`/`uniform_tiling` (векторы скрыты при
  замке, show-условия); команда «Cyclex: Add UV Context» (ID 1987654367) — выделенным
  нодам со свободным входом context создаёт и подключает UV Context, один Undo.
- Output Transform OFF: snapshot `identity`, без same-profile ColorProfileConvert.
- UV Context: замок XYZ включён по умолчанию (новый плагин, старых сцен нет).

## RenderView v4 — исходники 2026-11-05, без сборки (ветка claud3)

- Меню-бар диалога рядом с ≡ docker'а: **Cyclex** (Scene Converter, Save Image, Feedback/Log),
  **Add** (Camera, Area, Spot, Sun, Dome; Add Object/Light/Camera tag — существующие команды
  тегов на выделение), **Material** (Cyclex Material, Toon, Glass, Metallic, Translucent).
  Spot = RS Physical Spot, Sun = RS Infinite (Cycles Sun); без RS — native Spot/Distant.
- Тулбар: ▶ ❚❚ ■ ⟳ ⧉ (копия показанного кадра в буфер, CopyToClipboard), устройство,
  toggle **Final** и **Denoise** (Denoise перенесён из Render), RGBA/RGB/Alpha, камера,
  зум-комбо (Fit/Fill/25–400%/текущий %) + 1:1, ⚙. Поле зума и «%» убраны.
- Look: секция Preview (Greyscale, Clay render — бывшие B/W и Clay), OCIO config =
  Document / **Blender / Cycles** (вложенный plugin/res/ocio/blender, OCIO 2.5; View даёт
  Standard, AgX, Filmic, Filmic Log, False Color, Khronos PBR Neutral, ACES 1.3/2.0, Raw) /
  Custom file. Looks Blender (AgX Punchy и т.п.) Cinema API не выставляет — не подключены.
- References (бывш. Layers): Load image / **Snapshot** (текущий кадр без референса) /
  Clear; режим Over (по умолчанию, 50 %), Under, **Wipe** (референс слева, рендер справа,
  линия 1 px, Wipe %). Причина «не работает»: по умолчанию было Under под непрозрачным
  рендером, а канал RGB показывал только рендер — теперь RGB тоже показывает композит.
- Render: кнопка Render Settings… вверху; IPR only без дублей тулбара; блок Output (Final):
  состояние Save Here (вкладка Cyclex Render Settings) и кнопка Enable Save Here
  (включает Save в активных Render Settings, Undo).
- Source 2026-11-10 (не собрано, не запускалось): инспектор RenderView — filter chips
  вместо вкладок (Look / References / Render, мультивыбор, общий скролл), карточка
  «Written to file»; Save Here: Color of the file Match / Scene Linear / Custom; меню OCIO
  config в Render Settings. Пресеты (Asset Browser) и общий Look-редактор Display/View
  комбо в Render Settings — не сделаны (фаза 2).
- Source 2026-11-10 (не собрано): AOV — отдельная вкладка Cyclex Render Settings по
  раскладке Redshift (Mode, Base Filename `$prj_AOV`, Depth, группа Passes, опции Z),
  независима от Save Here (Job.beauty / Job.zdepth). Файл `<base>_Z.0001.exr|.png` по формату пасса (Format/Depth в опциях Z), всегда
  с расширением в имени. Не сделаны: диалог AOV Manager, Multi-Part EXR, Auto-Crop, Compression/Storage
  (нет ключей в публичном SDK), Batch Only (нет подтверждённого признака batch), остальные пассы.
- Source 2026-11-10 (не собрано): **Cyclex IPR** (preview_legacy.inc, `cinecycles_legacy`) заменён
  копией кода RenderView — стенд для пробы нативного UX. В копии: кнопки-переключатели
  (мультивыбор) Color / Output, AOV, References, Render; Greyscale и Clay render всегда видны над
  ними; Color / Output и AOV = `DescriptionCustomGui` на узле Cyclex Render Settings, у каждой
  скрыты остальные вкладки узла (`ModifyDescription` + DESC_HIDE), ПКМ-сброс/Undo/слайдеры как
  в Attribute Manager; ширина панели меняется перетаскиванием разделителя
  (BFV_GRIDGROUP_ALLOW_WEIGHTS, веса в BFM_WEIGHTS_CHANGED); самописные гаджеты
  Exposure/Gamma/Saturation/Display/Config удалены из копии. Обновление превью — по
  EVMSG_CHANGE + Tick. Старый код IPR — в git. Исходный «Cyclex RenderView (Test)» не менялся
  (там пока чипы). Проверка в Cinema: лишний tab bar, ПКМ-сброс, Undo, обновление превью — ждёт запуска.
- Слои AOV в меню каналов не добавлены: IPR передаёт только Combined (R6).
- Источник света с выключенным объектом не светит при Override (scene_incremental,
  scene_export).

## RenderView: раскладка v3 — исходники 2026-11-04, без сборки

- Меню диалога (под ≡ docker'а): Cyclex ▸ Create (Material, Toon/Glass/Metallic/
  Translucent, Camera, Area, Dome), Add UV Context, Scene Converter, Save Image,
  Render Settings, Feedback/Log. Кнопки создания убраны из тулбара.
- Тулбар слева: ▶ ❚❚ ■ ⟳ (рисованные глифы, Play/Pause с нажатым состоянием, Reload
  подсвечен при Reload Required), устройство, Final quality, Clay (toggle); каналы —
  меню RGBA/RGB/Alpha + toggle B/W (luminance поверх выбранного канала); камера; зум.
- Низ: одна строка — статус, качество, кнопка Log (счётчик предупреждений).
- Исправлен сдвиг подложки на 1 px: SetClippingRegion(x,y,w,h) получал w-1/h-1.

## N1–N6 ноды — исходники 2026-11-04, без сборки

- N1 Asset Browser: имена 7 новых нодов перенесены после include (было «Node Base»),
  лишние `defaultname` удалены; категория Cyclex под Nodes + Shader/Texture/Color/
  Vector/Input/Output из `res/assets/<id>/*.meta` (прежде сырой ID в Uncategorized).
- N2: новый материал = BSDF → Material Output; пресеты Cyclex Toon/Glass/Metallic/
  Translucent (command IDs 1987654363–366) в меню Cyclex и Material Manager.
- N3: сворачиваемые группы портов Principled/Standard Surface (Base/Reflection
  открыты), Coat/Sheen Color получили UI-записи.
- N4: Noise/Voronoi/новый Gradient Texture берут UV тега + UV Context при
  неподключённом Vector; вход `context`; GradientTexture=30.
- N5: вьюпорт приближает Glass/Metallic/Toon/Translucent и вычисляет Gradient.
- N6: Material Output `displacement`/midlevel/scale → Displacement=31 (Bump).
- Протокол MaterialNodes=2 (worker/client уровень), shared tests дополнены (не
  запускались). db изменены скриптами с проверкой JSON::PP. Подробно —
  [materials](reference/materials.md), [node-authoring](reference/node-authoring.md).

## Converter — native layout и Texture Color Space, 2026-11-04; source only

В ветке codex/converter макет перенесён в GeDialog: Target/Materials/Result,
Scene toggles, Texture Color Space, скрываемый fallback-блок, Summary / Texture
audit / Log. PNG Blender подготовлены через готовый sharp из сохранённых SVG;
нативные bitmap buttons имеют прямоугольную рамку. Данные audit реальные,
снимок строк без graph/document pointers, 2000 входов в таблице; остальное в Log.
После изменения сцены/настроек отчёт помечается устаревшим. Undo/режимы публикации
сохранены. Scope Lights/Cameras — весь документ, Override OFF, renderer switch ON.

From source node по умолчанию сохраняет поддержанный профиль; отсутствует → Auto.
Auto явно делегирует color decode Image Texture; data → Non-Color. Filename
Base Color больше не принуждает sRGB. Исходные метаданные проходят и через
fallback; неподдержанный/неоднозначный color profile в Source пропускает материал
с адресным сообщением. Worker/wire/asset IDs и runtime IPR policy не менялись.
Двойная gamma не доказана. Сверка исходников/SDK и diff; сборка, установка,
тесты и Cinema не запускались. Контракт — [materials](reference/materials.md#converter-texture-input-policy).
Standalone [макет](../prototypes/converter/Cyclex-Converter.html) остаётся демонстрацией.

## Собрано 2026-11-04, не установлено агентом — local-20261104-130535-391

- По команде пользователя Release Plugin+Worker: build/manual/20261104-130535-391-all,
  complete=true, observed inputs unchanged, 0 compile errors (plugin/worker).
  Cyclex.xdl64 SHA 2AEE7B72ED487F98E8601137BE616AE81220449AB81271CE2CCBBB43AD70958A;
  worker local-worker-20261104-130535-391 SHA
  6CC5746DB055AC63655023D9D7970C2B4B65C9D5139C1C28C540389D29D64475.
  Включает M6–M8 (коммит 89f7fd8), ревью-исправления f86ec01 и H1 Curves (ниже).
- Первые четыре попытки упали на коде M6–M8, ранее не компилировавшемся; исправлено:
  MAXON_ATTRIBUTE в material_gradient.h запускал генерацию module registration
  (register.hxx), под которую проект не настроен → режимы интерполяции стали
  LiteralId-traits (GradientSampler нужен только GetId().GetHashCode()); Maxon
  headers material_gradient.h подключены до `<windows.h>` (detect_win_macros);
  `final` снят с компонента GradientPreview. Логи: build/logs/manual/20261104-13*.
  Замену выполняет пользователь; тестов/host запусков агент не делал.

## H1 native Spline Curves — исходники 2026-11-04, без сборки

- Подготовлен opt-in Object Tag → SplineObject::GetLineObject → owned CurveDesc1 →
  native Cycles Hair/Object. Root/Tip Radius, Rounded Ribbons/3D Curves/Linear,
  segments/closed, local keys/radii + transform + single inherited material,
  visibility/rays/holdout/pass ID. Default OFF; Sweep profiles сами не включаются.
- Geometry hash/stamps и отдельный matrix/props delta; Draw не читает points и не
  вызывает spline interpolation. Material reference удерживается; tombstone
  освобождает curve payload в mailbox/model и Hair/Object в worker. Новый
  CurveDesc=1 проверяется перед отправкой; старые scenes без opt-in не требуют его.
- Добавлены bounds/finite/domain проверки и исходники shared contract cases, включая
  tombstone/pruning и запрет неполного восстановления; они не запускались. Native readback проверяет keys/radius/starts/shader/transform/
  properties; geometry trace учитывает curve uploads. Source review и diff only.
- Это H1 foundation, не закрытая приёмка: cache/Cloner instances и strand attrs не
  подключены; image/UV/Normal binding на curves адресно отклоняется. Closed seam
  и cubic interpolation требуют визуальной проверки. Один material на объект.
- H2 Hair render-strands и Principled Hair **ещё не реализованы**. Public lib_hair.h
  различает GetGuides/GetDynamicGuides и GenerateHair; guides не выданы за готовый
  groom. Следующий адаптер должен установить lock/ownership, render-doc context и
  снять bounded snapshot готовых strands, без симуляции из Draw. Particle Custom
  Objects/typed User Data этим не реализованы; прежние PointCloud paths сохранены.
- Состояние/границы: [geometry](reference/geometry.md), приёмка H1/H2 в TODO.
  Backup перед правками: build/backups/curves-source-before-20261104-010856.zip.
  Текущая установленная пара не менялась; **build/test/host/IPR/Final/install не
  запускались**, новых результатов CPU/OptiX/C4D2027 нет.

## Материалы M6–M8 — подготовлены только исходники 2026-11-04

- По текущему поручению добавлены 14 входов существующих Principled/Standard
  Surface: SSS (method/radius/scale/IOR/anisotropy), anisotropy/rotation/tangent,
  thin film, specular tint, diffuse roughness и coat normal. Старый type1/17
  параметров сохранён; расширенный type22 используется только при отличии новых
  входов от defaults или связи. Сравнение defaults — в точности wire Float32.
- Семь новых assets в Cyclex: Translucent, Glass, Metallic, Toon, Noise 3D fBM,
  Voronoi 3D F1 Euclidean и Color Ramp. Typed capture → MaterialDesc6 → native
  Cycles factories/setters/clone/readback; отдельного BSDF/noise/SVM ядра нет.
- Ramp: штатный variadic gradient Maxon, black→white defaults через public
  DescriptionFinalizers, gradient preview provider и owned 256×Float32 RGBA
  таблица для native RGBRamp. Цвет обрабатывается существующим document→linear
  путём; alpha остаётся данными. Вьюпорт умеет Ramp, Noise/Voronoi и новые BSDF
  имеют адресный fallback; это не равенство viewport и Cycles.
- Новый worker объявляет `MaterialNodes=1`; перед каждой отправкой graph revision
  клиент проверяет capability. Прежние IDs, envelope1, MaterialDesc6, старые
  типы1–21 и первые17 PBR sockets сохранены. Particle negotiation не захватывает
  новые ID по ошибочному сравнению диапазона.
- Добавлены исходники контрактных проверок, EN/RU labels, диапазоны интерфейса,
  [контракт](reference/materials.md#materialnodes1-подготовленные-исходники).
  Чтение SDK/pinned source, семантический diff JSON и `git diff --check` — только
  source review. **Не собиралось, тесты не запускались, не установлено, host/
  IPR/Final не проверены.** RS/classic converter не получил новую SSS/Ramp
  трансляцию: прежние предупреждения и сохранение собственных графов остаются.
- Резервные копии перед сериями правок: build/backups/materials-extension-before-
  20261104-000310.zip, materials-authoring-before-20261104-000914.zip,
  materials-viewport-before-20261104-001203.zip и
  materials-review-before-20261104-001932.zip. Это scoped source backups;
  установленная пара ниже не заменялась. Автоматически patch scripts не повторять.
- Code review M6–M8 (2026-11-04, по запросу пользователя, только diff после f86ec01)
  и исправления в исходниках: Ramp linearize только при полной таблице (до этого
  ValidParameter шёл после записи); NaN/Inf Fac не превращается в индекс viewport Ramp;
  hash Ramp включает node/socket; чужой нод на Vector/Normal входе снова отклоняется
  адресно (не плоская нормаль); defaults отсутствующих портов — по типу нода (Glass/
  Metallic IOR не 0, цвета не чёрные); Solo нового BSDF — адресное Info вместо тихого
  0.8; INTENT_GRADIENTAVERAGE отдаёт один усреднённый цвет; ExtendedSurface — один раз
  на новый узел; Noise/Voronoi Info — один раз на провайдер; проверка «новый узел»
  в legacy snapshot читает только узел 0 с проверкой размера. Не собрано.

## Установленная пара

> Актуальная пара с 2026-11-12: plugin + worker **local-20261112-225535-883** (разделы V2/Hair вверху). Ниже — история пары от 2026-11-03.

- Plugin **local-20261103-212936-732** + worker **local-worker-20261103-205846-914**.
  Установил пользователь; агент подтвердил загрузку по Feedback `plugin.identity`/
  `worker.identity` (журнал Cinecycles-Feedback-127840-*). Пакеты:
  build/manual/20261103-212936-732-plugin (Cyclex.xdl64 SHA 779D154F…3551A6A2E) и
  build/manual/20261103-205846-914-all (worker SHA 45722FA2…80B0E238); оба complete=true,
  0 errors/0 warnings в изменённых файлах. Состав — раздел ниже.
- Откат: прежняя пара plugin **local-20261102-213406-080** + worker
  **2026.11.02.worker-lights-v1**, [отчёт установки](releases/current.md). Новый
  receipt установки агентом не создавался (замену делал пользователь).
- После замены RenderView однократно потребовал указать папку worker
  («Select the folder containing cinecycles_worker.exe»): это настройка, не сбой.
- Поставка содержит **Cyclex IPR** (1987654321, legacy code пакета171814) и
  **Cyclex RenderView (Test)** (1987654360), отдельные UI/frames/lifecycle,
  общие capture/worker, один observer, запрет второго worker до cleanup.
  Final останавливает оба. [Контракт](reference/ipr.md).
- Включены прежние image drop/category/visible names, Scene Converter с
  Lights/Cameras/Renderer ON, Camera/Light/Object Override, ресурсы tag descriptions
  и иконок, native/RS light adapter и PointCloud fixes. Их наличие в поставке
  не означает подтверждённую правильность каждого сценария.
- Цели: C4D2026.3/2027 Windows x64, CPU/OptiX; SDK2026.3. Cycles закреплён на
  a456b761034dda42c32eef9f4aae0fa5a5c9f604, kernel/SVM не изменялись.
  Git HEAD на начало упорядочения был583eff1; local build ID не является commit.

## Ранее подготовленное (I2–I5, P2, M1–M4, D1, B1, R5, R6) — теперь в установленной паре

Ниже прежний список; всё это вошло в сборки 205846-914/212936-732. Host-приёмки
каждого блока по TODO по-прежнему нет.

- Автономное поручение2026-11-03: выбирать и реализовывать исходные задачи без
  build/test/host запусков, остановиться до остатка5% пятичасового окна. Backup
  исходного рабочего дерева: build/backups/20261103-autonomous-source-before.
- I3 подготовлен: семь native Description tabs Sampling/Light Paths/Denoising/
  Film-Alpha/Color-Output/Performance/System, название Cyclex без Prototype.
  Saved setting/plugin IDs и значения не мигрируются. IPR Reset Samples теперь
  имеет согласованный default1024, Final4096. Picture Viewer — первая вкладка.
- I4 подготовлен: общий PrepareStraight/PrepareAssociated для линейной коррекции
  RenderView и native PV, document flag CorrectionsEnabled3910 (missing=true),
  checkbox в обоих интерфейсах, сохранение ручных значений при OFF, readonly
  processing chain. OCIO-only controls выключаются в Basic/linear режимах;
  display conversion остаётся у preview converter/Cinema, alpha не меняется.

- P2 Color/Alpha/preset подготовлен: два typed output assets в категории Cyclex,
  UTF8 fixed names → existing AttributeNode19/20; явная команда1987654361 создаёт
  связанный материал без переназначений, один проверяемый Undo. Uniform viewport
  white/opaque помечен как приближение. Старые IDs/wire/worker не менялись.
  Общая команда создания также проверяет StartUndo/AddUndo и вызывает native
  Update(false,true) после вставки. Typed User Data не реализован.
- M1 source follow-up: empty TakeOutput до первой итерации больше не объявляет
  final; отдельный terminal failure завершает ошибку подготовки. Диагностика
  fallback/provider видна также вне V0. Локальные файлы читаются напрямую через
  SDK IsAccessible; virtual URL cache pin удерживается до конца decode. Initial
  texture load пользователя не принят.
- M2/M4 source follow-up: RS sRGB/Raw сравниваются без регистра, явный Linear
  Rec.709/sRGB сохраняется как linear_srgb в IPR и конвертере; Cubic/Smart не
  заменяются на Linear. Неизвестные explicit profiles диагностируются, ссылки
  остаются. Конверсия gamut ACEScg и причина высветления сцены не заявляются.
- D1 source follow-up: Feedback учитывает severity при повторе; соседние равные
  local messages занимают одну queue entry с occurrences, worker payloads не
  объединяются. Wakeup — empty→nonempty, один drain — одно итоговое UI-событие,
  защита от reentry. Drain ограничен entry prefix и кооперативным dequeue target4ms,
  продолжение ставится событием; export/shutdown форсируют entry prefix. JSONL
  repeat aggregates1s/entry и итоговые counts при
  resolve/export/trim/shutdown; active warning count не меняется при failed trim.
  Host/performance-приёмка D1 остаётся открыта.
- D1 material polling подготовлен: соседние selected/background checks одного
  материала объединяются в проходе PollMaterials; первая capture сохраняет stamp.
  Ожидающий IO граф перечитывается после нового ready в существующем owned cache,
  а не на каждом poll. Этот gate общий для IPR, Live OFF resource completion и
  Final. Dirty/graph stamps, forced capture и резервный sweep2s сохранены.
  Rotating registry получает хотя бы одну ещё не проверенную запись даже после
  дорогого selected capture; 2ms остаётся кооперативной целью, не hard latency.
  materialCaptures учитывает фактические translations во всех маршрутах.
  Это не доказанное устранение M1/S1–S4 и не полное устранение graph rereads.
- I5 Pause/Resume подготовлен только для RenderView Test: native button2055,
  owned atomic request generation/ACK, общий transport с named PreviewControl=1,
  новые control messages21/22 без смены envelope1/MaterialDesc6/feature bits.
  Worker render thread использует public Cycles Session::set_pause; idle хранит
  политику. Capture/deltas удерживаются до Resume ACK, кадр/Look/PNG доступны.
  Stop будит wait-for-work переходами флага после cancel; bounded ACK timeout
  адресен, долгий confirmed pause не считается frame timeout. Ни lifecycle,
  ни S2 исправлением не объявлены: CPU/OptiX/host приёмки не было; Release ниже.
- M3 UV provenance подготовлен: source binding.uv_source Info показывает
  выбранный тег/владельца, linked/cache identity, polygon domain и причины
  отбрасывания первых8 native UV maps. Worker binding warning содержит имена
  flags, node/type последнего UV failure, статус selected/requested UV и
  ограниченный inventory attributes/authored names. Изменённый inventory
  обновляет warning даже при прежних flags; одинаковый текст не повторяется.
  UTF-8 labels не режутся внутри символа. Wire/выбор UV/shading не меняются;
  потеря UV Corn Plant не локализована и не объявляется исправленной.
- I4 error-path follow-up: checked native OCIO mode/config Set/GetParameter,
  string/filename datatype allowlist, отказ при documented dummy converter или
  отсутствующих required profiles. Display OFF не грузит unused config/списки;
  отказ смены Look восстанавливает controls, Undo проверяется до записи, после
  FileSelect проверяется active document. Расчёт профилей не меняет исходный
  документ; worker/wire не меняются;
  прежний S4 не объявляется локализованным/исправленным.
- Этап1 RGBA: Float32 RGBA отдельно от экранного checker/RGB8, атомарная
  публикация frame IDs, PNG с настоящей alpha и закреплением кадра до FileSelect,
  alpha-over слоёв. Reference читается SDK native loader через RGBf/GRAYf без
  8-bit промежуточной alpha. PV проверяет Float32 alpha buffer/ошибки записи,
  Team связывает master alpha также для существующего слоя.
- Bounded preview.ui.phase и preview.ui.color_types в существующем Feedback
  JSONL для расследования S4. Это диагностика, не доказанное исправление crash.
- B1 source-only: manual_build.ps1 подготовлен для source.zip/manifest, SHA
  outputs/configs/tools, отдельного local-worker ID, guard observed inputs/HEAD/
  Cycles core pin и атомарного receipt/latest. Отказ оставляет complete=false и
  partial package; версии headers не затирают замеченную параллельную правку.
  Release All helper выполнен; исправлена передача backup path в File.Replace
  под Windows PowerShell. CheckOnly/error-path suite не запускались. Это не
  isolated build/full runtime/matching PDB: эти части B1 открыты. Границы — DEVELOPMENT.
- I2/R5 source follow-up: common inverse-alpha сохраняет positive a<1e-8;
  отдельный Save Here VideoPost1987654362, EN/RU/native token UI, owned final RGBA,
  common Look masks, PNG8/16/EXR16/32 и Separate Alpha подготовлены. Encoding после
  worker success; files — temporary/rename, existing output требует explicit
  Overwrite. Alpha allocation/association требуют host-приёмки: иной depth даёт
  отказ без записи. Region/NET/post layers/dithering не подключены.
- R6 начат только catalog/dependencies pinned Cycles; все export routes=false,
  галочки [X]. Worker pass requests/transport/EXR layers не реализованы. No wire/
  MaterialDesc/feature mask изменения; нельзя объявлять AOV рабочими.
- По команде приёмки I3/I4/I5/P2/M1/D1 прослежены source paths Description→saved
  profiles, common Look→presentation, request/ACK→native Pause, Color/Alpha→preset,
  provider TakeOutput/readiness и queue/severity/journal Feedback. Это чтение,
  не доказательство правильности в host. Новые literal/malformed PreviewControl
  cases добавлены в protocol_v1_tests; target собран, один прогон190 checks/0 failures.
- Впервые собраны в непоставленном пакете 151921-182, затем вошли в установленную пару.

## Работа 2026-11-03 — в установленной паре, host-приёмки нет

Статус каждого пункта: исходники → собрано → установлено пользователем. Агент
тестов/render-сценариев не запускал; наблюдения ниже отмечены источником.

**Ревью коммита f86ec01 (2026-11-04), исправления только в исходниках, не собраны:**
«Final quality» теперь меняет и число сэмплов IPR (EffectiveIprSamples в Test и
legacy); вытеснение подготовки кадра новым Look ограничено двумя подряд (кадр
публикуется и во время drag), вытеснение full-кадра interactive-кадром — как раньше;
scratch подготовки ужимается после большого кадра; гистограмма досчитывает
пропущенный по частоте последний кадр через Timer; Save Here: Straight активен и при
Separate Alpha, [историческая заметка: режим Output Color/Auto заменён на Color of the file Match/Scene Linear/Custom, source 2026-11-10];
выделенный в Material Manager материал — recovery sweep 2 с без лимита, остальные
30 с; диагностика `material.values` удалена; текст `render.alpha_source` различает
Cinema Save и Save Here. Оставлено осознанно: Alpha Channel/Save Here Alpha делают
фон прозрачным и в IPR (WYSIWYG с файлом).

- **RenderView Test, нативный v2 (I7 этап 1).** Раскладка по
  Cinecycles/Cyclex-RenderView-v2.html: toolbar (каналы, камера, zoom/Fit/1:1, Add,
  Save PNG, toggle inspector) / изображение + inspector (гистограмма, вкладки Look,
  Layers, Render, строки label|control) / transport + статус. Control IDs/обработчики
  прежние. Гистограмма — owned bins, DrawMsg не читает кадр. [Контракт](reference/ipr.md#два-интерфейса).
- **Подготовка кадра.** ParallelFor полосами по 8 строк, общий const
  ColorProfileConvert, новый Look snapshot прерывает начатую подготовку. Выигрыш
  против прежних ~600 мс на 1920² не измерен; потокобезопасность конвертера выведена
  из MAXON_REFERENCE_CONST/const Convert.
- **I6 HTML-спайк — закрыт и удалён.** Собирался как 191639-928. Наблюдение
  пользователя: мост JS↔C++ 3–5 мс, 0 потерь; Look→frame 608 мс (605 мс — CPU
  подготовка, не мост); вёрстка/DPI/второй монитор неприемлемы. Решение: нативный UI.
- **I8 один профиль Render Settings.** Final IDs — общий профиль; «IPR only»
  (Samples/Adaptive/Noise/MinSamples/Denoise*/interactive) отдельной группой;
  «Final quality»/«Preview with Final settings» (3814). Controls читают сырой
  IPR-профиль (и legacy IPR). IPR старых сцен с отличавшимися Light Paths/Film/
  Performance теперь берёт Final. [Справочник](reference/render-settings.md).
- **I2 источник альфы.** Save > Alpha Channel или Cyclex Save Here Alpha включают
  Cycles Film Transparent (раньше файл получал alpha=1); IPR/Final/Team server+client;
  Feedback `render.alpha_source`. Associated RGB + Float32 alpha без изменений,
  I2-gate (Straight ON/OFF в host) открыт. [Контракт](reference/ipr.md#rgba-и-граница-сохранения).
- **R5 Save Here.** Color of the file 5008 (source 2026-11-10: Match RenderView /
  Scene Linear в OCIO rendering space, напр. ACEScg / Custom; прежний Auto удалён,
  см. reference/render-settings.md), EXR всегда premultiplied, невстраиваемый
  профиль → предупреждение. Gamut Cycles→ACEScg — допущение (M2).
- **D1 расписание материалов.** Журнал подтвердил полную ре-трансляцию каждого
  материала каждые ~2 с. Теперь здоровые — раз в 30 с и не больше одной за проход;
  image IO/placeholder/Clay — 2 с. Mailbox и раньше отбрасывал одинаковые значения.
- **Чёрный новый материал — исправлено в worker.** Наблюдение пользователя: новый
  Cyclex материал чёрный до правки Base Color, после Reload нормальный. MCP-чтение:
  граф цел, base 0.8. Причина: pinned Cycles компилирует шейдер с reference_count 0
  пустым SVM; worker теперь вызывает `Shader::tag_used` перед `set_used_shaders`
  (меш, pointcloud), как Blender. Временная диагностика `material.values` удалена после ревью 2026-11-04.
  Наблюдение пользователя после установки 205846-914: в журнале новые материалы
  приходят как Cyclex graph surface base 0.8; визуальное подтверждение не записано.
- **Add в RenderView.** Cyclex Material (+назначение на выделенные, UVW, Undo),
  Camera (из текущего вида + Cyclex Camera tag), Area/Dome (Redshift Orslight или
  native Area/Sky + Cyclex Light tag), Converter.
- **Теги** Cyclex Camera/Light/Object: категории — вкладки AM рядом с Basic/Tag;
  IDs/значения не менялись.
- **Node db.** 23 скалярных порта + Coat/Sheen двух поверхностей — Maxon number
  slider, шаг 0.001, предел для весов 0..1. Новый материал без пустого UV Context
  (неподключённый Context = основной UV).
- **RS Dome HDRI.** Сообщение пользователя «EXR не подтягивается». MCP/журналы: asset
  hdr-light-studio_14.exr разрешён во временный файл, worker загрузил (Updating Images
  172 мс), camera contribution 1. Ошибка не подтверждена — студийная HDRI почти чёрная;
  нужна проверка обычной HDRI.
- **MCP Cinema** (127.0.0.1:5556, adapter 1.0.0.26, C4D 2027.0.0) использовался агентом
  только для чтения сцены. Токен не сохранялся.

## Разрешённая сборка и shared-тесты

- 2026-11-03: пользователь отдельно разрешил Release Plugin+Worker, сборку и один
  прогон ровно шести shared targets без установки и host/render.
- Успешный пакет: build/manual/20261103-151921-182-all, compile/package exit0,
  complete=true; все34 output files и source archive/manifest сверены SHA-256.
  HEAD из receipt: 74035f183b8d8ef88d8f9361594472203e96b18a; commit агентом не создавался.
- Plugin SHA D7B19237D41C25DB2173188363D61FC6C9E2A1BE94F07CE8BD34279FB38581F6;
  worker SHA 9711BE0F9DCA91E223169666A9967C7A63519E5CDC5C1747EAEB5CACB96548EA.
- Один CTest invocation: protocol_v1/pass_buffer/scene_snapshot/preview_foundation/
  scene_delta/render_settings — 6/6 PASS, 0 failures. Protocol190 checks/0 failures.
  Это wire/model/CPU-buffer tests без worker/host/GPU; они не подтверждают реальную
  Pause/OCIO/Description/viewport/particle/Feedback работу в Cinema.
- Receipt/JUnit/full test log: build/acceptance/20261103-151921-182/.
  Build logs: build/logs/manual/20261103-151921-182-all. Неудачные попытки151228-959,
  151412-359 и151615-504 сохранены как incomplete; последняя с успешной компиляцией,
  но отказом упаковки. Причины исправлены: iferr block, SDK namespace/DescLevel/
  const/String/integer overloads, constant /WX test expressions и File.Replace.
- Installed DLL/runtime worker хэши повторно прочитаны и совпадают с прежним
  installation receipt. Не устанавливалось. Symbols в новом helper не собраны;
  style/compiler warnings сохраняются в логах. S1–S4 и host acceptance открыты.
  После сборки исправлены только CRCRLF в helper и документация; product sources
  не менялись. Package source archive хранит точный исходный снимок успешной сборки.

## Наблюдения пользователя и границы доказательств

- **Ручное сообщение пользователя:** повтор вылета22:01 на213406; позднее
  уточнено действие в старом интерфейсе. В native report тот же fault site
  Cinema4D.exe+0x33DC3/null read0x20 и12 BaseContainer CRITICAL. Это один открытый
  инцидент S4, но общая причина и её исключительная связь с legacy не доказаны.
  [Факты и гипотезы](issues/stability.md).
- **Ручное сообщение пользователя:** новый RenderView Test сейчас работает;
  цветовой интерфейс требует доработки. Это первичное положительное наблюдение,
  не PASS пяти сценариев I1 и не закрытие S4.
- **Чтение MCP более ранней161804:** NodeSpace доступен, tag layouts ещё пустые;
  затем исправления ресурсов собраны/установлены. Три текущих tag layouts/icons
  формально не приняты. [Диагноз](issues/materials-viewport.md).
- **Агент:** чтение исходников/SDK/native reports и diff; при установке213406
  сверены артефакты. Runtime-приёмка I1/I2/Final/NET не выполнялась агентом.
  Пользовательские ручные наблюдения этому утверждению не противоречат.

## Реализованный объём и технические границы

- Persistent worker/IPR/deltas/epoch/ACK/shared memory, evaluated geometry/cache,
  normals/UV/Phong/assignments, transforms и generated objects.
- Own Cyclex / Cycles (Blender names) graphs, native/RS/classic reader и немодальный
  Scene Converter. [Материалы/конвертер](reference/materials.md),
  [NodeSpace/drop/category](reference/node-authoring.md).
- SDK viewport provider своих графов, Feedback/JSONL/identity/binding diagnostics.
- Native/RS light types и LightDesc1, Camera/Object overrides;
  [свет](reference/light-settings.md), [теги](reference/tag-settings.md).
  Units/projections частично приблизительны, host/NET-приёмка открыта.
- Render Settings54 поля, общий Final capture, PV/Advanced/Team adapters;
  [поля/API](reference/render-settings.md), [матрица](reference/render-compatibility.json).
- PointCloud/ParticleSetDesc1 с typed RGBA, limits/tombstones/visibility/material;
  [wire и текущие режимы](reference/particles.md).

## Что не принято

Открыты CUDA/Stop/host crashes, first viewport texture load, высветление части
IPR и Corn Plant MissingUv. Не подтверждены native alpha association/Straight
Alpha/PNG16/EXR, Region/teardown/VRAM и Team Render на двух машинах.
Source prepared и implemented_unverified не означают verified. Все критерии
собраны в TODO; список намерений и этапы2–5 находятся только в ROADMAP.


## Сверка Blender/Cycles без запуска

2026-11-03 чтением portable allowlist, worker factories, cache traversal и pinned
Cycles подтверждена граница: Surface/частичный Principled + ParticleSetDesc1 есть;
отдельных Hair/Curves/Volume/mesh-instance descriptors нет. Polygon caches не
доказывают native spline или сохранение geometry instancing. Инвентарь и будущий
объём внесены в ROADMAP, ID — в TODO; код/сборка/установка не изменены, тесты и
MCP/host/render не запускались. Текущая пользовательская работа частиц этим не
снимается; Custom Objects остаются отдельным отсутствующим режимом.

## Следующие шаги

- Host-проверка установленной пары пользователем, по TODO: новый материал без
  Reload (worker tag_used), вкладки тегов, слайдеры нодов, раскладка RenderView на
  втором мониторе, Look-отклик 1920², Final quality, Alpha Channel → прозрачный
  фон в PV/файле, Save Here EXR Auto, RS Dome на обычной HDRI.
- I7 продолжение: цепочка Look (WB, Tone, Wheels, Curves через SplineData, LUT,
  Vignette) в Render Settings с пином «в файл» на стадию, DescriptionCustomGui во
  вкладке Look, сведение цепочки в 3D LUT. GPU-вывод отложен (private HWND).
- Открыто прежнее: S1–S4, I2-gate, M1/M2/M3, R5 post layers/dithering, R6 AOV,
  B1 matching PDB/receipt установки.
- Каждая сборка, установка и host/render запуск — по отдельной команде пользователя.
  MCP Cinema — только с разрешения на конкретное действие; чтение сцены разрешалось.
  Прежние source snapshots и baseline — build/backups/20261103-*.

## Свет / конвертер / профили текстур — исходники 2026-11-05 (не собрано)
- Регресс: выключенный свет давал `Light is not supported by Cycles` (exporter пропускал объект, incremental ждал ровно 1 light). Теперь `scene_export.cpp` пишет запись с нулевой strength; Override по-прежнему не может включить выключенный объект.
- Конвертер: неизвестный/конфликтный профиль текстуры больше не блокирует весь материал (`[BLOCKED COLOR SPACE]`), текстура → Auto + строка `[COLOR SPACE APPROXIMATION]` в отчёте.
- RS-имена профилей: `lin_srgb`/`lin_rec709`/`Utility - Linear - sRGB` → Linear sRGB (раньше `lin_srgb` ошибочно шёл как sRGB); ACEScg/AP1 → новый профиль ACEScg; Non-Color/Data → Non-Color.
- ACEScg: значение 4 Image Texture `colorspace` (node db EN/RU, wire `v<=4`, worker OCIO space `ACEScg` = матрица AP1→Rec.709 D65 Bradford, вьюпорт — та же матрица). ACES2065-1 и прочие → Auto с предупреждением.
- Не найдено ограничения «один тег на объект» ни в конвертере (`GatherTags` перебирает все Texture Tag), ни в IPR (`FaceAssignments`). Ждём отчёт конвертера по Social_v7.
- N7 превью текстурных нодов (исходники): Image/Gradient/Ramp/Mix/Adjust/Mask/RGB→BW/RGB Split/Normal Map/Bump в Node Editor и Attribute Manager рисуются CPU-evaluator вьюпорта по UV 0..1; материал и BSDF остаются плоским квадратом (Glass/Metallic/Toon берут `color`). Planы N8 (Noise/Voronoi CPU) и N9 (шар материала) — в TODO.
- N8 CPU Noise/Voronoi (исходники): порт ядер Cycles для превью нодов и вьюпорта; evaluator считает строки параллельно на всех ядрах. GPU в API превью Cinema недоступен.
- L2 RS Sun & Sky (исходники): `Orssky` переводится в Cycles Sky Texture (World) через поле LightDesc `kSky`; связанный RS Sun остаётся Cycles Sun, диск неба тогда выключен. IPR Add: Camera создаёт RS Camera, новый пункт Sun and Sky. Viewport Widget (режим по умолчанию): направление солнца = −Z объекта (как у RS Sun), меняется при вращении без полного перечитывания; Add → Sun and Sky ставит угол как у Sun.
- Support Cyclex... (исходники): команда `kCyclexSupportCommandId` открывает https://boosty.to/dorfee/donate через `GeOpenHTML`; последний пункт меню Cyclex (после разделителя) и меню Cyclex в RenderView.
- UI поверхностных нод (собрано `local-20261116-203147-896`, не установлено агентом, не проверено). Cycles (Blender names) `principled`: порядок и короткие подписи Blender 4 Principled BSDF (корневые Base Color/Metallic/Roughness/IOR/Alpha/Normal, панели Diffuse, Subsurface, Specular, Transmission, Coat, Sheen, Emission, Thin Film). Cyclex `standard_surface`: группы и подписи Redshift Standard Material (Base, Specular, Transmission, Subsurface, Sheen, Thin Film, Coat, Emission, Geometry). В обеих Subsurface Method — выпадающий список без порта (`constantparameter` + `hideportinnodegraph`); UV Context — порт в конце. ID портов/групп не менялись; единицы оставлены в подписях (м, нм, обороты). Подписи пунктов enum — внутренние ID (строк enum в базе нет). Нет в обеих относительно Blender: Thin Wall, Dispersion Scale/Abbe. Интерфейс плагина только на английском: видимое имя семейства «Cycles (Blender)» → «Cycles (Blender names)» (код, описания, конвертер), ресурсы ru-RU (база нод, категории ассетов) — копии en-US. После сборки 203147-896 заголовки групп в теле ноды не появились; в исходниках (не собрано) группы вложены, как у RS Standard Material: родительская группа Base Properties (Cyclex) / Principled BSDF (Blender names, вместе с корневыми портами) под Inputs, секции внутри неё. Причина «групп нет» (проверено через MCP: описание AM ноды, все группы на корне 1000491, порты без групп → во вкладке Preview): значения ui.base.groupid в базе нод были типа net.maxon.datatype.id, а SDK объявляет GROUPID как InternedId (RS/SDK пишут net.maxon.datatype.internedid). Исправлено во всей базе (342 значения), только ресурсы, не установлено.
- N9 шарик BSDF-ноды (собрано `local-20261116-203147-896`, не установлено агентом, не проверено): нода, которая не является источником Surface у Material Output (например входы Mix Shader), рендерит свой шарик — в клоне материала её выход `shader` подключается к Surface; кэш шариков ключуется по graph+путь ноды+размер. Раньше все BSDF-ноды показывали шарик всего материала (наблюдение пользователя на triplanar-test).
- N9 превью материала шариком (исходники): провайдер `ShaderBallPreview` рендерит `res/preview/Shaderball.c4d` с клоном материала через `RenderMaterialBall` (worker_bridge.cpp); текстурные ноды остаются на CPU-превью, у них добавлен `ispreviewport` на основной выход.
- Приоритет активной сцены у шариков (исходники 2026-11-17, не собрано, не установлено, не проверено): `RankBalls` (worker_bridge.cpp) перед каждой выборкой помечает шарики других открытых сцен и снимает шарики закрытых; `PopBall`: Node Editor → активная сцена → остальные; `ShaderBallTask::Document()` (material_nodes.cpp). Наблюдение пользователя (не проверено агентом): при нескольких открытых сценах миниатюры активной сцены оставались серыми, пока 3 worker'а были заняты шариками других сцен; закрытие других сцен помогало.

## macOS: шарики / квадрат / Ramp — исходники 2026-11-10 (не собрано)
- Шарики материалов: отклонённый worker'ом delta или упавшая сессия больше не теряют задачу — `RetryBall` ставит её в начало очереди (до 2 повторов, новый worker); отмена сессии (код 9) не считается сбоем (`cancelEnd`). macOS: `Shaderball.c4d` сохранён с OptiX → `BallDevice` подменяет на Metal.
- Квадратное превью: если в Surface у Material Output подключена текстурная нода, превью материала = CPU-квадрат этой текстуры (`SquareSurfaceSource` → `ViewportTextureProvider`), не шар.
- Ramp `org.cinecycles.node.ramp` = Gradient + Color Ramp в одной ноде, как RS Ramp. Группы Input (UV Context, Source Auto/UV Map/Alt, Alt Input, Mapping = 7 типов Gradient), Adjust (Exposure, Old/New Range Min/Max, Invert), Ramp (knots). Имя «Ramp (Gradient, Color Ramp) [Cyclex]» — находится поиском по всем трём словам. Захват `VisitRamp`: Gradient Texture/Alt → MULTIPLY_ADD (`a*f+b`, только не identity) → Color Ramp; новых типов wire нет, worker не меняется. Старые Gradient/Color Ramp оставлены для старых сцен, переименованы «(legacy, use Ramp)». Default knots — общий `SeedRampKnots`.
- Не сделано из RS Ramp: Noise Amount/Frequency, Texture Space, Load/Save Preset, конвертер RS Ramp → Cyclex Ramp.
- 2026-11-10 доп.: Alt Input у Ramp вынесен наверх ноды (виден в Node Editor, туда подключается текстура для перекраски). Строки интерполяции knots (Smooth/Cubic/Linear/Step/Blend/Cubic Bias) с иконками Cinema `&i<id>&` (id из SDK example.nodes). macOS: worker по умолчанию ищется в `<предки плагина>/build/cycles-install-macos` и `~/Dev/Cyclex-Cycles_for_C4D/build/cycles-install-macos`; устаревший `cinecycles.ini` больше не блокирует поиск. Шарик, не полученный после 3 попыток, ставится фоновой задачей с refresh — Material Manager обновится сам.
- **Откачено 2026-11-19** (вместе с «Unload hidden objects»: после установки IPR непрерывно слал дельты в статичной сцене; после отката дёрганье пропало, по словам пользователя). Исходники обеих правок: `local/backup-uncommitted/ipr-unload-hidden-and-dome-grade-20261119.patch`. Описание ниже — что было в патче.
- L4 RS-свет (исходники 2026-11-18, не собрано, не установлено, не проверено): RS Area/Portal Spread читается (`π·0..1`, `light_source.h`), RS Portal берёт `PORTAL_SIZEX/Y`; Color Mode Temperature → `KelvinToColor` (6500 K нейтрален); RS ray scale 0 → флаги `NoDiffuse/NoGlossy/NoTransmission/NoScatter` (kField биты 64..512, `LightVisibility` в worker, verify в `delta_scene.h`; маска `kKnownFlags=1023`); warnings для Bi-Directional/Opacity/Decay/Falloff Curve. Нужны plugin и worker вместе; Spread-калибровка по картинке не проведена. Legacy snapshot-путь не расширялся. Очередь: TODO L4/L5.
- L4 Dome/warnings (исходники 2026-11-18, не собрано): LightDesc `kGrade` (Light field 17) несёт RS Dome Hue/Saturation/Gamma в worker `WorldGraph` (HSVNode/GammaNode только при не-нейтральных значениях; поле в hash World); Rotate on Horizon поворачивает u/normal Dome в плагине; warnings для Include/Exclude (RS/C4D, `LightListCount` через `InExcludeData` — не компилировалось), Back Plate, Sun Saturation/Red-Blue/Horizon. Light Linking, Tex1, Back Plate, Bi-Directional, меш-эмиттеры остаются в TODO L5.
