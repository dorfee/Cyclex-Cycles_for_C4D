// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Worker-only observation glue. Never synchronizes a CUDA queue or changes device state.
#include "worker/worker_platform.h"
#include <cstdlib>
#include <ctime>
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>
#include <string>
#include "shared/build_identity.h"

namespace cinecycles::worker {
inline std::string FaultJson(const std::string& value) {
  std::string out="\"";
  for(unsigned char ch:value) {
    if(ch=='"' || ch=='\\') {out+='\\';out+=char(ch);}
    else if(ch<32) {char hex[7]{};std::snprintf(hex,sizeof(hex),"\\u%04x",unsigned(ch));out+=hex;}
    else out+=char(ch);
  }
  return out+'"';
}
#if defined(_WIN32)
// NVML v1 memory structure and public ABI. No redistributed vendor implementation.
// https://docs.nvidia.com/deploy/nvml-api/latest/api/group__nvmlDeviceQueries.html
class FaultMemory {
  struct Memory {unsigned long long total,free,used;};
  using Init=int(__cdecl*)();
  using Shutdown=int(__cdecl*)();
  using Driver=int(__cdecl*)(char*,unsigned);
  using HandleByPci=int(__cdecl*)(const char*,void**);
  using GetMemory=int(__cdecl*)(void*,Memory*);
  HMODULE module_=nullptr;
  Shutdown shutdown_=nullptr;
  GetMemory memory_=nullptr;
  void* device_=nullptr;
  bool initialized_=false;
  std::string status_="not selected";
public:
  std::string driver="unknown";
  FaultMemory()=default;
  FaultMemory(const FaultMemory&)=delete;
  FaultMemory& operator=(const FaultMemory&)=delete;
  ~FaultMemory(){if(initialized_ && shutdown_)shutdown_();if(module_)FreeLibrary(module_);}
  void Select(const std::string& pci) {
    device_=nullptr;
    if(pci.empty()){driver="unknown";status_="unavailable: no verified NVIDIA PCI bus ID (CPU: not applicable)";return;}
    if(!module_) {
      wchar_t system[MAX_PATH]{};
      const UINT n=GetSystemDirectoryW(system,MAX_PATH);
      if(!n || n>=MAX_PATH){status_="unavailable: system directory";return;}
      const std::wstring dll=std::wstring(system)+L"\\nvml.dll";
      module_=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
      if(!module_){status_="unavailable: System32 nvml.dll";return;}
    }
    const auto init=reinterpret_cast<Init>(GetProcAddress(module_,"nvmlInit_v2"));
    shutdown_=reinterpret_cast<Shutdown>(GetProcAddress(module_,"nvmlShutdown"));
    const auto version=reinterpret_cast<Driver>(GetProcAddress(module_,"nvmlSystemGetDriverVersion"));
    const auto handle=reinterpret_cast<HandleByPci>(GetProcAddress(module_,"nvmlDeviceGetHandleByPciBusId_v2"));
    memory_=reinterpret_cast<GetMemory>(GetProcAddress(module_,"nvmlDeviceGetMemoryInfo"));
    if(!init || !shutdown_ || !version || !handle || !memory_){status_="unavailable: NVML entry points";return;}
    if(!initialized_) {const int result=init();if(result){status_="nvmlInit_v2="+std::to_string(result);return;}initialized_=true;}
    char text[128]{};
    const int driver_result=version(text,unsigned(sizeof(text)));
    driver=driver_result?"unknown (NVML="+std::to_string(driver_result)+")":std::string(text);
    const int result=handle(pci.c_str(),&device_);
    if(result)device_=nullptr;
    status_=result?"nvmlDeviceGetHandleByPciBusId_v2="+std::to_string(result):"ready";
  }
  std::string Snapshot(std::string* brief=nullptr) const {
    Memory value{};
    const int result=device_ && memory_?memory_(device_,&value):-1;
    if(brief)*brief=result?"null":"["+std::to_string(value.free)+","+std::to_string(value.used)+"]";
    std::ostringstream out;
    out<<"{\"tick_ms\":"<<os::NowMs()<<",\"source\":\"NVML device-wide; WDDM accounting may be limited\",\"status\":";
    out<<FaultJson(result==-1?status_:result?"nvmlDeviceGetMemoryInfo="+std::to_string(result):"ok");
    out<<",\"total_bytes\":"<<(result?"null":std::to_string(value.total));
    out<<",\"free_bytes\":"<<(result?"null":std::to_string(value.free));
    out<<",\"used_bytes\":"<<(result?"null":std::to_string(value.used))<<'}';
    return out.str();
  }
};

#else
// No NVML outside Windows/NVIDIA. Unified-memory metrics belong to the Metal stage (B2.4);
// an unavailable observation is reported as such, never as zero VRAM.
class FaultMemory {
public:
  std::string driver="unknown";
  FaultMemory()=default;
  FaultMemory(const FaultMemory&)=delete;
  FaultMemory& operator=(const FaultMemory&)=delete;
  void Select(const std::string&) {}
  std::string Snapshot(std::string* brief=nullptr) const {
    if(brief)*brief="null";
    return "{\"tick_ms\":"+std::to_string(os::NowMs())+",\"source\":\"none\",\"status\":\"unavailable: NVML is Windows/NVIDIA only\",\"total_bytes\":null,\"free_bytes\":null,\"used_bytes\":null}";
  }
};
#endif

class FaultDiagnostics {
  struct Event {
    std::uint64_t sequence=0,tick=0,epoch=0,scene=0,render=0,revision=0;
    unsigned value=0;
    std::string stage,detail;
  };
  mutable std::mutex mutex_;
  std::array<Event,128> events_{};
  size_t next_=0,count_=0;
  std::uint64_t sequence_=0,epoch_=0,scene_=0,render_=0,progress_revision_=0,ack_revision_=0;
  std::string backend_="unknown",device_="unknown",device_id_,pci_;
  bool display_device_=false;
  std::string device_error_,cached_driver_="unknown";
  FaultMemory memory_;
  std::string before_="null",after_="null";
  std::string before_brief_="null",after_brief_="null";
public:
  void Context(std::uint64_t epoch,std::uint64_t scene,std::uint64_t render) {
    std::lock_guard<std::mutex> lock(mutex_);if(render_!=render){before_=after_="null";before_brief_=after_brief_="null";}epoch_=epoch;scene_=scene;render_=render;
  }
  void Record(const char* stage,std::uint64_t revision,unsigned value,const char* detail) noexcept {
    try {
      std::lock_guard<std::mutex> lock(mutex_);
      // Full sample/ACK stream remains in CSV; avoid evicting lifecycle milestones.
      const std::string kind(stage);
      if(kind=="frame_progress" || kind=="frame_ack") {
        auto& previous=kind=="frame_progress"?progress_revision_:ack_revision_;
        if(previous==revision)return;
        previous=revision;
      }
      Event& event=events_[next_];
      event={++sequence_,os::NowMs(),revision==render_?epoch_:0,
        revision==render_?scene_:0,render_,revision,value,std::string(stage).substr(0,96),
        detail?std::string(detail).substr(0,1536):std::string()};
      next_=(next_+1)%events_.size();count_=(std::min)(count_+1,events_.size());
    }catch(...){} // Diagnostics must never replace the render failure.
  }
  // Called only by the render thread, before rendering. Never calls a CUDA API after failure.
  void Select(const std::string& backend,const std::string& device,const std::string& id,
              const std::string& pci,bool display_device) {
    {std::lock_guard<std::mutex> lock(mutex_);backend_=backend;device_=device;device_id_=id;pci_=pci;display_device_=display_device;}
    memory_.Select(pci);Before();
  }
  void Before(){std::string brief;auto snapshot=memory_.Snapshot(&brief);std::lock_guard<std::mutex> lock(mutex_);cached_driver_=memory_.driver;before_=std::move(snapshot);before_brief_=std::move(brief);after_="null";after_brief_="null";}
  void DeviceError(const std::string& text){std::lock_guard<std::mutex> lock(mutex_);if(device_error_.empty())device_error_=text;}
  void After(){std::string brief;auto snapshot=memory_.Snapshot(&brief);std::lock_guard<std::mutex> lock(mutex_);after_=std::move(snapshot);after_brief_=std::move(brief);}
  static void WriteEvent(std::ostream& out,const Event& e) {
    out<<"{\"seq\":"<<e.sequence<<",\"tick_ms\":"<<e.tick<<",\"epoch\":"<<e.epoch
      <<",\"scene_revision\":"<<e.scene<<",\"render_revision\":"<<e.render
      <<",\"event_revision\":"<<e.revision<<",\"value\":"<<e.value
      <<",\"stage\":"<<FaultJson(e.stage)<<",\"detail\":"<<FaultJson(e.detail)<<'}';
  }
  // Cached snapshot only: control thread may dump before render join/cancel timeout. No foreign scene data, pixels or GPU allocations.
  std::string Dump(const std::string& first_error,unsigned code,bool device_failed) noexcept {
    try {
      const auto directory=os::TempDirectory();
      if(directory.empty())return {};
      const auto path=directory/("Cinecycles-worker-fault-"+
        std::to_string(os::ProcessId())+"-"+std::to_string(os::NowMs())+".json");
      std::ostringstream out;
      char time[64]{};
#if defined(_WIN32)
      SYSTEMTIME utc{};GetSystemTime(&utc);
      std::snprintf(time,sizeof(time),"%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",unsigned(utc.wYear),
        unsigned(utc.wMonth),unsigned(utc.wDay),unsigned(utc.wHour),unsigned(utc.wMinute),unsigned(utc.wSecond),unsigned(utc.wMilliseconds));
#else
      timespec now{};clock_gettime(CLOCK_REALTIME,&now);std::tm utc{};gmtime_r(&now.tv_sec,&utc);
      std::snprintf(time,sizeof(time),"%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",utc.tm_year+1900,utc.tm_mon+1,
        utc.tm_mday,utc.tm_hour,utc.tm_min,utc.tm_sec,int(now.tv_nsec/1000000));
#endif
      std::unique_lock<std::mutex> lock(mutex_);
      const auto& cause=device_error_.empty()?first_error:device_error_;
      const auto begin=cause.find('('),end=cause.rfind(')');
      const std::string reported=begin!=std::string::npos && end>begin?cause.substr(begin+1,end-begin-1):"unknown";
      char blocking[128]{};std::size_t env=0;
      if(const char* value=std::getenv("CUDA_LAUNCH_BLOCKING")){env=std::strlen(value);if(env<sizeof(blocking))std::memcpy(blocking,value,env+1);}
      out<<"{\"schema\":1,\"utc\":"<<FaultJson(time)<<",\"worker_build\":"<<FaultJson(CINECYCLES_WORKER_BUILD_ID)
        <<",\"cycles_sha\":"<<FaultJson(CINECYCLES_CYCLES_SHA)<<",\"protocol\":1,\"first_error\":"<<FaultJson(first_error)
        <<",\"code\":"<<code<<",\"device_failed\":"<<(device_failed?"true":"false")
        <<",\"device_error\":"<<FaultJson(device_error_)
        <<",\"epoch\":"<<epoch_<<",\"scene_revision\":"<<scene_<<",\"render_revision\":"<<render_
        <<",\"backend\":"<<FaultJson(backend_)<<",\"device\":"<<FaultJson(device_)
        <<",\"device_id\":"<<FaultJson(device_id_)<<",\"pci_bus_id\":"<<FaultJson(pci_)
        <<",\"driver\":"<<FaultJson(cached_driver_)<<",\"display_device_hint\":"<<(display_device_?"true":"false")
        <<",\"cinema_gpu_sharing\":\"unknown; display_device is not a per-process observation\""
        <<",\"vram_before_sync\":"<<before_<<",\"vram_after_render_or_error\":"<<after_
        <<",\"reported_kernel_context\":"<<FaultJson(reported)
        <<",\"kernel_at_fault\":\"unknown; reported context is the detection site\""
        <<",\"cuda_launch_blocking\":"<<(env && env<sizeof(blocking)?FaultJson(blocking):"null")
        <<",\"gpu_drain_proven\":false,\"ring_capacity\":128,\"detail_limit_bytes\":1536,\"history\":[";
      const size_t first=(next_+events_.size()-count_)%events_.size();
      for(size_t i=0;i<count_;++i){if(i)out<<',';WriteEvent(out,events_[(first+i)%events_.size()]);}
      out<<"],\"last20\":[";
      const size_t tail=count_>20?count_-20:0;
      for(size_t i=tail;i<count_;++i){if(i!=tail)out<<',';WriteEvent(out,events_[(first+i)%events_.size()]);}
      out<<"]}\n";const std::string bytes=out.str();lock.unlock();
      std::ofstream file(path,std::ios::binary|std::ios::trunc);if(!file)return {};file<<bytes;file.close();if(!file)return {};
      return os::PathUtf8(path);
    }catch(...){return {};}
  }
  std::string Summary() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return "ctx={\"backend\":"+FaultJson(backend_)+",\"device\":"+FaultJson(device_)+
      ",\"driver\":"+FaultJson(cached_driver_)+",\"vram_device_free_used_before_bytes\":"+before_brief_+
      ",\"vram_device_free_used_after_bytes\":"+after_brief_+"}";
  }
};
inline FaultDiagnostics& FaultLog(){static FaultDiagnostics log;return log;}
} // namespace cinecycles::worker
