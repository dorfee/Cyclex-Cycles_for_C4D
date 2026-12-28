# Cyclex — rules for coding agents

Cyclex is a Blender Cycles renderer for Cinema 4D 2026.3 / 2027. Start with `README.md`,
`docs/TODO.md` (state and work queue), `docs/KNOWN_ISSUES.md` and `docs/ROADMAP.md`.

## Permissions

- Windows builds are always universal: `BUILD_ALL_RTX.bat` (`CUDA_ARCH=all`, every NVIDIA GPU in
  one package). Never build, script or document a package for a single GPU generation.
- Every build (`BUILD_ALL_RTX.bat`, `BUILD_ALL_macOS.command`, `scripts/build.ps1`,
  `scripts/macos/build.sh`, any cmake build) and every test — unit, integration, render,
  host, UI — runs only on a separate explicit command from the user.
- Editing code, reading, diffing and diagnostics do not authorize a build or a test.
- Without a command do not start Cinema 4D or the worker, download dependencies, run local
  models, extra agents or services, push or publish anything.
- Commits are allowed: commit finished, coherent steps with a clear message.
  Finished work goes to `main` (commits authored as `dorfee`) through a task worktree, see
  "Parallel work". Branch `macos` is the macOS port,
  kept by `stilviktor` and any contributor who wants to work on it; it merges `main` in.
- A Cinema 4D scene whose name contains "untitled" (any case) is scratch: agents may edit it
  and close it without saving, without asking. Any other scene: never close or save without
  a command.
- Do not ask again for a permission already given. Before installing, keep the working
  package (plugin + worker + res), make sure Cinema 4D is closed; never change prefs or
  other plugins. Never keep a plugin copy inside a `plugins` folder.

## Parallel work

Several agents may work at the same time. The main checkout (the folder with `.git/`) is shared:
it is for integration, builds and the user's own edits. Every task that edits files gets its own
worktree and branch. All commands: `scripts/agents.sh` (Git Bash on Windows, not WSL).

1. `bash scripts/agents.sh status` shows all worktrees, their changed files, files changed in two
   places and locks. If your task needs a file that is already being changed elsewhere, pick
   another task or tell the user before you start. Look again before touching a new area.
2. `bash scripts/agents.sh start <todo-id>-<slug>` creates `.worktrees/<name>` on `agent/<name>`.
   Edit and commit only there, with paths inside that folder. A worktree made by your own tool is
   equally good if it branches from the integration branch.
3. Commit code in small steps. Stage by path; never `git add -A`, `stash`, `reset --hard`,
   `checkout -- <file>` or `clean` in the main checkout or in someone else's worktree.
4. When the code is finished, `git rebase main`, and only then edit the shared documents (`docs/TODO.md`,
   `docs/KNOWN_ISSUES.md`, `docs/ROADMAP.md`, the READMEs, `licenses/PROVENANCE.md`) in one last
   commit. Change only the rows of your task; do not reflow or reorder the rest.
5. `bash scripts/agents.sh land` fast-forwards `main`. If `main` has moved, rebase and repeat. If it
   refuses because of uncommitted changes in the main checkout, leave them alone and report it.
6. `bash scripts/agents.sh remove <name>` from the main checkout after landing.

In the branch `macos` checkout the integration branch is `macos`: read `macos` for `main` above.

**Areas.** Give parallel tasks different areas. The large files are single translation units
assembled from `.inc`: two tasks in one of them will conflict.

| Area | Files |
|---|---|
| IPR / RenderView | `preview*`, `viewport_ipr.inc`, `toolbar.cpp` |
| Materials: nodes, capture, viewport | `material_nodes*`, `material_*_capture.inc`, `material_image_*`, `material_viewport*` |
| Materials: converter and readers | `material_converter*`, `material_reader_*` |
| Scene export | `scene_*`, `final_*`, `light_source.h` |
| Render, saving, Team Render | `renderer.cpp`, `render_commands.inc`, `save_here*`, `team_render*`, `worker_bridge.cpp` |
| Tags and settings | `tags.cpp`, `*_settings.h`, `res/description`, `res/strings_*` |
| Worker | `src/worker/` |

**One task at a time**, never in parallel: wire formats and capability bits (`src/shared/`,
`src/core/`), the node database `res/nodes/*.json`, dependency pins (`deps/` is shared by all
worktrees, so a new pin breaks builds of branches that still have the old one), file moves and
mass formatting. Land such a change first, then the others rebase on it. New plugin IDs,
capability bits and TODO IDs are final only after landing: whoever lands second renumbers.
`land` catches repeated plugin and TODO IDs; check capability bits by hand.

**Machine-wide resources.** Builds lock themselves: a second one stops with a message. Build
packages from the main checkout after landing; a worktree has its own `build/`, so its first
worker build compiles all kernels again. Before starting or installing into Cinema 4D or working
in its scenes, run `agents.sh lock c4d "<why>"`, and `unlock c4d` afterwards. A lock is not a
permission: the rules above still require the user's command.

## Layout

| Path | Contents | Constraints |
|---|---|---|
| `src/plugin/` | Cinema 4D module: `source/`, `res/`, `project/` | C++20, Maxon containers/strings, no new `std` |
| `src/worker/` | `cyclex_worker`, Cycles Session | `std` allowed; do not modify Cycles |
| `src/core/` | IPC, mailbox, platform layer | SDK-free, no Maxon/std objects on the wire |
| `src/shared/` | protocol and plugin ↔ worker contracts | shared by both sides |
| `tests/` | C++ unit tests without Cinema 4D and Cycles | include root is `src/` |
| `scripts/` | `agents.sh` (parallel work); Windows: `build.ps1`, `fetch_deps.ps1`, `prepare_cuda.py`; macOS: `macos/build.sh`, `install.sh`, `preflight.sh` | the Cycles SHA is identical in `fetch_deps.ps1`, `build.ps1`, `macos/common.sh` and `src/shared/build_identity.h` |
| `licenses/` | our licenses, third-party notices, `PROVENANCE.md` | |
| `docs/user/` | documentation for people who use the built plugin | English **and** Russian |
| `deps/`, `build/`, `dist/`, `.worktrees/` | downloads / build trees / packages / task worktrees | generated, never committed |

Keep the relative includes between `plugin/worker/core/shared` (`../../shared/…`):
the `src/` layout depends on them.

## Implementation invariants

- Reuse ready mechanisms from Cycles/Blender, the Maxon SDK and existing project code.
  Find an existing API before writing a new module; justify any custom glue.
- SDK 2026.3, target Cinema 4D 2026.3/2027; a shared ABI does not prove runtime behaviour.
  Never modify the SDK or downloaded dependencies. Cycles is pinned (v5.3.0, `b3f62626…`); do not fork SVM.
- plugin → worker → IPC/shared memory. Never pass pointers or SDK objects across the process
  boundary. Keep epoch/revision/ACK and capabilities; never reuse retired bits.
- Read Cinema 4D only in an allowed SDK context. Never read graphs or arrays or run
  simulations from Draw. Ownership, cancellation, Undo and shutdown are part of every task.
- Native scenes/materials/assignments stay intact. One reader serves IPR and the converter.
  Visible families: Cyclex and Principled BSDF. Technical IDs `org.cinecycles.*`,
  plugin/asset/port IDs and compatibility of saved scenes must not change.
- Apply the display transform exactly once. Distinguish color maps from data maps.
- Diagnose anything unsupported precisely; never present an approximation or stub as support.
- The black RS-only viewport with Cyclex selected is accepted: do not touch that bridge
  without a new instruction.

## Portability: every change must also compile with clang on macOS

The same `src/` is built with MSVC (Windows) and with Apple clang through the Maxon SDK CMake
(macOS, branch `macos`), where the SDK turns these warnings into errors (`-Werror`). MSVC accepts
all of the cases below silently, so a Windows build does not prove the Mac build. Write new code so
that it compiles on both (each case below has broken the Mac build at least once):

- **No shadowing** (`-Wshadow`): a local, lambda parameter or loop variable must not reuse the name
  of an outer local, a parameter or a class field (`input`, `rows`, `width`, `material` broke it).
  Give the inner one its own name.
- **No implicit 64 → 32 bit** (`-Wshorten-64-to-32`): `String::GetLength()`, `GetCount()`, `Int`,
  `Int64` and `size_t` are 64-bit. Use `Int`, or cast explicitly: `Int32(text.GetLength())`.
- **No implicit int → float** (`-Wimplicit-int-float-conversion`): `Float32(i)`, not `f - i`.
- **Free functions need a prototype** (`-Wmissing-prototypes`): make them `static`, put them in an
  anonymous namespace, or declare them before the definition.
- **Nested structs with default member initializers** (`struct V { UInt32 id=0; };` declared inside a
  class, including through an `.inc` included in a class body) must not be value-initialized while
  the enclosing class is still incomplete: in default arguments (`const V& v=V{}`, `=V()`), in
  default member initializers of other fields. clang reports "default member initializer for 'x'
  needed within definition of enclosing class" and then "no viable overloaded '='". Give such
  structs constructors instead of `=0` initializers, or pass all fields explicitly (`V{nullptr,0}`).
- **Platform code** goes to `src/core/platform/{windows,darwin,posix}` or under
  `#if defined(_WIN32)` with a working macOS branch or an explicit, diagnosed refusal. Paths are
  UTF-8 on macOS; no `wchar_t` APIs, backslash separators or drive letters outside the Windows branch.
- **Never hard-code machine paths** (home folders, checkouts): the worker is found only beside the
  plugin (`worker/`), the same on both platforms.

After a change to `src/`, say in the commit or the handoff that it is not yet built on macOS.
The Mac build runs on the user's Mac (`bash scripts/macos/build.sh all`); its errors come back as
`build/logs/macos-plugin-*.log.errors`.

## Licenses and provenance

- The license in effect is GPL-3.0-or-later. Mark new files with
  `// SPDX-License-Identifier: GPL-3.0-or-later`.
- Record every borrowing (code, pattern, icon, config) in `licenses/PROVENANCE.md`:
  source, SHA, license, what was changed.
- Do not add new third-party GPL code: it blocks the move to the Cyclex License (B4).
  Apache-2.0 / MIT / BSD / MPL-2.0 are fine with notices kept.
- Do not vendor third-party code: dependencies are downloaded with a pinned version by
  `scripts/fetch_deps.ps1` / `scripts/macos/build.sh deps`.
- Never name third-party software in new text (docs, comments, commit messages, UI,
  identifiers) except Cycles and the Cinema 4D SDK. Describe ideas by what they do, not by
  where they were seen. Exception: output presets named after the program a file is meant
  for (for example a preset that writes what a compositing or image editor expects) may name
  that program in the UI and in `docs/user/`. Only attribution that a license legally requires (`licenses/`,
  third-party notices, `PROVENANCE.md`) keeps the original names.

## Language

- Everything in the repository is English: docs, comments, commit messages, script output.
- Only documentation for users of the built plugin (`docs/user/`, license texts for users) is
  written in English and Russian, as `*.en.md` + `*.ru.md` with the same content.
- The root `README.md` has translations `README.ru.md` and `README.zh-CN.md` with the same
  content and a language switcher at the top; update all three together.
- Plugin UI localization stays in `src/plugin/res` (`strings_*`, `*.ru-RU.json`).

## Documentation

- The work queue lives only in `docs/TODO.md` (ID, priority, acceptance criterion; never reuse
  an ID) with a "State" section on top. Scope and order: `docs/ROADMAP.md`. Defects:
  `docs/KNOWN_ISSUES.md`. No separate plans, PLAN-N files, dated checkpoints or second queues.
- Distinguish: prepared in source / built / installed / verified. Keep user observations
  separate from agent runs, with a date.
- After a change update the affected TODO / KNOWN_ISSUES / contract in `src/shared`;
  ROADMAP when intentions or stages change. Do not copy build history into several places.
- Never claim PASS because a scenario exists or the code compiles. Show the user the visual
  results of permitted checks, including failures.
- Never add personal paths, scenes, dumps or third-party assets to the repository.

## Working with code

- `rg` and enough context first, then a minimal diff.
- Never discard someone else's staged/unstaged changes.
