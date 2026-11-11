# Гипотеза Parsertest — план реализации SP0–SP4 и VP1

Версия: 2026-11-11 после анализа U-Render через Ghidra (SP0 завершен)  
Ветка: `parsertest`  
Цель: улучшить интерактивность Cyclex с помощью идей из U-Render, сохраняя path-trace качество

---

## Итоги SP0: U-Render vs Cyclex

| Аспект | U-Render | Cyclex сейчас | Проблема для Cyclex |
|---|---|---|---|
| **Триггер обновления** | SceneHook::Execute (события) | Таймер Poll каждые 3 мс | Обновления запаздывают на 0–3 мс, неделевые за счет опроса |
| **Категории обновлений** | 10 категорий (Transforms, Lights, Materials, Geometry, Instances, ...), политики Off/After Edit/On | Единое обновление за раз | Во время drag/move шлём полную сцену когда нужны только матрицы |
| **Хеширование** | ДО извлечения буферов (FUN_1802854d0), 5 независимых хешей (Tpoint, Tpolygon, Tnormal, Tuvw, группы) | ПОСЛЕ сериализации (один хеш на entity) | Дешевая обработка (хеш 100 нс) не экономит парсинг (400 мкс) |
| **Instance/Matrix** | Одна геометрия Mesh → много Instance с матрицами | Каждый клон = отдельный mesh+object | Клонер 10³ = 1000 передач одинаковой геометрии |
| **Манифест** | Отправляется дельта (добавлены/удалены/изменены Id), сверка по хешу и категориям | Нет | Рендеру неизвестны состояние старые сущности в памяти |
| **Вьюпорт Draw** | SceneHook::Draw + wglShareLists (raw GL), HUD в HIGHLIGHT_PASS(4) | SceneHook::Draw но нет интеграции | Вьюпорт не обновляется в реальном времени при drag камеры |

**Ключевые выводы:**
1. **События >> таймер:** U-Render реагирует на EXECUTIONFLAGS(8/0x10/0x20/0x40) с точностью ~1 мс
2. **Категории >> монолит:** Во время INMOVE (перетаскивание) — только матрицы (маска 0x40), не вся сцена
3. **Хеш ДО парсинга:** Сэкономить парсинг геометрии (400–2000 мкс) за счет хеша за 100 нс
4. **Instance-матрица:** Одна попытка отправить 1000 матриц вместо 1000 мешей = 10x меньше I/O
5. **Манифест:** Помощь рендереру отбросить мусор и переиспользовать буферы

---

## SP1: Event-driven вместо таймера

**Зависит от:** знание Cinema 4D SDK Message/GetDirty  
**Цель:** Cyclex обновляет сцену по событиям, а не по таймеру → наблюдение→ACK < 100 мс

### Реализация

1. **Заменить Poll на EVMSG:**
   - Вместо `Poll(Bool full)` каждые 3 мс → EVMSG_DOCUMENT_CHANGE (EXECUTIONFLAGS)
   - Слушать сигналы:
     - `EXECUTIONFLAGS::CACHEBUILDING(8)` → Full update
     - `EXECUTIONFLAGS::INMOVE(0x40)` → Matrix-only (легкая категория)
     - `EXECUTIONFLAGS::INDRAG(0x20)` → Light update (без geometry)
     - `EXECUTIONFLAGS::ANIMATION/EXPRESSION/RENDER` → Full (сложно)

2. **Структура:**
   ```cpp
   class EventDrivenScene {
       void OnMessage(Int32 flags) {  // вызывает Cinema 4D
           if (flags & EXECUTIONFLAGS::CACHEBUILDING) {
               // Может быть камера или полная сцена
               CheckRoot(Root, CATEGORY_TRANSFORM);
           }
           if (flags & EXECUTIONFLAGS::INMOVE) {
               // Только матрицы, быстро
               PollMatricesOnly();
           }
           if (flags & EXECUTIONFLAGS::INDRAG) {
               // Легкие обновления (не geometry)
               PollMaterials();
               PollCamera();
           }
       }
   };
   ```

3. **Метрики к SP1-gate:**
   - observe→queued **< 50 мс p95** (вместо 141 мс)
   - Во время drag: обновление сцены **< 10 мс** если только матрицы
   - Нет пропущенных событий (ACK не заблокирован)

---

## SP2: Mesh/Instance — разделение геометрии и матриц

**Зависит от:** SP1 + знание Cycles API (Object/Mesh)  
**Цель:** Cyclex хранит геометрию один раз, отправляет матрицы отдельно → 10x меньше I/O для Cloner

### Реализация

1. **Реестр прототипов:**
   ```cpp
   struct MeshPrototype {
       String64 id;       // "mesh_#12345" — уникальный хеш геометрии
       uint32_t hash;     // 5-компонентный хеш (Tpoint, Tpolygon, Tnormal, Tuvw, groups)
       BlobRef geometry;  // vertices, normals, uvs, indices
       BlobRef binaries;  // tangents, custom attributes
       List<uint32_t> instanceIds;  // кто использует этот прототип
   };

   PrototypeRegistry registry;
   ```

2. **Обход Cloner/Instance:**
   - Для каждого `Oinstance` (не Polygon-меш):
     - Найти source-меш (через INSTANCEOBJECT_RENDERINSTANCE_MODE)
     - Вычислить его хеш (5 компонент перед сериализацией)
     - Если хеш новый → создать Prototype и отправить геометрию
     - Если хеш известен → отправить Instance(prototypeId, matrix, materialId)

3. **Расширить IncrementalScene.CheckRoot:**
   ```cpp
   void CheckRoot(Root &r, Category cat) {
       if (cat == CATEGORY_GEOMETRY) {
           // Проверить, является ли это Cloner/Instance
           if (auto cloner = GetMoGraphCloner(r)) {
               for (Clone clone : cloner.GetClones()) {
                   String geometryId = ComputePrototypeHash(clone.GetMesh());
                   if (!registry.Has(geometryId)) {
                       registry.Store(geometryId, clone.GetMesh());
                       outgoing.Queue(COMMAND_CREATE_PROTOTYPE, geometryId, mesh);
                   }
                   outgoing.Queue(COMMAND_CREATE_INSTANCE, 
                       geometryId, clone.GetMatrix(), clone.GetMaterialId());
               }
           }
       }
   }
   ```

4. **Метрики к SP2-gate:**
   - Cloner 10×10×10 (1000 кубов) → одна отправка геометрии + 1000 матриц (вместо 1000 мешей)
   - Размер дельты для Cloner **< 1 МБ** (вместо 500 МБ)
   - scene→frame p50 **< 200 мс** для тяжелой сцены (вместо 257 мс p95)

---

## SP3: Manifest reconciliation — помощь рендереру

**Зависит от:** SP2 + знание Cycles Device API  
**Цель:** Cyclex отправляет манифест (что создано/удалено/изменено), рендерер отбрасывает старое

### Реализация

1. **Структура манифеста:**
   ```cpp
   struct SceneManifest {
       uint32_t revision;  // номер обновления сцены
       
       // Добавления
       List<EntityId> created;
       
       // Изменения
       struct Change {
           EntityId id;
           uint32_t oldHash;
           uint32_t newHash;
           BitMask<CATEGORY> changedCategories;  // что именно изменилось
       };
       List<Change> modified;
       
       // Удаления
       List<EntityId> deleted;
   };
   ```

2. **Вычисление манифеста в CheckRoot:**
   ```cpp
   void CheckRoot(Root &r) {
       // Получить старый хеш из cache
       uint32_t oldHash = GetCachedHash(r.id);
       uint32_t newHash = ComputeHash(r);
       
       if (oldHash != newHash) {
           Change change;
           change.id = r.id;
           change.oldHash = oldHash;
           change.newHash = newHash;
           change.changedCategories = 0;
           
           if (r.geometry.dirty) change.changedCategories |= CATEGORY_GEOMETRY;
           if (r.matrix.dirty) change.changedCategories |= CATEGORY_TRANSFORM;
           if (r.material.dirty) change.changedCategories |= CATEGORY_MATERIAL;
           
           manifest.modified.Push(change);
       }
   }
   ```

3. **Отправка в worker:**
   ```cpp
   outgoing.Queue(COMMAND_SCENE_MANIFEST, manifest);
   // Worker читает manifest и выполняет:
   // - Удаляет deleted entities из GPU памяти
   // - Переиспользует буферы для modified entities (если размер совпадает)
   // - Игнорирует ненужные данные (если CATEGORY_MATERIAL не in changedCategories, шейдер остается)
   ```

4. **Метрики к SP3-gate:**
   - Worker получает явную информацию о том, что удалено
   - VRAM фрагментация **< 10%** за 5 минут интерактива (вместо 50%)
   - Переиспользование буферов для resize **> 80%** (вместо 0%)

---

## SP4: Category-based live-update policies

**Зависит от:** SP1 (события) + категории (как в U-Render Dashboard)  
**Цель:** Пользователь настраивает "Transforms: On, Materials: After Edit, Geometry: Off" → Cyclex не шлет ненужное

### Реализация

1. **Модель политик (как в U-Render):**
   ```cpp
   enum UpdatePolicy : uint8_t {
       POLICY_OFF = 0,          // Не обновлять (ждать Full)
       POLICY_AFTER_EDIT = 1,   // Только после отпускания мыши
       POLICY_ON = 2,           // Каждое изменение
   };

   struct LiveUpdatePolicies {
       UpdatePolicy transforms;       // камера, матрицы объектов
       UpdatePolicy camera;           // отдельно для камеры (быстро)
       UpdatePolicy lights;           // свет
       UpdatePolicy geometry;         // меши
       UpdatePolicy materials;        // цвета, текстуры
       UpdatePolicy instances;        // инстансы и их матрицы
       UpdatePolicy shaders;          // граф материала
       UpdatePolicy renderSettings;   // разрешение, сэмплы и т.д.
       // + volume, animation, expression
   };
   ```

2. **UI в RenderView:**
   - Закладка "Live Update"
   - Для каждой категории: Off / After Edit / On
   - Default: Transforms=On, Camera=On, Lights=On, Materials=On, Geometry=After Edit, Instances=On

3. **Фильтрация в CheckRoot:**
   ```cpp
   void CheckRoot(Root &r, Category cat) {
       UpdatePolicy policy = policies[cat];
       
       if (policy == POLICY_OFF) {
           return;  // Ничего не отправляем
       }
       
       if (policy == POLICY_AFTER_EDIT && IsCurrentlyDragging()) {
           return;  // Во время drag мышью не отправляем
       }
       
       // policy == POLICY_ON или POLICY_AFTER_EDIT && не dragging
       QueueUpdate(r, cat);
   }
   ```

4. **Взаимодействие с SP1 (события):**
   ```cpp
   void OnMessage(Int32 flags) {
       if (flags & EXECUTIONFLAGS::INMOVE) {
           // Пользователь перемещает объект
           CheckRoot(root, CATEGORY_TRANSFORM);  // Если policy != OFF
       }
       if (flags & EXECUTIONFLAGS::INDRAG) {
           // Пользователь вращает камеру в вьюпорте
           CheckRoot(root, CATEGORY_CAMERA);      // Если policy != OFF
       }
       if (flags & EXECUTIONFLAGS::ANIMATION) {
           // Ключевой кадр изменился
           CheckRoot(root, CATEGORY_ANIMATION);   // Если policy != OFF
       }
   }
   ```

5. **Метрики к SP4-gate:**
   - Когда Geometry=Off: **ноль передач меша** (только матрицы)
   - Когда Materials=After Edit: **нет шумных обновлений** материалов во время drag
   - Пользователь может отключить Geometry live-update и использовать manual Reload → **0 стоимости** за полчаса работы

---

## VP1: Viewport — интеграция в-реальном-времени

**Зависит от:** SP1 (события) или SP0 (асинхронно)  
**Цель:** Cyclex рисует результаты path-trace во вьюпорт C4D в реальном времени → интерактивный превью

### Проблема

- U-Render: wglShareLists (raw GL контекст) не публичный API
- Cyclex: нет интеграции вьюпорта (RenderView только в отдельном окне)
- C4D SDK: есть `SceneHookData::Draw` + `BaseDraw::DrawTexture` (публичный путь)

### Реализация

1. **SceneHook::Draw слушатель:**
   ```cpp
   class ViewportIntegration : public SceneHookData {
   public:
       Bool Draw(BaseDraw *bd, BaseDrawHelp *bh, BaseThread *bt) override {
           if (!bd || bd != doc->GetRenderBaseDraw()) return true;
           
           // Проверить, выбран ли Cyclex рендерер
           if (GetRenderEngine() != CYCLEX_RENDERER_ID) return true;
           
           // Получить последний кадр из worker
           IPRFrame *frame = GetLatestFrame();
           if (!frame) return true;
           
           // Рисовать текстуру
           BaseBitmap *bitmap = frame->GetBitmap();
           DrawViewportTexture(bd, bh, bitmap);
           return true;
       }
   };
   ```

2. **Синхронизация с IPR:**
   - Worker пишет кадры в shared memory (как сейчас для RenderView)
   - ViewportIntegration читает из того же shared memory
   - Одна цепочка: EditBox → SceneHook::Execute → CheckRoot → queue delta → Worker → IPRFrame → Draw → viewport

3. **Параметры вьюпорта:**
   - В Cyclex RenderSettings добавить "Viewport Preview: On/Off"
   - Если On → первый кадр сэмплирует viewport resolution (1920×1080)
   - Draw каждый N-й кадр (N=1 для interactive, N=32 для final)
   - HUD: "IPR {samples} spp | Render Settings {fps} fps"

4. **Обработка камеры:**
   ```cpp
   void OnViewportCameraChange(BaseObject *cam) {
       // Событие: пользователь вращает камеру в вьюпорте
       // (Скорее всего через Message или EXECUTIONFLAGS::INMOVE)
       CheckRoot(cameraRoot, CATEGORY_CAMERA);
       // Если SpeedMode=On, первый кадр начинает считаться сразу
   }
   ```

5. **Метрики к VP1-gate:**
   - Viewport Preview On → видны результаты IPR в Editor (не только в RenderView окне)
   - Drag камеры → обновление вьюпорта **< 200 мс** (может быть noisy)
   - Без сторон-эффектов на RenderView или Final Render

---

## SP-gate: Go/No-Go после SP0–SP4

Перед тем как применить в основной ветке, проверить:

| Критерий | Метрика | Пороговое значение |
|---|---|---|
| **Event-driven (SP1)** | observe→queued p95 | < 50 мс |
| **Event-driven (SP1)** | Во время INMOVE: matrix-only update | < 10 мс |
| **Instance (SP2)** | Cloner 1000 кубов: размер дельты | < 1 МБ |
| **Instance (SP2)** | Cloner: scene→frame p50 | < 200 мс |
| **Manifest (SP3)** | VRAM фрагментация за 5 мин | < 10% |
| **Policies (SP4)** | Geometry=Off: нет transmit geometry | 100% |
| **Policies (SP4)** | Materials=After Edit: шум во время drag | 0 обновлений |
| **Viewport (VP1)** | Viewport Preview On: видны кадры | Да |
| **Viewport (VP1)** | Drag камеры: update latency | < 200 мс |
| **Baseline (D2)** | Heavy scene: observe→ACK p95 | < 150 мс (вместо 257) |
| **Baseline (D2)** | Heavy scene: frame→commit p95 | < 150 мс (вместо 180) |
| **Baseline (D2)** | Drag: ≥ 2 кадра за 2 с | Да (вместо 0) |
| **Baseline (D2)** | Idle 20 с: read barriers | ~0 (вместо 133) |

**Условие Go:** все критерии Да или **< пороговое значение**  
**Условие No-Go:** 2+ падения нижайше на > 20%

---

## Планировка

### Неделя 1 (SP1: Events)
- [ ] Изучить EVMSG, EXECUTIONFLAGS, GetDirty в SDK
- [ ] Добавить слушателя EVMSG_DOCUMENT_CHANGE в SceneHook
- [ ] Заменить Poll → OnMessage в IncrementalScene
- [ ] Тест: Baseline D2 на одной сцене (A_light)

### Неделя 2 (SP2: Instance/Matrix)
- [ ] Создать PrototypeRegistry и MeshPrototype
- [ ] Обход Cloner через GetMoGraphCloner + GetClones
- [ ] Вычисление 5-компонентного хеша ДО сериализации
- [ ] Изменить CheckRoot для CATEGORY_GEOMETRY
- [ ] Тест: Baseline D2 на B_cloner_inst (1000 кубов)

### Неделя 3 (SP3: Manifest)
- [ ] Структура SceneManifest с Change и категориями
- [ ] Compute manifest в CheckRoot для каждого обновления
- [ ] Отправка manifest в worker
- [ ] Глубокие изменения в worker (удаление, переиспользование буферов)
- [ ] Тест: Baseline D2 на C_heavy (долгая сессия, проверить VRAM)

### Неделя 4 (SP4: Policies + VP1)
- [ ] UpdatePolicy enum и структура LiveUpdatePolicies
- [ ] UI в RenderSettings → Live Update закладка
- [ ] Фильтрация в CheckRoot по policy
- [ ] ViewportIntegration::Draw и интеграция с SceneHook
- [ ] Тест: Baseline D2 с разными политиками

### Неделя 5: SP-gate и перемещение в win
- [ ] Убедиться все метрики в пределах нормы
- [ ] Ревью кода и интеграция с master
- [ ] Merge parsertest → win

---

## Ссылки

- [U-Render анализ (SP0)](.reference/research.md) — Ghidra выводы, адреса функций
- [Baseline D2](../local/research/d2/README.md) — метрики и протокол
- [AGENTS.md](../AGENTS.md) — правила работы (разрешения для сборок/тестов)
- Cinema 4D SDK 2026.3: https://developers.maxon.net/docs/cpp/2026_3_0/ (EXECUTIONFLAGS, SceneHook, GetDirty)

---

**Автор плана:** Claude Opus 5.5 + анализ U-Render  
**Статус:** Preparing (ready for SP1 start after user command)  
**Ветка:** parsertest
