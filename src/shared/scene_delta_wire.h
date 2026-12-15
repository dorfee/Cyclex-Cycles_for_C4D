// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string.h>

// Explicit little-endian wire. No STL/SDK types or raw struct serialization.
namespace cinecycles::delta
{
using U64 = unsigned long long;
constexpr unsigned kFeature = 4096, kMagic = 0x324C4443;
constexpr unsigned kFeatureCamera = 1u << 23;
constexpr unsigned kFeatureUv = 1u << 13;
constexpr unsigned kFeatureObjectProperties = 1u << 15;
// Bit 16 belonged to retired material bindings v1. Never reuse it.
constexpr unsigned kFeatureParticle = 1u << 31;
namespace particle
{
constexpr unsigned kVersion = 1, kMaxCount = 1048576;
// A bounded share of the 1 GiB scene budget, checked before capture allocation.
constexpr U64 kMaxCaptureBytes = 64ull * 1024 * 1024;
enum Field : unsigned
{
    Present = 0, Position = 1, Radius = 2, Count = 3, Material = 4, Color = 5,
    Transform = 6, Visible = 7, Rays = 8, Holdout = 9, Mode = 10,
    RadiusScale = 11, Version = 12, PassId = 13, Terminator = 14, LightGroup = 15
};
inline bool SupportedMode(unsigned mode) { return mode <= 1; }
}
// Camera field 3 values; field 8 lens (40 B) and field 9 FOV shutter motion (pre, post; Final only).
namespace camera_lens
{
enum Projection : unsigned { Perspective = 0, Equirectangular = 1, Orthographic = 2, FisheyeEquidistant = 3,
    FisheyeEquisolid = 4, MirrorBall = 5, Cylindrical = 6, kMaxProjection = 6 };
constexpr unsigned kLensField = 8, kLensBytes = 40, kFovMotionField = 9;
// Lens floats: ortho scale (world units per viewplane unit), fisheye FOV (rad), fisheye lens (mm),
// latitude min/max, longitude min/max (rad), near/far clip (world units); u32 reserved 0.
}
// Object field 10 (G1 shared geometry): U64 id of the entity whose Mesh fields this object instances.
// Absent or own id = the object owns Mesh fields under its own id.
constexpr unsigned kInstanceField = 10;
// Object field 11: additional placements of the same object (mesh, properties), one matrix each.
// u32 version, u32 count, count * 48 bytes. An empty array removes them.
constexpr unsigned kArrayField = 11, kArrayVersion = 1, kMaxArray = 1000000;
// Light linking from the light's Project tab (Include/Exclude). Object field 12: receiver light set and
// blocker shadow set (U32 each, 0..63; 0 = default set, lit by every light). Light field 17: light set
// membership and shadow set membership (U64 each; bit s = the light reaches receiver/blocker set s;
// all ones = no linking). Cycles builds one light tree per used receiver set.
constexpr unsigned kLinkObjectField = 12, kLinkLightField = 17;
constexpr unsigned kUvField = 3, kUvVersion = 1, kUvHeader = 24;
constexpr unsigned kMaxUvMaps = 64, kMaxUvName = 1024;
// Mesh field 8: named per-corner attributes from Vertex Color / Vertex Map tags.
constexpr unsigned kAttributeField = 8, kAttributeVersion = 1, kAttributeHeader = 24;
constexpr unsigned kMaxAttributes = 64, kMaxAttributeName = 1024;
enum AttributeKind : unsigned { AttributeFloat = 1, AttributeColor = 2 };
// Worker alias of the first colour attribute (Color Attribute node with an empty name).
constexpr const char *kDefaultColorAttribute = "cinecycles_vertex_color";
inline unsigned AttributeComponents(unsigned kind) { return kind == AttributeColor ? 4u : (kind == AttributeFloat ? 1u : 0u); }
constexpr unsigned kLoad = 13, kUpdate = 14, kApplied = 15, kValidate = 16, kValidated = 17;
constexpr unsigned kHeader = 64, kOperation = 16;
constexpr unsigned kFull = 1, kInteractive = 2, kValidateFlag = 4;
// Final-render staging: a kFull|kPartial part is only stored by the worker; the part without kPartial completes the scene.
constexpr unsigned kPartial = 8;
enum Kind : unsigned
{
	Object = 1,
	Camera = 2,
	Material = 3,
	Light = 4,
	Mesh = 5,
	Settings = 6,
	Particle = 7,
	Curves = 8,
	Volumes = 9 // V2 VolumeDesc=1: NanoVDB grids of one Cinema volume source.
};
struct Key
{
	U64 id = 0;
	unsigned kind = 0, field = 0;
	bool operator==(const Key& b) const
	{
		return id == b.id && kind == b.kind && field == b.field;
	}
	bool operator<(const Key& b) const
	{
		return kind < b.kind || (kind == b.kind && (id < b.id || (id == b.id && field < b.field)));
	}
};
inline unsigned
R32(const unsigned char *p)
{
	return unsigned(p[0]) | (unsigned(p[1]) << 8) | (unsigned(p[2]) << 16) | (unsigned(p[3]) << 24);
}
inline U64
R64(const unsigned char *p)
{
	return R32(p) | (U64(R32(p + 4)) << 32);
}
inline void
W32(unsigned char *p, unsigned x)
{
	for (unsigned i = 0; i < 4; ++i)
		p[i] = (unsigned char)(x >> (8 * i));
}
inline void
W64(unsigned char *p, U64 x)
{
	W32(p, unsigned(x));
	W32(p + 4, unsigned(x >> 32));
}
inline float
RF(const unsigned char *p)
{
	unsigned bits = R32(p);
	float f;
	memcpy(&f, &bits, 4);
	return f;
}
inline void
WF(unsigned char *p, float f)
{
	unsigned bits;
	memcpy(&bits, &f, 4);
	W32(p, bits);
}
inline bool
Finite(float f, float bound = 1.0e9f)
{
	return f == f && f >= -bound && f <= bound;
}
#include "light_desc_wire.inc"
inline U64
Hash(const unsigned char *p, unsigned n, U64 h = 14695981039346656037ull)
{
	for (unsigned i = 0; i < n; ++i)
		h = (h ^ U64(p[i])) * 1099511628211ull;
	return h;
}
#include "curve_desc_wire.inc"
#include "volume_desc_wire.inc"
inline unsigned
ScalarSize(unsigned kind, unsigned field)
{
	if (field == 0)
		return kind >= Object && kind <= Volumes ? 4 : 0;
 if((kind==Curves||kind==Volumes)&&field==16)return 4; // extra::kGeometryField, light group hash
 if(kind==Curves)return field==curves::Material?8:(field==curves::Transform?48:(field==curves::Properties?16:0));
 if(kind==Volumes)return field==volumes::Material?8:(field==volumes::Transform?48:((field==volumes::Properties||field==volumes::Settings)?16:0));
	if (kind == Object)
		return field == 1 ? 48 : (field == kInstanceField || field == kLinkObjectField ? 8 : (field >= 2 && field <= 8 ? 4 : 0)); // 8: light group hash, 10: instance source, 12: light link sets
	if (kind == Camera)
		return field==1?48:((field==2||field==3)?4:(field==4?24:(field==5?20:((field==6||field==camera_lens::kFovMotionField)?8:(field==camera_lens::kLensField?camera_lens::kLensBytes:0)))));
	if (kind == Material)
		return field <= 9 ? ((field == 2 || field == 3) ? 12 : 4) : 0;
	if (kind == Light)
		return field == kLinkLightField ? 16 : (field == 16 ? 4 : (field <= 11 ? ((field == 1 || field == 2 || (field >= 5 && field <= 7)) ? 12 : 4) : 0)); // 16: light group hash, 17: link membership
	if (kind == Particle)
        return field == particle::Material ? 8 : (field == particle::Transform ? 48 :
            (field == particle::Terminator ? 8 :
            ((field == particle::Count || field == particle::LightGroup || (field >= particle::Visible && field <= particle::PassId)) ? 4 : 0)));
	if (kind == Settings)
		return field == 1 ? 4 : 0; // Clay override, authored materials retained.
	return 0;
}
inline bool
ValidScalar(Key key, const unsigned char *p, unsigned n)
{
	if (!key.id || !p || !n || n != ScalarSize(key.kind, key.field))
		return false;
	if (key.field == 0)
		return R32(p) <= 1;
 if(key.kind==Volumes&&key.field==volumes::Settings)return volumes::ValidSettings(p,n);
 if(key.kind==Volumes) // Same Material/Transform/Properties layout as Curves.
  return ValidScalar({key.id,Curves,key.field},p,n);
 if(key.kind==Curves) {
  if(key.field==16)return true; // light group hash
  if(key.field==curves::Material)return R64(p)!=0;
  if(key.field==curves::Transform)return ValidScalar({key.id,Object,1},p,n);
  if(key.field==curves::Properties)return R32(p)<=1&&R32(p+4)<=63&&R32(p+8)<=1&&R32(p+12)<=32767;
  return false;
 }
	if ((key.kind == Object && key.field == 2) || key.kind == Settings)
		return R32(p) <= 1;
	if (key.kind == Object && key.field >= 3)
	{
		if (key.field == 3) return R32(p) <= 63; // Portable ray categories, not Cycles bits.
		if (key.field == 4) return R32(p) <= 1; // Holdout.
		if (key.field == 5) return R32(p) <= 32767; // Pass index.
		if (key.field == 8) return true; // Light group hash, any value (0 = none).
		if (key.field == kInstanceField) return R64(p) != 0; // own id = owner, other id = instance of that owner
		if (key.field == kLinkObjectField) return R32(p) <= 63 && R32(p + 4) <= 63; // light link receiver/blocker set
		return Finite(RF(p)) && RF(p) >= 0 && RF(p) <= 1; // Terminator geometry/shading.
	}
	if(key.kind==Camera && key.field==4)
  return Finite(RF(p))&&Finite(RF(p+4))&&Finite(RF(p+8))&&Finite(RF(p+12))&&RF(p)<RF(p+4)&&RF(p+8)<RF(p+12)&&Finite(RF(p+16),1000)&&RF(p+16)>0&&R32(p+20)<=4;
	if(key.kind==Camera && key.field==5)
  return Finite(RF(p))&&RF(p)>0&&Finite(RF(p+4))&&RF(p+4)>=0&&(R32(p+8)==0||(R32(p+8)>=3&&R32(p+8)<=128))&&Finite(RF(p+12))&&Finite(RF(p+16),1000)&&RF(p+16)>0;
	if(key.kind==Camera && key.field==6)return Finite(RF(p))&&RF(p)>0&&Finite(RF(p+4))&&RF(p+4)>0;
 if(key.kind==Camera && key.field==camera_lens::kFovMotionField)return Finite(RF(p))&&RF(p)>0&&RF(p)<3.14159265f&&Finite(RF(p+4))&&RF(p+4)>0&&RF(p+4)<3.14159265f;
 if(key.kind==Camera && key.field==camera_lens::kLensField)
 {
  for(unsigned i=0;i<36;i+=4)if(!Finite(RF(p+i)))return false;
  return RF(p)>0 && RF(p+4)>0 && RF(p+4)<=6.2832f && RF(p+8)>0 &&
   RF(p+12)>=-1.5708f && RF(p+12)<RF(p+16) && RF(p+16)<=1.5708f && RF(p+20)>=-6.2832f && RF(p+20)<RF(p+24) && RF(p+24)<=6.2832f &&
   RF(p+28)>0 && RF(p+32)>RF(p+28) && R32(p+36)==0;
 }
	if (key.kind == Camera && key.field == 3)
		return R32(p) <= camera_lens::kMaxProjection;
	if (key.kind == Material && key.field == 1)
		return R32(p) <= 1;
	if (key.kind == Light && key.field == 16)
		return true; // Light group hash, any value (0 = none).
	if (key.kind == Light && key.field == kLinkLightField)
		return true; // Light/shadow set membership masks, any value (all ones = no linking).
	if (key.kind == Light && (key.field == 4 || key.field == 11))
		return R32(p) <= (key.field == 4 ? unsigned(lighting::Dome) : 1u);
	if (key.kind == Particle)
    {
        switch (key.field)
        {
            case particle::Count: return R32(p) > 0 && R32(p) <= particle::kMaxCount;
            case particle::Material: return R64(p) != 0;
            case particle::Transform: return ValidScalar({key.id, Object, 1}, p, n);
            case particle::Visible: case particle::Holdout: return R32(p) <= 1;
            case particle::Rays: return R32(p) <= 63;
            case particle::Mode: return particle::SupportedMode(R32(p));
            case particle::RadiusScale: return Finite(RF(p)) && RF(p) >= 0.001f && RF(p) <= 100;
            case particle::Version: return R32(p) == particle::kVersion;
            case particle::PassId: return R32(p) <= 32767;
            case particle::LightGroup: return true;
            case particle::Terminator:
                return Finite(RF(p)) && RF(p) >= 0 && RF(p) <= 1 &&
                    Finite(RF(p+4)) && RF(p+4) >= 0 && RF(p+4) <= 1;
            default: return false;
        }
    }
	for (unsigned i = 0; i < n; i += 4)
		if (!Finite(RF(p + i)))
			return false;
	if ((key.kind == Camera || key.kind == Object) && key.field == 1)
	{ /* matrix validation exists below */ }
	if (key.kind == Camera && key.field == 2)
		return RF(p) > 0 && RF(p) < 3.14159265f;
	if (key.kind == Material)
	{
		if (key.field >= 4)
			return RF(p) >= (key.field == 6 ? 1.0f : 0.0f) && RF(p) <= (key.field == 6 ? 100.0f : 1.0f);
		for (unsigned i = 0; i < n; i += 4)
			if (RF(p + i) < 0 || (key.field == 2 && RF(p + i) > 1))
				return false;
	}
	if (key.kind == Light)
	{
		if (key.field == 2)
			for (unsigned i = 0; i < n; i += 4)
				if (RF(p + i) < 0)
					return false;
		if (key.field == 3 || key.field >= 8)
			return RF(p) >= 0;
	}
	if ((key.kind == Camera || key.kind == Object) && key.field == 1)
	{
		const double det =
			double(RF(p)) * (double(RF(p + 20)) * RF(p + 40) - double(RF(p + 24)) * RF(p + 36)) -
			double(RF(p + 4)) * (double(RF(p + 16)) * RF(p + 40) - double(RF(p + 24)) * RF(p + 32)) +
			double(RF(p + 8)) * (double(RF(p + 16)) * RF(p + 36) - double(RF(p + 20)) * RF(p + 32));
		return det > 1.0e-12 || det < -1.0e-12;
	}
	return true;
}
// Mesh: point_count, triangle_count, topology hash, positions, indices, shading.
// Shading: material ID u64, smooth u32, three Float32 corner normals (48 bytes).
inline bool
MeshLayout(const unsigned char *p, unsigned n, unsigned& points, unsigned& faces)
{
	if (!p || n < 16)
		return false;
	points = R32(p);
	faces = R32(p + 4);
	return points >= 3 && faces && U64(16) + U64(points) * 12 + U64(faces) * 60 == n;
}
inline bool
ValidArray(const unsigned char *p, unsigned n)
{
	if (!p || n < 8 || R32(p) != kArrayVersion || R32(p + 4) > kMaxArray || n != 8 + R32(p + 4) * 48)
		return false;
	for (unsigned i = 8; i < n; i += 48)
		if (!ValidScalar({ 1, Object, 1 }, p + i, 48))
			return false;
	return true;
}
inline bool
ValidMesh(const unsigned char *p, unsigned n)
{
	unsigned points = 0, faces = 0;
	if (!MeshLayout(p, n, points, faces))
		return false;
	for (unsigned i = 0; i < points * 3; ++i)
		if (!Finite(RF(p + 16 + i * 4)))
			return false;
	const unsigned indices = 16 + points * 12, shading = indices + faces * 12;
	if (R64(p + 8) != Hash(p + indices, faces * 12, Hash(p, 8)))
		return false;
	for (unsigned i = 0; i < faces; ++i)
	{
		for (unsigned j = 0; j < 3; ++j)
			if (R32(p + indices + i * 12 + j * 4) >= points)
				return false;
		const unsigned char *s = p + shading + i * 48;
		if (!R64(s) || R32(s + 8) > 1)
			return false;
		for (unsigned j = 0; j < 9; ++j)
			if (!Finite(RF(s + 12 + j * 4), 2))
				return false;
		if (R32(s + 8))
			for (unsigned j = 0; j < 3; ++j)
			{
				float x = RF(s + 12 + j * 12), y = RF(s + 16 + j * 12), z = RF(s + 20 + j * 12);
				float length = x * x + y * y + z * z;
				if (!(length > 0.9f && length < 1.1f))
					return false;
			}
	}
	return true;
}

// Mesh field 3, absolute replacement. Header: version, triangles, topology u64,
// map_count, reserved. Each map: UVW-tag ordinal, name_bytes, UTF-8 name (no NUL),
// then triangle_count * 3 Float2 corners. No positions/indices in this field.
inline bool
ValidUv(const unsigned char *p, unsigned n)
{
	if (!p || n < kUvHeader || R32(p) != kUvVersion || !R32(p + 4) ||
			R32(p + 16) > kMaxUvMaps || R32(p + 20))
		return false;
	const U64 coordinateBytes = U64(R32(p + 4)) * 24;
	unsigned cursor = kUvHeader, previous = 0;
	for (unsigned map = 0; map < R32(p + 16); ++map)
	{
		if (n - cursor < 8)
			return false;
		const unsigned ordinal = R32(p + cursor), nameBytes = R32(p + cursor + 4);
		cursor += 8;
		if (ordinal >= kMaxUvMaps || (map && ordinal <= previous) || nameBytes > kMaxUvName ||
				nameBytes > n - cursor || coordinateBytes > U64(n - cursor - nameBytes))
			return false;
		for (unsigned j = 0; j < nameBytes; ++j)
			if (!p[cursor + j])
				return false;
		cursor += nameBytes;
		for (U64 j = 0; j < coordinateBytes; j += 4)
			if (!Finite(RF(p + cursor + unsigned(j))))
				return false;
		cursor += unsigned(coordinateBytes);
		previous = ordinal;
	}
	return cursor == n;
}

// Mesh field 8, absolute replacement. Header: version, triangles, topology u64,
// attribute_count, reserved 0. Each attribute: kind (AttributeKind), name_bytes,
// non-empty UTF-8 name (no NUL, unique per mesh), then triangles * 3 corners of
// 1 (float) or 4 (RGBA) Float32. A count of 0 retires previously sent attributes.
inline bool
ValidAttributes(const unsigned char *p, unsigned n)
{
	if (!p || n < kAttributeHeader || R32(p) != kAttributeVersion || !R32(p + 4) ||
			R32(p + 16) > kMaxAttributes || R32(p + 20))
		return false;
	const U64 corners = U64(R32(p + 4)) * 3;
	unsigned cursor = kAttributeHeader;
	for (unsigned a = 0; a < R32(p + 16); ++a)
	{
		if (n - cursor < 8)
			return false;
		const unsigned components = AttributeComponents(R32(p + cursor)), nameBytes = R32(p + cursor + 4);
		cursor += 8;
		const U64 valueBytes = corners * components * 4;
		if (!components || !nameBytes || nameBytes > kMaxAttributeName || nameBytes > n - cursor ||
				valueBytes > U64(n - cursor - nameBytes))
			return false;
		for (unsigned j = 0; j < nameBytes; ++j)
			if (!p[cursor + j])
				return false;
		for (unsigned b = kAttributeHeader; b < cursor - 8;)
		{
			// Unique names: compare with every earlier record.
			const unsigned previousComponents = AttributeComponents(R32(p + b)), previousBytes = R32(p + b + 4);
			if (previousBytes == nameBytes && !memcmp(p + b + 8, p + cursor, nameBytes))
				return false;
			b += 8 + previousBytes + unsigned(corners * previousComponents * 4);
		}
		cursor += nameBytes;
		for (U64 j = 0; j < valueBytes; j += 4)
			if (!Finite(RF(p + cursor + unsigned(j))))
				return false;
		cursor += unsigned(valueBytes);
	}
	return cursor == n;
}
inline bool RequiresCurves(const unsigned char* p,unsigned n)
{
 if(!p||n<kHeader||R32(p+24)!=kMagic)return false;
 unsigned cursor=kHeader;
 for(unsigned i=0;i<R32(p+56);++i){
  if(cursor>n||n-cursor<kOperation)return false;
  const unsigned kind=R32(p+cursor)&65535u,bytes=R32(p+cursor+4);cursor+=kOperation;
  if(bytes>n-cursor)return false;if(kind==Curves)return true;cursor+=bytes;
 }return false;
}
inline bool RequiresVolumes(const unsigned char* p,unsigned n)
{
 if(!p||n<kHeader||R32(p+24)!=kMagic)return false;
 unsigned cursor=kHeader;
 for(unsigned i=0;i<R32(p+56);++i){
  if(cursor>n||n-cursor<kOperation)return false;
  const unsigned kind=R32(p+cursor)&65535u,bytes=R32(p+cursor+4);cursor+=kOperation;
  if(bytes>n-cursor)return false;if(kind==Volumes)return true;cursor+=bytes;
 }return false;
}
inline bool RequiresLightDesc(const unsigned char *p,unsigned n)
{
 if(!p || n<kHeader || R32(p+24)!=kMagic)return false;
 unsigned cursor=kHeader;
 for(unsigned i=0;i<R32(p+56);++i)
 {
  if(cursor>n || n-cursor<kOperation)return false;
  const unsigned kind=R32(p+cursor)&65535u,field=R32(p+cursor)>>16,bytes=R32(p+cursor+4);
  cursor+=kOperation;if(bytes>n-cursor)return false;
  if(kind==Light && (field>=lighting::kField || (field==4 && bytes==4 && R32(p+cursor)>2)))return true;
  cursor+=bytes;
 }
 return false;
}
// A persistent session offers the capability up front; a scene without particles
// remains compatible with an older worker. Check later revisions as well.
inline bool RequiresParticles(const unsigned char *p, unsigned n)
{
    if (!p || n < kHeader || R32(p+24) != kMagic) return false;
    unsigned cursor = kHeader;
    for (unsigned i = 0; i < R32(p+56); ++i)
    {
        if (cursor > n || n-cursor < kOperation) return false;
        const unsigned kind = R32(p+cursor) & 65535u, field = R32(p+cursor) >> 16;
        const unsigned bytes = R32(p+cursor+4);
        cursor += kOperation;
        if (bytes > n-cursor) return false;
        if (kind == Particle) return true;
        // New particle attribute nodes are also gated (IDs 19 and 20).
        if (kind == Material && field == 10 && bytes >= 24)
        {
            const unsigned nodes = R32(p+cursor+4);
            if (nodes > (bytes-24)/8) return false;
            for (unsigned j = 0; j < nodes; ++j)
            {
                const unsigned type = R32(p+cursor+24+j*8+4);
                if (type >= 19 && type <= 21) return true;
            }
        }
        cursor += bytes;
    }
    return false;
}

}
