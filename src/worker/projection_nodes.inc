// SPDX-License-Identifier: GPL-3.0-or-later
// Inside the delta scene class. Texture tag projections evaluated per shading point: the formulas are the
// SDK ShdProjectPoint reference (c4d_shader.h, TexData), built from pinned Cycles nodes. UVs are in the
// native Cinema orientation (V down); the material graph performs the single image V conversion.
struct ProjectionGraph
{
 enum Type : unsigned { Spherical=0, Cylindrical=1, Flat=2, Cubic=3, Frontal=4, Shrink=7 };
 struct Value { ccl::ShaderOutput* out=nullptr;float constant=0; };
 ccl::ShaderGraph& graph;
 unsigned type=Flat;
 bool worldAxis=false;
 ccl::Transform frame{},inverse{};
 float offsetU=0,tilesU=1,tilesV=1;
 ccl::ShaderOutput* uv=nullptr;
 ccl::ShaderOutput *tangentVector=nullptr,*bitangentVector=nullptr;
 Value x,y,z,root,cubeX,cubeY,cubeZ,signX,signY,signZ;

 explicit ProjectionGraph(ccl::ShaderGraph& g):graph(g) {}
 static bool Supported(const unsigned char* record) { const unsigned p=d::R32(record+12);return p<=Frontal||p==Shrink; }
 static Value C(float v) { return Value{nullptr,v}; }
 static Value Out(ccl::ShaderNode* node,const char* name) { return Value{node->output(name),0}; }
 void Input(ccl::ShaderNode* node,const char* name,const Value& v,float* constant)
 { if(v.out)graph.connect(v.out,node->input(name));else *constant=v.constant; }
 Value Math(ccl::NodeMathType op,const Value& a,const Value& b=Value{nullptr,0})
 {
  auto* node=graph.create_node<ccl::MathNode>();node->set_math_type(op);
  float va=0,vb=0;
  Input(node,"Value1",a,&va);Input(node,"Value2",b,&vb);
  node->set_value1(va);node->set_value2(vb);
  return Out(node,"Value");
 }
 Value Add(const Value& a,const Value& b) { return Math(ccl::NODE_MATH_ADD,a,b); }
 Value Sub(const Value& a,const Value& b) { return Math(ccl::NODE_MATH_SUBTRACT,a,b); }
 Value Mul(const Value& a,const Value& b) { return Math(ccl::NODE_MATH_MULTIPLY,a,b); }
 Value Neg(const Value& a) { return Mul(a,C(-1)); }
 Value Half(const Value& a) { return Add(Mul(a,C(.5f)),C(.5f)); } // 0.5+0.5a
 Value HalfDown(const Value& a) { return Sub(C(.5f),Mul(a,C(.5f))); } // 0.5-0.5a
 ccl::ShaderOutput* Combine(const Value& a,const Value& b,const Value& c)
 {
  auto* node=graph.create_node<ccl::CombineXYZNode>();float v[3]={0,0,0};
  Input(node,"X",a,v);Input(node,"Y",b,v+1);Input(node,"Z",c,v+2);
  node->set_x(v[0]);node->set_y(v[1]);node->set_z(v[2]);
  return node->output("Vector");
 }
 Value Dot(ccl::ShaderOutput* a,const ccl::float3& b)
 {
  auto* node=graph.create_node<ccl::VectorMathNode>();node->set_math_type(ccl::NODE_VECTOR_MATH_DOT_PRODUCT);
  graph.connect(a,node->input("Vector1"));node->set_vector2(b);
  return Out(node,"Value");
 }
 Value VectorDot(ccl::ShaderOutput* a,ccl::ShaderOutput* b)
 {
  auto* node=graph.create_node<ccl::VectorMathNode>();node->set_math_type(ccl::NODE_VECTOR_MATH_DOT_PRODUCT);
  graph.connect(a,node->input("Vector1"));graph.connect(b,node->input("Vector2"));
  return Out(node,"Value");
 }
 ccl::ShaderOutput* Vector(ccl::NodeVectorMathType op,ccl::ShaderOutput* a,ccl::ShaderOutput* b=nullptr)
 {
  auto* node=graph.create_node<ccl::VectorMathNode>();node->set_math_type(op);
  graph.connect(a,node->input("Vector1"));if(b)graph.connect(b,node->input("Vector2"));
  return node->output("Vector");
 }
 ccl::ShaderOutput* Scale(ccl::ShaderOutput* a,const Value& s)
 {
  auto* node=graph.create_node<ccl::VectorMathNode>();node->set_math_type(ccl::NODE_VECTOR_MATH_SCALE);
  graph.connect(a,node->input("Vector1"));
  float v=0;Input(node,"Scale",s,&v);node->set_scale(v);
  return node->output("Vector");
 }
 ccl::ShaderOutput* Convert(ccl::ShaderOutput* a,ccl::NodeVectorTransformType kind,
  ccl::NodeVectorTransformConvertSpace from,ccl::NodeVectorTransformConvertSpace to)
 {
  auto* node=graph.create_node<ccl::VectorTransformNode>();
  node->set_transform_type(kind);node->set_convert_from(from);node->set_convert_to(to);
  graph.connect(a,node->input("Vector"));return node->output("Vector");
 }
 static ccl::float3 Row(const ccl::float4& r) { return ccl::make_float3(r.x,r.y,r.z); }
 bool Axes(const unsigned char* record)
 {
  // GetMl contains the projection scale: do not apply GetScale twice.
  const float unit=d::RF(record+132);
  std::array<float,12> tag{},owner{};
  for(unsigned i=0;i<12;++i)
  {
   tag[i]=d::RF(record+24+i*4)*unit;
   owner[i]=d::RF(record+72+i*4)*(i%4==3?unit:1.0f);
  }
  frame=Matrix(owner)*Matrix(tag);
  const auto cx=ccl::make_float3(frame.x.x,frame.y.x,frame.z.x);
  const auto cy=ccl::make_float3(frame.x.y,frame.y.y,frame.z.y);
  const auto cz=ccl::make_float3(frame.x.z,frame.y.z,frame.z.z);
  const float determinant=ccl::dot(cx,ccl::cross(cy,cz));
  if(!std::isfinite(determinant)||determinant==0)return false;
  inverse=ccl::transform_inverse(frame);
  for(const auto* row:{&inverse.x,&inverse.y,&inverse.z})
   if(!std::isfinite(row->x)||!std::isfinite(row->y)||!std::isfinite(row->z)||!std::isfinite(row->w))return false;
  return true;
 }
 bool Build(const unsigned char* record,const BindingUvTransform& transform)
 {
  type=d::R32(record+12);worldAxis=d::R32(record+20)!=0;
  offsetU=transform[0];tilesU=transform[2];tilesV=transform[3];
  if(type==Frontal)
  {
   auto* screen=graph.create_node<ccl::TextureCoordinateNode>();
   auto* split=graph.create_node<ccl::SeparateXYZNode>();
   graph.connect(screen->output("Window"),split->input("Vector"));
   uv=Combine(Out(split,"X"),Sub(C(1),Out(split,"Y")),C(0));
   return true;
  }
  if(!Axes(record))return false;
  // World axes: one projection spread over every clone of a shared mesh. Object axes: the projection
  // follows the object without rebuilding this graph.
  ccl::ShaderOutput* position=nullptr;
  if(worldAxis)position=graph.create_node<ccl::GeometryNode>()->output("Position");
  else position=graph.create_node<ccl::TextureCoordinateNode>()->output("Object");
  x=Add(Dot(position,Row(inverse.x)),C(inverse.x.w));
  y=Add(Dot(position,Row(inverse.y)),C(inverse.y.w));
  z=Add(Dot(position,Row(inverse.z)),C(inverse.z.w));
  if(type==Flat) { uv=Combine(Half(x),HalfDown(y),C(0));return true; }
  if(type==Cubic) { Cube();return true; }
  root=Math(ccl::NODE_MATH_SQRT,Add(Mul(x,x),Mul(z,z)));
  const float pi=3.14159265358979f;
  const auto latitude=[&]{return Sub(C(.5f),Mul(Math(ccl::NODE_MATH_ARCTAN2,y,root),C(1/pi)));};
  if(type==Shrink)
  {
   const Value r=Mul(latitude(),C(.5f));
   uv=Combine(Add(C(.5f),Mul(Math(ccl::NODE_MATH_DIVIDE,x,root),r)),
    Add(C(.5f),Mul(Math(ccl::NODE_MATH_DIVIDE,z,root),r)),C(0));
   return true;
  }
  Value u=Math(ccl::NODE_MATH_FRACTION,Mul(Math(ccl::NODE_MATH_ARCTAN2,z,x),C(.5f/pi)));
  // The offset is applied around the seam: U stays within one turn before the tiling.
  if(tilesU>0&&offsetU!=0)u=Add(u,Math(ccl::NODE_MATH_LESS_THAN,u,C(offsetU)));
  else if(tilesU<0)u=Sub(u,Math(ccl::NODE_MATH_GREATER_THAN,u,C(offsetU)));
  uv=Combine(u,type==Spherical?latitude():HalfDown(y),C(0));
  return true;
 }
 void Cube()
 {
  // The face is chosen by the authored polygon normal (Cycles flips it towards the ray).
  auto* geometry=graph.create_node<ccl::GeometryNode>();
  ccl::ShaderOutput* normal=Scale(geometry->output("True Normal"),Sub(C(1),Mul(Out(geometry,"Backfacing"),C(2))));
  if(!worldAxis)normal=Convert(normal,ccl::NODE_VECTOR_TRANSFORM_TYPE_NORMAL,
   ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_WORLD,ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_OBJECT);
  const Value n[3]={Dot(normal,Row(inverse.x)),Dot(normal,Row(inverse.y)),Dot(normal,Row(inverse.z))};
  Value a[3],sign[3];
  for(int i=0;i<3;++i)
  {
   a[i]=Math(ccl::NODE_MATH_ABSOLUTE,n[i]);
   sign[i]=Sub(C(1),Mul(Math(ccl::NODE_MATH_LESS_THAN,n[i],C(0)),C(2)));
  }
  const Value xy=Math(ccl::NODE_MATH_GREATER_THAN,a[0],a[1]);
  cubeX=Mul(xy,Math(ccl::NODE_MATH_GREATER_THAN,a[0],a[2]));
  cubeY=Mul(Sub(C(1),xy),Math(ccl::NODE_MATH_GREATER_THAN,a[1],a[2]));
  cubeZ=Sub(Sub(C(1),cubeX),cubeY);
  signX=Mul(cubeX,sign[0]);signY=Mul(cubeY,sign[1]);signZ=Mul(cubeZ,sign[2]); // 0 outside the own face
  uv=Combine(Half(Sub(Add(Mul(z,signX),Mul(x,cubeY)),Mul(x,signZ))),
   HalfDown(Add(Mul(y,Sub(C(1),cubeY)),Mul(z,signY))),C(0));
 }
 // World directions of growing U and of the image up (shrinking V), for tangent space Normal Maps.
 void Tangents()
 {
  if(tangentVector)return;
  ccl::ShaderOutput *t=nullptr,*b=nullptr;
  if(type==Frontal)
  {
   const auto axis=[&](float u,float v)
   {
    return Convert(Combine(C(u),C(v),C(0)),ccl::NODE_VECTOR_TRANSFORM_TYPE_VECTOR,
     ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_CAMERA,ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_WORLD);
   };
   t=axis(1,0);b=axis(0,1);
  }
  else
  {
   if(type==Flat) { t=Combine(C(1),C(0),C(0));b=Combine(C(0),C(1),C(0)); }
   else if(type==Cubic) { t=Combine(Sub(cubeY,signZ),C(0),signX);b=Combine(C(0),Sub(C(1),cubeY),signY); }
   else if(type==Shrink)
   {
    // U=0.5+0.5r*cos, V=0.5+0.5r*sin; r grows along (ny*cos,-nr,ny*sin), the angle along (-sin,0,cos).
    const Value cosine=Math(ccl::NODE_MATH_DIVIDE,x,root),sine=Math(ccl::NODE_MATH_DIVIDE,z,root);
    const Value length=Math(ccl::NODE_MATH_SQRT,Add(Mul(root,root),Mul(y,y)));
    const Value ny=Math(ccl::NODE_MATH_DIVIDE,y,length),nr=Math(ccl::NODE_MATH_DIVIDE,root,length);
    const Value cc=Mul(cosine,cosine),ss=Mul(sine,sine),sc=Mul(sine,cosine);
    t=Combine(Add(Mul(cc,ny),ss),Neg(Mul(cosine,nr)),Mul(sc,Sub(ny,C(1))));
    b=Combine(Mul(sc,Sub(C(1),ny)),Mul(sine,nr),Neg(Add(Mul(ss,ny),cc)));
   }
   else { t=Combine(Neg(z),C(0),x);b=Combine(C(0),C(1),C(0)); }
   const auto space=[&](ccl::ShaderOutput* local)
   {
    ccl::ShaderOutput* v=Combine(Dot(local,Row(frame.x)),Dot(local,Row(frame.y)),Dot(local,Row(frame.z)));
    return worldAxis?v:Convert(v,ccl::NODE_VECTOR_TRANSFORM_TYPE_VECTOR,
     ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_OBJECT,ccl::NODE_VECTOR_TRANSFORM_CONVERT_SPACE_WORLD);
   };
   t=space(t);b=space(b);
  }
  if(tilesU<0)t=Scale(t,C(-1));
  if(tilesV<0)b=Scale(b,C(-1));
  ccl::ShaderOutput* normal=graph.create_node<ccl::GeometryNode>()->output("Normal");
  const auto onSurface=[&](ccl::ShaderOutput* v)
  {
   // Normalized first: Scale and Dot work on lengths that can be tiny in Cycles units.
   ccl::ShaderOutput* unit=Vector(ccl::NODE_VECTOR_MATH_NORMALIZE,v);
   return Vector(ccl::NODE_VECTOR_MATH_NORMALIZE,
    Vector(ccl::NODE_VECTOR_MATH_SUBTRACT,unit,Scale(normal,VectorDot(unit,normal))));
  };
  tangentVector=onSurface(t);bitangentVector=onSurface(b);
 }
 // Replaces a tangent space Normal Map that would need a UV map and its tangents.
 ccl::ShaderOutput* Normal(ccl::NormalMapNode* map)
 {
  Tangents();
  ccl::ShaderOutput *colour=map->input("Color")->link,*strengthLink=map->input("Strength")->link;
  if(!colour) { const auto c=map->get_color();colour=Combine(C(c.x),C(c.y),C(c.z)); }
  const Value strength=strengthLink?Value{strengthLink,0}:C(map->get_strength());
  auto* split=graph.create_node<ccl::SeparateXYZNode>();graph.connect(colour,split->input("Vector"));
  const auto channel=[&](const char* name){return Sub(Mul(Out(split,name),C(2)),C(1));};
  Value green=channel("Y");
  if(map->get_convention()==ccl::NODE_NORMAL_MAP_CONVENTION_DIRECTX)green=Neg(green);
  const Value weight=Math(ccl::NODE_MATH_MINIMUM,strength,C(1));
  ccl::ShaderOutput* normal=graph.create_node<ccl::GeometryNode>()->output("Normal");
  ccl::ShaderOutput* sum=Vector(ccl::NODE_VECTOR_MATH_ADD,Scale(tangentVector,Mul(channel("X"),strength)),
   Scale(bitangentVector,Mul(green,strength)));
  sum=Vector(ccl::NODE_VECTOR_MATH_ADD,sum,Scale(normal,Add(C(1),Mul(Sub(channel("Z"),C(1)),weight))));
  return Vector(ccl::NODE_VECTOR_MATH_NORMALIZE,sum);
 }
};
