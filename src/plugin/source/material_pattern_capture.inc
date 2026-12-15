// SPDX-License-Identifier: GPL-3.0-or-later
// GraphCapture methods: Pattern Grid and Polar Coordinates are macros of native Cycles
// shader nodes (Vector Math, Math, Separate/Combine XYZ, Map Range, Clamp, Mix, White Noise,
// Noise, Separate Color), like Ramp and Triplanar. No new wire node type: the worker and the
// viewport evaluator already run every node of the chain.
//
// 2D points (cell space, cell ids, local offsets) are one Vector Math node per step with
// z = 0, not one Math node per axis: Triplanar evaluates its input three times and every
// material has a 255 node budget. Constants fold on the CPU and identities (x*1, x+0) add
// no node.
//
// Graph structure depends only on enums, toggles, which ports are wired and whether a
// jitter/noise amount (or a rotation, row offset, seed) is zero; keyframed values change
// socket values in place. Each output builds only the sub-chain it needs, and outputs of
// one node instance share their common nodes.
// Constructors instead of default member initializers: these structs are nested in GraphCapture
// and used in its default arguments, which clang rejects for NSDMIs (CWG 1397).
struct PVal { UInt32 id,out; Float c; PVal():id(0),out(0),c(0) {} PVal(UInt32 i,UInt32 o,Float v):id(i),out(o),c(v) {} };
struct PVec { UInt32 id,out; Vector c; PVec():id(0),out(0),c() {} };
static PVal PK(Float v) { PVal p;p.c=v;return p; }
static PVec PKV(const Vector& v) { PVec p;p.c=v;return p; }
static Bool PLinked(const PVal& v) { return v.id!=0; }
static Bool PIsK(const PVal& v,Float c) { return !v.id && v.c==c; }
static Bool PIsKV(const PVec& v,const Vector& c) { return !v.id && v.c==c; }
// Native NodeMathType words used here (pinned Cycles order, kMathOperations).
enum : UInt32 { kPAdd=0,kPSub=1,kPMul=2,kPDiv=3,kPSin=4,kPCos=5,kPMin=12,kPMax=13,kPRound=14,kPLess=15,
 kPAbs=18,kPAtan2=19,kPFract=22,kPSqrt=23,kPMad=36 };
// Native NodeVectorMathType words (pinned Cycles order, kVectorMathOperations).
enum : UInt32 { kVAdd=0,kVSub=1,kVMul=2,kVCross=4,kVDot=7,kVLength=9,kVScale=10,kVAbs=17,kVMin=18,kVMax=19,
 kVMad=26,kVRound=29 };
// CPU fold of the same svm_math formulas (constants never become nodes).
static Float PatFold(UInt32 op,Float a,Float b,Float c)
{
 switch(op)
 {
  case kPAdd:return a+b; case kPSub:return a-b; case kPMul:return a*b; case kPDiv:return b!=0?a/b:0;
  case kPSin:return Sin(a); case kPCos:return Cos(a); case kPMin:return Min(a,b); case kPMax:return Max(a,b);
  case kPRound:return Floor(a+.5); case kPLess:return a<b?1:0; case kPAbs:return Abs(a);
  case kPAtan2:return (a==0 && b==0)?0:ATan2(a,b); case kPFract:return a-Floor(a);
  case kPSqrt:return a>0?Sqrt(a):0; case kPMad:return a*b+c;
  default:return 0;
 }
}
// CPU fold of svm_vector_math for the operations above (value: Dot / Length).
static Vector PatFoldVec(UInt32 op,const Vector& a,const Vector& b,const Vector& c,Float s,Float& value)
{
 value=0;
 switch(op)
 {
  case kVAdd:return a+b; case kVSub:return a-b;
  case kVMul:return Vector(a.x*b.x,a.y*b.y,a.z*b.z);
  case kVCross:return Cross(a,b);
  case kVDot:value=Dot(a,b);return Vector(0);
  case kVLength:value=a.GetLength();return Vector(0);
  case kVScale:return a*s;
  case kVAbs:return Vector(Abs(a.x),Abs(a.y),Abs(a.z));
  case kVMin:return Vector(Min(a.x,b.x),Min(a.y,b.y),Min(a.z,b.z));
  case kVMax:return Vector(Max(a.x,b.x),Max(a.y,b.y),Max(a.z,b.z));
  case kVMad:return Vector(a.x*b.x+c.x,a.y*b.y+c.y,a.z*b.z+c.z);
  case kVRound:return Vector(Floor(a.x+.5),Floor(a.y+.5),Floor(a.z+.5));
  default:return Vector(0);
 }
}
maxon::Result<PVal> PMath(UInt32 op,const PVal& a,const PVal& b=PVal(),const PVal& c=PVal())
{
 iferr_scope;
 if(!a.id && !b.id && !c.id)return PK(PatFold(op,a.c,b.c,c.c));
 // Identities: no node for x+0, x-0, x*1, x/1; x*0 is 0.
 switch(op)
 {
  case kPAdd:if(PIsK(b,0))return a;if(PIsK(a,0))return b;break;
  case kPSub:if(PIsK(b,0))return a;break;
  case kPMul:if(PIsK(b,1))return a;if(PIsK(a,1))return b;if(PIsK(a,0) || PIsK(b,0))return PK(0);break;
  case kPDiv:if(PIsK(b,1))return a;break;
  case kPMad:
   if(PIsK(a,0) || PIsK(b,0))return c;
   if(PIsK(c,0))return PMath(kPMul,a,b);
   if(PIsK(b,1))return PMath(kPAdd,a,c);
   if(PIsK(a,1))return PMath(kPAdd,b,c);
   break;
  default:break;
 }
 const UInt32 id=AddNode(delta::material::ScalarMath) iferr_return;
 Scalar(id,1,a.c) iferr_return;Scalar(id,2,b.c) iferr_return;Scalar(id,3,c.c) iferr_return;
 Word(id,4,op) iferr_return;Word(id,5,0) iferr_return;
 if(a.id){LinkTo(a.id,a.out,id,1) iferr_return;}
 if(b.id){LinkTo(b.id,b.out,id,2) iferr_return;}
 if(c.id){LinkTo(c.id,c.out,id,3) iferr_return;}
 PVal r;r.id=id;return r;
}
maxon::Result<PVal> PAdd(const PVal& a,const PVal& b) { return PMath(kPAdd,a,b); }
maxon::Result<PVal> PSub(const PVal& a,const PVal& b) { return PMath(kPSub,a,b); }
maxon::Result<PVal> PMul(const PVal& a,const PVal& b) { return PMath(kPMul,a,b); }
maxon::Result<PVal> PMad(const PVal& a,const PVal& b,const PVal& c) { return PMath(kPMad,a,b,c); }
maxon::Result<PVal> PLength(const PVal& x,const PVal& y)
{
 iferr_scope;
 const PVal yy=PMul(y,y) iferr_return;
 const PVal sum=PMad(x,x,yy) iferr_return;
 return PMath(kPSqrt,sum);
}
maxon::Result<UInt32> PVecNode(UInt32 op,const PVec& a,const PVec& b,const PVec& c,const PVal& s)
{
 iferr_scope;
 const UInt32 id=AddNode(delta::material::VectorMath) iferr_return;
 VectorValue(id,1,a.id?Vector(0):a.c) iferr_return;VectorValue(id,2,b.id?Vector(0):b.c) iferr_return;
 VectorValue(id,3,c.id?Vector(0):c.c) iferr_return;Scalar(id,4,s.id?1:s.c) iferr_return;Word(id,5,op) iferr_return;
 if(a.id){LinkTo(a.id,a.out,id,1) iferr_return;}
 if(b.id){LinkTo(b.id,b.out,id,2) iferr_return;}
 if(c.id){LinkTo(c.id,c.out,id,3) iferr_return;}
 if(s.id){LinkTo(s.id,s.out,id,4) iferr_return;}
 return id;
}
// Vector Math with the Vector output (folded / simplified when possible).
maxon::Result<PVec> PV(UInt32 op,const PVec& a,const PVec& b=PVec(),const PVec& c=PVec(),const PVal& s=PK(1))
{
 iferr_scope;
 if(!a.id && !b.id && !c.id && !s.id){Float unused;return PKV(PatFoldVec(op,a.c,b.c,c.c,s.c,unused));}
 const Vector zero(0),one(1);
 switch(op)
 {
  case kVAdd:if(PIsKV(b,zero))return a;if(PIsKV(a,zero))return b;break;
  case kVSub:if(PIsKV(b,zero))return a;break;
  case kVMul:if(PIsKV(b,one))return a;if(PIsKV(a,one))return b;if(PIsKV(a,zero) || PIsKV(b,zero))return PKV(zero);break;
  case kVScale:if(PIsK(s,1))return a;if(PIsK(s,0) || PIsKV(a,zero))return PKV(zero);break;
  case kVMad:
   if(PIsKV(a,zero) || PIsKV(b,zero))return c;
   if(PIsKV(c,zero))return PV(kVMul,a,b);
   if(PIsKV(b,one))return PV(kVAdd,a,c);
   if(PIsKV(a,one))return PV(kVAdd,b,c);
   break;
  default:break;
 }
 const UInt32 id=PVecNode(op,a,b,c,s) iferr_return;
 PVec r;r.id=id;return r;
}
// Vector Math with the Value output (Dot Product, Length).
maxon::Result<PVal> PVS(UInt32 op,const PVec& a,const PVec& b=PVec())
{
 iferr_scope;
 if(!a.id && !b.id){Float value=0;PatFoldVec(op,a.c,b.c,Vector(0),1,value);return PK(value);}
 const UInt32 id=PVecNode(op,a,b,PVec(),PK(1)) iferr_return;
 return PVal{id,1,0};
}
maxon::Result<PVec> PNodeVec(const PVec& v)
{
 iferr_scope;
 if(v.id)return v;
 const UInt32 id=AddNode(delta::material::CombineXYZ) iferr_return;
 Scalar(id,1,v.c.x) iferr_return;Scalar(id,2,v.c.y) iferr_return;Scalar(id,3,v.c.z) iferr_return;
 PVec r;r.id=id;return r;
}
maxon::Result<PVec> PCombine(const PVal& x,const PVal& y,const PVal& z)
{
 iferr_scope;
 if(!x.id && !y.id && !z.id)return PKV(Vector(x.c,y.c,z.c));
 const UInt32 id=AddNode(delta::material::CombineXYZ) iferr_return;
 Scalar(id,1,x.c) iferr_return;Scalar(id,2,y.c) iferr_return;Scalar(id,3,z.c) iferr_return;
 if(x.id){LinkTo(x.id,x.out,id,1) iferr_return;}
 if(y.id){LinkTo(y.id,y.out,id,2) iferr_return;}
 if(z.id){LinkTo(z.id,z.out,id,3) iferr_return;}
 PVec r;r.id=id;return r;
}
maxon::Result<void> PSeparate(const PVec& v,PVal& x,PVal& y,PVal& z)
{
 iferr_scope;
 if(!v.id){x=PK(v.c.x);y=PK(v.c.y);z=PK(v.c.z);return maxon::OK;}
 const UInt32 id=AddNode(delta::material::SeparateXYZ) iferr_return;
 VectorValue(id,1,Vector(0)) iferr_return;LinkTo(v.id,v.out,id,1) iferr_return;
 x=PVal{id,0,0};y=PVal{id,1,0};z=PVal{id,2,0};
 return maxon::OK;
}
// 2D rotation in the XY plane: a*(x,y) + b*perp(x,y), perp = (0,0,1) x v = (-y,x,0).
maxon::Result<PVec> PRotate(const PVec& v,const PVal& a,const PVal& b,const PVec& add)
{
 iferr_scope;
 const PVec av=PCombine(a,a,PK(0)) iferr_return;
 PVec r=PV(kVMad,v,av,add) iferr_return;
 if(PIsK(b,0))return r;
 const PVec perp=PV(kVCross,PKV(Vector(0,0,1)),v) iferr_return;
 const PVec bv=PCombine(b,b,PK(0)) iferr_return;
 return PV(kVMad,perp,bv,r);
}
// Transforms are Vector Math, not Mapping: the object viewport Snapshot refuses
// MappingTyped (spatial projections), and scalar sockets stay linkable.
// Clamp node (Min Max) for linked operands, CPU clamp for constants.
maxon::Result<PVal> PClamp(const PVal& v,const PVal& lo,const PVal& hi)
{
 iferr_scope;
 if(!v.id && !lo.id && !hi.id)return PK(Max(lo.c,Min(hi.c,v.c)));
 const UInt32 id=AddNode(delta::material::ClampNode) iferr_return;
 Scalar(id,1,v.c) iferr_return;Scalar(id,2,lo.c) iferr_return;Scalar(id,3,hi.c) iferr_return;Word(id,4,0) iferr_return;
 if(v.id){LinkTo(v.id,v.out,id,1) iferr_return;}
 if(lo.id){LinkTo(lo.id,lo.out,id,2) iferr_return;}
 if(hi.id){LinkTo(hi.id,hi.out,id,3) iferr_return;}
 PVal r;r.id=id;return r;
}
// Map Range Smooth Step (clamped): the anti-aliased edge of a signed distance.
maxon::Result<PVal> PSmoothRange(const PVal& v,const PVal& fromMin,const PVal& fromMax,Float toMin,Float toMax)
{
 iferr_scope;
 const UInt32 id=AddNode(delta::material::MapRange) iferr_return;
 Scalar(id,1,v.c) iferr_return;Scalar(id,2,fromMin.c) iferr_return;Scalar(id,3,fromMax.c) iferr_return;
 Scalar(id,4,toMin) iferr_return;Scalar(id,5,toMax) iferr_return;Scalar(id,6,4) iferr_return;
 Word(id,7,2) iferr_return;Word(id,8,1) iferr_return;
 if(v.id){LinkTo(v.id,v.out,id,1) iferr_return;}
 if(fromMin.id){LinkTo(fromMin.id,fromMin.out,id,2) iferr_return;}
 if(fromMax.id){LinkTo(fromMax.id,fromMax.out,id,3) iferr_return;}
 PVal r;r.id=id;return r;
}
maxon::Result<Spec> PSpec(const PVal& v)
{
 iferr_scope;
 if(v.id)return Spec{v.id,v.out};
 const UInt32 id=AddNode(delta::material::Value) iferr_return;
 Scalar(id,1,v.c) iferr_return;return Spec{id,0};
}
maxon::Result<Spec> PSpecVec(const PVec& v)
{
 iferr_scope;
 const PVec node=PNodeVec(v) iferr_return;
 return Spec{node.id,node.out};
}

// One translated instance of a Pattern / Polar node (node, UV Context, triplanar axis).
static constexpr Int kPatternParams=40;
struct PatternParam { maxon::Id port; PVal v; };
struct PatternState
{
 maxon::GraphNode node,context;
 UInt32 coordinateKey=0;
 Bool polar=false,building=false;
 UInt32 shape=0,lattice=0,tiling=0,origin=0,mode=0;
 Bool invert=false;
 Float countU=5,countV=5;
 PatternParam params[kPatternParams];
 Int paramCount=0;
 // Memoised stages.
 Bool hasG=false,hasIds=false,hasLocal=false,hasShape=false,hasWhite=false,hasSplit=false,
  hasNoise=false,hasRadius=false,hasDist=false,hasMask=false,hasCenter=false,hasColor=false,hasLocalUv=false;
 PVal cosR,sinR,cellScale,offsetU,offsetV,aspect;
 Float originUv=0;
 // Cell space g (z = 0), shifted g (Brick), cell ids, pitch (centre = ids*pitch - shift).
 PVec g,gs,ids,pitch,minusPitch,shift,la,lb,local,shapeLocal,center,localUv;
 PVal t,radius,distance,mask,rr,rg,rb,noise;
 UInt32 white=0,color=0;
 // Polar stages.
 Bool hasPolarBase=false,hasSplitP=false,hasSplitD=false,hasAngle=false,hasRadial=false,hasVector=false;
 PVec p,d;
 PVal px,py,pz,dx,dy,angle,radial;
 PVec vector;
};
maxon::BaseArray<PatternState> patterns;


// Lazily read a float port: a wired supported node becomes a link, otherwise the value.
maxon::Result<PVal> PParam(Int k,const char *port,Float fallback,Float multiplier=1)
{
 iferr_scope;
 const maxon::Id key(port);
 for(Int i=0;i<patterns[k].paramCount;++i)if(patterns[k].params[i].port==key)return patterns[k].params[i].v;
 const maxon::GraphNode node=patterns[k].node,context=patterns[k].context;
 PVal v=PK(fallback*multiplier);
 const auto input=node.GetInputs().FindChild(key) iferr_return;
 if(input.IsValid())
 {
  const auto wire=ImageSource(input,&result.inputRejected) iferr_return;
  Bool linked=false;
  if(wire.IsValid())
  {
   const auto upstream=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
   const auto asset=Asset(upstream) iferr_return;
   if(NodeType(asset))
   {
    const Spec from=Visit(wire,context,2) iferr_return;
    linked=true;
    if(from.id)
    {
     v=PVal{from.id,from.type,0};
     if(multiplier!=1){v=PMul(v,PK(multiplier)) iferr_return;}
    }
    else {const Float value=Value<Float>(node,port,true,&result.inputRejected) iferr_return;v=PK(value*multiplier);} // pending/omitted source
   }
  }
  // Unwired: stored value. Foreign/unsupported source: its effective value, as Input().
  if(!linked){const Float value=Value<Float>(node,port,!wire.IsValid(),&result.inputRejected) iferr_return;v=PK(value*multiplier);}
 }
 if(patterns[k].paramCount<kPatternParams){auto& slot=patterns[k].params[patterns[k].paramCount++];slot.port=key;slot.v=v;}
 return v;
}
// Vector port: wired node, else the tag UV / UV Context (uv) or the stored vector.
maxon::Result<PVec> PVectorParam(Int k,const char *port,Bool uv)
{
 iferr_scope;
 const maxon::GraphNode node=patterns[k].node,context=patterns[k].context;
 const auto input=node.GetInputs().FindChild(maxon::Id(port)) iferr_return;
 maxon::GraphNode wire;
 if(input.IsValid()){wire=ImageSource(input,&result.inputRejected) iferr_return;}
 if(wire.IsValid())
 {
  const auto upstream=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
  const auto asset=Asset(upstream) iferr_return;
  if(!NodeType(asset))return RejectMaterialInput(&result.inputRejected,"Pattern/Polar vector input: connect a Cyclex vector node."_s);
  const Spec from=Visit(wire,context,2) iferr_return;
  if(from.id){PVec v;v.id=from.id;v.out=from.type;return v;}
 }
 if(uv){const UInt32 mapped=Coordinates(context,true) iferr_return;PVec v;v.id=mapped;return v;}
 Vector value(0);
 if(input.IsValid()){value=Value<Vector>(node,port,!wire.IsValid(),&result.inputRejected) iferr_return;}
 return PKV(value);
}
maxon::Result<Int> PatternInstance(const maxon::GraphNode& node,const maxon::GraphNode& inherited,Bool polar)
{
 iferr_scope;
 const maxon::GraphNode context=EffectiveContext(node,inherited) iferr_return;
 for(Int i=0;i<patterns.GetCount();++i)
  if(patterns[i].node==node && patterns[i].context==context && patterns[i].coordinateKey==coordinateOverride)
  {
   if(patterns[i].building)return RejectMaterialInput(&result.inputRejected,"Cycle in Pattern/Polar node inputs."_s);
   return i;
  }
 PatternState state;
 state.node=node;state.context=context;state.coordinateKey=coordinateOverride;state.polar=polar;
 if(polar)
 {
  const char *modes[]={"to_polar","to_cartesian"};
  state.mode=ImageOption(node,"mode",modes,2,&result.inputRejected) iferr_return;
 }
 else
 {
  const char *shapes[]={"circle","ring","square","capsule","hexagon","diamond","plus","stripes","grid"};
  const char *lattices[]={"grid","hex"},*tilings[]={"repeat","single","limited"},*origins[]={"center","corner"};
  state.shape=ImageOption(node,"shape",shapes,9,&result.inputRejected) iferr_return;
  state.lattice=ImageOption(node,"layout",lattices,2,&result.inputRejected) iferr_return;
  state.tiling=ImageOption(node,"tiling",tilings,3,&result.inputRejected) iferr_return;
  state.origin=ImageOption(node,"origin",origins,2,&result.inputRejected) iferr_return;
  state.invert=OptionalValue<Bool>(node,"invert",false,false,&result.inputRejected) iferr_return;
  const maxon::Int u=OptionalValue<maxon::Int>(node,"count_u",5,false,&result.inputRejected) iferr_return;
  const maxon::Int v=OptionalValue<maxon::Int>(node,"count_v",5,false,&result.inputRejected) iferr_return;
  state.countU=Float(ClampValue(u,maxon::Int(1),maxon::Int(100000)));state.countV=Float(ClampValue(v,maxon::Int(1),maxon::Int(100000)));
 }
 patterns.Append(state) iferr_return;
 return patterns.GetCount()-1;
}

// ---- Pattern Grid stages (cell units: one cell is 1 wide, Aspect high; z = 0) ----
// g = S*R*(p - origin) + offset: the vector in cells (rotation about the origin).
// A=S*cos, B=S*sin; the constant part folds into one term per axis.
maxon::Result<void> PatternG(Int k)
{
 iferr_scope;
 if(patterns[k].hasG)return maxon::OK;
 const PVec p=PVectorParam(k,"vector",true) iferr_return;
 const Float origin=patterns[k].origin==0?.5:0.0;
 const PVal scaleParam=PParam(k,"scale",10) iferr_return;
 const PVal scale=PMath(kPMax,scaleParam,PK(1e-6)) iferr_return;
 const PVal rotation=PParam(k,"rotation",0,PI/180) iferr_return;
 const PVal offsetU=PParam(k,"offset_u",0) iferr_return;
 const PVal offsetV=PParam(k,"offset_v",0) iferr_return;
 const PVal c=PMath(kPCos,rotation) iferr_return;
 const PVal n=PMath(kPSin,rotation) iferr_return;
 const PVal a=PMul(scale,c) iferr_return;
 const PVal b=PMul(scale,n) iferr_return;
 // kx = offsetU - (A-B)*origin, ky = offsetV - (A+B)*origin.
 const PVal diff=PSub(a,b) iferr_return;
 const PVal sum=PAdd(a,b) iferr_return;
 const PVal kx=PMad(diff,PK(-origin),offsetU) iferr_return;
 const PVal ky=PMad(sum,PK(-origin),offsetV) iferr_return;
 const PVec shift=PCombine(kx,ky,PK(0)) iferr_return;
 // (A x - B y + kx, B x + A y + ky, 0): the input z is dropped.
 const PVec g=PRotate(p,a,b,shift) iferr_return;
 auto& s=patterns[k];
 s.cosR=c;s.sinR=n;s.cellScale=scale;s.offsetU=offsetU;s.offsetV=offsetV;s.originUv=origin;
 s.g=g;s.hasG=true;
 return maxon::OK;
}
maxon::Result<PVal> PatternAspect(Int k)
{
 iferr_scope;
 if(patterns[k].aspect.id || patterns[k].aspect.c>0)return patterns[k].aspect;
 const PVal aspect=PParam(k,"aspect",1) iferr_return;
 const PVal safe=PMath(kPMax,aspect,PK(.01)) iferr_return;
 patterns[k].aspect=safe;
 return safe;
}
// Limited tiling: round(q + half), clamped to 0..count-1, minus half (z stays 0).
maxon::Result<PVec> PLimitedRound(const PVec& q,const Vector& half,const Vector& last)
{
 iferr_scope;
 const PVec shifted=PV(kVAdd,q,PKV(half)) iferr_return;
 const PVec r=PV(kVRound,shifted) iferr_return;
 const PVec lo=PV(kVMax,r,PKV(Vector(0))) iferr_return;
 const PVec hi=PV(kVMin,lo,PKV(last)) iferr_return;
 return PV(kVSub,hi,PKV(half));
}
// Exact cell ids (integers or halves) for hashing, and the lattice cell of every point.
maxon::Result<void> PatternIds(Int k)
{
 iferr_scope;
 if(patterns[k].hasIds)return maxon::OK;
 PatternG(k) iferr_return;
 const PVec g=patterns[k].g;
 const Bool limited=patterns[k].tiling==2;
 const Float countU=patterns[k].countU,countV=patterns[k].countV;
 PVec ids=PKV(Vector(0)),gs=g,pitch=PKV(Vector(1,1,0)),minusPitch=PKV(Vector(-1,-1,0)),shift=PKV(Vector(0)),la,lb;
 PVal t;
 if(patterns[k].tiling==1) {}
 else if(patterns[k].lattice==0)
 {
  // Grid / Brick: row r = round(gy/aspect), column = round(gx - r*Row Offset).
  const PVal aspect=PatternAspect(k) iferr_return;
  const PVal inverse=PMath(kPDiv,PK(1),aspect) iferr_return;
  const PVal minusAspect=PMul(aspect,PK(-1)) iferr_return;
  pitch=PCombine(PK(1),aspect,PK(0)) iferr_return;
  minusPitch=PCombine(PK(-1),minusAspect,PK(0)) iferr_return;
  const PVec toCells=PCombine(PK(1),inverse,PK(0)) iferr_return;
  const PVal rowOffset=PParam(k,"row_offset",0) iferr_return;
  if(!PIsK(rowOffset,0))
  {
   // (0,row,0) x (0,0,-Row Offset) = (-row*Row Offset,0,0).
   const PVec onlyRow=PCombine(PK(0),inverse,PK(0)) iferr_return;
   const PVec y=PV(kVMul,g,onlyRow) iferr_return;
   PVec row;
   if(limited){row=PLimitedRound(y,Vector(0,(countV-1)*.5,0),Vector(0,countV-1,0)) iferr_return;}
   else {row=PV(kVRound,y) iferr_return;}
   const PVal minusOffset=PMul(rowOffset,PK(-1)) iferr_return;
   const PVec axis=PCombine(PK(0),PK(0),minusOffset) iferr_return;
   shift=PV(kVCross,row,axis) iferr_return;
   gs=PV(kVAdd,g,shift) iferr_return;
  }
  const PVec q=PV(kVMul,gs,toCells) iferr_return;
  if(limited){ids=PLimitedRound(q,Vector((countU-1)*.5,(countV-1)*.5,0),Vector(countU-1,countV-1,0)) iferr_return;}
  else {ids=PV(kVRound,q) iferr_return;}
 }
 else
 {
  // Hexagonal: two staggered rectangular lattices; the nearer centre owns the point
  // (its Voronoi cell is the hexagon). Rows are Aspect*sqrt(3)/2 apart; ids are
  // (column, row) with lattice B at +0.5, centre = ids*(1, 2h).
  const PVal aspect=PatternAspect(k) iferr_return;
  const PVal h=PMul(aspect,PK(.8660254037844386)) iferr_return;
  const PVal h2=PMul(h,PK(2)) iferr_return;
  const PVal invH2=PMath(kPDiv,PK(1),h2) iferr_return;
  const PVal minusH2=PMul(h2,PK(-1)) iferr_return;
  pitch=PCombine(PK(1),h2,PK(0)) iferr_return;
  minusPitch=PCombine(PK(-1),minusH2,PK(0)) iferr_return;
  const PVec toCells=PCombine(PK(1),invH2,PK(0)) iferr_return;
  const PVec qa=PV(kVMul,g,toCells) iferr_return;
  const PVec ra=PV(kVRound,qa) iferr_return;
  la=PV(kVMad,ra,minusPitch,g) iferr_return;
  const PVec half=PCombine(PK(.5),h,PK(0)) iferr_return;
  const PVec gb=PV(kVSub,g,half) iferr_return;
  const PVec qb=PV(kVMul,gb,toCells) iferr_return;
  const PVec rb=PV(kVRound,qb) iferr_return;
  lb=PV(kVMad,rb,minusPitch,gb) iferr_return;
  const PVal dA=PVS(kVDot,la,la) iferr_return; // squared distances
  const PVal dB=PVS(kVDot,lb,lb) iferr_return;
  t=PMath(kPLess,dB,dA) iferr_return; // 1: lattice B
  const PVec idB=PV(kVAdd,rb,PKV(Vector(.5,.5,0))) iferr_return;
  const PVec step=PV(kVSub,idB,ra) iferr_return;
  const PVec moved=PV(kVScale,step,PVec(),PVec(),t) iferr_return;
  ids=PV(kVAdd,ra,moved) iferr_return;
 }
 auto& s=patterns[k];
 s.ids=ids;s.gs=gs;s.pitch=pitch;s.minusPitch=minusPitch;s.shift=shift;s.la=la;s.lb=lb;s.t=t;s.hasIds=true;
 return maxon::OK;
}
// Point relative to its cell centre (cell units).
maxon::Result<void> PatternLocal(Int k)
{
 iferr_scope;
 if(patterns[k].hasLocal)return maxon::OK;
 PatternIds(k) iferr_return;
 const auto& s=patterns[k];
 PVec local=s.g;
 if(s.tiling==1) {}
 else if(s.lattice==0){local=PV(kVMad,s.ids,s.minusPitch,s.gs) iferr_return;}
 else
 {
  const PVec la=s.la,lb=s.lb;const PVal t=s.t;
  const PVec step=PV(kVSub,lb,la) iferr_return;
  const PVec moved=PV(kVScale,step,PVec(),PVec(),t) iferr_return;
  local=PV(kVAdd,la,moved) iferr_return;
 }
 patterns[k].local=local;patterns[k].hasLocal=true;
 return maxon::OK;
}
// Local point in the shape frame (Shape Rotation); round shapes skip the rotation.
maxon::Result<void> PatternShapeLocal(Int k)
{
 iferr_scope;
 if(patterns[k].hasShape)return maxon::OK;
 PatternLocal(k) iferr_return;
 PVec local=patterns[k].local;
 if(patterns[k].shape!=0 && patterns[k].shape!=1)
 {
  // Rotating the shape by +angle rotates its local frame by -angle.
  const PVal angle=PParam(k,"shape_rotation",0,-PI/180) iferr_return;
  if(!PIsK(angle,0))
  {
   const PVal c=PMath(kPCos,angle) iferr_return;
   const PVal n=PMath(kPSin,angle) iferr_return;
   local=PRotate(local,c,n,PKV(Vector(0))) iferr_return;
  }
 }
 patterns[k].shapeLocal=local;patterns[k].hasShape=true;
 return maxon::OK;
}
// White Noise (3D) on (column, row, Seed): Value and three independent channels.
maxon::Result<void> PatternWhite(Int k)
{
 iferr_scope;
 if(patterns[k].hasWhite)return maxon::OK;
 PatternIds(k) iferr_return;
 const PVal seed=PParam(k,"seed",0) iferr_return;
 const PVec seedVec=PCombine(PK(0),PK(0),seed) iferr_return;
 const PVec ids=PV(kVAdd,patterns[k].ids,seedVec) iferr_return;
 const PVec v=PNodeVec(ids) iferr_return;
 const UInt32 white=AddNode(delta::material::WhiteNoiseTexture) iferr_return;
 VectorValue(white,1,Vector(0)) iferr_return;Scalar(white,2,0) iferr_return;Word(white,3,2) iferr_return;
 LinkTo(v.id,v.out,white,1) iferr_return;
 patterns[k].white=white;patterns[k].hasWhite=true;
 return maxon::OK;
}
maxon::Result<void> PatternSplit(Int k)
{
 iferr_scope;
 if(patterns[k].hasSplit)return maxon::OK;
 PatternWhite(k) iferr_return;
 const UInt32 split=AddNode(delta::material::SeparateColor) iferr_return;
 VectorValue(split,1,Vector(0),delta::material::Color3) iferr_return;Word(split,2,0) iferr_return;
 LinkTo(patterns[k].white,1,split,1) iferr_return;
 auto& s=patterns[k];
 s.rr=PVal{split,0,0};s.rg=PVal{split,1,0};s.rb=PVal{split,2,0};s.hasSplit=true;
 return maxon::OK;
}
// Cell centre in the input vector space: the inverse of PatternG,
// p = origin + R^-1*(g - offset)/S.
maxon::Result<void> PatternCenter(Int k)
{
 iferr_scope;
 if(patterns[k].hasCenter)return maxon::OK;
 PatternIds(k) iferr_return;
 const auto& s=patterns[k];
 const PVec ids=s.ids,pitch=s.pitch,shift=s.shift;
 const PVal offsetU=s.offsetU,offsetV=s.offsetV,cosR=s.cosR,sinR=s.sinR,cellScale=s.cellScale;
 const Float originUv=s.originUv;
 const PVec cells=PV(kVMul,ids,pitch) iferr_return;
 const PVec g=PV(kVSub,cells,shift) iferr_return;
 const PVal minusU=PMul(offsetU,PK(-1)) iferr_return;
 const PVal minusV=PMul(offsetV,PK(-1)) iferr_return;
 const PVec minusOffset=PCombine(minusU,minusV,PK(0)) iferr_return;
 const PVec w=PV(kVAdd,g,minusOffset) iferr_return;
 // R^-1/S: a = cos/S, b = -sin/S in PRotate's (a v + b perp v).
 const PVal inverse=PMath(kPDiv,PK(1),cellScale) iferr_return;
 const PVal c=PMul(cosR,inverse) iferr_return;
 const PVal n=PMul(sinR,inverse) iferr_return;
 const PVal minusN=PMul(n,PK(-1)) iferr_return;
 const PVec center=PRotate(w,c,minusN,PKV(Vector(originUv,originUv,0))) iferr_return;
 patterns[k].center=center;patterns[k].hasCenter=true;
 return maxon::OK;
}
// Noise Texture (4D, W = Evolution) at the cell centre: per-cell size modulation.
maxon::Result<void> PatternNoise(Int k)
{
 iferr_scope;
 if(patterns[k].hasNoise)return maxon::OK;
 const PVal amount=PParam(k,"noise_amount",0) iferr_return;
 PVal factor=PK(1);
 if(PLinked(amount) || amount.c!=0)
 {
  PatternCenter(k) iferr_return;
  const PVal scale=PParam(k,"noise_scale",2) iferr_return;
  const PVal evolution=PParam(k,"noise_evolution",0) iferr_return;
  const UInt32 noise=AddNode(delta::material::NoiseTexture) iferr_return;
  const Float n[]={0,Max(scale.c,0.0),2,.5,2,0};
  VectorValue(noise,1,Vector(0)) iferr_return;
  for(UInt32 socket=2;socket<=6;++socket){Scalar(noise,socket,n[socket-1]) iferr_return;}
  Word(noise,7,1) iferr_return;Word(noise,8,3) iferr_return;Word(noise,9,0) iferr_return;
  Scalar(noise,10,evolution.c) iferr_return;Scalar(noise,11,0) iferr_return;Scalar(noise,12,1) iferr_return;
  const PVec center=PNodeVec(patterns[k].center) iferr_return; // Single tiling: a constant centre
  LinkTo(center.id,center.out,noise,1) iferr_return;
  if(scale.id){LinkTo(scale.id,scale.out,noise,2) iferr_return;}
  if(evolution.id){LinkTo(evolution.id,evolution.out,noise,10) iferr_return;}
  // 1 + Amount*(2*Fac-1), not below 0.
  const PVal centred=PMad(PVal{noise,0,0},PK(2),PK(-1)) iferr_return;
  const PVal scaled=PMad(centred,amount,PK(1)) iferr_return;
  factor=PMath(kPMax,scaled,PK(0)) iferr_return;
 }
 patterns[k].noise=factor;patterns[k].hasNoise=true;
 return maxon::OK;
}
// Shape half size: Size/2, Size Jitter per cell, noise.
maxon::Result<void> PatternRadius(Int k)
{
 iferr_scope;
 if(patterns[k].hasRadius)return maxon::OK;
 const PVal size=PParam(k,"size",.7) iferr_return;
 PVal r=PMul(size,PK(.5)) iferr_return;
 const PVal jitter=PParam(k,"size_jitter",0) iferr_return;
 if(PLinked(jitter) || jitter.c!=0)
 {
  PatternSplit(k) iferr_return;
  const PVal minus=PMul(jitter,PK(-1)) iferr_return;
  const PVal factor=PMad(patterns[k].rr,minus,PK(1)) iferr_return;
  r=PMul(r,factor) iferr_return;
 }
 PatternNoise(k) iferr_return;
 const PVal noise=patterns[k].noise;
 if(PLinked(noise)){r=PMul(r,noise) iferr_return;}
 patterns[k].radius=r;patterns[k].hasRadius=true;
 return maxon::OK;
}
// Signed distance to the shape edge in cell units (negative inside).
maxon::Result<void> PatternDistance(Int k)
{
 iferr_scope;
 if(patterns[k].hasDist)return maxon::OK;
 PatternShapeLocal(k) iferr_return;
 PatternRadius(k) iferr_return;
 const PVec local=patterns[k].shapeLocal;const PVal r=patterns[k].radius;
 const UInt32 shape=patterns[k].shape;
 const auto halfThickness=[&]()->maxon::Result<PVal>{iferr_scope;const PVal t=PParam(k,"thickness",.1) iferr_return;return PMul(t,PK(.5));};
 const auto halfWidth=[&]()->maxon::Result<PVal>{iferr_scope;const PVal a=PParam(k,"shape_aspect",1) iferr_return;const PVal p=PMath(kPMax,a,PK(0)) iferr_return;return PMul(r,p);};
 PVal d;
 if(shape==0 || shape==1)
 {
  const PVal length=PVS(kVLength,local) iferr_return;
  d=PSub(length,r) iferr_return;
  if(shape==1)
  {
   const PVal t=halfThickness() iferr_return;
   const PVal a=PMath(kPAbs,d) iferr_return;
   d=PSub(a,t) iferr_return;
  }
 }
 else
 {
  const PVec a=PV(kVAbs,local) iferr_return; // (|x|,|y|,0)
  if(shape==2)
  {
   // Rounded rectangle (exact box SDF with corner radius Roundness*min(half extents)).
   const PVal hx=halfWidth() iferr_return;
   const PVal roundness=PParam(k,"roundness",0) iferr_return;
   const PVal unit=PClamp(roundness,PK(0),PK(1)) iferr_return;
   const PVal smallExtent=PMath(kPMin,hx,r) iferr_return;
   const PVal rr=PMul(unit,smallExtent) iferr_return;
   const PVal ex=PSub(hx,rr) iferr_return;
   const PVal ey=PSub(r,rr) iferr_return;
   const PVec extent=PCombine(ex,ey,PK(0)) iferr_return;
   const PVec q=PV(kVSub,a,extent) iferr_return;
   const PVec positive=PV(kVMax,q,PKV(Vector(0))) iferr_return;
   const PVal outside=PVS(kVLength,positive) iferr_return;
   PVal qx,qy,qz;PSeparate(q,qx,qy,qz) iferr_return;
   const PVal m=PMath(kPMax,qx,qy) iferr_return;
   const PVal inside=PMath(kPMin,m,PK(0)) iferr_return;
   const PVal sum=PAdd(outside,inside) iferr_return;
   d=PSub(sum,rr) iferr_return;
  }
  else if(shape==3)
  {
   // Capsule along the shape X axis: segment of half length max(hx-r,0), radius r.
   const PVal hx=halfWidth() iferr_return;
   const PVal span=PSub(hx,r) iferr_return;
   const PVal half=PMath(kPMax,span,PK(0)) iferr_return;
   const PVec segment=PCombine(half,PK(0),PK(0)) iferr_return;
   const PVec along=PV(kVSub,a,segment) iferr_return;
   const PVec clamped=PV(kVMax,along,PKV(Vector(0))) iferr_return;
   const PVal length=PVS(kVLength,clamped) iferr_return;
   d=PSub(length,r) iferr_return;
  }
  else if(shape==4)
  {
   // Pointy-top hexagon, inradius r: tiles the hexagonal layout at Size 1.
   const PVal slant=PVS(kVDot,a,PKV(Vector(.5,.8660254037844386,0))) iferr_return;
   PVal ax,ay,az;PSeparate(a,ax,ay,az) iferr_return;
   const PVal m=PMath(kPMax,slant,ax) iferr_return;
   d=PSub(m,r) iferr_return;
  }
  else if(shape==5)
  {
   // Diamond with half diagonals hx, r (distance scaled to the edge normal).
   const PVal hx=halfWidth() iferr_return;
   const PVal safeX=PMath(kPMax,hx,PK(1e-6)) iferr_return;
   const PVal safeY=PMath(kPMax,r,PK(1e-6)) iferr_return;
   const PVal invX=PMath(kPDiv,PK(1),safeX) iferr_return;
   const PVal invY=PMath(kPDiv,PK(1),safeY) iferr_return;
   const PVec inv=PCombine(invX,invY,PK(0)) iferr_return;
   const PVal sum=PVS(kVDot,a,inv) iferr_return;
   const PVal e=PSub(sum,PK(1)) iferr_return;
   const PVal product=PMul(safeX,safeY) iferr_return;
   const PVal norm=PLength(safeX,safeY) iferr_return;
   const PVal scale=PMath(kPDiv,product,norm) iferr_return;
   d=PMul(e,scale) iferr_return;
  }
  else
  {
   PVal ax,ay,az;PSeparate(a,ax,ay,az) iferr_return;
   const PVal t=halfThickness() iferr_return;
   if(shape==6)
   {
    // Plus: two bars of half length r and width Thickness.
    const PVal a1=PSub(ax,r) iferr_return;
    const PVal b1=PSub(ay,t) iferr_return;
    const PVal d1=PMath(kPMax,a1,b1) iferr_return;
    const PVal a2=PSub(ax,t) iferr_return;
    const PVal b2=PSub(ay,r) iferr_return;
    const PVal d2=PMath(kPMax,a2,b2) iferr_return;
    d=PMath(kPMin,d1,d2) iferr_return;
   }
   else if(shape==7){d=PSub(ay,t) iferr_return;} // one line per row, along the shape X axis
   else
   {
    const PVal m=PMath(kPMin,ax,ay) iferr_return;
    d=PSub(m,t) iferr_return; // grid lines through the cell centres
   }
  }
 }
 patterns[k].distance=d;patterns[k].hasDist=true;
 return maxon::OK;
}
maxon::Result<void> PatternMask(Int k)
{
 iferr_scope;
 if(patterns[k].hasMask)return maxon::OK;
 PatternDistance(k) iferr_return;
 const PVal softness=PParam(k,"softness",.02) iferr_return;
 const PVal positive=PMath(kPMax,softness,PK(0)) iferr_return;
 const PVal half=PMul(positive,PK(.5)) iferr_return;
 const PVal minus=PMul(half,PK(-1)) iferr_return;
 PVal mask=PSmoothRange(patterns[k].distance,minus,half,1,0) iferr_return;
 const PVal density=PParam(k,"density",1) iferr_return;
 if(PLinked(density) || density.c<1)
 {
  PatternSplit(k) iferr_return;
  const PVal keep=PMath(kPLess,patterns[k].rb,density) iferr_return;
  mask=PMul(mask,keep) iferr_return;
 }
 const PVal valueJitter=PParam(k,"value_jitter",0) iferr_return;
 if(PLinked(valueJitter) || valueJitter.c!=0)
 {
  PatternSplit(k) iferr_return;
  const PVal minusJitter=PMul(valueJitter,PK(-1)) iferr_return;
  const PVal factor=PMad(patterns[k].rg,minusJitter,PK(1)) iferr_return;
  mask=PMul(mask,factor) iferr_return;
 }
 if(patterns[k].tiling==2 && patterns[k].lattice==1)
 {
  // Hexagonal Limited: keep whole cells whose centre lies in Count U x Count V
  // (|column| < Count U/2, |2*row| < Count V/2).
  const PVec size=PV(kVAbs,patterns[k].ids) iferr_return;
  const PVec scaled=PV(kVMul,size,PKV(Vector(2/patterns[k].countU,4/patterns[k].countV,0))) iferr_return;
  PVal x,y,z;PSeparate(scaled,x,y,z) iferr_return;
  const PVal m=PMath(kPMax,x,y) iferr_return;
  const PVal inside=PMath(kPLess,m,PK(1)) iferr_return;
  mask=PMul(mask,inside) iferr_return;
 }
 if(patterns[k].invert){mask=PSub(PK(1),mask) iferr_return;}
 patterns[k].mask=mask;patterns[k].hasMask=true;
 return maxon::OK;
}
maxon::Result<void> PatternColor(Int k)
{
 iferr_scope;
 if(patterns[k].hasColor)return maxon::OK;
 PatternMask(k) iferr_return;
 namespace m=delta::material;
 const maxon::GraphNode node=patterns[k].node,context=patterns[k].context;
 const PVal mask=patterns[k].mask;
 const UInt32 mix=AddNode(m::MixColor) iferr_return;
 const auto background=OptionalValue<maxon::Color>(node,"background",maxon::Color(0),true,&result.inputRejected) iferr_return;
 const auto foreground=OptionalValue<maxon::Color>(node,"shape_color",maxon::Color(1),true,&result.inputRejected) iferr_return;
 Scalar(mix,1,mask.id?0:ClampValue(mask.c,0.0,1.0)) iferr_return;
 VectorValue(mix,2,Vector(background.r,background.g,background.b),m::Color3) iferr_return;
 VectorValue(mix,3,Vector(foreground.r,foreground.g,foreground.b),m::Color3) iferr_return;
 if(mask.id){LinkTo(mask.id,mask.out,mix,1) iferr_return;}
 Input(node,"background",mix,2,m::Color3,1,context) iferr_return;
 Input(node,"shape_color",mix,3,m::Color3,1,context) iferr_return;
 patterns[k].color=mix;patterns[k].hasColor=true;
 return maxon::OK;
}
maxon::Result<void> PatternLocalUv(Int k)
{
 iferr_scope;
 if(patterns[k].hasLocalUv)return maxon::OK;
 PatternLocal(k) iferr_return;
 // 0..1 across a cell; cells are Aspect tall (hexagonal: 2/sqrt(3) row heights).
 PVal height=PK(1);
 if(patterns[k].tiling!=1){height=PatternAspect(k) iferr_return;}
 const PVal inverse=PMath(kPDiv,PK(1),height) iferr_return;
 const PVec toUv=PCombine(PK(1),inverse,PK(0)) iferr_return;
 const PVec uv=PV(kVMad,patterns[k].local,toUv,PKV(Vector(.5,.5,0))) iferr_return;
 patterns[k].localUv=uv;patterns[k].hasLocalUv=true;
 return maxon::OK;
}
maxon::Result<Spec> VisitPattern(const maxon::GraphNode& node,const maxon::Id& outputId,const maxon::GraphNode& inherited,UInt32 role)
{
 iferr_scope;
 (void)role;
 const char *outputs[]={"color","mask","distance","cell_random","cell_color","cell_center","local_uv"};
 Int output=-1;
 for(Int i=0;i<7;++i)if(outputId==maxon::Id(outputs[i]))output=i;
 if(output<0)return RejectMaterialInput(&result.inputRejected,"Unsupported Pattern Grid output."_s);
 const Int k=PatternInstance(node,inherited,false) iferr_return;
 patterns[k].building=true;
 finally{if(k<patterns.GetCount())patterns[k].building=false;};
 Spec spec;
 switch(output)
 {
  case 0:{PatternColor(k) iferr_return;spec=Spec{patterns[k].color,0};break;}
  case 1:{PatternMask(k) iferr_return;spec=PSpec(patterns[k].mask) iferr_return;break;}
  case 2:{PatternDistance(k) iferr_return;spec=PSpec(patterns[k].distance) iferr_return;break;}
  case 3:{PatternWhite(k) iferr_return;spec=Spec{patterns[k].white,0};break;}
  case 4:{PatternWhite(k) iferr_return;spec=Spec{patterns[k].white,1};break;}
  case 5:{PatternCenter(k) iferr_return;spec=PSpecVec(patterns[k].center) iferr_return;break;}
  default:{PatternLocalUv(k) iferr_return;spec=PSpecVec(patterns[k].localUv) iferr_return;break;}
 }
 if(result.pendingImages)return Spec{};
 return spec;
}

// ---- Polar Coordinates ----
// To Polar: U = fract(angle*Repeat/2pi + Rotation/360 + Twist*radius), V = radius*Radius Scale.
// To Cartesian: the inverse, around Center. Z passes through.
maxon::Result<void> PolarBase(Int k)
{
 iferr_scope;
 if(patterns[k].hasPolarBase)return maxon::OK;
 const PVec p=PVectorParam(k,"vector",true) iferr_return;
 PVec d;
 // To Polar: d = (x - cx, y - cy, 0). To Cartesian reads Center only where it is
 // used (PolarVector): a wired Center must not leave unreachable nodes.
 if(patterns[k].mode==0)
 {
  const PVec center=PVectorParam(k,"center",false) iferr_return;
  const PVec minusCenter=PV(kVMul,center,PKV(Vector(-1,-1,0))) iferr_return;
  d=PV(kVMad,p,PKV(Vector(1,1,0)),minusCenter) iferr_return;
 }
 auto& s=patterns[k];
 s.p=p;s.d=d;s.hasPolarBase=true;
 return maxon::OK;
}
maxon::Result<void> PolarSplitP(Int k)
{
 iferr_scope;
 if(patterns[k].hasSplitP)return maxon::OK;
 PolarBase(k) iferr_return;
 PVal x,y,z;PSeparate(patterns[k].p,x,y,z) iferr_return;
 auto& s=patterns[k];
 s.px=x;s.py=y;s.pz=z;s.hasSplitP=true;
 return maxon::OK;
}
maxon::Result<void> PolarSplitD(Int k)
{
 iferr_scope;
 if(patterns[k].hasSplitD)return maxon::OK;
 PolarBase(k) iferr_return;
 PVal x,y,z;PSeparate(patterns[k].d,x,y,z) iferr_return;
 auto& s=patterns[k];
 s.dx=x;s.dy=y;s.hasSplitD=true;
 return maxon::OK;
}
// To Polar: unscaled radius. To Cartesian: radius = V / Radius Scale.
maxon::Result<void> PolarRadial(Int k)
{
 iferr_scope;
 if(patterns[k].hasRadial)return maxon::OK;
 PolarBase(k) iferr_return;
 PVal radial;
 if(patterns[k].mode==0){radial=PVS(kVLength,patterns[k].d) iferr_return;}
 else
 {
  PolarSplitP(k) iferr_return;
  const PVal scale=PParam(k,"radius_scale",1) iferr_return;
  radial=PMath(kPDiv,patterns[k].py,scale) iferr_return;
 }
 patterns[k].radial=radial;patterns[k].hasRadial=true;
 return maxon::OK;
}
maxon::Result<void> PolarAngle(Int k)
{
 iferr_scope;
 if(patterns[k].hasAngle)return maxon::OK;
 PolarBase(k) iferr_return;
 const PVal repeat=PParam(k,"repeat",1) iferr_return;
 const PVal rotation=PParam(k,"rotation",0,1.0/360.0) iferr_return;
 const PVal twist=PParam(k,"twist",0) iferr_return;
 const Bool twisted=PLinked(twist) || twist.c!=0;
 PVal angle;
 if(patterns[k].mode==0)
 {
  PolarSplitD(k) iferr_return;
  const PVal a=PMath(kPAtan2,patterns[k].dy,patterns[k].dx) iferr_return;
  const PVal turns=PMath(kPDiv,repeat,PK(2*PI)) iferr_return;
  PVal u=PMad(a,turns,rotation) iferr_return;
  if(twisted){PolarRadial(k) iferr_return;u=PMad(patterns[k].radial,twist,u) iferr_return;}
  angle=PMath(kPFract,u) iferr_return;
 }
 else
 {
  // Radians around Center: (U - Rotation/360 - Twist*radius) * 2pi / Repeat.
  PolarSplitP(k) iferr_return;
  PVal u=PSub(patterns[k].px,rotation) iferr_return;
  if(twisted)
  {
   PolarRadial(k) iferr_return;
   const PVal minus=PMul(twist,PK(-1)) iferr_return;
   u=PMad(patterns[k].radial,minus,u) iferr_return;
  }
  const PVal step=PMath(kPDiv,PK(2*PI),repeat) iferr_return;
  angle=PMul(u,step) iferr_return;
 }
 patterns[k].angle=angle;patterns[k].hasAngle=true;
 return maxon::OK;
}
maxon::Result<void> PolarVector(Int k)
{
 iferr_scope;
 if(patterns[k].hasVector)return maxon::OK;
 PolarAngle(k) iferr_return;
 PolarRadial(k) iferr_return;
 PolarSplitP(k) iferr_return;
 const PVal angle=patterns[k].angle,radial=patterns[k].radial,pz=patterns[k].pz;
 PVec v;
 if(patterns[k].mode==0)
 {
  const PVal scale=PParam(k,"radius_scale",1) iferr_return;
  const PVal radius=PMul(radial,scale) iferr_return;
  v=PCombine(angle,radius,pz) iferr_return;
 }
 else
 {
  // Center + radius*(cos, sin, 0), z passes through.
  const PVec center=PVectorParam(k,"center",false) iferr_return;
  const PVal c=PMath(kPCos,angle) iferr_return;
  const PVal n=PMath(kPSin,angle) iferr_return;
  const PVec direction=PCombine(c,n,pz) iferr_return;
  const PVec flat=PCombine(radial,radial,PK(1)) iferr_return;
  const PVec centerXY=PV(kVMul,center,PKV(Vector(1,1,0))) iferr_return;
  v=PV(kVMad,direction,flat,centerXY) iferr_return;
 }
 patterns[k].vector=v;patterns[k].hasVector=true;
 return maxon::OK;
}
maxon::Result<Spec> VisitPolar(const maxon::GraphNode& node,const maxon::Id& outputId,const maxon::GraphNode& inherited,UInt32 role)
{
 iferr_scope;
 (void)role;
 Int output=-1;
 if(outputId==maxon::Id("out_vector"))output=0;
 else if(outputId==maxon::Id("angle"))output=1;
 else if(outputId==maxon::Id("radius"))output=2;
 else return RejectMaterialInput(&result.inputRejected,"Unsupported Polar Coordinates output."_s);
 const Int k=PatternInstance(node,inherited,true) iferr_return;
 patterns[k].building=true;
 finally{if(k<patterns.GetCount())patterns[k].building=false;};
 Spec spec;
 if(output==0){PolarVector(k) iferr_return;spec=PSpecVec(patterns[k].vector) iferr_return;}
 else if(patterns[k].mode==0)
 {
  // Angle 0..1 (with Repeat/Rotation/Twist) and the scaled radius.
  if(output==1){PolarAngle(k) iferr_return;spec=PSpec(patterns[k].angle) iferr_return;}
  else
  {
   PolarRadial(k) iferr_return;
   const PVal scale=PParam(k,"radius_scale",1) iferr_return;
   const PVal radius=PMul(patterns[k].radial,scale) iferr_return;
   spec=PSpec(radius) iferr_return;
  }
 }
 else
 {
  // To Cartesian: the polar inputs it reads (U angle, V radius).
  PolarSplitP(k) iferr_return;
  spec=PSpec(output==1?patterns[k].px:patterns[k].py) iferr_return;
 }
 if(result.pendingImages)return Spec{};
 return spec;
}
