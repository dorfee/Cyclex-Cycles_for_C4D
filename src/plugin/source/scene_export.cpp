/************************************************************************
 * LuxC4D - CINEMA 4D plug-in for export to LuxRender                   *
 * (http://www.luxrender.net)                                           *
 *                                                                      *
 * Author:                                                              *
 * Marcus Spranger (abstrax)                                            *
 *                                                                      *
 ************************************************************************
 *                                                                      *
 * This file is part of LuxC4D.                                         *
 *                                                                      *
 * LuxC4D is free software: you can redistribute it and/or modify       *
 * it under the terms of the GNU General Public License as published by *
 * the Free Software Foundation, either version 3 of the License, or    *
 * (at your option) any later version.                                  *
 *                                                                      *
 * LuxC4D is distributed in the hope that it will be useful,            *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of       *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the        *
 * GNU General Public License for more details.                         *
 *                                                                      *
 * You should have received a copy of the GNU General Public License    *
 * along with LuxC4D.  If not, see <http://www.gnu.org/licenses/>.      *
 ************************************************************************/

/*
 * Adapted from LuxC4D, src/luxapiconverter.cpp, src/luxc4dcameratag.cpp.
 * Copyright Marcus Spranger (abstrax). GPL-3.0-or-later.
 * Original license: https://www.gnu.org/licenses/gpl-3.0.html
 * Retains Hierarchy callbacks, inherited visibility/material and render-camera
 * selection; replaces Lux API output with Cinecycles schema 1, Maxon SDK 2026.3.
 * See licenses/PROVENANCE.md for pinned source and adaptations.
 */
#include "c4d_basedraw.h"
#include "orslight.h"
#include "c4d_baseeffectordata.h"
#include "lib_instanceobject.h"
#include "lib_hair.h"
#include "mhairmaterial.h"
#include "ohair.h"
#include "ofur.h"
#include "thairmaterial.h"
#include "customgui_gradient.h"
#include "customgui_splinecontrol.h"
#include "lib_particlegroupobject.h"
#include "lib_volumeobject.h"
#include "lib_volumeset.h"
#include "opyro.h"
#include "maxon/volume.h"
#include "maxon/volumetools.h"
#include "c4d_basematerial.h"
#include "../../core/light_radiance.h"
#include "c4d_basetag.h"
#include "c4d_shader.h"
#include "ddoc.h"
#include "mmaterial.h"
#include "ocamera.h"
#include "orscamera.h"
#include "feedback.h"
#include "olight.h"
#include "customgui_inexclude.h"
#include "ostage.h"
#include "scene_bridge.h"
#include "scene_incremental.h"
#include "render_settings.h"
#include "object_settings.h"
#include "tag_settings.h"
#include "tcompositing.h"
#include "maxon/parallelfor.h"
#include "../../shared/material_graph_wire.h"
#include "../../shared/material_binding_wire.h"
#include "../../shared/subdivision_wire.h"
#include "maxon/hashmap.h"
#include "tphong.h"
#include "../../shared/scene_limits.h"
#include "material_nodes.h"
#include "xbitmap.h"
#include "xslafilter.h"
#include "../../core/platform/win32_compat.h" // POSIX only; empty on Windows.
#include "xslacolorizer.h"
#include "lux_parameter_access.h"
#include "ttexture.h"
#include "plugin_ids.h"
#include "../res/description/tcccamera.h"
#include "../res/description/tcclight.h"
#include "../res/description/tccobject.h"

namespace cinecycles
{
using namespace cinema;
namespace
{
constexpr Float kScale = 0.01; // C4D numeric centimetres -> common metre-like worker units.
struct Triangle
{
	UInt32 a, b, c;
};
struct TriangleSource
{
	UInt32 polygon;
	UChar corners[3];
};
struct GeometryRange
{
	BaseObject *owner = nullptr;
	Int firstPoint = 0, pointCount = 0, firstTriangle = 0, triangleCount = 0;
};
using Material = MaterialValues;
struct TriangleShading
{
	UInt32 material = 0;
	Bool smooth = false;
	Vector normals[3] = { Vector(0), Vector(0), Vector(0) };
};
struct PointLight
{
	Vector position, strength;
	Float radius = 0.1;
	UInt32 type = 0;
	Vector u = Vector(1, 0, 0), v = Vector(0, 1, 0), normal = Vector(0, 0, 1);
	Float sizeU = 1, sizeV = 1, spread = 3.141592653589793;
	Bool visible = false;
 UInt32 flags=delta::lighting::CastShadow|delta::lighting::Mis|delta::lighting::Normalize;
 UInt32 bounces=1024,projection=0,colorspace=0;
 Float angle=0.7853981633974483,blend=0,sunAngle=0.00918043,iesStrength=1;
 UInt32 falloff=delta::lighting::Physical;Float falloffRadius=0; // metres, Linear only
 String image,ies,warning;
 // RS Sun & Sky -> Cycles Sky Texture (LightDesc kSky). Disabled for every other light.
 Bool sky=false,skySunDisc=true,skyFollowsObject=false; // follows: sun = -object Z (RS Viewport Widget)
 UInt32 skyModel=delta::lighting::MultipleScattering;
 Float skyTurbidity=2.2,skyGroundAlbedo=0.3,skyOzone=1,skySunSize=0.009512,skySunIntensity=1;
 Vector skySun=Vector(0,1,0); // toward the sun, source world space
};
struct FaceAssignment
{
	BaseMaterial *material = nullptr;
	TextureTag *tag = nullptr;
	BaseObject *owner = nullptr;
	Int32 below = -1; // M15: the assignment this one is drawn over (index into the layer pool), -1 = none
};
// M15: Tile off covers only the tag's 0..1 square and Side shows one face side; the tag below shows elsewhere.
Bool PartialTextureTag(BaseTag *tag)
{
	return tag && (lux::Integer(*tag, TEXTURETAG_TILE) == 0 ||
		lux::Integer(*tag, TEXTURETAG_SIDE) != TEXTURETAG_SIDE_FRONTANDBACK);
}
constexpr Int32 kMaxTagLayers = 8; // delta::binding::kMaxLayers
struct Inherited
{
	Bool visible = true;
	BaseMaterial *material = nullptr;
	Bool excluded = false;
	Bool layerExcluded = false;
	object_settings::State objectProperties;
};

void
Put32(UChar *p, UInt32 v)
{
	for (Int32 i = 0; i < 4; ++i)
		p[i] = static_cast<UChar>(v >> (8 * i));
}
void
PutFloat(UChar *p, Float value)
{
	const Float32 f = static_cast<Float32>(value);
	UInt32 bits = 0;
	CopyMem(&f, &bits, 4);
	Put32(p, bits);
}
void
PutVector(UChar *p, const Vector& v)
{
	PutFloat(p, v.x);
	PutFloat(p + 4, v.y);
	PutFloat(p + 8, v.z);
}
void
PutMatrix(UChar *p, const Matrix& m)
{
	const Float values[12] = { m.sqmat.v1.x, m.sqmat.v2.x, m.sqmat.v3.x, m.off.x * kScale,
														 m.sqmat.v1.y, m.sqmat.v2.y, m.sqmat.v3.y, m.off.y * kScale,
														 m.sqmat.v1.z, m.sqmat.v2.z, m.sqmat.v3.z, m.off.z * kScale };
	for (Int32 i = 0; i < 12; ++i)
		PutFloat(p + 4 * i, values[i]);
}

// Adapted LuxC4D utilities.cpp findTagForParamObject: generated cache -> source tag.
BaseTag *
FindRenderTag(BaseObject *object, Int32 id)
{
	for (; object; object = object->GetCacheParent())
	{
		if (BaseTag *tag = object->GetTag(id))
			return tag;
	}
	return nullptr;
}
// Follow the evaluated hierarchy back to its source. Cache roots use the SDK's
// GetCacheParent link instead of GetUp; ordinary children keep their tag scope.
BaseObject *
AssignmentParent(BaseObject *object)
{
	if (!object)
		return nullptr;
	BaseObject *parent = object->GetUp();
	return parent ? parent : object->GetCacheParent();
}
class Exporter final : public Hierarchy
{
public:
	BaseDocument *document = nullptr;
	BaseThread *thread = nullptr;
	const OcioConverter *ocio = nullptr;
	InitRenderStruct renderInit;
	maxon::BaseArray<Vector> points;
	maxon::BaseArray<Triangle> triangles;
	maxon::BaseArray<TriangleSource> triangleSources;
	Bool recordTriangleSources = false;
	maxon::BaseArray<Material> materials;
	maxon::BaseArray<BaseMaterial *> materialSources;
	maxon::BaseArray<BaseObject *> lightSources;
	maxon::BaseArray<GeometryRange> ranges;
	Bool stableSlots = false;
	Bool graphDefaults = false;
	Bool materialReferencesOnly = false; // IPR geometry keeps references, never evaluates user shaders.
	maxon::BaseArray<TriangleShading> shading;
	Bool hasSmooth = false;
	Bool clay = false;
	Bool readonly = false;
	Bool includeHidden = false;
	Bool unsupportedLight = false;
	Int32 unsupportedLightParameter = 0;
	Int32 unsupportedLightValue = 0;
	String error;
		Vector diffuse = Vector(0.8);
		maxon::BaseArray<PointLight> lights;

	void *Alloc() override
	{
		return NewObjClear(Inherited);
	}
	void Free(void *data) override
	{
		auto *inherited = static_cast<Inherited *>(data);
		DeleteObj(inherited);
	}
	void CopyTo(void *src, void *dst) override
	{
		if (src && dst)
			*static_cast<Inherited *>(dst) = *static_cast<Inherited *>(src);
	}
	Bool Fail(const String& text)
	{
		error = text;
		return false;
	}
	Bool UnsupportedLight(Int32 parameter, Int32 value, const String& reason)
	{
		// A typed capability refusal, distinct from bad data/allocation failures.
		unsupportedLight = true;
		unsupportedLightParameter = parameter;
		unsupportedLightValue = value;
		return Fail(reason + String(" parameter[") + String::IntToString(parameter) +
			String("]=") + String::IntToString(value));
	}
	Vector Linear(const Vector& color) const
	{
		if (ocio)
			return ocio->TransformColor(color, COLORSPACETRANSFORMATION::OCIO_RENDERING_TO_LINEAR);
		// Reuse the SDK's classic-workflow color rules instead of Lux's old gamma approximation.
		const Vector renderColor = renderInit.TransformColor(color);
		return renderInit.linear_workflow
						 ? renderColor
						 : Vector(BasicTransformColor(renderColor, COLORSPACETRANSFORMATION::SRGB_TO_LINEAR));
	}
	maxon::Result<UInt32> MaterialSlot(BaseMaterial *source)
	{
		iferr_scope;
		if (stableSlots)
			for (Int i = 0; i < materialSources.GetCount(); ++i)
				if (materialSources[i] == source)
					return UInt32(i);
		Material value;
		if (source && !clay && !materialReferencesOnly)
		{
			const Bool ownMaterial = ReadCinecyclesMaterial(source, value, error, graphDefaults) iferr_return;
			if (ownMaterial)
			{
				value.color = Linear(value.color);
				value.emission = Linear(value.emission) * value.emissionStrength;
			}
			else
			{
				if (source->IsNodeBased() || !source->IsInstanceOf(Mmaterial) || source->GetFirstShader())
				{
					Fail(
						String("Use Principled BSDF, Cyclex or a uniform Standard color/luminance material. Other node spaces and textures require a separate adapter. ") + DescribeMaterialSource(source));
					return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
				}
				value.color = lux::Integer(*source, MATERIAL_USE_COLOR) != 0
												? Linear(lux::Vector(*source, MATERIAL_COLOR_COLOR)) *
														lux::Real(*source, MATERIAL_COLOR_BRIGHTNESS)
												: Vector(0);
				if (lux::Integer(*source, MATERIAL_USE_LUMINANCE) != 0)
					value.emission = Linear(lux::Vector(*source, MATERIAL_LUMINANCE_COLOR)) *
													 lux::Real(*source, MATERIAL_LUMINANCE_BRIGHTNESS);
			}
		}
		auto valid = [](const Vector& v, Float maximum) -> Bool
		{ return v.x >= 0 && v.y >= 0 && v.z >= 0 && v.x <= maximum && v.y <= maximum && v.z <= maximum; };
		auto finiteColor = [](const Vector& v) -> Bool
		{
			return v.x >= -1.0e9 && v.x <= 1.0e9 && v.y >= -1.0e9 && v.y <= 1.0e9 && v.z >= -1.0e9 && v.z <= 1.0e9;
		};
		if (!finiteColor(value.color) || !finiteColor(value.emission))
		{
			Fail(String("Non-finite or excessive material value: ") +
					 (source ? source->GetName() : String("default")));
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
		}
		// Scene-linear reflectance is bounded; preserve HDR emission while removing
		// negative out-of-gamut channels introduced by the working-space conversion.
		value.color = Vector(Min(1.0, Max(0.0, value.color.x)),
												 Min(1.0, Max(0.0, value.color.y)),
												 Min(1.0, Max(0.0, value.color.z)));
		value.emission =
			Vector(Max(0.0, value.emission.x), Max(0.0, value.emission.y), Max(0.0, value.emission.z));
		if (!valid(value.color, 1) || !valid(value.emission, 1.0e9))
		{
			Fail("Material color/emission is outside supported finite linear ranges."_s);
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
		}
		auto unit = [](Float v) -> Bool { return v >= 0 && v <= 1; };
		if (!unit(value.roughness) || !unit(value.metallic) || !unit(value.specular) ||
				!unit(value.transmission) || !unit(value.alpha) || !(value.ior >= 1 && value.ior <= 100))
		{
			Fail("Invalid Cycles surface parameter range."_s);
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
		}
		for (Int i = 0; !stableSlots && i < materials.GetCount(); ++i)
			if (materials[i].principled == value.principled && materials[i].roughness == value.roughness &&
					materials[i].metallic == value.metallic && materials[i].ior == value.ior &&
					materials[i].specular == value.specular && materials[i].transmission == value.transmission &&
					materials[i].alpha == value.alpha && (materials[i].color - value.color).GetLength() < 0.000001 &&
					(materials[i].emission - value.emission).GetLength() < 0.000001)
				return UInt32(i);
		if (materials.GetCount() >= 4096)
		{
			Fail("Scene exceeds 4096 material slots."_s);
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
		}
		const UInt32 result = UInt32(materials.GetCount());
		materials.Append(value) iferr_return;
		materialSources.Append(source) iferr_return;
		if (result == 0)
			diffuse = value.color; // Keep the validated legacy prefix.
		return result;
	}
	maxon::Result<void> FaceAssignments(PolygonObject *mesh,
																		const Inherited& state,
																		maxon::BaseArray<FaceAssignment>& sources,
																		maxon::BaseArray<FaceAssignment> *layers = nullptr)
	{
		iferr_scope;
		const Int32 faces = mesh->GetPolygonCount();
		sources.Resize(faces) iferr_return;
		for (Int32 i = 0; i < faces; ++i)
			sources[i] = { clay ? nullptr : state.material, nullptr, nullptr };
		maxon::BaseArray<BaseObject *> owners;
		for (BaseObject *owner = clay ? nullptr : mesh; owner; owner = AssignmentParent(owner))
		{
			for (BaseObject *seen : owners)
				if (seen == owner)
					return maxon::IllegalStateError(MAXON_SOURCE_LOCATION, "Cyclic material-assignment hierarchy."_s);
			owners.Append(owner) iferr_return;
		}
		// Cinema applies parent assignments first, then local TextureTags from
		// left to right. Resolve restrictions against the evaluated mesh first:
		// generated cap selections and deformed selections use that numbering.
		for (Int ownerIndex = owners.GetCount(); ownerIndex-- > 0;)
		{
			for (BaseTag *tag = owners[ownerIndex]->GetFirstTag(); tag; tag = tag->GetNext())
			{
				if (!tag->IsInstanceOf(Ttexture))
					continue;
				BaseMaterial *material = static_cast<TextureTag *>(tag)->GetMaterial();
				if (!material)
					continue;
				const String restriction = lux::Text(*tag, TEXTURETAG_RESTRICTION);
				const BaseSelect *selection = nullptr;
				if (restriction.IsPopulated())
				{
					for (BaseObject *candidate = mesh; candidate && !selection; candidate = candidate->GetCacheParent())
					{
						// The child needs its own matching selection. Only fall back
						// through cache/source equivalents with the same polygon domain;
						// a parent's selection indices do not belong to an ordinary child.
						if (!candidate->IsInstanceOf(Opolygon) ||
								static_cast<PolygonObject *>(candidate)->GetPolygonCount() != faces)
							continue;
						for (BaseTag *named = candidate->GetFirstTag(); named; named = named->GetNext())
						{
							if (named->IsInstanceOf(Tpolygonselection) && named->GetName() == restriction)
							{
								selection = static_cast<SelectionTag *>(named)->GetBaseSelect();
								break;
							}
						}
					}
					// A restriction without a matching selection affects no polygons.
					// Inherited tags can legitimately target only one generated child.
					if (!selection)
						continue;
				}
				// M15: a partial tag keeps the face's previous assignment beneath it. Neighbouring
				// faces usually share that assignment, so the pool reuses the last entry.
				const Bool partial = layers && PartialTextureTag(tag);
				auto cover = [&](Int32 i) -> maxon::Result<void>
				{
					iferr_scope;
					FaceAssignment next{ material, static_cast<TextureTag *>(tag), owners[ownerIndex] };
					if (partial)
					{
						Int32 depth = 1;
						for (Int32 b = sources[i].below; b >= 0; b = (*layers)[b].below) ++depth;
						if (depth < kMaxTagLayers)
						{
							const FaceAssignment& under = sources[i];
							const Int count = layers->GetCount();
							const FaceAssignment *last = count ? &(*layers)[count - 1] : nullptr;
							if (last && last->material == under.material && last->tag == under.tag &&
									last->owner == under.owner && last->below == under.below)
								next.below = Int32(count - 1);
							else
							{
								layers->Append(under) iferr_return;
								next.below = Int32(count);
							}
						}
					}
					sources[i] = next;
					return maxon::OK;
				};
				if (!selection)
				{
					for (Int32 i = 0; i < faces; ++i)
						{ cover(i) iferr_return; }
				}
				else
				{
					// Public SDK BaseSelect range iteration avoids scanning every face
					// for each sparse selection and clamps stale out-of-range indices.
					Int32 first = 0, last = 0;
					for (Int32 segment = 0; selection->GetRange(segment, LIMIT<Int32>::MAX, &first, &last); ++segment)
					{
						if (first >= faces)
							break;
						for (Int32 i = Max(0, first); i <= Min(faces - 1, last); ++i)
							{ cover(i) iferr_return; }
					}
				}
			}
		}
		return maxon::OK;
	}
	maxon::Result<void> FaceMaterials(PolygonObject *mesh, const Inherited& state,
			maxon::BaseArray<UInt32>& faceMaterials)
	{
		iferr_scope;
		maxon::BaseArray<FaceAssignment> sources;
		FaceAssignments(mesh, state, sources) iferr_return;
		const Int32 faces = mesh->GetPolygonCount();
		faceMaterials.Resize(faces) iferr_return;
		// Translate only materials used by a face. An empty or missing selection
		// must not fail the render because its unused shader is unsupported.
		maxon::HashMap<BaseMaterial *, UInt32> slots;
		for (Int32 i = 0; i < faces; ++i)
		{
			if (const UInt32 *slot = slots.FindValue(sources[i].material))
			{
				faceMaterials[i] = *slot;
			}
			else
			{
				const UInt32 newSlot = MaterialSlot(sources[i].material) iferr_return;
				slots.Insert(sources[i].material, newSlot) iferr_return;
				faceMaterials[i] = newSlot;
			}
		}
		return maxon::OK;
	}
#include "scene_light_reader.inc"
	Bool Do(void *scopeData, BaseObject *object, const Matrix& mg, Bool control) override
	{
		iferr_scope_handler
		{
			return error.IsPopulated() ? false : Fail("Could not copy the evaluated scene."_s);
		};
		if (!object || !scopeData)
			return true;
		if (thread && thread->TestBreak())
			return Fail("Scene export cancelled."_s);
		auto& state = *static_cast<Inherited *>(scopeData);
		const Int32 mode = object->GetRenderMode();
		if (mode != MODE_UNDEF)
			state.visible = (mode == MODE_ON);
		// LuxC4D inherits the last texture assignment through Hierarchy scope data.
		for (BaseTag *tag = clay ? nullptr : object->GetFirstTag(); tag; tag = tag->GetNext())
		{
			if (tag->IsInstanceOf(Ttexture))
			{
				if (!lux::Text(*tag, TEXTURETAG_RESTRICTION).IsPopulated() &&
						static_cast<TextureTag *>(tag)->GetMaterial())
					state.material = static_cast<TextureTag *>(tag)->GetMaterial();
			}
		}
		state.objectProperties = ResolveObjectSettings(object, state.objectProperties);
		const LayerData *layer = object->GetLayerData(document);
		if (layer && !layer->render) state.layerExcluded = true;
		state.excluded = state.layerExcluded || state.objectProperties.excluded;
		if (includeHidden)
		{
			state.visible = true;
			state.excluded = false;
		}
		if (control || !state.visible || state.excluded)
			return true;
		if (!includeHidden && layer && !layer->render)
			return true;
		// The legacy offline snapshot has no per-object property records. Refuse
		// unsupported non-default values explicitly instead of silently losing them.
		const auto& props = state.objectProperties;
		if (!includeHidden && object->IsInstanceOf(Opolygon) && (props.rays != object_settings::All || props.holdout || props.passId ||
				props.terminatorGeometry != 0.1f || props.terminatorShading != 0))
			return Fail("Extended Cyclex Object Tag properties currently require Live IPR; legacy offline export is not connected."_s);

        if(IsSceneLight(object))
        {
            if(lights.GetCount()>=4096)return Fail("Scene exceeds 4096 lights."_s);
            PointLight light;
            if(!ReadLight(object,mg,light))return false;
            // Disabled object never emits, Override or not. The record stays so the
            // incremental capture keeps exactly one light per entity and can re-enable it.
            if(!object->GetDeformMode())light.strength=Vector(0);
            lights.Append(std::move(light)) iferr_return;lightSources.Append(object) iferr_return;
            return true;
        }

		if (object->IsInstanceOf(Osky) || object->IsInstanceOf(Ofloor) || object->IsInstanceOf(Oenvironment))
			return Fail(
				"Sky, infinite Floor and Environment require a later scene schema; use polygon geometry and an Omni light for this bridge."_s);
        if (object->GetType() == Ofpgroup)
            return Fail("Particle groups require the incremental scene protocol; legacy snapshots cannot serialize them."_s);
		if (!object->IsInstanceOf(Opolygon))
			return true;
		auto *mesh = static_cast<PolygonObject *>(object);
		const Int32 count = mesh->GetPointCount(), faces = mesh->GetPolygonCount();
		if (!count || !faces)
			return true;
		const Vector *vertices = mesh->GetPointR();
		const CPolygon *polygons = mesh->GetPolygonR();
		if (!vertices || !polygons)
			return Fail("Evaluated polygon data is unavailable."_s);
		// Bound actual serialized geometry, not a two-triangles-per-polygon guess.
		if (156 + (points.GetCount() + Int64(count)) * 12 + triangles.GetCount() * 12 >
				scene_limits::kMaxSnapshotBytes)
			return Fail(String("Scene exceeds 1 GiB snapshot budget at object '") + object->GetName() +
									String("'."));
		// One shared assignment path for full export and incremental cache meshes.
		maxon::BaseArray<UInt32> faceMaterials;
		FaceMaterials(mesh, state, faceMaterials) iferr_return;
		// Cinema's Normal tag is evaluated only when a Phong tag is present.
		// Keep authored corner normals; never force every corner into Ng's hemisphere.
		BaseTag *phongTag = FindRenderTag(object, Tphong);
		auto *normalTag = phongTag ? static_cast<NormalTag *>(FindRenderTag(object, Tnormal)) : nullptr;
		if (normalTag && normalTag->GetDataCount() != faces)
			return Fail("NormalTag polygon count does not match evaluated geometry."_s);
		Vector32 *phong = nullptr;
		BaseObject *normalClone = nullptr;
		finally
		{
			DeleteMem(phong);
			BaseObject::Free(normalClone);
		};
		if (!normalTag && phongTag)
		{
			if (!object->GetTag(Tphong))
			{
				// Live incremental capture never inserts a tag into the source/cache.
				BaseObject *target = object;
				if (readonly)
				{
					normalClone = static_cast<BaseObject *>(object->GetClone(COPYFLAGS::NONE, nullptr));
					if (!normalClone)
						return Fail("Could not copy the evaluated mesh for Phong normals."_s);
					target = normalClone;
				}
				BaseTag *copy =
					static_cast<BaseTag *>(phongTag->GetClone(COPYFLAGS::NONE, nullptr));
				if (!copy)
					return Fail("Could not copy Phong settings onto the evaluated cache."_s);
				target->InsertTag(copy);
			}
			phong = (normalClone ? static_cast<PolygonObject *>(normalClone) : mesh)->CreatePhongNormals();
			if (!phong)
				return Fail("C4D could not evaluate Phong normals."_s);
		}
		const Bool smooth = normalTag || phong;
		const Float determinant = Dot(Cross(mg.sqmat.v1, mg.sqmat.v2), mg.sqmat.v3);
		if (smooth && !(Abs(determinant) > 1.0e-12))
			return Fail("Cannot transform normals through a singular object matrix."_s);
		const auto normalMatrix = (~mg.sqmat).GetTransposed();
		hasSmooth = hasSmooth || smooth;
		const UInt32 base = static_cast<UInt32>(points.GetCount());
		const Int firstTriangle = triangles.GetCount();
		points.EnsureCapacity(points.GetCount() + count) iferr_return;
		triangles.EnsureCapacity(triangles.GetCount() + Int(faces) * 2) iferr_return;
		shading.EnsureCapacity(shading.GetCount() + Int(faces) * 2) iferr_return;
		for (Int32 i = 0; i < count; ++i)
		{
			points.Append((mg * vertices[i]) * kScale) iferr_return;
		}
		// Points stay in C4D coordinates (no axis swap, unlike LuxC4D, which also reverses
		// winding to a,c,b). C4D's outward normal is Cross(b-a, c-a) (CalcFaceNormal) and
		// Cycles' front face is Cross(v1-v0, v2-v0), so a,b,c is emitted as is. a,c,b made
		// every face backfacing: IOR effects (Fresnel, Layer Weight, Glass, Principled
		// specular) used 1/IOR with a total-reflection edge. When baking a mirrored object
		// matrix into points, compensate determinant parity as Cycles would.
		const Bool mirrored = Dot(Cross(mg.sqmat.v1, mg.sqmat.v2), mg.sqmat.v3) < 0;
		// 0 = no surface (degenerate), 1 = emitted, 2 = invalid indices or normals, 3 = invalid area.
		struct Corner { Triangle triangle; TriangleShading shading; TriangleSource source; UChar state = 0; };
		const ConstNormalHandle normalHandle = normalTag ? normalTag->GetDataAddressR() : nullptr;
		auto build = [&](Int32 a, Int32 b, Int32 c, Int32 ca, Int32 cb, Int32 cc, Int32 face, Corner& out) -> UChar
		{
			if (a < 0 || b < 0 || c < 0 || a >= count || b >= count || c >= count)
				return 2;
			if (a == b || b == c || a == c)
				return 0;
			// Different point indices can still form a zero-area triangle (imported
			// assets and collapsed generated faces). Such faces have no surface to shade.
			// Compute Ng from the actual emitted winding, as Cycles Triangle::compute_normal.
			const Vector edge1 = points[base + UInt32(mirrored ? c : b)] - points[base + UInt32(a)];
			const Vector edge2 = points[base + UInt32(mirrored ? b : c)] - points[base + UInt32(a)];
			const Vector geometricNormal = Cross(edge1, edge2);
			const Float area = geometricNormal.GetLength();
			if (area == 0)
				return 0;
			if (!(area > 0 && area < 1.0e30))
				return 3;
			const Vector fallbackNormal = geometricNormal / area;
			TriangleShading& surface = out.shading;
			surface = TriangleShading();
			surface.material = faceMaterials[face];
			surface.smooth = smooth;
			if (smooth)
			{
				Vector local[4];
				if (normalTag)
				{
					NormalStruct normals;
					if (!normalHandle)
						return 2;
					NormalTag::Get(normalHandle, face, normals);
					local[0] = Vector(normals.a);
					local[1] = Vector(normals.b);
					local[2] = Vector(normals.c);
					local[3] = Vector(normals.d);
				}
				else
				{
					for (Int32 i = 0; i < 4; ++i)
						local[i] = Vector(phong[face * 4 + i]);
				}
				// Match the SDK normal convention to the emitted winding, including mirrors.
				// Use the source face as reference so authored corner-normal variations survive.
				const Vector sourceNormal = normalMatrix * CalcFaceNormal(vertices, CPolygon(a, b, c, c));
				const Float orientation = Dot(sourceNormal, geometricNormal) < 0 ? -1.0 : 1.0;
				const Int32 corners[3] = { ca, mirrored ? cc : cb, mirrored ? cb : cc };
				for (Int32 i = 0; i < 3; ++i)
				{
					const Vector n = normalMatrix * local[corners[i]];
					const Float length = n.GetLength();
					// Retain valid SDK/NormalTag corners, including authored hard edges.
					// A missing/invalid corner gets this triangle's Ng, never a fixed axis.
					surface.normals[i] =
						length > 1.0e-12 && length < 1.0e30 ? (n / length) * orientation : fallbackNormal;
				}
			}
			out.triangle = Triangle{ base + UInt32(a), base + UInt32(mirrored ? c : b), base + UInt32(mirrored ? b : c) };
			out.source = TriangleSource{ UInt32(face), { UChar(ca), UChar(mirrored ? cc : cb), UChar(mirrored ? cb : cc) } };
			return 1;
		};
		// Triangles are built in parallel blocks and appended in polygon order, so the result does not
		// depend on the thread count. The bounded buffer keeps the extra memory small.
		constexpr Int32 kFaces = 65536, kBlock = 2048;
		maxon::BaseArray<Corner> corners;
		corners.Resize(Int(Min(faces, kFaces)) * 2) iferr_return;
		for (Int32 first = 0; first < faces; first += kFaces)
		{
			const Int32 last = Min(faces, first + kFaces);
			const auto work = [&](Int32 block)
			{
				for (Int32 i = first + block * kBlock; i < Min(last, first + (block + 1) * kBlock); ++i)
				{
					const CPolygon& p = polygons[i];
					Corner *slot = corners.GetFirst() + Int(i - first) * 2;
					slot[0].state = build(p.a, p.b, p.c, 0, 1, 2, i, slot[0]);
					slot[1].state = p.c != p.d ? build(p.a, p.c, p.d, 0, 2, 3, i, slot[1]) : UChar(0);
				}
			};
			const Int32 blocks = (last - first + kBlock - 1) / kBlock;
			if (blocks > 1)
				maxon::ParallelFor::Dynamic(Int32(0), blocks, work);
			else
				work(0);
			for (Int i = 0; i < Int(last - first) * 2; ++i)
			{
				const Corner& item = corners[i];
				if (!item.state) continue;
				if (item.state == 3)
				{
					Fail(String("Invalid evaluated triangle in object '") + object->GetName() + String("', polygon ") +
						String::IntToString(Int64(first) + i / 2) + String("."));
					return false;
				}
				if (item.state == 2)
					return Fail(String("Invalid polygon indices or normals in object '") + object->GetName() + String("'."));
				if (156 + points.GetCount() * 12 + (triangles.GetCount() + 1) * 12 > scene_limits::kMaxSnapshotBytes)
					return Fail(String("Scene exceeds 1 GiB snapshot budget at object '") + object->GetName() + String("'."));
				triangles.Append(item.triangle) iferr_return;
				shading.Append(item.shading) iferr_return;
				if (recordTriangleSources)
					{ triangleSources.Append(item.source) iferr_return; }
			}
		}
		ranges.Append(GeometryRange{
			object, Int(base), count, firstTriangle, triangles.GetCount() - firstTriangle }) iferr_return;
		return true;
	}
};
}

// Host-side cache: the original document is only read on the main thread. Saved
// pointers are identities, never dereferenced until matched against a fresh walk.
struct PreviewSceneCache
{
	struct ObjectState
	{
		BaseObject *source = nullptr, *clone = nullptr;
		UInt32 dirty = 0;
		Matrix matrix;
		Bool layerRender = true;
	};
	BaseDocument *source = nullptr;
	BaseTime time;
	UInt32 guard = 0, documentDirty = 0;
	Bool clay = false, ready = false;
	Bytes snapshot;
	maxon::BaseArray<ObjectState> objects;
	maxon::BaseArray<BaseMaterial *> sourceMaterials, cloneMaterials;
	maxon::BaseArray<Int> slots, lamps;
	maxon::BaseArray<GeometryRange> ranges;
	maxon::BaseArray<Int> owners;
	Int geometryBytes = 0, lightEnd = 0;
};

namespace
{
BaseObject *
NextObject(BaseObject *object)
{
	if (object->GetDown())
		return object->GetDown();
	while (object && !object->GetNext())
		object = object->GetUp();
	return object ? object->GetNext() : nullptr;
}
UInt32
CacheGuard(BaseDocument *document)
{
	return document->GetHDirty(HDIRTYFLAGS::OBJECT_HIERARCHY | HDIRTYFLAGS::TAG | HDIRTYFLAGS::ANIMATION |
														 HDIRTYFLAGS::RENDERSETTINGS | HDIRTYFLAGS::VP | HDIRTYFLAGS::FILTER |
														 HDIRTYFLAGS::NBITS);
}
UInt32
GeometryDirty(BaseObject *object)
{
	// Camera/light parameters are read afresh; their children still get checked.
	const Bool control = object->IsInstanceOf(Ocamera) || object->IsInstanceOf(Olight);
	return object->GetDirty(control ? DIRTYFLAGS::VISIBILITY
																	: DIRTYFLAGS::DATA | DIRTYFLAGS::CACHE | DIRTYFLAGS::SELECT |
																			DIRTYFLAGS::VISIBILITY);
}
Float
ReadFloat(const UChar *p)
{
	const UInt32 bits = UInt32(p[0]) | (UInt32(p[1]) << 8) | (UInt32(p[2]) << 16) | (UInt32(p[3]) << 24);
	Float32 value = 0;
	CopyMem(&bits, &value, 4);
	return value;
}
Vector
ReadVector(const UChar *p)
{
	return Vector(ReadFloat(p), ReadFloat(p + 4), ReadFloat(p + 8));
}
void
WriteMaterial(UChar *record, const Material& material)
{
	Put32(record, material.principled ? 1 : 0);
	PutVector(record + 4, material.color);
	PutVector(record + 16, material.emission);
	const Float values[6] = { material.roughness, material.metallic,		 material.ior,
														material.specular,	material.transmission, material.alpha };
	for (Int32 j = 0; j < 6; ++j)
		PutFloat(record + 28 + j * 4, values[j]);
}
void
WriteLight(UChar *record, const PointLight& light)
{
	PutVector(record, light.position);
	PutVector(record + 12, light.strength);
	PutFloat(record + 24, light.radius);
	Put32(record + 28, light.type);
	PutVector(record + 32, light.u);
	PutVector(record + 44, light.v);
	PutVector(record + 56, light.normal);
	PutFloat(record + 68, light.sizeU);
	PutFloat(record + 72, light.sizeV);
	PutFloat(record + 76, light.spread);
	Put32(record + 80, light.visible ? 1 : 0);
}
BaseObject *
RenderCamera(BaseDocument *document, Bool useStageCamera = true,
	String *label = nullptr, BaseDraw **sourceView = nullptr, String *reason = nullptr)
{
	if (!document) return nullptr;
	BaseObject *camera = nullptr;
	BaseDraw *view = document->GetRenderBaseDraw();
	const Bool activeFallback = !view;
	if (!view) view = document->GetActiveBaseDraw();
	const char *origin = "unavailable";
	if (useStageCamera)
	{
		BaseObject *stage = document->GetHighest(Ostage, false);
		if (stage && stage->GetDeformMode())
			camera = static_cast<BaseObject *>(stage->GetDataInstanceRef().GetLink(STAGEOBJECT_CLINK, document, Obase));
		if (camera) origin = "Stage";
	}
	if (!camera && view)
	{
		camera = view->GetSceneCamera(document);
		if (!camera) camera = view->GetEditorCamera();
		const Bool editor = camera && camera == view->GetEditorCamera();
		origin = editor ? (activeFallback ? "Active View fallback: editor camera" : "Render View: editor camera") :
			(activeFallback ? "Active View fallback: scene camera" : "Render View: scene camera");
	}
	if (sourceView) *sourceView = view;
	if (label)
	{
		Int32 index = -1;
		for (Int32 i = 0; i < document->GetBaseDrawCount(); ++i)
			if (document->GetBaseDraw(i) == view) index = i;
		*label = String(origin) + String(" | view ") + String::IntToString(index + 1);
		if (camera) *label += String(" | ") + camera->GetName() + String(" | type ") + String::IntToString(camera->GetType());
	}
	if (!camera)
	{
		if (reason) *reason = String("No camera is available from ") + String(origin) + String(".");
		return nullptr;
	}
	// C4D 2027 can own an Orscamera as its hidden editor camera. It exposes
	// the standard camera DescIDs but is not a CameraObject: never downcast it.
	const Bool rsCamera = camera->IsInstanceOf(Orscamera);
	if (!camera->IsInstanceOf(Ocamera) && !rsCamera)
	{
		if (reason) *reason = String("Unsupported camera type ") + String::IntToString(camera->GetType()) +
			String(" ('") + camera->GetName() + String("') from ") + String(origin) +
			String(". Select a Cinema or RS Perspective camera; no automatic substitution was made.");
		return nullptr;
	}
	return camera;
}
}

Bool
ReadPreviewCameraState(BaseDocument *document, Int32 width, Int32 height,
	UChar (&values)[kPreviewCameraBytes], UInt64& identity, Bool useStageCamera,
	String *error, String *label, BaseDraw **sourceView, String *warning)
{
	auto fail = [&](const String& reason) -> Bool
	{
		if (error) *error = reason;
		return false;
	};
	if (!GeIsMainThread() || !document || width <= 0 || height <= 0)
		return fail("Camera capture requires a main-thread document and positive resolution."_s);
	String selected, resolutionError;
	BaseObject *camera = RenderCamera(document, useStageCamera, &selected, sourceView, &resolutionError);
	if (label) *label = selected;
	if (!camera) return fail(resolutionError + String(" | ") + selected);
 BaseTag *cameraTag=FindRenderTag(camera,kCinecyclesCameraTagId);
 const BaseContainer *td=cameraTag?&cameraTag->GetDataInstanceRef():nullptr;
 const Bool lensOverride=TagOverrides(cameraTag,CC_CAMERA_OVERRIDE_LENS);
 const Bool focusOverride=TagOverrides(cameraTag,CC_CAMERA_OVERRIDE_FOCUS);
 const Bool bokehOverride=TagOverrides(cameraTag,CC_CAMERA_OVERRIDE_BOKEH);
 const Bool legacy=cameraTag && td->GetBool(CC_TAG_ENABLED,true) && LegacyRenderTag(cameraTag);
 Int32 projection=(lensOverride||legacy)?td->GetInt32(CC_CAMERA_PROJECTION):0;
	// These native CameraObject getters also work for BaseDraw-owned editor
	// cameras whose virtual values need not live in an authored BaseContainer.
	const Bool native = camera->IsInstanceOf(Ocamera);
	const Int32 nativeProjection = native ? static_cast<CameraObject *>(camera)->GetProjection() :
		lux::Integer(*camera, CAMERA_PROJECTION, -1);
	const Float aperture = lensOverride ? td->GetFloat(CC_CAMERA_SENSOR,36) : native ? static_cast<CameraObject *>(camera)->GetAperture() : lux::Real(*camera, CAMERAOBJECT_APERTURE);
	const Float focal = lensOverride ? td->GetFloat(CC_CAMERA_FOCAL,36) : native ? static_cast<CameraObject *>(camera)->GetFocus() : lux::Real(*camera, CAMERA_FOCUS);
	const Float shiftX = lensOverride?td->GetFloat(CC_CAMERA_SHIFT_X):lux::Real(*camera, CAMERAOBJECT_FILM_OFFSET_X);
	const Float shiftY = lensOverride?td->GetFloat(CC_CAMERA_SHIFT_Y):lux::Real(*camera, CAMERAOBJECT_FILM_OFFSET_Y);
	const String context = selected + String(" projection=") + String::IntToString(nativeProjection) +
		String(" aperture=") + String::FloatToString(aperture) + String(" focal=") + String::FloatToString(focal) +
		String(" shiftX=") + String::FloatToString(shiftX) + String(" shiftY=") + String::FloatToString(shiftY);
	// Projection: Lens Override (or a legacy tag) chooses explicitly; otherwise the native
	// Cinema/RS projection is mapped (Parallel/RS Orthographic, Spherical, RS Fisheye/Cylindrical).
	CameraLens lens;
	if (lensOverride) { TagCameraLens(*td, lens); projection = lens.projection; }
	else if (legacy) lens.projection = projection;
	else
	{
		String unsupported;
		if (!NativeCameraLens(camera, lens, &unsupported)) return fail(unsupported + String(" ") + context);
		projection = lens.projection;
	}
	if (projection < 0 || projection > Int32(delta::camera_lens::kMaxProjection)) return fail(String("Unsupported Cyclex camera projection. ") + context);

	if (!(aperture > 0 && aperture < 1e9 && focal > 0 && focal < 1e9))
		return fail(String("Camera aperture/focal length is invalid. ") + context);
	PutMatrix(values, camera->GetMgn());
 const Bool rs=camera->IsInstanceOf(Orscamera);
 Float pixelAspect=1;
 if(auto *data=document->GetActiveRenderData()) pixelAspect=lux::Real(*data,RDATA_PIXELASPECT,1);
 if(!(pixelAspect>0 && pixelAspect<=1000))return fail(String("Invalid Render Settings pixel aspect: ")+String::FloatToString(pixelAspect));
 const Float ratio=Float(width)*pixelAspect/Float(height);
 const Float ax=ratio>=1?ratio:1,ay=ratio>=1?1:1/ratio;
 const Float correction=ratio>=1?1/ratio:1;
 Float fov=2*ATan(.5*aperture*correction/focal);
 const Int32 fit=lensOverride?td->GetInt32(CC_CAMERA_FIT,1):rs?lux::Integer(*camera,RSCAMERAOBJECT_SENSOR_SIZE_FIT_MODE,RSCAMERAOBJECT_SENSOR_SIZE_FIT_MODE_HORIZONTAL):1;
 // Public RS virtual FOV getters implement its sensor-fit model. Reuse them,
 // rather than guessing sensor-vector storage or copying private RS formulas.
 Bool fitFallback=false;
 if(rs && !lensOverride) {const Float computed=lux::Real(*camera,ratio>=1?RSCAMERAOBJECT_FOV_VERTICAL:RSCAMERAOBJECT_FOV_HORIZONTAL,fov);if(computed>0 && computed<3.141592653589793)fov=computed;else fitFallback=true;}
 if(lensOverride)
 {
  if(fit<0 || fit>2)return fail("Invalid Cyclex sensor fit."_s);
  const Bool horizontal=fit==1 || (fit==0 && ratio>=1);
  const Float sensor=horizontal?aperture/Max(1.0,ratio):aperture*Min(1.0,ratio);
  fov=2*ATan(.5*sensor/focal);
 }
 if(!(fov>0 && fov<3.141592653589793))return fail(String("Invalid computed camera FOV. ")+context);
 if(!(shiftX>=-1e6 && shiftX<=1e6 && shiftY>=-1e6 && shiftY<=1e6))return fail(String("Invalid camera lens shift. ")+context);
 PutFloat(values+48,fov);Put32(values+52,UInt32(projection));
 // Adapted LuxC4D screen-window offsets: positive film Y offsets the window down.
 PutFloat(values+56,-ax+2*ax*shiftX);PutFloat(values+60,ax+2*ax*shiftX);
 PutFloat(values+64,-ay-2*ay*shiftY);PutFloat(values+68,ay-2*ay*shiftY);
 PutFloat(values+72,pixelAspect);Put32(values+76,UInt32(Max(0,Min(4,fit))));
 Float distance=focusOverride?td->GetFloat(CC_CAMERA_DISTANCE,2000):lux::Real(*camera,rs?RSCAMERAOBJECT_FOCUS_DISTANCE:CAMERAOBJECT_TARGETDISTANCE,2000);
 const Float offset=focusOverride?td->GetFloat(CC_CAMERA_OFFSET):rs?lux::Real(*camera,RSCAMERAOBJECT_FOCUS_OFFSET,0):0;
 GeData target;
 if((focusOverride ? cameraTag->GetParameter(CreateDescID(DescLevel(CC_CAMERA_TARGET)),target,DESCFLAGS_GET::NONE):
     camera->GetParameter(CreateDescID(DescLevel(rs?RSCAMERAOBJECT_TARGETOBJECT:CAMERAOBJECT_TARGETOBJECT)),target,DESCFLAGS_GET::NONE)) && target.GetType()==DA_ALIASLINK)
 {
  auto *linked=target.GetLink(document);
  if(linked && linked->IsInstanceOf(Obase))
  {
   const Matrix m=camera->GetMgn();const Vector forward=m.sqmat.v3;
   const Float length=Sqrt(Dot(forward,forward));
   if(length>0)distance=Abs(Dot(static_cast<BaseObject*>(linked)->GetMgn().off-m.off,forward/length));
  }
 }
 distance=(distance+offset)*kScale;
 const Bool dof=(focusOverride?td->GetBool(CC_CAMERA_DOF):(rs && lux::Integer(*camera,RSCAMERAOBJECT_BOKEH_ENABLED,0)!=0)) && projection==0;
 Float fnumber=focusOverride?td->GetFloat(CC_CAMERA_FNUMBER,8):lux::Real(*camera,rs?RSCAMERAOBJECT_FNUMBER_VALUE:CAMERAOBJECT_FNUMBER_VALUE,8);
 if(!dof) {if(!(distance>0 && distance<=1e9))distance=10;if(!(fnumber>0 && fnumber<=1e9))fnumber=8;}
 if(!(distance>0 && distance<=1e9 && fnumber>0 && fnumber<=1e9))return fail(String("Invalid focus distance/f-number. ")+context+String(" focus=")+String::FloatToString(distance)+String(" f-number=")+String::FloatToString(fnumber));
 const Int32 shape=rs?lux::Integer(*camera,RSCAMERAOBJECT_APERTURE_SHAPE,RSCAMERAOBJECT_APERTURE_SHAPE_CIRCULAR):0;
 const UInt32 blades=!dof?0:bokehOverride?UInt32(td->GetInt32(CC_CAMERA_BLADES)):dof && shape==RSCAMERAOBJECT_APERTURE_SHAPE_BLADED?UInt32(lux::Integer(*camera,RSCAMERAOBJECT_APERTURE_BLADES,6)):0;
 Float angle=bokehOverride?td->GetFloat(CC_CAMERA_ROTATION):rs?lux::Real(*camera,RSCAMERAOBJECT_APERTURE_ANGLE,0):0;
 Float aspect=bokehOverride?td->GetFloat(CC_CAMERA_ASPECT,1):rs?lux::Real(*camera,RSCAMERAOBJECT_APERTURE_ASPECT,1):1;
 if(!dof) {if(!(aspect>0 && aspect<=1000))aspect=1;if(!(angle>=-1e9 && angle<=1e9))angle=0;}
 if((blades && (blades<3||blades>128)) || !(aspect>0 && aspect<=1000) || !(angle>=-1e9 && angle<=1e9))return fail(String("Invalid analytic bokeh parameters. ")+context);
 // Blender/Cycles perspective aperture radius = lens(mm)*1e-3/(2*f-stop).
 PutFloat(values+80,distance);PutFloat(values+84,dof?focal*.001/(2*fnumber):0);
 Put32(values+88,blades);PutFloat(values+92,angle);PutFloat(values+96,aspect);
 PutFloat(values+100,focal);PutFloat(values+104,fnumber);
 // Camera field 8. Ortho scale = world units per viewplane unit; the viewplane's horizontal
 // half extent is ax, so the frame width is exactly the C4D/RS parallel width (1024/zoom).
 if(!(lens.orthoWidth>0 && lens.orthoWidth<1e12))return fail(String("Invalid orthographic width. ")+context);
 if(!(lens.fisheyeFov>0 && lens.fisheyeFov<=6.2832 && lens.fisheyeLens>0 && lens.fisheyeLens<1e6))return fail(String("Invalid fisheye FOV/lens. ")+context);
 if(!(lens.latMin>=-1.5708 && lens.latMin<lens.latMax && lens.latMax<=1.5708 && lens.lonMin>=-6.2832 && lens.lonMin<lens.lonMax && lens.lonMax<=6.2832))
  return fail(String("Invalid panorama latitude/longitude range. ")+context);
 Float nearClip=1e-5,farClip=1e5; // Cycles defaults = clipping off
 if(lux::Integer(*camera,CAMERAOBJECT_NEAR_CLIPPING_ENABLE,0))nearClip=Max(1e-5,lux::Real(*camera,CAMERAOBJECT_NEAR_CLIPPING,0)*kScale);
 if(lux::Integer(*camera,CAMERAOBJECT_FAR_CLIPPING_ENABLE,0))farClip=lux::Real(*camera,CAMERAOBJECT_FAR_CLIPPING,1e7)*kScale;
 if(!(farClip>nearClip && farClip<1e12))return fail(String("Camera far clipping must be beyond near clipping. ")+context);
 PutFloat(values+108,lens.orthoWidth*kScale*.5/ax);PutFloat(values+112,lens.fisheyeFov);PutFloat(values+116,lens.fisheyeLens);
 PutFloat(values+120,lens.latMin);PutFloat(values+124,lens.latMax);PutFloat(values+128,lens.lonMin);PutFloat(values+132,lens.lonMax);
 PutFloat(values+136,nearClip);PutFloat(values+140,farClip);Put32(values+144,0);
 if(warning)
 {
  *warning=String();
  if(rs && !focusOverride) *warning="RS focus uses saved manual distance or linked target; autofocus is not evaluated. Exposure/post effects are not translated."_s;
  if(fitFallback)*warning+=" RS virtual sensor-fit FOV was unavailable; aperture/focal-length fallback used."_s;
  if(rs && !bokehOverride && shape==RSCAMERAOBJECT_APERTURE_SHAPE_IMAGE)*warning+=" Image bokeh uses a circular aperture."_s;
  if(rs && lux::Integer(*camera,RSCAMERAOBJECT_LENS_DISTORTION_ENABLED,0))*warning+=" Lens distortion is not translated."_s;
 }
	identity = UInt64(reinterpret_cast<UInt>(camera)); // Main-thread identity only.
	return true;
}

PreviewSceneCache *
CreatePreviewSceneCache(BaseDocument *source, BaseDocument *clone)
{
	PreviewSceneCache *cache = nullptr;
	iferr_scope_handler
	{
		DeleteObj(cache);
		return nullptr;
	};
	cache = NewObjClear(PreviewSceneCache);
	if (!cache)
		return nullptr;
	cache->source = source;
	cache->time = source->GetTime();
	cache->guard = CacheGuard(source);
	cache->documentDirty = source->GetDirty(DIRTYFLAGS::DATA);
	BaseObject *original = source->GetFirstObject(), *copy = clone->GetFirstObject();
	while (original && copy)
	{
		if (original->GetType() != copy->GetType())
		{
			DeleteObj(cache);
			return nullptr;
		}
		// Unknown generators/deformers/expressions can depend on camera, lights or
		// materials. Keep their full evaluated export until dependencies are mapped.
		const Int32 type = original->GetType();
		if (type != Opolygon && type != Onull && type != Ocamera && type != Olight && type != Ostage &&
				type != Ocube && type != Osphere && type != Ocylinder && type != Ocone && type != Oplane &&
				type != Otorus && type != Ocapsule && type != Opyramid && type != Odisc && type != Oplatonic)
		{
			DeleteObj(cache);
			return nullptr;
		}
		for (BaseTag *tag = original->GetFirstTag(); tag; tag = tag->GetNext())
		{
			if (tag->GetInfo() & TAG_EXPRESSION)
			{
				DeleteObj(cache);
				return nullptr;
			}
		}
		const LayerData *layer = original->GetLayerData(source);
		cache->objects.Append(PreviewSceneCache::ObjectState{
			original, copy, GeometryDirty(original), original->GetMg(), !layer || layer->render }) iferr_return;
		original = NextObject(original);
		copy = NextObject(copy);
	}
	if (original || copy)
	{
		DeleteObj(cache);
		return nullptr;
	}
	BaseMaterial *material = source->GetFirstMaterial(), *materialCopy = clone->GetFirstMaterial();
	while (material && materialCopy)
	{
		cache->sourceMaterials.Append(material) iferr_return;
		cache->cloneMaterials.Append(materialCopy) iferr_return;
		material = material->GetNext();
		materialCopy = materialCopy->GetNext();
	}
	if (material || materialCopy)
	{
		DeleteObj(cache);
		return nullptr;
	}
	return cache;
}
void
FreePreviewSceneCache(PreviewSceneCache *& cache)
{
	DeleteObj(cache);
}

Bool
RefreshPreviewSnapshot(PreviewSceneCache *cache,
											 BaseDocument *source,
											 Int32 width,
											 Int32 height,
											 Bool clay,
											 Bytes& output)
{
	iferr_scope_handler
	{
		return false;
	};
	if (!cache || !cache->ready || source != cache->source || cache->clay != clay ||
			source->GetTime() != cache->time || CacheGuard(source) != cache->guard ||
			source->GetDirty(DIRTYFLAGS::DATA) != cache->documentDirty)
		return false;
	Int index = 0;
	for (BaseObject *object = source->GetFirstObject(); object; object = NextObject(object), ++index)
	{
		if (index >= cache->objects.GetCount() || object != cache->objects[index].source ||
				GeometryDirty(object) != cache->objects[index].dirty)
			return false;
		const LayerData *layer = object->GetLayerData(source);
		if ((!layer || layer->render) != cache->objects[index].layerRender)
			return false;
	}
	if (index != cache->objects.GetCount())
		return false;
	index = 0;
	for (BaseMaterial *material = source->GetFirstMaterial(); material; material = material->GetNext(), ++index)
	{
		if (index >= cache->sourceMaterials.GetCount() || material != cache->sourceMaterials[index])
			return false;
		// Material-driven displacement can change evaluated geometry.
		if (material->IsInstanceOf(Mmaterial) && lux::Integer(*material, MATERIAL_USE_DISPLACEMENT))
			return false;
	}
	if (index != cache->sourceMaterials.GetCount())
		return false;
	BaseObject *camera = RenderCamera(source);
	if (!camera || width <= 0 || height <= 0)
		return false;
	Int32 projection = 0;
 if(BaseTag *tag=FindRenderTag(camera,kCinecyclesCameraTagId))
  if(TagOverrides(tag,CC_CAMERA_OVERRIDE_LENS) || TagOverrides(tag,CC_CAMERA_OVERRIDE_FOCUS) || TagOverrides(tag,CC_CAMERA_OVERRIDE_BOKEH))return false;
	if (BaseTag *tag = FindRenderTag(camera, kCinecyclesCameraTagId))
		if (tag->GetDataInstanceRef().GetBool(CC_TAG_ENABLED) && LegacyRenderTag(tag))
			projection = tag->GetDataInstanceRef().GetInt32(CC_CAMERA_PROJECTION);
	const Float aperture = lux::Real(*camera, CAMERAOBJECT_APERTURE), focal = lux::Real(*camera, CAMERA_FOCUS);
	if (projection < 0 || projection > 1 ||
			(projection == 0 && lux::Integer(*camera, CAMERA_PROJECTION) != Pperspective) ||
			lux::Real(*camera, CAMERAOBJECT_FILM_OFFSET_X) != 0 ||
			lux::Real(*camera, CAMERAOBJECT_FILM_OFFSET_Y) != 0 || !(aperture > 0 && focal > 0))
		return false;
	Exporter controls;
	controls.document = source;
	controls.clay = clay;
	controls.renderInit.Init(source);
	OcioConverter *converter = nullptr;
	finally
	{
		DeleteObj(converter);
	};
	if (lux::Integer(*source, DOCUMENT_COLOR_MANAGEMENT) == DOCUMENT_COLOR_MANAGEMENT_OCIO)
	{
		converter = OcioConverter::Init(source) iferr_return;
	}
	controls.ocio = converter;
	// Reuse exactly the full export's material evaluator and native light adapter.
	// Do not invoke Hierarchy::Run (or Phong/cache generation) on the live document.
	maxon::BaseArray<UInt32> slots;
	for (Int sourceIndex : cache->slots)
	{
		const UInt32 slot =
			controls.MaterialSlot(sourceIndex < 0 ? nullptr : cache->sourceMaterials[sourceIndex]) iferr_return;
		slots.Append(slot) iferr_return;
	}
	for (Int sourceIndex : cache->lamps)
	{
		BaseObject *light = cache->objects[sourceIndex].source;
		Inherited inherited;
		const Int before = controls.lights.GetCount();
		if (!controls.Do(&inherited, light, light->GetMg(), false) || controls.lights.GetCount() != before + 1)
			return false;
	}
	if (controls.lights.IsEmpty())
	{
		PointLight light;
		light.position = camera->GetMgn().off * kScale;
		light.strength = Vector(100);
		controls.lights.Append(light) iferr_return;
	}
	output.Resize(cache->snapshot.GetCount()) iferr_return;
	CopyMem(cache->snapshot.GetFirst(), output.GetFirst(), output.GetCount());
	UChar *data = output.GetFirst();
	PutMatrix(data + 12, camera->GetMgn());
	const Float correction = width >= height ? Float(height) / Float(width) : 1.0;
	PutFloat(data + 60, 2.0 * ATan(0.5 * aperture * correction / focal));
	PutVector(data + 112, controls.materials[slots[0]].color);
	PutVector(data + 124, controls.lights[0].position);
	PutVector(data + 136, controls.lights[0].strength);
	Put32(data + cache->lightEnd - 4, UInt32(projection));
	for (Int i = 0; i < slots.GetCount(); ++i)
		WriteMaterial(data + cache->lightEnd + 4 + i * 52, controls.materials[slots[i]]);
	for (Int i = 0; i < controls.lights.GetCount(); ++i)
		WriteLight(data + cache->geometryBytes + 4 + i * 84, controls.lights[i]);
	const Int shadeStart = cache->lightEnd + 4 + cache->slots.GetCount() * 52;
	for (Int i = 0; i < cache->ranges.GetCount(); ++i)
	{
		const auto& owner = cache->objects[cache->owners[i]];
		const Matrix current = owner.source->GetMg();
		if (current == owner.matrix)
			continue;
		const Float oldDet = Dot(Cross(owner.matrix.sqmat.v1, owner.matrix.sqmat.v2), owner.matrix.sqmat.v3);
		const Float newDet = Dot(Cross(current.sqmat.v1, current.sqmat.v2), current.sqmat.v3);
		// Winding or degeneracy can change topology. Reuse the full Phong path then.
		if (!(Abs(oldDet) > 1.0e-12 && Abs(newDet) > 1.0e-12) || (oldDet < 0) != (newDet < 0))
			return false;
		Matrix delta = current * ~owner.matrix;
		delta.off *= kScale;
		const auto normalMatrix = (~delta.sqmat).GetTransposed();
		const auto& range = cache->ranges[i];
		for (Int vertex = range.firstPoint; vertex < range.firstPoint + range.pointCount; ++vertex)
		{
			UChar *point = data + 156 + vertex * 12;
			PutVector(point, delta * ReadVector(point));
		}
		for (Int triangle = range.firstTriangle; triangle < range.firstTriangle + range.triangleCount; ++triangle)
		{
			UChar *surface = data + shadeStart + triangle * 44;
			if (!surface[4])
				continue;
			for (Int corner = 0; corner < 3; ++corner)
			{
				UChar *record = surface + 8 + corner * 12;
				const Vector normal = normalMatrix * ReadVector(record);
				const Float length = normal.GetLength();
				if (!(length > 1.0e-12 && length < 1.0e30))
					return false;
				PutVector(record, normal / length);
			}
		}
	}
	return true;
}

Bool
ExportSnapshot(BaseDocument *document,
							 BaseThread *thread,
							 Int32 width,
							 Int32 height,
							 Bytes& output,
							 String& error,
							 const ExportOptions& options)
{
	iferr_scope_handler
	{
		error = "Could not allocate or convert the scene snapshot."_s;
		return false;
	};
	if (!document || width <= 0 || height <= 0)
		return false;
	RenderData *renderData = document->GetActiveRenderData();
	if (!renderData || Abs(lux::Real(*renderData, RDATA_PIXELASPECT, 1.0) - 1.0) > 0.00001)
	{
		error = "The first scene bridge supports square output pixels only."_s;
		return false;
	}
	Exporter exporter;
	exporter.document = document;
	exporter.thread = thread;
	exporter.clay = options.clay;
	exporter.stableSlots = options.cache != nullptr;
	exporter.renderInit.Init(document);
	OcioConverter *converter = nullptr;
	finally
	{
		DeleteObj(converter);
	};
	const Bool managed = lux::Integer(*document, DOCUMENT_COLOR_MANAGEMENT) == DOCUMENT_COLOR_MANAGEMENT_OCIO;
	if (managed)
	{
		converter = OcioConverter::Init(document) iferr_return;
		exporter.ocio = converter;
	}
	BaseObject *camera = RenderCamera(document, options.useStageCamera);
	if (!camera)
	{
		error = "No render camera is available."_s;
		return false;
	}
 if(BaseTag *tag=FindRenderTag(camera,kCinecyclesCameraTagId))
  if(TagOverrides(tag,CC_CAMERA_OVERRIDE_LENS) || TagOverrides(tag,CC_CAMERA_OVERRIDE_FOCUS) || TagOverrides(tag,CC_CAMERA_OVERRIDE_BOKEH))
  {error="Cyclex camera overrides require the common IPR/Final capture; legacy snapshot cannot represent them."_s;return false;}
	Int32 cameraProjection = 0;
	if (BaseTag *tag = FindRenderTag(camera, kCinecyclesCameraTagId))
	{
		const BaseContainer& data = tag->GetDataInstanceRef();
		if (data.GetBool(CC_TAG_ENABLED) && LegacyRenderTag(tag))
			cameraProjection = data.GetInt32(CC_CAMERA_PROJECTION);
	}
	if (cameraProjection < 0 || cameraProjection > 1)
	{
		error = "Unsupported Cycles camera projection."_s;
		return false;
	}
	if ((cameraProjection == 0 && lux::Integer(*camera, CAMERA_PROJECTION) != Pperspective) ||
			lux::Real(*camera, CAMERAOBJECT_FILM_OFFSET_X) != 0 ||
			lux::Real(*camera, CAMERAOBJECT_FILM_OFFSET_Y) != 0)
	{
		error = "The first bridge supports an unshifted perspective camera."_s;
		return false;
	}
	const Float aperture = lux::Real(*camera, CAMERAOBJECT_APERTURE), focal = lux::Real(*camera, CAMERA_FOCUS);
	if (aperture <= 0 || focal <= 0)
	{
		error = "Invalid camera aperture/focal length."_s;
		return false;
	}
	Inherited initial;
	if (!exporter.Run(document, false, 1.0, false, BUILDFLAGS::EXTERNALRENDERER, &initial, thread))
	{
		error = exporter.error.IsPopulated() ? exporter.error : "Evaluated hierarchy traversal failed."_s;
		return false;
	}
	if (exporter.triangles.IsEmpty())
	{
		error = "No renderable polygon geometry was found."_s;
		return false;
	}
	const Int count = exporter.points.GetCount(), faces = exporter.triangles.GetCount();
	if (exporter.lights.IsEmpty())
	{
		PointLight light;
		light.position = camera->GetMgn().off * kScale;
		light.strength = Vector(100);
		exporter.lights.Append(light) iferr_return;
	}
 for(const auto& light:exporter.lights)
  if(light.type>2 || light.image.IsPopulated() || light.ies.IsPopulated())
  {error="Extended lights require the common IPR/Final capture, not the legacy snapshot."_s;return false;}
	const Int extraLights = exporter.lights.GetCount() - 1;
	const Int geometryBytes = 156 + count * 12 + faces * 12;
	Bool areaScene = options.cache != nullptr; // Stable schema/slot layout for cached IPR updates.
	for (const PointLight& light : exporter.lights)
		areaScene = areaScene || light.type != 0;
	const Int lightStride = areaScene ? 84 : 28;
	Bool richScene = areaScene || cameraProjection != 0;
	for (const PointLight& light : exporter.lights)
		richScene = richScene || Abs(light.radius - 0.1) > 0.0000001;
	Bool principledScene = false;
	for (const Material& material : exporter.materials)
		principledScene = principledScene || material.principled;
	const Int materialStride = (principledScene || areaScene) ? 52 : 24;
	Bool shadedScene = areaScene || principledScene || exporter.hasSmooth || exporter.materials.GetCount() > 1;
	for (const Material& material : exporter.materials)
		shadedScene = shadedScene || material.emission.GetLength() > 0;
	const Int lightEnd = geometryBytes + 8 + exporter.lights.GetCount() * lightStride;
	const Int bytes = shadedScene ? lightEnd + 4 + exporter.materials.GetCount() * materialStride + faces * 44
																: geometryBytes + (richScene ? 8 + exporter.lights.GetCount() * lightStride
																														 : (extraLights ? 4 + extraLights * 24 : 0));
	if (bytes > scene_limits::kMaxSnapshotBytes)
	{
		error = String("Scene snapshot needs ") + String::IntToString((bytes + 1048575) / 1048576) +
						String(" MiB; current budget is 1024 MiB (") + String::IntToString(count) + String(" points, ") +
						String::IntToString(faces) +
						String(" triangles). Reduce subdivision or exclude objects with the Cyclex Object tag.");
		return false;
	}
	output.Resize(bytes) iferr_return;
	ClearMem(output.GetFirst(), bytes);
	UChar *data = output.GetFirst();
	Put32(data,
				areaScene ? 6 : (principledScene ? 5 : (shadedScene ? 4 : (richScene ? 3 : (extraLights ? 2 : 1)))));
	Put32(data + 4, 1);
	const Matrix cameraMatrix = camera->GetMgn();
	PutMatrix(data + 12, cameraMatrix);
	const Float correction = width >= height ? static_cast<Float>(height) / static_cast<Float>(width) : 1.0;
	PutFloat(data + 60, 2.0 * ATan(0.5 * aperture * correction / focal));
	PutMatrix(data + 64, Matrix());
	PutVector(data + 112, exporter.diffuse);
	PutVector(data + 124, exporter.lights[0].position);
	PutVector(data + 136, exporter.lights[0].strength);
	if (richScene || shadedScene)
	{
		Put32(data + geometryBytes, UInt32(exporter.lights.GetCount()));
		for (Int i = 0; i < exporter.lights.GetCount(); ++i)
		{
			PutVector(data + geometryBytes + 4 + i * lightStride, exporter.lights[i].position);
			PutVector(data + geometryBytes + 16 + i * lightStride, exporter.lights[i].strength);
			PutFloat(data + geometryBytes + 28 + i * lightStride, exporter.lights[i].radius);
			if (areaScene)
			{
				WriteLight(data + geometryBytes + 4 + i * lightStride, exporter.lights[i]);
			}
		}
		Put32(data + lightEnd - 4, UInt32(cameraProjection));
	}
	else if (extraLights)
	{
		Put32(data + geometryBytes, UInt32(extraLights));
		for (Int i = 0; i < extraLights; ++i)
		{
			PutVector(data + geometryBytes + 4 + i * 24, exporter.lights[i + 1].position);
			PutVector(data + geometryBytes + 16 + i * 24, exporter.lights[i + 1].strength);
		}
	}
	if (shadedScene)
	{
		Put32(data + lightEnd, UInt32(exporter.materials.GetCount()));
		for (Int i = 0; i < exporter.materials.GetCount(); ++i)
		{
			const Material& material = exporter.materials[i];
			UChar *record = data + lightEnd + 4 + i * materialStride;
			const Int colorOffset = (principledScene || areaScene) ? 4 : 0;
			PutVector(record + colorOffset, material.color);
			PutVector(record + colorOffset + 12, material.emission);
			if (principledScene || areaScene)
			{
				WriteMaterial(record, material);
			}
		}
		const Int shadeStart = lightEnd + 4 + exporter.materials.GetCount() * materialStride;
		for (Int i = 0; i < faces; ++i)
		{
			const TriangleShading& surface = exporter.shading[i];
			UChar *record = data + shadeStart + i * 44;
			Put32(record, surface.material);
			Put32(record + 4, surface.smooth ? 1 : 0);
			for (Int32 corner = 0; corner < 3; ++corner)
				PutVector(record + 8 + corner * 12, surface.normals[corner]);
		}
	}
	Put32(data + 148, static_cast<UInt32>(count));
	Put32(data + 152, static_cast<UInt32>(faces));
	for (Int i = 0; i < count; ++i)
		PutVector(data + 156 + i * 12, exporter.points[i]);
	for (Int i = 0; i < faces; ++i)
	{
		UChar *p = data + 156 + count * 12 + i * 12;
		const auto& t = exporter.triangles[i];
		Put32(p, t.a);
		Put32(p + 4, t.b);
		Put32(p + 8, t.c);
	}
	if (PreviewSceneCache *cache = options.cache)
	{
		cache->ready = false;
		cache->slots.Reset();
		cache->lamps.Reset();
		cache->ranges.Reset();
		cache->owners.Reset();
		Bool mapped = true;
		for (BaseMaterial *material : exporter.materialSources)
		{
			Int index = -1;
			for (Int i = 0; i < cache->cloneMaterials.GetCount(); ++i)
			{
				if (cache->cloneMaterials[i] == material)
				{
					index = i;
					break;
				}
			}
			if (material && index < 0)
				mapped = false;
			cache->slots.Append(index) iferr_return;
		}
		for (BaseObject *light : exporter.lightSources)
		{
			Int index = -1;
			for (Int i = 0; i < cache->objects.GetCount(); ++i)
			{
				if (cache->objects[i].clone == light)
				{
					index = i;
					break;
				}
			}
			if (index < 0)
				mapped = false;
			cache->lamps.Append(index) iferr_return;
		}
		Int sourceLights = 0;
		for (const auto& object : cache->objects)
			if (object.source->IsInstanceOf(Olight))
				++sourceLights;
		// Hidden/excluded lights may become enabled; require a fresh capture then.
		mapped = mapped && sourceLights == cache->lamps.GetCount();
		for (const GeometryRange& range : exporter.ranges)
		{
			Int index = -1;
			for (BaseObject *owner = range.owner; owner && index < 0; owner = owner->GetCacheParent())
			{
				for (Int i = 0; i < cache->objects.GetCount(); ++i)
				{
					if (cache->objects[i].clone == owner)
					{
						index = i;
						break;
					}
				}
			}
			if (index < 0)
				mapped = false;
			cache->ranges.Append(range) iferr_return;
			cache->owners.Append(index) iferr_return;
		}
		if (mapped && !cache->slots.IsEmpty())
		{
			cache->snapshot.Resize(bytes) iferr_return;
			CopyMem(data, cache->snapshot.GetFirst(), bytes);
			cache->geometryBytes = geometryBytes;
			cache->lightEnd = lightEnd;
			cache->clay = options.clay;
			cache->ready = true;
		}
	}
	GePrint(
		"Cyclex snapshot: uniform Principled, native diffuse/emission and Polygon Selection. Image Texture is supported by incremental IPR; legacy offline snapshots still need the separate material adapter. Automatic PBR/Reflectance applies to incremental IPR. Point-light intensity remains approximate."_s);
	return true;
}
#include "scene_events.inc"  // SP1: Event-driven updates (must be before scene_incremental.inc)
#include "scene_incremental.inc"
#include "final_capture.inc"
}
