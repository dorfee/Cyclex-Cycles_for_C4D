// SPDX-License-Identifier: GPL-3.0-or-later
// Prepared only; do not execute without explicit permission for this run.
#include "shared/render_settings.h"
#include "shared/protocol_v1.h"
#include <array>
#include <cstdio>
int main(){
 using namespace cinecycles;unsigned failed=0;
 auto check=[&](bool ok,const char* name){if(!ok){std::fprintf(stderr,"FAIL: %s\n",name);++failed;}};
 render::Settings source;std::array<unsigned char,render::kBytes> bytes{};
 check(render::Encode(source,bytes.data(),unsigned(bytes.size())),"default settings encode");
 render::Settings decoded;check(render::Decode(bytes.data(),unsigned(bytes.size()),decoded),"default settings decode");
 for(unsigned f=0;f<render::Count;++f)check(source.values[f]==decoded.values[f],render::definitions[f].name);
 check(render::definitions[render::UseDefaultLight].initial==1 && source.b(render::UseDefaultLight),"default light on by default");
 source.values[render::UseDefaultLight]=0;check(render::Encode(source,bytes.data(),unsigned(bytes.size()))&&render::Decode(bytes.data(),unsigned(bytes.size()),decoded)&&!decoded.b(render::UseDefaultLight),"default light off round trip");source.values[render::UseDefaultLight]=1;
 source.values[render::Samples]=4096;source.values[render::Exposure]=4;check(render::Encode(source,bytes.data(),unsigned(bytes.size())),"HDR exposure encode");
 check(render::Decode(bytes.data(),unsigned(bytes.size()),decoded)&&decoded.i(render::Samples)==4096&&decoded.f(render::Exposure)==4,"HDR exposure preserved");
 bytes[0]=2;check(!render::Decode(bytes.data(),unsigned(bytes.size()),decoded),"unknown settings version rejected");
 source.values[render::Samples]=0;check(!render::Valid(source),"zero sample budget rejected");source.values[render::Samples]=4096;
 source.values[render::MinSamples]=.5f;check(!render::Valid(source),"fractional integer rejected");source.values[render::MinSamples]=0;
 source.values[render::Noise]=-1;check(!render::Valid(source),"negative adaptive threshold rejected");source.values[render::Noise]=.01f;
 source.values[render::Subset]=1;source.values[render::SubsetOffset]=16777215;check(!render::Valid(source),"subset overflow rejected");
 source=render::Settings();render::Encode(source,bytes.data(),unsigned(bytes.size()));delta::W32(bytes.data()+12+render::Noise*4,0x7fc00000);check(!render::Decode(bytes.data(),unsigned(bytes.size()),decoded),"nonfinite threshold rejected");
 render::Job job{render::PictureViewer,39,1920,1080,100,200,256,128},copy;std::array<unsigned char,render::kJobBytes> window{};
 check(render::Encode(job,window.data(),unsigned(window.size()))&&render::Decode(window.data(),unsigned(window.size()),copy)&&copy.x==100&&copy.y==200&&copy.fullWidth==1920&&copy.frame==39,"crop preserves full canvas and frame");
 job.x=1920;check(!render::Valid(job),"crop outside canvas rejected");job.x=0;job.width=0xffffffff;check(!render::Valid(job),"crop addition overflow rejected");
 job={render::PictureViewer,0,8192,8192,0,0,8192,8192};check(!render::Valid(job),"frame transport limit enforced");
 job={render::PictureViewer,0,0xffffffffu,1080,0,0,1,1};check(!render::Valid(job),"full-canvas coordinate overflow rejected");
 check(protocol::IsKnownMessageType(render::kDenoiseMessage),"postprocess command recognized");
 std::printf("Render Settings failures=%u\n",failed);return failed?1:0;
}
