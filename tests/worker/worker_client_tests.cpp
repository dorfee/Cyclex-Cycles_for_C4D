// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/worker_client.h"
#include "shared/scene_snapshot.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace client=cinecycles::client;
namespace p=cinecycles::protocol;
struct Context {
  std::vector<float> pixels;
  ULONGLONG deadline=0;
  bool refuse=false;
  bool streaming=false,cancel_after_frame=false;
  unsigned frames=0,samples=0,total=0;
  std::vector<std::vector<std::byte>> revisions;
  unsigned next_revision=1;
  unsigned long long seen_revision=0;
};
bool Cancel(void* data) { const auto& c=*static_cast<Context*>(data); return c.deadline&&GetTickCount64()>=c.deadline; }
bool Frame(void* data,const float* pixels,unsigned width,unsigned height) {
  auto& c=*static_cast<Context*>(data);
  if(c.refuse) return false;
  ++c.frames;
  if(c.cancel_after_frame) c.deadline=GetTickCount64();
  c.pixels.assign(pixels,pixels+static_cast<size_t>(width)*height*4);
  double energy=0;
  for(size_t i=0;i<c.pixels.size();++i) {
    if(!std::isfinite(c.pixels[i])) return false;
    if(i%4!=3) energy+=c.pixels[i];
  }
  return c.streaming || energy>.01;
}
bool IprChanged(void* data) {
  const auto& c=*static_cast<Context*>(data);
  return c.next_revision<c.revisions.size() && c.seen_revision>=c.next_revision;
}
bool IprNext(void* data,client::Options& options) {
  auto& c=*static_cast<Context*>(data);
  if(!IprChanged(data)) return false;
  const auto& bytes=c.revisions[c.next_revision++];
  options.payload=reinterpret_cast<const unsigned char*>(bytes.data());
  options.payload_size=static_cast<unsigned>(bytes.size());
  options.revision=client::Get64(options.payload);
  options.width=client::Get32(options.payload+8);options.height=client::Get32(options.payload+12);
  return true;
}
bool IprFrame(void* data,const float* pixels,unsigned width,unsigned height,unsigned long long revision) {
  auto& c=*static_cast<Context*>(data);
  if(revision<c.seen_revision || revision>3) return false;
  c.seen_revision=revision;
  if(revision==3) c.deadline=GetTickCount64();
  return Frame(data,pixels,width,height);
}
int wmain(int argc,wchar_t** argv) {
  if(argc<3 || argc>6) { std::cerr<<"Expected worker folder and output folder\n"; return 2; }
  const std::filesystem::path folder=argv[1], output=argv[2];
  if(std::filesystem::exists(output/"result.json") || std::filesystem::exists(output/"native-cpu.rgba32f")) {
    std::cerr<<"Refusing stale test output\n"; return 2;
  }
  std::filesystem::create_directories(output);
  const std::wstring executable=(folder/(argc>=4?argv[3]:L"cinecycles_worker.exe")).wstring(), resources=folder.wstring();
  std::vector<std::byte> packet(24+156+48+24);
  p::WriteU64LE(1,packet,0); p::WriteU32LE(160,packet,8); p::WriteU32LE(100,packet,12); p::WriteU32LE(8,packet,16);
  const size_t base=24;
  auto put=[&](float value,size_t offset) { p::WriteU32LE(std::bit_cast<std::uint32_t>(value),packet,base+offset); };
  p::WriteU32LE(1,packet,base); p::WriteU64LE(1,packet,base+4);
  for(const size_t matrix:{12u,64u}) { put(1,matrix); put(1,matrix+20); put(1,matrix+40); }
  put(-4,56); put(.9f,60);
  put(.8f,112); put(.1f,116); put(.05f,120);
  put(-2,124); put(2,128); put(-3,132);
  put(100,136); put(100,140); put(100,144);
  p::WriteU32LE(4,packet,base+148); p::WriteU32LE(2,packet,base+152);
  const float vertices[12]={-1,-1,0,1,-1,0,1,1,0,-1,1,0};
  const unsigned indices[6]={0,2,1,0,3,2};
  for(size_t i=0;i<12;++i) put(vertices[i],156+i*4);
  for(size_t i=0;i<6;++i) p::WriteU32LE(indices[i],packet,base+204+i*4);
  Context context;
  client::Options options{};
  options.executable=executable.c_str(); options.resources=resources.c_str();
  options.payload=reinterpret_cast<const unsigned char*>(packet.data());
  options.payload_size=static_cast<unsigned>(packet.size()); options.width=160; options.height=100; options.revision=1;
  options.frame=Frame; options.cancelled=Cancel; options.context=&context;
  int tests=0;
  DWORD baseline=0;
  if(!GetProcessHandleCount(GetCurrentProcess(),&baseline)) return 2;
  auto require=[&](client::Result actual,client::Result expected,const char* name) {
    if(actual!=expected) { std::cerr<<"FAIL "<<name<<" got "<<static_cast<int>(actual)<<" expected "<<static_cast<int>(expected)<<'\n'; std::exit(1); }
    ++tests; std::cout<<"PASS "<<name<<std::endl;
    DWORD handles=0;
    if(!GetProcessHandleCount(GetCurrentProcess(),&handles)) std::exit(1);
    std::cout<<"Handles after "<<name<<": "<<baseline<<" -> "<<handles<<std::endl;
    if(tests==1) baseline=handles; // Observe once-initialized process-launch infrastructure.
    if(handles!=baseline) {
      std::cerr<<"Handle leak after "<<name<<": "<<baseline<<" -> "<<handles<<'\n'; std::exit(1);
    }
  };
  // Bounded real-transport regression for an externally generated large scene.
  if(argc==5 && (std::wstring(argv[4])==L"--persistent" || std::wstring(argv[4])==L"--persistent-unsupported")) {
    const bool unsupported=std::wstring(argv[4])==L"--persistent-unsupported";
    for(unsigned i=0;i<3;++i) {
      auto copy=packet;
      p::WriteU64LE(i+1,copy,0);
      p::WriteU32LE(i==1?1048576:8,copy,16);
      if(i==2) { p::WriteU32LE(128,copy,8);p::WriteU32LE(std::bit_cast<std::uint32_t>(.25f),copy,24+24); }
      context.revisions.push_back(std::move(copy));
    }
    options.payload=reinterpret_cast<const unsigned char*>(context.revisions[0].data());
    options.progressive=true;context.streaming=true;
    options.changed=IprChanged;options.next=IprNext;options.revision_frame=IprFrame;
    require(client::Run(options),unsupported?client::Result::UnsupportedFeature:client::Result::Cancelled,
      unsupported?"native-persistent-refuse-old-worker":"native-persistent-update-resize-stop");
    if(unsupported ? context.frames!=0 : (context.seen_revision!=3 || context.frames<3)) return 1;
    std::ofstream report(output/"result.json");
    report<<"{\"status\":\"PASS\",\"scope\":\"native_persistent_ipr\",\"c4d_verified\":false}\n";
    return 0;
  }
  if(argc==6 && std::wstring(argv[4]).starts_with(L"--snapshot")) {
    const std::wstring mode=argv[4];
    const bool unsupported=mode==L"--snapshot-unsupported", cancel=mode==L"--snapshot-cancel";
    if(!unsupported && !cancel && mode!=L"--snapshot") return 2;
    std::ifstream file(std::filesystem::path(argv[5]),std::ios::binary|std::ios::ate);
    if(!file || file.tellg()<156 || file.tellg()>cinecycles::scene_limits::kMaxSnapshotBytes) return 2;
    const auto count=static_cast<size_t>(file.tellg());file.seekg(0);
    packet.resize(24+count);file.read(reinterpret_cast<char*>(packet.data()+24),static_cast<std::streamsize>(count));
    if(!file) return 2;
    p::WriteU32LE(cancel?1048576:4,packet,16);
    options.payload=reinterpret_cast<const unsigned char*>(packet.data());
    options.payload_size=static_cast<unsigned>(packet.size());
    options.progressive=cancel;context.streaming=cancel;context.cancel_after_frame=cancel;
    const auto expected=unsupported?client::Result::UnsupportedFeature:(cancel?client::Result::Cancelled:client::Result::Ok);
    require(client::Run(options),expected,"native-large-snapshot");
    if(unsupported ? context.frames!=0 : context.frames<1) return 1;
    std::ofstream report(output/"result.json");
    report<<"{\"status\":\"PASS\",\"scope\":\"native_large_snapshot\",\"snapshot_bytes\":"<<count<<",\"frames\":"<<context.frames<<",\"c4d_verified\":false}\n";
    return 0;
  }
  // Focused mode checks the exact native client/schema5 negotiation used by C4D.
  // Other modes and the broad lifecycle suite remain opt-in and unchanged.
  if(argc==6 && (std::wstring(argv[4])==L"--principled" || std::wstring(argv[4])==L"--principled-unsupported")) {
    const bool unsupported=std::wstring(argv[4])==L"--principled-unsupported";
    std::ifstream file(std::filesystem::path(argv[5]),std::ios::binary|std::ios::ate);
    if(!file || file.tellg()<156 || file.tellg()>16*1024*1024-24) return 2;
    const auto count=static_cast<size_t>(file.tellg());file.seekg(0);
    packet.resize(24+count);
    file.read(reinterpret_cast<char*>(packet.data()+24),static_cast<std::streamsize>(count));
    if(!file || p::ReadU32LE(packet,24)!=5) return 2;
    p::WriteU32LE(64,packet,16);
    options.payload=reinterpret_cast<const unsigned char*>(packet.data());
    options.payload_size=static_cast<unsigned>(packet.size());
    options.progressive=true;context.streaming=true;
    require(client::Run(options),unsupported?client::Result::UnsupportedFeature:client::Result::Ok,unsupported?"native-principled-refuse-old-worker":"native-principled-progressive-cpu");
    double energy=0;for(size_t i=0;i<context.pixels.size();i+=4) energy+=context.pixels[i];
    if(unsupported ? context.frames!=0 : (context.frames<2 || energy<=1)) return 1;
    std::ofstream report(output/"result.json");
    report<<"{\"status\":\"PASS\",\"scope\":\"native_cpp_principled_client\",\"tests\":1,\"c4d_verified\":false}\n";
    return 0;
  }
  require(client::Run(options),client::Result::Ok,"native-cpu-frame");
  std::ofstream raw(output/"native-cpu.rgba32f",std::ios::binary);
  raw.write(reinterpret_cast<const char*>(context.pixels.data()),static_cast<std::streamsize>(context.pixels.size()*4)); raw.close();
  p::WriteU32LE(1,packet,20);
  require(client::Run(options),client::Result::Ok,"native-optix-frame");
  const std::wstring trailing_resources=resources+L"\\";
  options.resources=trailing_resources.c_str();
  require(client::Run(options),client::Result::Ok,"native-trailing-resource-separator");
  options.resources=resources.c_str();
  context.refuse=true;
  require(client::Run(options),client::Result::FrameFailed,"native-refused-frame-cleanup");
  context.refuse=false;
  p::WriteU32LE(1048576,packet,16);
  context.deadline=GetTickCount64()+150;
  require(client::Run(options),client::Result::Cancelled,"native-cancel-cleanup");
  context.deadline=0;
  options.timeout_ms=50;
  require(client::Run(options),client::Result::Timeout,"native-deadline-cleanup");
  options.timeout_ms=120000;
  p::WriteU32LE(8,packet,16);
  p::WriteU32LE(999,packet,packet.size()-4);
  require(client::Run(options),client::Result::WorkerFailed,"native-worker-error-cleanup");
  p::WriteU32LE(2,packet,packet.size()-4);
  require(client::Run(options),client::Result::Ok,"native-restart-after-error");
  const std::wstring missing=(folder/L"missing-worker.exe").wstring(); options.executable=missing.c_str();
  require(client::Run(options),client::Result::LaunchFailed,"native-missing-executable");
  if(argc>=4) {
    options.executable=executable.c_str(); options.progressive=true;
    options.progress=[](void* data,unsigned samples,unsigned total) {
      auto& c=*static_cast<Context*>(data); c.samples=samples; c.total=total;
    };
    context.streaming=true; context.frames=0;
    p::WriteU32LE(0,packet,20); p::WriteU32LE(256,packet,16);
    require(client::Run(options),client::Result::Ok,"native-progressive-cpu");
    if(context.frames<2 || context.total!=256) { std::cerr<<"No progressive frames\n"; return 1; }
    std::cout<<"Progressive CPU frames: "<<context.frames<<std::endl;
    context.frames=0; p::WriteU32LE(1,packet,20);
    require(client::Run(options),client::Result::Ok,"native-progressive-optix");
    if(context.frames<2) return 1;
    context.cancel_after_frame=true; context.frames=0;
    p::WriteU32LE(1048576,packet,16);
    require(client::Run(options),client::Result::Cancelled,"native-progressive-cancel-after-frame");
    context.cancel_after_frame=false; context.deadline=0;
    const std::wstring legacy=argc==5?std::wstring(argv[4]):(folder/L"cinecycles_worker.exe").wstring();
    if(argc==5) {
    options.executable=legacy.c_str(); context.frames=0;
    p::WriteU32LE(0,packet,20); p::WriteU32LE(8,packet,16);
    require(client::Run(options),client::Result::Ok,"native-progressive-fallback-to-legacy-worker");
    if(context.frames!=1) return 1;
    }
    options.executable=executable.c_str();
    auto original=packet;
    const size_t geometry_end=packet.size();packet.resize(geometry_end+28);
    p::WriteU32LE(2,packet,24);p::WriteU32LE(1,packet,geometry_end);
    auto f=[&](float value,size_t offset){p::WriteU32LE(std::bit_cast<std::uint32_t>(value),packet,offset);};
    f(.8f,24+112);f(.8f,24+116);f(.8f,24+120);
    f(100,24+136);f(0,24+140);f(0,24+144);
    f(2,geometry_end+4);f(2,geometry_end+8);f(-3,geometry_end+12);
    f(0,geometry_end+16);f(0,geometry_end+20);f(100,geometry_end+24);
    p::WriteU32LE(32,packet,16);p::WriteU32LE(0,packet,20);
    options.payload=reinterpret_cast<const unsigned char*>(packet.data());options.payload_size=static_cast<unsigned>(packet.size());
    require(client::Run(options),client::Result::Ok,"native-two-lights-cpu");
    double red=0,blue=0;for(size_t i=0;i<context.pixels.size();i+=4){red+=context.pixels[i];blue+=context.pixels[i+2];}
    if(red<.1 || blue<.1) return 1;
    p::WriteU32LE(1,packet,20);
    require(client::Run(options),client::Result::Ok,"native-two-lights-optix");
    if(argc==5){
      options.executable=legacy.c_str();
      require(client::Run(options),client::Result::UnsupportedFeature,"native-two-lights-refuse-legacy-worker");
    }
    packet=original;

  }
  std::ofstream report(output/"result.json");
  report<<"{\"status\":\"PASS\",\"scope\":\"native_cpp_client\",\"tests\":"<<tests<<",\"c4d_verified\":false}\n";
  return 0;
}
