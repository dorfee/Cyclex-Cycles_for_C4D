// SPDX-License-Identifier: GPL-3.0-or-later
// Contract cases prepared with MaterialNodes=1; execution requires authorization.
static d::Bytes NodeGraph(unsigned surfaceType, unsigned sourceType=0, unsigned sourceOutput=0, unsigned targetSocket=1)
{
 namespace m=d::material;
 const unsigned nodes=sourceType?2:1,links=sourceType?1:0;
 d::Bytes graph(m::kHeader+nodes*m::kNode+links*m::kLink);
 d::W32(graph.data(),m::kVersion);d::W32(graph.data()+4,nodes);d::W32(graph.data()+8,links);d::W32(graph.data()+12,1);
 d::W32(graph.data()+m::kHeader,1);d::W32(graph.data()+m::kHeader+4,surfaceType);
 if(sourceType) {
  d::W32(graph.data()+m::kHeader+m::kNode,2);d::W32(graph.data()+m::kHeader+m::kNode+4,sourceType);
  auto *link=graph.data()+m::kHeader+nodes*m::kNode;
  d::W32(link,2);d::W32(link+4,sourceOutput);d::W32(link+8,1);d::W32(link+12,targetSocket);
 }
 d::W64(graph.data()+16,m::StructureHash(graph.data(),unsigned(graph.size())));return graph;
}
static d::Bytes NodePacket(const d::Bytes& graph)
{
 d::Bytes packet(d::kHeader+d::kOperation+graph.size());
 d::W32(packet.data()+24,d::kMagic);d::W32(packet.data()+56,1);
 d::W32(packet.data()+d::kHeader,d::Material|(d::material::kGraphField<<16));
 d::W32(packet.data()+d::kHeader+4,unsigned(graph.size()));d::W64(packet.data()+d::kHeader+8,1);
 std::memcpy(packet.data()+d::kHeader+d::kOperation,graph.data(),graph.size());
 return packet;
}
static void MaterialNodesContract()
{
 namespace m=d::material;
 const char yes[]="worker=x MaterialNodes=1 protocol=1",no[]="worker=MaterialNodes=1 MaterialNodes=10";
 Require(m::HasNodesCapability(yes,sizeof(yes)-1),"MaterialNodes token missing");
 Require(!m::HasNodesCapability(no,sizeof(no)-1),"MaterialNodes substring accepted");
 Require(m::ParameterCount(m::Principled)==17 && m::ParameterCount(m::PrincipledExtended)==31,"PBR schema changed");
 for(unsigned s=1;s<=17;++s) {
  Require(m::ParameterType(m::Principled,s)==m::ParameterType(m::PrincipledExtended,s),"old PBR type changed");
  Require(std::strcmp(m::ParameterName(m::Principled,s),m::ParameterName(m::PrincipledExtended,s))==0,"old PBR name changed");
 }
 Require(m::IsSocketField(m::Field(255,31)) && !m::IsSocketField(m::Field(255,32)),"extended socket crosses field stride");
 for(unsigned type=m::PrincipledExtended;type<=m::Toon;++type) {
  auto graph=NodeGraph(type);Require(m::ValidGraph(graph.data(),unsigned(graph.size())),"new closure rejected");
  auto packet=NodePacket(graph);Require(m::RequiresNodesExtension(packet.data(),unsigned(packet.size())),"new graph bypasses capability gate");
  d::W32(graph.data(),5);d::W64(graph.data()+16,m::StructureHash(graph.data(),unsigned(graph.size())));
  Require(!m::ValidGraph(graph.data(),unsigned(graph.size())),"new closure accepted in v5");
 }
 for(unsigned type:{m::NoiseTexture,m::VoronoiTexture,m::ColorRamp}) for(unsigned output=0;output<2;++output) {
  auto graph=NodeGraph(m::Principled,type,output);
  Require(m::ValidGraph(graph.data(),unsigned(graph.size())),"procedural Color/Fac or Ramp Alpha link rejected");
  auto bad=NodeGraph(m::Principled,type,2);Require(!m::ValidGraph(bad.data(),unsigned(bad.size())),"unknown procedural output accepted");
 }
 auto bad=NodeGraph(m::PrincipledExtended,m::Color,0,31);
 Require(!m::ValidGraph(bad.data(),unsigned(bad.size())),"color silently connected as coat normal");
 auto legacy=NodePacket(NodeGraph(m::Principled));Require(!m::RequiresNodesExtension(legacy.data(),unsigned(legacy.size())),"old graph requires new worker");
 auto packet=NodePacket(NodeGraph(m::Glass));packet.pop_back();
 Require(!m::RequiresNodesExtension(packet.data(),unsigned(packet.size())),"capability scanner read truncated operation");
 const d::U64 generation=123;
 d::Bytes table(m::kValueHeader+m::kRampBytes);d::W64(table.data(),generation);d::W32(table.data()+8,m::FloatTable);
 for(unsigned i=0;i<m::kRampSamples;++i)for(unsigned c=0;c<4;++c)d::WF(table.data()+m::kValueHeader+i*16+c*4,c==3?.5f:float(i)/255);
 Require(m::ValidParameter(m::ColorRamp,2,table.data(),unsigned(table.size()),generation),"Float32 RGBA ramp rejected");
 Require(!m::ValidParameter(m::ColorRamp,2,table.data(),unsigned(table.size())-1,generation),"truncated Ramp table accepted");
 Require(!m::ValidParameter(m::ColorRamp,2,table.data(),unsigned(table.size()),generation+1),"stale Ramp generation accepted");
 d::WF(table.data()+m::kValueHeader+12,2);Require(!m::ValidParameter(m::ColorRamp,2,table.data(),unsigned(table.size()),generation),"Ramp alpha above one accepted");
 d::WF(table.data()+m::kValueHeader+12,.5f);d::WF(table.data()+m::kValueHeader,std::numeric_limits<float>::quiet_NaN());
 Require(!m::ValidParameter(m::ColorRamp,2,table.data(),unsigned(table.size()),generation),"NaN Ramp accepted");
 // Particle negotiation is independent of higher material type IDs.
 packet=NodePacket(NodeGraph(m::Glass));d::W64(packet.data(),1);d::W32(packet.data()+8,64);d::W32(packet.data()+12,64);d::W32(packet.data()+16,1);
 d::W64(packet.data()+32,1);d::W64(packet.data()+48,1);d::W32(packet.data()+28,d::kFull);
 d::Transaction decoded;std::string error;
 Require(d::Decode(packet.data(),unsigned(packet.size()),decoded,error),"new closure incorrectly requires particle capability");
}
