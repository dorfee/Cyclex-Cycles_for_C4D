// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Explains an empty Cycles device list. Cycles reports why CUDA/OptiX did not initialize
// (CUEW load failure, cuInit error, OptiX error code) only through its log, which the worker
// used to drop: a log sink keeps the last warnings and errors (still echoed to stderr) and the
// "Requested device unavailable" error carries them plus the CUDA device count.
#include <cstdio>
#include <deque>
#include <mutex>
#include <string>
#include "device/device.h"
#include "util/log.h"
#include "util/path.h"

namespace cinecycles::worker {

inline std::mutex& CyclesLogMutex() {static std::mutex mutex;return mutex;}
inline std::deque<std::string>& CyclesLogLines() {static std::deque<std::string> lines;return lines;}

inline void CyclesLogSink(const ccl::LogLevel level,const char* file_line,const char* func,const char* msg) {
  (void)file_line;(void)func;
  const char* text=msg?msg:"";
  const char* tag=level<=ccl::LOG_LEVEL_DERROR?"error":(level<=ccl::LOG_LEVEL_DWARNING?"warning":"info");
  std::fprintf(stderr,"Cycles %s: %s\n",tag,text);
  if(level>ccl::LOG_LEVEL_DWARNING)return;
  std::lock_guard<std::mutex> lock(CyclesLogMutex());
  auto& lines=CyclesLogLines();
  lines.emplace_back(std::string(tag)+": "+text);
  while(lines.size()>8)lines.pop_front();
}

// Call once at startup, before the first device query.
inline void InstallCyclesLog() {ccl::log_init(&CyclesLogSink);}

inline std::string RecentCyclesProblems() {
  std::lock_guard<std::mutex> lock(CyclesLogMutex());
  std::string joined;
  for(const auto& line:CyclesLogLines()) {
    if(!joined.empty())joined+="; ";
    joined+=line;
  }
  if(joined.size()>600)joined=joined.substr(joined.size()-600);
  return joined;
}

// Full error text for an empty device list of the requested type.
inline std::string DeviceUnavailableReason(ccl::DeviceType type) {
  std::string reason="Requested device unavailable; no fallback";
  if(type==ccl::DEVICE_OPTIX || type==ccl::DEVICE_CUDA) {
    const auto cuda=ccl::Device::available_devices(ccl::DEVICE_MASK_CUDA);
    reason+=" (requested "+std::string(type==ccl::DEVICE_OPTIX?"OptiX":"CUDA")+"; CUDA devices: "+std::to_string(cuda.size());
    if(!cuda.empty())reason+=", first: "+cuda.front().description;
    const std::string kernels=ccl::path_get("lib");
    if(!ccl::path_exists(kernels))reason+=", kernel folder missing: "+kernels;
    reason+=")";
    reason+=cuda.empty()
      ?". The NVIDIA driver gave this process no CUDA device: driver not loaded, GPU disabled or powered off, or cuInit failed"
      :". CUDA works but OptiX did not initialize";
  }
  const std::string log=RecentCyclesProblems();
  reason+=log.empty()?". Cycles reported no reason":". Cycles: "+log;
  return reason;
}

}  // namespace cinecycles::worker
