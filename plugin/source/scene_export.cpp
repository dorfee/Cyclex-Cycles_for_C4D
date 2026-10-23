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
#include "c4d_basematerial.h"
#include "c4d_basetag.h"
#include "c4d_shader.h"
#include "ddoc.h"
#include "mmaterial.h"
#include "ocamera.h"
#include "olight.h"
#include "ostage.h"
#include "scene_bridge.h"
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
struct Material
{
	Vector color = Vector(0.8), emission = Vector(0);
};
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
};
struct Inherited
{
	Bool visible = true;
	BaseMaterial *material = nullptr;
	Bool excluded = false;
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
class Exporter final : public Hierarchy
{
public:
	BaseDocument *document = nullptr;
	BaseThread *thread = nullptr;
	const OcioConverter *ocio = nullptr;
	InitRenderStruct renderInit;
	maxon::BaseArray<Vector> points;
	maxon::BaseArray<Triangle> triangles;
	maxon::BaseArray<Material> materials;
	maxon::BaseArray<TriangleShading> shading;
	Bool hasSmooth = false;
	Bool clay = false;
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
		Material value;
		if (source && !clay)
		{
			if (!source->IsInstanceOf(Mmaterial) || source->GetFirstShader())
			{
				Fail(
					"Only uniform Standard color/luminance materials are translated; texture/node graphs need the next adapter."_s);
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
			}
			value.color =
				lux::Integer(*source, MATERIAL_USE_COLOR) != 0
					? Linear(lux::Vector(*source, MATERIAL_COLOR_COLOR)) * lux::Real(*source, MATERIAL_COLOR_BRIGHTNESS)
					: Vector(0);
			if (lux::Integer(*source, MATERIAL_USE_LUMINANCE) != 0)
				value.emission = Linear(lux::Vector(*source, MATERIAL_LUMINANCE_COLOR)) *
												 lux::Real(*source, MATERIAL_LUMINANCE_BRIGHTNESS);
		}
		auto valid = [](const Vector& v, Float maximum) -> Bool
		{ return v.x >= 0 && v.y >= 0 && v.z >= 0 && v.x <= maximum && v.y <= maximum && v.z <= maximum; };
		if (!valid(value.color, 1) || !valid(value.emission, 1.0e9))
		{
			Fail("Material color/emission is outside supported finite linear ranges."_s);
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
		}
		for (Int i = 0; i < materials.GetCount(); ++i)
			if ((materials[i].color - value.color).GetLength() < 0.000001 &&
					(materials[i].emission - value.emission).GetLength() < 0.000001)
				return UInt32(i);
		if (materials.GetCount() >= 4096)
		{
			Fail("Scene exceeds 4096 material slots."_s);
			return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
		}
		const UInt32 result = UInt32(materials.GetCount());
		materials.Append(value) iferr_return;
		if (result == 0)
			diffuse = value.color; // Keep the validated legacy prefix.
		return result;
	}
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
				if (!lux::Text(*tag, TEXTURETAG_RESTRICTION).IsPopulated())
					state.material = static_cast<TextureTag *>(tag)->GetMaterial();
			}
		}
		if (BaseTag *tag = FindRenderTag(object, kCinecyclesObjectTagId))
		{
			const BaseContainer& data = tag->GetDataInstanceRef();
			state.excluded = state.excluded || (data.GetBool(CC_TAG_ENABLED) && data.GetBool(CC_OBJECT_EXCLUDE));
		}
		if (control || !state.visible || state.excluded)
			return true;
		const LayerData *layer = object->GetLayerData(document);
		if (layer && !layer->render)
			return true;
		if (object->IsInstanceOf(Olight))
		{
			if (!object->GetDeformMode() || lux::Integer(*object, LIGHT_NOLIGHTRADIATION) != 0)
				return true;
			if (lux::Integer(*object, LIGHT_TYPE) != LIGHT_TYPE_OMNI)
				return Fail(
					"This bridge currently translates Omni lights; other light types are not yet supported."_s);
			if (lights.GetCount() >= 4096)
				return Fail("Scene exceeds 4096 Omni lights."_s);
			PointLight light;
			light.position = mg.off * kScale;
			light.strength =
				Linear(lux::Vector(*object, LIGHT_COLOR)) * lux::Real(*object, LIGHT_BRIGHTNESS) * 100.0;
			if (BaseTag *tag = FindRenderTag(object, kCinecyclesLightTagId))
			{
				const BaseContainer& data = tag->GetDataInstanceRef();
				if (data.GetBool(CC_TAG_ENABLED))
				{
					const Float multiplier = data.GetFloat(CC_LIGHT_MULTIPLIER, 1.0);
					light.radius = data.GetFloat(CC_LIGHT_RADIUS, 10.0) * kScale;
					if (!(multiplier >= 0 && multiplier <= 1000000 && light.radius >= 0 && light.radius <= 1000000))
						return Fail("Invalid Cycles light multiplier/radius."_s);
					light.strength *= multiplier;
				}
			}
			lights.Append(light) iferr_return;
			return true;
		}
		if (object->IsInstanceOf(Osky) || object->IsInstanceOf(Ofloor) || object->IsInstanceOf(Oenvironment))
			return Fail(
				"Sky, infinite Floor and Environment require a later scene schema; use polygon geometry and an Omni light for this bridge."_s);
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
		if (points.GetCount() + count > 1000000 || triangles.GetCount() + static_cast<Int64>(faces) * 2 > 1000000)
			return Fail("Scene exceeds the bounded snapshot geometry limits."_s);
		// Reuse C4D's assignments and selection data, retaining TextureTag order.
		const UInt32 inheritedSlot = MaterialSlot(state.material) iferr_return;
		maxon::BaseArray<UInt32> faceMaterials;
		faceMaterials.Resize(faces) iferr_return;
		for (Int32 i = 0; i < faces; ++i)
			faceMaterials[i] = inheritedSlot;
		for (BaseTag *tag = clay ? nullptr : object->GetFirstTag(); tag; tag = tag->GetNext())
		{
			if (!tag->IsInstanceOf(Ttexture))
				continue;
			const String restriction = lux::Text(*tag, TEXTURETAG_RESTRICTION);
			const UInt32 slot = MaterialSlot(static_cast<TextureTag *>(tag)->GetMaterial()) iferr_return;
			const BaseSelect *selection = nullptr;
			if (restriction.IsPopulated())
			{
				for (BaseTag *candidate = object->GetFirstTag(); candidate; candidate = candidate->GetNext())
				{
					if (candidate->IsInstanceOf(Tpolygonselection) && candidate->GetName() == restriction)
					{
						selection = static_cast<SelectionTag *>(candidate)->GetBaseSelect();
						break;
					}
				}
				if (!selection)
					return Fail("TextureTag references an unavailable polygon selection."_s);
			}
			for (Int32 i = 0; i < faces; ++i)
				if (!selection || selection->IsSelected(i))
					faceMaterials[i] = slot;
		}
		// LuxC4D's ready CreatePhongNormals path; explicit NormalTag has priority.
		auto *normalTag = static_cast<NormalTag *>(FindRenderTag(object, Tnormal));
		if (normalTag && normalTag->GetDataCount() != faces)
			return Fail("NormalTag polygon count does not match evaluated geometry."_s);
		Vector32 *phong = nullptr;
		finally
		{
			DeleteMem(phong);
		};
		if (!normalTag && FindRenderTag(object, Tphong))
		{
			if (!object->GetTag(Tphong))
			{
				// The entire export operates on our clone, never the user's document.
				BaseTag *copy =
					static_cast<BaseTag *>(FindRenderTag(object, Tphong)->GetClone(COPYFLAGS::NONE, nullptr));
				if (!copy)
					return Fail("Could not copy Phong settings onto the evaluated cache."_s);
				object->InsertTag(copy);
			}
			phong = mesh->CreatePhongNormals();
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
		for (Int32 i = 0; i < count; ++i)
		{
			points.Append((mg * vertices[i]) * kScale) iferr_return;
		}
		// LuxC4D converts C4D winding a,b,c -> a,c,b. When baking a mirrored
		// object matrix into points, compensate determinant parity as Cycles would.
		const Bool mirrored = Dot(Cross(mg.sqmat.v1, mg.sqmat.v2), mg.sqmat.v3) < 0;
		auto add = [&](Int32 a, Int32 b, Int32 c, Int32 ca, Int32 cb, Int32 cc, Int32 face) -> maxon::Result<void>
		{
			iferr_scope;
			if (a < 0 || b < 0 || c < 0 || a >= count || b >= count || c >= count)
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
			if (a == b || b == c || a == c)
				return maxon::OK;
			TriangleShading surface;
			surface.material = faceMaterials[face];
			surface.smooth = smooth;
			if (smooth)
			{
				Vector local[4];
				if (normalTag)
				{
					NormalStruct normals;
					const auto handle = normalTag->GetDataAddressR();
					if (!handle)
						return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
					NormalTag::Get(handle, face, normals);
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
				const Vector edge1 = points[base + UInt32(mirrored ? b : c)] - points[base + UInt32(a)];
				const Vector edge2 = points[base + UInt32(mirrored ? c : b)] - points[base + UInt32(a)];
				const Float orientation = Dot(sourceNormal, Cross(edge1, edge2)) < 0 ? -1.0 : 1.0;
				const Int32 corners[3] = { ca, mirrored ? cb : cc, mirrored ? cc : cb };
				for (Int32 i = 0; i < 3; ++i)
				{
					const Vector n = normalMatrix * local[corners[i]];
					const Float length = n.GetLength();
					if (!(length > 1.0e-12 && length < 1.0e30))
					{
						Fail("Invalid evaluated surface normal."_s);
						return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION);
					}
					surface.normals[i] = (n / length) * orientation;
				}
			}
			triangles.Append(Triangle{
				base + UInt32(a), base + UInt32(mirrored ? b : c), base + UInt32(mirrored ? c : b) }) iferr_return;
			shading.Append(surface) iferr_return;
			return maxon::OK;
		};
		for (Int32 i = 0; i < faces; ++i)
		{
			const CPolygon& p = polygons[i];
			add(p.a, p.b, p.c, 0, 1, 2, i) iferr_return;
			if (p.c != p.d)
			{
				add(p.a, p.c, p.d, 0, 2, 3, i) iferr_return;
			}
		}
		return true;
	}
};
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
	exporter.renderInit.Init(document);
	const Bool managed = lux::Integer(*document, DOCUMENT_COLOR_MANAGEMENT) == DOCUMENT_COLOR_MANAGEMENT_OCIO;
	if (managed)
	{
		exporter.ocio = OcioConverter::Init(document) iferr_return;
	}
	CameraObject *camera = nullptr;
	// Adapted LuxC4D stage camera -> render BaseDraw -> editor camera fallback.
	BaseObject *stage = document->GetHighest(Ostage, false);
	if (stage && stage->GetDeformMode())
		camera =
			static_cast<CameraObject *>(stage->GetDataInstanceRef().GetLink(STAGEOBJECT_CLINK, document, Ocamera));
	BaseDraw *view = document->GetRenderBaseDraw();
	if (!camera && view)
		camera = static_cast<CameraObject *>(view->GetSceneCamera(document));
	if (!camera && view)
		camera = static_cast<CameraObject *>(view->GetEditorCamera());
	if (!camera || !camera->IsInstanceOf(Ocamera))
	{
		error = "No render camera is available."_s;
		return false;
	}
	Int32 cameraProjection = 0;
	if (BaseTag *tag = FindRenderTag(camera, kCinecyclesCameraTagId))
	{
		const BaseContainer& data = tag->GetDataInstanceRef();
		if (data.GetBool(CC_TAG_ENABLED))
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
	const Int extraLights = exporter.lights.GetCount() - 1;
	const Int geometryBytes = 156 + count * 12 + faces * 12;
	Bool richScene = cameraProjection != 0;
	for (const PointLight& light : exporter.lights)
		richScene = richScene || Abs(light.radius - 0.1) > 0.0000001;
	Bool shadedScene = exporter.hasSmooth || exporter.materials.GetCount() > 1;
	for (const Material& material : exporter.materials)
		shadedScene = shadedScene || material.emission.GetLength() > 0;
	const Int lightEnd = geometryBytes + 8 + exporter.lights.GetCount() * 28;
	const Int bytes = shadedScene ? lightEnd + 4 + exporter.materials.GetCount() * 24 + faces * 44
																: geometryBytes + (richScene ? 8 + exporter.lights.GetCount() * 28
																														 : (extraLights ? 4 + extraLights * 24 : 0));
	if (bytes > 16 * 1024 * 1024 - 24)
	{
		error = "Serialized scene exceeds the IPC payload limit."_s;
		return false;
	}
	output.Resize(bytes) iferr_return;
	ClearMem(output.GetFirst(), bytes);
	UChar *data = output.GetFirst();
	Put32(data, shadedScene ? 4 : (richScene ? 3 : (extraLights ? 2 : 1)));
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
			PutVector(data + geometryBytes + 4 + i * 28, exporter.lights[i].position);
			PutVector(data + geometryBytes + 16 + i * 28, exporter.lights[i].strength);
			PutFloat(data + geometryBytes + 28 + i * 28, exporter.lights[i].radius);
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
			PutVector(data + lightEnd + 4 + i * 24, exporter.materials[i].color);
			PutVector(data + lightEnd + 16 + i * 24, exporter.materials[i].emission);
		}
		const Int shadeStart = lightEnd + 4 + exporter.materials.GetCount() * 24;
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
	GePrint(
		"Cinecycles: uniform diffuse/luminance material slots and C4D surface normals; reflection layers, textures and UV are not yet translated. Point-light intensity remains approximate."_s);
	return true;
}
}
