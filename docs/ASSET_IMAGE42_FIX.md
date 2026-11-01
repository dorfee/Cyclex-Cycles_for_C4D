# Missing asset image — recoverable capture .42 source fix

2026-10-30. User provided epoch6, Social_v7.c4d, installed plugin .41.
Start IPR failed during initial scene/material capture; worker was never started.
The camera approximation is a warning and is not the cause of this stop.

## Evidence from read-only MCP and log

- C4D2027 session b4d0408e2481 unchanged. User now explicitly authorized Social_v7.
- LENS_IMG: type5703, node-based, RS and Cinecycles Nimbus spaces present.
- Normalizing asset:///file_3bb2f80ecccebc51~.psd?name=oukitel_new copy.psd&db=C4d_database
  reproduces the supplied `No asset found for Url` error.
- User preferences repository FindLatestAsset(File, file_3bb2f80ecccebc51, latest)
  returns a null AssetDescription; IsNullValue()=true. Python bool(reference)
  incorrectly appeared true for that null wrapper; the explicit null query is
  the evidence. The URL name/database query is only diagnostic metadata (SDK assets.h).
- Reading graph children via the Python graph wrapper failed with `no target to
  copy`; exact node connections were not verified. GetAllAssetsNew wrapper call
  returned an integer, not the expected iterable; it was not used as evidence.
  C++ SDK exposes dependency/scope APIs not bound in this Python maxon module.
- User log: Cinecycles-IPR-5684-22049875.log, material entity186, capture_error,
  worker not started. .41 does not expose the exact C++ exception type/stack;
  do not claim its class from the message alone.

No scene, material, graph, assignments, preferences or asset database were changed.
No render, worker, host launch, build or automated test was run.

## Source fix

1. In the existing asynchronous image resolver, use SDK
   AssetInterface::GetDependencyFromAssetUrl/GetRepositoryScope and
   AssetRepository::FindLatestAsset, honoring scope, type and exact/latest version.
   A documented null lookup becomes an explicit recoverable input rejection
   before the URL scheme handler can abort capture. Available assets continue
   through the same UrlFileCache and pinned cache handle as before.
2. Job completion uses finally/release after the failure/path is set. Missing
   repository remains an IllegalState failure. No broad catch of arbitrary SDK
   errors or message-string matching was added. Existing fatal allocation/state/
   cancellation/protocol behavior is retained.
3. Own CC graph image capture handles the same explicit resource rejection per
   input: omit the unavailable sampler, retain each consuming input's stored
   value and the rest of the graph/scene. Return source URL, node path and detail
   in owned MaterialGraphData; main capture publishes warning
   material.image_unavailable with document/epoch/material context.
4. Complete own-graph snapshots resolve the warning when the resource becomes
   available. Pending captures do not prematurely clear it. Existing 5s failed
   resource retry and periodic material capture are retained. Foreign native PBR
   reader already uses per-image constant fallback and shares the fixed resolver.
5. Stored authoring URLs remain intact. No guessed disk file or unrelated texture
   is substituted, and an absent PSD is not sent to worker. This does not restore
   a deleted/unmounted source asset: its original image still requires the database
   or exact original file to become available.

Plugin candidate: 2026.10.30.42-materials-assets-l0. Prior .42 Flat/RGB/Color Layer/
converter and L0 diagnostic changes are preserved. Worker source unchanged from
2026.10.30.worker-materials-flat-l0; paired .42 capabilities still required.
Installed .41 binaries are unchanged. Source/API/diff review only; compile and
user host acceptance pending separate authorization.

## Ready APIs and remaining acceptance

SDK2026.3 maxon/assets.h, idandversion.h, urlfile_cache.h, and example.assets
examples_databases.cpp confirm null FindLatestAsset and public ID/version tuples.
Plugin project already links asset.framework. Existing resolver/service IO queue,
StrongRef cache ownership, reader fallback and Feedback snapshots reused. No
vendor modifications, extra dependency, decoder, baking or foreign code copied.

After an authorized build, user acceptance should cover Start with this missing
asset, retained other material channels/scene, warning, restoration after mounting
the resource, two consumers of one missing sampler, existing local/asset images,
failed resolve followed by Stop/document switch, and Validate Scene State parity.
Real OOM/state/protocol failures must still stop. These checks have not been run.
