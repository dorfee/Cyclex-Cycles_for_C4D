// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Worker/test side only. Never included by the SDK plugin.
#include "shared/scene_delta_wire.h"
#include "shared/render_settings.h"
#include "shared/material_graph_wire.h"
#include "shared/material_binding_wire.h"
#include "shared/subdivision_wire.h"
#include "shared/scene_limits.h"
#include "shared/protocol_v1.h"
#include "shared/gpu_backend.h"
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include <cstring>

namespace cinecycles::delta
{
using Bytes = std::vector<unsigned char>;
using Value = std::shared_ptr<const Bytes>;
struct Operation
{
	Key key;
	Value value;
};
struct Transaction
{
	U64 render = 0, epoch = 0, base = 0, scene = 0;
	unsigned width = 0, height = 0, samples = 0, device = 0, flags = 0;
	std::vector<Operation> operations;
};
inline bool
Decode(const unsigned char *p, unsigned size, Transaction& output, std::string& error,
		bool allowUv = true, bool allowMaterialGraph = true, bool allowObjectProperties = true,
		bool allowBindings = true, bool allowImages = true, bool allowParticle = false, bool allowLights = false)
{
	auto fail = [&](const char *why)
	{
		error = why;
		return false;
	};
	if (!p || size < kHeader || size > scene_limits::kMaxSnapshotBytes || R32(p + 24) != kMagic ||
			R32(p + 60) || (R32(p + 28) & ~15u))
		return fail("Invalid delta header");
	Transaction t;
	t.render = R64(p);
	t.width = R32(p + 8);
	t.height = R32(p + 12);
	t.samples = R32(p + 16);
	t.device = R32(p + 20);
	t.flags = R32(p + 28);
	t.epoch = R64(p + 32);
	t.base = R64(p + 40);
	t.scene = R64(p + 48);
	if (!t.render || !t.epoch || !t.scene || !t.width || !t.height || U64(t.width) * t.height > 16777216 ||
			!t.samples || t.samples > 1048576 || t.device > cinecycles::backend::kMetal)
		return fail("Invalid render/epoch/settings");
	const unsigned count = R32(p + 56);
	if (count > (size - kHeader) / kOperation)
		return fail("Invalid operation count");
	unsigned cursor = kHeader;
	std::set<Key> keys;
	for (unsigned i = 0; i < count; ++i)
	{
		if (size - cursor < kOperation)
			return fail("Truncated operation");
		Key key{ R64(p + cursor + 8), R32(p + cursor) & 65535u, R32(p + cursor) >> 16 };
		const unsigned n = R32(p + cursor + 4);
		cursor += kOperation;
	if (!key.id || key.kind < Object || key.kind > Volumes || n > size - cursor || !keys.insert(key).second)
		return fail("Invalid or duplicate field");
	if (!allowObjectProperties && key.kind == Object && key.field >= 3)
		return fail("Object properties not negotiated");
	if (!allowParticle && key.kind == Particle)
		return fail("Particle fields not negotiated");
        if(key.kind==Object && key.field==kArrayField)
        {if(!ValidArray(p+cursor,n))return fail("Invalid object instance array");}
        else if(motion::IsField(key.kind,key.field))
        {if(!motion::Valid(key.kind,p+cursor,n))return fail("Invalid motion samples");}
        else if(key.kind==Light && (key.field>=lighting::kField || (key.field==4 && n==4 && R32(p+cursor)>2)))
        {
            if(!allowLights)return fail("LightDesc v1 not negotiated");
            if(key.field==lighting::kField){if(!lighting::Valid(p+cursor,n))return fail("Invalid LightDesc v1");}
            else if(key.field==lighting::kImage || key.field==lighting::kIes)
            {
                if(!lighting::ValidPath(p+cursor,n) || !protocol::IsValidUtf8(std::span<const std::byte>(reinterpret_cast<const std::byte*>(p+cursor),n-1)))return fail("Invalid light resource path");
            }
            else if(key.field==lighting::kSky){if(!lighting::ValidSky(p+cursor,n))return fail("Invalid light sky");}
            else if(!ValidScalar(key,p+cursor,n))return fail("Invalid extended light type/field");
        }
        else if (key.kind == Settings && key.field == render::kSettingsField)
        {render::Settings settings;if(!render::Decode(p+cursor,n,settings)){error="Invalid renderer settings";return false;}}
        else if (key.kind == Settings && key.field == render::kJobField)
        {render::Job job;if(!render::Decode(p+cursor,n,job)){error="Invalid render window/job";return false;}}
        else if (key.kind == Settings && key.field == render::kIprPassesField)
        {if(!render::ValidIprPasses(p+cursor,n)){error="Invalid IPR AOV mask";return false;}}
        else if (key.kind == Settings && key.field == extra::kField)
        {extra::Spec spec;if(!extra::Decode(p+cursor,n,spec)){error="Invalid light group / puzzle matte pass set";return false;}}
        else if(key.kind==Curves) {
            if(key.field==curves::Geometry) {if(!curves::Valid(p+cursor,n))return fail("Invalid CurveDesc geometry");}
            else if(!ValidScalar(key,p+cursor,n))return fail("Invalid CurveDesc scalar/transform/properties");
        }
        else if(key.kind==Volumes) {
            if(key.field==volumes::Geometry) {if(!volumes::Valid(p+cursor,n))return fail("Invalid VolumeDesc grids");}
            else if(!ValidScalar(key,p+cursor,n))return fail("Invalid VolumeDesc scalar/transform/properties");
        }
		else if (key.kind == Particle)
        {
            if (ScalarSize(Particle, key.field))
            {
                if (!ValidScalar(key, p+cursor, n)) return fail("Invalid particle scalar/version/mode");
            }
            else
            {
                const unsigned stride = key.field == particle::Position ? 12 :
                    (key.field == particle::Radius ? 4 : (key.field == particle::Color ? 16 : 0));
                if (!stride || !n || n % stride || n/stride > particle::kMaxCount)
                    return fail("Invalid particle array layout/count");
                for (unsigned offset = 0; offset < n; offset += 4)
                {
                    const float value = RF(p+cursor+offset);
                    if (!Finite(value) || (key.field == particle::Radius && value < 0) ||
                        (key.field == particle::Color && (value < 0 || (offset%16 == 12 && value > 1))))
                        return fail("Invalid particle array value");
                }
            }
        } else if (key.kind == Mesh && key.field == 1)
		{
			if (!ValidMesh(p + cursor, n))
				return fail("Invalid full mesh");
		}
		else if (key.kind == Mesh && key.field == subdivision::kField)
		{
			if (!subdivision::Valid(p + cursor, n))
				return fail("Invalid subdivision descriptor");
		}
		else if (key.kind == Mesh && key.field == 2)
		{
			if (n < 24)
				return fail("Truncated mesh ranges");
		}
		else if (key.kind == Mesh && key.field == kUvField)
		{
			if (!allowUv || !ValidUv(p + cursor, n))
				return fail("Invalid or unnegotiated UV attributes");
			unsigned uvCursor = kUvHeader;
			for (unsigned map = 0; map < R32(p + cursor + 16); ++map)
			{
				const unsigned nameBytes = R32(p + cursor + uvCursor + 4);
				uvCursor += 8;
				if (!protocol::IsValidUtf8(std::span<const std::byte>(
							reinterpret_cast<const std::byte *>(p + cursor + uvCursor), nameBytes)))
					return fail("Invalid UTF-8 UV name");
				uvCursor += nameBytes + R32(p + cursor + 4) * 24;
			}
		}
		else if (key.kind == Mesh && key.field == kAttributeField)
		{
			if (!ValidAttributes(p + cursor, n))
				return fail("Invalid mesh attributes");
			unsigned attributeCursor = kAttributeHeader;
			for (unsigned a = 0; a < R32(p + cursor + 16); ++a)
			{
				const unsigned components = AttributeComponents(R32(p + cursor + attributeCursor)), nameBytes = R32(p + cursor + attributeCursor + 4);
				attributeCursor += 8;
				if (!protocol::IsValidUtf8(std::span<const std::byte>(
							reinterpret_cast<const std::byte *>(p + cursor + attributeCursor), nameBytes)))
					return fail("Invalid UTF-8 attribute name");
				attributeCursor += nameBytes + R32(p + cursor + 4) * 3 * components * 4;
			}
		}
		else if (key.kind == Mesh && (key.field == binding::kMapField || key.field == binding::kMetaField))
		{
			if (!allowBindings || !(key.field == binding::kMapField ? binding::ValidMap(p + cursor, n) : binding::ValidMeta(p + cursor, n)))
				return fail("Invalid or unnegotiated material bindings");
		}
		else if (key.kind == Material && key.field == material::kGraphField)
		{
            if (n >= material::kHeader && R32(p+cursor+4) <= (n-material::kHeader)/material::kNode)
                for (unsigned j = 0; j < R32(p+cursor+4); ++j)
                    if (R32(p+cursor+material::kHeader+j*material::kNode+4) == material::ParticleUserData)
                        return fail("Particle User Data is not implemented: typed channels and defaults are unavailable");
			if (!allowMaterialGraph || !material::ValidGraph(p + cursor, n) ||
					(!allowImages && material::HasImages(p + cursor)))
				return fail("Invalid or unnegotiated MaterialDesc structure");
            if (!allowParticle)
                for (unsigned j = 0; j < R32(p+cursor+4); ++j)
                    if (const unsigned type=R32(p+cursor+material::kHeader+j*material::kNode+4);
                        type==material::ParticleColor || type==material::ParticleAlpha || type==material::ParticleUserData)
                        return fail("Particle material nodes not negotiated");
		}
		else if (key.kind == Material && material::IsSocketField(key.field))
		{
			if (!allowMaterialGraph || !material::ValidValue(p + cursor, n))
				return fail("Invalid or unnegotiated material socket");
			if (R32(p + cursor + 8) == material::Utf8 &&
					(!allowImages || !protocol::IsValidUtf8(std::span<const std::byte>(
						reinterpret_cast<const std::byte *>(p + cursor + material::kValueHeader), n - material::kValueHeader - 1))))
				return fail("Invalid or unnegotiated UTF-8 material path");
			if (!allowImages && R32(p + cursor + 8) == material::Word)
				return fail("Image parameters not negotiated");
		}
		else if (!ValidScalar(key, p + cursor, n))
		{
			error = "Invalid parameter: kind=" + std::to_string(key.kind) + " id=" +
				std::to_string(key.id) + " field=" + std::to_string(key.field);
			if (n == ScalarSize(key.kind, key.field) && n && key.field != 0)
				for (unsigned offset = 0; offset < n; offset += 4)
					error += " " + std::to_string(RF(p + cursor + offset));
			return false;
		}
		t.operations.push_back({ key, std::make_shared<const Bytes>(p + cursor, p + cursor + n) });
		cursor += n;
	}
	if (cursor != size)
		return fail("Trailing bytes");
	// Cross-field checks belong to the merged candidate, never a partial delta.
	output = std::move(t);
	return true;
}

// ACK state is a COW model: a camera transaction never copies a mesh.
struct Model
{
	U64 epoch = 0, revision = 0, render = 0;
	std::map<Key, Value> fields;
	bool cameraOnly = false; // Produced by a delta without any field outside Camera.
	const Bytes *Get(unsigned kind, U64 id, unsigned field) const
	{
		auto it = fields.find({ id, kind, field });
		return it == fields.end() ? nullptr : it->second.get();
	}
	bool Present(unsigned kind, U64 id) const
	{
		const auto *v = Get(kind, id, 0);
		return v && R32(v->data()) == 1;
	}
	bool PatchMesh(U64 id, const Bytes& patch, std::string& error)
	{
		const Bytes *original = Get(Mesh, id, 1);
		unsigned points = 0, faces = 0;
		if (!original || !MeshLayout(original->data(), unsigned(original->size()), points, faces) ||
				patch.size() < 24 || R64(patch.data()) != R64(original->data() + 8) ||
				R32(patch.data() + 8) != points || R32(patch.data() + 12) != faces || R32(patch.data() + 20))
		{
			error = "Stale mesh topology";
			return false;
		}
		Bytes updated = *original;
		unsigned cursor = 24, previousArray = 0, previousEnd = 0;
		const unsigned count = R32(patch.data() + 16);
		if (count > (patch.size() - 24) / 12)
		{
			error = "Invalid range count";
			return false;
		}
		for (unsigned i = 0; i < count; ++i)
		{
			if (patch.size() - cursor < 12)
			{
				error = "Truncated range";
				return false;
			}
			const unsigned array = R32(patch.data() + cursor), start = R32(patch.data() + cursor + 4),
										 n = R32(patch.data() + cursor + 8);
			cursor += 12;
			const unsigned limit = array == 0 ? points : faces, stride = array == 0 ? 12 : 48;
			if (array > 1 || !n || start > limit || n > limit - start || U64(n) * stride > patch.size() - cursor ||
					(i && (array < previousArray || (array == previousArray && start < previousEnd))))
			{
				error = "Invalid/overlapping ranges";
				return false;
			}
			const unsigned offset = array == 0 ? 16 : 16 + points * 12 + faces * 12;
			std::memcpy(updated.data() + offset + start * stride, patch.data() + cursor, size_t(n) * stride);
			cursor += n * stride;
			previousArray = array;
			previousEnd = start + n;
		}
		if (cursor != patch.size() || !ValidMesh(updated.data(), unsigned(updated.size())))
		{
			error = "Invalid patched mesh";
			return false;
		}
		fields[{ id, Mesh, 1 }] = std::make_shared<const Bytes>(std::move(updated));
		return true;
	}
	bool Validate(std::string& error, const Model *previous = nullptr) const
	{
		if (!Present(Camera, 1) || !Get(Camera, 1, 1) || !Get(Camera, 1, 2) || !Get(Camera, 1, 3))
		{
			error = "Camera incomplete";
			return false;
		}
        U64 particleBytes = 0,curveBytes=0,volumeBytes=0;
		if ((Get(Camera,1,4)||Get(Camera,1,5)||Get(Camera,1,6)) && (!Get(Camera,1,4)||!Get(Camera,1,5)||!Get(Camera,1,6)))
  { error="Extended camera incomplete";return false; }
		// Everything else is the already accepted state of the base revision.
		if (previous && cameraOnly)
			return true;
  for (const auto& [key, value] : fields)
  {
   if (key.kind == Object && key.field == 0 && R32(value->data()))
			{
				// G1: an instance object uses the Mesh fields of its owner (no chains, owner present).
				U64 source = key.id;
				if (const auto *instance = Get(Object, key.id, kInstanceField)) source = R64(instance->data());
				if (source != key.id)
				{
					const auto *owner = Get(Object, source, kInstanceField);
					if (!Present(Object, source) || (owner && R64(owner->data()) != source))
					{
						error = "Instance source object missing or itself an instance";
						return false;
					}
				}
				const auto *mesh = Get(Mesh, source, 1);
				if (!mesh || !Get(Object, key.id, 1) || !Get(Object, key.id, 2))
				{
					error = "Object incomplete";
					return false;
				}
				bool properties = false;
				for (unsigned f = 3; f <= 7; ++f) properties = properties || Get(Object, key.id, f) != nullptr;
				if (properties)
					for (unsigned f = 3; f <= 7; ++f)
						if (!Get(Object, key.id, f))
						{
							error = "Incomplete object properties";
							return false;
						}
				// The shared mesh, its UVs and bindings are checked once, with the owner (present, see above).
				if (source != key.id)
					continue;
				unsigned points = 0, faces = 0;
				if (!MeshLayout(mesh->data(), unsigned(mesh->size()), points, faces))
				{
					error = "Invalid mesh layout";
					return false;
				}
				const unsigned offset = 16 + points * 12 + faces * 12;
				if (const auto *uv = Get(Mesh, source, kUvField))
					if ((!(previous && previous->Get(Mesh, source, kUvField) == uv) && !ValidUv(uv->data(), unsigned(uv->size()))) || R32(uv->data() + 4) != faces ||
							R64(uv->data() + 8) != R64(mesh->data() + 8))
					{
						error = "Stale UV topology/domain";
						return false;
					}
				if (const auto *attributes = Get(Mesh, source, kAttributeField))
					if (R32(attributes->data() + 4) != faces || R64(attributes->data() + 8) != R64(mesh->data() + 8))
					{
						error = "Stale mesh attribute topology/domain";
						return false;
					}
				if (const auto *subd = Get(Mesh, source, subdivision::kField))
					if (subdivision::Enabled(subd->data()) && R32(subd->data() + 4) != faces)
					{
						error = "Stale subdivision triangle map";
						return false;
					}
				const auto *map = Get(Mesh, source, binding::kMapField);
				const auto *meta = Get(Mesh, source, binding::kMetaField);
				if (map || meta)
				{
					const bool checkedMap = previous && previous->Get(Mesh, source, binding::kMapField) == map;
					const bool checkedMeta = previous && previous->Get(Mesh, source, binding::kMetaField) == meta;
					if (!map || !meta || (!checkedMap && !binding::ValidMap(map->data(), unsigned(map->size()))) ||
							(!checkedMeta && !binding::ValidMeta(meta->data(), unsigned(meta->size()))) ||
							R32(map->data() + 4) != faces || R64(map->data() + 8) != R64(mesh->data() + 8) ||
							!binding::Compatible(map->data(), meta->data()))
					{
						error = "Incomplete or stale material bindings";
						return false;
					}
					const auto *uv = Get(Mesh, source, kUvField);
					for (unsigned slot = 0; slot < R32(map->data() + 16); ++slot)
					{
						const unsigned ordinal = R32(binding::Record(meta->data(), slot) + 8);
						// Separate messages: a missing material and a missing UV set have
						// different causes on the capture side.
						if (!Present(Material, R64(binding::Slot(map->data(), slot) + 8)))
						{
							error = "Unknown binding material: mesh=" + std::to_string(key.id) + " slot=" + std::to_string(slot) +
								" material=" + std::to_string(R64(binding::Slot(map->data(), slot) + 8)) + " is not in the scene";
							return false;
						}
						if (ordinal != binding::kNoUv && (!uv || !binding::HasUv(uv->data(), ordinal)))
						{
							error = std::string("Unknown binding UV map: mesh=") + std::to_string(key.id) + " slot=" + std::to_string(slot) +
								" uv=" + std::to_string(ordinal) + (uv ? " is not in the mesh UV field" : " but the mesh has no UV field");
							return false;
						}
					}
				}
				// New assignment map supersedes legacy material IDs in Mesh field 1.
				for (unsigned i = 0; !map && i < faces; ++i)
					if (!Present(Material, R64(mesh->data() + offset + i * 48)))
					{
						error = "Unknown material binding";
						return false;
					}
			}
            if(key.kind==Curves && key.field==0 && R32(value->data())) {
                for(unsigned field=1;field<=curves::Properties;++field)if(!Get(Curves,key.id,field))
                    {error="Incomplete CurveDesc";return false;}
                const auto* geometry=Get(Curves,key.id,curves::Geometry);
                const auto* binding=Get(Curves,key.id,curves::Material);
                const bool sameGeometry=previous&&previous->Get(Curves,key.id,curves::Geometry)==geometry;
                if((!sameGeometry&&!curves::Valid(geometry->data(),unsigned(geometry->size())))||
                   !ValidScalar({key.id,Curves,curves::Material},binding->data(),unsigned(binding->size()))||
                   !Present(Material,R64(Get(Curves,key.id,curves::Material)->data())))
                    {error="Invalid curve geometry/material";return false;}
                for(unsigned field=curves::Transform;field<=curves::Properties;++field) {
                    const auto* v=Get(Curves,key.id,field);
                    if(!ValidScalar({key.id,Curves,field},v->data(),unsigned(v->size())))
                        {error="Invalid retained curve properties/transform";return false;}
                }
                // Image/UV/Normal materials are allowed: the worker builds a per-curve binding
                // variant (root UV; missing UV -> magenta + diagnostic), see worker/curve_scene.inc.
                curveBytes+=geometry->size();if(curveBytes>curves::kBudget){error="Curve payload exceeds 512 MiB";return false;}
            }
            if(key.kind==Volumes && key.field==0 && R32(value->data())) {
                for(unsigned field=1;field<=volumes::Settings;++field)if(!Get(Volumes,key.id,field))
                    {error="Incomplete VolumeDesc";return false;}
                const auto* geometry=Get(Volumes,key.id,volumes::Geometry);
                const auto* binding=Get(Volumes,key.id,volumes::Material);
                const bool sameGeometry=previous&&previous->Get(Volumes,key.id,volumes::Geometry)==geometry;
                if((!sameGeometry&&!volumes::Valid(geometry->data(),unsigned(geometry->size())))||
                   !ValidScalar({key.id,Volumes,volumes::Material},binding->data(),unsigned(binding->size()))||
                   !Present(Material,R64(binding->data())))
                    {error="Invalid volume grids/material";return false;}
                for(unsigned field=volumes::Transform;field<=volumes::Settings;++field) {
                    const auto* v=Get(Volumes,key.id,field);
                    if(!ValidScalar({key.id,Volumes,field},v->data(),unsigned(v->size())))
                        {error="Invalid retained volume properties/transform";return false;}
                }
                volumeBytes+=geometry->size();if(volumeBytes>volumes::kBudget){error="Volume grids exceed 256 MiB";return false;}
            }
            if (key.kind == Particle && key.field == 0 && R32(value->data()))
            {
                // Validate retained arrays too: a count-only delta must not ACK
                // stale optional channels and expose an out-of-bounds worker read.
                for (unsigned field = 1; field <= particle::Terminator; ++field)
                    if (!Get(Particle, key.id, field))
                    { error = "Incomplete particle descriptor id=" + std::to_string(key.id); return false; }
                const unsigned count = R32(Get(Particle, key.id, particle::Count)->data());
                if (count > particle::kMaxCount || !count ||
                    Get(Particle,key.id,particle::Position)->size() != U64(count)*12 ||
                    Get(Particle,key.id,particle::Radius)->size() != U64(count)*4 ||
                    Get(Particle,key.id,particle::Color)->size() != U64(count)*16 ||
                    R32(Get(Particle,key.id,particle::Version)->data()) != particle::kVersion ||
                    !particle::SupportedMode(R32(Get(Particle,key.id,particle::Mode)->data())) ||
                    !Present(Material, R64(Get(Particle,key.id,particle::Material)->data())))
                { error = "Particle count/version/mode/material mismatch id=" + std::to_string(key.id); return false; }
                particleBytes += U64(count)*32 + 512;
                if (particleBytes > particle::kMaxCaptureBytes)
                { error = "Particle payload exceeds 64 MiB capture budget"; return false; }
                const auto *radii = Get(Particle,key.id,particle::Radius);
                const auto *scale = Get(Particle,key.id,particle::RadiusScale);
                if (!previous || previous->Get(Particle,key.id,particle::Radius) != radii ||
                    previous->Get(Particle,key.id,particle::RadiusScale) != scale)
                    for (unsigned i = 0; i < count; ++i)
                        if (!Finite(RF(radii->data()+i*4)*RF(scale->data())))
                        { error = "Scaled particle radius out of range"; return false; }
            }
			if ((key.kind == Material || key.kind == Light) && key.field == 0 && R32(value->data()))
			{
				if (key.kind == Material)
					if (const auto *graph = Get(Material, key.id, material::kGraphField))
					{
						const auto *p = graph->data();
						const bool checkedStructure = previous && previous->Present(Material, key.id) &&
								previous->Get(Material, key.id, material::kGraphField) == graph;
						if (!checkedStructure && !material::ValidGraph(p, unsigned(graph->size())))
						{
							error = "Invalid material graph";
							return false;
						}
						for (unsigned i = 0; i < R32(p + 4); ++i)
						{
							const unsigned node = R32(p + material::kHeader + i * material::kNode);
							const unsigned type = R32(p + material::kHeader + i * material::kNode + 4);
							for (unsigned socket = 1; socket <= material::ParameterCount(type); ++socket)
							{
								const auto *v = Get(Material, key.id, material::Field(node, socket));
								if (R32(p)==5 && type==material::Principled && socket>=10) {if(v){error="Extended socket in v5 material";return false;}continue;}
								const bool unchanged = checkedStructure && previous->Get(Material, key.id, material::Field(node, socket)) == v;
								if (!v || (!unchanged && !material::ValidParameter(type, socket, v->data(), unsigned(v->size()), R64(p + 16))))
								{
									error = "Incomplete, stale or invalid material socket";
									return false;
								}
							}
						}
						continue; // Graph materials do not require legacy fields 1..9.
					}
                if(key.kind==Light)
                {
                    const auto *type=Get(Light,key.id,4),*ext=Get(Light,key.id,lighting::kField);
                    if(type && R32(type->data())>2 && !ext){error="Extended light lacks LightDesc v1";return false;}
                    if(ext)
                    {
                        const auto *image=Get(Light,key.id,lighting::kImage),*ies=Get(Light,key.id,lighting::kIes);
                        if(!lighting::Valid(ext->data(),unsigned(ext->size())) || !image || !ies){error="Incomplete extended light resources";return false;}
                        if((R32(ext->data()+4)&lighting::Portal) && (!type || (R32(type->data())!=1 && R32(type->data())!=2))){error="Portal requires area light";return false;}
                    }
                    if(const auto *sky=Get(Light,key.id,lighting::kSky))
                        if(!ext || ((R32(sky->data()+8)&lighting::Enabled) && (!type || R32(type->data())!=lighting::Dome))){error="Light sky requires an extended Dome light";return false;}
                }
				for (unsigned f = 1; f <= (key.kind == Material ? 9u : 11u); ++f)
					if (!Get(key.kind, key.id, f))
					{
						error = "Incomplete material/light";
						return false;
					}
			}
		}
		return true;
	}
	bool Apply(const Transaction& t, Model& output, std::string& error) const
	{
		const bool full = (t.flags & kFull) != 0;
		if ((full && (t.base || (epoch && t.epoch <= epoch))) ||
				(!full && (t.epoch != epoch || t.base != revision || t.render <= render ||
									 (t.operations.empty() ? t.scene != revision : t.scene <= revision))))
		{
			error = "Stale epoch/base/revision";
			return false;
		}
		Model candidate = full ? Model{} : *this;
		for (const auto& op : t.operations)
		{
			if (op.key.kind == Mesh && op.key.field == 2)
			{
				if (!candidate.PatchMesh(op.key.id, *op.value, error))
					return false;
			}
			else
				candidate.fields[op.key] = op.value;
		}
		// Apply the whole transaction first: replacements can carry old-object
		// tombstones, new meshes and updated bindings in any operation order.
		// Retain only cheap inactive Object state; Mesh/UV payloads are not a
		// historical cache. A reappearing object must submit its complete mesh.
		for (const auto& op : t.operations)
			if (op.key.kind == Object && op.key.field == 0 && !R32(op.value->data()) &&
					!candidate.Present(Object, op.key.id))
			{
				auto it = candidate.fields.lower_bound({ op.key.id, Mesh, 0 });
				while (it != candidate.fields.end() && it->first.kind == Mesh && it->first.id == op.key.id)
					it = candidate.fields.erase(it);
			}
        for (const auto& op : t.operations)
            if ((op.key.kind == Particle || op.key.kind == Curves || op.key.kind == Volumes) && op.key.field == 0 && !R32(op.value->data()) &&
                !candidate.Present(op.key.kind, op.key.id))
            {
                auto it = candidate.fields.lower_bound({op.key.id, op.key.kind, 1});
                while (it != candidate.fields.end() && it->first.kind == op.key.kind && it->first.id == op.key.id)
                    it = candidate.fields.erase(it);
            }
		candidate.epoch = t.epoch;
		candidate.revision = t.scene;
		candidate.render = t.render;
		candidate.cameraOnly = !full; // Also true for an empty delta: only the render quality changed.
		for (const auto& op : t.operations)
			candidate.cameraOnly = candidate.cameraOnly && op.key.kind == Camera;
		if (!candidate.Validate(error, full ? nullptr : this))
			return false;
		// Validate against the final graph, independently of operation order.
		// Old generations can remain in COW storage, but new stale/unknown writes
		// are never ACKed. Historical fields are not active shader parameters.
		for (const auto& op : t.operations)
			if (op.key.kind == Material && material::IsSocketField(op.key.field))
			{
				const auto *graph = candidate.Get(Material, op.key.id, material::kGraphField);
				const unsigned node = material::FieldNode(op.key.field), socket = material::FieldSocket(op.key.field);
				if (!candidate.Present(Material, op.key.id) || !graph ||
						!material::ValidParameter(material::TypeOf(graph->data(), node), socket,
							op.value->data(), unsigned(op.value->size()), R64(graph->data() + 16)))
				{
					error = "Stale or unknown material socket delta: material=" + std::to_string(op.key.id) +
						" node=" + std::to_string(node) + " socket=" + std::to_string(socket);
					if (graph)
					{
						const unsigned type = material::TypeOf(graph->data(), node);
						error += " type=" + std::to_string(type) + " expected=" + std::to_string(material::ParameterType(type, socket));
						if (op.value->size() >= material::kValueHeader)
						{
							error += " value_type=" + std::to_string(R32(op.value->data() + 8));
							for (unsigned i = material::kValueHeader; i + 4 <= op.value->size() && i < material::kValueHeader + 12; i += 4)
								error += " " + std::to_string(RF(op.value->data() + i));
						}
					}
					return false;
				}
			}
		output = std::move(candidate);
		return true;
	}
	// Final non-persistent renders keep only scalar/camera/settings state after Sync.
	Model WithoutGeometry() const
	{
		Model light = *this;
		for (auto it = light.fields.begin(); it != light.fields.end();)
		{
			const unsigned kind = it->first.kind;
			if (kind == Mesh || kind == Curves || kind == Volumes || kind == Particle)
				it = light.fields.erase(it);
			else
				++it;
		}
		return light;
	}
	std::size_t BlobBytes() const
	{
		std::size_t bytes = 0;
		for (const auto& [key, value] : fields)
			if (value) bytes += value->size();
		return bytes;
	}
};
}
