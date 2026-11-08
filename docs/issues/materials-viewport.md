# Материалы и viewport: что ещё исправить/проверить

## M9 — чёрный Base Color после отсоединения Gradient Texture

Наблюдение пользователя 2026-11-08 после Windows-сборки local-20261108-195555-669:
при работающем воркере отсоединение Gradient Texture от Base Color даёт чёрный
Base Color. Отдельного воспроизведения агентом и уточнения значения поля в ноде нет.

Статически найден дефект worker/delta_scene.h::Mesh: смена указателя Shader в
used_shaders не сопровождалась tag_shader_modified(). Gradient через Coordinates
добавляет UvMap и включает binding variant; после удаления последней такой ветви
меш возвращается к основному shader, хотя номера слотов треугольников прежние.
В pinned Cycles GeometryManager::device_update_mesh вызывает Mesh::pack_shaders
только для shader/smooth/triangles modified либо перераспределения буфера.
Geometry::tag_update(scene,false) сам флаг shader не ставит. На устройстве может
остаться ID прежнего шейдера, включая неиспользуемый/удалённый variant.

Исправление source-only: при фактической смене used_shaders помечается socket
shader через штатный Mesh::tag_shader_modified(). Сохранённый Base Color,
семантика портов и геометрия не меняются; существующий tag_used сохранён.
Это подтверждённый дефект инвалидации, участие в пользовательском симптоме
нужно подтвердить после отдельно разрешённых сборки и проверки. Приёмка — M9 в TODO.

## M1 — текстуры появляются не сразу
Пользователь: Cyclex-материалы сначала белые без картинок; корректные текстуры
появились после добавления чужих объектов/материалов. Проверить initial provider
request → ready generation → invalidation/public material update. Не читать
source graph в ConfigureTextureProviderRequest/Draw. Сохранять последний ready
provider и освобождать задачи закрытого документа. Native drop source changes
2026-11-02 ещё не подтверждают исправление этой ошибки.

Статическое чтение2026-11-03 выявило отдельный дефект: TakeOutput объявлял final
по `_pending.IsEmpty()` ещё до Compute/Prepare. Подготовлено завершение по фактически
последней итерации или terminal failure, по SDK example.nodes; fallback errors
стали адресны вне V0. Это доказанный путь в исходниках, но его участие в описанном
пользовательском случае без host trace не установлено. M1 остаётся открытой.

## M2 — часть IPR выглядит светлее
RS/RS viewport правильный; IPR с RS и с converted материалами похож по высветлению,
Hydrangea выглядит нормально. Raw DOCUMENT_COLOR_MANAGEMENT=1, PROFILE=0,
LINEARWORKFLOW=1 не доказывают корректный OCIO view transform. Сравнить одинаковые
image decode/space, Base Weight/color, native свет, linear frame и финальный
display. Не компенсировать всё gamma1/2.2 без измерения.

Статически найдены/исправлены case-sensitive RS space matching и потеря explicit
Linear Rec.709/Cubic/Smart при преобразовании neutral Plan в результат. Unknown
source profile теперь помечен приближением. Это source-only дефекты передачи
параметров; причины высветления Hydrangea/остальных объектов пока не установлены.

## M3 — Corn Plant magenta
Сохранённые worker.binding записи leaf/Cloner: projection=6, flags=1 MissingUv,
selected_uv_ordinal=4294967295, requested_uv=''. Это доказывает placeholder для
тех bindings, но не объясняет потерю UV из source/generated cache. Цветовой JPG
connected; SSS Warning не доказан как причина magenta. Проверить source→cache→
assignment metadata и сохранить стабильные poly/selection/material IDs.
[Снимок](../evidence/mcp/observations44-20261031.json).

Source-only2026-11-03: подготовлена корреляция capture/worker по object/binding IDs.
Capture Info показывает выбранный UV tag/owner/domain, native counts и причины
отбрасывания карт; worker warning — node/type последнего неразрешённого UV consumer,
selected/requested status и доступные attributes/authored names, включая ambiguity.
Списки/имена bounded, repeated payload подавляется, изменение inventory видно.
Это ещё не наблюдение Corn Plant: ни host/MCP/render, ни сборки/тесты не запускались;
координаты/выбор материала не менялись. Приёмка — только [TODO](../TODO.md#приёмка-uv-provenance-m3).
Чтение ValidGraph также подтвердило требование reachability всех serialized nodes:
просто свободная неподключённая UV-нода не проходит в accepted wire graph.
Причина MissingUv и место утраты исходной карты остаются открыты.

## Остальная приёмка M4
- Office: Flat ProjectionPending мог заменять материал целиком; .43 добавил Flat
  coordinates. .41/.42 поправили Int64 enums/Base Weight/color domain/Color Layer.
  Funny Face Arm1/Wood Cubic подтверждён через GetMaterial, .46.1 использует
  SDK GenerateUVW на частной карте. Визуальная приёмка axis/offset/tiling и
  projected Normal/Bump не закрыта. Нельзя выводить назначение из index/имени.
- Missing asset PSD LENS_IMG теперь даёт constant fallback/Warning вместо
  общего отказа capture; resource-ready не означает, что исходный asset найден.
- Нулевые/необратимые object matrices и bad resources изолируются адресно,
  остальные сцены продолжают работу; OOM/protocol ошибки остаются блокирующими.
- Phong/Normal Tag, nonuniform/negative scale, hard edges и UV seam shading:
  исправления есть, но нужна общая parity/Undo/новые assignments приёмка.
- Sprite/RaySwitch/сложные procedural/Color Layer и nested classic conversions
  могут быть приближениями. Полная C4D Layers композиция — отдельная задача.

RS-only чёрный viewport при Cyclex принят пользователем: V1/V1a/bridge не
развивать ради него. Старые эксперименты не считать активным планом.
Приёмка: Livery.2, Monstera, Corn Plant, Hydrangea, обе Office-копии и Funny Face,
native/converter normalized parity, linked vs loose files, no geometry resend,
нет revisions от повторного Draw; скриншоты/trace сохранять. [Контракт](../reference/materials.md).


## Installed local-20261102-153341-990: startup NodeSpace / пустые теги

Read-only MCP по команде пользователя, 2026-11-02, Cinema 2027.0.0,
PID22864/session b5620843d6e7. Открыты Funny Face.c4d и Untitled 2. Пользователь
сообщил converter.error: Cyclex node space is not ready.

Подтверждено:
- GetNodeSpaceData и LoadDescription для org.cinecycles.nodespace возвращают
  пустой DataDictionary; Standard/Physical возвращает заполненное описание.
- Все 6 существующих Camera/Light/Object tags в двух документах имеют только
  14 базовых строк Description и ни одного локального поля 2000..2999.
  Контейнеры сохраняют Cyclex values, включая Enable/Override/seed marker;
  потеря данных/назначений не обнаружена.
- Все три tag plugin указывают на установленную Cinecycles.xdl64 в плоской
  prefs/plugins/Cinecycles. Наличие DLL/успех компиляции не доказывает регистрацию
  NodeSpace или загрузку ресурсов описания.
- Пользователь прислал startup Console:
  `Cyclex node space initialization failed at node space description: illegalargument`.
  Таким образом, отказ после RegisterDatabaseWithUrl и до CreateInit/Register
  пространства. `Description Error: Tcvartsmart is already registered` имеет
  другое имя; причинная связь с Cyclex не установлена.

Коррекции собраны/установлены в local-20261102-161804-192 (host ещё не проверен):
- Для новых sequence_start/end сохранить declarative DATATYPE=int, но записать
  concrete DEFAULTVALUE=int64=0, как runtime Int x64 и SDK serialized numeric
  defaults. Прежний defaultvalue:int был abstract AInt, не native Int64.
- Самодостаточные classic description headers в документированном формате SDK:
  guards + local enum, без зависимости от вложенного C++ include. Enable и
  placeholder fields получают локальные aliases с теми же числовыми ID.
  C++ shared symbols и все сохранённые numeric/plugin/node/port IDs сохраняются.
- Исходный stage/error теперь виден в converter.error и startup Feedback.
  Ошибка инициализации по-прежнему возвращается SDK, g_spaceReady остаётся false;
  конвертер отказывает до изменения документа. Ошибка загрузки Description также
  даёт адресный tag.description.

MCP не создавал/не заменял материалы, не менял теги/сцену/renderer и не запускал
рендер. Прямые вызовы Python Description.LoadDescription на полученной копии
вернули binding error (PyDescription.cpp:269), поэтому не являются доказательством
конкретного токена ошибки native resource parser. LOCAL Maxon datatypes не
найдены через global Python DataType.Get; это не трактуется как отказ их регистрации.

Сборка и установка выполнены по отдельной команде пользователя. Требуется разрешённый host-запуск:
непустой Cyclex space, успешный read-only Analyze, фактические группы всех трёх
тегов и сохранённые numeric values/Undo. Точный вклад каждого resource change в
illegalargument/Description failure пока не доказан повторным запуском.


## Current local-20261102-161804-192: NodeSpace доступен, tag resources ещё не загружаются

2026-11-02, read-only MCP по команде пользователя, session e7286f19dada,
Cinema 2027.0.0, Funny Face.c4d, active renderer Physical. На существующих
объектах/тегах, без изменения документа и без запуска рендера:
- GetNodeSpaceData(org.cinecycles.nodespace) теперь непустой: имя Cyclex,
  exchange class, end-node list, renderer list и image port tuple доступны.
  Это подтверждает регистрацию пространства; работа конвертера/drop не проверялась.
- Все 4 существующих Light tags (LeftLight/RightLight/TopLight/LeftFillLight)
  возвращают только 14 Tbase entries, без полей 2000..2999. В контейнере 19
  значений, включая Enable, color/intensity/radius/size/sampling. Данные целы.
- Все 3 FindPlugin указывают на plugins/Cyclex/Cyclex.xdl64.
- Пользователь прислал tag.description для Light 1987654331 (x244), Camera
  1987654330 (x18) и Object 1987654332 (x55). Отдельного parser file/line сообщения
  в присланном тексте нет. Worker handshake LightDesc=1 успешен.

Найдено конкретное несоответствие SDK в исходниках/установленных ресурсах:
шесть CYCLE содержат подписи непосредственно в .res (`0 "Auto";` или
`CC_OBJECT_PARTICLE_MODE_... "Optimized Spheres";`). Публичная grammar LONG/CYCLE
требует символы из .h и подписи в .str; так же устроен готовый LuxC4D tag pattern.
Исправлены Camera Fit, Light Units/Color Space/Dome Projection, Object Particle
Mode/Prototype Order: 20 строк перенесены в .str, choice values/parameter IDs
сохранены. DEFAULT 1 удалён из REAL radius scale (flag группы; прежний default 1
уже задаётся InitObjectTag). UI-границы UNIT DEGREE/PERCENT записаны в градусах и
процентах; сохранённые radians/unit fractions и capture не меняются.

Правка включена в разрешённую сборку/установку local-20261102-171814-090; runtime ещё
не проверен. Подтверждённое закрытие Cinema 2027 перед заменой, резервная копия
и SHA-256 — [отчёт](../releases/current.md). Авто-reload/re-register description и
замена файлов под открытой Cinema не выполнялись. Следующая разрешённая приёмка: группы всех трёх тегов, все 6 CYCLE,
источник/Override/Undo, диапазоны углов и процентов, сохранённые значения.
- https://developers.maxon.net/docs/cpp/2026_0_0/page_descriptionresource__l_o_n_g.html
- https://developers.maxon.net/docs/cpp/2026_0_0/page_description_resource.html
