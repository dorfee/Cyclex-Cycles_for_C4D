# Проверенные SDK/Cycles контракты и открытые вопросы

База: локальные SDK2026.3 headers и pinned Cycles. Это API-справочник;
не подтверждение host acceptance. Исходники и enum types проверять перед правкой.

## Tag Override / SVG (source preparation 2026-11-02)
- SDK2026.3 NodeData GetDParameter/SetDParameter и DESCFLAGS_GET::PARAM_GET
  дают read-only mirrors source values без изменения объектов. GetDEnabling
  выключает редактирование группы при Override OFF. Seed выполняется только
  при первой явной установке Override, не при чтении/импорте/Draw.
- image.framework/maxon/gfx_image_vector.h: VectorImageInterface::Init(Url)
  поддерживает SVG. RegisterTagPlugin/RegisterCommandPlugin в базе 2026.3
  принимают BaseBitmap; в поставке используются PNG,
  подготовленный из SVG. Python2027 InitWithVectorFile не предполагается в C++2026.
- Native CameraObject getters, RS virtual FOV и текущий 108-byte state сохранены.
  RS source lens в UI/seed нормализуется в эквивалентный Horizontal sensor через
  public horizontal FOV; enum Crop/Fit/Square нельзя просто clamp в другой fit.
  Camera/Object wire сохранён; новый LightDesc1 описан ниже.

## Startup resource corrections (built/installed local-20261102-161804-192; host pending)
- NodeSpace LoadDescription failed in the previous local-20261102-153341-990;
  all 6 inspected tags expose only Tbase fields. See issues/materials-viewport.md.
- DATATYPE=int is architecture-independent declaration metadata. DEFAULTVALUE
  contains an actual runtime value: maxon::Int on x64 is Int64. New sequence
  defaults now use serialized int64, preserving declared Int and existing ports.
- Classic description headers now contain local numeric aliases for every
  displayed tag symbol, using the SDK guard/enum format. No nested C++ include
  dependency for resource parsing; saved numeric IDs unchanged.
- Converter/Feedback retain original initialization stage; a failed NodeSpace
  stays unavailable without silently converting or rewriting scene materials.
- The installed correction restored NodeSpace availability, confirmed through
  read-only MCP; its tag descriptions still failed. The next correction is now
  built/installed as local-20261102-171814-090: CYCLE contains symbols/semicolons,
  labels live in .str, numeric choices in .h.
  Inline labels were present in six lists across all three tags. DEFAULT is a
  GROUP layout flag, not REAL's stored-value initializer (InitObjectTag sets 1).
  UNIT DEGREE/PERCENT resource bounds use display units, while stored values
  remain radians/fractions. Build/install completed; host acceptance pending.

## Native/RS lights (source-only)
- SDK olight.h/orslight.h/drsfile.h задают native/RS enum и compound RSFile path
  через публичный sub-DescID REDSHIFT_FILE_PATH; приватные структуры не читаются.
- Pinned Cycles Light classes включают Point/Spot/Area/Sun/Background; World
  строится Background/EnvironmentTexture/AddClosure. IESLightNode принимает
  filename или готовый IES text; IESFile::load проверяет ограниченный <=4 MiB файл.
- SDK AssetData::Add из MSG_GETALLASSETS сохраняет parameterId для Tag paths;
  RSFile rewrite оставлен владельцу SDK/RS. Runtime NET не подтверждён.
- Fields12/13/14 + named LightDesc=1 в negotiated BuildInfo, точное совпадение
  токена и pre-send gate каждой revision. Feature bit16 остаётся retired.
  Старые поля0..11, envelope1 и MaterialDesc6 сохранены.
- Draw перемещает последний полный light snapshot; IO/шейдеры — data observer.
  [Layout/units/limits](light-settings.md), [ADR0012](../adr/0012-light-description.md).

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
  metadata/user databases не менять. Секвенции — группа Animation (node-authoring); UDIM — Warning+constant.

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

## IPR/PV color adapter (source inspection only)
- SDK2026.3 c4d_basebitmap.cpp AutoBitmap вызывает Init(resourcePath + str),
  а не InitWith. c4d_tagdata.h требует RGB24 плюс alpha; новый loader делает
  такую копию, явные res/icons компоненты и адресный tag.icon error. Это ещё
  не установленная причина/доказанное исправление отсутствия иконок в Cinema.
- OcioConfigInterface/OcioProcessorInterface и ColorProfile::CreateProfile
  помечены private. Не использовать их как public API. Используются публичные
  BaseDocument CopyLinearWorkflow/UpdateOcioColorSpaces/GetOcioProfiles/
  GetOcio*Names/GetColorSpaceIdFromName и отдельный color-only документ.
- c4d_videopostdata.h GetColorProfileInfo разрешает менять rendering/view/display
  profiles; ColorProfile::SetInternalProfile публичен. Runtime порядок и
  контракт сохранения/альфы остаются проверкой, не выводом по сигнатурам.
- ScrollGroupBegin принимает SCROLLGROUP_VERT (Int32), не SCROLLGROUP::VERTICAL.
