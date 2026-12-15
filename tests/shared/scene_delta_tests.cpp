// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/delta_mailbox.h"
#include "shared/scene_delta_model.h"
#include "core/light_radiance.h"
#include "shared/object_settings.h"
#include <limits>
#include <cstdlib>
#include <iostream>
#include <array>

namespace d=cinecycles::delta;
static d::U64 now=1000;
static d::U64 Clock(){return now;}
static unsigned checks=0;
static void Require(bool ok,const char* why){++checks;if(!ok){std::cerr<<checks<<": "<<why<<'\n';std::exit(1);}}
using Fields=std::map<d::Key,d::Bytes>;
static d::Bytes Word(unsigned x){d::Bytes b(4);d::W32(b.data(),x);return b;}
static d::Bytes Floats(std::initializer_list<float> values){d::Bytes b(values.size()*4);unsigned i=0;for(float f:values){d::WF(b.data()+i,f);i+=4;}return b;}
static Fields Fixture()
{
	Fields f;
	f[{1,d::Camera,0}]=Word(1);f[{1,d::Camera,1}]=Floats({1,0,0,0,0,1,0,0,0,0,1,0});
	f[{1,d::Camera,2}]=Floats({.8f});f[{1,d::Camera,3}]=Word(0);
	f[{1,d::Material,0}]=Word(1);f[{1,d::Material,1}]=Word(1);f[{1,d::Material,2}]=Floats({.8f,.8f,.8f});f[{1,d::Material,3}]=Floats({0,0,0});
	for(unsigned i=4;i<=9;++i)f[{1,d::Material,i}]=Floats({i==6?1.5f:(i==5||i==8?0.f:(i==9?1.f:.5f))});
	f[{2,d::Object,0}]=Word(1);f[{2,d::Object,1}]=f.at({1,d::Camera,1});f[{2,d::Object,2}]=Word(1);
	d::Bytes mesh(16+3*12+60);d::W32(mesh.data(),3);d::W32(mesh.data()+4,1);
	const auto points=Floats({-1,-1,3,1,-1,3,0,1,3});std::memcpy(mesh.data()+16,points.data(),points.size());
	d::W32(mesh.data()+52,0);d::W32(mesh.data()+56,2);d::W32(mesh.data()+60,1);
	d::W64(mesh.data()+8,d::Hash(mesh.data()+52,12,d::Hash(mesh.data(),8)));
	d::W64(mesh.data()+64,1);d::W32(mesh.data()+72,1);
	for(unsigned i=0;i<3;++i)d::WF(mesh.data()+76+i*12+8,-1);
	f[{2,d::Mesh,1}]=mesh;f[{1,d::Settings,0}]=Word(1);f[{1,d::Settings,1}]=Word(0);
	return f;
}
static bool Publish(d::Mailbox& box,const Fields& fields)
{
	std::vector<d::Field> views;for(const auto& [key,value]:fields)views.push_back({key,value.data(),unsigned(value.size())});
	return box.Publish(views.data(),unsigned(views.size()),now);
}
static d::Transaction Packet(d::Mailbox& box)
{
	const auto* packet=box.Packet();Require(packet!=nullptr,"packet missing");d::Transaction t;std::string error;
	Require(d::Decode(packet->data,packet->size,t,error),error.c_str());return t;
}
static void Ack(d::Mailbox& box,const d::Transaction& t){Require(box.Applied(t.epoch,t.scene,t.render),"real ACK rejected");box.Progress(t.render,1);}
static d::Model Apply(const d::Model& before,const d::Transaction& t)
{
	d::Model out;std::string error;Require(before.Apply(t,out,error),error.c_str());return out;
}
static bool Same(const d::Model& a,const d::Model& b)
{
	if(a.fields.size()!=b.fields.size())return false;
	for(const auto& [key,value]:a.fields){auto it=b.fields.find(key);if(it==b.fields.end()||*it->second!=*value)return false;}return true;
}
// M2 contract cases: prepared with the implementation, not run at this checkpoint.
static Fields GraphMaterial(unsigned type)
{
	const auto fixture=Fixture();unsigned char legacy[52],graph[80];
	d::W32(legacy,type);std::memcpy(legacy+4,fixture.at({1,d::Material,2}).data(),12);
	std::memcpy(legacy+16,fixture.at({1,d::Material,3}).data(),12);
	for(unsigned f=4;f<=9;++f)std::memcpy(legacy+28+(f-4)*4,fixture.at({1,d::Material,f}).data(),4);
	const unsigned size=d::material::LegacyGraph(type,graph);
	Fields fields;fields[{1,d::Material,0}]=Word(1);fields[{1,d::Material,d::material::kGraphField}]=d::Bytes(graph,graph+size);
	for(unsigned i=0;i<d::R32(graph+4);++i)
	{
		const auto* spec=graph+d::material::kHeader+i*d::material::kNode;
		const unsigned node=d::R32(spec),nodeType=d::R32(spec+4);
		for(unsigned socket=1;socket<=d::material::ParameterCount(nodeType);++socket)
		{
			unsigned char value[28];const unsigned n=d::material::LegacyParameter(legacy,node,socket,value,d::R64(graph+16));
			fields[{1,d::Material,d::material::Field(node,socket)}]=d::Bytes(value,value+n);
		}
	}
	return fields;
}
// Prepared v6/v5 compatibility and camera wire cases. Not executed here.
static void ExtendedPbrCameraContract()
{
 namespace m=d::material;
 auto graphFields=GraphMaterial(1);
 auto graph=graphFields.at({1,d::Material,m::kGraphField});
 auto old=graph;d::W32(old.data(),5);d::W64(old.data()+16,m::StructureHash(old.data(),unsigned(old.size())));
 Require(m::ValidGraph(old.data(),unsigned(old.size())),"v5 graph reader was removed");
 const auto oldGeneration=d::R64(old.data()+16);
 d::Model model;
 for(const auto& [key,value]:Fixture())model.fields[key]=std::make_shared<const d::Bytes>(value);
 for(auto [key,value]:graphFields)
 {
  if(key.field==m::kGraphField)value=old;
  if(m::IsSocketField(key.field))
  {
   if(m::FieldSocket(key.field)>=10)continue;
   d::W64(value.data(),oldGeneration);
  }
  model.fields[key]=std::make_shared<const d::Bytes>(value);
 }
 std::string error;Require(model.Validate(error),"v5 material requires new v6 sockets");
 model.fields[{1,d::Material,m::kGraphField}]=std::make_shared<const d::Bytes>(graph);
 for(const auto& [key,value]:graphFields)if(m::IsSocketField(key.field) && m::FieldSocket(key.field)<10)model.fields[key]=std::make_shared<const d::Bytes>(value);
 Require(!model.Validate(error),"v6 accepts incomplete extended sockets");
 const auto& coat=graphFields.at({1,d::Material,m::Field(1,14)});
 Require(m::ValidParameter(m::Principled,14,coat.data(),unsigned(coat.size()),d::R64(graph.data()+16)),"default Coat IOR rejected");
 auto invalid=coat;d::WF(invalid.data()+m::kValueHeader,.9f);
 Require(!m::ValidParameter(m::Principled,14,invalid.data(),unsigned(invalid.size()),d::R64(graph.data()+16)),"Coat IOR below one accepted");
 auto view=Floats({-1,1,-1,1,1,0});d::W32(view.data()+20,1);
 Require(d::ValidScalar({1,d::Camera,4},view.data(),unsigned(view.size())),"extended viewplane rejected");
 d::WF(view.data()+4,-2);
 Require(!d::ValidScalar({1,d::Camera,4},view.data(),unsigned(view.size())),"inverted viewplane accepted");
 auto dof=Floats({10,.002f,0,0,1});d::W32(dof.data()+8,6);
 Require(d::ValidScalar({1,d::Camera,5},dof.data(),unsigned(dof.size())),"analytic DOF rejected");
 d::W32(dof.data()+8,2);
 Require(!d::ValidScalar({1,d::Camera,5},dof.data(),unsigned(dof.size())),"two-blade aperture accepted");
}
static void MaterialContract()
{
	const auto principal=GraphMaterial(1),diffuse=GraphMaterial(0);
	const auto& pg=principal.at({1,d::Material,d::material::kGraphField});
	const auto& dg=diffuse.at({1,d::Material,d::material::kGraphField});
	Require(d::material::ValidGraph(pg.data(),unsigned(pg.size()))&&d::material::ValidGraph(dg.data(),unsigned(dg.size())),"legacy graph descriptions");
	for(unsigned n=0;n<dg.size();++n)Require(!d::material::ValidGraph(dg.data(),n),"truncated graph accepted");
	auto invalid=dg;d::W32(invalid.data()+d::material::kHeader+3*d::material::kNode,3);
	d::W64(invalid.data()+16,d::material::StructureHash(invalid.data(),unsigned(invalid.size())));
	Require(!d::material::ValidGraph(invalid.data(),unsigned(invalid.size())),"self-connected graph accepted");
	unsigned char unused[4]{};Require(!d::ValidScalar({1,d::Material,65535},unused,0),"unknown zero-byte field accepted");
	auto nonfinite=principal.at({1,d::Material,d::material::Field(1,3)});
	d::WF(nonfinite.data()+d::material::kValueHeader,std::numeric_limits<float>::quiet_NaN());
	Require(!d::material::ValidValue(nonfinite.data(),unsigned(nonfinite.size())),"nonfinite material value accepted");
	auto wrongType=principal.at({1,d::Material,d::material::Field(1,1)});
	Require(!d::material::ValidParameter(d::material::Principled,3,wrongType.data(),unsigned(wrongType.size()),d::R64(pg.data()+16)),"color accepted in scalar socket");
	Fields fixture=Fixture();for(unsigned f=1;f<=9;++f)fixture.erase({1,d::Material,f});
	for(const auto& [key,value]:principal)fixture[key]=value;
	d::Quality quality;d::Mailbox box(Clock);now+=1000;
	Require(box.Begin(201,quality)&&Publish(box,fixture)&&box.Next(),"graph material initial load");
	auto first=Packet(box);auto state=Apply({},first);Ack(box,first);
	d::Transaction ignored;std::string error;
	Require(!d::Decode(box.Packet()->data,box.Packet()->size,ignored,error,true,false),"unnegotiated material graph accepted");
	const d::Key rough{1,d::Material,d::material::Field(1,3)},color{1,d::Material,d::material::Field(1,1)};
	Fields edits;edits[rough]=principal.at(rough);d::WF(edits[rough].data()+d::material::kValueHeader,.23f);
	now+=200;Require(Publish(box,edits)&&box.Next(),"roughness delta");auto next=Packet(box);
	Require(next.operations.size()==1&&next.operations[0].key==rough,"value edit sent graph or geometry");
	const auto* mesh=state.Get(d::Mesh,2,1);state=Apply(state,next);
	Require(state.Get(d::Mesh,2,1)==mesh,"material edit copied mesh");
	Fields pending;pending[color]=principal.at(color);d::WF(pending[color].data()+d::material::kValueHeader,.31f);
	now+=20;Require(Publish(box,pending),"pending independent color");
	pending.clear();pending[rough]=edits[rough];d::WF(pending[rough].data()+d::material::kValueHeader,.67f);
	now+=20;Require(Publish(box,pending)&&!box.Next(),"material bypassed ACK barrier");Ack(box,next);
	now+=200;Require(box.Next(),"material burst lost");auto burst=Packet(box);
	Require(burst.operations.size()==2,"independent socket burst lost or duplicated structure");
	state=Apply(state,burst);Ack(box,burst);
	Require(Publish(box,pending)&&!box.Ready(),"same socket created a revision");
	auto stale=burst;stale.base=state.revision;stale.scene=state.revision+1;stale.render=state.render+1;
	stale.operations.resize(1);auto bad=std::make_shared<d::Bytes>(*stale.operations[0].value);
	d::W64(bad->data(),d::R64(bad->data())+1);stale.operations[0].value=bad;
	d::Model untouched=state;
	Require(!state.Apply(stale,untouched,error)&&Same(untouched,state),"stale socket mutated model");
	// Both directions must suppress obsolete slots, including a graph edit which
	// coalesces with unacknowledged values of the old structure.
	now+=200;Require(Publish(box,diffuse)&&box.Next(),"principled to diffuse");auto toDiffuse=Packet(box);
	state=Apply(state,toDiffuse);
	now+=20;Require(Publish(box,principal),"back to principled while awaiting ACK");Ack(box,toDiffuse);
	now+=200;Require(box.Next(),"coalesced graph generation missing");auto toPrincipal=Packet(box);
	for(const auto& op:toPrincipal.operations)
		if(d::material::IsSocketField(op.key.field))Require(d::material::FieldNode(op.key.field)==1,"retired emission socket leaked");
	state=Apply(state,toPrincipal);Ack(box,toPrincipal);
	d::Mailbox fresh(Clock);Fields full=Fixture();for(unsigned f=1;f<=9;++f)full.erase({1,d::Material,f});
	for(const auto& [key,value]:principal)full[key]=value;
	Require(fresh.Begin(202,quality)&&Publish(fresh,full)&&fresh.Next(),"independent graph reload");
	const auto independent=Apply({},Packet(fresh));
	for(const auto& [key,value]:independent.fields)Require(state.Get(key.kind,key.id,key.field)&&*state.Get(key.kind,key.id,key.field)==*value,"graph delta differs from full export");
}
static void ObjectContract()
{
	namespace o=cinecycles::object_settings;
	o::State state;unsigned resolved=0;
	o::Override grandparent;grandparent.groups=o::Visibility|o::Exclusion|o::Matte;
	grandparent.values.rays=0;grandparent.values.excluded=true;grandparent.values.holdout=true;
	o::Override parent;parent.values.rays=0; // No Override: values have no effect.
	o::Override child;child.groups=o::Visibility|o::Exclusion;
	child.values.rays=o::All;child.values.excluded=false;
	o::Accumulate(state,resolved,child);o::Accumulate(state,resolved,parent);o::Accumulate(state,resolved,grandparent);
	Require(state.rays==o::All&&!state.excluded&&state.holdout,"nearest group did not replace parent atomically");
	state={};resolved=0;child.enabled=false;
	o::Accumulate(state,resolved,child);o::Accumulate(state,resolved,parent);o::Accumulate(state,resolved,grandparent);
	Require(state.rays==0&&state.excluded&&state.holdout,"disabled tag blocked ancestor inheritance");
	for(unsigned enabled=0;enabled<2;++enabled)for(unsigned exclude=0;exclude<2;++exclude)
	{
		const auto old=o::Legacy(enabled!=0,exclude!=0);
		Require(old.enabled==bool(enabled)&&old.values.excluded==bool(exclude)&&
			old.groups==(exclude?o::Exclusion:0u),"legacy migration activated former placeholders");
	}
	state={};resolved=0;
	o::Accumulate(state,resolved,o::Legacy(true,false));o::Accumulate(state,resolved,o::Legacy(true,true));
	Require(state.excluded&&state.rays==o::All&&state.terminatorGeometry==.1f,"legacy Exclude or native defaults changed");
	Fields fixture=Fixture();fixture[{2,d::Object,3}]=Word(o::All);fixture[{2,d::Object,4}]=Word(0);
	fixture[{2,d::Object,5}]=Word(0);fixture[{2,d::Object,6}]=Floats({.1f});fixture[{2,d::Object,7}]=Floats({0});
	d::Quality quality;d::Mailbox box(Clock);now+=1000;
	Require(box.Begin(301,quality)&&Publish(box,fixture)&&box.Next(),"object property full load");
	auto first=Packet(box);auto model=Apply({},first);Ack(box,first);
	d::Transaction ignored;std::string error;
	Require(!d::Decode(box.Packet()->data,box.Packet()->size,ignored,error,true,true,false),"unnegotiated object properties accepted");
	Fields edit;edit[{2,d::Object,3}]=Word(o::All&~o::Camera);now+=200;
	Require(Publish(box,edit)&&box.Next(),"ray visibility delta");auto changed=Packet(box);
	Require(changed.operations.size()==1&&changed.operations[0].key==d::Key{2,d::Object,3},"object change sent geometry or other fields");
	const auto* mesh=model.Get(d::Mesh,2,1);model=Apply(model,changed);Ack(box,changed);
	Require(model.Get(d::Mesh,2,1)==mesh,"object properties copied mesh");
	Require(Publish(box,edit)&&!box.Ready(),"identical object values created a revision");
	const auto invalidMask=Word(64),invalidId=Word(32768),nan=Floats({std::numeric_limits<float>::quiet_NaN()});
	Require(!d::ValidScalar({2,d::Object,3},invalidMask.data(),4),"unknown ray categories accepted");
	Require(!d::ValidScalar({2,d::Object,5},invalidId.data(),4),"out-of-range pass index accepted");
	Require(!d::ValidScalar({2,d::Object,6},nan.data(),4),"nonfinite terminator accepted");
	auto missing=first;missing.epoch=302;
	for(auto it=missing.operations.begin();it!=missing.operations.end();++it)
		if(it->key==d::Key{2,d::Object,7}){missing.operations.erase(it);break;}
	d::Model empty,out;Require(!empty.Apply(missing,out,error)&&out.fields.empty(),"partial initial property block accepted");
}
static void BindingContract()
{
	namespace b=d::binding;
	Fields fixture=Fixture();const auto topology=d::R64(fixture.at({2,d::Mesh,1}).data()+8);
	d::Bytes uv(d::kUvHeader+2*(8+24));d::W32(uv.data(),d::kUvVersion);d::W32(uv.data()+4,1);d::W64(uv.data()+8,topology);d::W32(uv.data()+16,2);
	for(unsigned i=0;i<2;++i)d::W32(uv.data()+d::kUvHeader+i*32,i);
	fixture[{2,d::Mesh,d::kUvField}]=uv;
	d::Bytes map(b::kMapHeader+2*b::kSlot+4);d::W32(map.data(),b::kVersion);d::W32(map.data()+4,1);d::W64(map.data()+8,topology);d::W32(map.data()+16,2);
	d::Bytes meta(b::kMetaHeader+2*b::kRecord);d::W32(meta.data(),b::kVersion);d::W32(meta.data()+4,2);
	for(unsigned i=0;i<2;++i)
	{
		auto* slot=map.data()+b::kMapHeader+i*b::kSlot;d::W64(slot,1001+i);d::W64(slot+8,1);
		auto* r=meta.data()+b::kMetaHeader+i*b::kRecord;d::W64(r,1001+i);d::W32(r+8,i);d::W32(r+12,6);
		for(unsigned m:{24u,72u})for(unsigned diagonal:{0u,20u,40u})d::WF(r+m+diagonal,1);
		for(unsigned offset=120;offset<132;offset+=4)d::WF(r+offset,1);d::WF(r+132,.01f);
		d::WF(r+b::kUvTransformOffset+8,1);d::WF(r+b::kUvTransformOffset+12,1);
		d::W32(r+b::kUnderOffset,b::kNoSlot);
	}
	Require(b::ValidMap(map.data(),unsigned(map.size()))&&b::ValidMeta(meta.data(),unsigned(meta.size()))&&b::Compatible(map.data(),meta.data()),"independent binding map/metadata schema");
	{
		// M15: slot 0 is a Tile off decal over slot 1; a stack must end and never loop.
		auto layered=meta;auto* top=layered.data()+b::kMetaHeader;
		d::W32(top+b::kLayerOffset,b::LayerTileOff|b::LayerFront);d::W32(top+b::kUnderOffset,1);
		Require(b::ValidMeta(layered.data(),unsigned(layered.size())),"Material Tag stack rejected");
		auto loop=layered;d::W32(loop.data()+b::kMetaHeader+b::kRecord+b::kUnderOffset,0);
		Require(!b::ValidMeta(loop.data(),unsigned(loop.size())),"cyclic Material Tag stack accepted");
		auto self=meta;d::W32(self.data()+b::kMetaHeader+b::kUnderOffset,0);
		Require(!b::ValidMeta(self.data(),unsigned(self.size())),"slot drawn beneath itself accepted");
		auto range=meta;d::W32(range.data()+b::kMetaHeader+b::kUnderOffset,2);
		Require(!b::ValidMeta(range.data(),unsigned(range.size())),"slot beneath out of range accepted");
		auto sides=layered;d::W32(sides.data()+b::kMetaHeader+b::kLayerOffset,b::LayerFront|b::LayerBack);
		Require(!b::ValidMeta(sides.data(),unsigned(sides.size())),"Side Front and Back at once accepted");
		auto unknown=layered;d::W32(unknown.data()+b::kMetaHeader+b::kLayerOffset,16);
		Require(!b::ValidMeta(unknown.data(),unsigned(unknown.size())),"unknown layer flag accepted");
	}
	for(unsigned n=0;n<meta.size();++n)Require(!b::ValidMeta(meta.data(),n),"truncated binding metadata accepted");
	auto negative=meta;d::WF(negative.data()+b::kMetaHeader+b::kUvTransformOffset+8,-1);
	Require(b::ValidMeta(negative.data(),unsigned(negative.size())),"negative Tiles U rejected");
	auto zero=negative;d::WF(zero.data()+b::kMetaHeader+b::kUvTransformOffset+8,0);
	Require(!b::ValidMeta(zero.data(),unsigned(zero.size())),"zero Tiles accepted");
	auto invalid=negative;d::WF(invalid.data()+b::kMetaHeader+b::kUvTransformOffset,std::numeric_limits<float>::quiet_NaN());
	Require(!b::ValidMeta(invalid.data(),unsigned(invalid.size())),"NaN UV offset accepted");
	auto legacy=meta;d::W32(legacy.data(),1);
	Require(!b::ValidMeta(legacy.data(),unsigned(legacy.size())),"legacy binding version accepted as v2");
	auto duplicate=map;d::W64(duplicate.data()+b::kMapHeader+b::kSlot,1001);
	Require(!b::ValidMap(duplicate.data(),unsigned(duplicate.size())),"duplicate assignment ID accepted");
	fixture[{2,d::Mesh,b::kMapField}]=map;fixture[{2,d::Mesh,b::kMetaField}]=meta;
	d::Quality quality;d::Mailbox box(Clock);now+=1000;
	Require(box.Begin(401,quality)&&Publish(box,fixture)&&box.Next(),"binding full load");auto first=Packet(box);auto model=Apply({},first);Ack(box,first);
	d::Transaction ignored;std::string error;
	Require(!d::Decode(box.Packet()->data,box.Packet()->size,ignored,error,true,true,true,false),"unnegotiated binding metadata accepted");
	Fields axis;auto moved=meta;d::WF(moved.data()+b::kMetaHeader+24+12,25);axis[{2,d::Mesh,b::kMetaField}]=moved;now+=200;
	Require(Publish(box,axis)&&box.Next(),"axis metadata delta");auto changed=Packet(box);
	Require(changed.operations.size()==1&&changed.operations[0].key==d::Key{2,d::Mesh,b::kMetaField},"axis edit transmitted UVs, face map or positions");
	const auto* mesh=model.Get(d::Mesh,2,1);const auto* coordinates=model.Get(d::Mesh,2,d::kUvField);
	model=Apply(model,changed);Ack(box,changed);
	Require(model.Get(d::Mesh,2,1)==mesh&&model.Get(d::Mesh,2,d::kUvField)==coordinates,"metadata edit copied geometry/UV buffers");
	Require(Publish(box,axis)&&!box.Ready(),"duplicate axis observation created a revision");
	Fields tiling;auto tiled=moved;d::WF(tiled.data()+b::kMetaHeader+b::kUvTransformOffset,.25f);
	d::WF(tiled.data()+b::kMetaHeader+b::kUvTransformOffset+8,-1);tiling[{2,d::Mesh,b::kMetaField}]=tiled;now+=200;
	Require(Publish(box,tiling)&&box.Next(),"negative tiling delta");auto tilingTx=Packet(box);
	Require(tilingTx.operations.size()==1&&tilingTx.operations[0].key==d::Key{2,d::Mesh,b::kMetaField},"tiling edit transmitted geometry or assignment map");
	model=Apply(model,tilingTx);Ack(box,tilingTx);
	Require(model.Get(d::Mesh,2,1)==mesh&&model.Get(d::Mesh,2,d::kUvField)==coordinates,"tiling edit copied vertices or UVs");
	Require(Publish(box,tiling)&&!box.Ready(),"duplicate tiling created a revision");
	Fields selection;auto selected=map;d::W32(selected.data()+b::kMapHeader+2*b::kSlot,1);selection[{2,d::Mesh,b::kMapField}]=selected;now+=200;
	Require(Publish(box,selection)&&box.Next(),"selection binding delta");auto selectedTx=Packet(box);
	Require(selectedTx.operations.size()==1&&selectedTx.operations[0].key.field==b::kMapField,"selection edit transmitted mesh");
	model=Apply(model,selectedTx);Ack(box,selectedTx);
	Require(model.Get(d::Mesh,2,1)==mesh,"selection changed position blob");
	auto stale=selectedTx;stale.base=model.revision;stale.scene=model.revision+1;stale.render=model.render+1;
	auto bad=std::make_shared<d::Bytes>(selected);d::W64(bad->data()+8,topology+1);stale.operations={{ {2,d::Mesh,b::kMapField},bad }};
	d::Model untouched=model;Require(!model.Apply(stale,untouched,error)&&Same(untouched,model),"stale assignment topology mutated model");
	// The new map is authoritative even when old Mesh field 1 still names a
	// removed material. Shader reassignment must not force a vertex update.
	Fields reassigned;for(const auto& [key,value]:Fixture())if(key.kind==d::Material)reassigned[{2,d::Material,key.field}]=value;
	reassigned[{1,d::Material,0}]=Word(0);for(unsigned i=0;i<2;++i)d::W64(selected.data()+b::kMapHeader+i*b::kSlot+8,2);
	reassigned[{2,d::Mesh,b::kMapField}]=selected;now+=200;Require(Publish(box,reassigned)&&box.Next(),"reassignment plus material removal");
	model=Apply(model,Packet(box));Require(model.Get(d::Mesh,2,1)==mesh&&!model.Present(d::Material,1),"legacy IDs forced geometry rewrite or material retention");
}
// M6a/M7 wire regression cases, prepared only; execution requires permission.
static void ContextNormalContract()
{
 namespace m=d::material;
 const unsigned types[]={m::Principled,m::UvMap,m::Mapping,m::ImageTexture,m::NormalMap,m::Bump};
 // Normal -> Bump -> Surface, image color -> Normal and alpha -> height.
 const unsigned wires[][4]={{6,0,1,10},{2,0,3,4},{3,0,4,6},{4,0,5,5},{4,1,6,4},{5,0,6,6}};
 d::Bytes graph(m::kHeader+6*m::kNode+6*m::kLink);
 d::W32(graph.data(),m::kVersion);d::W32(graph.data()+4,6);d::W32(graph.data()+8,6);d::W32(graph.data()+12,1);
 for(unsigned i=0;i<6;++i){d::W32(graph.data()+m::kHeader+i*m::kNode,i+1);d::W32(graph.data()+m::kHeader+i*m::kNode+4,types[i]);}
 for(unsigned i=0;i<6;++i)for(unsigned j=0;j<4;++j)d::W32(graph.data()+m::kHeader+6*m::kNode+i*m::kLink+j*4,wires[i][j]);
 d::W64(graph.data()+16,m::StructureHash(graph.data(),unsigned(graph.size())));
 Require(m::ValidGraph(graph.data(),unsigned(graph.size()))&&m::NeedsBinding(graph.data()),"normal/bump/context graph rejected");
 auto wrong=graph;d::W32(wrong.data()+m::kHeader+6*m::kNode,4); // RGB -> Normal, never an implicit vector conversion.
 d::W64(wrong.data()+16,m::StructureHash(wrong.data(),unsigned(wrong.size())));
 Require(!m::ValidGraph(wrong.data(),unsigned(wrong.size())),"color accepted as a surface normal");
 wrong=graph;d::W32(wrong.data(),2);Require(!m::ValidGraph(wrong.data(),unsigned(wrong.size())),"old material schema accepted");
 const d::U64 generation=d::R64(graph.data()+16);
 auto parameter=[&](unsigned type,const d::Bytes& payload){d::Bytes out(m::kValueHeader+payload.size());d::W64(out.data(),generation);d::W32(out.data()+8,type);std::memcpy(out.data()+m::kValueHeader,payload.data(),payload.size());return out;};
 auto scale=parameter(m::Vector3,Floats({-1,2,1}));
 Require(m::ValidParameter(m::Mapping,3,scale.data(),unsigned(scale.size()),generation),"signed context scale rejected");
 d::WF(scale.data()+m::kValueHeader,0);
 Require(!m::ValidParameter(m::Mapping,3,scale.data(),unsigned(scale.size()),generation),"zero context scale accepted");
 auto convention=parameter(m::Word,Word(1));
 Require(m::ValidParameter(m::NormalMap,4,convention.data(),unsigned(convention.size()),generation),"DirectX convention rejected");
 d::W32(convention.data()+m::kValueHeader,2);
 Require(!m::ValidParameter(m::NormalMap,4,convention.data(),unsigned(convention.size()),generation),"unknown convention accepted");
 auto height=parameter(m::Scalar,Floats({-.25f}));
 Require(m::ValidParameter(m::Bump,4,height.data(),unsigned(height.size()),generation),"signed bump height rejected");
 Require(!m::ValidParameter(m::Bump,2,height.data(),unsigned(height.size()),generation),"negative bump distance accepted");
 auto name=parameter(m::Utf8,d::Bytes{0});
 Require(m::ValidParameter(m::UvMap,1,name.data(),unsigned(name.size()),generation),"implicit passthrough UV name rejected");
 // Native/host acceptance also verifies coalescing and delta-versus-full state.
}
// Converter v4: packed channels remain distinct, and native color arithmetic
// accepts signed affine coefficients without weakening normal/vector typing.
// Prepared source cases; no execution without separate user permission.
static void ConverterChannelContract()
{
 namespace m=d::material;
 const unsigned types[]={m::Principled,m::ImageTexture,m::RgbSplit,m::ColorAdjust};
 const unsigned wires[][4]={{4,0,1,1},{3,1,1,3},{3,2,1,4},{2,0,3,1},{2,0,4,1}};
 d::Bytes graph(m::kHeader+4*m::kNode+5*m::kLink);
 d::W32(graph.data(),m::kVersion);d::W32(graph.data()+4,4);d::W32(graph.data()+8,5);d::W32(graph.data()+12,1);
 for(unsigned i=0;i<4;++i){d::W32(graph.data()+m::kHeader+i*m::kNode,i+1);d::W32(graph.data()+m::kHeader+i*m::kNode+4,types[i]);}
 for(unsigned i=0;i<5;++i)for(unsigned j=0;j<4;++j)d::W32(graph.data()+m::kHeader+4*m::kNode+i*m::kLink+j*4,wires[i][j]);
 d::W64(graph.data()+16,m::StructureHash(graph.data(),unsigned(graph.size())));
 Require(m::ValidGraph(graph.data(),unsigned(graph.size())),"packed G roughness/B metallic graph rejected");
 auto invalid=graph;d::W32(invalid.data()+m::kHeader+4*m::kNode+m::kLink+4,3);
 d::W64(invalid.data()+16,m::StructureHash(invalid.data(),unsigned(invalid.size())));
 Require(!m::ValidGraph(invalid.data(),unsigned(invalid.size())),"fourth RGB splitter output accepted");
 invalid=graph;d::W32(invalid.data(),3);
 Require(!m::ValidGraph(invalid.data(),unsigned(invalid.size())),"v3 graph accepted by current contract");
 d::Bytes coefficient(m::kValueHeader+12);d::W64(coefficient.data(),d::R64(graph.data()+16));d::W32(coefficient.data()+8,m::Color3);
 for(unsigned i=0;i<3;++i)d::WF(coefficient.data()+m::kValueHeader+i*4,-1);
 Require(m::ValidParameter(m::ColorAdjust,2,coefficient.data(),unsigned(coefficient.size()),d::R64(graph.data()+16)),"affine inversion coefficient rejected");
 d::WF(coefficient.data()+m::kValueHeader,std::numeric_limits<float>::infinity());
 Require(!m::ValidParameter(m::ColorAdjust,2,coefficient.data(),unsigned(coefficient.size()),d::R64(graph.data()+16)),"infinite color coefficient accepted");
}
// M8a portable contract cases. Prepared only; execution needs separate approval.
static void NodeLayerContract()
{
 namespace m=d::material;
 const unsigned types[]={m::MixClosure,m::Principled,m::Transparent,m::MaskMultiply,m::MixColor};
 const unsigned wires[][4]={{4,0,1,1},{2,0,1,2},{3,0,1,3},{5,0,2,1}};
 d::Bytes graph(m::kHeader+5*m::kNode+4*m::kLink);
 d::W32(graph.data(),m::kVersion);d::W32(graph.data()+4,5);d::W32(graph.data()+8,4);d::W32(graph.data()+12,1);
 for(unsigned i=0;i<5;++i){d::W32(graph.data()+m::kHeader+i*m::kNode,i+1);d::W32(graph.data()+m::kHeader+i*m::kNode+4,types[i]);}
 for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j)d::W32(graph.data()+m::kHeader+5*m::kNode+i*m::kLink+j*4,wires[i][j]);
 const auto rehash=[](d::Bytes& value){d::W64(value.data()+16,m::StructureHash(value.data(),unsigned(value.size())));};
 rehash(graph);
 Require(m::ValidGraph(graph.data(),unsigned(graph.size())),"mixed shader root with non-root Principled rejected");
 auto missing=graph;
 missing.erase(missing.begin()+m::kHeader+5*m::kNode+m::kLink,missing.begin()+m::kHeader+5*m::kNode+2*m::kLink);
 d::W32(missing.data()+8,3);rehash(missing);
 Require(!m::ValidGraph(missing.data(),unsigned(missing.size())),"Mix Shader with missing closure accepted");
 auto old=graph;d::W32(old.data(),4);rehash(old);
 Require(!m::ValidGraph(old.data(),unsigned(old.size())),"old graph version accepted for layered nodes");
 const auto generation=d::R64(graph.data()+16);
 const auto parameter=[&](unsigned type,const d::Bytes& payload)
 {
  d::Bytes value(m::kValueHeader+payload.size());d::W64(value.data(),generation);d::W32(value.data()+8,type);
  std::memcpy(value.data()+m::kValueHeader,payload.data(),payload.size());return value;
 };
 Fields fields=Fixture();for(unsigned socket=1;socket<=9;++socket)fields.erase({1,d::Material,socket});
 fields[{1,d::Material,m::kGraphField}]=graph;
 const auto principal=GraphMaterial(1);
 for(unsigned socket=1;socket<=m::ParameterCount(m::Principled);++socket)
 {
  auto value=principal.at({1,d::Material,m::Field(1,socket)});d::W64(value.data(),generation);
  fields[{1,d::Material,m::Field(2,socket)}]=value;
 }
 fields[{1,d::Material,m::Field(1,1)}]=parameter(m::Scalar,Floats({.5f}));
 fields[{1,d::Material,m::Field(3,1)}]=parameter(m::Color3,Floats({1,1,1}));
 fields[{1,d::Material,m::Field(4,1)}]=parameter(m::Scalar,Floats({1}));
 fields[{1,d::Material,m::Field(4,2)}]=parameter(m::Scalar,Floats({.75f}));
 fields[{1,d::Material,m::Field(5,1)}]=parameter(m::Scalar,Floats({.5f}));
 fields[{1,d::Material,m::Field(5,2)}]=parameter(m::Color3,Floats({.1f,.2f,.3f}));
 fields[{1,d::Material,m::Field(5,3)}]=parameter(m::Color3,Floats({2,4,8}));
 const auto& hdr=fields.at({1,d::Material,m::Field(5,3)});
 Require(m::ValidParameter(m::MixColor,3,hdr.data(),unsigned(hdr.size()),generation),"Mix Color clamped HDR inputs");
 auto invalid=fields.at({1,d::Material,m::Field(1,1)});d::WF(invalid.data()+m::kValueHeader,1.01f);
 Require(!m::ValidParameter(m::MixClosure,1,invalid.data(),unsigned(invalid.size()),generation),"invalid stored closure factor accepted");
 d::Quality quality;quality.width=640;quality.height=400;
 d::Mailbox box(Clock);now+=1000;
 Require(box.Begin(340,quality)&&Publish(box,fields)&&box.Next(),"layered full scene publication");
 const auto full=Packet(box);auto state=Apply({},full);Ack(box,full);
 Fields edit;edit[{1,d::Material,m::Field(4,2)}]=parameter(m::Scalar,Floats({.25f}));
 now+=1000;Require(Publish(box,edit)&&box.Next(),"mask strength delta missing");
 const auto changed=Packet(box);
 Require(changed.operations.size()==1&&changed.operations[0].key==edit.begin()->first,"mask edit changed graph or geometry");
 state=Apply(state,changed);Ack(box,changed);
 fields[edit.begin()->first]=edit.begin()->second;
 d::Mailbox fresh(Clock);Require(fresh.Begin(341,quality)&&Publish(fresh,fields)&&fresh.Next(),"independent layered full export missing");
 const auto independent=Apply({},Packet(fresh));
 Require(Same(state,independent),"layered delta differs from independent full state");
}
static void LightDescContract()
{
 namespace l=d::lighting;
 d::Bytes spec(l::kBytes);d::W32(spec.data(),1);d::W32(spec.data()+4,l::CastShadow|l::Mis|l::Normalize);
 d::W32(spec.data()+8,1024);d::WF(spec.data()+20,.8f);d::WF(spec.data()+24,.25f);d::WF(spec.data()+28,.009f);d::WF(spec.data()+32,1);
 Require(l::Valid(spec.data(),unsigned(spec.size())),"LightDesc valid fixture");
 auto bad=spec;d::W32(bad.data()+4,128);Require(!l::Valid(bad.data(),unsigned(bad.size())),"unknown light flags accepted");
 auto glow=spec;d::W32(glow.data()+4,l::CastShadow|l::Mis|l::Portal|l::PortalEmits);Require(l::Valid(glow.data(),unsigned(glow.size())),"emitting portal flag rejected");
 bad=spec;d::WF(bad.data()+24,std::numeric_limits<float>::quiet_NaN());Require(!l::Valid(bad.data(),unsigned(bad.size())),"NaN spot blend accepted");
 bad=spec;d::W32(bad.data()+8,1025);Require(!l::Valid(bad.data(),unsigned(bad.size())),"light bounce overflow accepted");
 auto fall=spec;d::W32(fall.data()+36,l::Constant);Require(l::Valid(fall.data(),unsigned(fall.size())),"Constant falloff rejected");
 d::W32(fall.data()+36,l::Linear);Require(!l::Valid(fall.data(),unsigned(fall.size())),"Linear falloff without radius accepted");
 d::WF(fall.data()+40,5);Require(l::Valid(fall.data(),unsigned(fall.size())),"Linear falloff with radius rejected");
 d::W32(fall.data()+36,3);Require(!l::Valid(fall.data(),unsigned(fall.size())),"unknown falloff accepted");
 bad=spec;d::W32(bad.data()+44,1);Require(!l::Valid(bad.data(),unsigned(bad.size())),"reserved light word accepted");
 const char exact[]="worker=test LightDesc=1 protocol=1",wrong[]="worker=LightDesc=10 LightDesc=11";
 Require(l::HasCapability(exact,sizeof(exact)-1),"named light capability missing");
 Require(!l::HasCapability(wrong,sizeof(wrong)-1),"substring accepted as light capability");
 const unsigned char empty[]={0},embedded[]={'a',0,'b',0};
 Require(l::ValidPath(empty,1),"empty light resource path rejected");Require(!l::ValidPath(embedded,4),"embedded NUL light resource accepted");
 d::Transaction source;source.render=1;source.epoch=1;source.scene=1;source.flags=d::kFull;source.width=64;source.height=64;source.samples=1;
 source.operations.push_back({{10,d::Light,4},std::make_shared<const d::Bytes>(Word(l::Spot))});
 source.operations.push_back({{10,d::Light,l::kField},std::make_shared<const d::Bytes>(spec)});
 d::Bytes packet(d::kHeader);d::W64(packet.data(),1);d::W32(packet.data()+8,64);d::W32(packet.data()+12,64);d::W32(packet.data()+16,1);
 d::W32(packet.data()+24,d::kMagic);d::W32(packet.data()+28,d::kFull);d::W64(packet.data()+32,1);d::W64(packet.data()+48,1);d::W32(packet.data()+56,2);
 for(const auto& op:source.operations){const size_t off=packet.size();packet.resize(off+d::kOperation+op.value->size());
  d::W32(packet.data()+off,op.key.kind|(op.key.field<<16));d::W32(packet.data()+off+4,unsigned(op.value->size()));d::W64(packet.data()+off+8,op.key.id);
  std::memcpy(packet.data()+off+d::kOperation,op.value->data(),op.value->size());}
 Require(d::RequiresLightDesc(packet.data(),unsigned(packet.size())),"extended revision not gated");
 d::Transaction decoded;std::string error;
 Require(!d::Decode(packet.data(),unsigned(packet.size()),decoded,error),"unnegotiated extended light decoded");
 Require(d::Decode(packet.data(),unsigned(packet.size()),decoded,error,true,true,true,true,true,false,true),"negotiated light description rejected");
 // A complete baseline makes the following rejection about light resources,
 // rather than an unrelated missing camera/settings in an empty scene.
 d::Model model;
 for(const auto& [key,value]:Fixture())model.fields[key]=std::make_shared<const d::Bytes>(value);
 Fields light;
 light[{10,d::Light,0}]=Word(1);light[{10,d::Light,1}]=Floats({0,0,0});light[{10,d::Light,2}]=Floats({1,1,1});
 light[{10,d::Light,3}]=Floats({.1f});light[{10,d::Light,4}]=Word(l::Spot);
 light[{10,d::Light,5}]=Floats({1,0,0});light[{10,d::Light,6}]=Floats({0,1,0});light[{10,d::Light,7}]=Floats({0,0,1});
 light[{10,d::Light,8}]=Floats({1});light[{10,d::Light,9}]=Floats({1});light[{10,d::Light,10}]=Floats({3.14159265f});light[{10,d::Light,11}]=Word(0);
 light[{10,d::Light,l::kField}]=spec;
 for(const auto& [key,value]:light)model.fields[key]=std::make_shared<const d::Bytes>(value);
 Require(!model.Validate(error) && error=="Incomplete extended light resources","missing resources not rejected at light contract");
 model.fields[{10,d::Light,l::kImage}]=std::make_shared<const d::Bytes>(d::Bytes{0});
 model.fields[{10,d::Light,l::kIes}]=std::make_shared<const d::Bytes>(d::Bytes{0});
 Require(model.Validate(error),"complete Spot light model rejected");
 source.operations.clear();
 for(const auto& [key,value]:model.fields)source.operations.push_back({key,value});
 d::Model emptyModel,candidate;Require(emptyModel.Apply(source,candidate,error),"complete light full transaction rejected");
 auto portal=spec;d::W32(portal.data()+4,l::Portal);
 candidate.fields[{10,d::Light,l::kField}]=std::make_shared<const d::Bytes>(portal);
 Require(!candidate.Validate(error) && error=="Portal requires area light","Spot portal accepted");
 // kSky: disabled payload is valid on any extended light; Enabled requires a Dome.
 candidate.fields[{10,d::Light,l::kField}]=std::make_shared<const d::Bytes>(spec);
 d::Bytes sky(l::kSkyBytes,0);d::W32(sky.data(),l::kSkyVersion);d::W32(sky.data()+4,l::MultipleScattering);
 d::WF(sky.data()+12,2.2f);d::WF(sky.data()+16,.3f);d::WF(sky.data()+20,1);d::WF(sky.data()+24,.009512f);d::WF(sky.data()+28,1);
 d::WF(sky.data()+32,0);d::WF(sky.data()+36,1);d::WF(sky.data()+40,0);
 Require(l::ValidSky(sky.data(),unsigned(sky.size())),"valid sky rejected");
 candidate.fields[{10,d::Light,l::kSky}]=std::make_shared<const d::Bytes>(sky);
 Require(candidate.Validate(error),"disabled sky on a Spot rejected");
 d::W32(sky.data()+8,l::Enabled|l::SunDisc);candidate.fields[{10,d::Light,l::kSky}]=std::make_shared<const d::Bytes>(sky);
 Require(!candidate.Validate(error) && error=="Light sky requires an extended Dome light","enabled sky on a Spot accepted");
 auto badSky=sky;d::WF(badSky.data()+36,0);Require(!l::ValidSky(badSky.data(),unsigned(badSky.size())),"zero sun direction accepted");
}

#include "material_nodes_ext_tests.inc"
#include "curves_tests.inc"
#include "volumes_tests.inc"
#include "subdivision_tests.inc"
int main()
{
	const auto fixture=Fixture();d::Quality q;q.width=640;q.height=400;
	d::Mailbox box(Clock);Require(box.Begin(7,q),"mailbox allocation");Require(Publish(box,fixture),"initial publication");
	Require(box.Next(),"first load");auto first=Packet(box);Require(first.epoch==7 && first.scene==1 && first.base==0 && first.width==192 && first.height==120,"interactive initial settings");
	auto state=Apply({},first);Ack(box,first);
	for(unsigned n=0;n<box.Packet()->size;++n){d::Transaction ignored;std::string error;Require(!d::Decode(box.Packet()->data,n,ignored,error),"truncated packet accepted");}
	Fields edit;edit[{1,d::Camera,1}]=fixture.at({1,d::Camera,1});d::WF(edit.at({1,d::Camera,1}).data()+12,1);
	edit[{1,d::Material,2}]=Floats({.2f,.3f,.4f});now=1200;Require(Publish(box,edit),"independent camera/material publication");Require(box.Next(),"camera+material update");
	auto second=Packet(box);Require(second.scene==2 && second.operations.size()==2,"one observation revision");
	state=Apply(state,second);
	Fields burst;burst[{1,d::Camera,2}]=Floats({1.1f});burst[{1,d::Material,4}]=Floats({.3f});
	d::Bytes mesh=fixture.at({2,d::Mesh,1});d::WF(mesh.data()+16,-2);burst[{2,d::Mesh,1}]=mesh;
	now=1220;Require(Publish(box,burst),"first pending ranges");
	d::WF(mesh.data()+16+2*12,2);burst.clear();burst[{2,d::Mesh,1}]=mesh;
	now=1230;Require(Publish(box,burst),"second disjoint range while awaiting ACK");Require(!box.Next(),"sent without applied ACK");
	Ack(box,second);now=1400;Require(box.Next(),"pending fields were lost after ACK");auto third=Packet(box);
	Require(third.scene==3 && third.base==2 && third.operations.size()==3,"burst independent fields lost");
	bool ranges=false;for(const auto& op:third.operations)if(op.key.kind==d::Mesh){ranges=op.key.field==2;Require(d::R32(op.value->data()+16)==2,"disjoint ranges not retained");}
	Require(ranges,"whole mesh retransmitted with unchanged topology");state=Apply(state,third);Ack(box,third);
	Fields fresh=fixture;fresh[{1,d::Camera,1}]=edit.at({1,d::Camera,1});fresh[{1,d::Material,2}]=edit.at({1,d::Material,2});fresh[{1,d::Camera,2}]=Floats({1.1f});fresh[{1,d::Material,4}]=Floats({.3f});fresh[{2,d::Mesh,1}]=mesh;
	d::Mailbox reference(Clock);Require(reference.Begin(99,q)&&Publish(reference,fresh)&&reference.Next(),"independent reference load");
	Require(Same(state,Apply({},Packet(reference))),"delta result differs from independent full model");
	for(unsigned i=0;i<1000;++i){Require(Publish(box,fresh),"duplicate observation publication");Require(!box.Ready(),"duplicate observation caused render");}
	now=1800;Require(box.Next(),"settle missing without another observation");auto settle=Packet(box);
	Require(settle.scene==3 && settle.operations.empty() && settle.width==640 && settle.height==400 && settle.samples==32,"settle mutates scene or uses interactive quality");
	state=Apply(state,settle);Ack(box,settle);now=9999;Require(!box.Ready(),"settle repeats forever");
	d::Model untouched=state;std::string error;auto stale=third;stale.epoch=6;stale.render=100;
	Require(!state.Apply(stale,untouched,error)&&Same(untouched,state),"stale epoch mutates model");stale=third;stale.base=1;stale.render=101;
	Require(!state.Apply(stale,untouched,error)&&Same(untouched,state),"stale base mutates model");
	const auto* fullReference=reference.Packet();
	Require(box.RequestValidation(fullReference->data,fullReference->size,box.Generation()),"validation queue");
	Require(box.Next(),"validation request not serviced independently");auto validation=Packet(box);
	Require((validation.flags&d::kValidateFlag) && validation.scene==3,"validation mutates scene revision");
	Require(validation.width==640 && validation.height==400 && validation.samples==32,"validation changes render quality");
	Ack(box,validation);box.ValidationFinished(true);Require(box.ValidationResult()==1,"native validation report lost");
	Require(box.RequestValidation(fullReference->data,fullReference->size,box.Generation()-1),"stale reference queue");now+=1000;
	Require(!box.Next() && box.ValidationResult()==2,"stale reference falsely compared");
	Require(!box.Applied(settle.epoch,settle.scene,settle.render)&&box.Failed()&&!box.Ready(),"duplicate ACK not frozen");
	Require(box.Begin(8,q)&&Publish(box,fresh)&&box.Next(),"manual epoch recovery");auto recovery=Packet(box);Require(recovery.epoch==8 && recovery.base==0,"reload epoch isolation");
	Ack(box,recovery);now+=100;Fields camera;camera[{1,d::Camera,2}]=Floats({.9f});Require(Publish(box,camera),"navigation publication");box.Progress(recovery.render,0);
	now+=1000;Require(!box.Ready(),"cold first sample protection removed");now+=2100;Require(box.Ready(),"cold protection is unbounded");
	// Full-resolution interaction retains low interactive sample count and ACKs;
	// returning to adaptive resolution must take effect without reloading a scene.
	d::Mailbox full(Clock);q.width=1920;q.height=1080;q.fullResolutionDuringInput=1;
	Require(full.Begin(31,q)&&Publish(full,fixture)&&full.Next(),"full-resolution load");
	auto fullLoad=Packet(full);Require(fullLoad.width==1920&&fullLoad.height==1080&&fullLoad.samples==4&&(fullLoad.flags&d::kInteractive),"full resolution lost interactive sampling");
	Ack(full,fullLoad);q.fullResolutionDuringInput=0;Require(full.SetQuality(q),"live adaptive switch");now+=200;
	Require(Publish(full,camera)&&full.Next(),"adaptive switch pending");auto adaptive=Packet(full);
	Require(adaptive.width==192&&adaptive.height==108&&!(adaptive.flags&d::kFull),"adaptive switch reloaded scene or ignored edge");
	Ack(full,adaptive);now+=400;Require(full.Next(),"adaptive settle missing");auto settled=Packet(full);
	Require(settled.width==1920&&settled.height==1080&&settled.samples==32,"adaptive settle quality");
	Ack(full,settled);q.fullResolutionDuringInput=1;now+=200;
	Require(full.SetQuality(q)&&Publish(full,camera)&&full.Next(),"full switch while settled");
	auto switched=Packet(full);Require(switched.width==1920&&switched.height==1080&&switched.samples==32,"idle full switch perturbs samples");
	Ack(full,switched);now+=200;Fields moved=camera;d::WF(moved.begin()->second.data(),1.05f);
	Require(Publish(full,moved)&&full.Next(),"full-resolution navigation update");
	auto navigated=Packet(full);Require(navigated.width==1920&&navigated.height==1080&&navigated.samples==4,"navigation did not preserve full resolution");
	// Saturated wide-gamut colors can have negative converted RGB channels.
	double red=1.3,green=.2,blue=-.03;
	Require(cinecycles::LightColor(red,green,blue)&&red==1.3&&green==.2&&blue==0,"gamut clamp destroyed HDR or retained negative radiance");
	red=std::numeric_limits<double>::quiet_NaN();Require(!cinecycles::LightColor(red,green,blue),"nonfinite color accepted");
	red=1.;green=std::numeric_limits<double>::infinity();Require(!cinecycles::LightColor(red,green,blue),"infinite color accepted");
	LightDescContract();
	ExtendedPbrCameraContract();
	MaterialNodesContract();
	CurvesContract();
	VolumesContract();
	SubdivisionContract();
	MaterialContract();
	ContextNormalContract();
	ConverterChannelContract();
	NodeLayerContract();
	ObjectContract();
	BindingContract();
	std::cout<<checks<<" incremental model/mailbox checks passed\n";
}
