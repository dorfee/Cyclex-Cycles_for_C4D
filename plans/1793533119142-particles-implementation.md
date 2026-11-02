# PLAN-17 — внедрение системы частиц Cinema 4D в Cinecycles

Редакция 2026-11-01. Основано на PLAN-17-particles.md и чтении SDK 2026.3.

## Статус PN0 (закрыт)

Заголовок `E:\VIBECODE\Cinema_4D_CPP_SDK_2026_3_0\frameworks\cinema.framework\source\c4d_libs\lib_particlegroupobject.h` прочитан.

Подтверждено:
- `ParticleGroupObject` : `PointObject`, тип объекта `Ofpgroup`, библиотека `LIBRARY_PARTICLEGROUPOBJECT 1062042`
- Аксессоры `...R` (только чтение): `GetParticlePositionsR` (`Block<const Vector>`), `GetParticleColorsR` (`Block<const ColorA32>`), `GetParticleUniqueIdsR` (`Block<const UInt32>`), `GetParticleVelocitiesR` (`StridedBlock<const Vector32>`), `GetParticleAgesR` (`Block<const Float32>`), `GetParticleLifetimesR` (`Block<const Float32>`), `GetParticleRadiiR` (`Block<const Float32>`), `GetParticleDistancesTraversedR` (`Block<const Float32>`), `GetParticleAlignmentsR` (`Block<const Quaternion<Float32>>`), `GetParticleAngularVelocitiesR` (`StridedBlock<const Vector32>`)
- Каналы: `GetAttributeChannelIds`, `GetSystemAttributeChannelIds`, `GetAttributeChannel(InternedId)` -> `maxon::Data`
- `GetParticleGroupIndex()` -> `Int32` (1-based, -1 если не найдено)
- Нет `GetSystemAttributeChannelIds` детального перечня системных имён в заголовке — имена берутся из документации 2024.4/2027

## Границы и правила (из инструкции)

1. Только чтение C4D, только на главном потоке, данные копируются сразу, указатели Block/StridedBlock не хранят между кадрами/потоками.
2. Никаких `...W` аксессоров, никаких изменений документа пользователя.
3. Не читать из потока рендера без capture-request на главном потоке.
4. Неподдержанное/недоступное — запись в Feedback (группа, канал, причина). Отказ одной группы не останавливает остальные.
5. Нереализованные режимы не подменяются молча.
6. Сборки, тесты, запуск Cinema — только с отдельного разрешения пользователя.

## Этапы реализации

### PN1. Позиции и радиус как PointCloud (оптимизированные сферы)

1. Найти группы частиц: обход документа по типу `Ofpgroup` (render-копия `vps->doc` для Final, живой документ для IPR).
2. Для каждой группы прочитать `GetParticlePositionsR()` и `GetParticleRadiiR()`.
3. Скопировать в буфер shared memory порциями в бюджете PLAN-15.
4. Версионированный `ParticleSetDesc` (ID группы, режим, число частиц, перечень каналов с типами).
5. Дельта по кадрам: позиции/радиусы за кадр.
6. Валидация: число частиц совпадает с C4D на нескольких кадрах и при смене кадра в IPR.

### PN2. Цвет, alpha, атрибуты, материалы

1. Читать `GetParticleColorsR()` (`ColorA32`) — цвет и прозрачность после всех модификаторов.
2. Пользовательские свойства: `GetAttributeChannelIds` + `GetAttributeChannel`.
3. Атрибуты передаются как массивы по точкам.
4. Материалы: узлы в нашем Node Space в стиле Redshift (двойные имена «Cycles (Redshift)»): Particle Color, Particle Alpha, Particle User Data (Color/Scalar/Vector) с пресетами из группы Partitions. Реализация через Attribute node закреплённого Cycles.
5. Дефолтный материал группы: цвет частицы в Base Color, alpha в прозрачность. Свой материал на группе переопределяет его.

### PN3. Тег Particles и режимы

1. Группа «Particles» в Cinecycles Object tag: Mode, Custom Objects, порядок выбора, масштаб радиуса.
2. Режимы по таблице PLAN-17 §5:
   - Optimized Spheres (по умолчанию) — Cycles PointCloud (сферы)
   - Sphere Instances — те же сферы или реальные сферы-инстансы (решает аудит)
   - Custom Objects — инстансы прототипов по матрицам частиц (цвет не виден, как в RS; переиспользовать реестр инстансов Cloner)
   - Disabled — не экспортировать
   - Point/Quad Instances — `[X]` до решения
   - Cloner в режиме Object на группе — существующий путь Cloner
3. Если на группе нет нашего тега — использовать Optimized Spheres.
4. Чтение RS Object Tag на группе как совместимость — только после сверки ID параметров по описанию установленной Cinema.

### PN4. Время и IPR

1. Реакция на смену кадра и прокрутку: IPR показывает последнее вычисленное C4D состояние; мы не запускаем повторную симуляцию.
2. Дельты: при смене кадра — только массивы частиц; при правке цвета/модификатора C4D пересчитывает данные, мы читаем результат.
3. Структурные изменения (число групп, режим, объект) — отдельные операции.
4. Бюджет захвата на главном потоке и диагностика превышения, как в PLAN-15.

### PN5. Финальный рендер (Picture Viewer)

1. Захват групп из render-копии `vps->doc` на каждый кадр.
2. ParticleSetDesc — часть общего описания сцены IPR и Final.
3. Предупреждение пользователю: кэшировать симуляцию до рендера (Cache Object), особенно для рендера не с первого кадра; плагин проверяет и пишет предупреждение, если симуляция не кэширована и кадр не первый.

## Feedback

- Группа, канал, причина; предупреждение про Download Particles (Auto может оставить группу устаревшей, Off — предупреждение «данные частиц могут быть устаревшими, включите Download Particles = On»).
- Число частиц; превышение бюджета.
- Старый worker отклоняется до рендера (версия протокола).

## Проверки до кода (только чтение, пользователь в GUI)

- Совпадает ли размер positions (12/24 байта) с тем, что возвращает аксессор.
- Читается ли color как RGBA, в каком цветовом пространстве (сравнить с RS-рендером той же группы).
- Какие значения возвращают аксессоры при GPU-симуляции и Download Particles = Auto, On, Off.
- Видны ли пользовательские свойства через GetAttributeChannelIds.
- Что возвращают аксессоры на кэшированной группе и на render-копии документа.
- Стабильны ли uniqueId между кадрами.

## Происхождение (PROVENANCE / REUSE_MAP)

Записать при заимствовании: SDK C4D 2026.3 заголовок `lib_particlegroupobject.h`, образцы `hydra/attribute.cpp`, `hydra/instancer.cpp`, реестр инстансов Cloner (PLAN-16), поведение Redshift Object Tag (Particles) как эталон.

## Состояние (2026-11-01)

Source-only исправления ревью подготовлены; PN1–PN5 не считаются закрытыми.
Фактический статус, wire v1 и незавершённые части:
[PARTICLES_REVIEW_FIXES_2026_11_01.md](../docs/PARTICLES_REVIEW_FIXES_2026_11_01.md).
Сборки, тесты, Cinema, worker и рендер не запускались; установка сохранена.
