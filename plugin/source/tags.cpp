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
#include "../res/description/cc_future_ids.h"
#include "../res/description/tcccamera.h"
#include "../res/description/tcclight.h"
#include "../res/description/tccobject.h"
#include "object_settings.h"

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
		return object->IsInstanceOf(Ocamera);
	if (type == kCinecyclesLightTagId)
		return object->IsInstanceOf(Olight);
	return !object->IsInstanceOf(Ocamera) && !object->IsInstanceOf(Olight);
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
			data.SetInt32(CC_CAMERA_PROJECTION, 0);
		if (tag->GetType() == kCinecyclesLightTagId)
		{
			data.SetFloat(CC_LIGHT_MULTIPLIER, 1.0);
			data.SetFloat(CC_LIGHT_RADIUS, 10.0);
			data.SetFloat(CC_LIGHT_SPREAD, 3.141592653589793);
		}
		if (tag->GetType() == kCinecyclesObjectTagId)
			InitObjectTag(data);
		return true;
	}
	Bool Message(GeListNode *node, Int32 type, void *data) override
	{
		// Container deserialization precedes document-imported notification. No
		// custom HyperFile payload or Read/Write/CopyTo state is introduced.
		if (node && GeIsMainThread() && (type == MSG_MULTI_DOCUMENTIMPORTED || type == MSG_MENUPREPARE))
		{
			auto *tag = static_cast<BaseTag *>(node);
			if (tag->GetType() == kCinecyclesObjectTagId) MigrateObjectTag(tag->GetDataInstanceRef());
		}
		return SUPER::Message(node, type, data);
	}
	Bool GetDDescription(const GeListNode *node, Description *desc, DESCFLAGS_DESC& flags) const override
	{
		if (!node || !desc || !desc->LoadDescription(node->GetType()))
			return false;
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
            if (id[0].id == CC_OBJECT_OVERRIDE_MOTION || id[0].id == CC_OBJECT_PARTICLE_PROTOTYPE_ORDER ||
                id[0].id == CC_OBJECT_PARTICLE_PROTOTYPE_COUNT) return false;
            if ((id[0].id == CC_OBJECT_OVERRIDE_PARTICLES || ObjectOverrideControl(id[0].id) == CC_OBJECT_OVERRIDE_PARTICLES) &&
                tag->GetObject()->GetType() != Ofpgroup) return false;
			if (const Int32 control = ObjectOverrideControl(id[0].id))
				if (!tag->GetDataInstanceRef().GetBool(control)) return false;
		}
		if (tag->GetType() == kCinecyclesLightTagId && (id[0].id == CC_LIGHT_RADIUS || id[0].id == CC_LIGHT_SPREAD))
		{
			const Int32 type = tag->GetObject()->GetDataInstanceRef().GetInt32(LIGHT_TYPE);
			if (id[0].id == CC_LIGHT_RADIUS && type != LIGHT_TYPE_OMNI)
				return false;
			if (id[0].id == CC_LIGHT_SPREAD && type != LIGHT_TYPE_AREA)
				return false;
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
EnsureConverterCommand(BaseContainer& parent, Int32 commandId = kCinecyclesConvertMaterialCommandId)
{
	const String command=String("PLUGIN_CMD_")+String::IntToString(commandId);
	for (Int32 i=0;parent.GetIndexId(i)!=NOTOK;++i)
	{
		const GeData *entry=parent.GetIndexData(i);
		if (!entry || entry->GetType()!=DA_CONTAINER)
			continue;
		BaseContainer menu=*entry->GetContainer();
		if (menu.GetString(MENURESOURCE_SUBTITLE)!="Cyclex"_s)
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
Bool
RegisterTags()
{
	return RegisterTagPlugin(kCinecyclesCameraTagId,
													 "Cyclex Camera"_s,
													 TAG_VISIBLE,
													 RenderTag::Alloc,
													 "tcccamera"_s,
													 nullptr,
													 0) &&
				 RegisterTagPlugin(kCinecyclesLightTagId,
													 "Cyclex Light"_s,
													 TAG_VISIBLE,
													 RenderTag::Alloc,
													 "tcclight"_s,
													 nullptr,
													 0) &&
				 RegisterTagPlugin(kCinecyclesObjectTagId,
													 "Cyclex Object"_s,
													 TAG_VISIBLE,
													 RenderTag::Alloc,
													 "tccobject"_s,
													 nullptr,
													 0) &&
				 RegisterCommandPlugin(kCinecyclesCameraCommandId,
															 "Cyclex Camera"_s,
															 PLUGINFLAG_HIDEPLUGINMENU,
															 nullptr,
															 "Add Cycles properties to selected cameras"_s,
															 NewObjClear(CreateTagCommand, kCinecyclesCameraTagId)) &&
				 RegisterCommandPlugin(kCinecyclesLightCommandId,
															 "Cyclex Light"_s,
															 PLUGINFLAG_HIDEPLUGINMENU,
															 nullptr,
															 "Add Cycles properties to selected native lights"_s,
															 NewObjClear(CreateTagCommand, kCinecyclesLightTagId)) &&
				 RegisterCommandPlugin(kCinecyclesObjectCommandId,
															 "Cyclex Object"_s,
															 PLUGINFLAG_HIDEPLUGINMENU,
															 nullptr,
															 "Add Cycles properties to selected geometry or groups"_s,
															 NewObjClear(CreateTagCommand, kCinecyclesObjectTagId));
}
Bool
BuildMenus()
{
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
		menu.InsData(MENURESOURCE_COMMAND, String("PLUGIN_CMD_") + String::IntToString(kCinecyclesFeedbackCommandId));
		menu.InsData(MENURESOURCE_SUBMENU, TagMenu("Tags"_s));
		BaseContainer materials;
		materials.InsData(MENURESOURCE_SUBTITLE, "Materials"_s);
		materials.InsData(MENURESOURCE_COMMAND,
											String("PLUGIN_CMD_") + String::IntToString(kCinecyclesMaterialCommandId));
		materials.InsData(MENURESOURCE_COMMAND,
			String("PLUGIN_CMD_") + String::IntToString(kCinecyclesStandardMaterialCommandId));
		menu.InsData(MENURESOURCE_SUBMENU, materials);
		main->InsData(MENURESOURCE_SUBMENU, menu);
	}
	EnsureConverterCommand(*main,kCinecyclesRenderCommandId);
	EnsureConverterCommand(*main,kCinecyclesAdvancedCommandId);
	EnsureConverterCommand(*main);
	EnsureConverterCommand(*main, kCinecyclesViewportDiagnosticsCommandId);
	EnsureConverterCommand(*main, kCinecyclesViewportProbeCommandId);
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
					String("PLUGIN_CMD_") + String::IntToString(kCinecyclesMaterialCommandId));
				menu.InsData(MENURESOURCE_COMMAND,
					String("PLUGIN_CMD_") + String::IntToString(kCinecyclesStandardMaterialCommandId));
				create.InsData(MENURESOURCE_SUBMENU, menu);
			}
			EnsureConverterCommand(create);
			EnsureConverterCommand(create, kCinecyclesViewportDiagnosticsCommandId);
			EnsureConverterCommand(create, kCinecyclesViewportProbeCommandId);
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
