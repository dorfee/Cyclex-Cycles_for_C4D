# Карта готовых решений и собственных адаптеров

Обязательный принцип: сначала готовый SDK/Cycles/существующий проектный API,
затем минимальный glue под C4D 2026.3/2027. Ничего из reference repos не менять.
SHA/лицензии — [dependencies](dependencies.md) и [PROVENANCE](../../licenses/PROVENANCE.md).

| Подсистема | Готовая основа | Наш glue / граница |
|---|---|---|
| Сцена/теги | LuxC4D Hierarchy, Blender mesh/object/light/camera adapters, Maxon evaluated caches | C4D types/ownership, IDs, normals/UV/assignment maps |
| Сеанс/IPR | Cycles Session/Progress/Scene updates, CCSycles pixel accumulator | Persistent IPC/mailbox, epoch/ACK/revision, bounded presentation |
| Материалы | Cycles ShaderGraph/Principled/Diffuse/Transparent/Mix/Normal/Bump, ImageManager/OIIO | Общий foreign reader, B/C graph ports, converter, inventory/approximation diagnostics |
| UV/нормали | SDK Phong/Normal/GenerateUVW на private map, Cycles MikkTSpace | Native tag projection/selected UV binding, coordinate transforms |
| Viewport/authoring | Maxon MaterialExchange/TextureProvider, example.nodes observer, SDK image asset/port tuple | Owned snapshots/provider lifetime/invalidation; native drop service ports |
| Category/UI | BuiltinAssetLoadersNew CategoryAsset, GeDialog ASYNC/RestoreLayout/DescriptionCustomGui | Stable Cyclex category, modeless converter, Preview/Feedback/Advanced |
| Камера/свет | Public native/RS SDK params, Cycles Camera/Light nodes | Framing/DOF/physical mapping и tags; полный RS light mapping ещё впереди |
| Частицы | Public ParticleGroupObject ...R, Cycles PointCloud/AttributeSet/packed_float3, Blender pointcloud exporter | Versioned LE descriptor, limits/lifetime/material/group controls |
| Final/сеть | VideoPost SkipRenderProcess/INNER, VPBuffer, native NET callbacks/assets/frameBmp, Cycles Denoiser | Render-doc requests, capabilities, task IDs/retry/assembly/private auxiliary buffers |
| Diagnostics | Cycles Device error/Session lifecycle, existing CSV, public CUEW/NVML where available | Bounded ring, cached first-error/partial JSON, Feedback mapping |

Не создавать свой image decoder, BSDF/SVM kernel, simulator, rasterizer или
второй scene reader ради адаптации. Color correction/Ramp/Curves passthrough не
равен их поддержке. renderEngine/MatConverters служат источником реальных RS
портов/организации графа; не исполнять сторонние scripts ради чтения.
Hydra H0 no-go относится к миграции backend, а не запрету читать его adapters.
