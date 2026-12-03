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
 const char two[]="worker=x MaterialNodes=2 CurveDesc=2",one[]="MaterialNodes=1";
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
 // MaterialNodes=12: DisplacementOutput is the second root; it feeds only the shader output.
 // Displacement / Vector Displacement are ordinary Vector3 nodes linked into it.
 auto alone=Graph({m::Principled,m::DisplacementOutput},{});
 Require(m::ValidGraph(alone.data(),unsigned(alone.size())) && m::DisplacementRoot(alone.data())==2,"Displacement root rejected");
 auto driven=Graph({m::Principled,m::DisplacementOutput,m::Displacement,m::GradientTexture},{{3,0,2,1},{4,1,3,1}});
 Require(m::ValidGraph(driven.data(),unsigned(driven.size())) && m::DisplacementRoot(driven.data())==2,"Gradient Fac -> Displacement -> output rejected");
 auto disp=NodePacket(driven);Require(m::RequiredNodesLevel(disp.data(),unsigned(disp.size()))==12,"Displacement does not require level 12");
 auto vector=Graph({m::Principled,m::DisplacementOutput,m::VectorDisplacement,m::GradientTexture},{{3,0,2,1},{4,0,3,1}});
 Require(m::ValidGraph(vector.data(),unsigned(vector.size())),"Gradient Color -> Vector Displacement rejected");
 auto vectorMath=Graph({m::Principled,m::DisplacementOutput,m::VectorDisplacement,m::VectorMath},{{3,0,2,1},{4,0,3,1}});
 Require(m::ValidGraph(vectorMath.data(),unsigned(vectorMath.size())),"Vector Math -> Vector Displacement rejected");
 auto scalarRoot=Graph({m::Principled,m::DisplacementOutput,m::GradientTexture},{{3,1,2,1}});
 Require(!m::ValidGraph(scalarRoot.data(),unsigned(scalarRoot.size())),"scalar wired straight into the displacement root accepted");
 auto two_roots=Graph({m::Principled,m::DisplacementOutput,m::DisplacementOutput},{});
 Require(!m::ValidGraph(two_roots.data(),unsigned(two_roots.size())),"two Displacement roots accepted");
 auto consumed=Graph({m::Principled,m::DisplacementOutput},{{2,0,1,10}});
 Require(!m::ValidGraph(consumed.data(),unsigned(consumed.size())),"Displacement root linked into a node");
 auto orphan=Graph({m::Principled,m::DisplacementOutput,m::NoiseTexture},{});
 Require(!m::ValidGraph(orphan.data(),unsigned(orphan.size())),"unreachable node accepted beside Displacement");
 // Gradient type word: 7 Blender types.
 const d::U64 generation=9;unsigned char word[20]{};d::W64(word,generation);d::W32(word+8,m::Word);
 d::W32(word+16,6);Require(m::ValidParameter(m::GradientTexture,2,word,20,generation),"Radial gradient type rejected");
 d::W32(word+16,7);Require(!m::ValidParameter(m::GradientTexture,2,word,20,generation),"unknown gradient type accepted");
 unsigned char height[20]{};d::W64(height,generation);d::W32(height+8,m::Scalar);d::WF(height+16,-.25f);
 Require(m::ValidParameter(m::Displacement,3,height,20,generation),"negative displacement scale rejected");
 // G3 method word on the root: 0 Bump, 1 True, 2 Both. Space words: Object/World; Tangent/Object/World.
 d::W32(word+16,2);Require(m::ValidParameter(m::DisplacementOutput,2,word,20,generation),"Both displacement method rejected");
 d::W32(word+16,3);Require(!m::ValidParameter(m::DisplacementOutput,2,word,20,generation),"unknown displacement method accepted");
 Require(m::InputType(m::DisplacementOutput,2)==m::Invalid,"displacement method became a linkable input");
 d::W32(word+16,1);Require(m::ValidParameter(m::Displacement,5,word,20,generation),"World displacement space rejected");
 d::W32(word+16,2);Require(!m::ValidParameter(m::Displacement,5,word,20,generation),"Tangent space accepted on Displacement");
 Require(m::ValidParameter(m::VectorDisplacement,4,word,20,generation),"World vector displacement space rejected");
 Require(m::InputType(m::Displacement,4)==m::Vector3 && m::InputType(m::Displacement,5)==m::Invalid,"Displacement Normal/Space sockets changed");
 Require(m::NodesLevel(m::VectorDisplacement)==12 && m::NodesLevel(m::DisplacementOutput)==12,"displacement nodes not level 12");
 // M10 Math: native NodeMathType words 0..40, clamp word, scalar Value output, level 4.
 d::W32(word+16,40);Require(m::ValidParameter(m::ScalarMath,4,word,20,generation),"floored modulo math type rejected");
 d::W32(word+16,41);Require(!m::ValidParameter(m::ScalarMath,4,word,20,generation),"unknown math type accepted");
 d::W32(word+16,2);Require(!m::ValidParameter(m::ScalarMath,5,word,20,generation),"clamp word above 1 accepted");
 Require(m::OutputType(m::ScalarMath,0)==m::Scalar && m::OutputType(m::ScalarMath,1)==m::Invalid,"Math output type changed");
 Require(m::NodesLevel(m::ScalarMath)==4 && m::InputType(m::ScalarMath,1)==m::Scalar && m::InputType(m::ScalarMath,4)==m::Invalid,"Math sockets/level changed");
 d::W32(word+16,29);Require(m::ValidParameter(m::VectorMath,5,word,20,generation),"vector math round rejected");
 d::W32(word+16,30);Require(!m::ValidParameter(m::VectorMath,5,word,20,generation),"unknown vector math type accepted");
 Require(m::OutputType(m::VectorMath,0)==m::Vector3 && m::OutputType(m::VectorMath,1)==m::Scalar && m::InputType(m::VectorMath,1)==m::Vector3 && m::InputType(m::VectorMath,4)==m::Scalar && m::InputType(m::VectorMath,5)==m::Invalid && m::NodesLevel(m::VectorMath)==4,"Vector Math sockets/outputs/level changed");
 // M10 utilities: native output order/names, outputs-only nodes, level 5.
 Require(m::NodesLevel(m::Fresnel)==5 && m::NodesLevel(m::ObjectInfo)==5 && m::ParameterCount(m::LightPath)==0,"utility level/params changed");
 Require(m::OutputType(m::LightPath,14)==m::Scalar && m::OutputType(m::LightPath,15)==m::Invalid && std::string(m::OutputName(m::LightPath,14))=="Portal Depth","Light Path outputs changed");
 Require(m::OutputType(m::GeometryInfo,5)==m::Vector3 && m::OutputType(m::GeometryInfo,6)==m::Scalar && m::OutputType(m::GeometryInfo,7)==m::Invalid,"Geometry outputs changed");
 Require(m::OutputType(m::ObjectInfo,1)==m::Color3 && std::string(m::OutputName(m::ObjectInfo,5))=="Random" && std::string(m::OutputName(m::LayerWeight,1))=="Facing","Object Info/Layer Weight outputs changed");
 unsigned char ior[20]{};d::W64(ior,generation);d::W32(ior+8,m::Scalar);d::WF(ior+16,1.45f);
 Require(m::ValidParameter(m::Fresnel,1,ior,20,generation) && m::InputType(m::Fresnel,2)==m::Vector3,"Fresnel IOR/Normal rejected");
 // V1 volume: VolumeOutput is the third root, consumes one closure, feeds only the shader.
 auto volumeOnly=Graph({m::Transparent,m::VolumeOutput,m::PrincipledVolume},{{3,0,2,1}});
 Require(m::ValidGraph(volumeOnly.data(),unsigned(volumeOnly.size())) && m::VolumeRoot(volumeOnly.data())==2,"volume root rejected");
 auto volumeEmpty=Graph({m::Transparent,m::VolumeOutput},{});
 Require(!m::ValidGraph(volumeEmpty.data(),unsigned(volumeEmpty.size())),"empty VolumeOutput accepted");
 auto twoVolumes=Graph({m::Transparent,m::VolumeOutput,m::VolumeOutput,m::VolumeScatter},{{4,0,2,1},{4,0,3,1}});
 Require(!m::ValidGraph(twoVolumes.data(),unsigned(twoVolumes.size())),"two volume roots accepted");
 Require(m::NodesLevel(m::PrincipledVolume)==6 && m::NewColorParameter(m::PrincipledVolume,4) && !m::NewColorParameter(m::PrincipledVolume,2),"volume level/colors changed");
 unsigned char aniso[20]{};d::W64(aniso,generation);d::W32(aniso+8,m::Scalar);d::WF(aniso+16,-.5f);
 Require(m::ValidParameter(m::VolumeScatter,3,aniso,20,generation),"negative volume anisotropy rejected");
 Require(m::NodesLevel(m::PrincipledHair)==8 && m::NodesLevel(m::HairInfo)==8 && m::NodesLevel(m::HairBsdf)==8 && m::ParameterCount(m::HairInfo)==0 && m::OutputType(m::HairInfo,4)==m::Vector3 && m::OutputType(m::StrandColor,0)==m::Color3 && m::ParameterCount(m::HairBsdf)==6 && m::InputType(m::HairBsdf,6)==m::Vector3 && m::OutputType(m::StrandColor,1)==m::Scalar && m::IsNewNode(m::PrincipledHair) && m::ParameterCount(m::PrincipledHair)==18 && m::OutputType(m::PrincipledHair,0)==m::Closure,"Principled Hair level/count changed");
 Require(m::NewColorParameter(m::PrincipledHair,1) && m::NewColorParameter(m::PrincipledHair,4) && !m::NewColorParameter(m::PrincipledHair,5) && m::ParameterType(m::PrincipledHair,5)==m::Vector3 && m::ParameterType(m::PrincipledHair,17)==m::Word,"Principled Hair socket types changed");
 Require(std::string(m::ParameterName(m::PrincipledHair,1))=="Color" && std::string(m::ParameterName(m::PrincipledHair,14))=="R lobe" && std::string(m::ParameterName(m::PrincipledHair,18))=="model","Principled Hair socket names changed");
 unsigned char hairOffset[20]{};d::W64(hairOffset,generation);d::W32(hairOffset+8,m::Scalar);d::WF(hairOffset+16,-.5f);
 Require(m::ValidParameter(m::PrincipledHair,11,hairOffset,20,generation),"Principled Hair offset in range rejected");
 d::WF(hairOffset+16,2.f);Require(!m::ValidParameter(m::PrincipledHair,11,hairOffset,20,generation),"Principled Hair offset beyond +-90 degrees accepted");
 Require(m::NodesLevel(m::VolumeAttribute)==9 && m::IsNewNode(m::VolumeAttribute) && m::ParameterCount(m::VolumeAttribute)==1 && m::ParameterType(m::VolumeAttribute,1)==m::Word && m::OutputType(m::VolumeAttribute,0)==m::Color3 && m::OutputType(m::VolumeAttribute,1)==m::Vector3 && m::OutputType(m::VolumeAttribute,2)==m::Scalar && m::OutputType(m::VolumeAttribute,3)==m::Invalid && std::string(m::OutputName(m::VolumeAttribute,2))=="Fac","Volume Attribute level/outputs changed");
 unsigned char grid[20]{};d::W64(grid,generation);d::W32(grid+8,m::Word);d::W32(grid+16,5);
 Require(m::ValidParameter(m::VolumeAttribute,1,grid,20,generation),"Volume Attribute velocity grid rejected");
 d::W32(grid+16,6);Require(!m::ValidParameter(m::VolumeAttribute,1,grid,20,generation),"Volume Attribute grid word 6 accepted");
}
// MaterialNodes=11: Checker, Wave, Magic, Brick, White Noise, Gabor; full Noise/Voronoi.
static void MaterialNodesLevel11Contract()
{
 namespace m=d::material;
 for(unsigned type:{m::NoiseTexture,m::VoronoiTexture,m::CheckerTexture,m::WaveTexture,m::MagicTexture,m::BrickTexture,m::WhiteNoiseTexture,m::GaborTexture}) {
  Require(m::NodesLevel(type)==11 && m::IsNewNode(type) && m::IsProceduralTexture(type),"procedural texture level changed");
  Require(m::InputType(type,1)==m::Vector3 && std::string(m::InputName(type,1))=="Vector","procedural Vector input changed");
  auto graph=NodeGraph(m::Principled,type,0);Require(m::ValidGraph(graph.data(),unsigned(graph.size())),"procedural first output rejected");
  auto packet=NodePacket(graph);Require(m::RequiredNodesLevel(packet.data(),unsigned(packet.size()))==11,"procedural texture does not require level 11");
 }
 Require(m::ParameterCount(m::NoiseTexture)==12 && m::ParameterCount(m::VoronoiTexture)==13 && m::ParameterCount(m::CheckerTexture)==4 &&
  m::ParameterCount(m::WaveTexture)==11 && m::ParameterCount(m::MagicTexture)==4 && m::ParameterCount(m::BrickTexture)==14 &&
  m::ParameterCount(m::WhiteNoiseTexture)==3 && m::ParameterCount(m::GaborTexture)==7,"procedural parameter counts changed");
 Require(m::OutputType(m::VoronoiTexture,2)==m::Vector3 && std::string(m::OutputName(m::VoronoiTexture,4))=="Radius" && m::OutputType(m::VoronoiTexture,5)==m::Invalid,"Voronoi outputs changed");
 Require(m::OutputType(m::GaborTexture,2)==m::Scalar && m::OutputType(m::GaborTexture,3)==m::Invalid && m::OutputType(m::CheckerTexture,0)==m::Color3,"texture outputs changed");
 Require(m::InputType(m::BrickTexture,11)==m::Invalid && m::InputType(m::BrickTexture,13)==m::Invalid && m::InputType(m::BrickTexture,10)==m::Scalar,"Brick property sockets linkable");
 Require(m::InputType(m::NoiseTexture,8)==m::Invalid && m::InputType(m::NoiseTexture,10)==m::Scalar && std::string(m::InputName(m::NoiseTexture,10))=="W","Noise W/word sockets changed");
 Require(m::NewColorParameter(m::BrickTexture,4) && !m::NewColorParameter(m::BrickTexture,5),"Brick color sockets changed");
 const d::U64 generation=11;unsigned char word[20]{};d::W64(word,generation);d::W32(word+8,m::Word);
 d::W32(word+16,4);Require(m::ValidParameter(m::NoiseTexture,9,word,20,generation),"Hetero Terrain rejected");
 d::W32(word+16,5);Require(!m::ValidParameter(m::NoiseTexture,9,word,20,generation),"unknown noise type accepted");
 d::W32(word+16,4);Require(m::ValidParameter(m::VoronoiTexture,8,word,20,generation) && !m::ValidParameter(m::VoronoiTexture,9,word,20,generation),"Voronoi feature/metric range changed");
 d::W32(word+16,0);Require(!m::ValidParameter(m::BrickTexture,12,word,20,generation),"Brick frequency 0 accepted");
 d::W32(word+16,11);Require(!m::ValidParameter(m::MagicTexture,4,word,20,generation),"Magic depth 11 accepted");
 unsigned char scalar[20]{};d::W64(scalar,generation);d::W32(scalar+8,m::Scalar);
 d::WF(scalar+16,.2f);Require(!m::ValidParameter(m::BrickTexture,6,scalar,20,generation),"Brick mortar size above 0.125 accepted");
 d::WF(scalar+16,-3);Require(m::ValidParameter(m::NoiseTexture,10,scalar,20,generation),"negative Noise W rejected");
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
  auto bad=NodeGraph(m::Principled,type,type==m::VoronoiTexture?5:2);Require(!m::ValidGraph(bad.data(),unsigned(bad.size())),"unknown procedural output accepted");
 }
 MaterialNodesLevel11Contract();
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
