// SPDX-License-Identifier: GPL-3.0-or-later
// Prepared source ONLY. A concrete Mac build and execution need user permission.
// The self-spawned fixture exercises OS IPC, not a renderer or GPU capability.
#include "core/platform/darwin/process.h"
#include <mach-o/dyld.h>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>

namespace ipc=cinecycles::platform::darwin;
namespace platform=cinecycles::platform;
static void Check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
static ipc::Wait Deadline(unsigned ms=5000){return {platform::NowMilliseconds()+ms};}
static bool Cancel(void*){return true;}

static int Peer(int argc,char** argv) {
 Check(argc==5 && std::strcmp(argv[1],"--pipe")==0 && std::strcmp(argv[3],"--resources")==0,"fixture args");
 struct stat actual{},expected{};
 Check(stat(".",&actual)==0 && stat(argv[4],&expected)==0 && actual.st_ino==expected.st_ino && actual.st_dev==expected.st_dev,"UTF-8 resources cwd");
 ipc::Namespace space;Check(space.OpenWorker(argv[2])==ipc::Status::Ok,"worker namespace");
 ipc::Socket socket;Check(socket.Connect(space,getppid(),Deadline())==ipc::Status::Ok,"authenticated worker connect");
 unsigned char command=0;
 const auto status=socket.Transfer(&command,1,false,Deadline());
 if(status==ipc::Status::PeerClosed)return 0; // Cancellation closes the control socket.
 Check(status==ipc::Status::Ok,"fixture command");
 if(command=='H') {
  Check(socket.Transfer(&command,1,false,Deadline())==ipc::Status::PeerClosed,"host EOF");return 0;
 }
 if(command=='K') {
  struct sigaction ignored{};ignored.sa_handler=SIG_IGN;sigemptyset(&ignored.sa_mask);
  Check(sigaction(SIGTERM,&ignored,nullptr)==0,"fixture ignores TERM");
  unsigned char ready='R';Check(socket.Transfer(&ready,1,true,Deadline())==ipc::Status::Ok,"stuck fixture ready");
  for(;;)poll(nullptr,0,1000); // Only the parent's forced cleanup can terminate it.
 }
 ipc::Mapping output;
 Check(output.Create(space,12*sizeof(float),true)==ipc::Status::Ok,"worker frame mapping");
 if(command=='U') {
  unsigned char ready='R';Check(socket.Transfer(&ready,1,true,Deadline())==ipc::Status::Ok,"unpublished mapping reserved");
  _exit(0); // No descriptor/name reached the host; only the registry knows it.
 }
 if(command=='F') {
  char name[31]{};
  Check(socket.Transfer(name,30,false,Deadline())==ipc::Status::Ok,"source descriptor");
  ipc::Mapping input;Check(input.OpenRead(space,name,12*sizeof(float))==ipc::Status::Ok,"source readonly mapping");
  std::memcpy(output.WritableData(),input.Data(),12*sizeof(float));
 }else Check(command=='L',"known command");
 Check(output.Freeze() && output.WritableData()==nullptr,"published bytes immutable");
 char name[31]{};std::memcpy(name,output.Name(),31);
 Check(socket.Transfer(name,30,true,Deadline())==ipc::Status::Ok,"frame descriptor");
 if(command=='L')_exit(0); // Simulate abrupt exit: no destructors/known FrameAck.
 unsigned char ack=0;
 Check(socket.Transfer(&ack,1,false,Deadline())==ipc::Status::Ok && ack=='A',"ACK before release");
 return 0;
}

int main(int argc,char** argv) {
 try {
  if(argc>1)return Peer(argc,argv);
  char executable[4096]{};uint32_t capacity=sizeof(executable);
  Check(_NSGetExecutablePath(executable,&capacity)==0,"fixture executable path");
  char absolute[4096]{};Check(realpath(executable,absolute)!=nullptr,"absolute fixture path");
  char root[]="/tmp/cxl-res-XXXXXX";
  Check(mkdtemp(root)!=nullptr,"fixture resource directory");
  char resources[128]{};std::snprintf(resources,sizeof(resources),"%s/texture space-\xd1\x82\xd0\xb5\xd1\x81\xd1\x82",root);
  Check(mkdir(resources,0700)==0,"UTF-8 resource folder");
  struct ResourceCleanup {const char* resources;const char* root;~ResourceCleanup(){rmdir(resources);rmdir(root);}} cleanup{resources,root};

  ipc::Namespace unrelated;
  Check(unrelated.Create()==ipc::Status::Ok,"unrelated namespace");
  ipc::Mapping retained;
  Check(retained.Create(unrelated,64,false)==ipc::Status::Ok,"unrelated live mapping");
  {
   ipc::WorkerSession session;
   Check(session.Start(absolute,resources,Deadline())==ipc::Status::Ok,"spawn + UID/PID authenticated channel");
   struct stat permissions{};
   Check(stat(session.Space().Directory(),&permissions)==0 && (permissions.st_mode&0777)==0700,"private session directory");
   ipc::Mapping source;
   const float rgba[12]={0.2f,0.4f,0.6f,0.0f, 0.1f,0.2f,0.3f,0.5f, 0.7f,0.8f,0.9f,1.0f};
   Check(source.Create(session.Space(),sizeof(rgba),false)==ipc::Status::Ok,"host scene bytes");
   std::memcpy(source.WritableData(),rgba,sizeof(rgba));Check(source.Freeze(),"host bytes immutable");
   ipc::Mapping wrong;
   Check(wrong.OpenRead(unrelated,source.Name(),sizeof(rgba))==ipc::Status::Invalid,"reject cross-session name");
   Check(wrong.OpenRead(session.Space(),source.Name(),sizeof(rgba)+size_t(sysconf(_SC_PAGESIZE)))==ipc::Status::Invalid,"reject truncated mapping before mmap (beyond the page-rounded size)");
   unsigned char command='F';
   Check(session.Channel().Transfer(&command,1,true,Deadline())==ipc::Status::Ok,"send render fixture command");
   char sourceName[31]{};std::memcpy(sourceName,source.Name(),31);
   Check(session.Channel().Transfer(sourceName,30,true,Deadline())==ipc::Status::Ok,"send mapped source name");
   char name[31]{};Check(session.Channel().Transfer(name,30,false,Deadline())==ipc::Status::Ok,"receive mapped frame name");
   {
    ipc::Mapping frame;
    Check(frame.OpenRead(session.Space(),name,sizeof(rgba))==ipc::Status::Ok,"map RGBA Float32 read-only");
    Check(std::memcmp(frame.Data(),rgba,sizeof(rgba))==0,"alpha 0/0.5/1 bytes preserved");
   } // Reader unmaps BEFORE ACK permits producer release.
   unsigned char ack='A';Check(session.Channel().Transfer(&ack,1,true,Deadline())==ipc::Status::Ok,"frame ACK");
   Check(session.Child().WaitExit(Deadline())==ipc::Status::Ok && session.Child().Success(),"worker exits and is reaped");
   source.Close();Check(session.Close(),"clean owned namespace");
  }
  {
   ipc::WorkerSession session;
   Check(session.Start(absolute,resources,Deadline())==ipc::Status::Ok,"spawn crash fixture");
   char directory[80]{};std::strcpy(directory,session.Space().Directory());
   unsigned char command='L';Check(session.Channel().Transfer(&command,1,true,Deadline())==ipc::Status::Ok,"abandoned mapping trigger");
   char name[31]{};Check(session.Channel().Transfer(name,30,false,Deadline())==ipc::Status::Ok,"abandoned mapping name");
   Check(session.Child().WaitExit(Deadline())==ipc::Status::Ok,"reap abrupt fixture");
   Check(session.Close(),"registry cleans unpublished/unacknowledged mapping");
   ipc::Fd missing(shm_open(name,O_RDONLY,0));Check(!missing.Valid() && errno==ENOENT,"abandoned shm removed");
   struct stat info{};Check(lstat(directory,&info)!=0 && errno==ENOENT,"private dir removed");
   ipc::Mapping other;Check(other.OpenRead(unrelated,retained.Name(),64)==ipc::Status::Ok,"unrelated mapping retained");
  }
  {
   ipc::WorkerSession session;
   Check(session.Start(absolute,resources,Deadline())==ipc::Status::Ok,"spawn unpublished fixture");
   unsigned char command='U';Check(session.Channel().Transfer(&command,1,true,Deadline())==ipc::Status::Ok,"unpublished mapping trigger");
   unsigned char ready=0;Check(session.Channel().Transfer(&ready,1,false,Deadline())==ipc::Status::Ok && ready=='R',"unpublished mapping ready");
   Check(session.Child().WaitExit(Deadline())==ipc::Status::Ok,"reap unpublished fixture");
   char name[32]{};
   DIR* entries=opendir(session.Space().Directory());Check(entries!=nullptr,"read owned registry");
   for(dirent* entry=readdir(entries);entry;entry=readdir(entries)) {
    if(ipc::Marker(entry->d_name) && entry->d_name[0]=='w')session.Space().NameFor(entry->d_name,name);
   }
   closedir(entries);Check(name[0]!=0,"registry retains unpublished name");
   {ipc::Fd live(shm_open(name,O_RDONLY,0));Check(live.Valid(),"unpublished shm survives crashed producer");}
   Check(session.Close(),"registry-only cleanup succeeds");
   ipc::Fd missing(shm_open(name,O_RDONLY,0));Check(!missing.Valid() && errno==ENOENT,"unpublished shm removed without a descriptor");
  }
  {
   ipc::WorkerSession session;
   Check(session.Start(absolute,resources,Deadline())==ipc::Status::Ok,"spawn idle fixture");
   unsigned char command='H';Check(session.Channel().Transfer(&command,1,true,Deadline())==ipc::Status::Ok,"idle fixture command");
   Check(session.Channel().Transfer(&command,1,false,{platform::NowMilliseconds()+5000,Cancel,nullptr})==ipc::Status::Cancelled && !session.Channel().Valid(),"cancel closes terminal stream");
   Check(session.Close() && session.Child().Success(),"EOF cancels fixture and reaps child");
  }
  {
   ipc::WorkerSession session;
   Check(session.Start(absolute,resources,Deadline())==ipc::Status::Ok,"spawn stuck fixture");
   unsigned char command='K';Check(session.Channel().Transfer(&command,1,true,Deadline())==ipc::Status::Ok,"stuck fixture trigger");
   unsigned char ready=0;Check(session.Channel().Transfer(&ready,1,false,Deadline())==ipc::Status::Ok && ready=='R',"stuck fixture ready");
   Check(session.Close() && session.Child().Reaped() && !session.Child().Success(),"TERM-resistant child is killed/reaped before namespace cleanup");
  }
  {
   ipc::WorkerSession session;
   Check(session.Start(absolute,resources,Deadline())==ipc::Status::Ok,"spawn timeout fixture");
   unsigned char command='H';Check(session.Channel().Transfer(&command,1,true,Deadline())==ipc::Status::Ok,"timeout fixture command");
   Check(session.Channel().Transfer(&command,1,false,Deadline(20))==ipc::Status::Timeout && !session.Channel().Valid(),"timeout closes terminal stream");
   Check(session.Close() && session.Child().Success(),"timeout cleanup reaps child");
  }
  {
   int pair[2]{};Check(socketpair(AF_UNIX,SOCK_STREAM,0,pair)==0,"partial transfer pair");
   ipc::Socket writer,reader;
   Check(writer.Adopt(pair[0])==ipc::Status::Ok && reader.Adopt(pair[1])==ipc::Status::Ok,"nonblocking socket pair");
   std::vector<unsigned char> input(2*1024*1024),output(input.size());
   for(size_t i=0;i<input.size();++i)input[i]=static_cast<unsigned char>(i*37);
   ipc::Status readStatus=ipc::Status::IoError;
   std::thread consumer([&]{readStatus=reader.Transfer(output.data(),output.size(),false,Deadline());});
   const auto writeStatus=writer.Transfer(input.data(),input.size(),true,Deadline());consumer.join();
   Check(writeStatus==ipc::Status::Ok && readStatus==ipc::Status::Ok && input==output,"partial I/O reconstructs exact bytes");
   reader.Close();unsigned char byte=1;
   Check(writer.Transfer(&byte,1,true,Deadline())==ipc::Status::PeerClosed,"peer close returns status without SIGPIPE");
  }
  std::cout<<"darwin_transport: OS fixture cases passed\n";return 0;
 }catch(const std::exception& error){std::cerr<<"darwin_transport: "<<error.what()<<'\n';return 1;}
}
