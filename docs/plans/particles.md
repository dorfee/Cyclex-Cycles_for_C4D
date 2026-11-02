# PLAN-17 — частицы

## Готово в .47, приёмка открыта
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

## Ещё разработать
- Явный Particle Material в NodeSpace (вариант A выбран): Particle Color→Base Color,
  Particle Alpha→Principled Alpha. Автоматическую скрытую подстановку не вводить.
  Пока без назначения нейтральный материал с Warning.
- Зарегистрировать UI Color/Alpha и typed Particle User Data (Color/Scalar/Vector,
  пресеты/каналы/defaults). Backend Color/Alpha уже использует named attributes
  cinecycles_particle_color / cinecycles_particle_alpha и AttributeNode.Fac для alpha.
  UserData ID21 зарезервирован/явно отклоняется: Default Value сокета у Cycles нет.
- SDK audit GetAttributeChannelIds/GetAttributeChannel, colorspace, Download
  Particles On/Auto/Off и render-copy/cache. Не объявлять GPU data свежими по наличию
  pointer. Предупреждать об отсутствующем/устаревшем cache на выбранном кадре.
- Custom Objects через native prototype links и готовый instance registry;
  порядок Sequential/Random, deterministic IDs, нет дублей при Cloner Object-on-group.
  Согласовать приоритет явно: существующий текст плана был противоречивым.
- Point/Quad/legacy/volume/liquid/motion blur — отдельно, пока [X].

## Отдельная приёмка
1k/10k/100k частиц: count/position/radius/color/alpha, frame changes, Field/Noise/
Color Mapper/Data Mapper/Conditions/Switch Group и multi-group. Утрата optional
channel, growth count-only, Disabled/deletion/Undo/late ACK, parent transforms/
visibility/material/Clay. IPR и Final из render document, old worker rejection.
Замер capture/IPC/memory, не запускать симуляцию ради теста observer.
PN0–PN5 не объявлены полностью закрытыми; сборка .47 не является их runtime PASS.
