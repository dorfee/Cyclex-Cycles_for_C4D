// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ipc.h"
#include <crt_externs.h>
#include <dlfcn.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>

namespace cinecycles::platform::darwin {
// Owned child only; never search for workers by name or kill another session.
// Use on the transport thread. Cleanup closes the socket first, sends TERM after
// its graceful deadline, then KILL and reaps this exact child (including EINTR).
class Process {
 pid_t pid_=-1;
 int status_=0;
 bool reaped_=false,statusKnown_=false;
public:
 Process()=default;
 ~Process(){Stop();}
 Process(const Process&)=delete;
 Process& operator=(const Process&)=delete;
 pid_t Pid() const{return pid_;}
 bool Reaped() const{return reaped_;}
 bool Success() const{return reaped_ && statusKnown_ && WIFEXITED(status_) && WEXITSTATUS(status_)==0;}
 Status Start(const char* executable,const char* resources,const Namespace& space) {
  if(pid_>0 && !reaped_)return Status::Busy;
  if(!executable || executable[0]!='/' || !resources || resources[0]!='/' || !space.Valid())return Status::Invalid;
  struct stat binary{},directory{};
  if(stat(executable,&binary)!=0 || !S_ISREG(binary.st_mode) || access(executable,X_OK)!=0 ||
     stat(resources,&directory)!=0 || !S_ISDIR(directory.st_mode))return Status::LaunchFailed;
  posix_spawnattr_t attributes;
  posix_spawn_file_actions_t actions;
  int error=posix_spawnattr_init(&attributes);
  if(error)return Status::LaunchFailed;
  error=posix_spawn_file_actions_init(&actions);
  if(error){posix_spawnattr_destroy(&attributes);return Status::LaunchFailed;}
  sigset_t empty,defaults;sigemptyset(&empty);sigemptyset(&defaults);
  sigaddset(&defaults,SIGTERM);sigaddset(&defaults,SIGINT);sigaddset(&defaults,SIGPIPE);
  const short flags=POSIX_SPAWN_SETPGROUP|POSIX_SPAWN_SETSIGMASK|POSIX_SPAWN_SETSIGDEF|POSIX_SPAWN_CLOEXEC_DEFAULT;
  error=posix_spawnattr_setflags(&attributes,flags);
  if(!error)error=posix_spawnattr_setpgroup(&attributes,0);
  if(!error)error=posix_spawnattr_setsigmask(&attributes,&empty);
  if(!error)error=posix_spawnattr_setsigdefault(&attributes,&defaults);
  if(!error) {
   // Both are public APIs. Resolve the standardized entry point where present,
   // then the older public Darwin extension, without raising deployment target
   // or compiling deprecated calls as errors with a newer SDK.
   using AddDirectory=int (*)(posix_spawn_file_actions_t*,const char*);
   auto add=reinterpret_cast<AddDirectory>(dlsym(RTLD_DEFAULT,"posix_spawn_file_actions_addchdir"));
   if(!add)add=reinterpret_cast<AddDirectory>(dlsym(RTLD_DEFAULT,"posix_spawn_file_actions_addchdir_np"));
   error=add?add(&actions,resources):ENOSYS;
  }
  // Explicit stdio, no inherited Cinema descriptors under CLOEXEC_DEFAULT.
  if(!error)error=posix_spawn_file_actions_addopen(&actions,STDIN_FILENO,"/dev/null",O_RDONLY,0);
  if(!error)error=posix_spawn_file_actions_addopen(&actions,STDOUT_FILENO,"/dev/null",O_WRONLY,0);
  if(!error)error=posix_spawn_file_actions_addopen(&actions,STDERR_FILENO,"/dev/null",O_WRONLY,0);
  char* arguments[]={const_cast<char*>(executable),const_cast<char*>("--pipe"),
   const_cast<char*>(space.Endpoint()),const_cast<char*>("--resources"),const_cast<char*>(resources),nullptr};
  pid_t child=-1;
  if(!error)error=posix_spawn(&child,executable,&actions,&attributes,arguments,*_NSGetEnviron());
  posix_spawn_file_actions_destroy(&actions);posix_spawnattr_destroy(&attributes);
  if(error)return Status::LaunchFailed;
  pid_=child;reaped_=false;statusKnown_=false;status_=0;return Status::Ok;
 }
 Status WaitExit(const Wait& wait) {
  if(pid_<=0)return Status::Invalid;
  for(;;) {
   if(reaped_)return Status::Ok;
   const pid_t result=waitpid(pid_,&status_,WNOHANG);
   if(result==pid_){reaped_=true;statusKnown_=true;return Status::Ok;}
   if(result<0){
    if(errno==EINTR){const Status state=wait.Check();if(state!=Status::Ok)return state;continue;}
    // A host-wide SIGCHLD reaper can consume our child. Never signal a PID that
    // is no longer waitable; it could already have been reused by another app.
    if(errno==ECHILD){reaped_=true;statusKnown_=false;}
    return Status::IoError;
   }
   const Status state=wait.Check();if(state!=Status::Ok)return state;
   poll(nullptr,0,5);
  }
 }
 void Stop(unsigned gracefulMs=2000) {
  if(pid_<=0 || reaped_)return;
  if(WaitExit({NowMilliseconds()+gracefulMs})==Status::Ok || reaped_)return;
  // The child has its own process group. No arbitrary PID is accepted by API.
  if(kill(-pid_,SIGTERM)!=0 && errno!=ESRCH)kill(pid_,SIGTERM);
  if(WaitExit({NowMilliseconds()+200})==Status::Ok || reaped_)return;
  if(kill(-pid_,SIGKILL)!=0 && errno!=ESRCH)kill(pid_,SIGKILL);
  // Final OS reap must outlive the child, on the transport thread, never UI.
  // It is not advertised as a bounded C4D shutdown; host teardown remains a gate.
  pid_t result;
  do{result=waitpid(pid_,&status_,0);}while(result<0 && errno==EINTR);
  statusKnown_=result==pid_;
  reaped_=statusKnown_ || (result<0 && errno==ECHILD);
 }
};

// Destruction order: connection -> child (cancel/kill/reap) -> listener -> namespace.
// Upper-layer Stop packet / cached watchdog diagnostics precede Close().
class WorkerSession {
 Namespace space_;
 Listener listener_;
 Process child_;
 Socket socket_;
 bool started_=false;
public:
 WorkerSession()=default;
 ~WorkerSession(){Close();}
 WorkerSession(const WorkerSession&)=delete;
 WorkerSession& operator=(const WorkerSession&)=delete;
 const Namespace& Space() const{return space_;}
 Socket& Channel(){return socket_;}
 Process& Child(){return child_;}
 Status Start(const char* executable,const char* resources,const Wait& wait) {
  if(started_ || space_.Valid())return Status::Busy;
  Status state=wait.Check();if(state!=Status::Ok)return state;
  state=space_.Create();if(state!=Status::Ok)return state;
  state=listener_.Open(space_);
  if(state==Status::Ok)state=child_.Start(executable,resources,space_);
  if(state==Status::Ok)state=listener_.Accept(socket_,child_.Pid(),wait);
  if(state!=Status::Ok){Close();return state;}
  listener_.Close();started_=true;return Status::Ok;
 }
 bool Close() {
  socket_.Close();child_.Stop();listener_.Close();started_=false;
  // Do not unlink while an owned child can still be using the registry.
  if(child_.Pid()>0 && !child_.Reaped())return false;
  return space_.Close();
 }
};
} // namespace cinecycles::platform::darwin
