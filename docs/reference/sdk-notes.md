# Проверенные SDK/Cycles контракты и открытые вопросы

База: локальные SDK2026.3 headers и pinned Cycles. Это API-справочник;
не подтверждение host acceptance. Исходники и enum types проверять перед правкой.

## Потоки, ownership и регистрация
- Сцену/graphs читать в разрешённом main/no-draw контексте. Из Draw только
  разрешённые evaluated transforms/owned snapshots; не выполнять EvaluatePasses,
  StopAllThreads и file/graph traversal ради перерисовки. Existing SceneReadBarrier
  использует public StopDrawViewsThread один раз на data poll.
- GeDialog::DestroyWindow возвращает void; BaseArray CopyFrom возвращает Result,
  move-only BindingIdentity нельзя неявно копировать. OcioConverter Init создаёт
  owned converter, DeleteObj освобождает; lifetime render assets/OCIO до worker stop.
- Module/NodeSpace registration lifecycle важен: отсутствие renderer/assets в .38
  не было доказательством «неправильной папки» одним именем. Сохранять stable IDs.

## NodeSpace / viewport / image drop
- Exchange принадлежит NodeSpace; HasSpace/GetGraph/end node проверяются реально,
  не по открытому редактору. Нельзя произвольно зарегистрировать два пространства
  на один renderer: см. SDK node_spaces.h. Нет графа в активном пространстве —
  отдельный сценарий, не доказательство внутренней причины чёрного fallback.
- VIEWPORTMATERIAL bundles имеют Base Color, ALPHA, SPECULAR_ROUGHNESS,
  BASE_NORMAL/SPECULAR_NORMAL в datadescription_node_bundles.h. Наличие канала не
  доказывает корректную публикацию texture provider. ConfigureTextureProviderRequest
  вызывается при viewport refresh; исходный graph там читать небезопасно.
- Prepared native drop: NODESPACE::IMAGENODEASSETID / IMAGENODEPORTS связывают
  existing image asset с color/filename/sequence_start/sequence_end. Placement,
  links, transactions/Undo выполняет native editor; service ports generic Int=0.
- CategoryAsset через BuiltinAssetLoadersNew, UI Menu Category на всех own assets.
  NODE::BASE::CATEGORY не заменяет Asset Browser category. Global Uncategorized
  metadata/user databases не менять. Range/UDIM/sequence сейчас Warning+constant.

## Reader / UV / ресурсы
- В RS Int64-enum надо читать фактический GeData datatype; GetInt32 не заменяет
  подтверждённый numeric conversion. Base Weight IDs проверяются по ports.
- Назначение берётся из TextureTag::GetMaterial()/ID, не index/material name.
  Color off не блокирует Reflectance diffuse; Metallic определяется Fresnel.
- Layer Shader читается публичным API/links, не первым Bitmap-child. Non-UVW
  projection flags могут блокировать worker binding целиком; SDK GenerateUVW
  вызывается для private UV, не меняя source tags/UV/selection.
- Normal Map → Bump.Base Normal → Surface.Normal; tangent basis соответствует
  выбранной UV map. Для projected normals отсутствие UV tangent basis — явное
  ограничение, нельзя молча использовать чужую UVW.
- Image inventory отдельно от used graph. Resolve URL/cache асинхронно; недоступный
  asset — addressable fallback, не OOM/protocol fallback. Не грузить loose images.
  Color/data/linear workflow и один display transform различаются по пути.

## PointCloud / material attributes
- SDK ParticleGroupObject GetParticlePositionsR эквивалентен GetPointR (local).
  Radius/Color count=0 при непустых positions означает невыделенный канал.
  ColorA32 — float RGBA. GPU Download/cache/colorspace поведение UNVERIFIED.
- PointCloud position — packed_float3 12B, float3 16B писать нельзя. Standard
  VertexColor не поддержан; named TypeColor/TypeFloat + ATTR_ELEMENT_VERTEX.
- AttributeNode outputs Color/Vector/Fac/Alpha; scalar value — Fac, Alpha=1
  для Float. Default Value input не существует. NormalMapNode attribute getter
  нельзя читать через AttributeNode cast. User Data typed/default mapping ещё нет.

## Final / NET
- SkipRenderProcess в VIDEOPOSTCALL::RENDER; render в INNER при open=true,
  строки VPBuffer::SetLine, TestBreak в ожидании и на строке. Не GeSleep/pump UI.
- VPBuffer→MultipassBitmap, public SetData progress. Контракт alpha association
  SetLine не устанавливает: PNG/EXR Straight Alpha тест обязателен.
- RDATA_RENDERREGION borders Int32, inclusivity UNVERIFIED. lib_net.h содержит
  native NET callbacks, NetSendData и NetRenderGetAssetFromServer; destination
  single-frame — supplied frameBmp. Callback revision захватывать по значению.
- Headless client/main queue/custom message routing — отдельная приёмка.
  Sync main-thread RenderDocument/CLI/Queue пока не объявлены поддержанными.

## Wire / limits
Envelope1, MaterialDesc6 с чтением5; Settings/Job fields2/3, caps27/28/29;
private denoise FrameReady2 / cap30 / command20; Particle kind7/version1/cap31.
UV layouts и binding versions — соответствующие shared headers (не старый ADR).
Mapped scene <=256MiB; inline <=16MiB. Particle <=1,048,576/group и64MiB total.
NET denoise input: 24+pixels*40 + envelope <=256MiB. Cap bit16 retired.
Version+cap checks до render; совместимые разные build IDs сами по себе не ошибка.
