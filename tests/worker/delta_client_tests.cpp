// SPDX-License-Identifier: GPL-3.0-or-later
// Uses the exact SDK adapter mailbox and IPC client against the linked worker.
#include "core/worker_client.h"
#include "core/delta_mailbox.h"
#include "shared/scene_delta_model.h"
#include <fstream>
#include <filesystem>
#include <iostream>
#include <atomic>
#include <thread>
#include <cmath>
namespace d=cinecycles::delta;
namespace client=cinecycles::client;
struct Context {d::Mailbox box;std::atomic<bool> first{false},stop{false};unsigned frames=0,acks=0;d::U64 lastScene=0;ULONGLONG deadline=0;};
static bool Cancel(void* p){auto& c=*static_cast<Context*>(p);return c.stop || GetTickCount64()>c.deadline;}
static bool Changed(void* p){return static_cast<Context*>(p)->box.Ready();}
static void Wait(void* p,unsigned ms){static_cast<Context*>(p)->box.Wait(ms);}
static bool Next(void* p,client::Options& o){auto& c=*static_cast<Context*>(p);if(!c.box.Next())return false;const auto* b=c.box.Packet();o.payload=b->data;o.payload_size=b->size;o.width=d::R32(b->data+8);o.height=d::R32(b->data+12);o.revision=d::R64(b->data);o.message_type=d::R32(b->data+28)&d::kFull?d::kLoad:d::kUpdate;return true;}
static bool Applied(void* p,d::U64 epoch,d::U64 scene,d::U64 render){auto& c=*static_cast<Context*>(p);++c.acks;c.lastScene=scene;return c.box.Applied(epoch,scene,render);}
static void Progress(void* p,unsigned samples,unsigned,d::U64 render){static_cast<Context*>(p)->box.Progress(render,samples);}
static bool Frame(void* p,const float* pixels,unsigned width,unsigned height,d::U64,d::U64 epoch,d::U64 scene,d::U64){auto& c=*static_cast<Context*>(p);if(epoch!=17 || scene!=c.lastScene)return false;for(size_t i=0;i<size_t(width)*height*4;++i)if(!std::isfinite(pixels[i]))return false;++c.frames;c.first=true;if(scene>=2)c.stop=true;return true;}
int wmain(int argc,wchar_t** argv){
 if(argc!=3)return 2;
 std::ifstream file(std::filesystem::path(argv[2]),std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),{});d::Transaction t;std::string error;
 if(!d::Decode(bytes.data(),unsigned(bytes.size()),t,error)){std::cerr<<error;return 2;}
 Context c;c.deadline=GetTickCount64()+30000;d::Quality q;q.width=64;q.height=64;q.samples=4;
 if(!c.box.Begin(17,q))return 2;
 std::vector<d::Field> fields;for(const auto& op:t.operations)fields.push_back({op.key,op.value->data(),unsigned(op.value->size())});
 if(!c.box.Publish(fields.data(),unsigned(fields.size()),GetTickCount64()))return 2;
 std::thread source([&]{while(!c.first && !Cancel(&c))Sleep(1);if(Cancel(&c))return;unsigned char f[4];d::WF(f,.9f);d::Field edit{{1,d::Camera,2},f,4};if(!c.box.Publish(&edit,1,GetTickCount64()))c.stop=true;});
 const std::filesystem::path folder(argv[1]);const auto executable=(folder/L"cinecycles_worker_plan15-test.exe").wstring(),resources=folder.wstring();
 client::Options o{};o.executable=executable.c_str();o.resources=resources.c_str();o.context=&c;o.incremental=true;o.progressive=true;o.cancelled=Cancel;o.next=Next;o.changed=Changed;o.wait_changes=Wait;o.applied=Applied;o.scene_frame=Frame;o.revision_progress=Progress;
 if(!Next(&c,o)){c.stop=true;source.join();return 2;}
 const auto result=client::Run(o);c.stop=true;source.join();
 std::cout<<"result="<<int(result)<<" frames="<<c.frames<<" applied="<<c.acks<<" scene="<<c.lastScene<<'\n';
 return result==client::Result::Cancelled && c.frames>=2 && c.acks>=2 && c.lastScene>=2?0:1;
}
