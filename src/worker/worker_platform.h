// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Worker OS boundary: control channel, frame/scene mappings, temp dir, clock.
// Windows bodies are the original main.cpp calls (named pipe PIPE_NOWAIT,
// Local\ file mappings, PeekNamedPipe); macOS uses core/platform/darwin/ipc.h.
// Protocol, ACK ordering and validation stay in main.cpp.
#include "core/platform/primitives.h"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>
#if defined(__APPLE__)
#include "core/platform/darwin/ipc.h"
#elif !defined(_WIN32)
#error Cyclex worker supports Windows and macOS only
#endif

namespace cinecycles::worker::os {
inline std::uint64_t NowMs() {return ::cinecycles::platform::NowMilliseconds();}
inline std::uint64_t ProcessId() {return ::cinecycles::platform::CurrentProcessId();}
inline void SleepMs(unsigned ms) {::cinecycles::platform::SleepMilliseconds(ms);}

// Per-user temp directory; empty path on failure.
inline std::filesystem::path TempDirectory() {
#if defined(_WIN32)
  wchar_t directory[32768]{};
  const DWORD n=GetTempPathW(DWORD(sizeof(directory)/sizeof(directory[0])),directory);
  if(!n || n>=sizeof(directory)/sizeof(directory[0]))return {};
  return std::filesystem::path(directory);
#elif defined(__APPLE__)
  // Same folder as the plugin journal: ~/Library/Logs/Cyclex (visible in Console.app).
  const char* home=std::getenv("HOME");
  if(!home || home[0]!='/')return {};
  std::error_code error;
  const auto path=std::filesystem::path(home)/"Library"/"Logs"/"Cyclex";
  std::filesystem::create_directories(path,error);
  return error?std::filesystem::path():path;
#else
  std::error_code error;
  auto path=std::filesystem::temp_directory_path(error);
  return error?std::filesystem::path():path;
#endif
}
inline std::string PathUtf8(const std::filesystem::path& path) {
#if defined(_WIN32)
  const auto wide=path.wstring();
  const int size=WideCharToMultiByte(CP_UTF8,0,wide.c_str(),int(wide.size()),nullptr,0,nullptr,nullptr);
  if(size<=0)return {};
  std::string utf8(size,'\0');
  WideCharToMultiByte(CP_UTF8,0,wide.c_str(),int(wide.size()),utf8.data(),size,nullptr,nullptr);
  return utf8;
#else
  return path.string();
#endif
}

enum class ReadStatus {Ok, Broken, Timeout, Failed};

class Channel {
#if defined(_WIN32)
  HANDLE pipe_=INVALID_HANDLE_VALUE;
  ::cinecycles::platform::Waiter wait_; // Precise short sleep inside ReadExact.
#else
  ::cinecycles::platform::darwin::Namespace space_;
  ::cinecycles::platform::darwin::Socket socket_;
#endif
public:
  Channel()=default;
  Channel(const Channel&)=delete;
  Channel& operator=(const Channel&)=delete;
  ~Channel() {
#if defined(_WIN32)
    if(pipe_ && pipe_!=INVALID_HANDLE_VALUE)CloseHandle(pipe_);
#else
    socket_.Close();
#endif
  }
  // false: the client connected and closed before acceptance (exit 0). Throws on error.
  bool Accept(const std::string& endpoint) {
#if defined(_WIN32)
    if (endpoint.rfind("\\\\.\\pipe\\cinecycles-", 0) != 0) throw std::runtime_error("Invalid pipe namespace");
    pipe_=CreateNamedPipeA(endpoint.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
      PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_NOWAIT | PIPE_REJECT_REMOTE_CLIENTS,
      1, 65536, 65536, 0, nullptr);
    if (pipe_ == INVALID_HANDLE_VALUE) throw std::runtime_error("CreateNamedPipe failed");
    const auto connect_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (!ConnectNamedPipe(pipe_, nullptr)) {
      const DWORD e = GetLastError();
      if (e == ERROR_PIPE_CONNECTED) break;
      if (e == ERROR_NO_DATA) return false;
      if (e != ERROR_PIPE_LISTENING || std::chrono::steady_clock::now() > connect_deadline) throw std::runtime_error("Client connection timeout/error");
      Sleep(5);
    }
    return true;
#else
    namespace dw=::cinecycles::platform::darwin;
    if(space_.OpenWorker(endpoint.c_str())!=dw::Status::Ok) throw std::runtime_error("Invalid pipe namespace");
    // The host listens before spawning; only its exact PID is accepted as peer.
    if(socket_.Connect(space_,getppid(),dw::Wait{NowMs()+30000})!=dw::Status::Ok)
      throw std::runtime_error("Client connection timeout/error");
    return true;
#endif
  }
  // <0 broken channel, 0 nothing pending, >0 readable.
  int Available() {
#if defined(_WIN32)
    DWORD available = 0;
    if (!PeekNamedPipe(pipe_, nullptr, 0, nullptr, &available, nullptr)) return -1;
    return available?1:0;
#else
    bool readable=false;
    if(socket_.Available(readable)!=::cinecycles::platform::darwin::Status::Ok)return -1;
    return readable?1:0;
#endif
  }
  ReadStatus ReadExact(std::byte* output, std::size_t size, std::chrono::steady_clock::time_point deadline) {
#if defined(_WIN32)
    DWORD received = 0;
    while (received < size) {
      DWORD available = 0;
      if (!PeekNamedPipe(pipe_, nullptr, 0, nullptr, &available, nullptr)) return ReadStatus::Broken;
      if (std::chrono::steady_clock::now() >= deadline) return ReadStatus::Timeout;
      if (!available) { wait_.Wait(1); continue; }
      DWORD n = 0;
      if (!ReadFile(pipe_, output + received, (std::min)(available, DWORD(size) - received), &n, nullptr) || !n) return ReadStatus::Failed;
      received += n;
    }
    return ReadStatus::Ok;
#else
    namespace dw=::cinecycles::platform::darwin;
    if(!size)return ReadStatus::Ok;
    const auto now=std::chrono::steady_clock::now();
    const auto remaining=deadline>now?std::chrono::duration_cast<std::chrono::milliseconds>(deadline-now).count():0;
    const dw::Status state=socket_.Transfer(output,size,false,dw::Wait{NowMs()+std::uint64_t(remaining)});
    if(state==dw::Status::Ok)return ReadStatus::Ok;
    return state==dw::Status::Timeout?ReadStatus::Timeout:ReadStatus::Broken;
#endif
  }
  // Throws on a broken/stalled channel so a stalled reader cannot deadlock shutdown.
  void WriteAll(const std::byte* data, std::size_t size) {
#if defined(_WIN32)
    DWORD n = 0;
    if (!WriteFile(pipe_, data, static_cast<DWORD>(size), &n, nullptr) || n != size)
      throw std::runtime_error("Pipe write failed/stalled");
#else
    namespace dw=::cinecycles::platform::darwin;
    if(socket_.Transfer(const_cast<std::byte*>(data),size,true,dw::Wait{NowMs()+5000})!=dw::Status::Ok)
      throw std::runtime_error("Pipe write failed/stalled");
#endif
  }
#if defined(__APPLE__)
  const ::cinecycles::platform::darwin::Namespace& Space() const {return space_;}
#endif
};

// Worker-produced frame: kept until the host's FrameAck, then released.
class FrameMapping {
#if defined(_WIN32)
  HANDLE handle_=nullptr;
  void* view_=nullptr;
#else
  ::cinecycles::platform::darwin::Mapping mapping_;
#endif
  std::string name_;
public:
  FrameMapping()=default;
  FrameMapping(const FrameMapping&)=delete;
  FrameMapping& operator=(const FrameMapping&)=delete;
  ~FrameMapping() {release();}
  void release() {
#if defined(_WIN32)
    if (view_) { UnmapViewOfFile(view_); view_=nullptr; }
    if (handle_ && handle_ != INVALID_HANDLE_VALUE) { CloseHandle(handle_); handle_=nullptr; }
#else
    mapping_.Close();
#endif
    name_.clear();
  }
  // Returns the writable view; the published name is Name().
  void* create(Channel& channel, std::uint64_t sequence, std::size_t size) {
#if defined(_WIN32)
    (void)channel;
    name_="Local\\cinecycles-frame-"+std::to_string(ProcessId())+"-"+std::to_string(sequence);
    handle_ = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, DWORD(size), name_.c_str());
    const DWORD error = GetLastError();
    if (!handle_ || error == ERROR_ALREADY_EXISTS) throw std::runtime_error("Mapping creation/collision");
    view_ = MapViewOfFile(handle_, FILE_MAP_WRITE, 0, 0, size);
    if (!view_) throw std::runtime_error("MapViewOfFile failed");
    return view_;
#else
    (void)sequence;
    namespace dw=::cinecycles::platform::darwin;
    mapping_.Close();
    if(mapping_.Create(channel.Space(),size,true)!=dw::Status::Ok)throw std::runtime_error("Mapping creation/collision");
    name_=mapping_.Name();
    return mapping_.WritableData();
#endif
  }
  // After the pixels are written: producer view becomes read-only on macOS.
  void publish() {
#if defined(__APPLE__)
    if(!mapping_.Freeze())throw std::runtime_error("Mapping freeze failed");
#endif
  }
  const std::string& name() const {return name_;}
};

// Host-produced scene snapshot, read-only for one START/delta request.
class SceneMapping {
#if defined(_WIN32)
  HANDLE handle_=nullptr;
  const void* view_=nullptr;
#else
  ::cinecycles::platform::darwin::Mapping mapping_;
#endif
public:
  enum class Open {Ok, BadName, Unavailable};
  SceneMapping()=default;
  SceneMapping(const SceneMapping&)=delete;
  SceneMapping& operator=(const SceneMapping&)=delete;
  ~SceneMapping() {
#if defined(_WIN32)
    if (view_) UnmapViewOfFile(view_);
    if (handle_ && handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_);
#endif
  }
  Open open(Channel& channel, const std::string& name, std::size_t size) {
#if defined(_WIN32)
    (void)channel;
    if(!name.starts_with("Local\\cinecycles-scene-") ||
       name.find_first_not_of("0123456789-",23)!=std::string::npos) return Open::BadName;
    handle_=OpenFileMappingA(FILE_MAP_READ,FALSE,name.c_str());
    if(handle_) view_=MapViewOfFile(handle_,FILE_MAP_READ,0,0,size);
    return view_?Open::Ok:Open::Unavailable;
#else
    namespace dw=::cinecycles::platform::darwin;
    if(!channel.Space().AcceptsName(name.c_str()))return Open::BadName;
    return mapping_.OpenRead(channel.Space(),name.c_str(),size)==dw::Status::Ok?Open::Ok:Open::Unavailable;
#endif
  }
  const void* view() const {
#if defined(_WIN32)
    return view_;
#else
    return mapping_.Data();
#endif
  }
};
} // namespace cinecycles::worker::os
