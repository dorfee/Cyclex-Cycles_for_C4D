/*
 * LuxC4D tag registration/Init/GetDDescription patterns adapted for Cinecycles.
 * Copyright Marcus Spranger (abstrax). GPL-3.0-or-later.
 * Original sources: LuxC4D src/luxc4dcameratag.cpp, luxc4dlighttag.cpp.
 * This file is free software under the GNU GPL, version 3 or (at your option)
 * any later version; without any warranty. See LICENSE and PROVENANCE.md.
 */
#include "c4d.h"
#include "olight.h"
#include "c4d_resource.h"
#include "plugin_ids.h"
#include "plugin_icons.h"
#include "scene_objects.h"
#include "feedback.h"
#include "../res/description/cc_future_ids.h"
#include "../res/description/tcccamera.h"
#include "../res/description/tcclight.h"
#include "../res/description/tccobject.h"
#include "object_settings.h"
#include "tag_settings.h"

namespace cinecycles
{
using namespace cinema;
namespace
{
Bool
Suitable(const BaseObject *object, Int32 type)
{
	if (!object)
		return false;
	if (type == kCinecyclesCameraTagId)
		return object->IsInstanceOf(Ocamera) || object->IsInstanceOf(Orscamera);
	if (type == kCinecyclesLightTagId)
		return IsSceneLight(object);
	return !object->IsInstanceOf(Ocamera) && !object->IsInstanceOf(Orscamera) && !IsSceneLight(object);
}
class RenderTag final : public TagData
{
	INSTANCEOF(RenderTag, TagData)
public:
	static NodeData *Alloc()
	{
		return NewObjClear(RenderTag);
	}
	Bool Init(GeListNode *node, Bool clone) override
	{
		if (!node)
			return false;
		if (clone)
			return true;
		auto *tag = static_cast<BaseTag *>(node);
		auto& data = tag->GetDataInstanceRef();
		data.SetBool(CC_TAG_ENABLED, true);
		if (tag->GetType() == kCinecyclesCameraTagId)
			InitCameraTag(data);
		if (tag->GetType() == kCinecyclesLightTagId)
		{
			InitLightTag(data);
		}
		if (tag->GetType() == kCinecyclesObjectTagId)
			InitObjectTag(data);
		return true;
	}
	Bool Message(GeListNode *node, Int32 type, void *data) override
	{
        if(node && type==MSG_GETALLASSETS && data && node->GetType()==kCinecyclesLightTagId)
        {
            auto *tag=static_cast<BaseTag*>(node);
            auto *assets=static_cast<AssetData*>(data);
            // Stored values, not the OFF group's GetDParameter source mirror.
            // Parameter IDs let Cinema relocate these paths for Save Project/NET.
            for(Int32 id:{CC_LIGHT_TEXTURE,CC_LIGHT_IES_FILE})
            {
                const Filename file=tag->GetDataInstanceRef().GetFilename(id);
                if(file.IsPopulated() && !assets->Find(file,tag) && !assets->Add(file,tag,id,false))return false;
            }
        }
		// Container deserialization precedes document-imported notification. No
		// custom HyperFile payload or Read/Write/CopyTo state is introduced.
		if (node && GeIsMainThread() && (type == MSG_MULTI_DOCUMENTIMPORTED || type == MSG_MENUPREPARE))
		{
			auto *tag = static_cast<BaseTag *>(node);
			if (tag->GetType() == kCinecyclesObjectTagId) MigrateObjectTag(tag->GetDataInstanceRef());
		}
		return SUPER::Message(node, type, data);
	}
 Bool GetDParameter(const GeListNode *node,const DescID& id,GeData& value,DESCFLAGS_GET& flags) const override
 {
  if(node)
  {
   const auto *tag=static_cast<const BaseTag*>(node);
   if(LegacyRenderTag(tag) &&
      ((tag->GetType()==kCinecyclesCameraTagId && id[0].id==CC_CAMERA_NOTE) ||
       (tag->GetType()==kCinecyclesLightTagId && id[0].id==CC_LIGHT_NOTE)))
   {
    value=GeData(String("Legacy tag: stored projection / energy multiplier / radius / spread remain active. Other groups read the source until Override is enabled."));
    flags|=DESCFLAGS_GET::PARAM_GET;return true;
   }
   if(tag->GetType()==kCinecyclesObjectTagId)
   {
    const Int32 p=id[0].id,control=ObjectOverrideControl(p);
    if(p>=CC_OBJECT_CURVES_ROOT && p<=CC_OBJECT_CURVES_SHAPE && tag->GetDataInstanceRef().FindIndex(p)==NOTOK) {
     value=p==CC_OBJECT_CURVES_SHAPE?GeData(Int32(2)):GeData(Float(.1));
     flags|=DESCFLAGS_GET::PARAM_GET;return true; // Read-only defaults for saved tags.
    }
    if(control && control!=CC_OBJECT_OVERRIDE_PARTICLES &&
       !tag->GetDataInstanceRef().GetBool(control))
    {
     const auto state=ResolveObjectSettings(const_cast<BaseObject*>(tag->GetObject()));
     if(p>=CC_OBJECT_RAY_CAMERA && p<=CC_OBJECT_RAY_SHADOW)value=GeData(Bool(state.rays&(1u<<(p-CC_OBJECT_RAY_CAMERA))));
     else if(p==CC_OBJECT_HOLDOUT)value=GeData(Bool(state.holdout));
     else if(p==CC_OBJECT_PASS_ID)value=GeData(Int32(state.passId));
     else if(p==CC_OBJECT_MOTION_TRANSFORM)value=GeData(Bool(state.motionTransform));
     else if(p==CC_OBJECT_MOTION_DEFORM)value=GeData(Bool(state.motionDeform));
     else if(p==CC_OBJECT_LIGHT_GROUP)value=GeData(ResolveLightGroupName(const_cast<BaseObject*>(tag->GetObject())));
     else if(p==CC_OBJECT_EXCLUDE)value=GeData(Bool(state.excluded));
     else if(p==CC_OBJECT_TERMINATOR_GEOMETRY)value=GeData(Float(state.terminatorGeometry));
     else if(p==CC_OBJECT_TERMINATOR_SHADING)value=GeData(Float(state.terminatorShading));
     else return SUPER::GetDParameter(node,id,value,flags);
     flags|=DESCFLAGS_GET::PARAM_GET;return true;
    }
   }
   const Int32 group=TagOverrideControl(tag->GetType(),id[0].id);
   const Bool legacyField=LegacyRenderTag(tag) &&
       (tag->GetType()==kCinecyclesCameraTagId?id[0].id==CC_CAMERA_PROJECTION:
        (id[0].id==CC_LIGHT_MULTIPLIER || id[0].id==CC_LIGHT_RADIUS || id[0].id==CC_LIGHT_SPREAD));
   if(group && !TagOverrides(tag,group) && !legacyField && NativeTagValue(tag,id[0].id,value))
   {flags|=DESCFLAGS_GET::PARAM_GET;return true;}
  }
  return SUPER::GetDParameter(node,id,value,flags);
 }
 Bool SetDParameter(GeListNode *node,const DescID& id,const GeData& value,DESCFLAGS_SET& flags) override
 {
  if(node && GeIsMainThread())
  {
   auto *tag=static_cast<BaseTag*>(node);
   const Int32 p=id[0].id;
   if(tag->GetType()==kCinecyclesObjectTagId &&
      (p==CC_OBJECT_OVERRIDE_VISIBILITY || p==CC_OBJECT_OVERRIDE_MATTE || p==CC_OBJECT_OVERRIDE_GEOMETRY || p==CC_OBJECT_OVERRIDE_ID || p==CC_OBJECT_OVERRIDE_EXCLUSION || p==CC_OBJECT_OVERRIDE_LIGHTGROUP || p==CC_OBJECT_OVERRIDE_MOTION) && value.GetBool())
   {
    auto& d=tag->GetDataInstanceRef();
    // A missing marker identifies a saved tag: preserve all of its authored values.
    const Int32 bit=1<<(p/100-21);
    if(d.FindIndex(CC_OBJECT_SEEDED_GROUPS)!=NOTOK && !(d.GetInt32(CC_OBJECT_SEEDED_GROUPS)&bit) && !d.GetBool(p))
    {
     const auto state=ResolveObjectSettings(const_cast<BaseObject*>(tag->GetObject()));
     if(p==CC_OBJECT_OVERRIDE_VISIBILITY)for(Int32 ray=0;ray<6;++ray)d.SetBool(CC_OBJECT_RAY_CAMERA+ray,(state.rays&(1u<<ray))!=0);
     if(p==CC_OBJECT_OVERRIDE_MATTE)d.SetBool(CC_OBJECT_HOLDOUT,state.holdout);
     if(p==CC_OBJECT_OVERRIDE_GEOMETRY){d.SetFloat(CC_OBJECT_TERMINATOR_GEOMETRY,state.terminatorGeometry);d.SetFloat(CC_OBJECT_TERMINATOR_SHADING,state.terminatorShading);}
     if(p==CC_OBJECT_OVERRIDE_ID)d.SetInt32(CC_OBJECT_PASS_ID,Int32(state.passId));
     if(p==CC_OBJECT_OVERRIDE_MOTION){d.SetBool(CC_OBJECT_MOTION_TRANSFORM,state.motionTransform);d.SetBool(CC_OBJECT_MOTION_DEFORM,state.motionDeform);}
     if(p==CC_OBJECT_OVERRIDE_LIGHTGROUP)d.SetString(CC_OBJECT_LIGHT_GROUP,ResolveLightGroupName(const_cast<BaseObject*>(tag->GetObject())));
     if(p==CC_OBJECT_OVERRIDE_EXCLUSION)d.SetBool(CC_OBJECT_EXCLUDE,state.excluded);
     d.SetInt32(CC_OBJECT_SEEDED_GROUPS,d.GetInt32(CC_OBJECT_SEEDED_GROUPS)|bit);
    }
   }
   const Bool control=tag->GetType()==kCinecyclesCameraTagId?
       (p==CC_CAMERA_OVERRIDE_LENS || p==CC_CAMERA_OVERRIDE_FOCUS || p==CC_CAMERA_OVERRIDE_BOKEH):
       (tag->GetType()==kCinecyclesLightTagId &&
        (p==CC_LIGHT_OVERRIDE_EMISSION || p==CC_LIGHT_OVERRIDE_SHAPE || p==CC_LIGHT_OVERRIDE_VISIBILITY || p==CC_LIGHT_OVERRIDE_SAMPLING || p==CC_LIGHT_OVERRIDE_MAPS));
   if(control && value.GetBool() && !tag->GetDataInstanceRef().GetBool(p))
       SeedTagOverride(tag,p);
  }
  return SUPER::SetDParameter(node,id,value,flags);
 }
	Bool GetDDescription(const GeListNode *node, Description *desc, DESCFLAGS_DESC& flags) const override
	{
		if (!node || !desc)return false;
        if(!desc->LoadDescription(node->GetType()))
        {
            FeedbackContext context;context.parameter=node->GetType();
            FeedbackDeferred(FeedbackLevel::Error,"tag.description"_s,
                String("Cannot load Cyclex tag description for type ")+String::IntToString(node->GetType())+
                String("; stored tag parameters are retained. Check the installed description header/resource/string files."),context);
            return false;
        }
		flags |= DESCFLAGS_DESC::LOADED;
		return SUPER::GetDDescription(node, desc, flags);
	}
	Bool GetDEnabling(const GeListNode *node,
										const DescID& id,
										const GeData&,
										DESCFLAGS_ENABLE,
										const BaseContainer *) const override
	{
		if (!node)
			return false;
		if (IsCinecyclesPlaceholder(id[0].id))
			return false;
		const auto *tag = static_cast<const BaseTag *>(node);
		if (!Suitable(tag->GetObject(), tag->GetType()))
			return false;
		if (tag->GetType() == kCinecyclesObjectTagId)
		{
            if(id[0].id>=CC_OBJECT_CURVES_ENABLED && id[0].id<=CC_OBJECT_CURVES_RADIUS_SOURCE &&
               !((tag->GetObject()->GetInfo()&(OBJECT_ISSPLINE|OBJECT_GENERATOR))||tag->GetObject()->IsInstanceOf(Ohair)||tag->GetObject()->IsInstanceOf(Ofur)))return false;
            // Hair and Fur always render as curves.
            if(id[0].id==CC_OBJECT_CURVES_ENABLED && (tag->GetObject()->IsInstanceOf(Ohair)||tag->GetObject()->IsInstanceOf(Ofur)))return false;
            if(id[0].id>=CC_OBJECT_CURVES_ROOT_UV && id[0].id<=CC_OBJECT_CURVES_RADIUS_SOURCE && !tag->GetObject()->IsInstanceOf(Ohair) && !tag->GetObject()->IsInstanceOf(Ofur))return false;
            if(id[0].id>=CC_OBJECT_VOLUME_STEP && id[0].id<=CC_OBJECT_VOLUME_PRECISION) {
             const BaseObject* o=tag->GetObject();
             if(!(o->IsInstanceOf(Ovolume)||o->IsInstanceOf(Ovolumeset)||o->IsInstanceOf(Ovolumebuilder)||o->IsInstanceOf(Ovolumeloader)||o->IsInstanceOf(Ovolumefilter)||o->IsInstanceOf(Opyro)))return false;
            }
            if(id[0].id>=CC_OBJECT_SUBD_SPACE && id[0].id<=CC_OBJECT_SUBD_UV_SMOOTH) {
             const auto& d=tag->GetDataInstanceRef();
             if(d.GetInt32(CC_OBJECT_SUBD_TYPE,CC_OBJECT_SUBD_TYPE_NONE)==CC_OBJECT_SUBD_TYPE_NONE)return false;
             const Bool objectSpace=d.GetInt32(CC_OBJECT_SUBD_SPACE,CC_OBJECT_SUBD_SPACE_PIXEL)==CC_OBJECT_SUBD_SPACE_OBJECT;
             if((id[0].id==CC_OBJECT_SUBD_DICING_SCALE&&objectSpace)||(id[0].id==CC_OBJECT_SUBD_OBJECT_RATE&&!objectSpace))return false;
            }
            if (id[0].id == CC_OBJECT_PARTICLE_PROTOTYPE_ORDER ||
                id[0].id == CC_OBJECT_PARTICLE_PROTOTYPE_COUNT) return false;
            if ((id[0].id == CC_OBJECT_OVERRIDE_PARTICLES || ObjectOverrideControl(id[0].id) == CC_OBJECT_OVERRIDE_PARTICLES) &&
                tag->GetObject()->GetType() != Ofpgroup) return false;
			if (const Int32 control = ObjectOverrideControl(id[0].id))
				if (!tag->GetDataInstanceRef().GetBool(control)) return false;
		}
        if(const Int32 group=TagOverrideControl(tag->GetType(),id[0].id))
        {
            const Bool legacyField=LegacyRenderTag(tag) &&
                (tag->GetType()==kCinecyclesCameraTagId?id[0].id==CC_CAMERA_PROJECTION:
                 (id[0].id==CC_LIGHT_MULTIPLIER || id[0].id==CC_LIGHT_RADIUS || id[0].id==CC_LIGHT_SPREAD));
            if(!legacyField && !TagOverrides(tag,group))return false;
            if(tag->GetType()==kCinecyclesCameraTagId)
            {
                const Int32 projection=tag->GetDataInstanceRef().GetInt32(CC_CAMERA_PROJECTION);
                const Int32 p=id[0].id;
                if(p==CC_CAMERA_ORTHO_WIDTH && projection!=CC_CAMERA_ORTHOGRAPHIC)return false;
                if(p==CC_CAMERA_FISHEYE_FOV && projection!=CC_CAMERA_FISHEYE_EQUIDISTANT)return false;
                if(p==CC_CAMERA_FISHEYE_LENS && projection!=CC_CAMERA_FISHEYE_EQUISOLID)return false;
                if(p>=CC_CAMERA_LAT_MIN && p<=CC_CAMERA_LON_MAX && projection!=CC_CAMERA_PANORAMA && projection!=CC_CAMERA_CYLINDRICAL)return false;
                if((p==CC_CAMERA_FOCAL || p==CC_CAMERA_SENSOR || p==CC_CAMERA_FIT) && projection!=CC_CAMERA_NATIVE)return false;
            }
            if(tag->GetType()==kCinecyclesLightTagId)
            {
                const Int32 type=TagOverrides(tag,CC_LIGHT_OVERRIDE_SHAPE)?tag->GetDataInstanceRef().GetInt32(CC_LIGHT_TYPE):SourceLightType(const_cast<BaseObject*>(tag->GetObject()));
                if((id[0].id==CC_LIGHT_SPOT_ANGLE || id[0].id==CC_LIGHT_SPOT_BLEND) && type!=CC_LIGHT_SPOT)return false;
                if(id[0].id==CC_LIGHT_SUN_ANGLE && type!=CC_LIGHT_SUN)return false;
                if((id[0].id==CC_LIGHT_ENV_PROJECTION || id[0].id==CC_LIGHT_FLIP) && type!=CC_LIGHT_DOME)return false;
                if(id[0].id==CC_LIGHT_PORTAL && type!=CC_LIGHT_RECTANGLE && type!=CC_LIGHT_DISC)return false;
                if(id[0].id==CC_LIGHT_PORTAL_MODE && ((type!=CC_LIGHT_RECTANGLE && type!=CC_LIGHT_DISC) ||
                    !tag->GetDataInstanceRef().GetBool(CC_LIGHT_PORTAL)))return false;
                if((id[0].id==CC_LIGHT_IES_FILE || id[0].id==CC_LIGHT_IES_STRENGTH) && type!=CC_LIGHT_POINT && type!=CC_LIGHT_SPOT)return false;
                if(id[0].id==CC_LIGHT_RADIUS && type!=CC_LIGHT_POINT && type!=CC_LIGHT_SPOT && !LegacyRenderTag(tag))return false;
                if((id[0].id==CC_LIGHT_SIZE_X || id[0].id==CC_LIGHT_SIZE_Y || id[0].id==CC_LIGHT_SPREAD) &&
                    (type!=CC_LIGHT_RECTANGLE && type!=CC_LIGHT_DISC) && !LegacyRenderTag(tag))return false;
            }
        }
		return id[0].id == CC_TAG_ENABLED || tag->GetDataInstanceRef().GetBool(CC_TAG_ENABLED, true);
	}
};

class CreateTagCommand final : public CommandData
{
	Int32 _type;

public:
	explicit CreateTagCommand(Int32 type)
		: _type(type)
	{
	}
	Int32 GetState(BaseDocument *doc, GeDialog *) override
	{
		if (!doc)
			return 0;
		AutoAlloc<AtomArray> selected;
		if (!selected)
			return 0;
		doc->GetActiveObjects(*selected, GETACTIVEOBJECTFLAGS::NONE);
		for (Int32 i = 0; i < selected->GetCount(); ++i)
			if (Suitable(static_cast<BaseObject *>(selected->GetIndex(i)), _type))
				return CMD_ENABLED;
		return 0;
	}
	Bool Execute(BaseDocument *doc, GeDialog *) override
	{
		iferr_scope_handler
		{
			return false;
		};
		if (!doc)
			return false;
		AutoAlloc<AtomArray> selected;
		if (!selected)
			return false;
		doc->GetActiveObjects(*selected, GETACTIVEOBJECTFLAGS::NONE);
		maxon::BaseArray<BaseObject *> hosts;
		maxon::BaseArray<BaseTag *> tags;
		finally
		{
			for (BaseTag *& tag : tags)
				BaseTag::Free(tag);
		};
		BaseTag *last = nullptr;
		for (Int32 i = 0; i < selected->GetCount(); ++i)
		{
			auto *object = static_cast<BaseObject *>(selected->GetIndex(i));
			if (!Suitable(object, _type))
				continue;
			if (BaseTag *existing = object->GetTag(_type))
			{
				last = existing;
				continue;
			}
			hosts.Append(object) iferr_return;
			BaseTag *tag = BaseTag::Alloc(_type);
			if (!tag)
				return false;
			iferr (tags.Append(tag))
			{
				BaseTag::Free(tag);
				return false;
			}
		}
		if (tags.IsEmpty())
		{
			if (last)
			{
				doc->SetActiveTag(last, SELECTION_NEW);
				EventAdd();
				return true;
			}
			return false;
		}
		StopAllThreads();
		doc->StartUndo();
		{
			finally
			{
				doc->EndUndo();
			};
			for (Int i = 0; i < tags.GetCount(); ++i)
			{
				hosts[i]->InsertTag(tags[i]);
				doc->AddUndo(UNDOTYPE::NEWOBJ, tags[i]);
				last = tags[i];
				tags[i] = nullptr; // Document owns inserted tags.
			}
		}
		if (last)
			doc->SetActiveTag(last, SELECTION_NEW);
		EventAdd();
		return true;
	}
};

// One entry of Cyclex > Add; also a normal command for palettes and shortcuts.
class AddObjectCommand final : public CommandData
{
	const AddKind _kind;

public:
	explicit AddObjectCommand(AddKind kind) : _kind(kind) { }
	Int32 GetState(BaseDocument *document, GeDialog *) override
	{
		return document ? CMD_ENABLED : 0;
	}
	Bool Execute(BaseDocument *document, GeDialog *) override
	{
		if (!document || !GeIsMainThreadAndNoDrawThread())
			return false;
		StopAllThreads();
		String status;
		const Bool created = AddCyclexObject(document, _kind, status);
		StatusSetText(status);
		return created;
	}
};

BaseContainer
AddMenu()
{
	BaseContainer menu;
	menu.InsData(MENURESOURCE_SUBTITLE, "Add"_s);
	for (Int32 kind = 0; kind < Int32(AddKind::Count); ++kind)
		menu.InsData(MENURESOURCE_COMMAND, String("PLUGIN_CMD_") + String::IntToString(kCyclexAddBase + kind));
	menu.InsData(MENURESOURCE_SEPARATOR, true);
	for (Int32 id : { kCinecyclesObjectCommandId, kCinecyclesLightCommandId, kCinecyclesCameraCommandId })
		menu.InsData(MENURESOURCE_COMMAND, String("PLUGIN_CMD_") + String::IntToString(id));
	return menu;
}
BaseContainer
TagMenu(const String& title)
{
	BaseContainer menu;
	menu.InsData(MENURESOURCE_SUBTITLE, title);
	for (Int32 id : { kCinecyclesCameraCommandId, kCinecyclesLightCommandId, kCinecyclesObjectCommandId })
		menu.InsData(MENURESOURCE_COMMAND, String("PLUGIN_CMD_") + String::IntToString(id));
	return menu;
}
void
EnsureConverterCommand(BaseContainer& parent, Int32 commandId = kCinecyclesConvertMaterialCommandId, const String& title = "Cyclex"_s)
{
	const String command=String("PLUGIN_CMD_")+String::IntToString(commandId);
	for (Int32 i=0;parent.GetIndexId(i)!=NOTOK;++i)
	{
		const GeData *entry=parent.GetIndexData(i);
		if (!entry || entry->GetType()!=DA_CONTAINER)
			continue;
		BaseContainer menu=*entry->GetContainer();
		if (menu.GetString(MENURESOURCE_SUBTITLE)!=title)
			continue;
		Bool found=false;
		for (Int32 j=0;menu.GetIndexId(j)!=NOTOK;++j)
		{
			const GeData *item=menu.GetIndexData(j);
			if (menu.GetIndexId(j)==MENURESOURCE_COMMAND && item && item->GetType()==DA_STRING && item->GetString()==command)
				found=true;
		}
		if (!found)
			menu.InsData(MENURESOURCE_COMMAND,command);
		parent.SetIndexData(i,GeData(menu));
		return;
	}
}
void
RemoveViewportTools(BaseContainer& parent)
{
 const String diagnostics=String("PLUGIN_CMD_")+String::IntToString(kCinecyclesViewportDiagnosticsCommandId);
 const String probe=String("PLUGIN_CMD_")+String::IntToString(kCinecyclesViewportProbeCommandId);
 for(Int32 i=0;parent.GetIndexId(i)!=NOTOK;++i)
 {
  const GeData *entry=parent.GetIndexData(i);
  if(!entry || entry->GetType()!=DA_CONTAINER)continue;
  BaseContainer menu=*entry->GetContainer();
  if(menu.GetString(MENURESOURCE_SUBTITLE)!="Cyclex"_s)continue;
  Bool changed=false;
  for(Int32 j=0;menu.GetIndexId(j)!=NOTOK;)
  {
   const GeData *item=menu.GetIndexData(j);
   if(menu.GetIndexId(j)==MENURESOURCE_COMMAND && item && item->GetType()==DA_STRING &&
      (item->GetString()==diagnostics || item->GetString()==probe))
   {menu.RemoveIndex(j);changed=true;}
   else ++j;
  }
  if(changed)parent.SetIndexData(i,GeData(menu));
 }
}
Bool
HasTitle(const BaseContainer& root, const String& title)
{
	for (Int32 i = 0; root.GetIndexId(i) != NOTOK; ++i)
	{
		const GeData *item = root.GetIndexData(i);
		if (item && item->GetType() == DA_CONTAINER &&
				item->GetContainer()->GetString(MENURESOURCE_SUBTITLE) == title)
			return true;
	}
	return false;
}
}
static Bool RegisterAddCommands(BaseBitmap* camera, BaseBitmap* light)
{
	static const char* const names[] = { "Cyclex Camera", "Cyclex Area Light", "Cyclex Spot Light", "Cyclex Sun",
		"Cyclex Sun and Sky", "Cyclex Dome Light" };
	static_assert(sizeof(names) / sizeof(names[0]) == Int32(AddKind::Count), "Every Add entry needs a command");
	for (Int32 kind = 0; kind < Int32(AddKind::Count); ++kind)
		if (!RegisterCommandPlugin(kCyclexAddBase + kind, String(names[kind]), PLUGINFLAG_HIDEPLUGINMENU,
				kind == Int32(AddKind::Camera) ? camera : light, "Create the object with its Cyclex tag"_s,
				NewObjClear(AddObjectCommand, AddKind(kind))))
			return false;
	return true;
}
Bool AddCyclexObject(BaseDocument* doc, AddKind kind, String& status)
{
	if (!doc)
	{
		status = "No active document."_s;
		return false;
	}
	const Bool camera = kind == AddKind::Camera;
	BaseObject* object = nullptr;
	String name, family;
	if (camera)
	{
		// Redshift camera first, like the lights; native camera when Redshift is absent.
		// Both are read by the existing camera adapter (scene_export.cpp).
		object = BaseObject::Alloc(Orscamera);
		family = "Redshift camera"_s;
		if (!object)
		{
			object = BaseObject::Alloc(Ocamera);
			family = "native camera"_s;
		}
		name = "Cyclex Camera"_s;
	}
	else if (kind == AddKind::SunSky)
	{
		// RS Sun & Sky -> Cycles Sky Texture in World; needs Redshift (no native equivalent).
		object = BaseObject::Alloc(Orssky);
		family = "Redshift Sun & Sky"_s;
		name = "Cyclex Sun & Sky"_s;
		if (!object)
		{
			status = "Sun and Sky needs Redshift (RS Sun & Sky object)."_s;
			return false;
		}
	}
	else
	{
		// Redshift light first (one Orslight with a type); native light/Sky when Redshift is not
		// installed. Both are read by the existing light adapter. Sun = RS Infinite (Cycles Sun).
		const Int32 rsType = kind == AddKind::Area ? REDSHIFT_LIGHT_TYPE_PHYSICAL_AREA :
			(kind == AddKind::Spot ? REDSHIFT_LIGHT_TYPE_PHYSICAL_SPOT :
			(kind == AddKind::Sun ? REDSHIFT_LIGHT_TYPE_PHYSICAL_INFINITE : REDSHIFT_LIGHT_TYPE_DOME));
		object = BaseObject::Alloc(Orslight);
		if (object)
		{
			object->SetParameter(ConstDescIDLevel(REDSHIFT_LIGHT_TYPE), GeData(rsType), DESCFLAGS_SET::NONE);
			family = "Redshift"_s;
		}
		else if (kind != AddKind::Dome)
		{
			object = BaseObject::Alloc(Olight);
			const Int32 nativeType = kind == AddKind::Area ? LIGHT_TYPE_AREA : (kind == AddKind::Spot ? LIGHT_TYPE_SPOT : LIGHT_TYPE_DISTANT);
			if (object)
				object->SetParameter(ConstDescIDLevel(LIGHT_TYPE), GeData(nativeType), DESCFLAGS_SET::NONE);
			family = "native light"_s;
		}
		else
		{
			object = BaseObject::Alloc(Osky);
			family = "native Sky"_s;
		}
		name = kind == AddKind::Area ? "Cyclex Area Light"_s : (kind == AddKind::Spot ? "Cyclex Spot Light"_s :
			(kind == AddKind::Sun ? "Cyclex Sun"_s : "Cyclex Dome Light"_s));
	}
	if (!object)
	{
		status = "Cannot allocate the object."_s;
		return false;
	}
	object->SetName(name);
	if (camera)
	{
		// Start from the current view, so the new camera frames what is visible now.
		if (BaseDraw* view = doc->GetActiveBaseDraw())
			if (BaseObject* editor = view->GetEditorCamera())
				object->SetMg(editor->GetMg());
	}
	else if (kind == AddKind::Area || kind == AddKind::Spot)
	{
		object->SetRelPos(Vector(0, 300, 0));
		object->SetRelRot(Vector(0, -maxon::PI05, 0)); // above origin, facing down
	}
	else if (kind == AddKind::Sun || kind == AddKind::SunSky)
	{
		// Sun and Sky (Viewport Widget mode) takes its sun from the object Z axis, like the Sun light.
		object->SetRelPos(Vector(0, 500, 0));
		object->SetRelRot(Vector(maxon::PI * .25, -maxon::PI * .3, 0)); // afternoon key angle
	}
	if (!object->MakeTag(camera ? kCinecyclesCameraTagId : kCinecyclesLightTagId))
	{
		BaseObject::Free(object);
		status = "Cyclex tag plugin is unavailable; nothing was created."_s;
		return false;
	}
	if (!doc->StartUndo())
	{
		BaseObject::Free(object);
		status = "Cannot start Undo; nothing was created."_s;
		return false;
	}
	doc->InsertObject(object, nullptr, nullptr);
	doc->AddUndo(UNDOTYPE::NEWOBJ, object);
	doc->EndUndo();
	doc->SetActiveObject(object, SELECTION_NEW);
	EventAdd();
	status = String("Created ") + name + String(" (") + family + String(") with Cyclex tag.");
	return true;
}
// RegisterTagPlugin requires RGB24 plus a separate alpha channel (SDK 2026.3).
// Resolve each path component explicitly and report decoder/path errors at startup.
static Bool LoadTagIcon(BaseBitmap* target, const String& name)
{
    if (!target) return false;
    const Filename file = GeGetPluginPath() + "res"_s + "icons"_s + (name + String(".png"));
    AutoAlloc<BaseBitmap> source;
    const IMAGERESULT result = source ? source->Init(file) : IMAGERESULT::OUTOFMEMORY;
    if (result != IMAGERESULT::OK || source->GetBw() < 1 || source->GetBh() < 1 ||
        target->Init(source->GetBw(), source->GetBh(), 24) != IMAGERESULT::OK)
    {
        FeedbackDeferred(FeedbackLevel::Error, "tag.icon"_s,
            String("Cannot load tag/menu icon: ") + file.GetString() +
            String("; image result=") + String::IntToString(Int32(result)));
        return false;
    }
    const BaseBitmap* alpha = source->GetInternalChannel();
    BaseBitmap* channel = alpha ? target->AddChannel(true, false) : nullptr;
    if (alpha && !channel) return false;
    for (Int32 y=0; y<source->GetBh(); ++y)
        for (Int32 x=0; x<source->GetBw(); ++x)
        {
            UInt16 r=0,g=0,b=0,a=255;
            source->GetPixel(x,y,&r,&g,&b); target->SetPixel(x,y,r,g,b);
            if (channel) { source->GetAlphaPixel(alpha,x,y,&a); target->SetAlphaPixel(channel,x,y,a); }
        }
    return true;
}

Bool LoadCyclexObjectIcon(BaseBitmap* target) { return LoadTagIcon(target,"cyclex_object"_s); }
Bool LoadCyclexIcon(BaseBitmap* target, const String& name) { return LoadTagIcon(target,name); }

// "Support Cyclex" opens the donation page; nothing else is sent or stored.
class SupportCommand : public CommandData
{
public:
    Bool Execute(BaseDocument*, GeDialog*) override
    {
        return GeOpenHTML("https://boosty.to/dorfee/donate"_s);
    }
};

// Entry points called from main.cpp (declared there); prototypes for -Wmissing-prototypes.
Bool RegisterTags();
Bool BuildMenus();
Bool
RegisterTags()
{
    AutoAlloc<BaseBitmap> camera, light, object;
    // A missing icon must be visible in Feedback rather than silently registering null.
    LoadTagIcon(camera, "cyclex_camera"_s);
    LoadTagIcon(light, "cyclex_light"_s);
    LoadTagIcon(object, "cyclex_object"_s);

	return RegisterTagPlugin(kCinecyclesCameraTagId,
													 "Cyclex Camera"_s,
													 TAG_VISIBLE,
													 RenderTag::Alloc,
													 "tcccamera"_s,
													 camera,
													 0) &&
				 RegisterTagPlugin(kCinecyclesLightTagId,
													 "Cyclex Light"_s,
													 TAG_VISIBLE,
													 RenderTag::Alloc,
													 "tcclight"_s,
													 light,
													 0) &&
				 RegisterTagPlugin(kCinecyclesObjectTagId,
													 "Cyclex Object"_s,
													 TAG_VISIBLE,
													 RenderTag::Alloc,
													 "tccobject"_s,
													 object,
													 0) &&
				 RegisterCommandPlugin(kCinecyclesCameraCommandId,
															 "Add Camera tag"_s,
															 PLUGINFLAG_HIDEPLUGINMENU,
															 camera,
															 "Add Cycles properties to selected cameras"_s,
															 NewObjClear(CreateTagCommand, kCinecyclesCameraTagId)) &&
				 RegisterCommandPlugin(kCinecyclesLightCommandId,
															 "Add Light tag"_s,
															 PLUGINFLAG_HIDEPLUGINMENU,
															 light,
															 "Add Cycles properties to selected native lights"_s,
															 NewObjClear(CreateTagCommand, kCinecyclesLightTagId)) &&
				 RegisterCommandPlugin(kCinecyclesObjectCommandId,
															 "Add Object tag"_s,
															 PLUGINFLAG_HIDEPLUGINMENU,
															 object,
															 "Add Cycles properties to selected geometry or groups"_s,
															 NewObjClear(CreateTagCommand, kCinecyclesObjectTagId)) &&
				 RegisterAddCommands(camera, light) &&
				 RegisterCommandPlugin(kCyclexSupportCommandId, "Support Cyclex..."_s, PLUGINFLAG_HIDEPLUGINMENU, nullptr,
					"Support Cyclex development: opens boosty.to/dorfee/donate in your browser"_s, NewObjClear(SupportCommand));
}
// Cyclex IPR menu of the view panel (View, Cameras, Display, ...). The resource name comes from
// Cinema's own c4d_m_viewwindow.res, identical in 2026 and 2027; without it only this menu is missing.
static void BuildViewportMenu()
{
	BaseContainer *view = GetMenuResource("M_VIEW_WINDOW"_s);
	if (!view)
	{
		GePrint("Cyclex: the view panel menu is unavailable."_s);
		return;
	}
	if (HasTitle(*view, "Cyclex IPR"_s))
		return;
	const auto command = [](BaseContainer& menu, Int32 id)
	{
		menu.InsData(MENURESOURCE_COMMAND, String("PLUGIN_CMD_") + String::IntToString(id));
	};
	const auto group = [&command](const String& title, Int32 first, Int32 last)
	{
		BaseContainer menu;
		menu.InsData(MENURESOURCE_SUBTITLE, title);
		for (Int32 action = first; action <= last; ++action)
			command(menu, kCyclexViewportActionBase + action);
		return menu;
	};
	BaseContainer menu;
	menu.InsData(MENURESOURCE_SUBTITLE, "Cyclex IPR"_s);
	command(menu, kCyclexViewportIprCommandId);
	for (Int32 action : { kViewportPause, kViewportReload, kViewportStop })
		command(menu, kCyclexViewportActionBase + action);
	menu.InsData(MENURESOURCE_SEPARATOR, true);
	for (Int32 action : { kViewportFinalQuality, kViewportDenoise, kViewportClay })
		command(menu, kCyclexViewportActionBase + action);
	menu.InsData(MENURESOURCE_SUBMENU, group("Channel"_s, kViewportRgba, kViewportGreyscale));
	BaseContainer navigation = group("Navigation Resolution"_s, kViewportNav192, kViewportNavFull);
	command(navigation, kCyclexViewportActionBase + kViewportNavAuto);
	menu.InsData(MENURESOURCE_SUBMENU, navigation);
	menu.InsData(MENURESOURCE_SEPARATOR, true);
	command(menu, kCyclexViewportActionBase + kViewportCopyImage);
	command(menu, kCinecyclesRenderCommandId);
	command(menu, kCyclexImportAssetCommandId);
	menu.InsData(MENURESOURCE_SEPARATOR, true);
	command(menu, kCinecyclesStatusCommandId);
	menu.InsData(MENURESOURCE_COMMAND, "PLUGIN_CMD_12161"_s);
	command(menu, kCinecyclesFeedbackCommandId);
	view->InsData(MENURESOURCE_SUBMENU, menu);
}
Bool
BuildMenus()
{
	BuildViewportMenu();
	// Official Maxon C4DPL_BUILDMENU/GetMenuResource/InsData pattern.
	BaseContainer *main = GetMenuResource("M_EDITOR"_s);
	if (!main)
		return false;
	if (!HasTitle(*main, "Cyclex"_s))
	{
		BaseContainer menu;
		menu.InsData(MENURESOURCE_SUBTITLE, "Cyclex"_s);
		menu.InsData(MENURESOURCE_COMMAND,
								 String("PLUGIN_CMD_") + String::IntToString(kCinecyclesStatusCommandId));
        menu.InsData(MENURESOURCE_COMMAND,
            String("PLUGIN_CMD_")+String::IntToString(kCyclexViewportIprCommandId));
		menu.InsData(MENURESOURCE_COMMAND, String("PLUGIN_CMD_") + String::IntToString(kCinecyclesFeedbackCommandId));
		menu.InsData(MENURESOURCE_SUBMENU, AddMenu());
		BaseContainer materials;
		materials.InsData(MENURESOURCE_SUBTITLE, "Materials"_s);
		materials.InsData(MENURESOURCE_COMMAND,
			String("PLUGIN_CMD_") + String::IntToString(kCinecyclesStandardMaterialCommandId));
		materials.InsData(MENURESOURCE_COMMAND,
											String("PLUGIN_CMD_") + String::IntToString(kCinecyclesMaterialCommandId));
		materials.InsData(MENURESOURCE_COMMAND, String("PLUGIN_CMD_") + String::IntToString(kCinecyclesParticleMaterialCommandId));
		menu.InsData(MENURESOURCE_SUBMENU, materials);
		main->InsData(MENURESOURCE_SUBMENU, menu);
	}
    for (Int32 i=0;main->GetIndexId(i)!=NOTOK;++i)
    {
        const GeData *entry=main->GetIndexData(i);
        if (!entry || entry->GetType()!=DA_CONTAINER) continue;
        BaseContainer menu=*entry->GetContainer();
        if (menu.GetString(MENURESOURCE_SUBTITLE)!="Cyclex"_s) continue;
        EnsureConverterCommand(menu,kCinecyclesParticleMaterialCommandId,"Materials"_s);
        for(Int32 preset:{kCyclexToonMaterialCommandId,kCyclexGlassMaterialCommandId,kCyclexMetallicMaterialCommandId,kCyclexTranslucentMaterialCommandId,kCyclexVolumeMaterialCommandId,kCyclexVolumeScatterMaterialCommandId,kCyclexVolumeAbsorptionMaterialCommandId,kCyclexPrincipledHairMaterialCommandId,kCyclexHairBsdfMaterialCommandId})
            EnsureConverterCommand(menu,preset,"Materials"_s);
        EnsureConverterCommand(menu,kCyclexAddUvContextCommandId,"Materials"_s);
        EnsureConverterCommand(menu,kCyclexTriplanarReferenceNullCommandId,"Materials"_s);
        main->SetIndexData(i,GeData(menu));
        break;
    }
    EnsureConverterCommand(*main,kCinecyclesStatusCommandId);
    EnsureConverterCommand(*main,kCyclexViewportIprCommandId);
	EnsureConverterCommand(*main,kCinecyclesRenderCommandId);
	EnsureConverterCommand(*main,kCinecyclesAdvancedCommandId);
	EnsureConverterCommand(*main,kCyclexToolbarCommandId);
	EnsureConverterCommand(*main);
	EnsureConverterCommand(*main,kCyclexImportAssetCommandId);
	EnsureConverterCommand(*main,kCyclexImportBlendCommandId); // registered by python/blend_import/cyclex_blend_import.pyp
	RemoveViewportTools(*main);
	// Last items of the Cyclex menu, below a separator: Support Cyclex... and About Cyclex...
	for (Int32 i=0;main->GetIndexId(i)!=NOTOK;++i)
	{
		const GeData *entry=main->GetIndexData(i);
		if (!entry || entry->GetType()!=DA_CONTAINER) continue;
		BaseContainer menu=*entry->GetContainer();
		if (menu.GetString(MENURESOURCE_SUBTITLE)!="Cyclex"_s) continue;
		const String support=String("PLUGIN_CMD_")+String::IntToString(kCyclexSupportCommandId);
		const String about=String("PLUGIN_CMD_")+String::IntToString(kCyclexAboutCommandId);
		const String diagnostics=String("PLUGIN_CMD_")+String::IntToString(kCyclexSendDiagnosticsCommandId);
		Bool found=false,aboutFound=false,diagnosticsFound=false;
		for (Int32 j=0;menu.GetIndexId(j)!=NOTOK;++j)
		{
			const GeData *item=menu.GetIndexData(j);
			if (item && item->GetType()==DA_STRING && item->GetString()==support) found=true;
			if (item && item->GetType()==DA_STRING && item->GetString()==about) aboutFound=true;
			if (item && item->GetType()==DA_STRING && item->GetString()==diagnostics) diagnosticsFound=true;
		}
		if (!found)
		{
			menu.InsData(MENURESOURCE_SEPARATOR,true);
			menu.InsData(MENURESOURCE_COMMAND,support);
		}
		// Send Diagnostics... between Support and About.
		if (!diagnosticsFound)
			menu.InsData(MENURESOURCE_COMMAND,diagnostics);
		// About Cyclex... below them, the last item of the menu.
		if (!aboutFound)
			menu.InsData(MENURESOURCE_COMMAND,about);
		if (!found || !aboutFound || !diagnosticsFound)
			main->SetIndexData(i,GeData(menu));
		break;
	}
	// Reuse creation/conversion commands in Material Manager > Create.
	// Resource/subtitle read from the running C4D 2027, independent of UI language.
	if (BaseContainer *materials = GetMenuResource("M_MATERIAL_MANAGER"_s))
	{
		for (Int32 i = 0; materials->GetIndexId(i) != NOTOK; ++i)
		{
			const GeData *item = materials->GetIndexData(i);
			if (!item || item->GetType() != DA_CONTAINER)
				continue;
			BaseContainer create = *item->GetContainer();
			if (create.GetString(MENURESOURCE_SUBTITLE) != "IDS_MATERIAL_MANAGER_FILE"_s)
				continue;
			if (!HasTitle(create, "Cyclex"_s))
			{
				BaseContainer menu;
				menu.InsData(MENURESOURCE_SUBTITLE, "Cyclex"_s);
				menu.InsData(MENURESOURCE_COMMAND,
					String("PLUGIN_CMD_") + String::IntToString(kCinecyclesStandardMaterialCommandId));
				menu.InsData(MENURESOURCE_COMMAND,
					String("PLUGIN_CMD_") + String::IntToString(kCinecyclesMaterialCommandId));
				create.InsData(MENURESOURCE_SUBMENU, menu);
			}
			EnsureConverterCommand(create,kCinecyclesParticleMaterialCommandId);
			for (Int32 preset : {kCyclexToonMaterialCommandId, kCyclexGlassMaterialCommandId, kCyclexMetallicMaterialCommandId, kCyclexTranslucentMaterialCommandId,kCyclexVolumeMaterialCommandId,kCyclexVolumeScatterMaterialCommandId,kCyclexVolumeAbsorptionMaterialCommandId,kCyclexPrincipledHairMaterialCommandId,kCyclexHairBsdfMaterialCommandId})
				EnsureConverterCommand(create, preset);
			EnsureConverterCommand(create);
			RemoveViewportTools(create);
			materials->SetIndexData(i, GeData(create));
			break;
		}
	}
	// These exact resource identifiers were read from the running C4D 2027 menu.
	BaseContainer *manager = GetMenuResource("M_OBJECT_MANAGER"_s);
	if (!manager)
		return false;
	for (Int32 i = 0; manager->GetIndexId(i) != NOTOK; ++i)
	{
		const GeData *item = manager->GetIndexData(i);
		if (!item || item->GetType() != DA_CONTAINER)
			continue;
		BaseContainer tags = *item->GetContainer();
		if (tags.GetString(MENURESOURCE_SUBTITLE) != "IDS_SB_TAGS"_s)
			continue;
		if (!HasTitle(tags, "Cyclex"_s))
		{
			tags.InsData(MENURESOURCE_SUBMENU, TagMenu("Cyclex"_s));
			manager->SetIndexData(i, GeData(tags));
		}
		return true;
	}
	return false;
}
}
