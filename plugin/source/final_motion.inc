// SPDX-License-Identifier: GPL-3.0-or-later
// Included by final_capture.inc. Final motion blur / motion vectors (shared/motion_wire.h):
// the owned render document is evaluated again at the shutter sample times and captured with
// the same exporter (same traversal = same entity IDs). Only transforms, camera and mesh points
// of entities whose layout matches the centre capture become motion samples.
namespace final_motion {
struct Track {
 delta::Key key;
 UInt32 motionField=0;
 Bool ok=true;
 maxon::BaseArray<UChar> header; // mesh: version, samples, points, 0
 maxon::BaseArray<UChar> data;   // all samples in time order
 maxon::BaseArray<UChar> centre; // replacement of the centre value (Start/End shutter position)
};
inline UInt64 Packed(const delta::Key& key){return (key.id<<24)|(UInt64(key.kind)<<16)|key.field;}
inline maxon::Result<void> Latest(const maxon::BaseArray<IncrementalScene::Update>& updates,maxon::HashMap<UInt64,Int>& latest){
 iferr_scope;latest.Reset();
 for(Int i=0;i<updates.GetCount();++i){latest.Insert(Packed(updates[i].key),i) iferr_return;}
 return maxon::OK;
}
inline UInt32 MotionFieldOf(const delta::Key& key){
 if(key.kind==delta::Object&&key.field==1)return motion::kObjectField;
 if(key.kind==delta::Particle&&key.field==delta::particle::Transform)return motion::kParticleField;
 if((key.kind==delta::Curves||key.kind==delta::Volumes)&&key.field==delta::curves::Transform)return motion::kGeometryField;
 if(key.kind==delta::Camera&&key.id==1&&key.field==1)return motion::kCameraField;
 if(key.kind==delta::Mesh&&key.field==1)return motion::kMeshField;
 return 0;
}
// Appends one sample's value of the track (false = layout differs: no motion for this entity).
inline maxon::Result<Bool> Append(Track& track,const maxon::BaseArray<UChar>& value,const maxon::BaseArray<UChar>& reference){
 iferr_scope;
 if(track.key.kind!=delta::Mesh){
  if(value.GetCount()!=48)return false;
  track.data.Append(maxon::Block<const UChar>(value.GetFirst(),48)) iferr_return;return true;
 }
 if(value.GetCount()!=reference.GetCount()||value.GetCount()<16||memcmp(value.GetFirst(),reference.GetFirst(),16))return false; // points, faces, topology
 const Int points=Int(delta::R32(value.GetFirst()));
 track.data.Append(maxon::Block<const UChar>(value.GetFirst()+16,points*12)) iferr_return;
 return true;
}
inline Bool Static(const Track& track,Int stride,UInt32 samples){
 for(UInt32 k=1;k<samples;++k)if(memcmp(track.data.GetFirst(),track.data.GetFirst()+Int(k)*stride,size_t(stride)))return false;
 return true;
}
}
// Returns a warning text for Feedback (empty = none). Does nothing without blur / motion vectors.
static maxon::Result<void> CaptureMotion(IncrementalScene& fresh,BaseDocument* document,const render::Settings& settings,
 const render::Job& job,String& warning){
 iferr_scope;
 using namespace final_motion;
 const Bool blur=settings.b(render::MotionBlur),vector=((job.passes>>20)&1)!=0;
 if(!blur&&!vector)return maxon::OK;
 const UInt32 samples=blur?UInt32(2*settings.i(render::MotionSteps)+1):3u,centre=samples/2;
 const Float shutter=blur?Float(settings.f(render::ShutterTime)):2.0; // frames; vectors use frame -1/0/+1
 Float centreShift=0; // frames: Start/End shutter positions move the centre sample
 if(blur){const Int32 position=settings.i(render::MotionPosition);centreShift=position==0?shutter*0.5:(position==2?-shutter*0.5:0.0);}
 const Bool cameraBlur=!blur||settings.b(render::CameraBlur),deformBlur=!blur||settings.b(render::DeformationBlur);
 if(!motion::ValidSamples(samples))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid motion step count."_s);
 // Tracks from the centre capture.
 maxon::HashMap<UInt64,Int> latest;Latest(fresh.updates,latest) iferr_return;
 maxon::BaseArray<Track> tracks;
 for(const auto& entry:latest){
  const auto& update=fresh.updates[entry.GetValue()];
  const UInt32 field=MotionFieldOf(update.key);
  if(!field)continue;
  if(update.key.kind==delta::Camera&&!cameraBlur)continue;
  const UInt32* flags=fresh.motionFlags.FindValue(update.key.id);
  const UInt32 wanted=flags?*flags:3u;
  if(update.key.kind==delta::Mesh?(!deformBlur||!(wanted&2u)):(update.key.kind!=delta::Camera&&!(wanted&1u)))continue;
  Track& track=tracks.Append() iferr_return;
  track.key=update.key;track.motionField=field;
 }
 // Camera FOV across the shutter (zoom blur): first/last sample -> Camera field 9 (pre, post).
 Bool fovTrack=blur&&cameraBlur&&latest.FindValue(Packed({1,delta::Camera,2}))!=nullptr;
 UChar fovSamples[12]{}; // first, centre, last
 if(tracks.IsEmpty()&&!fovTrack)return maxon::OK;
 // Evaluate the owned render document at each sample time; always restore the frame.
 const BaseTime base=document->GetTime();const Float fps=Float(document->GetFps()>0?document->GetFps():25);
 Bool moved=false;
 finally {if(moved){document->SetTime(base);document->ExecutePasses(nullptr,true,true,true,BUILDFLAGS::EXTERNALRENDERER);}};
 for(UInt32 k=0;k<samples;++k){
  const Bool useCentre=k==centre&&centreShift==0;
  IncrementalScene* sample=nullptr;
  finally {DeleteObj(sample);};
  maxon::HashMap<UInt64,Int> found;
  const maxon::BaseArray<IncrementalScene::Update>* source=&fresh.updates;
  if(useCentre){found.CopyFrom(latest) iferr_return;}
  else{
   const Float frames=Float(motion::SampleOffset(k,samples))*shutter+centreShift;
   document->SetTime(base+BaseTime(frames/fps));moved=true;
   if(!document->ExecutePasses(nullptr,true,true,true,BUILDFLAGS::EXTERNALRENDERER)){warning="Motion blur: document evaluation failed at a shutter sample; rendered without motion."_s;return maxon::OK;}
   sample=NewObjClear(IncrementalScene);
   if(!sample)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
   sample->document=document;sample->width=fresh.width;sample->height=fresh.height;sample->ocio=fresh.ocio;
   sample->finalCamera=true;sample->referenceOnly=true;sample->offline=true;sample->cycleStarted=GetTickCount64();
   sample->MaterialFields(nullptr,1) iferr_return;
   sample->Word(delta::Settings,1,0,1) iferr_return;sample->Word(delta::Settings,1,1,0) iferr_return;
   if(!sample->Poll(true)){warning=String("Motion blur: shutter sample capture failed (")+sample->error+String("); rendered without motion.");return maxon::OK;}
   Latest(sample->updates,found) iferr_return;source=&sample->updates;
  }
  if(fovTrack&&(k==0||k==centre||k+1==samples)) {
   const Int* index=found.FindValue(Packed({1,delta::Camera,2}));
   if(!index||(*source)[*index].data.GetCount()!=4)fovTrack=false;
   else CopyMem((*source)[*index].data.GetFirst(),fovSamples+(k==0?0:(k==centre?4:8)),4);
  }
  for(auto& track:tracks){
   if(!track.ok)continue;
   const Int* index=found.FindValue(Packed(track.key));
   const Int* reference=latest.FindValue(Packed(track.key));
   if(!index||!reference){track.ok=false;continue;}
   const auto& value=(*source)[*index].data;
   iferr(const Bool appended=Append(track,value,fresh.updates[*reference].data)){track.ok=false;continue;}
   else if(!appended){track.ok=false;continue;}
   if(k==centre&&!useCentre){track.centre.CopyFrom(value) iferr_return;}
  }
 }
 // Publish: changed entities only (a static entity gets no motion field).
 Int published=0,dropped=0;
 if(fovTrack) {
  if(centreShift!=0){fresh.Add({1,delta::Camera,2},fovSamples+4,4) iferr_return;}
  if(memcmp(fovSamples,fovSamples+4,4)||memcmp(fovSamples+8,fovSamples+4,4)) {
   UChar pair[8];CopyMem(fovSamples,pair,4);CopyMem(fovSamples+8,pair+4,4);
   fresh.Add({1,delta::Camera,delta::camera_lens::kFovMotionField},pair,8) iferr_return;++published;
  }
 }
 for(auto& track:tracks){
  if(!track.ok){++dropped;continue;}
  const Bool mesh=track.key.kind==delta::Mesh;
  const Int* reference=latest.FindValue(Packed(track.key));
  const Int points=mesh?Int(delta::R32(fresh.updates[*reference].data.GetFirst())):0;
  if(track.centre.GetCount()){fresh.Add(track.key,track.centre.GetFirst(),track.centre.GetCount()) iferr_return;}
  if(Static(track,mesh?points*12:48,samples))continue;
  if(mesh){
   maxon::BaseArray<UChar> bytes;bytes.Resize(motion::kHeader+track.data.GetCount()) iferr_return;
   delta::W32(bytes.GetFirst(),motion::kVersion);delta::W32(bytes.GetFirst()+4,samples);delta::W32(bytes.GetFirst()+8,UInt32(points));delta::W32(bytes.GetFirst()+12,0);
   CopyMem(track.data.GetFirst(),bytes.GetFirst()+motion::kHeader,track.data.GetCount());
   fresh.Add({track.key.id,delta::Mesh,motion::kMeshField},bytes.GetFirst(),bytes.GetCount()) iferr_return;
  }
  else{fresh.Add({track.key.id,track.key.kind,track.motionField},track.data.GetFirst(),track.data.GetCount()) iferr_return;}
  ++published;
 }
 if(dropped)warning=String("Motion blur: ")+String::IntToString(dropped)+String(" entities change point count or hierarchy within the shutter and render without motion.");
 FeedbackDeferred(FeedbackLevel::Info,"render.motion"_s,String("samples=")+String::UIntToString(samples)+String(" shutter_frames=")+String::FloatToString(shutter)+
  String(" moving_entities=")+String::IntToString(published)+String(" dropped=")+String::IntToString(dropped));
 return maxon::OK;
}
