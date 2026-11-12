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

