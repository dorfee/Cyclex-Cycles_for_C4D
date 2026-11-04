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
// Node i has ID i+1; surface is node 1. Links: {from, output, to, socket}, canonical order.
static d::Bytes Graph(std::initializer_list<unsigned> types, std::initializer_list<std::array<unsigned,4>> links)
{
 namespace m=d::material;
 const unsigned nodes=unsigned(types.size()),count=unsigned(links.size());
 d::Bytes graph(m::kHeader+nodes*m::kNode+count*m::kLink);
 d::W32(graph.data(),m::kVersion);d::W32(graph.data()+4,nodes);d::W32(graph.data()+8,count);d::W32(graph.data()+12,1);
 unsigned i=0;for(unsigned type:types){d::W32(graph.data()+m::kHeader+i*m::kNode,i+1);d::W32(graph.data()+m::kHeader+i*m::kNode+4,type);++i;}
 i=0;for(const auto& l:links){auto *p=graph.data()+m::kHeader+nodes*m::kNode+i*m::kLink;d::W32(p,l[0]);d::W32(p+4,l[1]);d::W32(p+8,l[2]);d::W32(p+12,l[3]);++i;}
 d::W64(graph.data()+16,m::StructureHash(graph.data(),unsigned(graph.size())));return graph;
}
static void MaterialNodesLevel2Contract()
{
 namespace m=d::material;
 const char two[]="worker=x MaterialNodes=2 CurveDesc=1",one[]="MaterialNodes=1";
 Require(m::NodesCapability(two,sizeof(two)-1)==2 && m::HasNodesCapability(two,sizeof(two)-1),"MaterialNodes=2 not reported");
 Require(m::NodesCapability(one,sizeof(one)-1)==1,"MaterialNodes=1 level changed");
 for(unsigned output=0;output<2;++output) {
  auto graph=NodeGraph(m::Principled,m::GradientTexture,output);
  Require(m::ValidGraph(graph.data(),unsigned(graph.size())),"Gradient Color/Fac link rejected");
 }
 auto badOut=NodeGraph(m::Principled,m::GradientTexture,2);Require(!m::ValidGraph(badOut.data(),unsigned(badOut.size())),"unknown Gradient output accepted");
 Require(m::RequiredNodesLevel(NodePacket(NodeGraph(m::Principled,m::GradientTexture,1)).data(),unsigned(NodePacket(NodeGraph(m::Principled,m::GradientTexture,1)).size()))==2,"Gradient does not require level 2");
 auto glass=NodePacket(NodeGraph(m::Glass));Require(m::RequiredNodesLevel(glass.data(),unsigned(glass.size()))==1,"level-1 closure requires level 2");
 auto legacy=NodePacket(NodeGraph(m::Principled));Require(m::RequiredNodesLevel(legacy.data(),unsigned(legacy.size()))==0,"old graph requires node level");
 // Displacement is the second root; it feeds only the shader output.
 auto alone=Graph({m::Principled,m::Displacement},{});
 Require(m::ValidGraph(alone.data(),unsigned(alone.size())) && m::DisplacementRoot(alone.data())==2,"Displacement root rejected");
 auto driven=Graph({m::Principled,m::Displacement,m::NoiseTexture},{{3,0,2,1}});
 Require(m::ValidGraph(driven.data(),unsigned(driven.size())),"Noise Fac -> Displacement Height rejected");
 auto disp=NodePacket(driven);Require(m::RequiredNodesLevel(disp.data(),unsigned(disp.size()))==2,"Displacement does not require level 2");
 auto two_roots=Graph({m::Principled,m::Displacement,m::Displacement},{});
 Require(!m::ValidGraph(two_roots.data(),unsigned(two_roots.size())),"two Displacement roots accepted");
 auto consumed=Graph({m::Principled,m::Displacement},{{2,0,1,10}});
 Require(!m::ValidGraph(consumed.data(),unsigned(consumed.size())),"Displacement output linked into a node");
 auto orphan=Graph({m::Principled,m::Displacement,m::NoiseTexture},{});
 Require(!m::ValidGraph(orphan.data(),unsigned(orphan.size())),"unreachable node accepted beside Displacement");
 // Gradient type word: 7 Blender types.
 const d::U64 generation=9;unsigned char word[20]{};d::W64(word,generation);d::W32(word+8,m::Word);
 d::W32(word+16,6);Require(m::ValidParameter(m::GradientTexture,2,word,20,generation),"Radial gradient type rejected");
 d::W32(word+16,7);Require(!m::ValidParameter(m::GradientTexture,2,word,20,generation),"unknown gradient type accepted");
 unsigned char height[20]{};d::W64(height,generation);d::W32(height+8,m::Scalar);d::WF(height+16,-.25f);
 Require(m::ValidParameter(m::Displacement,3,height,20,generation),"negative displacement scale rejected");
}
static void MaterialNodesContract()
{
 MaterialNodesLevel2Contract();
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
