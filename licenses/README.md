# Licenses

## Cyclex (our code) — `cyclex/`

| File | Status |
|---|---|
| `GPL-3.0.txt` | **In effect.** Cyclex sources are GPL-3.0-or-later (same text as `/LICENSE`). |
| `Cyclex-License-1.0.draft.en.md` | Draft, not in effect. Planned license for new versions. |
| `Cyclex-License-1.0.draft.ru.md` | Russian translation of the draft. |

The planned license can apply only after the third-party GPL parts listed in `PROVENANCE.md`
(adapted LuxC4D code, Blender icons/artwork) are rewritten or replaced. Released versions stay GPL.

## Third-party — `third-party/`

| Component | License | Where |
|---|---|---|
| CCSycles (pass buffer basis) | Apache-2.0 | `CCSycles-Apache-2.0.txt`, used in `src/worker/pass_buffer.*` |
| Maxon SDK examples (adapted patterns) | Apache-2.0 | `Maxon-Examples-Apache-2.0.txt` |
| Blender icons/artwork | GPL-2.0-or-later | `blender-icons/`, used in `src/plugin/res/icons` |
| Blender OCIO config | see `PROVENANCE.md` | `src/plugin/res/ocio/blender` |

### Planned: DLSS Ray Reconstruction (TODO DL1) — not used, not shipped yet

| Component | License | Where / conditions |
|---|---|---|
| Cycles DLSS denoiser (`integrator/denoiser_dlss.*`, Cycles v5.3.0) | Apache-2.0, © NVIDIA Corporation, Blender Foundation | Comes with the Cycles download; notices kept |
| NVIDIA DLSS SDK 310.9.1: headers (build) and `nvngx_dlssd.dll` (runtime) | NVIDIA RTX SDKs License (proprietary) | `nvidia-dlss/NVIDIA-RTX-SDKs-LICENSE.txt`; never commit SDK files |

Before a package may contain the DLSS SDK:

- **Not under the GPL.** Section 4(e) forbids using the SDK in a way that subjects it to an open
  source license, so it waits for the move to the Cyclex License (B4) and a legal review.
- The end-user terms must protect the SDK at least as well as its own license (2c), forbid reverse
  engineering of it (4a) and limit it to NVIDIA GPUs (supplement 1). Cloud use only on NVIDIA vGPU
  systems (supplement 3) — relevant for Team Render services.
- Ship the license text; attribute the SDK with the NVIDIA marks in the About box and splash
  screen (supplement 7.1b).
- Notify NVIDIA before a commercial release (supplement 4).

Not stored in this repository, downloaded by `scripts/fetch_deps.ps1` with their own license files:
Blender Cycles (Apache-2.0), Blender precompiled libraries (OpenImageIO, KTX-Software, OpenEXR, OpenColorIO,
OpenVDB MPL-2.0, OpenSubdiv, TBB …), NVIDIA OptiX headers, NVIDIA CUDA redistributables.
The Cycles runtime license notices are shipped in the package `worker\` folder.
Maxon Cinema 4D C++ SDK is obtained separately from Maxon under its own terms.

## Provenance

`PROVENANCE.md` records, file by file, which upstream code or API each part reuses and under
which license. Its paths are written relative to the old repository layout:
`plugin/`, `worker/`, `core/`, `shared/` are now under `src/`; `licenses/blender-icons` is
now `licenses/third-party/blender-icons`.
