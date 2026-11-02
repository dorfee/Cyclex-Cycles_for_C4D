# Материалы и viewport: что ещё исправить/проверить

## M1 — текстуры появляются не сразу
Пользователь: Cyclex-материалы сначала белые без картинок; корректные текстуры
появились после добавления чужих объектов/материалов. Проверить initial provider
request → ready generation → invalidation/public material update. Не читать
source graph в ConfigureTextureProviderRequest/Draw. Сохранять последний ready
provider и освобождать задачи закрытого документа. Native drop source changes
2026-11-02 ещё не подтверждают исправление этой ошибки.

## M2 — часть IPR выглядит светлее
RS/RS viewport правильный; IPR с RS и с converted материалами похож по высветлению,
Hydrangea выглядит нормально. Raw DOCUMENT_COLOR_MANAGEMENT=1, PROFILE=0,
LINEARWORKFLOW=1 не доказывают корректный OCIO view transform. Сравнить одинаковые
image decode/space, Base Weight/color, native свет, linear frame и финальный
display. Не компенсировать всё gamma1/2.2 без измерения.

## M3 — Corn Plant magenta
Сохранённые worker.binding записи leaf/Cloner: projection=6, flags=1 MissingUv,
selected_uv_ordinal=4294967295, requested_uv=''. Это доказывает placeholder для
тех bindings, но не объясняет потерю UV из source/generated cache. Цветовой JPG
connected; SSS Warning не доказан как причина magenta. Проверить source→cache→
assignment metadata и сохранить стабильные poly/selection/material IDs.
[Снимок](../evidence/mcp/observations44-20261031.json).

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
нет revisions от повторного Draw; скриншоты/trace сохранять. [План](../plans/materials-rendering.md).
