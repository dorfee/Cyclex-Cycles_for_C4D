// SPDX-License-Identifier: GPL-3.0-or-later
// Prepared source cases; no test execution without the user's command.
static d::Bytes CurveFixture()
{
 namespace c=d::curves;d::Bytes b(c::kHeader+4+32);
 d::W32(b.data(),c::kVersion);d::W32(b.data()+4,1);d::W32(b.data()+8,2);d::W32(b.data()+12,2);
 d::WF(b.data()+c::kHeader+4+12,.001f);d::WF(b.data()+c::kHeader+4+16,1);
 d::WF(b.data()+c::kHeader+4+16+12,.0005f);return b;
}
static void CurvesContract()
{
 namespace c=d::curves;
 auto data=CurveFixture();Require(c::Valid(data.data(),unsigned(data.size())),"linear curve rejected");
 auto bad=data;d::W32(bad.data()+c::kHeader,1);Require(!c::Valid(bad.data(),unsigned(bad.size())),"first-key gap accepted");
 bad=data;d::W32(bad.data()+8,3);Require(!c::Valid(bad.data(),unsigned(bad.size())),"key count-only mismatch accepted");
 bad=data;d::WF(bad.data()+c::kHeader+4+12,-1);Require(!c::Valid(bad.data(),unsigned(bad.size())),"negative radius accepted");
 bad=data;d::WF(bad.data()+c::kHeader+4,std::numeric_limits<float>::quiet_NaN());Require(!c::Valid(bad.data(),unsigned(bad.size())),"nonfinite curve accepted");
 bad=data;d::W32(bad.data()+20,1);Require(!c::Valid(bad.data(),unsigned(bad.size())),"reserved curve bits accepted");
 bad=data;d::W32(bad.data()+16,8);Require(!c::Valid(bad.data(),unsigned(bad.size())),"unknown curve attribute bit accepted");
 bad=data;d::W32(bad.data()+16,c::kAttrUv);Require(!c::Valid(bad.data(),unsigned(bad.size())),"UV flag without UV block accepted");
 {auto uv=data;uv.resize(uv.size()+8);d::W32(uv.data()+16,c::kAttrUv);d::WF(uv.data()+data.size(),.25f);d::WF(uv.data()+data.size()+4,.75f);Require(c::Valid(uv.data(),unsigned(uv.size())),"curve with root UV rejected");
  auto both=uv;both.resize(both.size()+32);d::W32(both.data()+16,c::kAttrUv|c::kAttrColor);for(unsigned i=0;i<8;++i)d::WF(both.data()+uv.size()+i*4,i%4==3?1.f:.5f);Require(c::Valid(both.data(),unsigned(both.size())),"curve with UV and per-key colour rejected");
  d::WF(both.data()+uv.size(),-1.f);Require(!c::Valid(both.data(),unsigned(both.size())),"negative strand colour accepted");
  d::WF(both.data()+uv.size(),.5f);d::WF(both.data()+uv.size()+12,2.f);Require(!c::Valid(both.data(),unsigned(both.size())),"strand opacity above 1 accepted");}
 Require(!c::Valid(data.data(),unsigned(data.size()-1)),"truncated curve accepted");
 const char yes[]="worker=x CurveDesc=2",no[]="worker=CurveDesc=2 CurveDesc=20";
 Require(c::HasCapability(yes,sizeof(yes)-1)&&!c::HasCapability(no,sizeof(no)-1),"curve capability token boundary failed");
 d::Model model;for(const auto& [key,value]:Fixture())model.fields[key]=std::make_shared<const d::Bytes>(value);
 auto set=[&](unsigned field,d::Bytes bytes){model.fields[{9,d::Curves,field}]=std::make_shared<const d::Bytes>(std::move(bytes));};
 set(0,Word(1));set(c::Geometry,data);d::Bytes material(8);d::W64(material.data(),1);set(c::Material,material);
 set(c::Transform,Fixture().at({1,d::Camera,1}));d::Bytes props(16);d::W32(props.data(),1);d::W32(props.data()+4,63);set(c::Properties,props);
 std::string error;Require(model.Validate(error),"complete curves model rejected");
 const auto saved=model.fields.at({9,d::Curves,c::Geometry});bad=data;d::W32(bad.data()+8,3);set(c::Geometry,bad);
 Require(!model.Validate(error),"retained invalid curve geometry accepted");model.fields[{9,d::Curves,c::Geometry}]=saved;
 d::W64(material.data(),99);set(c::Material,material);Require(!model.Validate(error),"missing curve material accepted");
 d::W64(material.data(),1);set(c::Material,material);model.epoch=1;model.revision=1;model.render=1;
 d::Transaction off;off.epoch=1;off.base=1;off.scene=2;off.render=2;
 off.operations.push_back({{9,d::Curves,0},std::make_shared<const d::Bytes>(Word(0))});
 d::Model retired;Require(model.Apply(off,retired,error),"curve tombstone rejected");
 Require(!retired.Get(d::Curves,9,c::Geometry)&&retired.Get(d::Curves,9,0),"retired curve payload retained");
 d::Transaction on;on.epoch=1;on.base=2;on.scene=3;on.render=3;
 on.operations.push_back({{9,d::Curves,0},std::make_shared<const d::Bytes>(Word(1))});
 d::Model incomplete;Require(!retired.Apply(on,incomplete,error),"curve resurrected without complete geometry");
 d::Bytes packet(d::kHeader+d::kOperation+data.size());d::W32(packet.data()+24,d::kMagic);d::W32(packet.data()+56,1);
 d::W32(packet.data()+d::kHeader,d::Curves|(c::Geometry<<16));d::W32(packet.data()+d::kHeader+4,unsigned(data.size()));
 std::memcpy(packet.data()+d::kHeader+d::kOperation,data.data(),data.size());
 Require(d::RequiresCurves(packet.data(),unsigned(packet.size())),"curve revision bypasses capability gate");
 packet.pop_back();Require(!d::RequiresCurves(packet.data(),unsigned(packet.size())),"truncated curve scanner read");
}
