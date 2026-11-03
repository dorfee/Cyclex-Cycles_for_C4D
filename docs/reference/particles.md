# PointCloud / ParticleSetDesc v1: контракт

Реализация/поставка — [STATE](../STATE.md), действия P1–P3 и приёмка —
[TODO](../TODO.md). Будущие режимы — [ROADMAP](../ROADMAP.md#частицы).

## Захват и ограничения
Modern ParticleGroupObject читается публичными ...R accessors из вычисленной
сцены C4D; своей симуляции нет. Cycles PointCloud хранит сферы/радиусы, typed
Color/Alpha, author material, local transform, visibility/rays/holdout/pass/terminator.
Packed positions 12B; единицы позиций/радиусов общие, RGBA float без /255.
Отсутствующие каналы заменяются defaults, удаление/Disabled — tombstone с
освобождением arrays/ACK. Enabled+Override Particles обязателен для настроек.
Mode0/1 — native PointCloud (1 с предупреждением об эквиваленте), mode3 отключён;
2/4/5 пропускают группу с Warning. Custom/Point/Quad не превращаются в сферы молча.
До allocation: <=1,048,576 частиц/группу, 64MiB суммарных particle payload,
остаток 256MiB сцены. Busy transport lock сохраняет последнее готовое состояние.

## Wire: ParticleSetDesc v1
Kind=7, capability unsigned bit31 (bit16 retired, не переиспользовать), LE,
stable Root/group ID. У активной группы все поля обязательны.

| Поле | Значение |
|---|---|
| 0 | presence U32; tombstone освобождает 1..14 |
| 1/2/3 | local positions Float32x3 / radius Float32 в метрах / count U32 |
| 4/5 | material ID U64 / RGBA Float32x4 |
| 6/7/8/9 | matrix Float32x12 / visible / portable rays / holdout U32 |
| 10/11/12 | mode U32(0/1) / radius scale Float32 / version U32=1 |
| 13/14 | pass ID U32 / два Float32 terminator offsets |

Размеры/ссылки проверяются на слитом candidate, не только на полях транзакции.
Поздний ACK не возвращает удалённые heavy arrays. Matrix-only update не пересылает
массивы; Draw их не читает. Decode требует capability явно.


## Материальные атрибуты

Color/Alpha используют named attributes cinecycles_particle_color и
cinecycles_particle_alpha. Для scalar alpha читается AttributeNode.Fac;
AttributeNode.Alpha у Float даёт1. В NodeSpace добавлены assets `org.cinecycles.node.particle_color` (Color) и
`org.cinecycles.node.particle_alpha` (Float Alpha), EN/RU, категория Cyclex.
Reader фиксирует соответствующее имя в Utf8 parameter1 уже существующих wire
nodes19/20; Alpha output0 маршрутизируется в Cycles Fac, не Alpha.

Команда `Cyclex Particle Material` (1987654361) доступна в Cyclex → Materials и
Material Manager → Create → Cyclex. На detached материале в одной graph transaction
создаёт Cyclex surface + UV Context + Color→base_color и Alpha→alpha. Публикация —
один проверяемый Undo; назначение группе выполняется пользователем. Отсутствующий
particle attribute на обычном mesh не получает скрытый fallback/подмену материала.
Uniform viewport не содержит данных отдельных частиц: Color=white, Alpha=1 с
адресной Info-диагностикой. Это приближение не применяется к IPR/Final.

UserData ID21 зарезервирован и явно отклоняется: у готового Cycles AttributeNode
нет Default Value socket. Typed Scalar/Color/Vector User Data отдельно не реализован.
Наличие ресурсов/адаптера не заменяет сборку и host/render-приёмку P2.
