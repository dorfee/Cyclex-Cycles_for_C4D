# Cyclex: native image drop, category and presentation names

2026-11-02. Prepared in source by explicit implementation request. Installed
.47 remains unchanged. No build, install, Cinema, worker or tests were run.

## Подготовлено в исходниках (не установлено)

- Existing Image Texture asset `org.cinecycles.node.image` is registered through
  SDK2026.3 `NODESPACE::IMAGENODEASSETID` / `IMAGENODEPORTS`. Tuple paths map to
  `color`, `filename`, new `sequence_start`, `sequence_end`. The native editor
  owns drop placement, connections, graph transactions, Undo and notification.
- Existing URL/Color/Alpha/value/context/option ports keep their identifiers,
  datatypes and defaults. SDK service ports are generic Int, default zero,
  hidden/disabled in the property UI. Both EN/RU string tables contain labels.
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
- All 12 node assets have UI Menu Category Cyclex, shared by both families.
  NODE::BASE::CATEGORY is not used as a substitute for Asset Browser categories.
- Visible node/space/renderer/menu/tag/converter/Preview/Feedback/Advanced Render
  labels, messages and new material names use Cyclex / Cycles (Blender).
  Image Texure typo is corrected in EN/RU. Worker-facing human messages also
  use Cyclex. Existing user-authored material/node names are not migrated.

## Compatibility and source review

The structured resource diff preserved all pre-existing node/port descriptions,
except Menu Category; only two new service ports were added. Source review
preserved command/plugin/node/space IDs, org.cinecycles.*, enums, paths, filenames,
INI section Cinecycles, environment/IPC keys and build identities. The existing
protocol and MaterialDesc are unchanged. Particle fixes from .47 remain present.
User icon files were not changed. Source/diff review is not host acceptance.

## Отдельная приёмка (не запускалась)

1. Build/install with backup of .47; inspect native registration failures and
   confirm the category loader does not block the renderer/NodeSpace.
2. Drop a supported PNG/JPEG/EXR from Explorer onto canvas and compatible
   Color/value ports; inspect URL, connections, Color Space/Alpha options.
3. Drop several unrelated stills, including numbered names; inspect per-file
   behavior, placement and Undo/Redo. Test spaces and Cyrillic in paths.
4. Drop Asset Browser images (available and downloading assets). Verify resource
   resolution, immediate viewport update and IPR without adding unrelated nodes,
   scene objects or Reload. Unconnected nodes require no worker image upload.
5. Deliberately use a sequence range / explicit UDIM token: warning with node/
   URL and constant fallback, no incorrect first-frame/tile success claim.
6. Verify Cyclex category, node search and EN/RU labels; no global Uncategorized
   rename. Both Cyclex and Cycles (Blender) surfaces remain available.
7. Open a saved .47 scene, save/reopen and Undo/Redo: no missing node assets,
   URL/link/assignment changes or automatic rewriting of custom names.

All these runtime behaviors remain UNVERIFIED until separately authorized.
Ramp, OpenPBR, OSL, animated images, UDIM and new icons are outside this change.
