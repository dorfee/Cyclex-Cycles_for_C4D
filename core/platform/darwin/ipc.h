// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Original SDK/STL-free Darwin transport glue. No protocol or renderer changes.
#if !defined(__APPLE__)
#error Cyclex Darwin IPC requires the macOS SDK
#endif
#include "../primitives.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include <dirent.h>

namespace cinecycles::platform::darwin {
enum class Status { Ok, Cancelled, Timeout, PeerClosed, Invalid, IoError, Busy, LaunchFailed };
using Cancelled = bool (*)(void*);
struct Wait {
 uint64_t deadline;
 Cancelled cancelled = nullptr;
 void* context = nullptr;
 Status Check() const {
  if(cancelled && cancelled(context))return Status::Cancelled;
  return NowMilliseconds()>=deadline?Status::Timeout:Status::Ok;
 }
};

class Fd {
 int value_=-1;
public:
 Fd()=default;
 explicit Fd(int value):value_(value) {}
 ~Fd(){Reset();}
 Fd(const Fd&)=delete;
 Fd& operator=(const Fd&)=delete;
 int Get() const{return value_;}
 bool Valid() const{return value_>=0;}
 int Release(){const int value=value_;value_=-1;return value;}
 void Reset(int next=-1){if(value_>=0)close(value_);value_=next;}
};

inline Status WaitFd(int fd,short events,const Wait& wait) {
 if(fd<0)return Status::Invalid;
 for(;;) {
  const Status state=wait.Check();if(state!=Status::Ok)return state;
  const uint64_t now=NowMilliseconds();
  const uint64_t remaining=wait.deadline>now?wait.deadline-now:0;
  pollfd item{fd,events,0};
  const int result=poll(&item,1,int(remaining<10?remaining:10));
  if(result<0){if(errno==EINTR)continue;return Status::IoError;}
  if(!result)continue;
  if(item.revents&POLLNVAL)return Status::IoError;
  if(item.revents&events)return Status::Ok; // Drain readable data before EOF.
  if(item.revents&(POLLHUP|POLLERR))return Status::PeerClosed;
 }
}

inline bool Hex(char c){return (c>='0'&&c<='9') || (c>='a'&&c<='f');}
inline bool Marker(const char* name) {
 if(!name || strlen(name)!=9 || (name[0]!='h' && name[0]!='w'))return false;
 for(unsigned i=1;i<9;++i)if(!Hex(name[i]))return false;
 return true;
}

// One host-owned namespace per worker lifetime. The worker only opens it.
// Markers are reserved BEFORE shm_open, so the host can clean even a killed
// worker's unpublished mappings. Never enumerate or delete unrelated global shm.
class Namespace {
 Fd directoryFd_;
 char directory_[80]{},endpoint_[96]{},token_[17]{};
 bool owner_=false;
 dev_t device_=0;
 ino_t inode_=0;
 bool AdoptDirectory(bool owner) {
  directoryFd_.Reset(open(directory_,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));
  struct stat info{};
  if(!directoryFd_.Valid() || fstat(directoryFd_.Get(),&info)!=0 || !S_ISDIR(info.st_mode) ||
     info.st_uid!=geteuid() || (info.st_mode&0777)!=0700){directoryFd_.Reset();return false;}
  device_=info.st_dev;inode_=info.st_ino;owner_=owner;return true;
 }
public:
 Namespace()=default;
 ~Namespace(){Close();}
 Namespace(const Namespace&)=delete;
 Namespace& operator=(const Namespace&)=delete;
 bool Valid() const{return directoryFd_.Valid();}
 int DirectoryFd() const{return directoryFd_.Get();}
 const char* Endpoint() const{return endpoint_;}
 const char* Directory() const{return directory_;}
 const char* Token() const{return token_;}
 Status Create() {
  if(Valid())return Status::Busy;
  unsigned char random[8]{};
  Fd entropy(open("/dev/urandom",O_RDONLY|O_CLOEXEC));
  if(!entropy.Valid())return Status::IoError;
  size_t offset=0;
  while(offset<sizeof(random)) {
   const ssize_t count=read(entropy.Get(),random+offset,sizeof(random)-offset);
   if(count<0 && errno==EINTR)continue;
   if(count<=0)return Status::IoError;
   offset+=size_t(count);
  }
  static const char digits[]="0123456789abcdef";
  for(unsigned i=0;i<8;++i){token_[i*2]=digits[random[i]>>4];token_[i*2+1]=digits[random[i]&15];}
  if(snprintf(directory_,sizeof(directory_),"/tmp/cxl-%s-XXXXXX",token_)<0 || !mkdtemp(directory_))return Status::IoError;
  if(!AdoptDirectory(true)){rmdir(directory_);return Status::IoError;}
  const int size=snprintf(endpoint_,sizeof(endpoint_),"%s/s",directory_);
  if(size<=0 || size>=int(sizeof(endpoint_))){Close();return Status::Invalid;}
  return Status::Ok;
 }
 Status OpenWorker(const char* endpoint) {
  if(Valid())return Status::Busy;
  // Exact generated path grammar; reject traversal, symlinks and foreign dirs.
  if(!endpoint || strlen(endpoint)!=34 || strncmp(endpoint,"/tmp/cxl-",9)!=0 ||
     endpoint[25]!='-' || strcmp(endpoint+32,"/s")!=0)return Status::Invalid;
  for(unsigned i=9;i<25;++i)if(!Hex(endpoint[i]))return Status::Invalid;
  for(unsigned i=26;i<32;++i) {
   const char c=endpoint[i];
   if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')))return Status::Invalid;
  }
  memcpy(directory_,endpoint,32);directory_[32]=0;
  memcpy(endpoint_,endpoint,35);memcpy(token_,endpoint+9,16);token_[16]=0;
  return AdoptDirectory(false)?Status::Ok:Status::IoError;
 }
 bool NameFor(const char* marker,char (&name)[32]) const {
  if(!Valid() || !Marker(marker))return false;
  const int n=snprintf(name,sizeof(name),"/cx-%s-%s",token_,marker);
  return n==30; // Below Darwin's 31-character shared memory name segment limit.
 }
 bool AcceptsName(const char* name) const {
  if(!Valid() || !name || strlen(name)!=30 || strncmp(name,"/cx-",4)!=0 ||
     strncmp(name+4,token_,16)!=0 || name[20]!='-')return false;
  return Marker(name+21);
 }
 Status Reserve(bool worker,char (&marker)[10],char (&name)[32]) const {
  if(!Valid())return Status::Invalid;
  static volatile Atomic64 sequence=0;
  const Atomic64 value=Increment64(&sequence);
  if(value<=0 || uint64_t(value)>0xffffffffu)return Status::Invalid;
  if(snprintf(marker,sizeof(marker),"%c%08x",worker?'w':'h',unsigned(value))!=9 || !NameFor(marker,name))return Status::Invalid;
  Fd reservation(openat(directoryFd_.Get(),marker,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
  return reservation.Valid()?Status::Ok:Status::IoError;
 }
 // Caller must close/reap the child before cleaning its namespace.
 bool Close() {
  bool clean=true;
  if(owner_ && Valid()) {
   DIR* entries=fdopendir(dup(directoryFd_.Get()));
   if(!entries)clean=false;
   else {
    rewinddir(entries);errno=0;
    for(dirent* entry=readdir(entries);entry;entry=readdir(entries)) {
     if(!Marker(entry->d_name))continue;
     struct stat info{};
     if(fstatat(directoryFd_.Get(),entry->d_name,&info,AT_SYMLINK_NOFOLLOW)!=0 ||
        !S_ISREG(info.st_mode) || info.st_uid!=geteuid()){clean=false;continue;}
     char name[32]{};
     if(NameFor(entry->d_name,name)) {
      const bool removed=shm_unlink(name)==0 || errno==ENOENT;
      if(!removed)clean=false; // Keep reservation for a subsequent cleanup retry.
      else if(unlinkat(directoryFd_.Get(),entry->d_name,0)!=0 && errno!=ENOENT)clean=false;
     }
     errno=0;
    }
    if(errno)clean=false;
    closedir(entries);
   }
   struct stat socketInfo{};
   if(fstatat(directoryFd_.Get(),"s",&socketInfo,AT_SYMLINK_NOFOLLOW)==0) {
    if(!S_ISSOCK(socketInfo.st_mode) || socketInfo.st_uid!=geteuid())clean=false;
    else if(unlinkat(directoryFd_.Get(),"s",0)!=0)clean=false;
   }else if(errno!=ENOENT)clean=false;
   struct stat current{};
   if(lstat(directory_,&current)!=0 || current.st_dev!=device_ || current.st_ino!=inode_)clean=false;
   else if(rmdir(directory_)!=0)clean=false; // Unexpected entries are retained, never recursively deleted.
  }
  if(owner_ && !clean)return false; // Keep the directory/name for diagnostics/retry.
  directoryFd_.Reset();owner_=false;directory_[0]=endpoint_[0]=token_[0]=0;
  return clean;
 }
};

class Socket {
 Fd fd_;
public:
 Socket()=default;
 Socket(const Socket&)=delete;
 Socket& operator=(const Socket&)=delete;
 int Get() const{return fd_.Get();}
 bool Valid() const{return fd_.Valid();}
 void Close(){fd_.Reset();}
 Status Adopt(int descriptor) {
  if(Valid()){close(descriptor);return Status::Busy;}
  fd_.Reset(descriptor);
  if(!Valid())return Status::IoError;
  const int flags=fcntl(Get(),F_GETFL);
  const int noSignal=1;
  if(flags<0 || fcntl(Get(),F_SETFL,flags|O_NONBLOCK)<0 || fcntl(Get(),F_SETFD,FD_CLOEXEC)<0 ||
     setsockopt(Get(),SOL_SOCKET,SO_NOSIGPIPE,&noSignal,sizeof(noSignal))!=0){Close();return Status::IoError;}
  return Status::Ok;
 }
 bool Peer(pid_t expected) const {
  uid_t uid=0;gid_t gid=0;pid_t pid=0;socklen_t size=sizeof(pid);
  return expected>0 && getpeereid(Get(),&uid,&gid)==0 && uid==geteuid() &&
   getsockopt(Get(),SOL_LOCAL,LOCAL_PEERPID,&pid,&size)==0 && size==sizeof(pid) && pid==expected;
 }
 Status Connect(const Namespace& space,pid_t host,const Wait& wait) {
  if(!space.Valid())return Status::Invalid;
  const Status ready=wait.Check();if(ready!=Status::Ok)return ready;
  Status status=Adopt(socket(AF_UNIX,SOCK_STREAM,0));if(status!=Status::Ok)return status;
  sockaddr_un address{};address.sun_family=AF_UNIX;
  const size_t length=strlen(space.Endpoint());
  if(length>=sizeof(address.sun_path)){Close();return Status::Invalid;}
  memcpy(address.sun_path,space.Endpoint(),length+1);
  address.sun_len=static_cast<unsigned char>(offsetof(sockaddr_un,sun_path)+length+1);
  const int connected=connect(Get(),reinterpret_cast<const sockaddr*>(&address),address.sun_len);
  if(connected!=0 && errno!=EINPROGRESS && errno!=EINTR){Close();return Status::IoError;}
  if(connected!=0) {
   status=WaitFd(Get(),POLLOUT,wait);
   if(status!=Status::Ok){Close();return status;}
   int error=0;socklen_t size=sizeof(error);
   if(getsockopt(Get(),SOL_SOCKET,SO_ERROR,&error,&size)!=0 || error){Close();return Status::IoError;}
  }
  if(!Peer(host)){Close();return Status::Invalid;}
  return Status::Ok;
 }
 Status Transfer(void* data,size_t bytes,bool write,const Wait& wait) {
  if(!Valid() || (!data && bytes))return Status::Invalid;
  // A terminal partial transfer has no recoverable message boundary. Close the
  // channel rather than let a caller retry from offset zero on a poisoned stream.
  const auto fail=[&](Status status){Close();return status;};
  auto* cursor=static_cast<unsigned char*>(data);
  size_t offset=0;
  while(offset<bytes) {
   const Status state=wait.Check();if(state!=Status::Ok)return fail(state);
   const ssize_t count=write?send(Get(),cursor+offset,bytes-offset,0):recv(Get(),cursor+offset,bytes-offset,0);
   if(count>0){offset+=size_t(count);continue;}
   if(count==0)return fail(Status::PeerClosed);
   if(errno==EINTR)continue;
   if(errno==EPIPE || errno==ECONNRESET)return fail(Status::PeerClosed);
   if(errno!=EAGAIN && errno!=EWOULDBLOCK)return fail(Status::IoError);
   const Status ready=WaitFd(Get(),write?POLLOUT:POLLIN,wait);
   if(ready!=Status::Ok)return fail(ready);
  }
  return Status::Ok;
 }
 Status Available(bool& readable) const {
  readable=false;unsigned char byte=0;
  const ssize_t count=recv(Get(),&byte,1,MSG_PEEK|MSG_DONTWAIT);
  if(count>0){readable=true;return Status::Ok;}
  if(count==0)return Status::PeerClosed;
  if(errno==EAGAIN || errno==EWOULDBLOCK || errno==EINTR)return Status::Ok;
  return Status::IoError;
 }
};

class Listener {
 Fd fd_;
public:
 Listener()=default;
 Listener(const Listener&)=delete;
 Listener& operator=(const Listener&)=delete;
 void Close(){fd_.Reset();}
 Status Open(const Namespace& space) {
  if(fd_.Valid())return Status::Busy;
  if(!space.Valid())return Status::Invalid;
  fd_.Reset(socket(AF_UNIX,SOCK_STREAM,0));if(!fd_.Valid())return Status::IoError;
  const int flags=fcntl(fd_.Get(),F_GETFL);
  if(flags<0 || fcntl(fd_.Get(),F_SETFL,flags|O_NONBLOCK)<0 || fcntl(fd_.Get(),F_SETFD,FD_CLOEXEC)<0){Close();return Status::IoError;}
  sockaddr_un address{};address.sun_family=AF_UNIX;
  const size_t length=strlen(space.Endpoint());
  if(length>=sizeof(address.sun_path)){Close();return Status::Invalid;}
  memcpy(address.sun_path,space.Endpoint(),length+1);
  address.sun_len=static_cast<unsigned char>(offsetof(sockaddr_un,sun_path)+length+1);
  if(bind(fd_.Get(),reinterpret_cast<const sockaddr*>(&address),address.sun_len)!=0 ||
     chmod(space.Endpoint(),0600)!=0 || listen(fd_.Get(),1)!=0){Close();return Status::IoError;}
  return Status::Ok;
 }
 Status Accept(Socket& output,pid_t worker,const Wait& wait) {
  if(!fd_.Valid() || output.Valid() || worker<=0)return Status::Invalid;
  for(;;) {
   Status status=WaitFd(fd_.Get(),POLLIN,wait);if(status!=Status::Ok)return status;
   const int descriptor=accept(fd_.Get(),nullptr,nullptr);
   if(descriptor<0){if(errno==EINTR || errno==EAGAIN || errno==EWOULDBLOCK)continue;return Status::IoError;}
   status=output.Adopt(descriptor);if(status!=Status::Ok)return status;
   if(output.Peer(worker))return Status::Ok;
   output.Close(); // Foreign peer cannot take the worker's authenticated slot.
  }
 }
};

class Mapping {
 Fd fd_,directoryFd_;
 char name_[32]{},marker_[10]{};
 void* view_=nullptr;
 size_t size_=0;
 bool owner_=false,writable_=false;
public:
 Mapping()=default;
 ~Mapping(){Close();}
 Mapping(const Mapping&)=delete;
 Mapping& operator=(const Mapping&)=delete;
 const char* Name() const{return name_;}
 const void* Data() const{return view_;}
 void* WritableData(){return writable_?view_:nullptr;}
 size_t Size() const{return size_;}
 void Close() {
  if(view_){munmap(view_,size_);view_=nullptr;}fd_.Reset();size_=0;
  const bool removed=!owner_ || shm_unlink(name_)==0 || errno==ENOENT;
  if(removed && directoryFd_.Valid() && marker_[0])unlinkat(directoryFd_.Get(),marker_,0);
  directoryFd_.Reset();owner_=false;writable_=false;name_[0]=marker_[0]=0;
 }
 Status Create(const Namespace& space,size_t bytes,bool worker) {
  if(fd_.Valid())return Status::Busy;
  if(!bytes || bytes>0x7fffffffu)return Status::Invalid;
  directoryFd_.Reset(fcntl(space.DirectoryFd(),F_DUPFD_CLOEXEC,0));
  if(!directoryFd_.Valid())return Status::IoError;
  Status state=space.Reserve(worker,marker_,name_);
  if(state!=Status::Ok){marker_[0]=0;Close();return state;}
  fd_.Reset(shm_open(name_,O_RDWR|O_CREAT|O_EXCL,0600));
  if(!fd_.Valid()){Close();return Status::IoError;}
  owner_=true;size_=bytes;
  if(fcntl(fd_.Get(),F_SETFD,FD_CLOEXEC)<0 || ftruncate(fd_.Get(),off_t(bytes))!=0){Close();return Status::IoError;}
  void* address=mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd_.Get(),0);
  if(address==MAP_FAILED){Close();return Status::IoError;}
  view_=address;writable_=true;return Status::Ok;
 }
 // Darwin rounds a shm object's size up to whole VM pages (16 KiB on Apple Silicon), so
 // fstat reports the page-rounded size. Accept exactly that rounding, nothing larger.
 static bool SizeMatches(uint64_t actual,uint64_t bytes) {
  const long page=sysconf(_SC_PAGESIZE);
  const uint64_t step=page>0?uint64_t(page):16384u;
  return actual>=bytes && actual<=(bytes+step-1)/step*step;
 }
 Status OpenRead(const Namespace& space,const char* name,size_t bytes) {
  if(fd_.Valid())return Status::Busy;
  if(!space.AcceptsName(name) || !bytes || bytes>0x7fffffffu)return Status::Invalid;
  fd_.Reset(shm_open(name,O_RDONLY,0));
  struct stat info{};
  if(!fd_.Valid() || fcntl(fd_.Get(),F_SETFD,FD_CLOEXEC)<0 || fstat(fd_.Get(),&info)!=0 ||
     info.st_size<0 || !SizeMatches(uint64_t(info.st_size),bytes) || info.st_uid!=geteuid() || (info.st_mode&077)!=0){Close();return Status::Invalid;}
  void* address=mmap(nullptr,bytes,PROT_READ,MAP_SHARED,fd_.Get(),0);
  if(address==MAP_FAILED){Close();return Status::IoError;}
  memcpy(name_,name,31);view_=address;size_=bytes;return Status::Ok;
 }
 bool Freeze(){if(!owner_ || !view_ || mprotect(view_,size_,PROT_READ)!=0)return false;writable_=false;return true;}
};
} // namespace cinecycles::platform::darwin
