// SPDX-License-Identifier: GPL-3.0-or-later
// C4D graph capture only. Backend nodes are native pinned Cycles nodes.
// Context expands to Attribute + Mapping; no coordinate or normal kernel here.
namespace
{
const char *const kPrincipledInputs[] = { "base_color", "emission_color", "roughness", "metallic",
 "ior", "specular", "transmission", "alpha", "emission_strength", "normal", "coat", "coat_color", "coat_roughness", "coat_ior", "sheen", "sheen_color", "sheen_roughness" };
// The producing output port of an input, or invalid when unlinked. Wire Rerouters
// (net.maxon.node.reroute: in -> out) are transparent: the wire is followed through
// any chain of them, and a rerouter with nothing on "in" counts as unlinked.
maxon::Result<maxon::GraphNode> ImageSource(const maxon::GraphNode& input, Bool *rejected)
{
 iferr_scope;
 maxon::GraphNode port = input, result;
 for (Int hop = 0; hop < 256 && port.IsValid(); ++hop)
 {
  result = maxon::GraphNode();
  port.GetConnections(maxon::PORT_DIR::INPUT,
   [&](const maxon::GraphConnection& wire) -> maxon::Result<Bool>
   {
    if (wire.second[maxon::Wires::INHIBIT] != maxon::WIRE_MODE::NONE) return true;
    if (result.IsValid()) return RejectMaterialInput(rejected, "Multiple active input wires."_s);
    result = wire.first; return true;
   }) iferr_return;
  if (!result.IsValid() || result.GetKind() != maxon::NODE_KIND::OUTPORT) return result;
  const auto owner = result.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
  if (!owner.IsValid()) return result;
  const auto asset = owner.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
  if (asset.Get<0>() != maxon::Id("net.maxon.node.reroute")) return result;
  port = owner.GetInputs().FindChild(maxon::Id("in")) iferr_return;
 }
 if (port.IsValid()) return RejectMaterialInput(rejected, "Wire Rerouter chain is too long or cyclic."_s);
 return maxon::GraphNode();
}
maxon::Result<UInt32> ImageOption(const maxon::GraphNode& node, const char *port,
 const char *const *choices, UInt32 count, Bool *rejected)
{
 iferr_scope;
 const auto value = Value<maxon::InternedId>(node, port, false, rejected) iferr_return;
 for (UInt32 i = 0; i < count; ++i) if (value == maxon::Id(choices[i])) return i;
 return RejectMaterialInput(rejected, "Unsupported node option."_s);
}
// Image sequences (Image Texture "Animation" group). Ports and modes mirror the
// Redshift Texture file bundle: Mode off/once/loop/pingpong, Timing frame/time/range.
// The frame number lives in the file name: an explicit token (<FRAME>, $F/$F4,
// %d/%04d, ####) or else the last digit run before the extension.
struct FramePattern { Int start = -1, length = 0, width = 0; Bool token = false; };
FramePattern FindFramePattern(const String& name)
{
 FramePattern p;
 const Int count = name.GetLength();
 Int32 at = 0;
 for (const char *token : {"<FRAME>", "<frame>", "<Frame>"})
  if (name.FindFirst(String(token), &at)) { p.start = at; p.length = String(token).GetLength(); p.width = 1; p.token = true; return p; }
 if (name.FindFirst("$F"_s, &at))
 {
  Int end = at + 2, width = 1;
  if (end < count && name[end] >= '1' && name[end] <= '9') { width = name[end] - '0'; ++end; }
  p.start = at; p.length = end - at; p.width = width; p.token = true; return p;
 }
 if (name.FindFirst("%"_s, &at))
 {
  Int end = at + 1, width = 1;
  if (end + 1 < count && name[end] == '0' && name[end + 1] >= '1' && name[end + 1] <= '9') { width = name[end + 1] - '0'; end += 2; }
  if (end < count && name[end] == 'd') { p.start = at; p.length = end + 1 - at; p.width = width; p.token = true; return p; }
 }
 if (name.FindFirst("#"_s, &at))
 {
  Int end = at; while (end < count && name[end] == '#') ++end;
  p.start = at; p.length = end - at; p.width = end - at; p.token = true; return p;
 }
 Int32 dot = Int32(count);
 if (!name.FindLast("."_s, &dot)) dot = Int32(count);
 Int end = dot; while (end > 0 && !(name[end - 1] >= '0' && name[end - 1] <= '9')) --end;
 if (end == 0) return p;
 Int begin = end; while (begin > 0 && name[begin - 1] >= '0' && name[begin - 1] <= '9') --begin;
 p.start = begin; p.length = end - begin; p.width = end - begin;
 return p;
}
String FrameName(const String& name, const FramePattern& p, Int frame)
{
 String digits = String::IntToString(Int64(frame < 0 ? -frame : frame));
 while (digits.GetLength() < p.width) digits = String("0") + digits;
 if (frame < 0) digits = String("-") + digits;
 return name.Left(p.start) + digits + name.SubStr(p.start + p.length, name.GetLength() - p.start - p.length);
}
Int WrapIndex(Int value, Int count) { const Int r = value % count; return r < 0 ? r + count : r; }
// Sequence index 0..count-1 for a document frame. Start Offset shifts the first image.
Int SequenceIndex(Int mode, Int timing, Int frame, Float fps, Int rangeStart, Int rangeEnd, Int loops,
 Int count, Float rate, Int offset)
{
 Float position = Float(frame);
 if (timing == 2)
 {
  const Int span = rangeEnd >= rangeStart ? rangeEnd - rangeStart + 1 : 1;
  const Int local = maxon::ClampValue(frame, rangeStart, rangeStart + span - 1) - rangeStart;
  position = Float(local) / Float(span) * Float(maxon::Max(loops, Int(1)) * count);
 }
 else if (timing == 1) position = Float(frame) / (fps > 0 ? fps : 30.0) * rate;
 const Int index = Int(maxon::Floor(position + 1e-6)) + offset;
 if (mode == 1) return maxon::ClampValue(index, Int(0), count - 1);
 if (mode == 2 || count == 1) return WrapIndex(index, count);
 const Int period = 2 * count - 2, m = WrapIndex(index, period);
 return m < count ? m : period - m;
}
// Main thread only: first/last frame on disk for a pattern, cached for 3 s.
struct SequenceRange { String key; Int first = 0, last = -1; UInt64 tick = 0; };
maxon::BaseArray<SequenceRange> g_sequenceRanges;
maxon::Result<Bool> DetectSequenceRange(const Filename& file, const FramePattern& p, Int& first, Int& last)
{
 iferr_scope;
 const String name = file.GetFileString();
 const String prefix = name.Left(p.start), suffix = name.SubStr(p.start + p.length, name.GetLength() - p.start - p.length);
 const Filename directory = file.GetDirectory();
 const String key = directory.GetString() + String("|") + prefix + String("|") + suffix;
 const UInt64 now = UInt64(maxon::TimeValue::GetTime().GetMilliseconds());
 for (const auto& item : g_sequenceRanges)
  if (item.key == key && now - item.tick < 3000) { first = item.first; last = item.last; return item.last >= item.first; }
 Bool found = false; first = 0; last = -1;
 const maxon::Url folder = cinema::MaxonConvert(directory, MAXONCONVERTMODE::NONE);
 for (const auto& it : folder.GetBrowseIterator(maxon::GETBROWSEITERATORFLAGS::NOERRORONOPEN))
 {
  // Missing/unreadable folder: no range.
  iferr (const maxon::IoBrowseRef& ref = (it)) { break; }
  const String child(ref.GetCurrentPath().GetName());
  const Int digits = child.GetLength() - prefix.GetLength() - suffix.GetLength();
  if (digits <= 0 || digits > 9 || child.Left(prefix.GetLength()) != prefix || child.Right(suffix.GetLength()) != suffix) continue;
  const String number = child.SubStr(prefix.GetLength(), digits);
  Bool numeric = true;
  for (Int i = 0; i < digits; ++i) numeric = numeric && ((number[i] >= '0' && number[i] <= '9') || (i == 0 && number[i] == '-' && digits > 1));
  if (!numeric) continue;
  const Int value = number.ParseToInt32();
  if (!found || value < first) first = value;
  if (!found || value > last) last = value;
  found = true;
 }
 SequenceRange* slot = nullptr;
 for (auto& item : g_sequenceRanges) if (item.key == key) slot = &item;
 if (!slot)
 {
  if (g_sequenceRanges.GetCount() >= 64) { g_sequenceRanges.Erase(0) iferr_return; }
  auto& created = g_sequenceRanges.Append() iferr_return;
  slot = &created;
 }
 slot->key = key; slot->first = found ? first : 0; slot->last = found ? last : -1; slot->tick = now;
 return found;
}
struct GraphCapture
{
 struct Spec { UInt32 id = 0, type = 0; };
 struct Link { UInt32 from = 0, output = 0, target = 0, socket = 0; };
 struct Entry
 {
  maxon::GraphNode node, context;
  UInt32 id = 0, type = 0, role = 0, valueNode = 0, splitNode = 0, coverageNode = 0;
  Int image = -1;
  Bool building = true;
  UInt32 coordinateKey = 0;
 };
 struct ContextEntry { maxon::GraphNode node; UInt32 mapped = 0, procedural = 0; };
 MaterialGraphData& result;
 BaseDocument *document = nullptr;
 Bool viewport = false; // Snapshot URLs; no IPR resource jobs or OIIO row conversion.
 // Node Editor / Attribute Manager 2D square (viewport is also set). Spatial nodes may draw
 // a UV-space illustration here that the 3D viewport texture exchange cannot carry.
 Bool nodePreview = false;
 // Set by VisitTriplanar for TriplanarCore's viewport stand-in: the input shown on the
 // 3D viewport UV, and whether the node preview draws X | Y | Z side by side.
 UInt32 triplanarPreviewAxis = 0; Bool triplanarPreviewBands = false;
 Filename documentDirectory; // Viewport off the main thread: cached active document folder for relative images.
 Int documentFrame = 0; Float documentFps = 30; // Without a document: cached active document frame for image sequences.
 maxon::BaseArray<MaterialImagePath> *paths = nullptr;
 maxon::GraphNode global;
 maxon::BaseArray<Spec> nodes;
 maxon::BaseArray<Link> links;
 maxon::BaseArray<Entry> entries;
 maxon::BaseArray<ContextEntry> contexts;
 UInt32 coordinateOverride = 0;
 maxon::BaseArray<maxon::GraphNode> triplanarStack;
 // Triplanar projections with identical settings share one coordinate/weight graph
 // (about 50 Cycles nodes); each triplanar then adds only its axis images and two mixes.
 struct TriplanarFrame
 {
  Float blend=0,curve=0,unit=0;Vector scale,offset,rotation;UInt32 space=0;
  UInt32 positionMap=0,normalMap=0,uv[3]{};Spec factors[2];
 };
 maxon::BaseArray<TriplanarFrame> triplanarFrames;
 struct OverrideFlip { UInt32 source=0,flip=0; };
 maxon::BaseArray<OverrideFlip> overrideFlips;
 // Anti-Tiling nodes with identical settings on the same base coordinates share one
 // cell graph; each node then adds only its image samples and one mix.
 struct AntiTileFrame
 {
  UInt32 base=0;Float cells=1,blend=0,rotation=0,offset=0,scale=0;maxon::Int seed=0;
  UInt32 uv[2]{};Spec factor;
 };
 maxon::BaseArray<AntiTileFrame> antiTileFrames;
 explicit GraphCapture(MaterialGraphData& value) : result(value) {}
 static UInt32 NodeType(const maxon::Id& asset)
 {
  if (IsCinecyclesSurface(asset)) return delta::material::Principled;
  if (asset == maxon::Id("org.cinecycles.node.image")) return delta::material::ImageTexture;
  if (asset == maxon::Id("org.cinecycles.node.normal_map")) return delta::material::NormalMap;
  if (asset == maxon::Id("org.cinecycles.node.bump")) return delta::material::Bump;
  if (asset == maxon::Id("org.cinecycles.node.color_adjust")) return delta::material::ColorAdjust;
  if (asset == maxon::Id("org.cinecycles.node.mix_color")) return delta::material::MixColor;
  if (asset == maxon::Id("org.cinecycles.node.mask_multiply")) return delta::material::MaskMultiply;
  if (asset == maxon::Id("org.cinecycles.node.mix_shader")) return delta::material::MixClosure;
  if (asset == maxon::Id("org.cinecycles.node.transparent")) return delta::material::Transparent;
  if (asset == maxon::Id("org.cinecycles.node.particle_color")) return delta::material::ParticleColor;
  if (asset == maxon::Id("org.cinecycles.node.particle_alpha")) return delta::material::ParticleAlpha;
  if(asset==maxon::Id("org.cinecycles.node.translucent"))return delta::material::Translucent;
  if(asset==maxon::Id("org.cinecycles.node.glass"))return delta::material::Glass;
  if(asset==maxon::Id("org.cinecycles.node.metallic"))return delta::material::Metallic;
  if(asset==maxon::Id("org.cinecycles.node.toon"))return delta::material::Toon;
  if(asset==maxon::Id("org.cinecycles.node.noise"))return delta::material::NoiseTexture;
  if(asset==maxon::Id("org.cinecycles.node.voronoi"))return delta::material::VoronoiTexture;
  if(asset==maxon::Id("org.cinecycles.node.checker"))return delta::material::CheckerTexture;
  if(asset==maxon::Id("org.cinecycles.node.wave"))return delta::material::WaveTexture;
  if(asset==maxon::Id("org.cinecycles.node.magic"))return delta::material::MagicTexture;
  if(asset==maxon::Id("org.cinecycles.node.brick"))return delta::material::BrickTexture;
  if(asset==maxon::Id("org.cinecycles.node.white_noise"))return delta::material::WhiteNoiseTexture;
  if(asset==maxon::Id("org.cinecycles.node.gabor"))return delta::material::GaborTexture;
  if(asset==maxon::Id("org.cinecycles.node.displacement"))return delta::material::Displacement;
  if(asset==maxon::Id("org.cinecycles.node.vector_displacement"))return delta::material::VectorDisplacement;
  if(asset==maxon::Id("org.cinecycles.node.color_ramp"))return delta::material::ColorRamp;
  // Ramp (Gradient + Color Ramp in one node, like Redshift Ramp) is captured by VisitRamp
  // as a small Cycles chain; for preview/texture classification it behaves as a ramp.
  if(asset==maxon::Id("org.cinecycles.node.ramp") || asset==maxon::Id("org.cinecycles.node.triplanar") ||
     asset==maxon::Id("org.cinecycles.node.antitile"))return delta::material::ColorRamp;
  // Pattern Grid / Polar Coordinates are macros too (VisitPattern/VisitPolar): texture / vector previews.
  if(asset==maxon::Id("org.cinecycles.node.pattern"))return delta::material::ColorRamp;
  if(asset==maxon::Id("org.cinecycles.node.polar"))return delta::material::VectorMath;
  if(asset==maxon::Id("org.cinecycles.node.gradient"))return delta::material::GradientTexture;
  if(asset==maxon::Id("org.cinecycles.node.math"))return delta::material::ScalarMath;
  if(asset==maxon::Id("org.cinecycles.node.vector_math"))return delta::material::VectorMath;
  if(asset==maxon::Id("org.cinecycles.node.fresnel"))return delta::material::Fresnel;
  if(asset==maxon::Id("org.cinecycles.node.layer_weight"))return delta::material::LayerWeight;
  if(asset==maxon::Id("org.cinecycles.node.wireframe"))return delta::material::Wireframe;
  if(asset==maxon::Id("org.cinecycles.node.light_path"))return delta::material::LightPath;
  if(asset==maxon::Id("org.cinecycles.node.geometry"))return delta::material::GeometryInfo;
  if(asset==maxon::Id("org.cinecycles.node.object_info"))return delta::material::ObjectInfo;
  if(asset==maxon::Id("org.cinecycles.node.principled_volume"))return delta::material::PrincipledVolume;
  if(asset==maxon::Id("org.cinecycles.node.volume_scatter"))return delta::material::VolumeScatter;
  if(asset==maxon::Id("org.cinecycles.node.volume_absorption"))return delta::material::VolumeAbsorption;
  if(asset==maxon::Id("org.cinecycles.node.principled_hair"))return delta::material::PrincipledHair;
  if(asset==maxon::Id("org.cinecycles.node.hair_info"))return delta::material::HairInfo;
  if(asset==maxon::Id("org.cinecycles.node.strand_color"))return delta::material::StrandColor;
  if(asset==maxon::Id("org.cinecycles.node.hair_bsdf"))return delta::material::HairBsdf;
  if(asset==maxon::Id("org.cinecycles.node.volume_attribute"))return delta::material::VolumeAttribute;
  // MaterialNodes=13 batch and UI nodes for existing wire types (native Cycles nodes).
  struct Asset { const char *id; UInt32 type; };
  static const Asset assets[]={
   {"org.cinecycles.node.texture_coordinate",delta::material::TextureCoordinate},{"org.cinecycles.node.separate_xyz",delta::material::SeparateXYZ},
   {"org.cinecycles.node.combine_xyz",delta::material::CombineXYZ},{"org.cinecycles.node.vector_transform",delta::material::VectorTransform},
   {"org.cinecycles.node.mapping",delta::material::MappingTyped},{"org.cinecycles.node.uv_map",delta::material::UvMap},
   {"org.cinecycles.node.emission",delta::material::Emission},{"org.cinecycles.node.add_shader",delta::material::AddClosure},
   {"org.cinecycles.node.hue_saturation",delta::material::HueSaturation},{"org.cinecycles.node.bright_contrast",delta::material::BrightContrast},
   {"org.cinecycles.node.gamma",delta::material::GammaNode},{"org.cinecycles.node.invert",delta::material::InvertNode},
   {"org.cinecycles.node.map_range",delta::material::MapRange},{"org.cinecycles.node.clamp",delta::material::ClampNode},
   {"org.cinecycles.node.separate_color",delta::material::SeparateColor},{"org.cinecycles.node.combine_color",delta::material::CombineColor},
   {"org.cinecycles.node.ambient_occlusion",delta::material::AmbientOcclusion},{"org.cinecycles.node.bevel",delta::material::Bevel},
   {"org.cinecycles.node.diffuse_bsdf",delta::material::DiffuseBsdf},{"org.cinecycles.node.glossy_bsdf",delta::material::GlossyBsdf},
   {"org.cinecycles.node.holdout",delta::material::Holdout},
   {"org.cinecycles.node.attribute",delta::material::VertexAttribute},{"org.cinecycles.node.color_attribute",delta::material::ColorAttribute}};
  for(const auto& entry:assets)if(asset==maxon::Id(entry.id))return entry.type;
  return 0;
 }
 maxon::Result<UInt32> AddNode(UInt32 type)
 {
  iferr_scope;
  if (nodes.GetCount() >= delta::material::kMaxNodes)
   return RejectMaterialInput(&result.inputRejected, "Material exceeds 255 translated nodes."_s);
  const UInt32 id = UInt32(nodes.GetCount()) + 1;
  nodes.Append(Spec{ id, type }) iferr_return; return id;
 }
 maxon::Result<void> LinkTo(UInt32 from, UInt32 output, UInt32 target, UInt32 socket)
 {
  iferr_scope;
  if (links.GetCount() >= delta::material::kMaxLinks)
   return RejectMaterialInput(&result.inputRejected, "Material exceeds 1024 translated links."_s);
  const UInt32 a = delta::material::OutputType(nodes[from - 1].type, output);
  const UInt32 b = delta::material::InputType(nodes[target - 1].type, socket);
  const Bool numeric = (a == delta::material::Scalar || a == delta::material::Color3) &&
   (b == delta::material::Scalar || b == delta::material::Color3);
  if (!a || !b || (a != b && !numeric))
   return RejectMaterialInput(&result.inputRejected, "Incompatible input: connect Normal Map/Bump to Normal, images to color or value inputs."_s);
  links.Append(Link{ from, output, target, socket }) iferr_return; return maxon::OK;
 }
 maxon::Result<void> Parameter(UInt32 node, UInt32 socket, UInt32 type, const UChar *p, Int size)
 {
  iferr_scope;
  Int index = 0;
  while (index < result.parameters.GetCount() &&
   (result.parameters[index].node != node || result.parameters[index].socket != socket)) ++index;
  if (index == result.parameters.GetCount()) { result.parameters.Append() iferr_return; }
  auto& value = result.parameters[index]; value.node = node; value.socket = socket; value.type = type;
  value.bytes.Resize(size) iferr_return; CopyMem(p, value.bytes.GetFirst(), size); return maxon::OK;
 }
 maxon::Result<void> Scalar(UInt32 id, UInt32 socket, Float v)
 { UChar p[4]; delta::WF(p, Float32(v)); return Parameter(id, socket, delta::material::Scalar, p, 4); }
 maxon::Result<void> Word(UInt32 id, UInt32 socket, UInt32 v)
 { UChar p[4]; delta::W32(p, v); return Parameter(id, socket, delta::material::Word, p, 4); }
 maxon::Result<void> VectorValue(UInt32 id, UInt32 socket, const Vector& v, UInt32 type = delta::material::Vector3)
 { UChar p[12]; delta::WF(p, Float32(v.x)); delta::WF(p + 4, Float32(v.y)); delta::WF(p + 8, Float32(v.z)); return Parameter(id, socket, type, p, 12); }
 maxon::Result<void> Text(UInt32 id, UInt32 socket, const String& value)
 {
  iferr_scope;
  const Int size = value.GetCStringLen(STRINGENCODING::UTF8) + 1;
  if (size < 1 || size > 32768) return RejectMaterialInput(&result.inputRejected, "Material attribute name too long."_s);
  maxon::BaseArray<UChar> p; p.Resize(size) iferr_return;
  value.GetCString(reinterpret_cast<Char *>(p.GetFirst()), size, STRINGENCODING::UTF8);
  return Parameter(id, socket, delta::material::Utf8, p.GetFirst(), size);
 }
 maxon::Result<maxon::Id> Asset(const maxon::GraphNode& node)
 {
  iferr_scope;
  const auto value = node.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;
  return value.Get<0>();
 }
 maxon::Result<maxon::GraphNode> EffectiveContext(const maxon::GraphNode& node, const maxon::GraphNode& fallback)
 {
  iferr_scope;
  const auto input = node.GetInputs().FindChild(maxon::Id("context")) iferr_return;
  const auto source = ImageSource(input, &result.inputRejected) iferr_return;
  if (!source.IsValid()) return fallback;
  const auto owner = source.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
  const auto asset = Asset(owner) iferr_return;
  if (asset != maxon::Id("org.cinecycles.node.uv_context") || source.GetId() != maxon::Id("context"))
   return RejectMaterialInput(&result.inputRejected, "Context requires a Cyclex UV Context output."_s);
  return owner;
 }
 maxon::Result<maxon::GraphNode> NormalContext(const maxon::GraphNode& wire, const maxon::GraphNode& fallback, UInt32 depth=0, Bool *found=nullptr)
 {
  iferr_scope;
  if (!wire.IsValid()) return fallback;
  if (depth>=delta::material::kMaxNodes) return RejectMaterialInput(&result.inputRejected,"Normal source is cyclic or exceeds graph limit."_s);
  const auto node=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
  const auto asset=Asset(node) iferr_return;
  if (asset==maxon::Id("org.cinecycles.node.image"))
  { if (found) *found=true; return EffectiveContext(node,fallback); }
  if (asset==maxon::Id("org.cinecycles.node.color_adjust"))
  {
   const auto input=node.GetInputs().FindChild(maxon::Id("input")) iferr_return;
   const auto source=ImageSource(input,&result.inputRejected) iferr_return;
   return NormalContext(source,fallback,depth+1,found);
  }
  if (asset==maxon::Id("org.cinecycles.node.mix_color"))
  {
   maxon::GraphNode selected=fallback; Bool selectedImage=false;
   for (const char *port : { "base", "layer" })
   {
    const auto input=node.GetInputs().FindChild(maxon::Id(port)) iferr_return;
    const auto source=ImageSource(input,&result.inputRejected) iferr_return;
    Bool hasImage=false;
    const auto context=NormalContext(source,fallback,depth+1,&hasImage) iferr_return;
    if (!hasImage) continue; // A constant normal color does not choose a UV map.
    if (selectedImage)
    {
     const auto a=ContextName(selected) iferr_return;
     const auto b=ContextName(context) iferr_return;
     if (a!=b) return RejectMaterialInput(&result.inputRejected,"Mixed normal colors use different UV maps. Set Normal Map UV Map explicitly."_s);
    }
    selected=context; selectedImage=true;
   }
   if (found) *found=selectedImage;
   return selected;
  }
  return fallback;
 }
 maxon::Result<String> ContextName(const maxon::GraphNode& context)
 {
  iferr_scope;
  if (!context.IsValid()) return String();
  const char *modes[] = { "passthrough", "uv_map" };
  const UInt32 mode = ImageOption(context, "source", modes, 2, &result.inputRejected) iferr_return;
  if (!mode) return String();
  const auto value = Value<maxon::String>(context, "uv_map", false, &result.inputRejected) iferr_return;
  if (value.IsEmpty()) return RejectMaterialInput(&result.inputRejected, "UV Map source requires a UVW tag name."_s);
  return String(value);
 }
 // procedural: the C4D-domain mapping (tag UV + UV Context) without the image-only
 // OIIO row flip, for Noise/Voronoi/Gradient vectors.
 maxon::Result<UInt32> Coordinates(const maxon::GraphNode& context, Bool procedural = false)
 {
  iferr_scope;
  if(coordinateOverride)
  {
   if(procedural || viewport)return coordinateOverride;
   // One image V flip per override UV (Triplanar axis), shared by every image on it.
   for(const auto& old:overrideFlips)if(old.source==coordinateOverride)return old.flip;
   const UInt32 flip=AddNode(delta::material::Mapping) iferr_return;
   VectorValue(flip,1,Vector(0,1,0)) iferr_return;VectorValue(flip,2,Vector(0)) iferr_return;VectorValue(flip,3,Vector(1,-1,1)) iferr_return;
   LinkTo(coordinateOverride,0,flip,4) iferr_return;
   overrideFlips.Append(OverrideFlip{coordinateOverride,flip}) iferr_return;return flip;
  }
  for (const auto& old : contexts) if (old.node == context) return procedural ? old.procedural : old.mapped;
  const String name = ContextName(context) iferr_return;
  const UInt32 uv = AddNode(delta::material::UvMap) iferr_return;
  const UInt32 mapping = AddNode(delta::material::Mapping) iferr_return;
  Text(uv, 1, name) iferr_return;
  Vector scale(1), offset(0), rotation(0), tiling(1);
  if (context.IsValid())
  {
   scale = Value<Vector>(context, "scale", false, &result.inputRejected) iferr_return;
   offset = Value<Vector>(context, "offset", false, &result.inputRejected) iferr_return;
   rotation = Value<Vector>(context, "rotation", false, &result.inputRejected) iferr_return;
   tiling = Value<Vector>(context, "tiling", false, &result.inputRejected) iferr_return;
   // Lock XYZ: one uniform scale/tiling value drives all three axes (vectors hidden in UI).
   const Bool uniform = OptionalValue<Bool>(context, "uniform", true, false, &result.inputRejected) iferr_return;
   if (uniform)
   {
    const Float s = OptionalValue<Float>(context, "uniform_scale", 1.0, false, &result.inputRejected) iferr_return;
    const Float t = OptionalValue<Float>(context, "uniform_tiling", 1.0, false, &result.inputRejected) iferr_return;
    scale = Vector(s); tiling = Vector(t);
   }
  }
  VectorValue(mapping, 1, offset) iferr_return;
  VectorValue(mapping, 2, rotation * (3.141592653589793 / 180.0)) iferr_return;
  VectorValue(mapping, 3, Vector(scale.x * tiling.x, scale.y * tiling.y, scale.z * tiling.z)) iferr_return;
  LinkTo(uv, 0, mapping, 4) iferr_return;
  if (viewport) { contexts.Append(ContextEntry{ context, mapping, mapping }) iferr_return; return mapping; }
  // Preserve C4D UVs and tangent frames. The pinned Cycles OIIO loader flips
  // pixel rows; convert the fully mapped C4D image coordinates exactly once.
  // Tag coverage/axes and UV Context stay in the original C4D domain.
  const UInt32 imageCoordinates = AddNode(delta::material::Mapping) iferr_return;
  VectorValue(imageCoordinates, 1, Vector(0, 1, 0)) iferr_return;
  VectorValue(imageCoordinates, 2, Vector(0)) iferr_return;
  VectorValue(imageCoordinates, 3, Vector(1, -1, 1)) iferr_return;
  LinkTo(mapping, 0, imageCoordinates, 4) iferr_return;
  contexts.Append(ContextEntry{ context, imageCoordinates, mapping }) iferr_return; return procedural ? mapping : imageCoordinates;
 }
 maxon::Result<Bool> ImagePath(const maxon::GraphNode& node,const maxon::Url& url,String& filename)
 {
  iferr_scope;
  Bool rejected=false,ready=false;
  iferr(ready=ResolveImagePath(url,document,paths,filename,&rejected))
  {
   if(!rejected || !err.IsInstanceOf<maxon::IllegalArgumentError>() ||
      err.IsInstanceOf<maxon::NullptrError>() || err.IsInstanceOf<maxon::OutOfMemoryError>())return err;
   auto& issue=result.imageIssues.Append() iferr_return;
   issue.source=String(url.GetUrl());issue.path=String(node.GetPath().ToString());issue.detail=String(err.ToString());
   filename=String();return true; // Omit this sampler; each consumer keeps its own stored input.
  }
  return ready;
 }
 // Addressed image warning; only this input keeps its constant, other materials render.
 maxon::Result<Spec> ImageIssue(const maxon::GraphNode& node, const String& source, const String& detail)
 {
  iferr_scope;
  auto& issue = result.imageIssues.Append() iferr_return;
  issue.source = source; issue.path = String(node.GetPath().ToString()); issue.detail = detail;
  if (viewport)
  {
   FeedbackContext context;
   context.path = issue.path;
   if (GeIsMainThreadAndNoDrawThread() && document) context.document = document->GetDocumentName().GetString();
   // Owned strings only; viewport evaluation can run outside the main thread.
   // Viewport-only status is historical, not an unmanaged active warning.
   // The owned IPR reader publishes/reconciles the actionable Warning.
   FeedbackDeferred(FeedbackLevel::Info,"viewport.image.unsupported"_s,detail + String(" | ") + source,context);
  }
  return Spec{};
 }
 // Animation group: rewrite url to this document frame's file. False drops the
 // sampler with an addressed warning. Without a document (viewport jobs) the
 // cached active document frame/fps fields are used.
 maxon::Result<Bool> SequenceUrl(const maxon::GraphNode& node, maxon::Url& url, Bool& sequence)
 {
  iferr_scope;
  sequence = false;
  const char *modes[]={"off","once","loop","pingpong"}, *timings[]={"frame","time","range"};
  const UInt32 mode = ImageOption(node,"animation",modes,4,&result.inputRejected) iferr_return;
  const String name(url.GetName());
  const FramePattern pattern = FindFramePattern(name);
  Int first = Value<maxon::Int>(node,"sequence_start",true,&result.inputRejected) iferr_return;
  Int last = Value<maxon::Int>(node,"sequence_end",true,&result.inputRejected) iferr_return;
  if (mode == 0)
  {
   // Off: a plain file stays as authored; a frame token shows Start Frame.
   if (pattern.token) { url.SetName(FrameName(name,pattern,first)) iferr_return; }
   return true;
  }
  const String source(url.GetUrl());
  if (pattern.start < 0)
  { ImageIssue(node,source,"[X] Image sequence: the file name has no frame number or frame token."_s) iferr_return; return false; }
  if (url.GetScheme() != maxon::URLSCHEME_FILESYSTEM && url.GetScheme() != maxon::URLSCHEME_RELATIVE)
  { ImageIssue(node,source,"[X] Image sequences need files on disk; Asset Browser sequences are not supported."_s) iferr_return; return false; }
  if (first == last && document && GeIsMainThreadAndNoDrawThread())
  {
   // Start Frame = End Frame: detect the range on disk (Redshift "Detect Frames").
   String local;
   const Bool ready = ImagePath(node,url,local) iferr_return;
   if (!ready || local.IsEmpty()) return ready;
   const Filename file(local);
   const FramePattern localPattern = FindFramePattern(file.GetFileString());
   Int detectedFirst = 0, detectedLast = -1;
   Bool found = false;
   if (localPattern.start >= 0) { found = DetectSequenceRange(file,localPattern,detectedFirst,detectedLast) iferr_return; }
   if (!found)
   { ImageIssue(node,local,"[X] Image sequence: no numbered frames found next to this file. Set Start Frame and End Frame."_s) iferr_return; return false; }
   first = detectedFirst; last = detectedLast;
  }
  const UInt32 timing = ImageOption(node,"timing",timings,3,&result.inputRejected) iferr_return;
  const Int rangeStart = Value<maxon::Int>(node,"range_start",true,&result.inputRejected) iferr_return;
  const Int rangeEnd = Value<maxon::Int>(node,"range_end",true,&result.inputRejected) iferr_return;
  const Int loops = Value<maxon::Int>(node,"loops",true,&result.inputRejected) iferr_return;
  const Float rate = Value<Float>(node,"frame_rate",true,&result.inputRejected) iferr_return;
  const Int offset = Value<maxon::Int>(node,"start_offset",true,&result.inputRejected) iferr_return;
  const Float fps = document ? Float(document->GetFps()) : documentFps;
  const Int frame = document ? Int(document->GetTime().GetFrame(document->GetFps())) : documentFrame;
  const Int count = (last >= first ? last - first : first - last) + 1; // End < Start plays backwards.
  const Int index = SequenceIndex(mode,timing,frame,fps,rangeStart,rangeEnd,loops,count,rate,offset);
  url.SetName(FrameName(name,pattern,last >= first ? first + index : first - index)) iferr_return;
  sequence = true;
  result.timeDependent = true;
  return true;
 }
 maxon::Result<void> Input(const maxon::GraphNode& node, const char *port, UInt32 id, UInt32 socket,
  UInt32 expected, UInt32 role, const maxon::GraphNode& context, Float multiplier = 1)
 {
  iferr_scope;
  if (result.pendingImages) return maxon::OK;
  const auto input = node.GetInputs().FindChild(maxon::Id(port)) iferr_return;
  const auto source = ImageSource(input, &result.inputRejected) iferr_return;
  if (!source.IsValid()) return maxon::OK;
  const auto upstream = source.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
  const auto asset = Asset(upstream) iferr_return;
  if (NodeType(asset))
  {
   const auto from = Visit(source, context, role) iferr_return;
   if (from.id) { LinkTo(from.id, from.type, id, socket) iferr_return; }
   return maxon::OK;
  }
  if (expected == delta::material::Scalar)
  { const Float v = Value<Float>(node, port, false, &result.inputRejected) iferr_return; return Scalar(id, socket, v * multiplier); }
  if (expected == delta::material::Color3)
  { const auto v = Value<maxon::Color>(node, port, false, &result.inputRejected) iferr_return; return VectorValue(id, socket, Vector(v.r,v.g,v.b), expected); }
  // Vector/normal inputs reach here only with a foreign node connected (an unlinked
  // input returned above). Its constant is not a valid normal/vector source: Principled
  // normal would be overwritten by the shading-normal default and Bump base_normal is
  // not a parameter. Keep the explicit diagnostic instead of a silent flat normal.
  return RejectMaterialInput(&result.inputRejected, "Unsupported input: use compatible Cyclex color, mask, normal or shader nodes."_s);
 }
 // Capture surface defaults separately so all B/C branches keep working-space
 // conversion in the scene adapter, rather than assuming the root is node 1.
 maxon::Result<void> Surface(const maxon::GraphNode& node, UInt32 id, const maxon::GraphNode& context)
 {
  iferr_scope;
  auto values=ReadNode(node,true,&result.inputRejected) iferr_return;
  for (UInt32 socket=1;socket<=9;++socket)
  {
   if (result.pendingImages) return maxon::OK;
   const char *port=kPrincipledInputs[socket-1];
   const auto input=node.GetInputs().FindChild(maxon::Id(port)) iferr_return;
   const auto source=ImageSource(input,&result.inputRejected) iferr_return;
   if (!source.IsValid()) continue;
   const auto upstream=source.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
   const auto upstreamAsset=Asset(upstream) iferr_return;
   const auto type=NodeType(upstreamAsset);
   if (type)
   { Input(node,port,id,socket,delta::material::ParameterType(delta::material::Principled,socket),socket<=2?1:2,context) iferr_return; }
   else { if (socket<=2)
   { const auto color=Value<maxon::Color>(node,port,false,&result.inputRejected) iferr_return; (socket==1?values.color:values.emission)=Vector(color.r,color.g,color.b); }
   else
   {
    const Float v=Value<Float>(node,port,false,&result.inputRejected) iferr_return;
    Float *parameters[]={&values.roughness,&values.metallic,&values.ior,&values.specular,&values.transmission,&values.alpha,&values.emissionStrength};
    *parameters[socket-3]=v;
   } }
  }
  if (result.pendingImages) return maxon::OK;
  Input(node,"normal",id,10,delta::material::Vector3,2,context) iferr_return;
  VectorValue(id,10,Vector(0)) iferr_return;
  const Float extra[]={values.coat,0,values.coatRoughness,values.coatIor,values.sheen,0,values.sheenRoughness};
  for(UInt32 socket=11;socket<=17;++socket)
  {
   const Bool color=socket==12||socket==16;
   if(color) { VectorValue(id,socket,socket==12?values.coatColor:values.sheenColor,delta::material::Color3) iferr_return; }
   else { Scalar(id,socket,extra[socket-11]) iferr_return; }
   const auto port=node.GetInputs().FindChild(maxon::Id(kPrincipledInputs[socket-1])) iferr_return;
   if(port.IsValid()) { Input(node,kPrincipledInputs[socket-1],id,socket,delta::material::ParameterType(delta::material::Principled,socket),color?1:2,context) iferr_return; }
  }
  if (result.pendingImages) return maxon::OK;
  if (result.surfaces.GetCount()==0) result.uniform=values;
  result.surfaces.Append(MaterialSurface{id,values}) iferr_return;
  return maxon::OK;
 }
 #include "material_nodes_ext_capture.inc"
 #include "material_triplanar_capture.inc"
 #include "material_antitile_capture.inc"
 #include "material_pattern_capture.inc"
 // Returned type carries the output index, not NodeType.
 maxon::Result<Spec> Visit(const maxon::GraphNode& output, const maxon::GraphNode& inherited, UInt32 role)
 {
  iferr_scope;
  const auto node=output.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
  return VisitNode(node,static_cast<const maxon::Id&>(output.GetId()),inherited,role);
 }
 maxon::Result<Spec> VisitNode(const maxon::GraphNode& node, const maxon::Id& outputId,
  const maxon::GraphNode& inherited, UInt32 role)
 {
  iferr_scope;
  if (result.pendingImages) return Spec{};
  const auto asset = Asset(node) iferr_return;
  if (asset == maxon::Id("org.cinecycles.node.triplanar")) return VisitTriplanar(node,outputId,inherited,role);
  if (asset == maxon::Id("org.cinecycles.node.antitile")) return VisitAntiTile(node,outputId,inherited,role);
  if (asset == maxon::Id("org.cinecycles.node.pattern")) return VisitPattern(node,outputId,inherited,role);
  if (asset == maxon::Id("org.cinecycles.node.polar")) return VisitPolar(node,outputId,inherited,role);
  if (asset == maxon::Id("org.cinecycles.node.ramp")) return VisitRamp(node, outputId, inherited, role);
  UInt32 type = NodeType(asset);
  if (!type) return RejectMaterialInput(&result.inputRejected, "Unsupported varying graph node."_s);
  if (type == delta::material::ImageTexture)
  {
   const auto url = Value<maxon::Url>(node,"filename",false,&result.inputRejected) iferr_return;
   const String source(url.GetUrl());
   for (const char *marker : {"<UDIM>","<udim>","<UVTILE>","<uvtile>","$UDIM","%(UDIM)d","%3CUDIM%3E"})
   {
    Int32 found = 0;
    if (source.FindFirst(String(marker),&found))
     return ImageIssue(node,source,"[X] UDIM / tiled image sequences are not implemented."_s);
   }
  }
  maxon::GraphNode context = inherited;
  if (type == delta::material::ImageTexture || delta::material::IsPrincipled(type) || delta::material::IsProceduralTexture(type))
   { context = EffectiveContext(node, inherited) iferr_return; }
  const UInt32 usage = type == delta::material::ImageTexture && outputId == maxon::Id("alpha") ? 0u : role;
  Int index = 0;
  while (index < entries.GetCount() && (entries[index].node != node || entries[index].context != context || entries[index].coordinateKey != coordinateOverride)) ++index;
  UInt32 id = 0;
  if (index < entries.GetCount())
  {
   if (entries[index].building) return RejectMaterialInput(&result.inputRejected, "Cycle in material graph."_s);
   entries[index].role |= usage; id = entries[index].id;
  }
  else
  {
   // Extended-port probe once per new entry, not on every cached revisit
   // (multi-link graphs, viewport inspect passes).
   if(type==delta::material::Principled) {const Bool extended=ExtendedSurface(node) iferr_return;if(extended)type=delta::material::PrincipledExtended;}
   id = AddNode(type) iferr_return;
   entries.Append(Entry{node,context,id,type,usage,0,0,0,-1,true}) iferr_return;
   entries[index].coordinateKey=coordinateOverride;
   if (type == delta::material::ParticleColor || type == delta::material::ParticleAlpha)
   {
    Text(id,1,type == delta::material::ParticleColor ? "cinecycles_particle_color"_s : "cinecycles_particle_alpha"_s) iferr_return;
    if (viewport)
    {
     FeedbackContext address; address.path=String(node.GetPath().ToString());
     if (GeIsMainThreadAndNoDrawThread() && document) address.document=document->GetDocumentName().GetString();
     FeedbackDeferred(FeedbackLevel::Info,"viewport.particle.approximation"_s,
      "Particle Color/Alpha use white/opaque in the uniform viewport material; per-particle attributes are evaluated by Cycles."_s,address);
    }
   }
   else if (delta::material::IsPrincipled(type))
   { Surface(node,id,context) iferr_return;if(type==delta::material::PrincipledExtended){ExtraParameters(node,id,type,context) iferr_return;} }
   else if(delta::material::IsNewNode(type)) {ExtraParameters(node,id,type,context) iferr_return;}
   else if(type==delta::material::Emission)
   {
    const auto color=Value<maxon::Color>(node,"color",true,&result.inputRejected) iferr_return;
    const Float strength=Value<Float>(node,"strength",true,&result.inputRejected) iferr_return;
    VectorValue(id,1,Vector(color.r,color.g,color.b),delta::material::Color3) iferr_return;Scalar(id,2,strength) iferr_return;
    Input(node,"color",id,1,delta::material::Color3,1,context) iferr_return;
    Input(node,"strength",id,2,delta::material::Scalar,2,context) iferr_return;
   }
   else if(type==delta::material::AddClosure)
   {
    for(UInt32 socket=1;socket<=2;++socket)
    {
     const auto input=node.GetInputs().FindChild(maxon::Id(socket==1?"shader1":"shader2")) iferr_return;
     const auto wire=ImageSource(input,&result.inputRejected) iferr_return;
     if(!wire.IsValid())return RejectMaterialInput(&result.inputRejected,"Add Shader needs both Shader inputs."_s);
     const auto from=Visit(wire,context,1) iferr_return;
     if(result.pendingImages)return Spec{};
     if(from.id){LinkTo(from.id,from.type,id,socket) iferr_return;}
    }
   }
   else if(type==delta::material::UvMap)
   {
    // UVW tag name; empty = the first UV map (the worker resolves names per object).
    const auto name=OptionalValue<maxon::String>(node,"uv_map",maxon::String(),false,&result.inputRejected) iferr_return;
    Text(id,1,String(name)) iferr_return;
   }
   else { if (type == delta::material::MixColor || type == delta::material::MaskMultiply ||
    type == delta::material::MixClosure || type == delta::material::Transparent)
   {
    const char *ports[]={"factor","base","layer"};
    if (type==delta::material::MaskMultiply) { ports[0]="mask"; ports[1]="strength"; }
    if (type==delta::material::Transparent) ports[0]="color";
    for (UInt32 socket=1;socket<=delta::material::ParameterCount(type);++socket)
    {
     const UInt32 expected=delta::material::ParameterType(type,socket);
     if (expected==delta::material::Scalar)
     { const Float v=Value<Float>(node,ports[socket-1],true,&result.inputRejected) iferr_return; Scalar(id,socket,v) iferr_return; }
     else
     { const auto v=Value<maxon::Color>(node,ports[socket-1],true,&result.inputRejected) iferr_return; VectorValue(id,socket,Vector(v.r,v.g,v.b),expected) iferr_return; }
     Input(node,ports[socket-1],id,socket,expected,socket==1 || type==delta::material::MaskMultiply?2:role,context) iferr_return;
     if (result.pendingImages) return Spec{};
    }
    if (type==delta::material::MixClosure)
    {
     for (UInt32 socket=2;socket<=3;++socket)
     {
      const auto input=node.GetInputs().FindChild(maxon::Id(socket==2?"base":"layer")) iferr_return;
      const auto wire=ImageSource(input,&result.inputRejected) iferr_return;
      if (!wire.IsValid()) return RejectMaterialInput(&result.inputRejected,"Mix Shader needs both Base and Layer; use Transparent Shader for a transparent branch."_s);
      const auto from=Visit(wire,context,1) iferr_return;
      if (result.pendingImages) return Spec{};
      if (from.id) { LinkTo(from.id,from.type,id,socket) iferr_return; }
     }
    }
   }
   else { if (type == delta::material::ImageTexture)
   {
    String filename;
    auto url = Value<maxon::Url>(node,"filename",false,&result.inputRejected) iferr_return;
    Bool ready = true, sequence = false;
    const Bool playable = SequenceUrl(node,url,sequence) iferr_return;
    if (!playable) { nodes.Erase(nodes.GetCount()-1) iferr_return; entries.Erase(entries.GetCount()-1) iferr_return; return Spec{}; }
    if (viewport)
    {
     if (url.GetScheme() == maxon::URLSCHEME_RELATIVE)
     {
      // Relative authoring paths need a document directory. Do not resolve
      // them by touching a scene from a draw/texture-provider thread.
      String local;
      if (document) { ready = ResolveImagePath(url,document,nullptr,local,&result.inputRejected) iferr_return; }
      else if (documentDirectory.IsPopulated())
      {
       // Node-editor previews run on jobs: use the folder cached on the main thread.
       const Filename source = cinema::MaxonConvert(url);
       Filename resolved;
       if (GenerateTexturePath(documentDirectory, source, Filename(), &resolved)) local = resolved.GetString();
       else local = (documentDirectory + source).GetString();
      }
      else return RejectMaterialInput(&result.inputRejected, "Viewport relative image requires a resolved document path."_s);
      if (local.IsPopulated()) filename = String(cinema::MaxonConvert(Filename(local),MAXONCONVERTMODE::NONE).GetUrl());
     }
     else if (url.IsPopulated()) filename = String(url.GetUrl());
    }
    else { ready = ImagePath(node,url,filename) iferr_return; }
    if (!ready) { result.pendingImages = true; return Spec{}; }
    if (sequence && !viewport && filename.IsPopulated() && !GeFExist(Filename(filename)))
    {
     // A gap in the sequence: say which frame, keep this input's constant.
     nodes.Erase(nodes.GetCount()-1) iferr_return; entries.Erase(entries.GetCount()-1) iferr_return;
     return ImageIssue(node,filename,"[X] Image sequence frame is missing on disk."_s);
    }
    if (filename.IsEmpty()) { nodes.Erase(nodes.GetCount()-1) iferr_return; entries.Erase(entries.GetCount()-1) iferr_return; return Spec{}; } // Empty image leaves the input constant.
    entries[index].image = result.images.GetCount();
    auto& image = result.images.Append() iferr_return; image.id = id; image.filename = filename;
    const char *colors[]={"auto","srgb","non_color","linear_srgb","acescg"}, *filters[]={"closest","linear","cubic","smart"};
    const char *extend[]={"repeat","extend","clip","mirror"}, *alpha[]={"auto","straight","premultiplied","channel_packed","ignore"};
    image.colorspace=ImageOption(node,"colorspace",colors,5,&result.inputRejected) iferr_return;
    image.interpolation=ImageOption(node,"interpolation",filters,4,&result.inputRejected) iferr_return;
    image.extension=ImageOption(node,"extension",extend,4,&result.inputRejected) iferr_return;
    image.alpha=ImageOption(node,"alpha_mode",alpha,5,&result.inputRejected) iferr_return;
    const UInt32 coordinates=Coordinates(context) iferr_return;
    LinkTo(coordinates,0,id,6) iferr_return;
   }
   else { if (type == delta::material::NormalMap)
   {
    const Float strength=Value<Float>(node,"strength",true,&result.inputRejected) iferr_return;
    const auto color=Value<maxon::Color>(node,"color",true,&result.inputRejected) iferr_return;
    const char *spaces[]={"tangent","object","world"}, *conventions[]={"opengl","directx"};
    const UInt32 space=ImageOption(node,"space",spaces,3,&result.inputRejected) iferr_return;
    const UInt32 convention=ImageOption(node,"convention",conventions,2,&result.inputRejected) iferr_return;
    const auto explicitUv=Value<maxon::String>(node,"uv_map",false,&result.inputRejected) iferr_return;
    String uv(explicitUv);
    if (uv.IsEmpty() && !space)
    {
     maxon::GraphNode normalContext=context;
     const auto colorInput=node.GetInputs().FindChild(maxon::Id("color")) iferr_return;
     const auto wire=ImageSource(colorInput,&result.inputRejected) iferr_return;
     normalContext=NormalContext(wire,context) iferr_return;
     uv=ContextName(normalContext) iferr_return;
    }
    Scalar(id,1,strength) iferr_return; Word(id,2,space) iferr_return; Text(id,3,uv) iferr_return;
    Word(id,4,convention) iferr_return; VectorValue(id,5,Vector(color.r,color.g,color.b),delta::material::Color3) iferr_return;
    Input(node,"strength",id,1,delta::material::Scalar,2,context) iferr_return;
    Input(node,"color",id,5,delta::material::Color3,2,context) iferr_return;
   }
   else { if (type == delta::material::ColorAdjust)
   {
    const char *ports[]={"input","multiplier","offset"};
    for (UInt32 socket=1;socket<=3;++socket)
    {
     const auto value=Value<maxon::Color>(node,ports[socket-1],true,&result.inputRejected) iferr_return;
     VectorValue(id,socket,Vector(value.r,value.g,value.b),delta::material::Color3) iferr_return;
     Input(node,ports[socket-1],id,socket,delta::material::Color3,socket==1?role:2,context) iferr_return;
    }
   }
   else { if (type == delta::material::Bump)
   {
    const Float strength=Value<Float>(node,"strength",true,&result.inputRejected) iferr_return;
    const Float distance=Value<Float>(node,"distance",false,&result.inputRejected) iferr_return;
    const Float height=Value<Float>(node,"height",true,&result.inputRejected) iferr_return;
    const Float filter=Value<Float>(node,"filter_width",false,&result.inputRejected) iferr_return;
    const Bool invert=Value<Bool>(node,"invert",false,&result.inputRejected) iferr_return;
    Scalar(id,1,strength) iferr_return; Scalar(id,2,distance*0.01) iferr_return; Word(id,3,invert?1:0) iferr_return;
    Scalar(id,4,height) iferr_return; Scalar(id,5,filter) iferr_return;
    Input(node,"strength",id,1,delta::material::Scalar,2,context) iferr_return;
    Input(node,"height",id,4,delta::material::Scalar,2,context) iferr_return;
    Input(node,"base_normal",id,6,delta::material::Vector3,2,context) iferr_return;
   } } } } } }
   entries[index].building=false;
  }
  UInt32 out=0;
  if(type==delta::material::StrandColor){if(outputId==maxon::Id("alpha"))return Spec{id,1};if(outputId!=maxon::Id("color"))return RejectMaterialInput(&result.inputRejected,"Unsupported Strand Colour output."_s);return Spec{id,0};}
  if(type==delta::material::VolumeAttribute) {
   static const char *const volumeOutputs[]={"color","vector","fac"};
   for(UInt32 i=0;i<3;++i)if(outputId==maxon::Id(volumeOutputs[i]))return Spec{id,i};
   return RejectMaterialInput(&result.inputRejected,"Unsupported Volume Attribute output."_s);
  }
  if(type==delta::material::HairInfo) {
   static const char *const hairInfo[]={"is_strand","intercept","length","thickness","tangent_normal","random"};
   for(UInt32 i=0;i<6;++i)if(outputId==maxon::Id(hairInfo[i]))return Spec{id,i};
   return RejectMaterialInput(&result.inputRejected,"Unsupported Hair Info output."_s);
  }
  if(type==delta::material::ScalarMath)return Spec{id,0}; // single Value output ("result")
  if(type==delta::material::Wireframe)
  {
   if(outputId!=maxon::Id("factor"))return RejectMaterialInput(&result.inputRejected,"Unsupported Wireframe output."_s);
   return Spec{id,0};
  }
  {
   // MaterialNodes=13 batch / UI nodes of existing types: port id -> wire output (OutputName order).
   namespace m=delta::material;
   const char *const *names=nullptr;UInt32 count=0;
   static const char *const coords[]={"generated","normal","uv","object","camera","window","reflection"},*const uv[]={"uv"},
    *const ao[]={"out_color","ao"},*const outNormal[]={"out_normal"},*const outColor[]={"out_color"},*const color[]={"color"},
    *const rgb[]={"red","green","blue"},*const mapped[]={"result"},*const xyz[]={"x","y","z"},*const vector[]={"vector"},*const outVector[]={"out_vector"},
    *const attribute[]={"color","vector","fac","alpha"},*const colorAttribute[]={"color","alpha"};
   switch(type)
   {
    case m::TextureCoordinate:names=coords;count=7;break;
    case m::UvMap:names=uv;count=1;break;
    case m::AmbientOcclusion:names=ao;count=2;break;
    case m::Bevel:names=outNormal;count=1;break;
    case m::HueSaturation:case m::BrightContrast:case m::GammaNode:case m::InvertNode:names=outColor;count=1;break;
    case m::CombineColor:names=color;count=1;break;
    case m::SeparateColor:names=rgb;count=3;break;
    case m::MapRange:case m::ClampNode:names=mapped;count=1;break;
    case m::SeparateXYZ:names=xyz;count=3;break;
    case m::CombineXYZ:names=vector;count=1;break;
    case m::VectorTransform:case m::MappingTyped:names=outVector;count=1;break;
    case m::VertexAttribute:names=attribute;count=4;break;
    case m::ColorAttribute:names=colorAttribute;count=2;break;
    default:break;
   }
   if(names)
   {
    for(UInt32 i=0;i<count;++i)if(outputId==maxon::Id(names[i]))return Spec{id,i};
    return RejectMaterialInput(&result.inputRejected,"Unsupported node output."_s);
   }
  }
  if(type==delta::material::Displacement || type==delta::material::VectorDisplacement)
  {
   if(outputId!=maxon::Id("displacement"))return RejectMaterialInput(&result.inputRejected,"Unsupported Displacement output."_s);
   return Spec{id,0};
  }
  if(type==delta::material::VectorMath)return Spec{id,outputId==maxon::Id("value")?1u:0u}; // "vector" | "value"
  if(type>=delta::material::PrincipledVolume && type<=delta::material::VolumeAbsorption)return Spec{id,0}; // "volume" closure
  if(type>=delta::material::Fresnel && type<=delta::material::ObjectInfo)
  {
   // M10 utility outputs in the wire order of material_graph_wire.h OutputName.
   static const char *const fresnel[]={"factor"},*const layer[]={"fresnel","facing"},
    *const path[]={"is_camera_ray","is_shadow_ray","is_diffuse_ray","is_glossy_ray","is_singular_ray","is_reflection_ray","is_transmission_ray",
     "is_volume_scatter_ray","ray_length","ray_depth","diffuse_depth","glossy_depth","transparent_depth","transmission_depth","portal_depth"},
    *const geometry[]={"position","normal","tangent","true_normal","incoming","parametric","backfacing"},
    *const object[]={"location","color","alpha","object_index","material_index","random"};
   const char *const *names=type==delta::material::Fresnel?fresnel:(type==delta::material::LayerWeight?layer:(type==delta::material::LightPath?path:(type==delta::material::GeometryInfo?geometry:object)));
   const UInt32 count=type==delta::material::Fresnel?1:(type==delta::material::LayerWeight?2:(type==delta::material::LightPath?15:(type==delta::material::GeometryInfo?7:6)));
   for(UInt32 i=0;i<count;++i) if(outputId==maxon::Id(names[i])) return Spec{id,i};
   return RejectMaterialInput(&result.inputRejected,"Unsupported utility node output."_s);
  }
  if(type>=delta::material::CheckerTexture && type<=delta::material::GaborTexture) {
   // Wire output order (material_graph_wire.h OutputName): Checker/Wave/Magic/Brick Color,Fac;
   // White Noise Value,Color; Gabor Value,Phase,Intensity.
   static const char *const colorFac[]={"color","factor"},*const white[]={"value","color"},*const gabor[]={"value","phase","intensity"};
   const char *const *names=type==delta::material::WhiteNoiseTexture?white:(type==delta::material::GaborTexture?gabor:colorFac);
   const UInt32 count=type==delta::material::GaborTexture?3:2;
   for(UInt32 i=0;i<count;++i) if(outputId==maxon::Id(names[i])) return Spec{id,i};
   return RejectMaterialInput(&result.inputRejected,"Unsupported procedural texture output."_s);
  }
  if(type==delta::material::VoronoiTexture) {
   // Distance (port "factor"), Color, Position, W, Radius.
   static const char *const voronoi[]={"factor","color","position","out_w","radius"};
   for(UInt32 i=0;i<5;++i) if(outputId==maxon::Id(voronoi[i])) return Spec{id,i};
   return RejectMaterialInput(&result.inputRejected,"Unsupported Voronoi output."_s);
  }
  if(type==delta::material::NoiseTexture || type==delta::material::ColorRamp ||
     type==delta::material::GradientTexture) {
   // Wire output order: Noise Fac,Color; Ramp Color,Alpha; Gradient Color,Fac.
   const Bool colorFirst=type==delta::material::ColorRamp || type==delta::material::GradientTexture;
   const char *second=type==delta::material::ColorRamp?"alpha":(colorFirst?"factor":"color");
   if(outputId==maxon::Id(colorFirst?"color":"factor"))out=0;
   else if(outputId==maxon::Id(second))out=1;
   else return RejectMaterialInput(&result.inputRejected,"Unsupported procedural/Ramp output."_s);
   return Spec{id,out};
  }
  if (type == delta::material::ImageTexture)
  {
   if (outputId==maxon::Id("coverage"))
   {
    if (!entries[index].coverageNode)
    {
     const UInt32 coverage=AddNode(delta::material::ImageTexture) iferr_return;
     // Reuse the native image sampler/extension/filter. IGNORE sets alpha to 1
     // in the image buffer, so Clip still filters domain coverage independently.
     const auto original=result.images[entries[index].image];
     auto& image=result.images.Append() iferr_return;
     image.id=coverage; image.filename=original.filename; image.colorspace=2;
     image.interpolation=original.interpolation; image.extension=original.extension; image.alpha=4;
     const UInt32 coordinates=Coordinates(context) iferr_return;
     LinkTo(coordinates,0,coverage,6) iferr_return;
     entries[index].coverageNode=coverage;
    }
    return Spec{entries[index].coverageNode,1};
   }
   if (outputId==maxon::Id("alpha")) out=1;
   else { if (outputId==maxon::Id("value"))
   {
    if (!entries[index].valueNode)
    {
     const UInt32 value=AddNode(delta::material::RgbToBw) iferr_return;
     entries[index].valueNode=value; LinkTo(id,0,value,1) iferr_return;
    }
    id=entries[index].valueNode;
   }
   else { if (outputId==maxon::Id("red") || outputId==maxon::Id("green") || outputId==maxon::Id("blue"))
   {
    if (!entries[index].splitNode)
    {
     const UInt32 split=AddNode(delta::material::RgbSplit) iferr_return;
     entries[index].splitNode=split; LinkTo(id,0,split,1) iferr_return;
    }
    id=entries[index].splitNode;
    out=outputId==maxon::Id("red")?0:(outputId==maxon::Id("green")?1:2);
   }
   else if (outputId!=maxon::Id("color")) return RejectMaterialInput(&result.inputRejected,"Unsupported image output."_s); } }
  }
  else if (type==delta::material::MixClosure || type==delta::material::Transparent || type==delta::material::Emission ||
           type==delta::material::AddClosure || delta::material::IsPrincipled(type) || (delta::material::IsNewNode(type) && delta::material::OutputType(type)==delta::material::Closure))
  { if (outputId!=maxon::Id("shader")) return RejectMaterialInput(&result.inputRejected,"Expected Shader output."_s); }
  else if (type==delta::material::MaskMultiply)
  { if (outputId!=maxon::Id("value")) return RejectMaterialInput(&result.inputRejected,"Expected Mask Multiply Value output."_s); }
  else if (type==delta::material::ColorAdjust || type==delta::material::MixColor)
  { if (outputId!=maxon::Id("color")) return RejectMaterialInput(&result.inputRejected,"Expected Color Adjust Color output."_s); }
  else if (type==delta::material::ParticleColor || type==delta::material::ParticleAlpha)
  {
   if (outputId!=maxon::Id(type==delta::material::ParticleColor ? "color" : "alpha"))
    return RejectMaterialInput(&result.inputRejected,"Expected Particle Color/Alpha output."_s);
  }
  else if (outputId!=maxon::Id("normal")) return RejectMaterialInput(&result.inputRejected,"Expected Normal output."_s);
  return Spec{id,out};
 }
 void MarkRole(UInt32 id, UInt32 output, UInt32 role, UInt32 *visited)
 {
  if (visited[id]&role) return;
  const UInt32 type=nodes[id-1].type;
  if (type == delta::material::ImageTexture && output==1) return; // Alpha is independent of RGB color management.
  visited[id]|=role;
  for (auto& entry:entries) if (entry.id==id && entry.image>=0) entry.role|=role;
  for (const auto& link:links) if (link.target==id)
  {
   const UInt32 inputRole=(type==delta::material::NormalMap || type==delta::material::Bump ||
    (type==delta::material::ColorAdjust && link.socket!=1) ||
    type==delta::material::MaskMultiply || (type==delta::material::MixColor && link.socket==1) ||
    (type==delta::material::MixClosure && link.socket==1))?2:
    (delta::material::IsPrincipled(type)?((link.socket<=2 || link.socket==12 || link.socket==16 || link.socket==29)?1:2):
     (delta::material::IsNewNode(type)?((delta::material::ParameterType(type,link.socket)==delta::material::Color3 && type!=delta::material::VectorDisplacement)?1:2):role));
   MarkRole(link.from,link.output,inputRole,visited);
  }
 }
 // V1: a closure tree made only of volume shaders (Principled Volume / Scatter /
 // Absorption, possibly via Mix/Add Shader). Cycles ignores it in Surface.
 Bool VolumeOnly(UInt32 id, UInt32 depth = 0) const
 {
  namespace m=delta::material;
  if (!id || id>UInt32(nodes.GetCount()) || depth>m::kMaxNodes) return false;
  const UInt32 type=nodes[id-1].type;
  if (type==m::PrincipledVolume || type==m::VolumeScatter || type==m::VolumeAbsorption) return true;
  if (type!=m::MixClosure && type!=m::AddClosure) return false;
  Bool any=false;
  for (const auto& link:links) if (link.target==id && m::InputType(type,link.socket)==m::Closure)
  { if (!VolumeOnly(link.from,depth+1)) return false; any=true; }
  return any;
 }
 maxon::Result<void> Finish(UInt32 surface, UInt32 displacement = 0, UInt32 volume = 0)
 {
  iferr_scope;
  for (auto& entry:entries) entry.role=0;
  UInt32 visited[delta::material::kMaxId+1]{};
  MarkRole(surface,0,1,visited);
  if (displacement) MarkRole(displacement,0,2,visited); // Height is data, not color.
  if (volume) MarkRole(volume,0,1,visited);
  for (const auto& entry : entries) if (entry.image>=0)
  {
   auto& image=result.images[entry.image];
   if (!image.colorspace)
   {
    if (entry.role==3) return RejectMaterialInput(&result.inputRejected,"One Auto image feeds color and data. Choose Color Space explicitly or use two Image Texture nodes."_s);
    if (entry.role!=1) image.colorspace=2;
   }
  }
  // Coverage-only use may leave the RGB sampler unused. Keep canonical IDs but
  // omit unreachable nodes, values and paths from the accepted portable graph.
  Bool live[delta::material::kMaxId+1]{}; live[surface]=true; if (displacement) live[displacement]=true; if (volume) live[volume]=true;
  for (Int pass=0;pass<nodes.GetCount();++pass)
   for (const auto& link:links) if (live[link.target]) live[link.from]=true;
  for (Int i=links.GetCount()-1;i>=0;--i) { if (!live[links[i].target]) { links.Erase(i) iferr_return; } }
  for (Int i=result.parameters.GetCount()-1;i>=0;--i) { if (!live[result.parameters[i].node]) { result.parameters.Erase(i) iferr_return; } }
  for (Int i=result.images.GetCount()-1;i>=0;--i) { if (!live[result.images[i].id]) { result.images.Erase(i) iferr_return; } }
  for (Int i=nodes.GetCount()-1;i>=0;--i) { if (!live[nodes[i].id]) { nodes.Erase(i) iferr_return; } }
  // Canonical bounded insertion sort; IDs and socket order ignore node positions.
  for (Int i=1;i<links.GetCount();++i)
   for (Int j=i;j>0 && delta::material::Field(links[j].target,links[j].socket)<delta::material::Field(links[j-1].target,links[j-1].socket);--j)
    maxon::Swap(links[j],links[j-1]);
  namespace m=delta::material;
  result.structure.Resize(m::kHeader+nodes.GetCount()*m::kNode+links.GetCount()*m::kLink) iferr_return;
  auto *p=result.structure.GetFirst(); ClearMem(p,result.structure.GetCount());
  delta::W32(p,m::kVersion); delta::W32(p+4,UInt32(nodes.GetCount())); delta::W32(p+8,UInt32(links.GetCount())); delta::W32(p+12,surface);
  for (Int i=0;i<nodes.GetCount();++i) { auto *n=p+m::kHeader+i*m::kNode; delta::W32(n,nodes[i].id); delta::W32(n+4,nodes[i].type); }
  for (Int i=0;i<links.GetCount();++i) { auto *l=p+m::kHeader+nodes.GetCount()*m::kNode+i*m::kLink; delta::W32(l,links[i].from); delta::W32(l+4,links[i].output); delta::W32(l+8,links[i].target); delta::W32(l+12,links[i].socket); }
  delta::W64(p+16,m::StructureHash(p,UInt32(result.structure.GetCount()))); return maxon::OK;
 }
};
}
maxon::Result<Bool> ReadCinecyclesGraph(BaseMaterial *material,BaseDocument *doc,
 MaterialGraphData& result,String& error,maxon::BaseArray<MaterialImagePath> *paths)
{
 iferr_scope_handler { error=String("Material '")+(material?material->GetName():String("<missing>"))+String("': ")+String(err.ToString()); return err; };
 if (!GeIsMainThread()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Material capture requires the main thread."_s);
 if (!material) return false;
 auto *owner=static_cast<NodeMaterial *>(material); if (!owner->HasSpace(kSpace)) return false;
 const auto& graph=owner->GetGraph(kSpace) iferr_return;
 const auto end=ResolveCinecyclesEnd(owner,graph,&result.inputRejected) iferr_return;
 GraphCapture capture(result); capture.document=doc; capture.paths=paths;
 const auto asset=capture.Asset(end) iferr_return;
 capture.global=capture.EffectiveContext(end,maxon::GraphNode()) iferr_return;
 UInt32 surface=0,displacement=0,volume=0;
 // Material Output Surface (and Solo) accept a colour/value as well as a shader: like
 // Blender, a colour wired straight to the surface renders as Emission strength 1, so
 // an Image Texture shows its pixels unlit.
 const auto SurfaceFrom=[&](const GraphCapture::Spec& from)->maxon::Result<UInt32>
 {
  iferr_scope;
  namespace m=delta::material;
  const UInt32 type=from.id?m::OutputType(capture.nodes[from.id-1].type,from.type):UInt32(m::Invalid);
  if (type==m::Closure) return from.id;
  if (type!=m::Color3 && type!=m::Scalar)
   return RejectMaterialInput(&result.inputRejected,"Connect a Cyclex shader, colour or value output to Material Output."_s);
  const UInt32 emission=capture.AddNode(m::Emission) iferr_return;
  capture.VectorValue(emission,1,Vector(0),m::Color3) iferr_return;
  capture.Scalar(emission,2,1.0) iferr_return;
  capture.LinkTo(from.id,from.type,emission,1) iferr_return;
  return emission;
 };
 // Node Editor Solo: render only the soloed node, as if it were wired to Surface.
 maxon::NodePath soloPath;
 owner->GetSoloNodePath(kSpace,soloPath) iferr_return;
 if (!soloPath.IsEmpty())
 {
  const maxon::GraphNode solo=graph.GetNode(soloPath);
  if (solo.IsValid() && !(solo.GetPath()==end.GetPath()))
  {
   const auto soloAsset=capture.Asset(solo) iferr_return;
   if (soloAsset!=kMaterialOutput)
   {
    GraphCapture::Spec from;
    if (IsCinecyclesSurface(soloAsset)) { from=capture.VisitNode(solo,maxon::Id("shader"),capture.global,1) iferr_return; }
    else
    {
     maxon::GraphNode port;
     solo.GetOutputs().GetChildren([&](const maxon::GraphNode& child)->maxon::Result<Bool>{port=child;return false;},maxon::NODE_KIND::OUTPORT) iferr_return;
     if (!port.IsValid()) return RejectMaterialInput(&result.inputRejected,"The soloed node has no output to render."_s);
     from=capture.Visit(port,capture.global,1) iferr_return;
    }
    if (result.pendingImages) return true;
    surface=SurfaceFrom(from) iferr_return;
    capture.Finish(surface,0) iferr_return; return true;
   }
  }
 }
 if (asset==kMaterialOutput)
 {
  const auto input=end.GetInputs().FindChild(maxon::Id("surface")) iferr_return;
  const auto wire=ImageSource(input,&result.inputRejected) iferr_return;
  // V1: Volume -> VolumeOutput root (Closure1). A volume-only material gets a white
  // Transparent surface: the mesh is just the boundary of the medium (Cycles behaviour
  // for an unconnected Surface with a connected Volume).
  const auto volumePort=end.GetInputs().FindChild(maxon::Id("volume")) iferr_return;
  maxon::GraphNode volumeWire;
  if (volumePort.IsValid()) { volumeWire=ImageSource(volumePort,&result.inputRejected) iferr_return; }
  if (!wire.IsValid() && !volumeWire.IsValid()) return RejectMaterialInput(&result.inputRejected,"Material Output requires a Surface or Volume connection."_s);
  if (wire.IsValid())
  {
   const auto from=capture.Visit(wire,capture.global,1) iferr_return;
   if (result.pendingImages) return true;
   surface=SurfaceFrom(from) iferr_return;
   if (!volumeWire.IsValid() && capture.VolumeOnly(surface))
   {
    // Volume shader wired into Surface: route it to Volume (Cycles would drop it)
    // and give the mesh a transparent boundary, as for a Volume-only material.
    const UInt32 routed=capture.AddNode(delta::material::VolumeOutput) iferr_return;
    capture.LinkTo(from.id,from.type,routed,1) iferr_return;
    volume=routed;
    surface=capture.AddNode(delta::material::Transparent) iferr_return;
    capture.VectorValue(surface,1,Vector(1),delta::material::Color3) iferr_return;
    FeedbackDeferred(FeedbackLevel::Info,"material.volume_routed"_s,
     String("A volume shader is connected to Material Output Surface; it is rendered as Volume. Connect it to the Volume input to make this explicit."));
   }
  }
  else
  {
   surface=capture.AddNode(delta::material::Transparent) iferr_return;
   capture.VectorValue(surface,1,Vector(1),delta::material::Color3) iferr_return;
  }
  if (volumeWire.IsValid())
  {
   const auto from=capture.Visit(volumeWire,capture.global,1) iferr_return;
   if (result.pendingImages) return true;
   if (!from.id || delta::material::OutputType(capture.nodes[from.id-1].type,from.type)!=delta::material::Closure)
    return RejectMaterialInput(&result.inputRejected,"Connect a Cyclex Volume shader to Material Output Volume."_s);
   volume=capture.AddNode(delta::material::VolumeOutput) iferr_return;
   capture.LinkTo(from.id,from.type,volume,1) iferr_return;
  }
  // MaterialNodes=12: Material Output Displacement takes the vector of a Displacement /
  // Vector Displacement node (any vector output works, as in Blender). A height (value or
  // colour) wired straight in gets a default Displacement node: Midlevel 0.5, Scale 10 cm.
  // The DisplacementOutput root carries the Shader method Bump/True/Both.
  const auto displacementPort=end.GetInputs().FindChild(maxon::Id("displacement")) iferr_return;
  maxon::GraphNode displacementWire;
  if (displacementPort.IsValid()) { displacementWire=ImageSource(displacementPort,&result.inputRejected) iferr_return; }
  if (displacementWire.IsValid())
  {
   namespace m=delta::material;
   const auto from=capture.Visit(displacementWire,capture.global,2) iferr_return;
   if (result.pendingImages) return true;
   const UInt32 kind=from.id?m::OutputType(capture.nodes[from.id-1].type,from.type):UInt32(m::Invalid);
   UInt32 vector=from.id,vectorOutput=from.type;
   if (kind==m::Scalar || kind==m::Color3)
   {
    vector=capture.AddNode(m::Displacement) iferr_return; vectorOutput=0;
    capture.Scalar(vector,1,0) iferr_return;
    capture.Scalar(vector,2,0.5) iferr_return;
    capture.Scalar(vector,3,10.0*GraphCapture::kDisplacementUnit) iferr_return;
    capture.VectorValue(vector,4,Vector(0)) iferr_return;
    capture.Word(vector,5,0) iferr_return;
    capture.LinkTo(from.id,from.type,vector,1) iferr_return;
   }
   else if (kind!=m::Vector3)
    return RejectMaterialInput(&result.inputRejected,"Connect a Displacement or Vector Displacement node (or a height value) to Material Output Displacement."_s);
   const maxon::InternedId method=OptionalValue<maxon::InternedId>(end,"displacement_method",maxon::InternedId(),false,&result.inputRejected) iferr_return;
   const UInt32 methodWord=method==maxon::Id("true")?1u:(method==maxon::Id("bump")?0u:2u); // default Both (bump + true displacement)
   displacement=capture.AddNode(m::DisplacementOutput) iferr_return;
   capture.VectorValue(displacement,1,Vector(0)) iferr_return;
   capture.Word(displacement,2,methodWord) iferr_return;
   capture.LinkTo(vector,vectorOutput,displacement,1) iferr_return;
  }
 }
 else
 {
  if (!IsCinecyclesSurface(asset)) return RejectMaterialInput(&result.inputRejected,"Unsupported Cyclex surface."_s);
  const auto from=capture.VisitNode(end,maxon::Id("shader"),capture.global,1) iferr_return;
  if (result.pendingImages) return true;
  surface=from.id;
 }
 capture.Finish(surface,displacement,volume) iferr_return; return true;
}
