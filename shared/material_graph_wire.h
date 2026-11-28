// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene_delta_wire.h"

// MaterialDesc v6 (v5 reader retained): portable allowlist, no SDK/Cycles objects in IPC.
// Structure and absolute socket values have separate fields and generations.
namespace cinecycles::delta::material
{
constexpr unsigned kFeature = 1u << 14, kImageFeature = 1u << 17, kGraphField = 10, kVersion = 6;
constexpr unsigned kContextFeature = 1u << 19, kChannelFeature = 1u << 20, kLayerFeature = 1u << 21;
constexpr unsigned kPbrFeature = 1u << 22;
constexpr unsigned kHeader = 24, kNode = 8, kLink = 16;
constexpr unsigned kMaxNodes = 255, kMaxLinks = 1024, kMaxId = 255;
constexpr unsigned kSocketBase = 256, kSocketStride = 32, kValueHeader = 16;
enum NodeType : unsigned { Principled = 1, Diffuse, Emission, AddClosure, Color, Value, ImageTexture, RgbToBw, Mapping, UvMap, NormalMap, Bump, RgbSplit, ColorAdjust, MixColor, MaskMultiply, MixClosure, Transparent, ParticleColor, ParticleAlpha, ParticleUserData, PrincipledExtended = 22, Translucent, Glass, Metallic, Toon, NoiseTexture, VoronoiTexture, ColorRamp, GradientTexture, Displacement, ScalarMath, VectorMath, Fresnel, LayerWeight, LightPath, GeometryInfo, ObjectInfo, VolumeOutput, PrincipledVolume, VolumeScatter, VolumeAbsorption, PrincipledHair, HairInfo, StrandColor, HairBsdf, VolumeAttribute, ImageTextureProjected, VectorTransform, TextureCoordinate, SeparateXYZ, CombineXYZ, MappingTyped, CheckerTexture, WaveTexture, MagicTexture, BrickTexture, WhiteNoiseTexture, GaborTexture, VectorDisplacement, DisplacementOutput, Wireframe, HueSaturation, BrightContrast, GammaNode, InvertNode, MapRange, ClampNode, SeparateColor, CombineColor, AmbientOcclusion, Bevel, DiffuseBsdf, GlossyBsdf, Holdout, VertexAttribute, ColorAttribute };
enum ValueType : unsigned { Invalid = 0, Scalar = 1, Color3 = 2, Closure = 3, Utf8 = 4, Word = 5, Vector3 = 6, FloatTable = 7 };
#include "material_nodes_ext_wire.inc"
inline bool IsImageTexture(unsigned type) { return type == ImageTexture || type == ImageTextureProjected; }
inline unsigned Field(unsigned node, unsigned socket)
{
	return kSocketBase + node * kSocketStride + socket;
}
inline bool IsSocketField(unsigned field)
{
	return field >= Field(1, 1) && field <= Field(kMaxId, kSocketStride - 1) &&
			(field - kSocketBase) % kSocketStride != 0;
}
inline unsigned FieldNode(unsigned field) { return (field - kSocketBase) / kSocketStride; }
inline unsigned FieldSocket(unsigned field) { return (field - kSocketBase) % kSocketStride; }
inline unsigned ParameterCount(unsigned type)
{
 if (IsNewNode(type)) return NewParameterCount(type);
	switch (type)
	{
		case Principled: return 17;
		case MixColor: return 3; // Fac, Color1, Color2; native unclamped color mix
		case MaskMultiply: return 2; // Value1, Value2; native scalar multiply
		case MixClosure: return 1; // Fac; closures are links only
		case Transparent: return 1; // Color
		case ImageTexture: return 5; // filename, colorspace, interpolation, extension, alpha mode
		case ColorAdjust: return 3; // color * multiplier + offset, native VectorMath MULTIPLY_ADD
		case Mapping: return 3; // location, rotation (radians), scale
		case UvMap: return 1; // UTF-8 UVW name; empty means assignment Passthrough
		case NormalMap: return 5; // strength, space, UVW name, convention, constant color
		case Bump: return 5; // strength, distance, invert, constant height, filter width
		case Diffuse: case Color: case Value: return 1;
		case Emission: return 2;
		case ParticleColor: return 1; // attribute name (Utf8)
		case ParticleAlpha: return 1; // attribute name (Utf8)
		case ParticleUserData: return 0; // Reserved: typed channels/defaults not implemented.
		default: return 0;
	}
}
inline unsigned ParameterType(unsigned type, unsigned socket)
{
 if(type==PrincipledExtended && socket<=17)return ParameterType(Principled,socket);
 if(IsNewNode(type))return NewParameterType(type,socket);
	if (!socket || socket > ParameterCount(type)) return Invalid;
	if (type == Principled && socket==10) return Vector3;
	if (type == Principled && (socket==12 || socket==16)) return Color3;
	if (type == ImageTexture) return socket == 1 ? Utf8 : Word;
	if (type == MixColor) return socket == 1 ? Scalar : Color3;
	if (type == MaskMultiply || type == MixClosure) return Scalar;
	if (type == Transparent) return Color3;
	if (type == ColorAdjust) return Color3;
	if (type == Mapping) return Vector3;
	if (type == UvMap) return Utf8;
	if (type == NormalMap) return socket == 3 ? Utf8 : ((socket == 2 || socket == 4) ? Word : (socket == 5 ? Color3 : Scalar));
	if (type == Bump) return socket == 3 ? Word : Scalar;
	if (type == ParticleColor || type == ParticleAlpha) return socket == 1 ? Utf8 : Invalid;
	if (type == ParticleUserData) return Invalid;
	return (type == Principled && socket <= 2) || type == Diffuse || type == Color ||
			(type == Emission && socket == 1) ? Color3 : Scalar;
}
// Names are the exact UI socket names of the pinned Cycles version.
inline const char *ParameterName(unsigned type, unsigned socket)
{
 if(type==PrincipledExtended && socket<=17)return ParameterName(Principled,socket);
 if(IsNewNode(type))return NewParameterName(type,socket);
	if (!ParameterType(type, socket)) return nullptr;
	if (type == Principled)
	{
		const char *names[] = { "Base Color", "Emission Color", "Roughness", "Metallic", "IOR",
			"Specular IOR Level", "Transmission Weight", "Alpha", "Emission Strength", "Normal", "Coat Weight", "Coat Tint", "Coat Roughness", "Coat IOR", "Sheen Weight", "Sheen Tint", "Sheen Roughness" };
		return names[socket - 1];
	}
	if (type == MixColor) { const char *names[] = { "Fac", "Color1", "Color2" }; return names[socket - 1]; }
	if (type == MaskMultiply) return socket == 1 ? "Value1" : "Value2";
	if (type == MixClosure) return "Fac";
	if (type == Transparent) return "Color";
	if (type == Mapping) { const char *names[] = { "Location", "Rotation", "Scale" }; return names[socket - 1]; }
	if (type == ColorAdjust) { const char *names[] = { "Vector1", "Vector2", "Vector3" }; return names[socket - 1]; }
	if (type == UvMap) return "Attribute";
	if (type == NormalMap) { const char *names[] = { "Strength", "Space", "Attribute", "Convention", "Color" }; return names[socket - 1]; }
	if (type == Bump) { const char *names[] = { "Strength", "Distance", "Invert", "Height", "Filter Width" }; return names[socket - 1]; }
	if (type == Color || type == Value) return "Value";
	if (type == ParticleColor || type == ParticleAlpha) return "Attribute";
    if (type == ParticleUserData) return nullptr;
	return socket == 1 ? "Color" : "Strength";
}
inline unsigned InputType(unsigned type, unsigned socket)
{
 if(type==PrincipledExtended && socket<=17)return InputType(Principled,socket);
 if(type==VolumeOutput)return socket==1?Closure:Invalid;
 if(type==DisplacementOutput)return socket==1?Vector3:Invalid;
 if(type==ImageTextureProjected)return socket==8?Vector3:Invalid;
 if(type==MappingTyped)return ((socket>=1&&socket<=3)||socket==5)?Vector3:Invalid;
 if(type==TextureCoordinate)return Invalid;
 if(type==BrickTexture && (socket==11 || socket==13))return Invalid; // Offset/Squash are node properties in Cycles.
 if(IsNewNode(type)) {
  const unsigned t=ParameterType(type,socket);
  return t==Word || t==FloatTable ? Invalid : t;
 }
	// Color/Value have stored parameters, not linkable input sockets.
	if (type == Color || type == Value || type == UvMap || type == ParticleColor ||
			type == ParticleAlpha || type == ParticleUserData) return Invalid;
	if (type == ImageTexture) return socket == 6 ? Vector3 : Invalid;
	if (type == Mapping) return socket == 4 ? Vector3 : Invalid;
	if (type == Principled && socket == 10) return Vector3;
	if (type == NormalMap) return socket == 1 ? Scalar : (socket == 5 ? Color3 : Invalid);
	if (type == Bump) return socket == 6 ? Vector3 : (socket == 3 ? Invalid : ParameterType(type, socket));
	if (type == RgbToBw || type == RgbSplit) return socket == 1 ? Color3 : Invalid;
	if (type == MixClosure && (socket == 2 || socket == 3)) return Closure;
	if (type == AddClosure) return socket == 1 || socket == 2 ? Closure : Invalid;
	return ParameterType(type, socket);
}
inline const char *InputName(unsigned type, unsigned socket)
{
 if(type==PrincipledExtended && socket<=17)return InputName(Principled,socket);
 if(type==VolumeOutput)return socket==1?"Closure1":nullptr;
 if(type==ImageTextureProjected && socket==8)return "Vector";
 if(type==MappingTyped && socket==5)return "Vector";
 if(type==VectorTransform && socket==4)return "Vector";
 if(IsNewNode(type))return ParameterName(type,socket);
	if (type == Principled && socket == 10) return "Normal";
	if (type == ImageTexture && socket == 6) return "Vector";
	if (type == Mapping && socket == 4) return "Vector";
	if (type == Bump && socket == 6) return "Normal";
	if (type == MixClosure && (socket == 2 || socket == 3)) return socket == 2 ? "Closure1" : "Closure2";
	return type == RgbToBw || type == RgbSplit ? "Color" : (type == AddClosure ? (socket == 1 ? "Closure1" : "Closure2") : ParameterName(type, socket));
}
inline unsigned OutputType(unsigned type, unsigned output = 0)
{
 if(type==ColorRamp)return output==0?Color3:(output==1?Scalar:Invalid);
 if(type==NoiseTexture)return output==0?Scalar:(output==1?Color3:Invalid);
 // Voronoi: Distance, Color, Position, W, Radius (pinned Cycles output order).
 if(type==VoronoiTexture)return output==0||output==3||output==4?Scalar:(output==1?Color3:(output==2?Vector3:Invalid));
 if(type==CheckerTexture || type==WaveTexture || type==MagicTexture || type==BrickTexture)return output==0?Color3:(output==1?Scalar:Invalid);
 if(type==WhiteNoiseTexture)return output==0?Scalar:(output==1?Color3:Invalid);
 if(type==GaborTexture)return output<3?Scalar:Invalid;
 if(type==GradientTexture)return output==0?Color3:(output==1?Scalar:Invalid);
 if(type==Displacement || type==VectorDisplacement || type==DisplacementOutput)return output==0?Vector3:Invalid;
 if(type==ScalarMath)return output==0?Scalar:Invalid;
 if(type==VectorMath)return output==0?Vector3:(output==1?Scalar:Invalid);
 if(type==Fresnel)return output==0?Scalar:Invalid;
 if(type==LayerWeight)return output<2?Scalar:Invalid;
 if(type==LightPath)return output<15?Scalar:Invalid;
 if(type==GeometryInfo)return output<6?Vector3:(output==6?Scalar:Invalid);
 if(type==ObjectInfo)return output==0?Vector3:(output==1?Color3:(output<6?Scalar:Invalid));
 if(type==VolumeOutput || type==PrincipledVolume || type==VolumeScatter || type==VolumeAbsorption)return output==0?Closure:Invalid;

 if(type==HairInfo)return output==4?Vector3:(output<6?Scalar:Invalid);
 if(type==StrandColor)return output==0?Color3:(output==1?Scalar:Invalid);
 if(type==VolumeAttribute)return output==0?Color3:(output==1?Vector3:(output==2?Scalar:Invalid));
 if(type==ImageTextureProjected)return output==0?Color3:(output==1?Scalar:Invalid);
 if(type==VectorTransform || type==MappingTyped)return output==0?Vector3:Invalid;
 if(type==TextureCoordinate)return output<7?Vector3:Invalid;
 if(type==SeparateXYZ)return output<3?Scalar:Invalid;
 if(type==CombineXYZ)return output==0?Vector3:Invalid;
 if(type==Wireframe)return output==0?Scalar:Invalid;
 if(type==VertexAttribute)return output==0?Color3:(output==1?Vector3:(output<=3?Scalar:Invalid)); // Color, Vector, Fac, Alpha
 if(type==ColorAttribute)return output==0?Color3:(output==1?Scalar:Invalid); // Color, Alpha
 if(type==HueSaturation || type==BrightContrast || type==GammaNode || type==InvertNode || type==CombineColor)return output==0?Color3:Invalid;
 if(type==MapRange || type==ClampNode)return output==0?Scalar:Invalid;
 if(type==SeparateColor)return output<3?Scalar:Invalid;
 if(type==AmbientOcclusion)return output==0?Color3:(output==1?Scalar:Invalid);
 if(type==Bevel)return output==0?Vector3:Invalid;
 if(IsNewNode(type))return output==0?Closure:Invalid;
	if (type == ImageTexture) return output == 0 ? Color3 : (output == 1 ? Scalar : Invalid);
	if (type == RgbSplit) return output < 3 ? Scalar : Invalid;
	if (output) return Invalid;
	if (type == ColorAdjust || type == MixColor) return Color3;
	if (type == MaskMultiply) return Scalar;
	if (type == MixClosure || type == Transparent) return Closure;
	if (type == RgbToBw) return Scalar;
	if (type == Mapping || type == UvMap || type == NormalMap || type == Bump) return Vector3;
	if (type == ParticleColor) return Color3;
	if (type == ParticleUserData) return Invalid;
	if (type == ParticleAlpha) return Scalar;
	return type == Color ? Color3 : (type == Value ? Scalar :
			(type >= Principled && type <= AddClosure ? Closure : Invalid));
}
inline const char *OutputName(unsigned type, unsigned output = 0)
{
 if(type==ColorRamp)return output==1?"Alpha":"Color";
 if(type==NoiseTexture)return output==1?"Color":"Fac";
 if(type==VoronoiTexture){const char *n[]={"Distance","Color","Position","W","Radius"};return output<5?n[output]:"";}
 if(type==CheckerTexture || type==WaveTexture || type==MagicTexture || type==BrickTexture)return output==1?"Fac":"Color";
 if(type==WhiteNoiseTexture)return output==1?"Color":"Value";
 if(type==GaborTexture){const char *n[]={"Value","Phase","Intensity"};return output<3?n[output]:"";}
 if(type==GradientTexture)return output==1?"Fac":"Color";
 if(type==Displacement || type==VectorDisplacement)return "Displacement";
 if(type==DisplacementOutput)return "Vector";
 if(type==ScalarMath)return "Value";
 if(type==VectorMath)return output==1?"Value":"Vector";
 if(type==Fresnel)return "Fac";
 if(type==LayerWeight)return output==1?"Facing":"Fresnel";
 if(type==LightPath){const char *n[]={"Is Camera Ray","Is Shadow Ray","Is Diffuse Ray","Is Glossy Ray","Is Singular Ray","Is Reflection Ray","Is Transmission Ray","Is Volume Scatter Ray","Ray Length","Ray Depth","Diffuse Depth","Glossy Depth","Transparent Depth","Transmission Depth","Portal Depth"};return output<15?n[output]:"";}
 if(type==GeometryInfo){const char *n[]={"Position","Normal","Tangent","True Normal","Incoming","Parametric","Backfacing"};return output<7?n[output]:"";}
 if(type==ObjectInfo){const char *n[]={"Location","Color","Alpha","Object Index","Material Index","Random"};return output<6?n[output]:"";}
 if(type==VolumeOutput)return "Closure";
 if(type==PrincipledVolume || type==VolumeScatter || type==VolumeAbsorption)return "Volume";

 if(type==HairInfo){const char *n[]={"Is Strand","Intercept","Length","Thickness","Tangent Normal","Random"};return output<6?n[output]:"";}
 if(type==StrandColor)return output==1?"Alpha":"Color";
 if(type==VolumeAttribute){const char *n[]={"Color","Vector","Fac"};return output<3?n[output]:"";}
 if(type==ImageTextureProjected)return output==1?"Alpha":"Color";
 if(type==VectorTransform || type==MappingTyped || type==CombineXYZ)return "Vector";
 if(type==TextureCoordinate){const char *n[]={"Generated","Normal","UV","Object","Camera","Window","Reflection"};return output<7?n[output]:nullptr;}
 if(type==SeparateXYZ){const char *n[]={"X","Y","Z"};return output<3?n[output]:nullptr;}
 if(type==Wireframe)return "Fac";
 if(type==VertexAttribute){const char *n[]={"Color","Vector","Fac","Alpha"};return output<4?n[output]:nullptr;}
 if(type==ColorAttribute)return output==1?"Alpha":"Color";
 if(type==HueSaturation || type==BrightContrast || type==GammaNode || type==InvertNode || type==CombineColor)return "Color";
 if(type==MapRange || type==ClampNode)return "Result";
 if(type==SeparateColor){const char *n[]={"Red","Green","Blue"};return output<3?n[output]:nullptr;}
 if(type==AmbientOcclusion)return output==1?"AO":"Color";
 if(type==Bevel)return "Normal";
 if(type==Holdout)return "Holdout";
 if(IsNewNode(type))return "BSDF";
	if (type == ImageTexture || type == ImageTextureProjected) return output == 1 ? "Alpha" : "Color";
	if (type == MixColor) return "Color";
	if (type == MaskMultiply) return "Value";
	if (type == MixClosure) return "Closure";
	if (type == Transparent) return "BSDF";
	if (type == ColorAdjust) return "Vector";
	if (type == RgbSplit) { const char *names[] = { "Red", "Green", "Blue" }; return output < 3 ? names[output] : nullptr; }
	if (type == RgbToBw) return "Val";
	if (type == Mapping || type == UvMap) return "Vector";
	if (type == NormalMap || type == Bump) return "Normal";
	if (type == ParticleColor) return "Color";
	if (type == ParticleAlpha) return "Fac"; // Scalar attribute value; Alpha would be 1.
	if (type == ParticleUserData) return nullptr;
	return type == Color ? "Color" : (type == Value ? "Value" :
			(type == Emission ? "Emission" : (type == AddClosure ? "Closure" : "BSDF")));
}
inline unsigned TypeOf(const unsigned char *p, unsigned id)
{
	for (unsigned i = 0; i < R32(p + 4); ++i)
		if (R32(p + kHeader + i * kNode) == id) return R32(p + kHeader + i * kNode + 4);
	return Invalid;
}
inline U64 StructureHash(const unsigned char *p, unsigned n)
{
	return Hash(p + kHeader, n - kHeader, Hash(p, 16));
}
// The one optional DisplacementOutput node is the second graph root (shader output
// Displacement, MaterialNodes=12). 0: none; ~0u: more than one (invalid).
inline unsigned DisplacementRoot(const unsigned char *p)
{
	unsigned found = 0;
	for (unsigned i = 0; i < R32(p + 4); ++i)
		if (R32(p + kHeader + i * kNode + 4) == DisplacementOutput) { if (found) return ~0u; found = R32(p + kHeader + i * kNode); }
	return found;
}
// V1: the one optional VolumeOutput node is the third graph root (shader output Volume).
inline unsigned VolumeRoot(const unsigned char *p)
{
	unsigned found = 0;
	for (unsigned i = 0; i < R32(p + 4); ++i)
		if (R32(p + kHeader + i * kNode + 4) == VolumeOutput) { if (found) return ~0u; found = R32(p + kHeader + i * kNode); }
	return found;
}
inline bool HasImages(const unsigned char *p)
{
	for (unsigned i = 0; i < R32(p + 4); ++i)
		if (IsImageTexture(R32(p + kHeader + i * kNode + 4))) return true;
	return false; // Only call after ValidGraph, or on an accepted graph.
}
inline bool NeedsBinding(const unsigned char *p)
{
	for (unsigned i = 0; i < R32(p + 4); ++i)
	{
		const auto t = R32(p + kHeader + i * kNode + 4);
		if (IsImageTexture(t) || t == UvMap || t == NormalMap || t == TextureCoordinate) return true;
	}
	return false;
}
inline bool ValidGraph(const unsigned char *p, unsigned n)
{
	if (!p || n < kHeader || (R32(p) != kVersion && R32(p) != 5)) return false;
	const unsigned nodes = R32(p + 4), links = R32(p + 8), surface = R32(p + 12);
	if ((R32(p)==5 && (nodes>64 || links>128)) || !nodes || nodes > kMaxNodes || links > kMaxLinks || !surface || surface > kMaxId ||
			U64(kHeader) + U64(nodes) * kNode + U64(links) * kLink != n ||
			!R64(p + 16) || R64(p + 16) != StructureHash(p, n)) return false;
	unsigned previous = 0;
	for (unsigned i = 0; i < nodes; ++i)
	{
		const unsigned id = R32(p + kHeader + i * kNode), type = R32(p + kHeader + i * kNode + 4);
		if (id <= previous || id > kMaxId || !OutputType(type) || (R32(p)==5 && IsNewNode(type))) return false;
		previous = id;
	}
	if (OutputType(TypeOf(p, surface)) != Closure) return false;
	const unsigned displacement = DisplacementRoot(p);
	if (displacement == ~0u) return false;
	const unsigned volume = VolumeRoot(p);
	if (volume == ~0u) return false;
	const unsigned firstLink = kHeader + nodes * kNode;
	unsigned previousTarget = 0;
	for (unsigned i = 0; i < links; ++i)
	{
		const auto *link = p + firstLink + i * kLink;
		const unsigned from = R32(link), to = R32(link + 8), socket = R32(link + 12);
		if (!from || !to || from > kMaxId || to > kMaxId || from == to ||
				!socket || socket >= kSocketStride) return false;
		if(R32(p)==5 && TypeOf(p,to)==Principled && socket>10)return false;
		if(TypeOf(p,from)==DisplacementOutput)return false; // Only the shader output consumes it.
		if(TypeOf(p,from)==VolumeOutput)return false; // Only the shader output consumes it.
		const unsigned input = InputType(TypeOf(p, to), socket), target = Field(to, socket);
		const unsigned output = OutputType(TypeOf(p, from), R32(link + 4));
		const bool numeric = ((input == Scalar || input == Color3) && (output == Scalar || output == Color3)) ||
			(TypeOf(p, to) == VectorDisplacement && input == Color3 && output == Vector3); // Cycles converts vector -> colour
		if (!input || !output || (input != output && !numeric) || target <= previousTarget) return false;
		previousTarget = target; // Canonical order also rejects duplicate connected inputs.
	}
	bool done[kMaxId + 1]{}, reachable[kMaxId + 1]{};
	unsigned completed = 0;
	for (unsigned pass = 0; pass < nodes; ++pass)
	{
		bool progress = false;
		for (unsigned i = 0; i < nodes; ++i)
		{
			const unsigned id = R32(p + kHeader + i * kNode);
			if (done[id]) continue;
			bool ready = true;
			unsigned inputs = 0, closureInputs = 0;
			for (unsigned j = 0; j < links; ++j)
			{
				const auto *link = p + firstLink + j * kLink;
				if (R32(link + 8) == id)
				{
					++inputs; ready = ready && done[R32(link)];
					if (InputType(TypeOf(p, id), R32(link + 12)) == Closure) ++closureInputs;
				}
			}
			if (TypeOf(p, id) == AddClosure && inputs != 2) return false;
			if (TypeOf(p, id) == MixClosure && closureInputs != 2) return false;
			if (TypeOf(p, id) == VolumeOutput && closureInputs != 1) return false;
			if ((TypeOf(p, id) == RgbToBw || TypeOf(p, id) == RgbSplit) && inputs != 1) return false;
			if (ready) { done[id] = true; ++completed; progress = true; }
		}
		if (!progress) break;
	}
	if (completed != nodes) return false;
	reachable[surface] = true;
	if (displacement) reachable[displacement] = true;
	if (volume) reachable[volume] = true;
	for (unsigned pass = 0; pass < nodes; ++pass)
		for (unsigned j = 0; j < links; ++j)
		{
			const auto *link = p + firstLink + j * kLink;
			if (reachable[R32(link + 8)]) reachable[R32(link)] = true;
		}
	for (unsigned i = 0; i < nodes; ++i)
		if (!reachable[R32(p + kHeader + i * kNode)]) return false;
	return true;
}
inline bool ValidValue(const unsigned char *p, unsigned n)
{
	if (!p || n < kValueHeader || !R64(p) || R32(p + 12)) return false;
	const unsigned type = R32(p + 8), size = type == Scalar ? 4 : ((type == Color3 || type == Vector3) ? 12 : 0);
	if (type == Utf8)
	{
		if (n <= kValueHeader || n > kValueHeader + 32768 || p[n - 1]) return false;
		for (unsigned i = kValueHeader; i + 1 < n; ++i) if (!p[i]) return false;
		return true; // Decoder additionally checks UTF-8, including paths from untrusted IPC.
	}
	if (type == Word) return n == kValueHeader + 4;
 if(type==FloatTable) {
  if(n!=kValueHeader+kRampBytes)return false;
  for(unsigned i=kValueHeader;i<n;i+=4)if(!Finite(RF(p+i)))return false;
  return true;
 }
	if (!size || n != kValueHeader + size) return false;
	for (unsigned i = kValueHeader; i < n; i += 4)
		if (!Finite(RF(p + i))) return false;
	return true;
}
inline bool ValidParameter(unsigned type, unsigned socket, const unsigned char *p, unsigned n, U64 structure)
{
	if (!ValidValue(p, n) || R64(p) != structure || R32(p + 8) != ParameterType(type, socket)) return false;
 if(IsNewNode(type)) {
  if(type!=PrincipledExtended || socket>17)return ValidNewParameter(type,socket,p,n);
  type=Principled; // Original17 validation remains byte-compatible.
 }
	if (type == ImageTexture)
	{
		if (socket == 1) return true;
		const unsigned v = R32(p + kValueHeader);
		return socket == 2 ? v <= 4 : v <= (socket == 5 ? 4u : 3u); // colorspace 4 = ACEScg
	}
	if (ParameterType(type, socket) == Utf8) return true;
	if (ParameterType(type, socket) == Word)
	{
		const unsigned v = R32(p + kValueHeader);
		return type == NormalMap ? v <= (socket == 2 ? 2u : 1u) : v <= 1;
	}
	for (unsigned i = kValueHeader; i < n; i += 4)
	{
		const float f = RF(p + i);
		if (type == Mapping) { if (socket == 3 && f == 0) return false; continue; }
		if (type == NormalMap) { if (f < 0 || f > (socket == 5 ? 1.0f : 1.0e6f)) return false; continue; }
		if (type == Bump) { if (f > 1.0e6f || f < (socket == 4 ? -1.0e6f : 0.0f)) return false; continue; }
		if (type == ColorAdjust) { if (f < -1.0e9f || f > 1.0e9f) return false; continue; }
		if (type == MixColor) { if (socket == 1 && (f < 0 || f > 1)) return false; continue; }
		if (type == MixClosure || type == Transparent) { if (f < 0 || f > 1) return false; continue; }
		if (type == MaskMultiply) continue;
		if (type == Value) continue; // Explicit numeric node can hold negative values.
		if (type == Principled && socket==10) continue;
        // RGB primaries conversion can legitimately leave [0,1]. This is
        // scene-linear data, not a scalar weight. Cycles applies its own
        // closure-domain max/min (kernel/svm/closure.h); retain the RGB here.
        const bool linearRgb = (type == Principled && (socket == 1 || socket == 2 || socket == 12 || socket == 16)) ||
            (type == Diffuse && socket == 1) || (type == Emission && socket == 1) || type == Color;
        if (linearRgb) { if (f < -1.0e9f || f > 1.0e9f) return false; continue; }
		if (f < 0) return false;
		if (type == Principled)
		{
			if (socket == 5 || socket==14) { if (f < 1 || f > 100) return false; }
			else if (socket != 2 && socket != 9 && f > 1) return false;
		}
		if (type == Diffuse && f > 1) return false;
	}
	return true;
}
// Reuse the validated legacy material meaning. No new BSDF implementation.
// A caller provides 80 bytes; v1 Principled is 32, diffuse+emission+add is 80.
inline unsigned LegacyGraph(unsigned model, unsigned char *p)
{
	const unsigned nodes = model ? 1 : 3, links = model ? 0 : 2;
	const unsigned n = kHeader + nodes * kNode + links * kLink;
	memset(p, 0, n);
	W32(p, kVersion); W32(p + 4, nodes); W32(p + 8, links); W32(p + 12, model ? 1 : 3);
	W32(p + kHeader, 1); W32(p + kHeader + 4, model ? Principled : Diffuse);
	if (!model)
	{
		W32(p + kHeader + 8, 2); W32(p + kHeader + 12, Emission);
		W32(p + kHeader + 16, 3); W32(p + kHeader + 20, AddClosure);
		for (unsigned i = 0; i < 2; ++i)
		{
			auto *link = p + kHeader + 3 * kNode + i * kLink;
			W32(link, i + 1); W32(link + 8, 3); W32(link + 12, i + 1);
		}
	}
	W64(p + 16, StructureHash(p, n));
	return n;
}
inline unsigned ExtendedDefault(unsigned socket, unsigned char *p, U64 structure)
{
 const unsigned type=ParameterType(Principled,socket),bytes=(type==Color3||type==Vector3)?12:4;
 W64(p,structure);W32(p+8,type);W32(p+12,0);
 float v=socket==12||socket==16?1.0f:(socket==13?.03f:(socket==14?1.5f:(socket==17?.5f:0.0f)));
 for(unsigned i=0;i<bytes;i+=4)WF(p+kValueHeader+i,v);
 return kValueHeader+bytes;
}
// The old 52-byte record already has working-space color and combined emission.
inline unsigned LegacyParameter(const unsigned char *legacy, unsigned node, unsigned socket, unsigned char *p, U64 structure)
{
	if (socket>=10) return ExtendedDefault(socket,p,structure);
	const unsigned model = R32(legacy), type = model ? Principled : (node == 1 ? Diffuse : Emission);
	const unsigned valueType = ParameterType(type, socket), bytes = valueType == Color3 ? 12 : 4;
	W64(p, structure); W32(p + 8, valueType); W32(p + 12, 0);
	if ((model && socket == 9) || (!model && node == 2 && socket == 2)) WF(p + kValueHeader, 1);
	else
	{
		const unsigned offset = model ? (socket == 1 ? 4 : (socket == 2 ? 16 : 28 + (socket - 3) * 4)) : (node == 1 ? 4 : 16);
		memcpy(p + kValueHeader, legacy + offset, bytes);
	}
	return kValueHeader + bytes;
}
// Named extension gating is checked before every scene revision, as for LightDesc.
inline unsigned RequiredNodesLevel(const unsigned char *p,unsigned n)
{
 if(!p || n<delta::kHeader || R32(p+24)!=delta::kMagic)return 0;
 unsigned level=0,cursor=delta::kHeader;
 for(unsigned i=0;i<R32(p+56);++i) {
  if(cursor>n || n-cursor<delta::kOperation)return level;
  const unsigned kind=R32(p+cursor)&65535u,field=R32(p+cursor)>>16,bytes=R32(p+cursor+4);
  cursor+=delta::kOperation;if(bytes>n-cursor)return level;
  if(kind==delta::Material && field==kGraphField && bytes>=kHeader) {
   const unsigned nodes=R32(p+cursor+4);if(nodes>(bytes-kHeader)/kNode)return level;
   for(unsigned j=0;j<nodes;++j){const unsigned v=NodesLevel(R32(p+cursor+kHeader+j*kNode+4));if(v>level)level=v;}
  }
  cursor+=bytes;
 }
 return level;
}
inline bool RequiresNodesExtension(const unsigned char *p,unsigned n)
{
 if(!p || n<delta::kHeader || R32(p+24)!=delta::kMagic)return false;
 unsigned cursor=delta::kHeader;
 for(unsigned i=0;i<R32(p+56);++i) {
  if(cursor>n || n-cursor<delta::kOperation)return false;
  const unsigned kind=R32(p+cursor)&65535u,field=R32(p+cursor)>>16,bytes=R32(p+cursor+4);
  cursor+=delta::kOperation;if(bytes>n-cursor)return false;
  if(kind==delta::Material && field==kGraphField && bytes>=kHeader) {
   const unsigned nodes=R32(p+cursor+4);if(nodes>(bytes-kHeader)/kNode)return false;
   for(unsigned j=0;j<nodes;++j)if(IsNewNode(R32(p+cursor+kHeader+j*kNode+4)))return true;
  }
  cursor+=bytes;
 }
 return false;
}

}
