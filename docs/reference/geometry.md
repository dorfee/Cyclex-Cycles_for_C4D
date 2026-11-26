# Геометрия: native Curves

Технический контракт адаптера; состояние — STATE, задачи и приёмка — TODO.

## CurveDesc1: native Spline (source prepared)

2026-11-04 source only: native Spline route, не Hair groom и не геометрический
инстансинг. Состояние/приёмка — STATE/TODO H1/H2. Сборки/запусков не было.

`Kind=8 Curves`, optional named `CurveDesc=2` в BuildInfo (v2 = geometry version 2: header-слово 4 attrs, bit0 root UV float2/curve, bit1 linear RGBA float4/key (opacity в w) после блока ключей; размер = 24+4·curves+16·keys+8·curves·[UV]+16·keys·[colour RGBA]). Envelope1, MaterialDesc6
и ParticleSetDesc1 прежние. Клиент проверяет token перед каждым curve revision;
никакие feature bits не переиспользуются. Field0 Present U32;1 Geometry;2 Material
U64;3 Transform48B;4 Properties16B (visible/rays/holdout/pass ID U32). Matrix использует
прежний метрический/Float32 контракт Object. Старые документы без enabled Curves
не получают даже tombstone этого типа.

Geometry24B header (v2 header: version2, attrs in word4): version2/curve_count/key_count/shape/reserved0/reserved0 U32;
first_key U32[curves], затем interleaved Float32 local XYZ/radius16B[keys]. Shape:
0 Rounded Ribbons,1 3D Curves,2 Linear 3D (default). Bounds:262144 curves,1048576 keys,
64MiB aggregate curve payload внутри прежнего256MiB scene budget. Не менее2 keys,
валидные contiguous starts, finite XYZ, radius0..1e6, хотя бы один radius>0 и
ненулевая длина каждой curve; reserved/размер проверяются до native allocation.

Opt-in находится на собственном Cyclex Object Tag, default OFF. Root/Tip Radius
в native distance units, fallback .1 C4D numeric cm = .001m через существующий
kScale=.01. Enabled у каждого spline локален, не наследуется с ancestor. Material/
visibility/rays/holdout/pass ID используют существующую inheritance. Один material
на весь spline, без selection/mesh UV. Image/UV/Normal binding сейчас отклоняется
адресно в model validation; solid и supported procedural graphs используют тот же
material backend. Это ограничение не означает, что image-на-curves невозможны в Cycles.

Главный noDraw capture берёт evaluated deform spline (без тихой замены undeformed),
GetRealSpline и public SplineObject::GetLineObject(doc,1,nullptr). Полученный LineObject
освобождается RAII/finally, points не выходят за capture. SDK строит line до проверки
его размера; саму стоимость этой native интерполяции лимит snapshot не ограничивает.
Bezier/B-Spline resampling наследует native interpolation, не новый tessellator.
Closed замыкается повтором первого key, радиус по всей петле Root; open taper линейный
по индексу sampled keys. Cubic cyclic seam/overshoot не считаются проверенными.

Geometry hash/owner cache dirty/evaluated spline dirty+identity отделены от transform
delta. Draw использует только owned relative transform/state, не points/graph/
interpolation. Root удаление/выключение создаёт tombstone; mailbox и candidate model
удаляют retired payload, native scene удаляет Object до Hair. Reference recapture
сохраняет IDs/факт прежнего присутствия, но заново читает данные. Native readback
проверяет topology/keys/radius/shape/material/properties/matrix; тест не запускался.

Worker вызывает pinned Hair::resize_curves, ATTR_STD_POSITION/ATTR_STD_RADIUS,
curve_first_key/curve_shader, used_shaders, curve_shape и Object setters. Его shader/
BVH/kernel остаются штатными Cycles. Полная key delta сейчас rebuild geometry;
range updates, motion samples, strand attributes, evaluated cache/Cloner spline
instances и экспорт Hair object strands в этот route не добавлены.

### Проверенные источники для границы Hair API

Public [HairObject SDK2027](https://developers.maxon.net/docs/cpp/2027_0_0/classcinema_1_1_hair_object.html)
различает guides, dynamic guides и GenerateHair. Исторический ответ Maxon
[Generating Hair, 2015](https://developers.maxon.net/forum/topic/8605/11241_generating-hair-solved/8)
показывает Lock→GenerateHair→Unlock; GetRootUV предлагается читать внутри lock.
HairMaterialData, возвращаемый генерацией, нужен для вычисленной толщины/цвета;
чтение одних root/tip параметров не равно всем shader-зависимым значениям.
Это указание на публичный путь, не проверка его lifecycle/ownership в2026.3/2027.
H2a (2026-11-12, source): `HairObject::Lock→GenerateHair→ToWorld→Free→Unlock` вызывается из `HairGeometry` и пишет тот же CurveDesc1; радиусы из тега, материал/UV не читаются. До H2a этот API не вызывался; класс Hair в worker обозначает native geometry Cycles,
а не факт готовности экспорта C4D Hair object. Неподтверждённое освобождение
GenerateHair result и материалы/UV не следует выводить из старого примера.


## VolumeDesc1: volume grids (V2, source prepared)

2026-11-12 source only; сборки/запусков не было. Состояние — STATE, приёмка — TODO V2.

`Kind=9 Volumes`, named capability `VolumeDesc=1` (worker объявляет только при сборке Cycles
с `WITH_OPENVDB`+`WITH_NANOVDB`; иначе клиент отказывает адресно до рендера). Поля как у
Curves: 0 Present U32; 1 Geometry; 2 Material U64; 3 Transform 48B (Mg объекта, прежний
метрический контракт Object); 4 Properties 16B (visible/rays/holdout/pass ID); 5 Settings 16B
(step size Float32 м, 0 = авто по вокселю; clipping Float32 0..1 для VDBImageLoader; object space U32; reserved0).
Settings берутся из группы Volume тега Cyclex (Step Size, Clipping, Step Space Object/World, Precision
Half/Full — precision действует только в плагине на GetNanoVDBCopy); без тега: 0 / 0.001 / Object / Half.

Geometry: header 16B version1/grid_count(1..64)/0/0 U32, затем на грид запись 128B и NanoVDB:
+0 nano_bytes U32 (≥672, кратно 4), +4 channels 1|3, +8/+12 reserved0, +16 Float32 3x4
grid space→entity local (вращение/масштаб без единиц, перенос в метрах; координаты грида —
единицы Cinema, ×0.01 в worker), +64 Cinema bbox грида min/max XYZ (единицы Cinema),
+88 имя UTF-8 1..39 байт, NUL-padded до 40, уникально в сущности; затем NanoVDB-буфер
(начинается с magic `NanoVDB`). Бюджет 256 MiB на все объёмы сцены, без усечения.

Источники (main/noDraw): не-control объекты Ovolume/Ovolumeset/Volume Builder/Loader/Filter/
Pyro; VolumeObject ищутся в evaluated cache (world = parent·Ml, как CacheTree).
`VolumeToolsInterface::GetNanoVDBCopy` — FP16 для скаляров, Float для векторов. SDF-гриды и
не float/vector типы не рендерятся: предупреждение `volume.capture` с именами гридов.
Stamp: DATA/CACHE dirty + кадр (Pyro/VDB-последовательности); dedupe по хэшу payload.

Worker: NanoVDB → `nanovdb::tools::nanoToOpenVDB` → OpenVDB grid → штатный
`ccl::VDBImageLoader` (clipping 0.001, precision Cycles), атрибуты `ccl::Volume` по имени
грида; стандартные имена density/color/flame/heat/temperature/velocity* дают и
ATTR_STD_*. Нет грида `density` → первый скалярный грид также подаётся как density.
Bbox Cinema сравнивается с bbox NanoVDB: при зеркале по Z (SDK: копия векторов «отражена
по XY») Z разворачивается; иное расхождение — предупреждение в лог worker, грид как есть.
Шейдер: материал с Volume output; иначе (и в Clay) — Principled Volume по умолчанию
(density/temperature attributes). Principled Volume в материалах теперь читает атрибуты
`density`/`temperature` (умолчания Blender); на mesh без гридов это ничего не меняет.
Нода Volume Attribute (MaterialNodes=9) читает стандартные гриды density/color/flame/heat/temperature/velocity.
Не подключено: velocity/motion blur, произвольное имя грида в ноде,
Cloner/Instance объёмов, NET/Team Render ассеты, macOS worker.

## Subdivision: адаптивное подразбиение Cycles (G3b, source only 2026-11-26)

Cyclex Object Tag → группа Subdivision (тег на самом объекте или на генераторе, чей
кэш он есть; не наследуется от родителей): Subdivision None/Simple/Catmull-Clark,
Adaptive Space Pixel/Object, Dicing Scale (× Render Dicing Rate), Dicing Rate
(длина ребра в объекте, см → м), Boundary Smooth Keep Corners/All, UV Smooth (6
режимов Blender). Умолчания — Blender (All, Keep Boundaries, scale 1).

Wire: Mesh field 7 (`shared/subdivision_wire.h`) — заголовок 40 байт + на каждый
треугольник Mesh field 1: исходный полигон C4D и его углы 0..3. Тип 0 — «Off»
(только заголовок; поля нельзя удалить, поэтому выключение публикует его). Model
отклоняет карту, если число треугольников не совпадает с мешем. Worker
(`worker/subdivision_scene.inc`) строит обычный треугольный меш, затем собирает
квады/треугольники (с учётом зеркальной намотки) в subd faces Cycles: позиции в
subd_attributes, UV — face-corner атрибуты (UV Smooth = fvar interpolation), shader
и smooth по полигону. Нарезка, OpenSubdiv Catmull-Clark и displacement — штатный
Cycles. Cycles корректно режет только заново синхронизированные subd-данные, поэтому
любое изменение меша/UV/назначений/поля 7/Clay/настроек нарезки и любая правка
материала пересобирают такой меш из модели (как G3 re-upload). Перемещение объекта
и камеры не переразрезает (как в Blender); dicing camera = камера рендера.

Render Settings → Performance → Subdivision: Dicing Rate (Final 1 px; IPR-only,
по умолчанию 8 px), Offscreen Dicing Scale (4), Max Subdivisions (12).
Windows worker собирается с OpenSubdiv (статический osdCPU из pinned deps); без него
Catmull-Clark в Cycles становится линейным. macOS worker пока без OpenSubdiv.
Не подключено: веса рёбер/вершин (crease) из тега SDS, deformation motion blur
подразбитых мешей, отдельная dicing camera.
