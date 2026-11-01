# Office .41 — MCP, conversion and reference audit

2026-10-29, Europe/Minsk. Read-only inspection requested by the user. No scene
edits, conversion, evaluation, render, tests or build were launched by the agent.
The user opened the original document during inspection. PID 49092.

## Confirmed state

- Both IPR starts in Feedback identify plugin `2026.10.29.41-material-reader`,
  worker `2026.10.29.worker-native-pbr-v6`, Cycles
  `a456b761034dda42c32eef9f4aae0fa5a5c9f604`, capabilities `0x01fef7ff`.
- Loaded module is the flat installed `plugins/Cinecycles/Cinecycles.xdl64`.
- Original `Downtown_Office_rs.c4d`: 263 materials, all without a Cinecycles graph.
- Current `Downtown_Office_cinecycles-test2.c4d`: 478 materials, 215 with a CC
  graph, 96 of those assigned and 119 unassigned. These are material counts,
  not the number of reassigned tags.
- The conversion report explicitly says `Converted: 215; reassigned Material
  Tags: 0`. Source backup cards indicate the AddSpace publication path for
  supported materials; zero reassigned tags does not mean no material changed.
- Assigned Monstera Leaf 03 Front, Ficus Leaf 03, Ball Cactus Body and Monitor
  Screen currently have RS graphs and no CC graph. Their fallback CC copies
  are unassigned. Do not infer assignment from a copy's name or material order.
- Five selected RS graphs (the four above plus Ceiling Light Modern 01 Wood)
  have identical read port values and connections in the two documents:
  respectively 493, 354, 348, 234 and 256 port records. This is a targeted graph
  comparison, not proof of equivalence of all render state or geometry.
- All 17 selected source texture references in each document resolve to existing
  files during the host read. `connected` inventory status proves translation
  intent, not successful pixel decoding in the worker.

## Conversion policy explains the unchanged assignments

`Convert` calls `ImagesOnly` when the reader is unsupported OR strict mode is
enabled and any issue was recorded. `ConnectTextureSet` adds filename-based
wires to that fallback but leaves `imagesOnly=true`. `GatherTags` excludes all
imagesOnly plans; AddSpace also publishes them as separate copies. Therefore
the optional filename matcher cannot change these source assignments even when
the user selects copy-and-reassign or AddSpace.

The report marks Ficus/Monstera/Cactus as `[TEXTURE SET APPROXIMATION]` and Monitor
Screen as `[IMAGES ONLY]`. The reader had found connected inputs before fallback.
No exporter failure is shown for these examples. This is consistent with strict
mode converting warnings into fallback; the checkbox state itself was not logged.
Do not blame a missing file for this policy. The dialog needs separate counts
for edited originals, assigned copies, unassigned fallback copies and skipped
materials, and must record selected options in Feedback.

## Remaining shading defects

1. **Native RS composition remains partial.** Color Layer, Noise and other
   unsupported branches become constants; correction/ramp/curves are bypassed.
   Normal/Bump enum and Base Weight fixes in .41 do not implement those branches.
   renderEngine does not provide a ready RS-to-Cycles evaluator for them.
2. **Decoration Wall still uses Flat=2** with the actual linked material
   `Ceiling Light - Modern 01 - Wood`. Prior binding audit remains applicable:
   used passthrough coordinates propagate ProjectionPending and worker replaces
   that binding with magenta. Runtime flags still are not captured in Feedback,
   so keep the distinction between source-code prediction and observed flags.
3. **Printer Cyan and Magenta** have explicit `Invalid material node 1 type=1
   parameter Base Color [1]` placeholders in epoch 1; source backups report the
   same in epoch 2. Current source Base Color constants are finite and in [0,1]:
   Cyan=(.296363086,.685445249,.950165808), Magenta=(.641525090,.078265160,.542504370),
   Base Weight=1. The bad *translated* value was not logged. Do not clamp away
   this error without capturing the actual value and translation stage.
4. **Magenta plants after conversion remain unresolved.** Current Monstera has
   one UVChannel_1 tag (13965 entries); Ficus has two UVW tags with the same name
   (53648 entries each), identical between documents. Both use UVW=6, Side=0,
   Tile=1, Seamless=0 with the same selections. Duplicate Ficus UV names matter
   only if a name lookup is used; they alone do not establish a failure of the
   ordinal/default path. Monstera/Ficus files are connected in epoch 2 inventory,
   and material.capture has no plant translation exception. Actual worker binding
   flags, selected UV ordinal and image-loader result are missing. Screenshot and
   current authoring state must not be treated as a synchronized runtime snapshot.

Worker `BindingShader` still writes missing/ambiguous UV and pending flags only
to stderr. An otherwise valid material graph can become magenta there without a
material.capture error. This diagnostic gap must be closed before claiming the
plant regression is fixed. Feedback JSONL is readable despite directory metadata
showing length 0 while its writer handle remains open; it is not an empty journal.

## Ready solutions reviewed

- `MatConverters/DunHouGo--renderEngine`, previously pinned `64e28354ab63`:
  `Redshift/material.py` channel tables, AddColorLayer, AddBump/AddBumpTree;
  `utils/converter_ports.py` explicit port metadata;
  `utils/texture_helper.py` public AssetRepository/AssetInterface URL resolution;
  `utils/node_helper.py` graph access. Upstream README describes an API wrapper,
  not an arbitrary cross-renderer shading translator.
- `aturtur--cinema4d-scripts/AR_Scripts_1.78/Node Tools/AR_NodeTexToMat.py`:
  editable per-role matching strings and gloss/normal/height routing. Its older
  node API is a reference for the rule editor, not a drop-in 2026–2027 adapter.
- `MatConverters/AUDIT.md` reviewed for downloaded sources and license limits.
  No reference code, plugins or scripts were executed or copied into the product.
  Public SDK graph/asset APIs and existing Cycles nodes remain the implementation
  base. User-facing name rules need ambiguity handling and manual slot override.

Upstream: https://github.com/DunHouGo/renderEngine

## Prioritized next changes (not implemented by this audit)

- [ ] Relay worker binding failures/recovery and image-loader failures to Feedback:
  epoch, Object/Material/Binding ID, actual flags, UV name/ordinal and file.
- [ ] Report rejected numeric parameter values and source paths, including Printer.
- [ ] Log converter options and distinct outcome counts; make assigning a usable
  guessed PBR copy an explicit option, separate from retaining images-only copies.
- [ ] Preserve supported inputs in partial mode; strict fallback must be visible
  before publication. Avoid implying that an unassigned fallback affected IPR.
- [ ] Implement Flat/other accepted projections and C4D Layers through the planned
  SDK/LuxC4D/Cycles path; retain the prior full binding acceptance criteria.
- [ ] Extend the shared RS reader with supported Color Layer/composition semantics;
  port metadata alone is insufficient. Keep IPR and converter on the same reader.
- [ ] Editable role rules and per-file slot preview; retain unknown files loose.
- [ ] Confirm plants against the exact render snapshot with worker evidence, then
  perform user visual acceptance. No new build/test is authorized in this request.

## Evidence

- Feedback: `C:/Users/Feodor/AppData/Local/Temp/Cinecycles-Feedback-49092-219913937.jsonl`.
- [Selected log records](E:/Documents/ChatGPT/EXE/work/office41-log-audit.json).
- [Graph comparisons and file references](E:/Documents/ChatGPT/EXE/work/office41-graph-comparison.json).
- [Actual object/tag inspection](E:/Documents/ChatGPT/EXE/work/office41-tags.json).
- [Log extraction script](E:/Documents/ChatGPT/EXE/work/inspect41_log.py).

## Follow-up 2026-10-30 — source fixes (not yet built)

The subsequent .42 sources include L0 worker binding/image diagnostics and
numeric rejection detail, plus Flat, RGB-domain, shared Color Layer and converter
publication fixes. [Current source scope and pending acceptance](OFFICE_MATERIALS42_FIXES.md).
This does not establish plant/Printer runtime recovery or modify saved CC graphs.
