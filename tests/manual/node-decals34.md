# PLAN-16 M8a .34 — ручная приёмка нодовых слоёв

Статус всех случаев: **НЕ ВЫПОЛНЕНО**. Агент Cinema/worker не запускал.
Нужна будущая общая пара .34; установленная .33 новые узлы не содержит.
Подготовка сцен и эти инструкции не означают разрешение на автоматический запуск.

## Схема цвета (для каждого семейства B/C)

1. Сохранить копию сцены. Добавить UV-плоскость с рисунком F/RGBA, обычную и
   зеркальную копии. Начальный материал B либо C с прежним UV Context.
2. Image Texture: локальный файл, Extension=Clip. Добавить Mix Color.
   Image.Color → Mix.Layer; Mix.Base задать контрастной константой;
   Image.Alpha → Mix.Factor; Mix.Color → Surface.Base Color.
3. Подвигать локальный UV Context: за пределами картинки виден Base; прозрачные
   отверстия внутри картинки тоже открывают Base. Повторить с Color Adjust между
   Image.Color и Mix.Layer: маска остаётся явной, не подставляется автоматически.
4. Сравнить Alpha и Coverage отдельно через маску/цвет: прозрачное отверстие
   внутри имеет Alpha=0, Coverage=1; снаружи Clip оба нулевые. Проверить фильтр
   на границе, отрицательный Tiles U/V, Repeat, Extend, Mirror. Для видимости
   маски на Surface можно использовать числовой выход с native преобразованием.

## Два шейдера

1. Добавить два Surface (B/B, C/C, B/C), Mix Shader и **один** Material Output.
   Surface1.Shader → Mix.Base; Surface2.Shader → Mix.Layer;
   Mix.Shader → Output.Surface; Image.Alpha → Mix.Factor.
2. Оба Surface.Alpha/Opacity оставить 1: прозрачность декали работает на Mix.
   Factor=0 показывает Base, Factor=1 — Layer. Изменения параметров каждой ветви
   видны независимо. Проверить Emission >1, roughness и цвет, без Reload.
3. Вместо Base подключить Transparent Shader: отверстия открывают сцену.
   Удалить/вернуть обязательную ветвь: адресная заглушка только этого материала,
   затем восстановление обычной дельтой. Проверить два Output и отключённый Output.

## Normal/Bump и контексты

1. Normal-карту подключить через Normal Map, height через Bump; Normal→Bump→Surface.
   Image.Alpha → Mask Multiply.Mask; Multiplier — желаемая сила;
   Value → Strength Normal Map/Bump (при разной силе — два Mask Multiply).
2. За областью декали нормаль не возмущается; внутри работает заданная сила.
   Проверить OpenGL/DirectX и зеркальную копию. Цветовая карта Auto, normal/height
   — Non-Color. Маски не проходят sRGB-преобразование.
3. Для Normal Map.Color через Mix Color смешать константу и карту с named UV:
   выбирается UV карты; две карты с разными UV требуют явного Normal Map.UV Map
   с адресным сообщением вместо угадывания.
4. Общий Context, локальная замена Image.Context, named UV; проверить, что SRT
   Material Tag не применяется второй раз. Object/Flat в этом срезе не заявлены.

## Сохранность и IPR

- Старые B/C без Output открываются как раньше. Native Add повторно не дублирует
  Surface/Output. Сохранение/загрузка, Undo/Redo добавления/соединений — вручную.
- В новом Output-графе редактировать неподключённый Color: не влияет на результат
  и не вызывает full export. Перемещение нод без изменения связей — без ревизии.
- Маска/цвет/Strength дают material socket delta, связи — material graph delta;
  камера — camera-only. Не отправляются вершины/нормали/полная сцена.
- Validate Scene State должен сравнить применённые значения с независимой полной
  моделью. Этот документ не помечает сравнение пройденным заранее.
- Старый несовместимый worker отклоняется до загрузки сцены, без падения Cinema.

Native Tile Off и несколько Material Tag не заменять этим тестом: это отдельная
приёмка C4D Layers. Карточки/swatches и legacy offline не являются новым IPR-рендером.
