// SPDX-License-Identifier: GPL-3.0-or-later
// GraphCapture methods: Anti-Tiling is a macro of native Cycles shader nodes.
// The base coordinates are split into Voronoi cells. The two nearest feature points
// (F1, F2) each give one random offset, rotation and scale of the coordinates; the
// image is sampled once per feature point and both samples are blended near the cell
// border. Equal settings give equal cells, so the Anti-Tiling nodes of several channels
// (color, roughness, height) stay aligned. Identical settings share one cell graph.
maxon::Result<Spec> AntiVector(UInt32 op, Spec a, Spec b, const Vector& av = Vector(0), const Vector& bv = Vector(0))
{
 iferr_scope;
 const UInt32 id=AddNode(delta::material::VectorMath) iferr_return;
 VectorValue(id,1,av) iferr_return; VectorValue(id,2,bv) iferr_return; VectorValue(id,3,Vector(0)) iferr_return;
 Scalar(id,4,1) iferr_return; Word(id,5,op) iferr_return;
 if(a.id){LinkTo(a.id,a.type,id,1) iferr_return;}
 if(b.id){LinkTo(b.id,b.type,id,2) iferr_return;}
 return Spec{id,0};
}
maxon::Result<Spec> AntiMultiplyAdd(Spec a, Float multiplier, Float add)
{
 iferr_scope;
 const UInt32 id=AddNode(delta::material::ScalarMath) iferr_return;
 Scalar(id,1,0) iferr_return; Scalar(id,2,multiplier) iferr_return; Scalar(id,3,add) iferr_return;
 Word(id,4,36) iferr_return; Word(id,5,0) iferr_return; // NODE_MATH_MULTIPLY_ADD
 LinkTo(a.id,a.type,id,1) iferr_return; return Spec{id,0};
}
maxon::Result<UInt32> AntiCombine(Spec x, Spec y, Spec z, const Vector& value)
{
 iferr_scope;
 const UInt32 id=AddNode(delta::material::CombineXYZ) iferr_return;
 Scalar(id,1,value.x) iferr_return; Scalar(id,2,value.y) iferr_return; Scalar(id,3,value.z) iferr_return;
 if(x.id){LinkTo(x.id,x.type,id,1) iferr_return;}
 if(y.id){LinkTo(y.id,y.type,id,2) iferr_return;}
 if(z.id){LinkTo(z.id,z.type,id,3) iferr_return;}
 return id;
}
maxon::Result<UInt32> AntiVoronoi(Spec vector, Float cells, UInt32 feature)
{
 iferr_scope;
 const UInt32 id=AddNode(delta::material::VoronoiTexture) iferr_return;
 VectorValue(id,1,Vector(0)) iferr_return; Scalar(id,2,cells) iferr_return; Scalar(id,3,0) iferr_return;
 Scalar(id,4,.5) iferr_return; Scalar(id,5,2) iferr_return; Scalar(id,6,1) iferr_return;
 Word(id,7,2) iferr_return; Word(id,8,feature) iferr_return; Word(id,9,0) iferr_return; Word(id,10,0) iferr_return; // 3D, F1/F2, Euclidean
 Scalar(id,11,0) iferr_return; Scalar(id,12,1) iferr_return; Scalar(id,13,.5) iferr_return;
 LinkTo(vector.id,vector.type,id,1) iferr_return; return id;
}
// Coordinates for one feature point: position + offset + R(rotation) * S(scale) * (base - position).
maxon::Result<UInt32> AntiCoordinates(Spec base, UInt32 voronoi, const AntiTileFrame& s)
{
 iferr_scope;
 namespace m=delta::material;
 const Spec color{voronoi,1}, position{voronoi,2};
 const Spec local=AntiVector(1,base,position) iferr_return; // NODE_VECTOR_MATH_SUBTRACT
 const UInt32 random=AddNode(m::SeparateColor) iferr_return;
 VectorValue(random,1,Vector(0),m::Color3) iferr_return; Word(random,2,0) iferr_return; LinkTo(color.id,color.type,random,1) iferr_return;
 Spec location=position;
 if(s.offset>0)
 {
  // position + (r, g, 0)*Offset: one Vector Math Multiply Add, not one Math node per axis.
  const UInt32 offset=AntiCombine({random,0},{random,1},{},Vector(0)) iferr_return;
  const UInt32 moved=AddNode(m::VectorMath) iferr_return;
  VectorValue(moved,1,Vector(0)) iferr_return; VectorValue(moved,2,Vector(s.offset,s.offset,0)) iferr_return; VectorValue(moved,3,Vector(0)) iferr_return;
  Scalar(moved,4,1) iferr_return; Word(moved,5,26) iferr_return; // NODE_VECTOR_MATH_MULTIPLY_ADD
  LinkTo(offset,0,moved,1) iferr_return; LinkTo(position.id,position.type,moved,3) iferr_return;
  location={moved,0};
 }
 Spec rotation;
 if(s.rotation>0)
 {
  const Float radians=s.rotation*(3.141592653589793/180.0);
  const Spec angle=AntiMultiplyAdd({random,2},2*radians,-radians) iferr_return;
  const UInt32 euler=AntiCombine({},{},angle,Vector(0)) iferr_return;
  rotation={euler,0};
 }
 Spec scale;
 if(s.scale>0)
 {
  const UInt32 noise=AddNode(m::WhiteNoiseTexture) iferr_return;
  VectorValue(noise,1,Vector(0)) iferr_return; Scalar(noise,2,0) iferr_return; Word(noise,3,2) iferr_return; // 3D
  LinkTo(position.id,position.type,noise,1) iferr_return;
  const Spec factor=AntiMultiplyAdd({noise,0},2*s.scale,1-s.scale) iferr_return;
  const UInt32 uniform=AntiCombine(factor,factor,{},Vector(0,0,1)) iferr_return;
  scale={uniform,0};
 }
 const UInt32 mapping=AddNode(m::MappingTyped) iferr_return;
 VectorValue(mapping,1,Vector(0)) iferr_return; VectorValue(mapping,2,Vector(0)) iferr_return;
 VectorValue(mapping,3,Vector(1)) iferr_return; Word(mapping,4,0) iferr_return; // Point
 LinkTo(location.id,location.type,mapping,1) iferr_return;
 if(rotation.id){LinkTo(rotation.id,0,mapping,2) iferr_return;}
 if(scale.id){LinkTo(scale.id,0,mapping,3) iferr_return;}
 LinkTo(local.id,local.type,mapping,5) iferr_return;
 return mapping;
}
maxon::Result<Spec> VisitAntiTile(const maxon::GraphNode& node,const maxon::Id& outputId,const maxon::GraphNode& inherited,UInt32 role)
{
 iferr_scope;
 namespace m=delta::material;
 if(outputId!=maxon::Id("color"))return RejectMaterialInput(&result.inputRejected,"Anti-Tiling: expected Color output."_s);
 for(const auto& active:triplanarStack)if(active==node)return RejectMaterialInput(&result.inputRejected,"Cycle in Anti-Tiling texture input."_s);
 const auto input=node.GetInputs().FindChild(maxon::Id("image")) iferr_return;
 const auto wire=ImageSource(input,&result.inputRejected) iferr_return;
 if(!wire.IsValid())
 {
  // Nothing to randomize: the node passes its constant color through.
  const auto value=Value<maxon::Color>(node,"image",true,&result.inputRejected) iferr_return;
  const UInt32 id=AddNode(m::Color) iferr_return;VectorValue(id,1,Vector(value.r,value.g,value.b),m::Color3) iferr_return;return Spec{id,0};
 }
 // The 3D viewport texture exchange has no Mapping/Voronoi chain on the object UV: show
 // the unrandomized image there. The node preview square evaluates the real cells.
 if(viewport && !nodePreview)return Visit(wire,inherited,role);
 AntiTileFrame s;
 s.cells=OptionalValue<Float>(node,"cell_scale",1.0,false,&result.inputRejected) iferr_return;
 s.seed=OptionalValue<maxon::Int>(node,"seed",0,false,&result.inputRejected) iferr_return;
 s.blend=OptionalValue<Float>(node,"blend",.15,false,&result.inputRejected) iferr_return;
 s.rotation=OptionalValue<Float>(node,"rotation_jitter",180.0,false,&result.inputRejected) iferr_return;
 s.offset=OptionalValue<Float>(node,"offset_jitter",1.0,false,&result.inputRejected) iferr_return;
 s.scale=OptionalValue<Float>(node,"scale_jitter",0.0,false,&result.inputRejected) iferr_return;
 if(!(s.cells>=.01 && s.cells<=100 && s.blend>=0 && s.blend<=.5 && s.rotation>=0 && s.rotation<=180 &&
      s.offset>=0 && s.offset<=1 && s.scale>=0 && s.scale<=.9 && s.seed>=-1000000000 && s.seed<=1000000000))
  return RejectMaterialInput(&result.inputRejected,"Anti-Tiling: Cell Scale, Seed, Blend or a Jitter value is out of range."_s);
 const auto context=EffectiveContext(node,inherited) iferr_return;
 s.base=Coordinates(context,true) iferr_return;
 triplanarStack.Append(node) iferr_return;
 struct Restore {GraphCapture& capture;UInt32 old;~Restore(){capture.coordinateOverride=old;maxon::GraphNode discarded;capture.triplanarStack.Pop(&discarded);}} restore{*this,coordinateOverride};
 const AntiTileFrame* shared=nullptr;
 for(const auto& old:antiTileFrames)
  if(old.base==s.base && old.cells==s.cells && old.seed==s.seed && old.blend==s.blend && old.rotation==s.rotation && old.offset==s.offset && old.scale==s.scale)
  {shared=&old;break;}
 if(!shared)
 {
  // The seed picks another slice of the 3D cell pattern; the samples keep the base z.
  const Spec seeded=TriVector(0,{s.base,0},Vector(0,0,(Float(s.seed)+.5)/s.cells)) iferr_return; // NODE_VECTOR_MATH_ADD
  const UInt32 first=AntiVoronoi(seeded,s.cells,0) iferr_return;
  s.uv[0]=AntiCoordinates({s.base,0},first,s) iferr_return;
  if(s.blend>0)
  {
   const UInt32 second=AntiVoronoi(seeded,s.cells,1) iferr_return;
   s.uv[1]=AntiCoordinates({s.base,0},second,s) iferr_return;
   // f = 0.5 + 0.5 * clamp((d2 - d1) / blend): 1 inside the cell, 0.5 on its border.
   Spec gap=TriMath(1,{second,0},{first,0}) iferr_return;
   const UInt32 width=AddNode(m::ScalarMath) iferr_return;
   Scalar(width,1,0) iferr_return; Scalar(width,2,s.blend) iferr_return; Scalar(width,3,0) iferr_return;
   Word(width,4,3) iferr_return; Word(width,5,1) iferr_return; // NODE_MATH_DIVIDE, clamped
   LinkTo(gap.id,gap.type,width,1) iferr_return;
   s.factor=AntiMultiplyAdd({width,0},.5,.5) iferr_return;
  }
  antiTileFrames.Append(s) iferr_return;
  shared=&antiTileFrames[antiTileFrames.GetCount()-1];
 }
 // Copy: visiting the image may append frames of nested Anti-Tiling nodes and move the array.
 const AntiTileFrame use=*shared;
 Spec samples[2];
 for(UInt32 k=0;k<(use.factor.id?2u:1u);++k)
 {
  coordinateOverride=use.uv[k];
  samples[k]=Visit(wire,inherited,role) iferr_return;
  if(!samples[k].id)return Spec{};
 }
 if(!use.factor.id)return samples[0];
 const UInt32 mix=AddNode(m::MixColor) iferr_return;
 Scalar(mix,1,0) iferr_return;VectorValue(mix,2,Vector(0),m::Color3) iferr_return;VectorValue(mix,3,Vector(0),m::Color3) iferr_return;
 LinkTo(use.factor.id,0,mix,1) iferr_return;LinkTo(samples[1].id,samples[1].type,mix,2) iferr_return;LinkTo(samples[0].id,samples[0].type,mix,3) iferr_return;
 return Spec{mix,0};
}
