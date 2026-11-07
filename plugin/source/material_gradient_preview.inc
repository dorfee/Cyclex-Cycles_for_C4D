// SPDX-License-Identifier: GPL-3.0-or-later
// Native SDK gradient-strip intent. Read graph only in Initialize; texture jobs
// and TakeOutput own their samples and never retain a document/graph pointer.
class GradientPreview : public maxon::Component<GradientPreview,maxon::nodes::PreviewImageProviderInterface>
{
 MAXON_COMPONENT(NORMAL);
 maxon::nodes::SamplesFloat32Ref _pixels;
public:
 MAXON_METHOD maxon::Result<void> Initialize(maxon::DataDictionaryObjectRef request,maxon::Int)
 {
  iferr_scope;
  const auto subject=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::SUBJECT,maxon::GraphNode());
  maxon::BaseArray<UChar> table;
  ramp::Bake(subject,table) iferr_return;
  _pixels=NewObj(maxon::nodes::SamplesFloat32) iferr_return;
  const auto requested=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::TEXTURESIZE,maxon::IntVector2d(256,1));
  const auto range=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::URANGE,maxon::Range<maxon::Float>(0.0,1.0));
  const Float low=range.GetMin(),high=range.GetMax();
  if(requested.x<1 || requested.x>4096 || !(low>=-1e9 && high<=1e9 && low<=high))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid gradient preview size/range."_s);
  const auto sampleAt=[&](Float u,Float* rgba) {
   const Float t=Max(Float(0),Min(Float(1),u))*(delta::material::kRampSamples-1);
   const UInt32 a=UInt32(t),b=Min(delta::material::kRampSamples-1,a+1);
   for(UInt32 c=0;c<4;++c) {
    const Float x=delta::RF(table.GetFirst()+a*16+c*4),y=delta::RF(table.GetFirst()+b*16+c*4);
    rgba[c]=x+(y-x)*(t-a);
   }
  };
  // Knot creation asks for one color: the average of the gradient over URANGE.
  const auto intent=request.Get(maxon::nodes::PREVIEWIMAGEREQUEST::INTENT,maxon::nodes::PREVIEWIMAGEREQUEST::INTENT_GRADIENTBAR);
  if(intent==maxon::nodes::PREVIEWIMAGEREQUEST::INTENT_GRADIENTAVERAGE) {
   constexpr Int steps=64;Float sum[4]={0,0,0,0};
   for(Int i=0;i<steps;++i){Float rgba[4];sampleAt(low+(high-low)*(Float(i)+0.5)/steps,rgba);for(Int32 c=0;c<4;++c)sum[c]+=rgba[c];}
   _pixels->Resize(1) iferr_return;
   (*_pixels)[0]=maxon::nodes::SampleFloat32(Float32(sum[0]/steps),Float32(sum[1]/steps),Float32(sum[2]/steps),Float32(sum[3]/steps));
   return maxon::OK;
  }
  _pixels->Resize(requested.x) iferr_return;
  for(Int i=0;i<requested.x;++i) {
   Float rgba[4];sampleAt(low+(high-low)*(Float(i)+0.5)/Float(requested.x),rgba);
   (*_pixels)[i]=maxon::nodes::SampleFloat32(Float32(rgba[0]),Float32(rgba[1]),Float32(rgba[2]),Float32(rgba[3]));
  }
  return maxon::OK;
 }
 MAXON_METHOD maxon::Result<void> ComputeIteration(const maxon::JobRef) {return maxon::OK;}
 MAXON_METHOD maxon::Result<maxon::nodes::PreviewImageProviderOutput> TakeOutput()
 {
  iferr_scope;
  maxon::nodes::PreviewImageProviderOutput output;
  output._iterationCount=1;output._currentIterationIndex=0;
  maxon::nodes::PreviewImageProviderOutputImage image;
  image._imageSize=maxon::IntVector2d(_pixels->GetCount(),1);
  image._samplesFloat32Linear=_pixels;image._isFinal=true;
  output.SetResult(image) iferr_return;
  return output;
 }
};
MAXON_COMPONENT_CLASS_REGISTER(GradientPreview,"org.cinecycles.class.gradientpreviewprovider");
