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
- `org.cinecycles.assetcategory.cyclex` is supplied as a built-in CategoryAsset through the documented
  BuiltinAssetLoadersNew registry. It is enumerated with type/id filtering,
  fixed identity/version and name Cyclex. No user database or Uncategorized
  metadata is modified. The category is tied to the module lifecycle.
- All 14 node assets have UI Menu Category Cyclex, shared by both families.
  NODE::BASE::CATEGORY is not used as a substitute for Asset Browser categories.
- Visible node/space/renderer/menu/tag/converter/Preview/Feedback/Advanced Render
  labels, messages and new material names use Cyclex / Cycles (Blender).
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
