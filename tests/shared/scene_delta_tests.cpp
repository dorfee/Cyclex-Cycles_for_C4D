// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/delta_mailbox.h"
#include "shared/scene_delta_model.h"
#include "core/light_radiance.h"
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
	std::cout<<checks<<" incremental model/mailbox checks passed\n";
}
