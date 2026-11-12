// SPDX-License-Identifier: GPL-3.0-or-later
// Prepared source cases (V2 VolumeDesc=1); no test execution without the user's command.
// Structure only: the NanoVDB body is opaque to shared code (magic word checked), the worker parses it.
static d::Bytes VolumeFixture(unsigned grids=1)
{
 namespace v=d::volumes;const unsigned nano=v::kMinGridBytes;
 d::Bytes b(v::kHeader+grids*(v::kRecord+nano));
 d::W32(b.data(),v::kVersion);d::W32(b.data()+4,grids);
 for(unsigned g=0;g<grids;++g) {
  auto* r=b.data()+v::kHeader+g*(v::kRecord+nano);
  d::W32(r,nano);d::W32(r+4,g?3:1);
  for(unsigned i=0;i<3;++i)d::WF(r+16+(i*4+i)*4,1); // identity
  for(unsigned i=0;i<3;++i){d::WF(r+64+i*4,-50);d::WF(r+76+i*4,50);}
  const char* name=g?"velocity":"density";std::memcpy(r+88,name,std::strlen(name));
  std::memcpy(r+v::kRecord,"NanoVDB1",8);
 }
 return b;
}
static void VolumesContract()
{
 namespace v=d::volumes;
 auto data=VolumeFixture();Require(v::Valid(data.data(),unsigned(data.size())),"single density grid rejected");
 auto two=VolumeFixture(2);Require(v::Valid(two.data(),unsigned(two.size())),"density + vector grid rejected");
 auto bad=data;d::W32(bad.data()+4,0);Require(!v::Valid(bad.data(),unsigned(bad.size())),"empty volume accepted");
 bad=data;d::W32(bad.data()+8,1);Require(!v::Valid(bad.data(),unsigned(bad.size())),"reserved volume header accepted");
 bad=data;d::W32(bad.data()+v::kHeader+4,2);Require(!v::Valid(bad.data(),unsigned(bad.size())),"two-channel grid accepted");
 bad=data;d::W32(bad.data()+v::kHeader,v::kMinGridBytes+4);Require(!v::Valid(bad.data(),unsigned(bad.size())),"grid size past the payload accepted");
 bad=data;bad[v::kHeader+v::kRecord]='X';Require(!v::Valid(bad.data(),unsigned(bad.size())),"grid without NanoVDB magic accepted");
 bad=data;d::WF(bad.data()+v::kHeader+16,std::numeric_limits<float>::quiet_NaN());Require(!v::Valid(bad.data(),unsigned(bad.size())),"nonfinite grid transform accepted");
 bad=data;d::WF(bad.data()+v::kHeader+64,60);Require(!v::Valid(bad.data(),unsigned(bad.size())),"inverted grid bounds accepted");
 bad=data;std::memset(bad.data()+v::kHeader+88,0,v::kNameBytes);Require(!v::Valid(bad.data(),unsigned(bad.size())),"unnamed grid accepted");
 bad=data;bad[v::kHeader+88+v::kNameBytes-1]='x';Require(!v::Valid(bad.data(),unsigned(bad.size())),"unterminated grid name accepted");
 bad=two;std::memcpy(bad.data()+v::kHeader+v::kRecord+v::kMinGridBytes+88,"density\0\0",9);Require(!v::Valid(bad.data(),unsigned(bad.size())),"duplicate grid name accepted");
 Require(!v::Valid(data.data(),unsigned(data.size()-4)),"truncated volume accepted");
 const char yes[]="worker=x CurveDesc=2 VolumeDesc=1",no[]="worker=x VolumeDesc=10";
 Require(v::HasCapability(yes,sizeof(yes)-1)&&!v::HasCapability(no,sizeof(no)-1),"volume capability token boundary failed");
 d::Model model;for(const auto& [key,value]:Fixture())model.fields[key]=std::make_shared<const d::Bytes>(value);
 auto set=[&](unsigned field,d::Bytes bytes){model.fields[{11,d::Volumes,field}]=std::make_shared<const d::Bytes>(std::move(bytes));};
 set(0,Word(1));set(v::Geometry,data);d::Bytes material(8);d::W64(material.data(),1);set(v::Material,material);
 set(v::Transform,Fixture().at({1,d::Camera,1}));d::Bytes props(16);d::W32(props.data(),1);d::W32(props.data()+4,63);set(v::Properties,props);
 std::string error;Require(!model.Validate(error),"volume without settings accepted");
 d::Bytes settings(16);d::WF(settings.data()+4,.001f);d::W32(settings.data()+8,1);set(v::Settings,settings);
 Require(model.Validate(error),"complete volume model rejected");
 {auto s=settings;d::WF(s.data()+4,2.f);Require(!v::ValidSettings(s.data(),16),"volume clipping above 1 accepted");
  s=settings;d::WF(s.data(),-1.f);Require(!v::ValidSettings(s.data(),16),"negative volume step accepted");
  s=settings;d::W32(s.data()+12,1);Require(!v::ValidSettings(s.data(),16),"reserved volume settings word accepted");}
 d::W64(material.data(),99);set(v::Material,material);Require(!model.Validate(error),"missing volume material accepted");
 d::W64(material.data(),1);set(v::Material,material);model.epoch=1;model.revision=1;model.render=1;
 d::Transaction off;off.epoch=1;off.base=1;off.scene=2;off.render=2;
 off.operations.push_back({{11,d::Volumes,0},std::make_shared<const d::Bytes>(Word(0))});
 d::Model retired;Require(model.Apply(off,retired,error),"volume tombstone rejected");
 Require(!retired.Get(d::Volumes,11,v::Geometry)&&retired.Get(d::Volumes,11,0),"retired volume payload retained");
 d::Bytes packet(d::kHeader+d::kOperation+data.size());d::W32(packet.data()+24,d::kMagic);d::W32(packet.data()+56,1);
 d::W32(packet.data()+d::kHeader,d::Volumes|(v::Geometry<<16));d::W32(packet.data()+d::kHeader+4,unsigned(data.size()));
 std::memcpy(packet.data()+d::kHeader+d::kOperation,data.data(),data.size());
 Require(d::RequiresVolumes(packet.data(),unsigned(packet.size())),"volume revision bypasses capability gate");
 Require(!d::RequiresCurves(packet.data(),unsigned(packet.size())),"volume revision misread as curves");
}
