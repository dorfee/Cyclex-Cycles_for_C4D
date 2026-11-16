# NodeSpace authoring: image drop, категория и имена

Реализация/поставка — [STATE](../STATE.md), проверка A1/A0/A2 — [TODO](../TODO.md).
Source/resource review не заменяет host-приёмку.

## Native image drop и категория

- Existing Image Texture asset `org.cinecycles.node.image` is registered through
  SDK2026.3 `NODESPACE::IMAGENODEASSETID` / `IMAGENODEPORTS`. Tuple paths map to
  `color`, `filename`, new `sequence_start`, `sequence_end`. The native editor
  owns drop placement, connections, graph transactions, Undo and notification.
- Existing URL/Color/Alpha/value/context/option ports keep their identifiers,
  datatypes and defaults. SDK service ports are generic Int, default zero,
  hidden/disabled in the property UI. Concrete serialized defaults are Int64 on
  the Windows x64 target (Windows x64 representation). Both EN/RU string tables contain labels.
- Existing typed URL resolver, Asset Browser URL/cache handling, worker image
  nodes and viewport provider are reused. No filesystem copy, filename-based
  PBR guessing, custom drop dispatcher or manual event pumping was added.
- Explicit sequence ranges or UDIM/frame tokens produce an addressed warning
  and keep that input's stored constant. Other inputs/materials continue.
  Viewport publishes owned Info status through FeedbackDeferred (no stale active
  warning counter after edits); IPR publishes Warning and uses
  the existing imageIssues snapshot/recovery. Plain numbered still filenames
  are not guessed to be animation or UDIM.
- Categories (N1) are built-in CategoryAssets from BuiltinAssetLoadersNew
  (`material_node_authoring.inc`): `org.cinecycles.assetcategory.cyclex` "Cyclex"
  under Cinema's Nodes category (`category@52d8f01357834200aa0dc28f0e61bbb3`) and
  Blender Add-menu subcategories `.shader`, `.texture`, `.color`, `.vector`,
  `.input`, `.output`. Localized names and the parent come from read-only metadata
  folders `res/assets/<id>/` (`strings_en-US.meta`, `strings_ru-RU.meta`,
  `net.maxon.node.category.meta`, UTF-8 BOM, CRLF): GetMetaString does not read a
  plain NAME string from the metadata dictionary. No user database is modified.
- Each node's `_info.menucategory` names its subcategory: Shader — Principled,
  Standard Surface, Translucent, Glass, Metallic, Toon, Mix Shader, Transparent;
  Texture — Image, Noise, Voronoi, Gradient; Color — Color Adjust, Mix Color, Mask
  Multiply, Color Ramp; Vector — Bump, Normal Map, UV Context; Input — Particle
  Color/Alpha; Output — Material Output. NODE::BASE::CATEGORY is not used.
- Node names: in EN/RU string tables the `net.maxon.object.base.name` entry must
  follow the `include net.maxon.node.base` entry, otherwise "Node Base" wins.
  Node `ui.info.defaultname` ids are not used.
- Port groups (N3): Principled/Standard Surface ports are in collapsible groups
  (`group` entries under `net.maxon.node.base.group.inputs`, 2 columns,
  `groupdefaultopen` only for Base/Reflection); group names in EN/RU as `group`
  translatedstring. Enum labels use `string` entries `<attr>#enum#<id>`.
- New materials (N2) are BSDF → Material Output (`shader`→`surface`); presets
  Cyclex Toon/Glass/Metallic/Translucent use the same command with another BSDF.
- Visible node/space/renderer/menu/tag/converter/Preview/Feedback/Advanced Render
  labels, messages and new material names use Cyclex / Cycles (Blender names).
  Image Texure typo is corrected in EN/RU. Worker-facing human messages also
  use Cyclex. Existing user-authored material/node names are not migrated.

## Particle nodes и явный preset

Particle Color/Alpha добавляют два asset ID с единственным типизированным output,
без миграции прежних портов. Explicit Particle Material command переиспользует
существующий CreateMaterialCommand/graph transaction и проверяемую Undo-вставку.
`Update(false, true)` после вставки запрашивает штатное обновление материала;
это не доказательство устранения M1. [Атрибуты/приближение](particles.md).

## Viewport provider: завершение и fallback

TakeOutput возвращает final после последней подготовленной итерации либо terminal
failure; пустой poll до первого Compute сам по себе не завершает provider. Ошибка
Initialize сбрасывает owned images/programs/output; ошибка Compute не оставляет
запрос бесконечно незавершённым. Декодирование/канальный fallback адресованы в
Feedback Info и вне V0, без unmanaged warning counter и новых scene revisions.
Configure по-прежнему читает только owned plan. Decode следует public SDK
UrlFileCache::IsAccessible: доступный дисковый файл читается напрямую без temp copy;
asset/preset/virtual URL держит cache pin до завершения GetPixel. Это не runtime-диагноз M1.

## Совместимость IDs

The structured resource diff preserved all pre-existing node/port descriptions,
except Menu Category; only two new service ports were added. Source review
preserved command/plugin/node/space IDs, org.cinecycles.*, enums, INI section
Cinecycles and environment/IPC keys. By explicit user instruction, the delivered
plugin filename/folder is now Cyclex.xdl64 in plugins/Cyclex; cinecycles.ini and
the worker filename/runtime directory retain their technical names. The existing
protocol and MaterialDesc are unchanged. Particle fixes from .47 remain present.
User-authored icon sources are not automatically rewritten.

## Команды диагностики

Viewport Diagnostics V0 и RS Viewport Probe V1a убраны из Cyclex меню редактора
и Material Manager. При пересборке menu resources удаляются и уже имеющиеся
entries по точным command IDs. Регистрация команд/IDs сохраняется для отдельной
явной технической диагностики; обычная работа/рендер от этих пунктов не зависит.
Новые defaults и Lights/Cameras converter options: [контракт](materials.md).
