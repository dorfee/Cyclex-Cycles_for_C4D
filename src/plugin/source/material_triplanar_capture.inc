// SPDX-License-Identifier: GPL-3.0-or-later
// GraphCapture methods: Triplanar is a macro of native Cycles shader nodes.
maxon::Result<Spec> TriMath(UInt32 op, Spec a, Spec b, Float av = 0, Float bv = 0)
{
 iferr_scope;
 const UInt32 id=AddNode(delta::material::ScalarMath) iferr_return;
 Scalar(id,1,av) iferr_return; Scalar(id,2,bv) iferr_return; Scalar(id,3,0) iferr_return;
 Word(id,4,op) iferr_return; Word(id,5,0) iferr_return;
 if(a.id){LinkTo(a.id,a.type,id,1) iferr_return;}
 if(b.id){LinkTo(b.id,b.type,id,2) iferr_return;}
 return Spec{id,0};
}
maxon::Result<Spec> TriMapping(Spec source, UInt32 mode, const Vector& offset, const Vector& rotation, const Vector& scale)
{
 iferr_scope;
 const UInt32 id=AddNode(delta::material::MappingTyped) iferr_return;
 VectorValue(id,1,offset) iferr_return; VectorValue(id,2,rotation*(3.141592653589793/180.0)) iferr_return;
 VectorValue(id,3,scale) iferr_return; Word(id,4,mode) iferr_return;
 LinkTo(source.id,source.type,id,5) iferr_return; return Spec{id,0};
}
maxon::Result<Spec> TriVector(UInt32 op, Spec a, const Vector& b)
{
 iferr_scope;
 const UInt32 id=AddNode(delta::material::VectorMath) iferr_return;
 VectorValue(id,1,Vector(0)) iferr_return; VectorValue(id,2,b) iferr_return; VectorValue(id,3,Vector(0)) iferr_return;
 Scalar(id,4,1) iferr_return; Word(id,5,op) iferr_return; LinkTo(a.id,a.type,id,1) iferr_return;
 return Spec{id,op==7?1u:0u};
}
maxon::Result<Spec> TriAffine(Spec source,const Matrix& frame,Bool normal)
{
 iferr_scope;
 // World point -> reference uses inverse frame. Normal uses its inverse transpose.
 const Matrix inverse=~frame;
 const auto basis=normal?frame.sqmat.GetTransposed():inverse.sqmat;
 const Vector rows[]={Vector(basis.v1.x,basis.v2.x,basis.v3.x),Vector(basis.v1.y,basis.v2.y,basis.v3.y),Vector(basis.v1.z,basis.v2.z,basis.v3.z)};
 const UInt32 combine=AddNode(delta::material::CombineXYZ) iferr_return;
 for(UInt32 axis=0;axis<3;++axis)
 {
  Spec component=TriVector(7,source,rows[axis]) iferr_return;
  if(!normal){const Float offsets[]={inverse.off.x*.01,inverse.off.y*.01,inverse.off.z*.01};component=TriMath(0,component,{},0,offsets[axis]) iferr_return;}
  Scalar(combine,axis+1,0) iferr_return; LinkTo(component.id,component.type,combine,axis+1) iferr_return;
 }
 return Spec{combine,0};
}
// Shared Triplanar graph for the Cyclex node and translated foreign (RS) triplanars.
// color(axis) builds one axis input while coordinateOverride holds that axis' UV.
// positionMap/normalMap return the Mapping nodes so the caller can link Scale/Offset/Rotation.
// shareable: nothing will be linked into those Mapping nodes, so an identical projection is reused.
template<typename AxisColor>
maxon::Result<Spec> TriplanarCore(Float blend,Float curve,Float unit,const Vector& scale,const Vector& offset,const Vector& rotation,
 UInt32 space,const Matrix* frame,Bool shareable,UInt32& positionMap,UInt32& normalMap,AxisColor&& color)
{
 iferr_scope;
 namespace m=delta::material;
 const UInt32 savedOverride=coordinateOverride;
 finally{coordinateOverride=savedOverride;};
 coordinateOverride=0;
 positionMap=normalMap=0;
 // The viewport bakes the graph in UV space (no position/normal): show the X input
 // on the material tag's UV instead of the projection; Cycles renders the real one.
 if(viewport)return color(0);
 shareable=shareable && space!=2;
 const TriplanarFrame* shared=nullptr;
 if(shareable)
  for(const auto& old:triplanarFrames)
   if(old.blend==blend && old.curve==curve && old.unit==unit && old.scale==scale && old.offset==offset && old.rotation==rotation && old.space==space)
   {shared=&old;break;}
 TriplanarFrame built;
 if(!shared)
 {
  const UInt32 geometry=AddNode(m::GeometryInfo) iferr_return;
  Spec position{geometry,0},normal{geometry,1};
  if(space==1)
  {
   for(UInt32 kind=0;kind<2;++kind)
   {
    const UInt32 transform=AddNode(m::VectorTransform) iferr_return;
    Word(transform,1,kind?2:0) iferr_return;Word(transform,2,0) iferr_return;Word(transform,3,1) iferr_return;
    VectorValue(transform,4,Vector(0)) iferr_return;
    LinkTo(geometry,kind,transform,4) iferr_return;
    if(kind)normal={transform,0};else position={transform,0};
   }
  }
  else if(space==2 && frame)
  {
   position=TriAffine(position,*frame,false) iferr_return;normal=TriAffine(normal,*frame,true) iferr_return;
  }
  // Position arrives in metres; authored units and offsets are in Cinema centimetres.
  position=TriVector(2,position,Vector(100.0/unit)) iferr_return;
  position=TriMapping(position,0,offset,rotation,scale) iferr_return;
  normal=TriMapping(normal,3,Vector(0),rotation,scale) iferr_return;
  const UInt32 coords=AddNode(m::SeparateXYZ) iferr_return;
  VectorValue(coords,1,Vector(0)) iferr_return;LinkTo(position.id,0,coords,1) iferr_return;
  const UInt32 signedNormals=AddNode(m::SeparateXYZ) iferr_return;
  VectorValue(signedNormals,1,Vector(0)) iferr_return;LinkTo(normal.id,0,signedNormals,1) iferr_return;
  Spec absNormal=TriVector(17,normal,Vector(0)) iferr_return;
  const UInt32 normals=AddNode(m::SeparateXYZ) iferr_return;
  VectorValue(normals,1,Vector(0)) iferr_return;LinkTo(absNormal.id,0,normals,1) iferr_return;
  Spec sum=TriMath(0,{normals,0},{normals,1}) iferr_return;sum=TriMath(0,sum,{normals,2}) iferr_return;
  Spec n[3];for(UInt32 axis=0;axis<3;++axis){n[axis]=TriMath(3,{normals,axis},sum) iferr_return;}
  Spec largest=TriMath(13,n[0],n[1]) iferr_return;largest=TriMath(13,largest,n[2]) iferr_return;
  Spec weights[3];
  for(UInt32 axis=0;axis<3;++axis)
  {
   Spec weight=TriMath(1,n[axis],largest) iferr_return;
   weight=TriMath(0,weight,{},0,Max(blend,1e-6)) iferr_return;
   weight=TriMath(13,weight,{},0,0) iferr_return;
   weight=TriMath(3,weight,{},0,Max(blend,1e-6)) iferr_return;
   weights[axis]=TriMath(10,weight,{},0,curve) iferr_return;
  }
  for(UInt32 axis=0;axis<3;++axis)
  {
   // Native Cycles Box orientation, including opposite-face mirroring.
   const UInt32 uAxis=axis==1?0:1,vAxis=axis==2?0:2;
   Spec flip=TriMath(axis==0?15:16,{signedNormals,axis},{},0,0) iferr_return;
   Spec factor=TriMath(2,flip,{},0,-2) iferr_return;factor=TriMath(0,factor,{},0,1) iferr_return;
   Spec u=TriMath(2,{coords,uAxis},factor) iferr_return;u=TriMath(0,u,flip) iferr_return;
   const UInt32 uv=AddNode(m::CombineXYZ) iferr_return;
   Scalar(uv,1,0) iferr_return;Scalar(uv,2,0) iferr_return;Scalar(uv,3,0) iferr_return;
   LinkTo(u.id,0,uv,1) iferr_return;LinkTo(coords,vAxis,uv,2) iferr_return;
   built.uv[axis]=uv;
  }
  Spec xy=TriMath(0,weights[0],weights[1]) iferr_return;
  Spec all=TriMath(0,xy,weights[2]) iferr_return;
  built.factors[0]=TriMath(3,weights[1],xy) iferr_return;built.factors[1]=TriMath(3,weights[2],all) iferr_return;
  built.blend=blend;built.curve=curve;built.unit=unit;built.scale=scale;built.offset=offset;built.rotation=rotation;built.space=space;
  built.positionMap=position.id;built.normalMap=normal.id;
  if(shareable){triplanarFrames.Append(built) iferr_return;shared=&triplanarFrames[triplanarFrames.GetCount()-1];}
  else shared=&built;
 }
 // Copy: color() may append frames for nested triplanars and move the array.
 const TriplanarFrame use=*shared;
 positionMap=use.positionMap;normalMap=use.normalMap;
 Spec colors[3];
 for(UInt32 axis=0;axis<3;++axis)
 {
  coordinateOverride=use.uv[axis];
  colors[axis]=color(axis) iferr_return;
  if(!colors[axis].id)return Spec{};
 }
 coordinateOverride=0;
 Spec blended=colors[0];
 for(UInt32 step=0;step<2;++step)
 {
  const UInt32 mix=AddNode(m::MixColor) iferr_return;
  Scalar(mix,1,0) iferr_return;VectorValue(mix,2,Vector(0),m::Color3) iferr_return;VectorValue(mix,3,Vector(0),m::Color3) iferr_return;
  LinkTo(use.factors[step].id,0,mix,1) iferr_return;LinkTo(blended.id,blended.type,mix,2) iferr_return;LinkTo(colors[step+1].id,colors[step+1].type,mix,3) iferr_return;blended={mix,0};
 }
 return blended;
}
maxon::Result<Spec> VisitTriplanar(const maxon::GraphNode& node,const maxon::Id& outputId,const maxon::GraphNode& inherited,UInt32 role)
{
 iferr_scope;
 namespace m=delta::material;
 if(outputId!=maxon::Id("color"))return RejectMaterialInput(&result.inputRejected,"Triplanar: expected Color output."_s);
 for(const auto& active:triplanarStack)if(active==node)return RejectMaterialInput(&result.inputRejected,"Cycle in Triplanar texture inputs."_s);
 triplanarStack.Append(node) iferr_return;
 struct Restore {GraphCapture& capture;UInt32 old;~Restore(){capture.coordinateOverride=old;maxon::GraphNode discarded;capture.triplanarStack.Pop(&discarded);}} restore{*this,coordinateOverride};
 coordinateOverride=0;
 const Bool same=OptionalValue<Bool>(node,"same_image",true,false,&result.inputRejected) iferr_return;
 const Float blend=OptionalValue<Float>(node,"blend_amount",.1,false,&result.inputRejected) iferr_return;
 const Float curve=OptionalValue<Float>(node,"blend_curve",2.0,false,&result.inputRejected) iferr_return;
 const Float unit=OptionalValue<Float>(node,"world_space_unit",1.0,false,&result.inputRejected) iferr_return;
 if(!(blend>=0 && blend<=1 && curve>=.01 && curve<=64 && unit>1e-9 && unit<1e12))return RejectMaterialInput(&result.inputRejected,"Triplanar: invalid Blend Amount, Blend Curve or World Space Unit."_s);
 const Vector scale=Value<Vector>(node,"scale",true,&result.inputRejected) iferr_return;
 const Vector offset=Value<Vector>(node,"offset",true,&result.inputRejected) iferr_return;
 const Vector rotation=Value<Vector>(node,"rotation",true,&result.inputRejected) iferr_return;
 if(!(Abs(scale.x)>1e-9 && Abs(scale.y)>1e-9 && Abs(scale.z)>1e-9))return RejectMaterialInput(&result.inputRejected,"Triplanar: Scale components must be nonzero."_s);
 const char* spaces[]={"world","object","reference"};
 const UInt32 space=ImageOption(node,"projection_space",spaces,3,&result.inputRejected) iferr_return;
 Matrix frame;
 if(space==2)
 {
  const char* modes[]={"object","manual"};
  const UInt32 mode=ImageOption(node,"reference_mode",modes,2,&result.inputRejected) iferr_return;
  if(mode==0)
  {
   if(!GeIsMainThreadAndNoDrawThread() || !document)return RejectMaterialInput(&result.inputRejected,"Triplanar Reference Object requires the document's non-draw main-thread capture."_s);
   const auto name=Value<maxon::String>(node,"reference_object",false,&result.inputRejected) iferr_return;
   BaseObject* found=nullptr;
   if(name.IsEmpty())return RejectMaterialInput(&result.inputRejected,"Triplanar: choose a Reference Object by its unique Cinema object name."_s);
   maxon::BaseArray<BaseObject*> pending;
   if(document->GetFirstObject()){pending.Append(document->GetFirstObject()) iferr_return;}
   while(pending.GetCount())
   {
    BaseObject* object=nullptr;pending.Pop(&object);
    if(object->GetName()==String(name)){if(found)return RejectMaterialInput(&result.inputRejected,"Triplanar Reference Object name is ambiguous; use a unique object name."_s);found=object;}
    if(object->GetNext()){pending.Append(object->GetNext()) iferr_return;}
    if(object->GetDown()){pending.Append(object->GetDown()) iferr_return;}
   }
   if(!found)return RejectMaterialInput(&result.inputRejected,"Triplanar Reference Object was not found in this document."_s);
   frame=found->GetMg();
  }
  else
  {
   const Vector p=Value<Vector>(node,"reference_position",false,&result.inputRejected) iferr_return;
   const Vector r=Value<Vector>(node,"reference_rotation",false,&result.inputRejected) iferr_return;
   const Vector s=Value<Vector>(node,"reference_scale",false,&result.inputRejected) iferr_return;
   frame=MatrixRotZ(r.z*3.141592653589793/180.0)*MatrixRotY(r.y*3.141592653589793/180.0)*MatrixRotX(r.x*3.141592653589793/180.0);
   frame.sqmat.v1*=s.x;frame.sqmat.v2*=s.y;frame.sqmat.v3*=s.z;frame.off=p;
  }
  if(!(Abs(Dot(Cross(frame.sqmat.v1,frame.sqmat.v2),frame.sqmat.v3))>1e-12))return RejectMaterialInput(&result.inputRejected,"Triplanar Reference frame has a singular scale."_s);
 }
 Bool linkedSettings=false;
 for(const char* name:{"scale","offset","rotation"})
 {
  const auto port=node.GetInputs().FindChild(maxon::Id(name)) iferr_return;
  const auto wire=ImageSource(port,&result.inputRejected) iferr_return;
  linkedSettings=linkedSettings || wire.IsValid();
 }
 UInt32 positionMap=0,normalMap=0;
 const Spec blended=TriplanarCore(blend,curve,unit,scale,offset,rotation,space,space==2?&frame:nullptr,!linkedSettings,positionMap,normalMap,
  [&](UInt32 axis)->maxon::Result<Spec>
  {
   iferr_scope;
   const char* ports[]={"image_x","image_y","image_z"};const char* port=ports[same?0:axis];
   const auto input=node.GetInputs().FindChild(maxon::Id(port)) iferr_return;
   const auto wire=ImageSource(input,&result.inputRejected) iferr_return;
   Spec color;
   if(wire.IsValid()){color=Visit(wire,inherited,role) iferr_return;}
   if(!color.id && !result.pendingImages)
   {
    const auto value=Value<maxon::Color>(node,port,true,&result.inputRejected) iferr_return;
    const UInt32 id=AddNode(m::Color) iferr_return;VectorValue(id,1,Vector(value.r,value.g,value.b),m::Color3) iferr_return;color={id,0};
   }
   return color;
  }) iferr_return;
 if(!blended.id)return Spec{};
 if(!positionMap)return blended; // Viewport UV stand-in: no Mapping nodes to drive.
 // Scale is linkable, as in the native node UI. Use the same field for inverse-transpose normals.
 Input(node,"scale",positionMap,3,m::Vector3,2,inherited) iferr_return;
 Input(node,"scale",normalMap,3,m::Vector3,2,inherited) iferr_return;
 Input(node,"offset",positionMap,1,m::Vector3,2,inherited) iferr_return;
 {
  const auto port=node.GetInputs().FindChild(maxon::Id("rotation")) iferr_return;
  const auto wire=ImageSource(port,&result.inputRejected) iferr_return;
  if(wire.IsValid())
  {
   const Spec authored=Visit(wire,inherited,2) iferr_return;
   if(authored.id)
   {
    const Spec radians=TriVector(2,authored,Vector(3.141592653589793/180.0)) iferr_return;
    LinkTo(radians.id,0,positionMap,2) iferr_return;LinkTo(radians.id,0,normalMap,2) iferr_return;
   }
  }
 }
 return blended;
}
