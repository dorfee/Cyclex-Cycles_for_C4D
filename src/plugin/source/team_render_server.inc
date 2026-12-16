// SPDX-License-Identifier: GPL-3.0-or-later
// SDK NET lifecycle adapter. No private C4D network protocol or own socket layer.
#include "team_render.h"
#include "render_settings.h"
#include "feedback.h"
#include "build_version.h"
#include "../../shared/build_identity.h"
#include "maxon/spinlock.h"
namespace cinecycles {
using namespace cinema;
namespace {struct TeamLock{maxon::Spinlock& value;explicit TeamLock(maxon::Spinlock& l):value(l){value.Lock();}~TeamLock(){value.Unlock();}};}
struct TeamFrame {
 struct Tile{render::Job region;unsigned attempt=0;C4DUuid owner;UInt64 last=0;Bool complete=false;};
 maxon::Spinlock mutex;maxon::BaseArray<Tile> tiles;maxon::BaseArray<Float32> rgba,albedo,normal;
 struct Peer{C4DUuid id;UInt64 last=0;Bool left=false;};maxon::BaseArray<Peer> peers;
 RenderJob* job=nullptr;BaseThread* thread=nullptr;MultipassBitmap* bitmap=nullptr;MultipassBitmap* alpha=nullptr;render::Job region;render::Settings settings;
 UInt64 hash=0;unsigned complete=0,device=1;Bool failed=false;String error;
};
Bool IsTeamSingleFrame(const VideoPostStruct* vps){return vps&&vps->net&&vps->net->_renderJob&&vps->net->_renderJob->GetRenderData()&&vps->net->_renderJob->GetRenderData()->IsSingleFrameRendering();}
void EndTeamFrame(TeamFrame*& state){DeleteObj(state);}
Bool BeginTeamFrame(TeamFrame*& state,BaseVideoPost* node,BaseDocument* doc,RenderJob* job,const NetRenderData* rd,MultipassBitmap* bitmap,BaseThread* thread,Int32& depth){
 iferr_scope_handler {EndTeamFrame(state);FeedbackDeferred(FeedbackLevel::Error,"net.init"_s,String(err.ToString()));return false;};
 EndTeamFrame(state);if(!rd||!rd->IsSingleFrameRendering())return true;
 if(!node||!doc||!job||!bitmap)return false;state=NewObjClear(TeamFrame);if(!state)return false;
 state->job=job;state->thread=thread;state->bitmap=bitmap;depth=32;
 state->alpha=bitmap->GetAlphaLayerNum(0);
 if(!state->alpha){state->alpha=bitmap->AddAlpha(nullptr,COLORMODE::GRAYf);if(!state->alpha)return false;}
 // A preallocated alpha layer also has to be the image's master alpha.
 bitmap->SetMasterAlpha(state->alpha);
 auto& region=state->region;region.route=render::TeamSingleFrame;region.frame=unsigned(doc->GetTime().GetFrame(doc->GetFps()));region.fullWidth=region.width=unsigned(rd->GetWidth());region.fullHeight=region.height=unsigned(rd->GetHeight());
 const auto& data=rd->GetData();
 if(data.GetBool(RDATA_STEREO)||data.GetBool(RDATA_MULTIPASS_ENABLE)){state->error="[X] Requested Stereo/user Multi-Pass is not implemented for this job. Team Render remains available for supported jobs."_s;state->failed=true;FeedbackDeferred(FeedbackLevel::Error,"net.unsupported"_s,state->error);return false;}
 if(data.GetBool(RDATA_RENDERREGION)){const Int32 l=data.GetInt32(RDATA_RENDERREGION_LEFT),t=data.GetInt32(RDATA_RENDERREGION_TOP),r=data.GetInt32(RDATA_RENDERREGION_RIGHT),b=data.GetInt32(RDATA_RENDERREGION_BOTTOM);if(l<0||t<0||r<l||b<t||r>=Int32(region.fullWidth)||b>=Int32(region.fullHeight))return false;region.x=unsigned(l);region.y=unsigned(t);region.width=unsigned(r-l+1);region.height=unsigned(b-t+1);}
 if(!render::Valid(region)||!ReadRenderSettings(node->GetDataInstanceRef(),false,Int32(region.frame),state->settings))return false;
 {RenderData* active=doc->GetActiveRenderData();ApplyHostAlpha(&data,active?active->GetFirstVideoPost():nullptr,state->settings);} // same host alpha rule as local Final
 capability::Request request;request.route=render::TeamSingleFrame;request.stereo=data.GetBool(RDATA_STEREO);request.multipass=data.GetBool(RDATA_MULTIPASS_ENABLE);request.denoise=state->settings.b(render::Denoise);request.timeLimit=state->settings.f(render::TimeLimit);request.pixels=UInt64(region.width)*region.height;
 const auto issue=capability::Validate(request);if(issue!=capability::Issue::None){FeedbackDeferred(FeedbackLevel::Error,"net.unsupported"_s,String(capability::Explain(issue)));return false;}
 UChar encoded[render::kBytes];if(!render::Encode(state->settings,encoded,sizeof(encoded)))return false;state->device=cinecycles::backend::Local(unsigned(node->GetDataInstanceRef().GetInt32(CC_DEVICE,cinema::Int32(cinecycles::backend::kDefault))));
 UChar deviceBytes[4];delta::W32(deviceBytes,state->device);state->hash=delta::Hash(deviceBytes,sizeof(deviceBytes),delta::Hash(encoded,sizeof(encoded)));
 const UInt64 count=UInt64(region.width)*region.height;
 state->rgba.Resize(Int(count*4)) iferr_return;ClearMem(state->rgba.GetFirst(),Int(count*4*sizeof(Float32)));
 if(state->settings.b(render::Denoise)){state->albedo.Resize(Int(count*3)) iferr_return;state->normal.Resize(Int(count*3)) iferr_return;}
 for(unsigned y=region.y;y<region.y+region.height;y+=256)for(unsigned x=region.x;x<region.x+region.width;x+=256){auto& tile=state->tiles.Append() iferr_return;tile.region=region;tile.region.x=x;tile.region.y=y;tile.region.width=Min(256u,region.x+region.width-x);tile.region.height=Min(256u,region.y+region.height-y);}
 FeedbackDeferred(FeedbackLevel::Info,"net.single_frame"_s,String("Distributed frame prepared; tiles=")+String::IntToString(state->tiles.GetCount())+String("; runtime status: implemented, unverified"));return true;
}
Bool TeamFrameMessage(TeamFrame* state,const C4DUuid& remote,const NetRenderBuffer& data,NetRenderBuffer* response){
 iferr_scope_handler{return false;};
 if(!state||!response||data.id!=Int32(kNetMessage)||data.size<Int32(kNetHeader)||!data.data)return false;
 const auto* p=static_cast<const UChar*>(data.data);
 if(delta::R32(p)!=kNetMagic||delta::R32(p+4)!=1||data.job!=state->job->GetUuid())return false;
 auto* out=NewMemClear(UChar,kNetHeader) iferr_return;response->data=out;response->size=kNetHeader;response->id=kNetMessage;response->job=data.job;CopyMem(p,out,kNetHeader);
 Float progress=-1;RenderJob* nativeJob=state->job;
 finally {if(progress>=0)nativeJob->UpdateProgress(progress,false);};
 TeamLock lock(state->mutex);auto reply=[&](unsigned value){delta::W32(out+8,value);return true;};
 if(state->failed||(state->thread&&state->thread->TestBreak()))return reply(NetRejected);
 if(delta::R32(p+12)!=state->region.frame||delta::R32(p+24)!=state->region.fullWidth||delta::R32(p+28)!=state->region.fullHeight||delta::R64(p+48)!=state->hash)return reply(NetRejected);
 const unsigned op=delta::R32(p+8),index=delta::R32(p+16),attempt=delta::R32(p+20);const UInt64 now=UInt64(GeGetMilliSeconds());
 TeamFrame::Peer* peer=nullptr;for(auto& value:state->peers)if(value.id==remote){peer=&value;break;}
 if(!peer){auto& value=state->peers.Append() iferr_return;value.id=remote;peer=&value;}peer->last=now;
 if(op==NetLeave){peer->left=true;return reply(NetAccepted);}
 if(op==NetHello){const unsigned required=(state->device==1?2u:1u)|render::kSettingsFeature|render::kFinalFeature|render::kWindowFeature|(state->settings.b(render::Denoise)?render::kAuxFeature:0);
  if((delta::R32(p+56)&required)!=required||data.size!=Int32(kNetHeader+41)||memcmp(p+kNetHeader,CINECYCLES_CYCLES_SHA,41))return reply(NetRejected);
  return reply(NetAccepted);
 }
 if(op==NetAcquire){
  if(state->complete==unsigned(state->tiles.GetCount()))return reply(NetDone);
  for(Int i=0;i<state->tiles.GetCount();++i){auto& tile=state->tiles[i];if(tile.complete||(tile.attempt&&now-tile.last<60000))continue;
   tile.owner=remote;tile.last=now;++tile.attempt;delta::W32(out+16,unsigned(i));delta::W32(out+20,tile.attempt);delta::W32(out+32,tile.region.x);delta::W32(out+36,tile.region.y);delta::W32(out+40,tile.region.width);delta::W32(out+44,tile.region.height);return reply(NetTask);
  }
  return reply(NetWait);
 }
 if(index>=unsigned(state->tiles.GetCount()))return reply(NetRejected);
 auto& tile=state->tiles[index];
 if(tile.owner!=remote||attempt!=tile.attempt||tile.complete)return reply(NetStale);
 if(op==NetPulse){tile.last=now;return reply(NetAccepted);}
 if(op==NetAbort){state->failed=true;state->error="Team Render client reported a worker/capture error. See client Feedback and diagnostics."_s;return reply(NetAccepted);}
 if(op!=NetSubmit)return reply(NetRejected);
 const unsigned channels=state->settings.b(render::Denoise)?10:4;const UInt64 pixels=UInt64(tile.region.width)*tile.region.height;
 if(UInt64(data.size)!=kNetHeader+pixels*channels*4||delta::R32(p+32)!=tile.region.x||delta::R32(p+36)!=tile.region.y||delta::R32(p+40)!=tile.region.width||delta::R32(p+44)!=tile.region.height)return reply(NetRejected);
 for(unsigned y=0;y<tile.region.height;++y)for(unsigned x=0;x<tile.region.width;++x){const UInt64 src=UInt64(y)*tile.region.width+x,dst=UInt64(tile.region.y-state->region.y+y)*state->region.width+tile.region.x-state->region.x+x;
  for(unsigned c=0;c<4;++c){const float value=delta::RF(p+kNetHeader+(src*4+c)*4);if(!delta::Finite(value))return reply(NetRejected);state->rgba[Int(dst*4+c)]=value;}
  if(channels==10)for(unsigned c=0;c<3;++c){const float a=delta::RF(p+kNetHeader+(pixels*4+src*3+c)*4),n=delta::RF(p+kNetHeader+(pixels*7+src*3+c)*4);if(!delta::Finite(a)||!delta::Finite(n))return reply(NetRejected);state->albedo[Int(dst*3+c)]=a;state->normal[Int(dst*3+c)]=n;}
 }
 tile.complete=true;++state->complete;progress=Float(state->complete)/Float(state->tiles.GetCount());return reply(NetAccepted);
}
VPBuffer* TeamFrameBuffer(TeamFrame* state,Bool alpha){return state?reinterpret_cast<VPBuffer*>(alpha?state->alpha:state->bitmap):nullptr;}
Bool TeamFramePreview(TeamFrame* state,Bytes& bytes,render::Job& region,UInt64& generation){
 iferr_scope_handler{return false;};if(!state)return false;TeamLock lock(state->mutex);if(state->failed||generation==state->complete)return false;
 const Int count=state->rgba.GetCount();bytes.Resize(count*sizeof(Float32)) iferr_return;CopyMem(state->rgba.GetFirst(),bytes.GetFirst(),count*sizeof(Float32));region=state->region;generation=state->complete;return true;
}
Bool TeamFrameResult(TeamFrame* state,Bytes& bytes,render::Job& region,String& error){
 iferr_scope_handler{error=String(err.ToString());return false;};if(!state)return false;TeamLock lock(state->mutex);
 if(state->failed||state->complete!=unsigned(state->tiles.GetCount())){error=state->error.IsPopulated()?state->error:"Team frame incomplete; no successful image was returned."_s;return false;}
 region=state->region;const Bool denoise=state->settings.b(render::Denoise);const Int count=Int(region.width)*region.height;
 bytes.Resize((denoise?24:0)+count*(denoise?40:16)) iferr_return;auto* out=bytes.GetFirst();
 if(denoise){delta::W32(out,render::kDenoiseMagic);delta::W32(out+4,1);delta::W32(out+8,unsigned(state->settings.i(render::DenoiseInputs)));delta::W32(out+12,region.width);delta::W32(out+16,region.height);delta::W32(out+20,0);out+=24;}
 for(Int i=0;i<count*4;++i)delta::WF(out+i*4,state->rgba[i]);
 if(denoise)for(Int i=0;i<count*3;++i){delta::WF(out+(count*4+i)*4,state->albedo[i]);delta::WF(out+(count*7+i)*4,state->normal[i]);}
 return true;
}
Bool TeamFrameClientsClosed(TeamFrame* state){if(!state)return false;TeamLock lock(state->mutex);const UInt64 now=UInt64(GeGetMilliSeconds());for(auto& peer:state->peers)if(!peer.left&&now-peer.last<60000)return false;return true;}
void TeamFrameCompleted(TeamFrame* state,Bool success){if(!state)return;Float progress=0;{TeamLock lock(state->mutex);if(!success)state->failed=true;progress=success?1.0:Float(state->complete)/Max(1.0,Float(state->tiles.GetCount()));}state->job->UpdateProgress(progress,success);}
}
