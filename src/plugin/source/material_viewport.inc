// SPDX-License-Identifier: GPL-3.0-or-later
// Viewport lifecycle adapted from Maxon SDK2026.3 example.nodes/source/space/
// {nodespaceviewportmaterial,viewporttextureprovider}_impl.cpp.
// Copyright MAXON Computer GmbH. SDK example Apache-2.0 attribution applies.
// Pixel decoding/profile conversion: ready example.image / ImageTexture API.
// No document mutation, hidden materials, render session or new Cycles node.
namespace viewport39
{
namespace View = maxon::NODESPACE::EXCHANGE::BUNDLE::VIEWPORTMATERIAL;
namespace Wire = delta::material;
using Sample = maxon::nodes::SampleFloat32;
const maxon::Id kPlan("org.cinecycles.viewport.snapshot");
const maxon::Id kNodes("nodes"), kParams("params"), kLinks("links");
const maxon::Id kType("type"), kRoot("root"), kSocket("socket"), kOutput("output"), kRamp("ramp");
const maxon::Id kFallback("fallback"), kDynamic("dynamic"), kCount("count");
const maxon::Id kUrl("url"), kSpace("colorspace"), kFilter("filter"), kExtension("extension"), kAlpha("alpha");
const maxon::Id kOperation("operation"), kFactor("factor");
const maxon::Id kPresentedFallback("presentedfallback"), kScalar("scalar");
const maxon::Id kNodePreview("org.cinecycles.nodepreview"), kNodePreviewChannel("org.cinecycles.nodepreview.color");

static Sample Pixel(const Vector& v, Float a=1)
{
	return Sample(Float32(v.x), Float32(v.y), Float32(v.z), Float32(a));
}
static Vector SampleRgb(const Sample& s) { return Vector(s.x,s.y,s.z); }
static Float Grey(const Sample& s) { return .2126*s.x+.7152*s.y+.0722*s.z; }
static Float Unit(Float v) { return Max(0.0,Min(1.0,v)); }
static Sample Blend(const Sample& a,const Sample& b,Float t)
{
	return Sample(Float32(a.x+(b.x-a.x)*t),Float32(a.y+(b.y-a.y)*t),
		Float32(a.z+(b.z-a.z)*t),Float32(a.w+(b.w-a.w)*t));
}
// M10: CPU port of pinned Cycles svm_math (kernel/svm/math_util.h, util/math_base.h).
// Word = native NodeMathType order. Previews/viewport only; IPR uses ccl::MathNode.
static Float CyclesMath(UInt32 type,Float a,Float b,Float c)
{
	const auto safeDivide=[](Float x,Float y)->Float{return y!=0?x/y:0;};
	const auto fract=[](Float x)->Float{return x-Floor(x);};
	const auto smoothMin=[](Float x,Float y,Float k)->Float{if(k!=0){const Float h=Max(k-Abs(x-y),0.0)/k;return Min(x,y)-h*h*h*k*(1.0/6.0);}return Min(x,y);};
	const auto sign=[](Float x)->Float{return x==0?0:(x<0?-1:1);};
	switch(type)
	{
		case 0:return a+b; case 1:return a-b; case 2:return a*b; case 3:return safeDivide(a,b);
		case 4:return Sin(a); case 5:return Cos(a); case 6:return Tan(a);
		case 7:return ASin(Max(-1.0,Min(1.0,a))); case 8:return ACos(Max(-1.0,Min(1.0,a))); case 9:return ATan(a);
		case 10:{if(a<0 && b!=Float(Int(b)))return 0;if(b==0)return 1;if(a==0)return 0;return Pow(a,b);}
		case 11:return (a<=0 || b<=0)?0:safeDivide(Ln(a),Ln(b));
		case 12:return Min(a,b); case 13:return Max(a,b); case 14:return Floor(a+.5);
		case 15:return a<b?1:0; case 16:return a>b?1:0;
		case 17:return b!=0?std::fmod(a,b):0; case 18:return Abs(a);
		case 19:return (a==0 && b==0)?0:std::atan2(a,b);
		case 20:return Floor(a); case 21:return Ceil(a); case 22:return a-Floor(a);
		case 23:return a>0?Sqrt(a):0; case 24:return a>0?1/Sqrt(a):0; case 25:return sign(a); case 26:return Exp(a);
		case 27:return a*(PI/180); case 28:return a*(180/PI);
		case 29:return std::sinh(a); case 30:return std::cosh(a); case 31:return std::tanh(a);
		case 32:return a>=0?Floor(a):Ceil(a);
		case 33:return Floor(safeDivide(a,b))*b;
		case 34:{const Float range=b-c;return range!=0?a-range*Floor((a-c)/range):c;}
		case 35:return (a==b || Abs(a-b)<=Max(c,Float(std::numeric_limits<float>::epsilon())))?1:0;
		case 36:return a*b+c;
		case 37:return b!=0?Abs(fract((a-b)/(b*2))*b*2-b):0;
		case 38:return smoothMin(a,b,c); case 39:return -smoothMin(-a,-b,c);
		case 40:return b!=0?a-Floor(a/b)*b:0;
		default:return 0;
	}
}
// M10: CPU port of pinned Cycles svm_vector_math (NodeVectorMathType order).
static void CyclesVectorMath(UInt32 type,const Vector& a,const Vector& b,const Vector& c,Float scale,Vector& vector,Float& value)
{
	const auto per=[](const Vector& x,const Vector& y,Float(*f)(Float,Float))->Vector{return Vector(f(x.x,y.x),f(x.y,y.y),f(x.z,y.z));};
	const auto each=[](const Vector& x,Float(*f)(Float))->Vector{return Vector(f(x.x),f(x.y),f(x.z));};
	const auto safeNormalize=[](const Vector& x)->Vector{const Float l=x.GetLength();return l!=0?x/l:Vector(0);};
	const auto floorV=[](const Vector& x)->Vector{return Vector(Floor(x.x),Floor(x.y),Floor(x.z));};
	vector=Vector(0);value=0;
	switch(type)
	{
		case 0:vector=a+b;break; case 1:vector=a-b;break; case 2:vector=Vector(a.x*b.x,a.y*b.y,a.z*b.z);break;
		case 3:vector=per(a,b,[](Float x,Float y)->Float{return y!=0?x/y:0;});break;
		case 4:vector=Cross(a,b);break;
		case 5:{const Float l2=Dot(b,b);vector=l2!=0?b*(Dot(a,b)/l2):Vector(0);break;}
		case 6:{const Vector n=safeNormalize(b);vector=a-2*n*Dot(a,n);break;}
		case 7:value=Dot(a,b);break; case 8:value=(a-b).GetLength();break; case 9:value=a.GetLength();break;
		case 10:vector=a*scale;break; case 11:vector=safeNormalize(a);break;
		case 12:vector=Vector(b.x!=0?Floor(a.x/b.x)*b.x:0,b.y!=0?Floor(a.y/b.y)*b.y:0,b.z!=0?Floor(a.z/b.z)*b.z:0);break;
		case 13:vector=floorV(a);break;
		case 14:vector=each(a,[](Float x)->Float{return Ceil(x);});break;
		case 15:vector=per(a,b,[](Float x,Float y)->Float{return y!=0?std::fmod(x,y):0;});break;
		case 16:vector=a-floorV(a);break;
		case 17:vector=each(a,[](Float x)->Float{return Abs(x);});break;
		case 18:vector=per(a,b,[](Float x,Float y)->Float{return Min(x,y);});break;
		case 19:vector=per(a,b,[](Float x,Float y)->Float{return Max(x,y);});break;
		case 20:{const Vector range=b-c,v=a-c;vector=Vector(range.x!=0?v.x-Floor(v.x/range.x)*range.x:0,range.y!=0?v.y-Floor(v.y/range.y)*range.y:0,range.z!=0?v.z-Floor(v.z/range.z)*range.z:0)+c;break;}
		case 21:vector=each(a,[](Float x)->Float{return Sin(x);});break;
		case 22:vector=each(a,[](Float x)->Float{return Cos(x);});break;
		case 23:vector=each(a,[](Float x)->Float{return Tan(x);});break;
		case 24:{const Vector n=safeNormalize(b);const Float d=Dot(n,a),k=1-scale*scale*(1-d*d);vector=k<0?Vector(0):a*scale-(scale*d+Sqrt(k))*n;break;}
		case 25:vector=Dot(c,b)<0?a:-a;break;
		case 26:vector=Vector(a.x*b.x,a.y*b.y,a.z*b.z)+c;break;
		case 27:vector=per(a,b,[](Float x,Float y)->Float{if(x<0 && y!=Float(Int(y)))return 0;if(y==0)return 1;if(x==0)return 0;return Pow(x,y);});break;
		case 28:vector=each(a,[](Float x)->Float{return x==0?0:(x<0?-1:1);});break;
		case 29:vector=each(a,[](Float x)->Float{return Floor(x+.5);});break;
		default:break;
	}
}
// Cycles util/color.h conversions, used by the HSV / Separate / Combine Color previews.
static Vector RgbToHsv(const Vector& c)
{
	const Float cmax=Max(c.x,Max(c.y,c.z)),cmin=Min(c.x,Min(c.y,c.z)),delta=cmax-cmin;
	Float h=0,s=cmax!=0?delta/cmax:0;
	if(s!=0)
	{
		const Vector k=(Vector(cmax)-c)/delta;
		h=c.x==cmax?k.z-k.y:(c.y==cmax?2+k.x-k.z:4+k.y-k.x);
		h/=6;if(h<0)h+=1;
	}
	return Vector(h,s,cmax);
}
static Vector HsvToRgb(const Vector& hsv)
{
	Float h=hsv.x;const Float s=hsv.y,v=hsv.z;
	if(s==0)return Vector(v);
	if(h==1)h=0;
	h*=6;const Int i=Int(Floor(h));const Float f=h-Float(i),p=v*(1-s),q=v*(1-s*f),t=v*(1-s*(1-f));
	switch(i){case 0:return Vector(v,t,p);case 1:return Vector(q,v,p);case 2:return Vector(p,v,t);case 3:return Vector(p,q,v);case 4:return Vector(t,p,v);default:return Vector(v,p,q);}
}
static Vector RgbToHsl(const Vector& c)
{
	const Float cmax=Max(c.x,Max(c.y,c.z)),cmin=Min(c.x,Min(c.y,c.z)),l=Min(Float(1),(cmax+cmin)*.5);
	if(cmax==cmin)return Vector(0,0,l);
	const Float d=cmax-cmin,s=l>.5?d/(2-cmax-cmin):d/(cmax+cmin);
	Float h=cmax==c.x?(c.y-c.z)/d+(c.y<c.z?6:0):(cmax==c.y?(c.z-c.x)/d+2:(c.x-c.y)/d+4);
	return Vector(h/6,s,l);
}
static Vector HslToRgb(const Vector& hsl)
{
	const Float h6=hsl.x*6,chroma=(1-Abs(2*hsl.z-1))*hsl.y;
	const Vector n(Unit(Abs(h6-3)-1),Unit(2-Abs(h6-2)),Unit(2-Abs(h6-4)));
	return (n-Vector(.5))*chroma+Vector(hsl.z);
}
static Float ClampRange(Float v,Float a,Float b) { return Min(Max(v,a),b); }
// Cycles fresnel_dielectric_cos.
static Float FresnelDielectric(Float cosi,Float eta)
{
	const Float c=Abs(cosi);Float g=eta*eta-1+c*c;
	if(g<=0)return 1;
	g=Sqrt(g);const Float a=(g-c)/(g+c),b=(c*(g+c)-1)/(c*(g-c)+1);
	return .5*a*a*(1+b*b);
}
// svm_map_range: range type 0 Linear, 1 Stepped, 2 Smooth Step, 3 Smoother Step; clamp only Linear/Stepped.
static Float MapRange(Float value,Float fromMin,Float fromMax,Float toMin,Float toMax,Float steps,UInt32 type,Bool clamp)
{
	if(fromMax==fromMin)return 0;
	Float factor=(value-fromMin)/(fromMax-fromMin);
	if(type==1)factor=steps>0?Floor(factor*(steps+1))/steps:0;
	else if(type>=2)
	{
		const Bool flip=fromMin>fromMax;const Float lo=flip?fromMax:fromMin,hi=flip?fromMin:fromMax;
		Float t=Unit((value-lo)/(hi-lo));
		t=type==2?(3-2*t)*t*t:t*t*t*(t*(t*6-15)+10);
		factor=flip?1-t:t;
	}
	Float result=toMin+factor*(toMax-toMin);
	if(clamp && type<=1)result=toMin>toMax?ClampRange(result,toMax,toMin):ClampRange(result,toMin,toMax);
	return result;
}
static Bool Enabled()
{
	Char value[8]{};
	return GetEnvironmentVariableA("CYCLEX_VIEWPORT_TEXTURES",value,8)==0 || value[0]!='0';
}
static void Hash(UInt64& h,const void *bytes,Int count)
{
	const UChar *p=static_cast<const UChar *>(bytes);
	for(Int i=0;i<count;++i) h=(h^p[i])*1099511628211ull;
}
static void HashVector(UInt64& h,const Vector& v)
{
	const Float values[]={v.x,v.y,v.z};Hash(h,values,sizeof(values));
}
static maxon::Result<maxon::DataDictionary> Snapshot(GraphCapture& capture,UInt32 root,
	UInt32 socket,UInt32 output,const Vector& fallback,UInt64& hash,Bool planePreview=false)
{
	iferr_scope;
	capture.Finish(root) iferr_return;
 if(!planePreview)for(const auto& node:capture.nodes)
  if(node.type==Wire::ImageTextureProjected || node.type==Wire::VectorTransform || node.type==Wire::TextureCoordinate || node.type==Wire::MappingTyped)
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Spatial Image Texture/Triplanar is evaluated by Cycles IPR/Final; the native viewport texture exchange has no surface coordinate frame."_s);

	maxon::DataDictionary program,nodes;
	UInt32 last=0;
	for(const auto& entry:capture.nodes)
	{
		last=Max(last,entry.id);maxon::DataDictionary node,parameters,links;
		node.Set(kType,Int32(entry.type)) iferr_return;
		for(const auto& p:capture.result.parameters)
		{
			if(p.node!=entry.id) continue;
            if(p.type==Wire::FloatTable && entry.type==Wire::ColorRamp && p.socket==2) {
                maxon::DataDictionary samples;
                if(p.bytes.GetCount()!=Wire::kRampBytes)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid Ramp viewport table."_s);
                for(UInt32 i=0;i<Wire::kRampSamples;++i) {
                    const auto *rgba=p.bytes.GetFirst()+i*16;
                    samples.Set(Int32(i),maxon::Vector4d(delta::RF(rgba),delta::RF(rgba+4),delta::RF(rgba+8),delta::RF(rgba+12))) iferr_return;
                }
                // Like every other parameter: node and socket identity first, so a
                // table moved/swapped between Ramp nodes changes the plan stamp.
                Hash(hash,&p.node,sizeof(p.node));Hash(hash,&p.socket,sizeof(p.socket));
                node.Set(kRamp,samples) iferr_return;Hash(hash,p.bytes.GetFirst(),p.bytes.GetCount());continue;
            }
			if(p.type==Wire::Utf8)
			{
				// Fixed particle attributes have a documented uniform approximation.
				if(entry.type==Wire::ParticleColor || entry.type==Wire::ParticleAlpha) continue;
				// Native viewport texture exchange does not carry an object UV-map
				// selection. Never silently substitute the first UV for a named one.
				if(p.bytes.GetCount()>1) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Named UV maps need a viewport assignment adapter."_s);
				continue;
			}
			Vector v;
			if(p.type==Wire::Word) v=Vector(delta::R32(p.bytes.GetFirst()));
			else if(p.type==Wire::Scalar) v=Vector(delta::RF(p.bytes.GetFirst()));
			else if(p.bytes.GetCount()==12) v=Vector(delta::RF(p.bytes.GetFirst()),delta::RF(p.bytes.GetFirst()+4),delta::RF(p.bytes.GetFirst()+8));
			else return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid viewport parameter snapshot."_s);
			if(entry.type==Wire::NormalMap && p.socket==2 && v.x!=0)
				return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Viewport normal maps require tangent space."_s);
			parameters.Set(Int32(p.socket),maxon::Vector(v)) iferr_return;
			Hash(hash,&p.socket,sizeof(p.socket));HashVector(hash,v);
		}
		for(const auto& link:capture.links) if(link.target==entry.id)
		{
			links.Set(Int32(link.socket),maxon::IntVector2d(link.from,link.output)) iferr_return;
		}
		for(const auto& image:capture.result.images) if(image.id==entry.id)
		{
			maxon::Url url;url.SetUrl(maxon::String(image.filename),true) iferr_return;
			node.Set(kUrl,url) iferr_return;
			node.Set(kSpace,Int32(image.colorspace)) iferr_return;
			node.Set(kFilter,Int32(image.interpolation)) iferr_return;
			node.Set(kExtension,Int32(image.extension)) iferr_return;
			node.Set(kAlpha,Int32(image.alpha)) iferr_return;
			const UInt64 pathHash=UInt64(url.GetHashCode());Hash(hash,&pathHash,sizeof(pathHash));
			if(url.GetScheme()==maxon::URLSCHEME_FILESYSTEM)
			{
				// File metadata only; pixel decoding remains in ComputeIteration.
				// A later exchange query notices replacement at the same filename.
				iferr(const auto modified=url.IoGetTime(maxon::IOTIMEMODE::MODIFIED)) {}
				else {const UInt64 time=modified.GetUnixTimestamp();Hash(hash,&time,sizeof(time));}
			}
			const UInt32 options[]={image.colorspace,image.interpolation,image.extension,image.alpha};Hash(hash,options,sizeof(options));
		}
		node.Set(kParams,parameters) iferr_return;node.Set(kLinks,links) iferr_return;
		nodes.Set(Int32(entry.id),node) iferr_return;
	}
	Hash(hash,capture.result.structure.GetFirst(),capture.result.structure.GetCount());
	Hash(hash,&socket,sizeof(socket));Hash(hash,&output,sizeof(output));HashVector(hash,fallback);
	program.Set(kNodes,nodes) iferr_return;program.Set(kCount,Int32(last+1)) iferr_return;
	program.Set(kRoot,Int32(root)) iferr_return;program.Set(kSocket,Int32(socket)) iferr_return;
	program.Set(kOutput,Int32(output)) iferr_return;program.Set(kFallback,maxon::Vector(fallback)) iferr_return;
	program.Set(kDynamic,capture.nodes.GetCount()>1 || socket==0) iferr_return;
	return program;
}
static maxon::Result<maxon::DataDictionary> ConstantProgram(const Vector& fallback,UInt64& hash)
{
	iferr_scope;
	maxon::DataDictionary constant;
	constant.Set(kFallback,maxon::Vector(fallback)) iferr_return;
	constant.Set(kDynamic,false) iferr_return;HashVector(hash,fallback);return constant;
}
static maxon::Result<maxon::DataDictionary> SurfaceInput(const maxon::GraphNode& surface,
	const char *port,UInt32 socket,const Vector& fallback,UInt64& hash,Bool enabled,BaseDocument *document,Bool& sequence)
{
	iferr_scope_handler
	{
		// Per-channel fallback: an unsupported Normal input must not erase a
		// valid Base Color image. Unknown varying inputs use their stored default.
		FeedbackContext address; address.path=String(surface.GetPath().ToString())+String(" / ")+String(port);
		if(GeIsMainThreadAndNoDrawThread() && document) address.document=document->GetDocumentName().GetString();
		FeedbackDeferred(FeedbackLevel::Info,"viewport.channel.approximation"_s,
			String("Constant viewport fallback: ")+String(err.ToString()),address);
		return ConstantProgram(fallback,hash);
	};
	const auto constant=ConstantProgram(fallback,hash) iferr_return;
	if(!enabled) return constant;
	MaterialGraphData data;GraphCapture capture(data);capture.viewport=true;capture.nodePreview=true;
	capture.document=document;
	if(!document) viewportdiag43::PreviewFrame(capture.documentFrame,capture.documentFps);
	capture.global=capture.EffectiveContext(surface,maxon::GraphNode()) iferr_return;
	const auto input=surface.GetInputs().FindChild(maxon::Id(port)) iferr_return;
	const auto source=ImageSource(input,&data.inputRejected) iferr_return;
	if(!source.IsValid()) return constant;
	const UInt32 root=capture.AddNode(Wire::Principled) iferr_return;
	const UInt32 type=Wire::ParameterType(Wire::Principled,socket);
	if(type==Wire::Scalar) { capture.Scalar(root,socket,fallback.x) iferr_return; }
	else { capture.VectorValue(root,socket,fallback,type) iferr_return; }
	capture.Input(surface,port,root,socket,type,socket==1||socket==2?1:2,capture.global) iferr_return;
	sequence=sequence||data.timeDependent; // the plan shows one frame of an image sequence
	// Input also resolves SDK constant/math nodes through its established
	// effective-value path. Keep those values instead of stale stored defaults.
	Vector effective=fallback;
	for(const auto& p:data.parameters) if(p.node==root && p.socket==socket)
	{
		if(p.type==Wire::Scalar) effective=Vector(delta::RF(p.bytes.GetFirst()));
		else if(p.bytes.GetCount()==12) effective=Vector(delta::RF(p.bytes.GetFirst()),delta::RF(p.bytes.GetFirst()+4),delta::RF(p.bytes.GetFirst()+8));
	}
	return Snapshot(capture,root,socket,0,effective,hash);
}
template<typename KEY>
maxon::Result<void> ColorChannel(maxon::DataDictionary& parameters,ViewportBakePlan& plan,
	KEY&& key,const maxon::DataDictionary& program,UInt stamp)
{
	iferr_scope;
	auto v=program.Get(kPresentedFallback,program.Get(kFallback,maxon::Vector(0)));
	if(!(v.x>=-1e30 && v.x<=1e30 && v.y>=-1e30 && v.y<=1e30 && v.z>=-1e30 && v.z<=1e30)) v=maxon::Vector(.8);
	const Bool dynamic=program.Get(kDynamic,false);
	maxon::nodes::MaterialExchangeInterface::Insert(parameters,key,maxon::Color(v.x,v.y,v.z),!dynamic,stamp) iferr_return;
	if(dynamic)
	{
		maxon::DataDictionary copy=program;copy.Set(kPresentedFallback,v) iferr_return;
		plan.channels.Set(maxon::Id(key.Get()),copy) iferr_return;
	}
	return maxon::OK;
}
template<typename KEY>
maxon::Result<void> ScalarChannel(maxon::DataDictionary& parameters,ViewportBakePlan& plan,
	KEY&& key,const maxon::DataDictionary& program,Float fallback,UInt stamp,Int operation=0,Float factor=1)
{
	iferr_scope;
	const Bool dynamic=program.Get(kDynamic,false);
	const auto constant=program.Get(kFallback,maxon::Vector(fallback));
	fallback=.2126*constant.x+.7152*constant.y+.0722*constant.z;
	if(operation==1) fallback=1-Unit(fallback);
	else if(operation==2) {const Float metal=Unit(fallback);fallback=(1-metal)*factor+metal;}
	if(!(fallback>=-1e30 && fallback<=1e30)) fallback=0;
	maxon::nodes::MaterialExchangeInterface::Insert(parameters,key,fallback,!dynamic,stamp) iferr_return;
	if(dynamic)
	{
		maxon::DataDictionary copy=program;
		copy.Set(kPresentedFallback,maxon::Vector(fallback)) iferr_return;
		copy.Set(kScalar,true) iferr_return;
		copy.Set(kOperation,Int32(operation)) iferr_return;copy.Set(kFactor,factor) iferr_return;
		plan.channels.Set(maxon::Id(key.Get()),copy) iferr_return;
	}
	return maxon::OK;
}
}

MAXON_METHOD maxon::Result<void> MaterialViewport::Initialize(const maxon::Id& intent,
	const maxon::Id& nodeType,const maxon::nodes::NodesGraphModelRef& graph,
	const maxon::NodePath& end,const maxon::NodePath& solo)
{
	_type=nodeType;_intent=intent;_graph=graph;_end=end;_solo=solo;
	_diagnosticId=viewportdiag43::NewId();_diagnosticContext=FeedbackContext();
	// Owner access is restricted to the safe main context; never infer it from
	// whichever document is active while a job or Draw callback is running.
	viewportdiag43::Owner(graph,_diagnosticContext);
	if(viewportdiag43::Enabled()) viewportdiag43::Record(viewportdiag43::ExchangeInit,_diagnosticId,
		String("intent=")+String(intent.ToString())+String(" type=")+String(nodeType.ToString())+String(" end=")+String(end.ToString())+String(" solo=")+String(solo.ToString()),_diagnosticContext);
	return maxon::OK;
}
MAXON_METHOD maxon::Result<maxon::DataDictionary> MaterialViewport::GetMaterialParameters()
{
	iferr_scope_handler
	{
		viewportdiag43::Error(_diagnosticId,"GetMaterialParameters",err,_diagnosticContext);
		_planLock.Lock();_plan=ViewportBakePlan();_planLock.Unlock();
		return maxon::nodes::MaterialExchangeInterface::LoadMaterialDefaults(_type);
	};
	namespace v=viewport39;
	if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Query,_diagnosticId,"GetMaterialParameters entered"_s,_diagnosticContext);
	const auto defaults=[&](const char *reason)->maxon::Result<maxon::DataDictionary>
	{
		iferr_scope;
		if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Defaults,_diagnosticId,String(reason),_diagnosticContext);
		const auto parameters=maxon::nodes::MaterialExchangeInterface::LoadMaterialDefaults(_type) iferr_return;
		if(viewportdiag43::Enabled())viewportdiag43::ParametersSnapshot(_diagnosticId,parameters,0,_diagnosticContext);
		return parameters;
	};
	_planLock.Lock();_plan=ViewportBakePlan();_planLock.Unlock();
	if(_type!=v::View::GetId() || (_end.IsEmpty() && _solo.IsEmpty()))
		return defaults("unsupported bundle or missing end/solo");
	const Bool enabled=v::Enabled();
	const auto subject=_graph.GetNode(_solo.IsPopulated()?_solo:_end);
	BaseDocument *document=nullptr;BaseMaterial *owner=nullptr;
	if(GeIsMainThreadAndNoDrawThread())
	{
		owner=NodeMaterial::GetMaterial(_graph);if(owner) document=owner->GetDocument();
	}
	MaterialGraphData query;GraphCapture inspect(query);inspect.viewport=true;
	inspect.document=document;
	if(!document) viewportdiag43::PreviewFrame(inspect.documentFrame,inspect.documentFps);
	Bool sequence=false;
	const auto asset=inspect.Asset(subject) iferr_return;
	maxon::GraphNode surface=subject;
	if(asset==kMaterialOutput)
	{
		const auto input=subject.GetInputs().FindChild(maxon::Id("surface")) iferr_return;
		const auto source=ImageSource(input,&query.inputRejected) iferr_return;
		if(!source.IsValid()) return defaults("material output has no recognized source");
		surface=source.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
	}
	const auto surfaceAsset=inspect.Asset(surface) iferr_return;
	ViewportBakePlan plan;maxon::DataDictionary parameters;UInt64 hash=14695981039346656037ull;
	// N5: Glass/Metallic/Toon/Translucent on the end path are approximated with the
	// Principled exchange (color, roughness, metal/transmission); Cycles stays exact.
	const UInt32 bsdf=GraphCapture::NodeType(surfaceAsset);
	const Bool approximate=_solo.IsEmpty() && (bsdf==delta::material::Glass || bsdf==delta::material::Metallic ||
		bsdf==delta::material::Toon || bsdf==delta::material::Translucent);
	if(!IsCinecyclesSurface(surfaceAsset) && !approximate)
	{
		// Solo is explicitly unlit. Only known portable outputs are evaluated;
		// a closure mixture is not advertised as an exact viewport BRDF.
		const UInt32 surfaceType=GraphCapture::NodeType(surfaceAsset);
		// New BSDF nodes (Glass/Metallic/Toon/Translucent/Principled Extended) have a
		// closure output: neither the end path nor Solo can bake them; say so in both.
		const Bool newClosure=delta::material::IsNewNode(surfaceType) &&
			delta::material::OutputType(surfaceType,0)==delta::material::Closure;
		if(_solo.IsEmpty() || newClosure) {
            if(newClosure)
                FeedbackDeferred(FeedbackLevel::Info,"viewport.closure.approximation"_s,
                    "This BSDF is evaluated by Cycles IPR/Final. Native viewport uses the default material; exact closure exchange is not connected."_s,_diagnosticContext);
            return defaults(_solo.IsEmpty()?"end source is not a Cyclex or Cycles (Blender names) surface":"solo BSDF has no portable viewport output");
        }
		const char *output=surfaceType==v::Wire::ImageTexture||surfaceType==v::Wire::ParticleColor?"color":
			surfaceType==v::Wire::ParticleAlpha?"alpha":surfaceType==v::Wire::MaskMultiply?"value":
			surfaceType==v::Wire::NormalMap||surfaceType==v::Wire::Bump?"normal":"color";
		maxon::DataDictionary program;
		program.Set(v::kFallback,maxon::Vector(.8)) iferr_return;program.Set(v::kDynamic,false) iferr_return;
		if(enabled && surfaceType && surfaceType!=v::Wire::MixClosure && surfaceType!=v::Wire::Transparent)
		{
			if(_end.IsPopulated())
			{
				const auto endNode=_graph.GetNode(_end);
				if(endNode.IsValid()) {inspect.global=inspect.EffectiveContext(endNode,maxon::GraphNode()) iferr_return;}
			}
			iferr(const auto from=inspect.VisitNode(surface,maxon::Id(output),inspect.global,1)) {}
			else {if(from.id) {program=v::Snapshot(inspect,from.id,0,from.type,Vector(.8),hash) iferr_return;}}
		}
		plan.stamp=UInt(hash^(hash>>32));
		maxon::nodes::MaterialExchangeInterface::Insert(parameters,v::View::TYPE,v::View::TYPE_ENUM_CONSTANT,true,0) iferr_return;
		v::ColorChannel(parameters,plan,v::View::EMISSION_COLOR,program,plan.stamp) iferr_return;
		maxon::nodes::MaterialExchangeInterface::Insert(parameters,v::View::EMISSION_COLOR_WEIGHT,1.0,true,0) iferr_return;
	}
	else
	{
		MaterialValues value;
		if(!approximate)
		{
			value=ReadNode(surface,true) iferr_return;
			// Preserve the former viewport's SDK effective-constant Specular input.
			// A varying Specular map remains a documented constant approximation.
			iferr(const auto effectiveSpecular=Value<Float>(surface,"specular",false)) {}
			else {value.specular=effectiveSpecular;}
		}
		else
		{
			namespace m=delta::material;
			const auto color=OptionalValue<maxon::Color>(surface,"color",maxon::Color(.8),true,nullptr) iferr_return;
			value.color=Vector(color.r,color.g,color.b);
			const Float roughness=OptionalValue<Float>(surface,"roughness",bsdf==m::Glass?0.0:.5,true,nullptr) iferr_return;
			const Float storedIor=OptionalValue<Float>(surface,"ior",1.5,true,nullptr) iferr_return;
			value.roughness=bsdf==m::Toon||bsdf==m::Translucent?1.0:roughness;
			value.ior=bsdf==m::Glass?storedIor:1.5;
			value.metallic=bsdf==m::Metallic?1:0; value.transmission=bsdf==m::Glass?1:0;
			value.specular=bsdf==m::Toon||bsdf==m::Translucent?0:.5;
			FeedbackDeferred(FeedbackLevel::Info,"viewport.closure.approximation"_s,
				"Viewport shows an approximation of this BSDF (color, roughness, metal/transmission); Cycles IPR/Final render it exactly."_s,_diagnosticContext);
		}
		v::Hash(hash,&value.specular,sizeof(value.specular));
		// BSDF nodes: only their own ports are sampled; the rest are constants.
		const auto input=[&](const char *port,UInt32 socket,const Vector& fallback,Bool bsdfPort)->maxon::Result<maxon::DataDictionary>
		{
			if(approximate && !bsdfPort) return v::ConstantProgram(fallback,hash);
			return v::SurfaceInput(surface,port,socket,fallback,hash,enabled,document,sequence);
		};
		const Bool hasRoughness=bsdf==delta::material::Glass || bsdf==delta::material::Metallic;
		const auto base=input(approximate?"color":"base_color",1,value.color,true) iferr_return;
		const auto rough=input("roughness",3,Vector(value.roughness),hasRoughness) iferr_return;
		const auto alpha=input("alpha",8,Vector(value.alpha),false) iferr_return;
		const auto emission=input("emission_color",2,value.emission,false) iferr_return;
		const auto strength=input("emission_strength",9,Vector(value.emissionStrength),false) iferr_return;
		const auto metal=input("metallic",4,Vector(value.metallic),false) iferr_return;
		const auto ior=input("ior",5,Vector(value.ior),bsdf==delta::material::Glass) iferr_return;
		const auto transmission=input("transmission",7,Vector(value.transmission),false) iferr_return;
		const auto normal=input("normal",10,Vector(.5,.5,1),true) iferr_return;
		const Float metallic=metal.Get(v::kFallback,maxon::Vector(value.metallic)).x;
		const auto baseColor=base.Get(v::kFallback,maxon::Vector(value.color));
		plan.stamp=UInt(hash^(hash>>32));if(!plan.stamp) plan.stamp=1;
		if(metallic>=.5)
		{maxon::nodes::MaterialExchangeInterface::Insert(parameters,v::View::TYPE,v::View::TYPE_ENUM_METAL,true,0) iferr_return;}
		else
		{maxon::nodes::MaterialExchangeInterface::Insert(parameters,v::View::TYPE,v::View::TYPE_ENUM_DIELECTRIC,true,0) iferr_return;}
		v::ColorChannel(parameters,plan,v::View::BASE_COLOR,base,plan.stamp) iferr_return;
		v::ScalarChannel(parameters,plan,v::View::BASE_COLOR_WEIGHT,metal,1-value.metallic,plan.stamp,1) iferr_return;
		v::ScalarChannel(parameters,plan,v::View::SPECULAR_ROUGHNESS,rough,value.roughness,plan.stamp) iferr_return;
		v::ScalarChannel(parameters,plan,v::View::SPECULAR_IOR,ior,value.ior,plan.stamp) iferr_return;
		v::ScalarChannel(parameters,plan,v::View::SPECULAR_COLOR_WEIGHT,metal,
			(1-value.metallic)*value.specular+value.metallic,plan.stamp,2,value.specular) iferr_return;
		maxon::DataDictionary specular=base;
		if(metallic==0) {specular.Set(v::kDynamic,false) iferr_return;}
		specular.Set(v::kOperation,Int32(3)) iferr_return;specular.Set(v::kFactor,metallic) iferr_return;
		specular.Set(v::kPresentedFallback,maxon::Vector(Vector(1-metallic)+Vector(baseColor)*metallic)) iferr_return;
		v::ColorChannel(parameters,plan,v::View::SPECULAR_COLOR,specular,plan.stamp) iferr_return;
		v::ColorChannel(parameters,plan,v::View::EMISSION_COLOR,emission,plan.stamp) iferr_return;
		v::ScalarChannel(parameters,plan,v::View::EMISSION_COLOR_WEIGHT,strength,value.emissionStrength,plan.stamp) iferr_return;
		v::ScalarChannel(parameters,plan,v::View::ALPHA,alpha,value.alpha,plan.stamp) iferr_return;
		v::ScalarChannel(parameters,plan,v::View::TRANSMISSIVITY,transmission,value.transmission,plan.stamp) iferr_return;
		const auto n=normal.Get(v::kFallback,maxon::Vector(.5,.5,1));const Bool dynamic=normal.Get(v::kDynamic,false);
		maxon::nodes::MaterialExchangeInterface::Insert(parameters,v::View::BASE_NORMAL,n,!dynamic,plan.stamp) iferr_return;
		maxon::nodes::MaterialExchangeInterface::Insert(parameters,v::View::SPECULAR_NORMAL,n,!dynamic,plan.stamp) iferr_return;
		maxon::nodes::MaterialExchangeInterface::Insert(parameters,v::View::BASE_NORMAL_WEIGHT,dynamic?1.0:0.0,true,0) iferr_return;
		maxon::nodes::MaterialExchangeInterface::Insert(parameters,v::View::SPECULAR_NORMAL_WEIGHT,dynamic?1.0:0.0,true,0) iferr_return;
		if(dynamic)
		{
			plan.channels.Set(maxon::Id(v::View::BASE_NORMAL.Get()),normal) iferr_return;
			plan.channels.Set(maxon::Id(v::View::SPECULAR_NORMAL.Get()),normal) iferr_return;
		}
	}
	// Copy-on-write dictionaries pin a complete generation, never mutable graph
	// nodes. Configure may be called from another thread after this publication.
	_planLock.Lock();_plan=plan;_planLock.Unlock();
	viewportdiag43::MarkSequenceMaterial(owner,sequence||query.timeDependent);
	if(viewportdiag43::Enabled())viewportdiag43::ParametersSnapshot(_diagnosticId,parameters,plan.stamp,_diagnosticContext);
	return parameters;
}
MAXON_METHOD maxon::Result<void> MaterialViewport::ConfigureTextureProviderRequest(maxon::DataDictionaryObjectRef request)
{
	iferr_scope_handler {viewportdiag43::Error(_diagnosticId,"ConfigureTextureProviderRequest",err,_diagnosticContext);return err;};
	_planLock.Lock();const maxon::DataDictionary snapshot=_plan.channels;_planLock.Unlock();
	if(viewportdiag43::Enabled())
	{
		viewportdiag43::Record(viewportdiag43::Configure,_diagnosticId,String("dynamic_channels=")+String::IntToString(snapshot.GetCount()),_diagnosticContext);
		// Diagnostic metadata is optional. An allocation failure must not reject
		// an otherwise valid texture request.
		iferr(request.Set(viewportdiag43::kTraceId,_diagnosticId)) {viewportdiag43::Error(_diagnosticId,"trace ID",err,_diagnosticContext);}
		iferr(request.Set(viewportdiag43::kTraceDocument,static_cast<const maxon::String&>(_diagnosticContext.document))) {viewportdiag43::Error(_diagnosticId,"trace document",err,_diagnosticContext);}
		iferr(request.Set(viewportdiag43::kTraceMaterial,static_cast<const maxon::String&>(_diagnosticContext.path))) {viewportdiag43::Error(_diagnosticId,"trace material",err,_diagnosticContext);}
	}
	request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::PROVIDER,ViewportTextureProvider::GetClass()) iferr_return;
	request.Set(viewport39::kPlan,snapshot) iferr_return;return maxon::OK;
}

MAXON_METHOD maxon::Result<void> ViewportTextureProvider::Initialize(maxon::DataDictionaryObjectRef request,maxon::Int)
{
	iferr_scope_handler
	{
		viewportdiag43::Error(_diagnosticId,"Provider Initialize",err,_diagnosticContext);
		_programs.Reset();_images.Reset();_resolutions.Reset();_pending.Reset();
		_prepared=false;_terminal=true;_last=-1;return maxon::OK;
	};
	namespace v=viewport39;
	_diagnosticId=request.Get(viewportdiag43::kTraceId,UInt64(0));
	_diagnosticContext=FeedbackContext();
	_diagnosticContext.document=String(request.Get(viewportdiag43::kTraceDocument,maxon::String()));
	_diagnosticContext.path=String(request.Get(viewportdiag43::kTraceMaterial,maxon::String()));
	_programs.Reset();_images.Reset();_resolutions.Reset();_pending.Reset();_last=-1;_prepared=false;_terminal=false;
	const auto channels=request.Get(v::kPlan,maxon::DataDictionary());
	// N7 node-editor preview: one subject image instead of the viewport texture array.
	_single=request.Get(viewport39::kNodePreview,false);
	maxon::BaseArray<maxon::Id> ids;
	if(_single) {ids.Append(viewport39::kNodePreviewChannel) iferr_return;}
	else for(const auto& id:request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTUREIDS,maxon::Array<maxon::Id>())) {ids.Append(id) iferr_return;}
	_requested=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTURESIZE,maxon::IntVector2d(256,256));
	_requested.x=Max(Int(1),Min(Int(2048),_requested.x));_requested.y=Max(Int(1),Min(Int(2048),_requested.y));
	_resize=Int(request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTURE_RESIZE,maxon::nodes::PREVIEWIMAGEREQUEST::TextureResize::ALWAYS));
	_progressive=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::PROGRESSIONTHRESHOLD,Int(1))!=0;
	for(const auto& id:ids)
	{
		const auto source=channels.Get(id,maxon::DataDictionary());
		if(!source.Get(v::kDynamic,false)) continue;
		auto& program=_programs.Append() iferr_return;program.id=id;
		program.root=UInt32(source.Get(v::kRoot,Int32(0)));program.socket=UInt32(source.Get(v::kSocket,Int32(0)));
		program.output=UInt32(source.Get(v::kOutput,Int32(0)));program.fallback=source.Get(v::kFallback,maxon::Vector(0));
		program.presentedFallback=source.Get(v::kPresentedFallback,maxon::Vector(program.fallback));
		program.scalar=source.Get(v::kScalar,false);
		program.operation=source.Get(v::kOperation,Int32(0));program.factor=source.Get(v::kFactor,Float(1));
		const Int count=source.Get(v::kCount,Int32(0));
		if(count<2 || count>256 || program.root==0 || program.root>=UInt32(count) || program.socket>=18)
			{if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Rejected,_diagnosticId,"Invalid program count/root/socket"_s,_diagnosticContext);program.ready=false;continue;}
		program.nodes.Resize(count) iferr_return;
		const auto nodes=source.Get(v::kNodes,maxon::DataDictionary());
		for(Int i=1;i<count;++i)
		{
			const auto record=nodes.Get(Int32(i),maxon::DataDictionary());auto& node=program.nodes[i];
			node.type=UInt32(record.Get(v::kType,Int32(0)));
			const auto params=record.Get(v::kParams,maxon::DataDictionary()),links=record.Get(v::kLinks,maxon::DataDictionary());
			for(Int32 socket=1;socket<18;++socket)
			{
				node.values[socket]=params.Get(socket,maxon::Vector(0));
				const auto link=links.Get(socket,maxon::IntVector2d(0));
				if(link.x<0 || link.x>=count || link.y<0 || link.y>2){if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Rejected,_diagnosticId,"Invalid program link"_s,_diagnosticContext);program.ready=false;continue;}
				node.from[socket]=UInt32(link.x);node.outputs[socket]=UInt32(link.y);
			}
            if(node.type==v::Wire::ColorRamp) {
                const auto samples=record.Get(v::kRamp,maxon::DataDictionary());
                node.ramp.Resize(v::Wire::kRampSamples) iferr_return;
                for(UInt32 sample=0;sample<v::Wire::kRampSamples;++sample) {
                    const auto value=samples.Get(Int32(sample),maxon::Vector4d(0));
                    node.ramp[sample]=maxon::nodes::SampleFloat32(Float32(value.x),Float32(value.y),Float32(value.z),Float32(value.w));
                }
            }
			if(!v::Wire::IsImageTexture(node.type)) continue;
			const auto url=record.Get(v::kUrl,maxon::Url());const UInt32 space=UInt32(record.Get(v::kSpace,Int32(0)));
			Int index=0;while(index<_images.GetCount() && (_images[index].url!=url || _images[index].colorspace!=space)) ++index;
			if(index==_images.GetCount())
			{
				if(index>=8){if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Rejected,_diagnosticId,"Per-request eight-image bound reached"_s,_diagnosticContext);program.ready=false;continue;}
				auto& image=_images.Append() iferr_return;image.url=url;image.colorspace=space;
			}
			node.image=index;node.interpolation=UInt32(record.Get(v::kFilter,Int32(1)));
			node.extension=UInt32(record.Get(v::kExtension,Int32(0)));node.alpha=UInt32(record.Get(v::kAlpha,Int32(0)));
		}
	}
	if(_single && _programs.IsEmpty())
		FeedbackDeferred(FeedbackLevel::Info,"preview.node"_s,"Node preview has no dynamic program; the preview stays empty."_s);
	if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::ProviderInit,_diagnosticId,
		String("requested_channels=")+String::IntToString(ids.GetCount())+String(" programs=")+String::IntToString(_programs.GetCount())+
		String(" images=")+String::IntToString(_images.GetCount())+String(" requested=")+String::IntToString(_requested.x)+String("x")+String::IntToString(_requested.y),_diagnosticContext);
	return maxon::OK;
}

// Decoded-image cache shared by every node preview and viewport texture request.
// Node Editor previews (Image, Color Adjust, Normal Map...) each requested the same 4K
// file again, decoding it in full per node and per redraw. Entries are the reduced
// (<=1024 px) linear copies; key = URL + colour space + file time; LRU within 256 MB.
namespace decodecache
{
struct Entry {String key;maxon::IntVector2d size;maxon::nodes::SamplesFloat32Ref pixels;Int64 used=0;};
static maxon::Spinlock lock;
static maxon::BaseArray<Entry>* entries=nullptr; // intentionally never destroyed (process lifetime)
static Int64 tick=0;
static String Key(const ViewportDecodedImage& image)
{
	String key=String(image.url.ToString())+String("|")+String::UIntToString(image.colorspace);
	if(image.url.GetScheme()==maxon::URLSCHEME_FILESYSTEM)
	{
		iferr(const auto modified=image.url.IoGetTime(maxon::IOTIMEMODE::MODIFIED)) {}
		else key+=String("|")+String::IntToString(Int64(modified.GetUnixTimestamp()));
	}
	return key;
}
static Bool Find(const String& key,ViewportDecodedImage& image)
{
	maxon::ScopedLock guard(lock);
	if(!entries) return false;
	for(auto& e:*entries) if(e.key==key && e.pixels)
	{
		e.used=++tick;image.size=e.size;image.pixels=e.pixels;image.loaded=true;return true;
	}
	return false;
}
static void Store(const String& key,const ViewportDecodedImage& image)
{
	iferr_scope_handler {return;};
	if(!image.loaded || !image.pixels) return;
	maxon::ScopedLock guard(lock);
	if(!entries) {entries=NewObj(maxon::BaseArray<Entry>) iferr_return;}
	for(const auto& e:*entries) if(e.key==key) return;
	const auto bytes=[](const Entry& e){return e.size.x*e.size.y*Int(sizeof(maxon::nodes::SampleFloat32));};
	Int total=image.size.x*image.size.y*Int(sizeof(maxon::nodes::SampleFloat32));
	for(const auto& e:*entries) total+=bytes(e);
	while(total>(Int(256)<<20) && !entries->IsEmpty())
	{
		Int oldest=0;
		for(Int i=1;i<entries->GetCount();++i) if((*entries)[i].used<(*entries)[oldest].used) oldest=i;
		total-=bytes((*entries)[oldest]);
		entries->Erase(oldest) iferr_return;
	}
	auto& e=entries->Append() iferr_return;
	e.key=key;e.size=image.size;e.pixels=image.pixels;e.used=++tick;
}
}
maxon::Result<void> ViewportTextureProvider::Decode(ViewportDecodedImage& image,const maxon::JobRef& parent)
{
	iferr_scope_handler {viewportdiag43::Error(_diagnosticId,"Decode",err,_diagnosticContext); image.pixels=nullptr;image.loaded=false;return maxon::OK; };
	if(parent.IsCancelled()) {if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Cancelled,_diagnosticId,"Decode entry"_s,_diagnosticContext);return maxon::OK;}
	if(image.url.IsEmpty()) {if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Rejected,_diagnosticId,"Empty image URL"_s,_diagnosticContext);return maxon::OK;}
	const String cacheKey=decodecache::Key(image);
	if(decodecache::Find(cacheKey,image)) return maxon::OK;
	finally {decodecache::Store(cacheKey,image);}; // only a complete decode is stored
	// Follow the public UrlFileCache contract: native files are already directly
	// accessible. Avoid a redundant temp copy (and a stale copy after replacement).
	// Keep the pin alive through decoding for asset/preset/other virtual URLs.
	maxon::Url decodedUrl=image.url;
	maxon::UrlFileCacheEntry pin;
	if(!maxon::UrlFileCacheInterface::IsAccessible(decodedUrl))
	{
		pin=maxon::UrlFileCacheInterface::FindOrCreateUrl(decodedUrl) iferr_return;
		decodedUrl=pin.GetCacheUrl();
	}
	const auto texture=maxon::ImageTextureInterface::LoadTexture(decodedUrl) iferr_return;
	const Int width=texture.GetWidth(),height=texture.GetHeight();
	if(width<1 || height<1 || width>65536 || height>65536) return maxon::OK;
	const Float reduction=Min(1.0,1024.0/Float(Max(width,height)));
	image.size=maxon::IntVector2d(Max(Int(1),Int(Float(width)*reduction)),Max(Int(1),Int(Float(height)*reduction)));
	const auto format=maxon::PixelFormats::RGBA::F32();
	const auto original=texture.Get(maxon::IMAGEPROPERTIES::IMAGE::COLORPROFILE,texture.GetPixelFormat().GetDefaultColorProfile());
	const Bool color=image.colorspace==0 || image.colorspace==1;
	const auto profile=color?maxon::ColorSpaces::RGBspace().GetDefaultLinearColorProfile():original;
	const auto flags=color?maxon::GETPIXELHANDLERFLAGS::FORCECOLORPROFILECONVERSION:maxon::GETPIXELHANDLERFLAGS::NONE;
	const auto reader=texture.GetPixelHandler(format,format.GetChannelOffsets(),profile,flags,nullptr) iferr_return;
	maxon::BaseArray<Float32> row;row.Resize(width*4) iferr_return;
	auto pixels=NewObj(maxon::nodes::SamplesFloat32) iferr_return;
	pixels->Resize(image.size.x*image.size.y) iferr_return;
	for(Int y=0;y<image.size.y;++y)
	{
		if(parent.IsCancelled()) return maxon::OK;
		const Int sourceY=Min(height-1,Int((Float(y)+.5)*Float(height)/Float(image.size.y)));
		maxon::ImageMutableBuffer target(reinterpret_cast<maxon::Pix *>(row.GetFirst()),format.GetBitsPerPixel(),format.GetChannelOffsets(),format);
		reader.GetPixel(maxon::ImagePos(0,sourceY,width),target,maxon::GETPIXELFLAGS::NONE) iferr_return;
		for(Int x=0;x<image.size.x;++x)
		{
			const Int sx=Min(width-1,Int((Float(x)+.5)*Float(width)/Float(image.size.x)))*4;
			Float32 r=row[sx],g=row[sx+1],b=row[sx+2];
			if(image.colorspace==4)
			{
				// ACEScg (AP1) -> linear Rec.709, the same matrix as the worker OCIO space.
				const Float32 ar=r,ag=g,ab=b;
				r=1.70505f*ar-0.62179f*ag-0.08326f*ab;g=-0.13026f*ar+1.14080f*ag-0.01055f*ab;b=-0.02400f*ar-0.12897f*ag+1.15297f*ab;
			}
			(*pixels)[y*image.size.x+x]=viewport39::Sample(r,g,b,row[sx+3]);
		}
	}
	image.pixels=pixels;image.loaded=true;
	if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Decode,_diagnosticId,String(image.url.ToString())+String(" size=")+String::IntToString(image.size.x)+String("x")+String::IntToString(image.size.y),_diagnosticContext);
	return maxon::OK;
}
maxon::Result<void> ViewportTextureProvider::Prepare(const maxon::JobRef& parent)
{
	iferr_scope;
	for(auto& image:_images) {Decode(image,parent) iferr_return;if(parent.IsCancelled()) return maxon::OK;}
    // N8: Noise/Voronoi are evaluated by the CPU port of the pinned Cycles kernels
    // (material_viewport_noise.inc); no constant fallback is needed any more.
	for(auto& program:_programs) for(const auto& node:program.nodes)
		if(delta::material::IsImageTexture(node.type) && (node.image<0 || node.image>=_images.GetCount() || !_images[node.image].loaded))
		{
			if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Rejected,_diagnosticId,String("Image unavailable for channel ")+String(program.id.ToString()),_diagnosticContext);
			if(_single && node.image>=0 && node.image<_images.GetCount())
				FeedbackDeferred(FeedbackLevel::Info,"preview.node"_s,String("Node preview image could not be decoded: ")+String(_images[node.image].url.ToString()));
			program.ready=false;
		}
	Int width=1,height=1;for(const auto& image:_images) if(image.loaded){width=Max(width,image.size.x);height=Max(height,image.size.y);}
	maxon::IntVector2d size=_requested;
	if(_resize==Int(maxon::nodes::PREVIEWIMAGEREQUEST::TextureResize::OFF)) size=maxon::IntVector2d(width,height);
	else if(_resize==Int(maxon::nodes::PREVIEWIMAGEREQUEST::TextureResize::DONT_ENLARGE)) size=maxon::IntVector2d(Min(size.x,width),Min(size.y,height));
	// Source cache <= 8 * 1024^2 RGBA floats; pending output <= 128 MiB.
	const Float outputBytes=Float(size.x)*Float(size.y)*16*Float(Max(Int(1),_programs.GetCount()));
	if(outputBytes>128.0*1024*1024)
	{
		const Float scale=Sqrt((128.0*1024*1024)/outputBytes);
		size=maxon::IntVector2d(Max(Int(1),Int(Float(size.x)*scale)),Max(Int(1),Int(Float(size.y)*scale)));
	}
	maxon::BaseArray<maxon::IntVector2d> reversed;
	reversed.Append(size) iferr_return;
	while(_progressive && size.x>64 && size.y>64)
	{
		size=maxon::IntVector2d(Max(Int(1),size.x/2),Max(Int(1),size.y/2));reversed.Append(size) iferr_return;
	}
	while(reversed.Pop(&size)) {_resolutions.Append(size) iferr_return;}
	_prepared=true;return maxon::OK;
}

maxon::nodes::SampleFloat32 ViewportTextureProvider::Input(const ViewportChannelProgram& p,UInt32 id,
	UInt32 socket,Float u,Float v,UInt32 depth,ViewportEvaluation& cache) const
{
	if(id>=UInt32(p.nodes.GetCount()) || socket>=18) return viewport39::Pixel(Vector(0));
	const auto& node=p.nodes[id];
	return node.from[socket]?Evaluate(p,node.from[socket],node.outputs[socket],u,v,depth+1,cache):viewport39::Pixel(node.values[socket]);
}
maxon::nodes::SampleFloat32 ViewportTextureProvider::Evaluate(const ViewportChannelProgram& p,UInt32 id,
	UInt32 output,Float u,Float v,UInt32 depth,ViewportEvaluation& cache) const
{
	if(!id || id>=UInt32(p.nodes.GetCount()) || output>=7 || depth>64) return viewport39::Pixel(p.fallback);
	// Shared DAG branches are evaluated once per output and texel. Repeated
	// Mix/Multiply references must not expand into exponential recursive work.
	if(cache.stamps[id][output]==cache.generation) return cache.samples[id][output];
	const auto sample=EvaluateNode(p,id,output,u,v,depth,cache);
	cache.samples[id][output]=sample;cache.stamps[id][output]=cache.generation;return sample;
}
maxon::nodes::SampleFloat32 ViewportTextureProvider::EvaluateNode(const ViewportChannelProgram& p,UInt32 id,
	UInt32 output,Float u,Float v,UInt32 depth,ViewportEvaluation& cache) const
{
	namespace q=viewport39;namespace m=delta::material;
	if(!id || id>=UInt32(p.nodes.GetCount()) || depth>64) return q::Pixel(p.fallback);
	const auto& n=p.nodes[id];
 // Node thumbnails use a unit XY plane in a world/object frame. Real viewport
 // texture exchange rejects spatial projections in Snapshot instead of baking
 // this illustrative plane onto a mesh and claiming object-space correctness.
 if(n.type==m::GeometryInfo)return q::Pixel(output==1 || output==3?Vector(0,0,1):Vector(u,v,0));
 if(n.type==m::TextureCoordinate)return q::Pixel(output==1?Vector(0,0,1):Vector(u,v,0));
 if(n.type==m::VectorTransform)return Input(p,id,4,u,v,depth,cache);
 if(n.type==m::SeparateXYZ){const auto c=Input(p,id,1,u,v,depth,cache);return q::Pixel(Vector(output==0?c.x:(output==1?c.y:c.z)));}
 if(n.type==m::CombineXYZ)return q::Pixel(Vector(q::Grey(Input(p,id,1,u,v,depth,cache)),q::Grey(Input(p,id,2,u,v,depth,cache)),q::Grey(Input(p,id,3,u,v,depth,cache))));
 if(n.type==m::MappingTyped)
 {
  const auto sample=Input(p,id,5,u,v,depth,cache);Vector source(sample.x,sample.y,sample.z);
  const auto loc=Input(p,id,1,u,v,depth,cache),rot=Input(p,id,2,u,v,depth,cache),scl=Input(p,id,3,u,v,depth,cache);
  const Vector location(loc.x,loc.y,loc.z),scale(scl.x,scl.y,scl.z);
  const Matrix rotation=MatrixRotZ(rot.z)*MatrixRotY(rot.y)*MatrixRotX(rot.x);
  const auto divide=[&](const Vector& a)->Vector{return Vector(scale.x?a.x/scale.x:0,scale.y?a.y/scale.y:0,scale.z?a.z/scale.z:0);};
  Vector mapped;
  switch(UInt32(n.values[4].x))
  {
   case 1:mapped=divide((~rotation)*(source-location));break;
   case 3:mapped=rotation*divide(source);{const Float length=mapped.GetLength();if(length>1e-12)mapped/=length;}break;
   default:mapped=rotation*Vector(source.x*scale.x,source.y*scale.y,source.z*scale.z);if(n.values[4].x==0)mapped+=location;break;
  }
  return q::Pixel(mapped);
 }
	if(n.type==m::ParticleColor || n.type==m::ParticleAlpha) return q::Pixel(Vector(1));
	// UV bake has no mesh corners: Vertex Color / Vertex Map read as white (Cycles renders them).
	if(n.type==m::VertexAttribute || n.type==m::ColorAttribute) return q::Pixel(Vector(1));
    if(n.type==m::ColorRamp) {
        if(n.ramp.GetCount()!=m::kRampSamples)return q::Pixel(p.fallback);
        // Unit() passes NaN through; a NaN/Inf factor (float/EXR input) must not
        // become an undefined integer index into the 256-sample table.
        Float factor=q::Grey(Input(p,id,1,u,v,depth,cache));
        if(!(factor>=0))factor=0;else if(factor>1)factor=1;
        const Float value=factor*(m::kRampSamples-1);
        const Int a=ClampValue(Int(Floor(value)),Int(0),Int(m::kRampSamples-1)),b=Min(Int(m::kRampSamples-1),a+1);
        const auto sample=n.values[3].x!=0?q::Blend(n.ramp[a],n.ramp[b],value-Float(a)):n.ramp[a];
        return output==1?q::Pixel(Vector(sample.w)):sample;
    }
	if(n.type==m::GradientTexture)
	{
		// Cycles kernel/svm/gradient.h; wire type order Linear..Radial (Blender UI).
		const auto c=n.from[1]?Input(p,id,1,u,v,depth,cache):q::Sample(Float32(u),Float32(v),0,1);
		const Float x=c.x,y=c.y,z=c.z,r=Max(0.0,0.999999-Sqrt(x*x+y*y+z*z));
		Float f=0;
		switch(Int(n.values[2].x))
		{
			case 0: f=x; break;
			case 1: {const Float a=Max(0.0,x);f=a*a;break;}
			case 2: {const Float a=ClampValue(x,0.0,1.0),t=a*a;f=3*t-2*t*a;break;}
			case 3: f=(x+y)*.5; break;
			case 4: f=r; break;
			case 5: f=r*r; break;
			case 6: f=ATan2(y,x)/(2*3.141592653589793)+.5; break;
			default: break;
		}
		if(!(f>=0)) f=0; else if(f>1) f=1;
		return q::Pixel(Vector(f));
	}
	if(m::IsProceduralTexture(n.type) && n.type!=m::GradientTexture)
	{
		// CPU port of the Cycles kernels (material_viewport_noise.inc). Wire socket
		// layouts: material_nodes_ext_wire.inc; words are stored in values[socket].x.
		const auto c=n.from[1]?Input(p,id,1,u,v,depth,cache):q::Sample(Float32(u),Float32(v),0,1);
		auto scalar=[&](UInt32 socket)->float {return float(q::Grey(Input(p,id,socket,u,v,depth,cache)));};
		auto color=[&](UInt32 socket)->cyclesnoise::F3 {const auto s=Input(p,id,socket,u,v,depth,cache);return {float(s.x),float(s.y),float(s.z)};};
		auto word=[&](UInt32 socket)->Int32 {return Int32(n.values[socket].x);};
		auto rgb=[](const cyclesnoise::F3& r){return q::Sample(r.x,r.y,r.z,1);};
		auto grey=[](float f){return q::Pixel(Vector(f));};
		const cyclesnoise::F3 co{c.x,c.y,c.z};
		switch(n.type)
		{
			case m::NoiseTexture:
			{
				// 1 vector, 2 scale, 3 detail, 4 roughness, 5 lacunarity, 6 distortion, 7 normalize,
				// 8 dimensions (0 = 1D), 9 type, 10 W, 11 offset, 12 gain.
				cyclesnoise::NoiseParams k;
				k.scale=scalar(2);k.detail=scalar(3);k.roughness=scalar(4);k.lacunarity=scalar(5);k.distortion=scalar(6);
				k.normalize=word(7)!=0;k.dimensions=word(8)+1;k.type=word(9);k.w=scalar(10);k.offset=scalar(11);k.gain=scalar(12);
				const auto r=cyclesnoise::NoiseTexture(co,k,output==1);
				return output==1?rgb(r):grey(r.x);
			}
			case m::VoronoiTexture:
			{
				// 1 vector, 2 scale, 3 detail, 4 roughness, 5 lacunarity, 6 randomness, 7 dimensions,
				// 8 feature, 9 metric, 10 normalize, 11 W, 12 smoothness, 13 exponent.
				cyclesnoise::VoronoiParams k;
				k.scale=scalar(2);k.detail=scalar(3);k.roughness=scalar(4);k.lacunarity=scalar(5);k.randomness=scalar(6);
				k.feature=word(8);k.metric=word(9);k.normalize=word(10)!=0;k.smoothness=scalar(12);k.exponent=scalar(13);
				const auto r=cyclesnoise::VoronoiTexture(co,scalar(11),word(7)+1,k);
				switch(output)
				{
					case 1:return rgb(r.color);
					case 2:return q::Sample(r.position[0],r.position[1],r.position[2],1);
					case 3:return grey(r.position[3]);
					case 4:return grey(r.radius);
					default:return grey(r.distance);
				}
			}
			case m::CheckerTexture:
			{
				const float f=cyclesnoise::Checker(cyclesnoise::Mul(co,scalar(4)));
				return output==1?grey(f):rgb(color(f==1.0f?2:3));
			}
			case m::WaveTexture:
			{
				const float f=cyclesnoise::Wave(word(8),word(9),word(10),word(11),cyclesnoise::Mul(co,scalar(2)),scalar(3),
					cyclesnoise::Clamp(scalar(4),0.0f,15.0f),scalar(5),scalar(6),scalar(7));
				return grey(f);
			}
			case m::MagicTexture:
			{
				const auto r=cyclesnoise::Magic(co,scalar(2),word(4),scalar(3));
				return output==1?grey((r.x+r.y+r.z)/3.0f):rgb(r);
			}
			case m::BrickTexture:
			{
				// 11 offset and 13 squash are node properties (no input link).
				const auto f=cyclesnoise::Brick(cyclesnoise::Mul(co,scalar(5)),scalar(6),scalar(7),scalar(8),scalar(9),scalar(10),
					float(n.values[11].x),word(12),float(n.values[13].x),word(14));
				if(output==1) return grey(f.y);
				cyclesnoise::F3 base=color(2);
				if(f.y!=1.0f) {const auto c2=color(3);base={(1.0f-f.x)*base.x+f.x*c2.x,(1.0f-f.x)*base.y+f.x*c2.y,(1.0f-f.x)*base.z+f.x*c2.z};}
				const auto mortar=color(4);
				return rgb({base.x*(1.0f-f.y)+mortar.x*f.y,base.y*(1.0f-f.y)+mortar.y*f.y,base.z*(1.0f-f.y)+mortar.z*f.y});
			}
			case m::WhiteNoiseTexture:
			{
				const Int32 dimensions=word(3)+1;
				return output==1?rgb(cyclesnoise::WhiteNoiseColor(dimensions,co,scalar(2))):grey(cyclesnoise::WhiteNoiseValue(dimensions,co,scalar(2)));
			}
			case m::GaborTexture:
			{
				// Orientation 2D arrives in radians (plugin converts the authored degrees).
				const auto r=cyclesnoise::Gabor(co,scalar(2),scalar(3),scalar(4),scalar(5),color(6),word(7));
				return grey(output==2?r.z:(output==1?r.y:r.x));
			}
			default:break;
		}
	}
	if(n.type==m::UvMap) return q::Sample(Float32(u),Float32(v),0,1);
	if(n.type==m::Mapping)
	{
		const auto source=n.from[4]?Input(p,id,4,u,v,depth,cache):q::Sample(Float32(u),Float32(v),0,1);
		const Vector scale=n.values[3],r=n.values[2];
		const Vector scaled(source.x*scale.x,source.y*scale.y,source.z*scale.z);
		return q::Pixel((MatrixRotZ(r.z)*MatrixRotY(r.y)*MatrixRotX(r.x))*scaled+n.values[1]);
	}
	if(m::IsImageTexture(n.type))
	{
		if(n.image<0 || n.image>=_images.GetCount() || !_images[n.image].loaded) return q::Pixel(p.fallback);
		const auto& image=_images[n.image];
		const UInt32 socket=n.type==m::ImageTextureProjected?8:6;
  const auto source=n.from[socket]?Input(p,id,socket,u,v,depth,cache):q::Sample(Float32(u),Float32(v),0,1);
  Float x=source.x,y=source.y;
  if(n.type==m::ImageTextureProjected)
  {
   const UInt32 projection=UInt32(n.values[6].x);
   if(projection==1){x=1-source.y;y=source.x;} // +Z normal on the thumbnail plane.
   else if(projection==2 || projection==3)
   {
    const Float length=Sqrt(source.x*source.x+source.y*source.y+(projection==2?source.z*source.z:0));
    x=length>0?.5-ATan2(source.x,source.y)/(2*3.141592653589793):0;
    y=length>0?(projection==2?1-ACos(ClampValue(Float(source.z)/length,-1.0,1.0))/3.141592653589793:(source.z+1)*.5):0;
   }
  }
		if(!(x>=-1e12 && x<=1e12 && y>=-1e12 && y<=1e12)) return q::Pixel(p.fallback);
		if(n.extension==2 && (x<0 || x>1 || y<0 || y>1)) return q::Sample(0,0,0,0);
		auto wrap=[&](Float a)->Float
		{
			if(n.extension==1 || n.extension==2) return q::Unit(a);
			const Float tile=Floor(a),fraction=a-tile;
			return n.extension==3 && (Int64(tile)&1)?1-fraction:fraction;
		};
		x=wrap(x)*Float(image.size.x)-.5;y=wrap(y)*Float(image.size.y)-.5;
		auto texel=[&](Int a,Int b)->q::Sample
		{
			if(n.extension==2 && (a<0 || b<0 || a>=image.size.x || b>=image.size.y)) return q::Sample(0,0,0,0);
			auto index=[&](Int i,Int count)->Int
			{
				if(n.extension==0) {i%=count;return i<0?i+count:i;}
				return Max(Int(0),Min(count-1,i));
			};
			auto value=(*image.pixels)[index(b,image.size.y)*image.size.x+index(a,image.size.x)];
			if(n.alpha==4) value.w=1; // Ignore file alpha before Clip filtering.
			return value;
		};
		q::Sample sample;
		if(n.interpolation==0) sample=texel(Int(Floor(x+.5)),Int(Floor(y+.5)));
		else
		{
			const Int a=Int(Floor(x)),b=Int(Floor(y));
			sample=q::Blend(q::Blend(texel(a,b),texel(a+1,b),x-Float(a)),q::Blend(texel(a,b+1),texel(a+1,b+1),x-Float(a)),y-Float(b));
		}
		// The Image API supplies its decoded alpha. Explicit premultiplied mode
		// is unassociated here; auto follows SDK decoding, packed/ignore stay raw.
		if(n.alpha==2 && sample.w>1e-8) {sample.x/=sample.w;sample.y/=sample.w;sample.z/=sample.w;}
		return output==1?q::Pixel(Vector(sample.w)):sample;
	}
	if(n.type==m::NormalMap)
	{
		const auto c=Input(p,id,5,u,v,depth,cache);const Float strength=Max(0.0,q::Grey(Input(p,id,1,u,v,depth,cache)));
		Vector normal(2*c.x-1,2*c.y-1,2*c.z-1);
		if(n.values[4].x!=0) normal.y=-normal.y;
		normal=Vector(normal.x*strength,normal.y*strength,1+(normal.z-1)*strength);
		const Float length=normal.GetLength();normal=length>1e-12?normal/length:Vector(0,0,1);
		return q::Pixel(normal*.5+Vector(.5));
	}
	// A metric height-to-normal conversion needs the object's surface derivatives.
	// Preserve a connected Normal Map and leave height bump to Cycles IPR.
	if(n.type==m::Bump) return n.from[6]?Input(p,id,6,u,v,depth,cache):q::Pixel(Vector(.5,.5,1));
	if(n.type==m::RgbToBw) return q::Pixel(Vector(q::Grey(Input(p,id,1,u,v,depth,cache))));
	if(n.type==m::RgbSplit)
	{
		const auto c=Input(p,id,1,u,v,depth,cache);return q::Pixel(Vector(output==0?c.x:output==1?c.y:c.z));
	}
	if(n.type==m::MaskMultiply) return q::Pixel(Vector(q::Grey(Input(p,id,1,u,v,depth,cache))*q::Grey(Input(p,id,2,u,v,depth,cache))));
	if(n.type==m::ColorAdjust)
	{
		const auto a=Input(p,id,1,u,v,depth,cache),b=Input(p,id,2,u,v,depth,cache),c=Input(p,id,3,u,v,depth,cache);
		return q::Sample(a.x*b.x+c.x,a.y*b.y+c.y,a.z*b.z+c.z,a.w);
	}
	if(n.type==m::MixColor) return q::Blend(Input(p,id,2,u,v,depth,cache),Input(p,id,3,u,v,depth,cache),q::Unit(q::Grey(Input(p,id,1,u,v,depth,cache))));
	if(n.type==m::VectorMath)
	{
		const auto sv=[&](UInt32 s)->Vector{const auto x=Input(p,id,s,u,v,depth,cache);return Vector(x.x,x.y,x.z);};
		Vector vec;Float val=0;
		q::CyclesVectorMath(UInt32(n.values[5].x),sv(1),sv(2),sv(3),q::Grey(Input(p,id,4,u,v,depth,cache)),vec,val);
		return q::Pixel(output==1?Vector(val):vec);
	}
	if(n.type==m::ScalarMath)
	{
		Float r=q::CyclesMath(UInt32(n.values[4].x),q::Grey(Input(p,id,1,u,v,depth,cache)),q::Grey(Input(p,id,2,u,v,depth,cache)),q::Grey(Input(p,id,3,u,v,depth,cache)));
		if(n.values[5].x!=0) r=q::Unit(r);
		return q::Pixel(Vector(r));
	}
	// Fresnel / Layer Weight need a view angle: the plane preview shows a front-facing
	// unit sphere seen head-on (normal input ignored); outside the disc is transparent.
	if(_single && (n.type==m::Fresnel || n.type==m::LayerWeight))
	{
		const Float x=2*u-1,y=2*v-1,r2=x*x+y*y;
		if(r2>1)return q::Sample(0,0,0,0);
		const Float cosi=Sqrt(1-r2),k=q::Grey(Input(p,id,1,u,v,depth,cache));
		if(n.type==m::Fresnel)return q::Pixel(Vector(q::FresnelDielectric(cosi,Max(k,1e-5))));
		if(output==0)return q::Pixel(Vector(q::FresnelDielectric(cosi,1/Max(1-k,1e-5))));
		Float facing=cosi;
		if(k!=.5){const Float b=ClampValue(k,0.0,1-1e-5);facing=Pow(facing,b<.5?2*b:.5/(1-b));}
		return q::Pixel(Vector(1-facing));
	}
	// MaterialNodes=13 colour/converter nodes, formulas of the Cycles SVM kernels.
	if(n.type==m::HueSaturation)
	{
		const auto in=Input(p,id,5,u,v,depth,cache);Vector hsv=q::RgbToHsv(q::SampleRgb(in));
		hsv.x=hsv.x+q::Grey(Input(p,id,1,u,v,depth,cache))+.5;hsv.x-=Floor(hsv.x);
		hsv.y=q::Unit(hsv.y*q::Grey(Input(p,id,2,u,v,depth,cache)));hsv.z*=q::Grey(Input(p,id,3,u,v,depth,cache));
		const auto out=q::Blend(in,q::Pixel(q::HsvToRgb(hsv),in.w),q::Grey(Input(p,id,4,u,v,depth,cache)));
		return q::Sample(Max(out.x,0.0f),Max(out.y,0.0f),Max(out.z,0.0f),in.w);
	}
	if(n.type==m::BrightContrast)
	{
		const auto in=Input(p,id,1,u,v,depth,cache);const Float contrast=q::Grey(Input(p,id,3,u,v,depth,cache));
		const Float a=1+contrast,b=q::Grey(Input(p,id,2,u,v,depth,cache))-contrast*.5;
		return q::Sample(Float32(Max(a*in.x+b,0.0)),Float32(Max(a*in.y+b,0.0)),Float32(Max(a*in.z+b,0.0)),in.w);
	}
	if(n.type==m::GammaNode)
	{
		const auto in=Input(p,id,1,u,v,depth,cache);const Float g=q::Grey(Input(p,id,2,u,v,depth,cache));
		const auto power=[g](Float32 c)->Float32{return c>0?Float32(Pow(Float(c),g)):c;};
		return q::Sample(power(in.x),power(in.y),power(in.z),in.w);
	}
	if(n.type==m::InvertNode)
	{
		const auto in=Input(p,id,2,u,v,depth,cache);
		return q::Blend(in,q::Sample(1-in.x,1-in.y,1-in.z,in.w),q::Grey(Input(p,id,1,u,v,depth,cache)));
	}
	if(n.type==m::MapRange)
	{
		const auto s=[&](UInt32 socket){return q::Grey(Input(p,id,socket,u,v,depth,cache));};
		return q::Pixel(Vector(q::MapRange(s(1),s(2),s(3),s(4),s(5),s(6),UInt32(n.values[7].x),n.values[8].x!=0)));
	}
	if(n.type==m::ClampNode)
	{
		const Float value=q::Grey(Input(p,id,1,u,v,depth,cache)),lo=q::Grey(Input(p,id,2,u,v,depth,cache)),hi=q::Grey(Input(p,id,3,u,v,depth,cache));
		return q::Pixel(Vector(UInt32(n.values[4].x)==1 && lo>hi?q::ClampRange(value,hi,lo):q::ClampRange(value,lo,hi)));
	}
	if(n.type==m::SeparateColor)
	{
		const Vector c=q::SampleRgb(Input(p,id,1,u,v,depth,cache));const UInt32 mode=UInt32(n.values[2].x);
		const Vector s=mode==1?q::RgbToHsv(c):(mode==2?q::RgbToHsl(c):c);
		return q::Pixel(Vector(output==0?s.x:(output==1?s.y:s.z)));
	}
	if(n.type==m::CombineColor)
	{
		const Vector c(q::Grey(Input(p,id,1,u,v,depth,cache)),q::Grey(Input(p,id,2,u,v,depth,cache)),q::Grey(Input(p,id,3,u,v,depth,cache)));
		const UInt32 mode=UInt32(n.values[4].x);
		return q::Pixel(mode==1?q::HsvToRgb(c):(mode==2?q::HslToRgb(c):c));
	}
	if(n.type==m::Color || n.type==m::Value) return q::Pixel(n.values[1]);
	return q::Pixel(p.fallback);
}

MAXON_METHOD maxon::Result<void> ViewportTextureProvider::ComputeIteration(const maxon::JobRef parent)
{
	iferr_scope_handler
	{
		viewportdiag43::Error(_diagnosticId,"ComputeIteration",err,_diagnosticContext);
		_pending.Reset();_terminal=true;return maxon::OK;
	};
	if(_terminal) return maxon::OK;
	if(parent.IsCancelled()) {if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Cancelled,_diagnosticId,"ComputeIteration entry"_s,_diagnosticContext);return maxon::OK;}
	if(!_prepared) {Prepare(parent) iferr_return;}
	if(parent.IsCancelled() || !_prepared || _last+1>=_resolutions.GetCount()) return maxon::OK;
	const auto size=_resolutions[_last+1];
	if(size.x<1 || size.y<1 || size.x>2048 || size.y>2048) return maxon::OK;
	for(const auto& program:_programs)
	{
		auto pixels=NewObj(maxon::nodes::SamplesFloat32) iferr_return;pixels->Resize(size.x*size.y) iferr_return;
		// N8: rows run on all CPU cores. Each row owns its DAG cache; programs and
		// decoded images are read-only here. Procedural Noise/Voronoi dominate the cost.
		std::atomic<Bool> cancelled{false};
		maxon::ParallelFor::Dynamic(Int(0),size.y,[&](Int y)
		{
			if(cancelled.load(std::memory_order_relaxed)) return;
			if(parent.IsCancelled()) {cancelled.store(true,std::memory_order_relaxed);return;}
			ViewportEvaluation cache; // ~15 KB per row on the job stack, as before.
			ComputeRow(program,cache,*pixels,size,y);
		});
		if(cancelled.load()) {if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Cancelled,_diagnosticId,"ComputeIteration row"_s,_diagnosticContext);_pending.Reset();return maxon::OK;}
		auto& result=_pending.Append() iferr_return;result.id=program.id;result.size=size;result.pixels=pixels;
	}
	++_last;
	if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Compute,_diagnosticId,String("iteration=")+String::IntToString(_last)+String(" images=")+String::IntToString(_pending.GetCount()),_diagnosticContext);
	return maxon::OK;
}
void ViewportTextureProvider::ComputeRow(const ViewportChannelProgram& program,ViewportEvaluation& cache,
	maxon::nodes::SamplesFloat32& pixels,const maxon::IntVector2d& size,Int y) const
{
			for(Int x=0;x<size.x;++x)
			{
				const Float u=(Float(x)+.5)/Float(size.x),v=(Float(y)+.5)/Float(size.y);
				++cache.generation;
				auto sample=viewport39::Pixel(program.presentedFallback);
				if(program.ready)
				{
					sample=program.socket?Input(program,program.root,program.socket,u,v,0,cache):Evaluate(program,program.root,program.output,u,v,0,cache);
					if(program.scalar) sample=viewport39::Pixel(Vector(viewport39::Grey(sample)));
					if(program.operation==1) sample=viewport39::Pixel(Vector(1-viewport39::Unit(viewport39::Grey(sample))));
					else if(program.operation==2) {const Float metal=viewport39::Unit(viewport39::Grey(sample));sample=viewport39::Pixel(Vector((1-metal)*program.factor+metal));}
					else if(program.operation==3) sample=viewport39::Pixel(Vector(1-program.factor)+viewport39::SampleRgb(sample)*program.factor);
				}
				if(!(sample.x>=-1e30f && sample.x<=1e30f && sample.y>=-1e30f && sample.y<=1e30f && sample.z>=-1e30f && sample.z<=1e30f)) sample=viewport39::Pixel(program.presentedFallback);
				sample.w=1; // Opacity is the separate VIEWPORTMATERIAL::ALPHA channel.
				pixels[y*size.x+x]=sample;
			}
}
MAXON_METHOD maxon::Result<maxon::nodes::PreviewImageProviderOutput> ViewportTextureProvider::TakeOutput()
{
	iferr_scope_handler {viewportdiag43::Error(_diagnosticId,"TakeOutput",err,_diagnosticContext);return err;};
	maxon::nodes::PreviewImageProviderOutput output;
	// An empty poll before ComputeIteration is not completion. Publish final only
	// after the last scheduled iteration or an explicit terminal failure.
	const Bool final=_terminal || (_prepared && _last+1>=_resolutions.GetCount());
	Int emitted=0;
	for(const auto& result:_pending)
	{
		if(!result.pixels || result.size.x<1 || result.size.y<1 || result.pixels->GetCount()!=result.size.x*result.size.y) continue;
		maxon::nodes::PreviewImageProviderOutputImage image;
		image._imageSize=result.size;image._samplesFloat32Linear=result.pixels;image._isFinal=final;
		if(_single) {output.SetResult(image) iferr_return;++emitted;break;}
		output.SetArrayResult(result.id,image) iferr_return;++emitted;
	}
	if(viewportdiag43::Enabled())viewportdiag43::Record(viewportdiag43::Output,_diagnosticId,String("pending_images=")+String::IntToString(_pending.GetCount())+String(" emitted_images=")+String::IntToString(emitted)+String(" final=")+String::IntToString(final),_diagnosticContext);
	_pending.Reset();output._currentIterationIndex=Max(Int(0),_last);
	output._iterationCount=Max(Int(1),_resolutions.GetCount());output._isFinal=final;return output;
}

// N7: node-editor/Attribute Manager 2D preview for texture and color nodes. The
// subject is captured like a viewport Solo (unlit, UV square 0..1) and drawn by
// the same CPU evaluator, so profiles, ramps and UV transforms match the viewport.
// Noise/Voronoi use the CPU Cycles port (N8). Closures and unsupported nodes keep the swatch.
maxon::Result<Bool> ConfigureNodeTexturePreview(maxon::DataDictionaryObjectRef request,const maxon::GraphNode& subject)
{
	iferr_scope;
	namespace v=viewport39;
	namespace m=delta::material;
	if(!subject.IsValid()) return false;
	if(!v::Enabled()) {FeedbackDeferred(FeedbackLevel::Info,"preview.node"_s,"Node previews are off: CYCLEX_VIEWPORT_TEXTURES=0."_s);return false;}
	// SDK: SUBJECT is either the node itself or directly its output (sampling) port.
	// Node Editor/Attribute Manager thumbnails pass the port; preview exactly that output.
	maxon::GraphNode node=subject;
	maxon::Id output;
	const auto skip=[&](const String& reason)->Bool
	{
		FeedbackContext c;c.path=String(subject.GetPath().ToString());
		FeedbackDeferred(FeedbackLevel::Info,"preview.node.skip"_s,String("Node preview not handled: ")+reason+
			String(" kind=")+String::IntToString(Int64(subject.GetKind())),c);
		return false;
	};
	if(subject.GetKind()==maxon::NODE_KIND::OUTPORT)
	{
		node=subject.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
		output=static_cast<const maxon::Id&>(subject.GetId());
	}
	else if(subject.GetKind()!=maxon::NODE_KIND::NODE) return skip("subject is neither node nor output port"_s);
	if(!node.IsValid()) return skip("no owner node"_s);
	MaterialGraphData data;GraphCapture capture(data);capture.viewport=true;
	// Relative image paths need the document folder; read it only on the main thread,
	// otherwise use the folder the main-thread timer cached.
	if(GeIsMainThreadAndNoDrawThread()) capture.document=GetActiveDocument();
	else {capture.documentDirectory=viewportdiag43::PreviewDocumentDirectory();viewportdiag43::PreviewFrame(capture.documentFrame,capture.documentFps);}
	const auto asset=capture.Asset(node) iferr_return;
	const UInt32 type=GraphCapture::NodeType(asset);
	const Bool supported=type==m::ImageTexture || type==m::GradientTexture || type==m::ColorRamp ||
		type==m::MixColor || type==m::ColorAdjust || type==m::MaskMultiply || type==m::RgbToBw ||
		type==m::RgbSplit || type==m::NormalMap || type==m::Bump || m::IsProceduralTexture(type) || type==m::ScalarMath || type==m::VectorMath ||
		(type>=m::HueSaturation && type<=m::CombineColor) || type==m::SeparateXYZ || type==m::CombineXYZ ||
		type==m::Mapping || type==m::MappingTyped || type==m::UvMap || type==m::TextureCoordinate || type==m::ImageTextureProjected ||
		type==m::Fresnel || type==m::LayerWeight;
	if(!supported)
	{
		// Closures keep the swatch by design; only report assets we do not recognise at all.
		if(!type) return skip(String("unknown asset ")+String(asset.ToString()));
		return false;
	}
	if(output.IsEmpty())
	{
		if(type==m::ImageTexture) output=maxon::Id("color");
		else if(type==m::MaskMultiply) output=maxon::Id("value");
		else if(type==m::NormalMap || type==m::Bump) output=maxon::Id("normal");
		else
		{
			// Other nodes: the first declared output is the one Blender shows too.
			node.GetOutputs().GetChildren([&](const maxon::GraphNode& port)->maxon::Result<Bool>
				{output=static_cast<const maxon::Id&>(port.GetId());return false;}) iferr_return;
		}
	}
	if(output.IsEmpty()) return skip("no output port"_s);
	// Report why a texture node falls back to the flat swatch (job thread: deferred).
	const auto refuse=[&](const String& reason)->Bool
	{
		FeedbackContext c;c.path=String(node.GetPath().ToString());
		FeedbackDeferred(FeedbackLevel::Info,"preview.node"_s,String("Node preview uses the flat swatch: ")+reason+String(" output=")+String(output.ToString()),c);
		return false;
	};
	GraphCapture::Spec from;
	iferr(from=capture.VisitNode(node,output,capture.global,1))
		return refuse(String("capture failed: ")+String(err.ToString()));
	if(capture.result.pendingImages) return refuse("image is still loading"_s);
	if(!from.id) return refuse(capture.result.inputRejected?"input rejected"_s:"no translated output"_s);
	UInt64 hash=14695981039346656037ull;
	const auto program=v::Snapshot(capture,from.id,0,from.type,Vector(.5),hash,true) iferr_return;
	maxon::DataDictionary channels;
	channels.Set(v::kNodePreviewChannel,program) iferr_return;
	request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::PROVIDER,ViewportTextureProvider::GetClass()) iferr_return;
	request.Set(v::kPlan,channels) iferr_return;
	request.Set(v::kNodePreview,true) iferr_return;
	{
		FeedbackContext c;c.path=String(node.GetPath().ToString());
		FeedbackDeferred(FeedbackLevel::Info,"preview.node"_s,String("Node preview configured: type=")+String::IntToString(Int64(type))+
			String(" output=")+String(output.ToString())+String(" dynamic=")+String::IntToString(program.Get(v::kDynamic,false)?1:0),c);
	}
	return true;
}
