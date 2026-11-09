// SPDX-License-Identifier: GPL-3.0-or-later
// N10: instant CPU shader ball. Reuses the viewport exchange (MaterialViewport) for PBR
// channels and its texture provider for baked dynamic channels, then shades an
// analytic sphere: Lambert + GGX under a procedural studio (two soft boxes), over a
// checker backdrop. An approximation by design; Cycles replaces it (N9/N11).
namespace quickball
{
namespace View = maxon::NODESPACE::EXCHANGE::BUNDLE::VIEWPORTMATERIAL;

static maxon::Result<maxon::GraphNode> EndNode(const maxon::nodes::NodesGraphModelRef& graph)
{
	iferr_scope;
	maxon::GraphNode found;
	for(const maxon::Id& asset:{kMaterialOutput,kStandardSurface,kSurface})
	{
		maxon::GraphModelHelper::FindNodesByAssetId(graph,asset,true,
			[&](const maxon::GraphNode& node)->Bool {found=node;return false;}) iferr_return;
		if(found.IsValid()) break;
	}
	return found;
}
// Constant value of an exchange parameter, or its presented fallback when dynamic.
template<typename T,typename KEY>
static maxon::Result<T> Value(const maxon::DataDictionary& parameters,KEY&& key,const T& fallback,
	maxon::BaseArray<maxon::Id>& dynamic)
{
	iferr_scope;
	T result=fallback;
	iferr(const auto p=maxon::nodes::MaterialExchangeInterface::Extract<T>(parameters,key)) {}
	else
	{
		if(!p._isConstant) {dynamic.Append(maxon::Id(key.Get())) iferr_return;}
		result=p._value;
	}
	return result;
}
} // namespace quickball

// Graph reads only; called from ShaderBallPreview::Initialize like the SDK example's clone.
maxon::Result<void> QuickBallSetup(QuickBall& q,const maxon::nodes::NodesGraphModelRef& graph,Bool bake)
{
	iferr_scope;
	namespace qb=quickball;
	q=QuickBall();
	const auto end=qb::EndNode(graph) iferr_return;
	if(!end.IsValid()) return maxon::OK;
	const auto exchange=MaterialViewport::GetClass().Create() iferr_return;
	exchange.Initialize(maxon::nodes::MATERIALEXCHANGE::INTENT_VIEWPORT.GetId(),qb::View::GetId(),graph,end.GetPath(),maxon::NodePath()) iferr_return;
	const auto parameters=exchange.GetMaterialParameters() iferr_return;
	maxon::BaseArray<maxon::Id> dynamic;
	const auto base=qb::Value<maxon::Color>(parameters,qb::View::BASE_COLOR,maxon::Color(.8),dynamic) iferr_return;
	const Float baseWeight=qb::Value<Float>(parameters,qb::View::BASE_COLOR_WEIGHT,1.0,dynamic) iferr_return; // = 1 - metal
	q.rough=qb::Value<Float>(parameters,qb::View::SPECULAR_ROUGHNESS,.5,dynamic) iferr_return;
	const Float specWeight=qb::Value<Float>(parameters,qb::View::SPECULAR_COLOR_WEIGHT,.5,dynamic) iferr_return;
	const auto emission=qb::Value<maxon::Color>(parameters,qb::View::EMISSION_COLOR,maxon::Color(0),dynamic) iferr_return;
	q.emissionWeight=qb::Value<Float>(parameters,qb::View::EMISSION_COLOR_WEIGHT,0.0,dynamic) iferr_return;
	q.alpha=qb::Value<Float>(parameters,qb::View::ALPHA,1.0,dynamic) iferr_return;
	q.transmission=qb::Value<Float>(parameters,qb::View::TRANSMISSIVITY,0.0,dynamic) iferr_return;
	q.base=maxon::Vector(base.r,base.g,base.b);q.emission=maxon::Vector(emission.r,emission.g,emission.b);
	q.metal=Max(0.0,Min(1.0,1-baseWeight));
	// SPECULAR_COLOR_WEIGHT=(1-metal)*specular+metal (viewport exchange); recover specular.
	q.specular=q.metal<.999?Max(0.0,Min(1.0,(specWeight-q.metal)/(1-q.metal))):.5;
	q.ready=true;
	// Only colour/value channels that change the ball; normal maps stay a Cycles feature.
	maxon::BaseArray<maxon::Id> bakeIds;
	for(const auto& id:dynamic)
		if(id==maxon::Id(qb::View::BASE_COLOR.Get()) || id==maxon::Id(qb::View::BASE_COLOR_WEIGHT.Get()) ||
			id==maxon::Id(qb::View::SPECULAR_ROUGHNESS.Get()) || id==maxon::Id(qb::View::EMISSION_COLOR.Get()) ||
			id==maxon::Id(qb::View::ALPHA.Get()))
			{bakeIds.Append(id) iferr_return;}
	// Material Manager (bake=false): constants only, no texture decoding: an instant first
	// round for every material; Cycles brings textures. The Node Editor bakes them.
	if(bakeIds.IsEmpty() || !bake) return maxon::OK;
	const auto request=maxon::DataDictionaryObjectClass().Create() iferr_return;
	const auto intent=maxon::InternedId::Create("net.maxon.nodes.previewimagerequest.intent_materialexchange") iferr_return;
	request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::INTENT,intent) iferr_return;
	request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::SUBJECT,end) iferr_return;
	request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTURESIZE,maxon::IntVector2d(64,64)) iferr_return;
	request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::PROGRESSIONTHRESHOLD,Int(0)) iferr_return;
	request.Set(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTUREIDS,static_cast<maxon::BaseArray<maxon::Id>&&>(bakeIds)) iferr_return;
	exchange.ConfigureTextureProviderRequest(request) iferr_return;
	q.bake=ViewportTextureProvider::GetClass().Create() iferr_return;
	q.bake.Initialize(request,1) iferr_return;
	q.baking=true;
	return maxon::OK;
}

namespace quickball
{
static Float Smooth(Float e0,Float e1,Float x){const Float t=Max(0.0,Min(1.0,(x-e0)/(e1-e0)));return t*t*(3-2*t);}
// Procedural studio: dim walls, darker floor, a large key box upper-left-front and a rim
// box right-back. Roughness widens the boxes (energy kept): a cheap glossy prefilter.
static maxon::Vector Studio(const maxon::Vector& d,Float rough)
{
	maxon::Vector c(d.y>0?0.16+0.10*d.y:0.10+0.04*d.y);
	const maxon::Vector boxes[2]={maxon::Vector(-0.55,0.62,0.56).GetNormalized(),maxon::Vector(0.82,0.25,-0.52).GetNormalized()};
	const Float radiance[2]={5.0,2.2},radius[2]={0.38,0.30};
	for(Int i=0;i<2;++i)
	{
		const Float r=radius[i]+rough*1.3;
		const Float angle=ACos(Max(-1.0,Min(1.0,Dot(d,boxes[i]))));
		c+=maxon::Vector(radiance[i]*(radius[i]*radius[i])/(r*r)*(1-Smooth(r*0.75,r,angle)));
	}
	return c;
}
static maxon::Vector Backdrop(Float x,Float y)
{
	const Int cx=Int(Floor(x*8)),cy=Int(Floor(y*8));
	const Float shade=((cx+cy)&1)?0.11:0.075;
	return maxon::Vector(shade*(0.85+0.3*y));
}
static maxon::Vector Sample(const QuickBall::Channel& c,Float u,Float v)
{
	const Int w=c.size.x,h=c.size.y;
	if(!c.pixels || w<1 || h<1 || c.pixels->GetCount()<w*h) return maxon::Vector(0);
	const Float fx=u*Float(w)-0.5,fy=(1-v)*Float(h)-0.5;
	const Int x0=Int(Floor(fx)),y0=Max(Int(0),Min(h-1,Int(Floor(fy))));
	const Float tx=fx-Floor(fx),ty=Max(0.0,Min(1.0,fy-Floor(fy)));
	const Int y1=Min(h-1,y0+1);
	const auto at=[&](Int x,Int y){x=((x%w)+w)%w;const auto& s=(*c.pixels)[y*w+x];return maxon::Vector(s.x,s.y,s.z);};
	return (at(x0,y0)*(1-tx)+at(x0+1,y0)*tx)*(1-ty)+(at(x0,y1)*(1-tx)+at(x0+1,y1)*tx)*ty;
}
} // namespace quickball

// Bakes pending dynamic channels (CPU evaluator) and shades the ball into `out`.
maxon::Result<Bool> QuickBallRender(QuickBall& q,const maxon::JobRef& parent,const maxon::IntVector2d& size,maxon::nodes::SamplesFloat32Ref& out)
{
	iferr_scope;
	namespace qb=quickball;
	if(!q.ready) return false;
	if(q.baking)
	{
		q.baking=false;
		for(Int i=0;i<32;++i)
		{
			if(parent.IsCancelled()) return false;
			q.bake.ComputeIteration(parent) iferr_return;
			const auto output=q.bake.TakeOutput() iferr_return;
			for(const auto& entry:output.GetResults())
			{
				const maxon::Id id=entry.GetKey().Get<maxon::Id>() iferr_return;
				const auto& image=entry.GetValue().Get<maxon::nodes::PreviewImageProviderOutputImage>() iferr_return;
				Int index=0;while(index<q.channels.GetCount() && q.channels[index].id!=id) ++index;
				if(index==q.channels.GetCount()) {auto& c=q.channels.Append() iferr_return;c.id=id;}
				q.channels[index].size=image._imageSize;q.channels[index].pixels=image._samplesFloat32Linear;
			}
			if(output._isFinal) break;
		}
		q.bake=nullptr;
	}
	const QuickBall::Channel *baseMap=nullptr,*metalMap=nullptr,*roughMap=nullptr,*emissionMap=nullptr,*alphaMap=nullptr;
	for(const auto& c:q.channels)
	{
		if(c.id==maxon::Id(qb::View::BASE_COLOR.Get())) baseMap=&c;
		else if(c.id==maxon::Id(qb::View::BASE_COLOR_WEIGHT.Get())) metalMap=&c;
		else if(c.id==maxon::Id(qb::View::SPECULAR_ROUGHNESS.Get())) roughMap=&c;
		else if(c.id==maxon::Id(qb::View::EMISSION_COLOR.Get())) emissionMap=&c;
		else if(c.id==maxon::Id(qb::View::ALPHA.Get())) alphaMap=&c;
	}
	auto pixels=NewObj(maxon::nodes::SamplesFloat32) iferr_return;
	pixels->Resize(size.x*size.y) iferr_return;
	// Matches res/preview/Shaderball.c4d: camera aimed at the sphere centre, R=100 at 234.6,
	// 35 mm on 36 mm aperture -> silhouette radius 0.458 of the frame.
	const Float radius=0.458,cx=0.5,cy=0.5;
	const maxon::Vector view(0,0,1);
	for(Int y=0;y<size.y;++y)
	{
		if(parent.IsCancelled()) return false;
		for(Int x=0;x<size.x;++x)
		{
			maxon::Vector sum(0);
			for(Int s=0;s<4;++s) // 2x2 supersampling for a clean silhouette
			{
				const Float px=(Float(x)+0.25+0.5*Float(s&1))/Float(size.x),py=(Float(y)+0.25+0.5*Float(s>>1))/Float(size.y);
				const maxon::Vector backdrop=qb::Backdrop(px,py);
				const Float nx=(px-cx)/radius,ny=(cy-py)/radius,r2=nx*nx+ny*ny;
				if(r2>=1) {sum+=backdrop;continue;}
				const maxon::Vector n(nx,ny,Sqrt(1-r2));
				const Float u=0.5+ATan2(n.x,n.z)/(2*PI),v=0.5+ASin(Max(-1.0,Min(1.0,n.y)))/PI;
				maxon::Vector base=baseMap?qb::Sample(*baseMap,u,v):q.base;
				const Float metal=metalMap?Max(0.0,Min(1.0,1-qb::Sample(*metalMap,u,v).x)):q.metal;
				const Float rough=Max(0.04,Min(1.0,roughMap?qb::Sample(*roughMap,u,v).x:q.rough));
				const maxon::Vector emission=(emissionMap?qb::Sample(*emissionMap,u,v):q.emission)*q.emissionWeight;
				const Float alpha=Max(0.0,Min(1.0,alphaMap?qb::Sample(*alphaMap,u,v).x:q.alpha));
				const Float nv=Max(1e-3,n.z);
				const maxon::Vector reflected=n*(2*Dot(n,view))-view;
				const maxon::Vector f0=maxon::Vector(0.08*q.specular)*(1-metal)+base*metal;
				const Float fresnel=Pow(1-nv,5.0);
				const maxon::Vector f=f0+(maxon::Vector(Max(1-rough,f0.x),Max(1-rough,f0.y),Max(1-rough,f0.z))-f0)*fresnel;
				const maxon::Vector specular=f*qb::Studio(reflected,rough);
				const maxon::Vector diffuse=base*(1-metal)*qb::Studio(n,1.0)*0.55;
				// Transmission: tinted backdrop seen through the ball (no refraction offset).
				const maxon::Vector through=qb::Backdrop(px+n.x*0.08,py-n.y*0.08)*base;
				maxon::Vector color=specular+diffuse*(1-q.transmission)+through*q.transmission*(maxon::Vector(1)-f)+emission;
				sum+=color*alpha+backdrop*(1-alpha);
			}
			sum*=0.25;
			(*pixels)[y*size.x+x]=maxon::nodes::SampleFloat32(Float32(sum.x),Float32(sum.y),Float32(sum.z),1);
		}
	}
	out=pixels;
	return true;
}
