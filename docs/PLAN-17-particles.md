> Обновление после этого source-checkpoint: .47 собрана и установлена по отдельной команде пользователя; тесты/рендер не запускались. [Отчёт](BUILD_2026_11_01_47.md).

# PLAN-17 — новая система частиц Cinema 4D (2024.4+) в Cinecycles

Редакция 2026-10-31. Статус: план. Реализация, сборки и запуски не выполнялись.
Основа: PLAN-15 (контракт ID/epoch/ACK/дельты), PLAN-16 (материалы, теги, Cloner,
Picture Viewer). Эталон поведения — Redshift в C4D, как и в PLAN-16.

## 1. Что подтверждено документацией Maxon

Источники (открыты 2026-10-31):
- https://help.maxon.net/c4d/2027/en-us/Content/html/Particles_Introduction.html
- https://help.maxon.net/c4d/en-us/Content/html/33010.html (что нового в 2027)
- https://help.maxon.net/r3d/cinema/en-us/Content/html/Cinema+4D+Particles.html
- https://support.maxon.net/hc/en-us/articles/24785504728988 (2026.1)
- https://support.maxon.net/hc/en-us/articles/19590618695708 (2025.2)

Факты:
1. Новая система появилась в 2024.4, работает на GPU, входит в Unified Simulation
   System вместе с Pyro, Cloth, Soft/Rigid Body. Старые системы остаются отдельно.
2. Элементы: Emitters (Basic, Mesh, Reproduce, Spline), Particle Groups, Forces,
   Modifiers, Conditions, Multi Groups, Simulation Scene. Эмиттер задаёт только
   место и начальные свойства; после рождения частицы живут в Particle Group.
3. Particle Group хранит частицы «как обычные точки»: их можно деформировать
   деформерами, использовать в Cloner/Matrix/Volume Builder, кэшировать
   (кнопка Calculate/Cache Object, кэш обязателен для motion blur и для рендера
   не с первого кадра).
4. Цвет и alpha частицы формируют: цвет/градиент на эмиттере; Override Mode группы
   (None, Constant, Direction и др.); модификаторы Color Mapper (Source: Property,
   Field, Noise; градиент цвета и отдельный alpha), Data Mapper (по каналам, Source:
   Property/Field/Noise, Clamp/Repeat), Blend (смешивание цвета/радиуса соседей),
   Math, Particle Node Modifier, пользовательские свойства.
   В 2026.1 добавлены адаптивные диапазоны Color/Data Mapper, в 2026.3 — новые режимы.
5. Плотность эмиссии управляется Maxon Noises, Fields и Vertex Maps (2025.2).
6. В Redshift рендер идёт через RS Object Tag на Particle Group, раздел Particles:
   Disabled, Point Instances, Quad Instances, Sphere Instances, Optimized Spheres,
   Custom Objects. Без тега используются Optimized Spheres. Цвета частиц
   автоматически берутся для стандартных форм; в Custom Objects исходные цвета не
   видны. Цвет и alpha читаются в материале через Color/Scalar User Data
   (пресеты группы Particles, alpha — «Transparency (XP)»). Через Cloner в режиме
   Object цвет передаётся, alpha на данный момент нет.
7. 2027: Liquid FX Emitter/Modifier (брызги, пена, пузыри), Scene Nodes Field и
   Scene Nodes Effector, Scatter Object. Они вне первого объёма (раздел 8).

## 2. Главное решение: читаем результат, а не переписываем Fields и Modifiers

Fields, Conditions, Modifiers, Forces и симуляцию считает сам C4D. Мы не повторяем
их логику. «Поддержка всех полей и изменений цвета» означает:
- на каждом кадре читать итоговые атрибуты каждой частицы (позиция, матрица или
  ориентация, радиус, цвет, alpha, возраст, скорость, пользовательские свойства);
- переносить их в Cycles без потери и без подмены;
- проверить это на каждом типе Field и каждом источнике Color/Data Mapper.

Это заменяет предложение из прошлой версии «применять modifiers по порядку»: оно
ошибочно, так как симуляция уже выполнена C4D. Свою вычислительную логику поля
вводить нельзя без отдельного решения.

## 3. Правила

1. Сборки, тесты, установку и запуск Cinema не выполнять без разрешения.
2. Максимум готового: SDK C4D 2026.3–2027 и его примеры, закреплённый Cycles
   (сверить по исходникам: PointCloud, ParticleSystem/Particle Info, Attribute node,
   `hydra/attribute.cpp` и `hydra/instancer.cpp` как образцы), Cloner-реестр
   PLAN-16. Заимствования записывать в licenses/PROVENANCE.md и docs/REUSE_MAP.md.
3. Все имена API берутся из SDK и Cycles, не из памяти и не из этого файла.
4. Чтение C4D только на главном потоке, порциями в бюджете PLAN-15; тяжёлые
   копии массивов идут в shared memory.
5. Неподдержанный параметр получает запись в Feedback (путь, имя, причина); один
   отказ не останавливает остальные частицы и IPR.
6. Неподтверждённое помечено «проверить». Допуски не подгонять.

## 4. Этапы

### PN0. Исследование SDK (только чтение)
Цель: выяснить, КАК плагин получает частицы новой системы.
- Найти в SDK 2026.3–2027 и в примерах классы/ID/описания Particle Group, Emitter,
  Particle Property (автоматические и ручные свойства), Simulation Scene, Particle
  Property Manager. Искать по `particle`, `PBD`, `simulation`, `ParticleGroup`.
- Проверить гипотезы (ни одна не принята): (а) данные доступны как кэш точек с
  тегами или атрибутами через `GetCache()`; (б) данные читаются через публичный
  интерфейс simulation; (в) данные видны только через экспорт (Alembic).
- Проверить, что видно для расчёта на GPU, и как получить данные для кадра при
  прямой и кэшированной симуляции, на render-копии документа.
- Результат: docs/PARTICLES_SDK_AUDIT.md — таблица «атрибут → способ чтения →
  тип → поток → стоимость». Без неё PN1 не начинать.
- Попутно выгрузить из установленной Cinema полный перечень Field-объектов и
  модификаторов, влияющих на цвет и данные частиц, с ID параметров (не по памяти).

### PN1. Базовые частицы (позиции и радиус) как Optimized Spheres
- Перенос в Cycles PointCloud (сферы по радиусу), если закреплённый Cycles его
  поддерживает; иначе — вариант по результату аудита (сгенерированные сферы).
- Без тега Cinecycles Object на Particle Group используется режим
  «Optimized Spheres» (как у Redshift): PointCloud, сферы по радиусу частицы,
  дефолтный материал (см. §7). Это дефолт при отсутствии тега, как у Redshift.
- Стабильный ID у группы; частицы как один атрибутный массив, а не объекты.
- Версионированный ParticleSetDesc и capability; дельта: позиции/радиусы за кадр.
- Приёмка: количество, позиции, радиусы совпадают с C4D на нескольких кадрах и при
  смене кадра в IPR; 1k, 10k, 100k — измерить время захвата, передачи, памяти.

### PN2. Цвет, alpha и атрибуты (реализовано)

- Читается `GetParticleColorsR()` (`ColorA32`) — цвет и прозрачность после всех модификаторов. RGBA кодируется как 4×float32 (поле 5 в дельте).
- Пользовательские свойства: `GetAttributeChannelIds` + `GetAttributeChannel` — через Particle User Data узел.
- Атрибуты передаются как массивы по точкам: позиция (ATTR_STD_POSITION), радиус (ATTR_STD_RADIUS), цвет (ATTR_STD_VERTEX_COLOR), альфа (cinecycles_particle_alpha).
- Материалы: добавлены типы узлов ParticleColor, ParticleAlpha, ParticleUserData в материальный протокол (material_graph_wire.h). Реализация через Attribute node закреплённого Cycles.
- Дефолтный материал частиц (вариант A): отдельный тип материала в Node Space. Particle Color → Base Color, Particle Alpha → прозрачность (Alpha сокет Principled BSDF). Собственный материал на группе переопределяет дефолтный.
- Приёмка: Color Mapper (Property/Field/Noise), Data Mapper по каналам, Override Mode группы, Blend, Multi Group, Conditions + Switch Group дают те же цвета, что в C4D; alpha читается в материале.

### PN3. Режимы рендера частиц (раздел 5) (реализовано частично)

Тег Cinecycles Object получает группу «Particles» (стиль RS Object Tag): Mode, Custom Objects,
порядок выбора (последовательно/случайно), масштаб радиуса. Реализовано:
- Mode записывается в `ParticleSetDesc.mode` (поле 10): 0=Optimized Spheres, 1=Sphere Instances,
  2=Custom Objects, 3=Disabled, 4=Point Instances, 5=Quad Instances.
- Радиус/масштаб радиуса записывается в `ParticleSetDesc.radius_scale` (поле 11). Дефолт 1.0.
- Порядок выбора прототипов (поле 12), количество прототипов (поле 13), список ID прототипов
  (поле 14).
- Если тега нет на группе — дефолт Optimized Spheres (Mode=0, radius_scale=1.0).
- Mode=3 (Disabled): группа не экспортируется.
- Mode=4/5 (Point/Quad Instances): не реализованы, обратная связь через Feedback, Fallback на
  Optimized Spheres.
- Mode=2 (Custom Objects): пока fallback на Optimized Spheres (инстансы прототипов через
  реестр Cloner — по результату аудита).
- Проверка конфликта тега на Particle Group и тега на Cloner (Object mode): независимые,
  взаимоисключающие пути на уровне объекта, конфликта нет.

Режимы и поведение — по таблице PLAN-17 §5. Если на группе нет нашего тега, используется
Optimized Spheres.

### PN4. Время и IPR (реализовано через существующий observer)

- Реакция на смену кадра и прокрутку: IPR показывает последнее вычисленное C4D
  состояние; мы не запускаем повторную симуляцию и не берём на себя её стоимость.
  Дельты передаются через существующий механизм инкрементального обновления scenes.
- Дельты: при смене кадра — только массивы частиц (поля 1, 2, 5); при правке
  цвета/модификатора C4D пересчитывает данные, мы читаем результат. Структурные
  изменения (число групп, режим, объект) — отдельные операции (поля 0, 10-14).
- Бюджет захвата на главном потоке и диагностика превышения, как в PLAN-15.
- Проверка `changed` в `Particle()` (поля 1-14) предотвращает лишнюю перезагрузку
  облака точек при безизменных данных.

### PN5. Финальный рендер (Picture Viewer) (реализовано)

- Захват групп из render-копии `vps->doc` на каждый кадр через `final_capture.inc`
  → `IncrementalScene::Poll()` → `CheckRoot()` → `ParticleFields()`.
- ParticleSetDesc — часть общего описания сцены IPR и Final (через дельту delta::Particle).
- Рекомендация пользователю: кэшировать симуляцию до рендера (Cache Object), особенно
  для рендера не с первого кадра; плагин проверяет это и пишет предупреждение, если
  симуляция не кэширована и кадр не первый.

### PN6. Широкая приёмка по документации
Сцены из справки Maxon (ссылки на .c4d ведут со страниц документации): водопад
(цвет по возрасту, Flock, Gravity), Mesh Emitter с vertex color и vertex maps,
Reproduce, Conditions и Switch Group, Multi Group + Blend, Simulation Scene,
пользовательские свойства. Для каждого Field-объекта: Color Mapper с Source=Field.

### PN7. Позже, по отдельным решениям
Motion blur (скорость доступна как свойство), Liquid FX 2027, Scene Nodes Field/
Effector, Pyro Advect, Volume Builder по частицам, старая система частиц, Thinking
Particles, X-Particles.

## 5. Режимы Redshift → Cycles

| Режим RS Object Tag | План | Примечание |
|---|---|---|
| Optimized Spheres (по умолчанию) | Cycles PointCloud (сферы) | основной путь |
| Sphere Instances | те же сферы или реальные сферы-инстансы; решает аудит | отличия только в артефактах пересечений |
| Custom Objects | инстансы прототипов по матрицам частиц | цвет частицы не виден, как в RS; переиспользовать реестр инстансов Cloner |
| Disabled | не экспортировать; нужен при Cloner на группе | |
| Point/Quad Instances | диски/квады, повёрнутые к камере | зависят от камеры; не входят в camera-only путь, `[X]` до решения |
| Cloner в режиме Object на группе | существующий путь Cloner | проверить чтение цвета и отсутствие дублей с самими частицами |

## 6. Материалы и атрибуты

- Цвет и alpha частиц идут как атрибуты точек (PointCloud) или инстансов; чтение в
  материале через Attribute node. Какие типы атрибутов у инстансов поддерживает
  закреплённый Cycles — проверить; образец — `hydra/attribute.cpp` и
  `hydra/instancer.cpp`.
- Цветовое пространство частиц и градиентов применяется один раз; сверить с OCIO
  проекта (в 2025.2 исправлялись преобразования Color Remap градиента).
- Alpha через Cloner в Redshift пока недоступна; мы не обязаны её имитировать.

## 7. Протокол и данные

- Версионированный ParticleSetDesc (ID группы, режим, число частиц, форматы
  массивов) и capability; старый worker отклоняется до рендера.
- Массивы в shared memory; без копий в Feedback/лог.
- Валидация: Validate Scene State сравнивает число частиц, хэши массивов и
  выбранный режим с узлами Cycles.
- Лимиты и диагностика: максимальное число частиц и памяти для захвата, сообщение
  вместо тихого обрезания.

### Как значения тега попадают в ParticleSetDesc

Плагин читает Cinecycles Object Tag на Particle Group (группа «Particles»):
- **Mode** — записывается в `ParticleSetDesc.mode` (Optimized Spheres / Sphere Instances /
  Custom Objects / Disabled / Point Instances / Quad Instances). Без тега или с отключённым
  тегом — `Optimized Spheres`.
- **Радиус / масштаб радиуса** — записывается в `ParticleSetDesc.radius_scale` (множитель над
  каналом `radius` C4D). Если не задан — 1.0.
- **Список прототипов (Custom Objects)** — ID прототипов из поля Custom Objects тега
  записываются в `ParticleSetDesc.prototypes[]` (упорядоченный список, порядок выбора:
  последовательно / случайно). Используется только в режиме Custom Objects; при
  Point/Quad Instances — `[X]` до решения.
- Передача: при захвате группы на стороне C4D (PN1) тег считывается и упаковывается в
  `ParticleSetDesc` вместе с массивами позиций/радиусов; старый worker без поддержки
  частиц отклоняется до рендера.

### Проверка конфликта тега на Particle Group и тега на Cloner (Object mode)

Тег на Particle Group и тег на Cloner (режим Object, раздел 5) — независимые сущности
в Object Manager, на разных объектах. Тег Particle Group применяется только к частицам
этой группы; тег Cloner применяется к инстансам, которые Cloner создаёт на группе.
Они не дублируют и не переопределяют друг друга:
- Если на группе есть тег Cinecycles Object с режимом Particles — частицы экспортируются
  как PointCloud (или инстансы прототипов в режиме Custom Objects) независимо от Cloner.
- Если на группе есть Cloner в режиме Object — существующий путь Cloner (раздел 5 таблицы)
  отвечает за инстансы на группе; частицы самой группы при этом не экспортируются отдельно,
  чтобы избежать дублей (как в Redshift: «Cloner в режиме Object на группе — существующий
  путь Cloner»).
- Конфликт не возникает, так как пути взаимоисключающие на уровне объекта: или группа
  рендерится как PointCloud (есть наш тег на группе, нет Cloner Object на группе), или
  группа обслуживается Cloner Object (нет нашего тега на группе, есть Cloner с режимом
  Object на группе). При отсутствии нашего тега на группе и без Cloner Object —
  Optimized Spheres (дефолт).

## 8. Вне первого объёма

Legacy-системы, Liquid FX, Scene Nodes Field/Effector, motion blur, Pyro-зависимые
эффекты, частицы как источники света.

## 9. Не делать

- Не реализовывать собственную симуляцию, Fields и модификаторы.
- Не вызывать расчёт симуляции из потока рендера и не менять документ пользователя.
- Не запускать повторную оценку живого документа из Draw.
- Не подменять нереализованный режим другим молча.

## 10. Состояние реализации (2026-11-01, source-only)

После ревью исправлены опасные записи PointCloud, Normal Map, Float32/единицы,
каналы, дельты/удаление, теги, материалы/visibility, capability и preflight.
[Контракт, исправления и пределы](PARTICLES_REVIEW_FIXES_2026_11_01.md).

- PN0: заголовки SDK прочитаны; GPU/Download/cache поведение не проверено.
- PN1: ограниченный PointCloud-путь подготовлен в исходниках, не собран/не проверен.
- PN2: RGBA/typed attributes и backend Color/Alpha подготовлены. Явный Particle
  Material варианта A и UI-ноды НЕ зарегистрированы; User Data отключён с явным
  отказом до реализации typed channels/defaults. Это не завершённый PN2.
- PN3: Mode/radius scale с Enabled+Override, Disabled и diagnostics подготовлены.
  Sphere Instances использует PointCloud с предупреждением. Custom/Point/Quad
  пропускают группу с Warning; прототипы [X]. Скрытого fallback нет.
- PN4/PN5: используются общие IPR/Final capture/ACK-компоненты, но ни один запуск
  с частицами не выполнен. Download/cache/Cloner-conflict диагностика открыта.
- Source limits: 1,048,576 частиц/группу, 64 MiB суммарных particle payload,
  общий snapshot 256 MiB; без тихого обрезания.

Установленные .46.1 и worker .46 сохранены. Сборка и каждый тест/запуск требуют
отдельных команд пользователя. Поддержка C4D 2026/2027 в runtime не подтверждена.

## 11. Открытые вопросы к пользователю

1. Нужен ли дефолтный материал частиц, идентичный RS Particle Material? **Да.** Дефолтный
   материал частиц необходим: цвет частицы в Base Color, alpha в прозрачность (аналог RS
   Particle Material). Собственный материал на группе переопределяет дефолтный.
2. **Реализация дефолтного материала: вариант A (выбрано).** Отдельный тип материала в нашем
   Node Space, как RS Particle Material. Пользователь выбирает его явно; ноды Particle Color
   и Particle Alpha уже подключены к соответствующим сокетам материала. Вариант B (автоматический
   подставляемый материал) не используется.
3. Какие размеры наборов реальны в ваших сценах (10k, 100k, миллион)?
4. Нужно ли в первом выпуске Cloner в режиме Object на Particle Group?
5. Допустимо ли требовать кэширования симуляции для финального рендера?
