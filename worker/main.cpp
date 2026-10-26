// SPDX-License-Identifier: GPL-3.0-or-later
// Native worker: negotiated persistent IPR, immutable acknowledged RGBA32F mappings.
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <exception>
#include <fstream>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include "shared/protocol_v1.h"
#include "device/device.h"
#include "scene/camera.h"
#include "scene/pass.h"
#include "scene/scene.h"
#include "session/buffers.h"
#include "session/output_driver.h"
#include "session/session.h"
#include "app/cycles_xml.h"
#include "util/path.h"
#include "worker/scene_builder.h"
#include "worker/pass_buffer.h"
#include "worker/delta_scene.h"
#ifdef WITH_OCIO
#include <OpenColorIO/OpenColorIO.h>
#endif

// The host already sends linear Rec.709/sRGB primaries. Keep the worker's
// image interpretation in that space even if an inherited OCIO env config
// names ACEScg as scene_linear. Only this worker process is configured.
static void configure_image_working_space() {
#ifdef WITH_OCIO
  namespace OCIO = OCIO_NAMESPACE;
  auto config = OCIO::Config::Create();
  auto linear = OCIO::ColorSpace::Create();
  linear->setName("Cinecycles Linear Rec.709");
  linear->addAlias("lin_rec709_scene");
  linear->addAlias("Linear");
  linear->addAlias("lin_srgb");
  linear->setIsData(false);
  config->addColorSpace(linear);
  config->setRole(OCIO::ROLE_SCENE_LINEAR, linear->getName());
  auto srgb = OCIO::ColorSpace::Create();
  srgb->setName("sRGB");
  srgb->addAlias("srgb_rec709_scene");
  srgb->addAlias("srgb_rec709_display");
  auto decode = OCIO::ExponentWithLinearTransform::Create();
  // Blender's config.ocio sRGB curve, using the ready OCIO transform.
  const double gamma[4] = { 2.4, 2.4, 2.4, 1.0 }, offset[4] = { 0.055, 0.055, 0.055, 0.0 };
  decode->setGamma(gamma); decode->setOffset(offset);
  srgb->setTransform(decode, OCIO::COLORSPACE_DIR_TO_REFERENCE);
  config->addColorSpace(srgb);
  // No default_byte/default_float roles: Cycles' ready Auto path then uses
  // file metadata/bit depth for builtin sRGB vs linear. No arbitrary profiles
  // are advertised without an explicit conversion into the working space.
  OCIO::SetCurrentConfig(config);
  const char *inherited = std::getenv("OCIO");
  if (inherited && *inherited) std::cerr << "Cinecycles: worker images use Linear Rec.709; inherited OCIO profile is overridden in this worker process. Supported image spaces: sRGB, Linear sRGB, Non-Color.\n";
#endif
}

namespace p = cinecycles::protocol;
namespace d = cinecycles::delta;
using Bytes = std::vector<std::byte>;
using Clock = std::chrono::steady_clock;

// Optional, explicitly enabled diagnostic capture. No files without the env var.
static void trace_bytes(const char* kind, const Bytes& bytes) {
  const char* directory=std::getenv("CINECYCLES_WORKER_TRACE_DIR");
  if (!directory || !*directory) return;
  const std::string path=std::string(directory)+"/"+kind+"-"+std::to_string(GetCurrentProcessId())+".bin";
  std::ofstream output(path,std::ios::binary|std::ios::trunc);
  output.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
}
// Diagnostic worker-side milestones use the same monotonic Windows clock as
// the host CSV. One file per worker process, no scene data or pixels.
static void trace_timing(const char* stage, std::uint64_t revision, unsigned samples=0, const char* detail=nullptr) {
  static std::mutex guard;
  std::lock_guard<std::mutex> lock(guard);
  char temp[MAX_PATH]{};
  const DWORD size=GetTempPathA(MAX_PATH,temp);
  if(!size || size>=MAX_PATH) return;
  const std::string path=std::string(temp)+"Cinecycles-worker-"+
    std::to_string(GetCurrentProcessId())+".csv";
  const bool fresh=GetFileAttributesA(path.c_str())==INVALID_FILE_ATTRIBUTES;
  std::ofstream output(path,std::ios::app);
  if(!output) return;
  if(fresh) output<<"ms,stage,revision,samples,detail\n";
  output<<GetTickCount64()<<','<<stage<<','<<revision<<','<<samples<<",\"";
  if(detail) for(const char* p=detail;*p;++p) {
    if(*p=='\"') output<<'\"';
    output<<(*p=='\r'||*p=='\n'?' ':*p);
  }
  output<<"\"\n";
}
struct Handle {
  HANDLE value = INVALID_HANDLE_VALUE;
  explicit Handle(HANDLE h) : value(h) {}
  ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
};
struct Mapping {
  Handle handle{nullptr};
  void* view = nullptr;
  ~Mapping() { if (view) UnmapViewOfFile(view); }
  void release() {
    if (view) { UnmapViewOfFile(view); view=nullptr; }
    if (handle.value && handle.value != INVALID_HANDLE_VALUE) { CloseHandle(handle.value); handle.value=nullptr; }
  }
  void create(const std::string& name, DWORD size) {
    handle.value = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, size, name.c_str());
    const DWORD error = GetLastError();
    if (!handle.value || error == ERROR_ALREADY_EXISTS) throw std::runtime_error("Mapping creation/collision");
    view = MapViewOfFile(handle.value, FILE_MAP_WRITE, 0, 0, size);
    if (!view) throw std::runtime_error("MapViewOfFile failed");
  }
};
struct Job {
  std::atomic<bool> cancel{false}, done{false};
  std::atomic<bool> final_written{false};
  std::thread thread;
  Bytes pixels;
  cinecycles::worker::PassBuffer pass;
  std::atomic<std::uint64_t> generation{0};
  std::atomic<unsigned> samples{0};
  bool progressive = false;
  bool persistent = false;
  unsigned total_samples = 0;
  std::string error;
  std::uint16_t error_code = 7;
  std::unique_ptr<ccl::Session> session;
  cinecycles::worker::SceneState scene_state;
  std::shared_ptr<const cinecycles::scene::Snapshot> previous;
  std::shared_ptr<const d::Model> delta_previous;
  cinecycles::worker::DeltaScene delta_scene;
  std::atomic<bool> applied{false};
  std::uint64_t applied_epoch=0,applied_scene=0,applied_render=0;
  bool incremental=false;
  ~Job() { cancel = true; if (thread.joinable()) thread.join(); }
};

// Never block the control loop on a partial client message.
bool read_exact(HANDLE pipe, std::byte* output, DWORD size, Job& job) {
  const auto deadline = Clock::now() + std::chrono::seconds(120);
  DWORD received = 0;
  while (received < size) {
    DWORD available = 0;
    if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr)) { job.cancel = true; return false; }
    if (Clock::now() >= deadline) { job.cancel = true; return false; }
    if (!available) { Sleep(5); continue; }
    DWORD n = 0;
    if (!ReadFile(pipe, output + received, (std::min)(available, size - received), &n, nullptr) || !n) return false;
    received += n;
  }
  return true;
}
void send(HANDLE pipe, p::MessageType type, std::uint64_t session,
          std::uint32_t request, const Bytes& payload) {
  p::EncodedHeader header;
  p::ProtocolError error;
  if (!p::EncodeHeader({type, static_cast<std::uint32_t>(payload.size()), session, request}, header, error))
    throw std::runtime_error("Invalid outbound header");
  Bytes data(header.begin(), header.end());
  data.insert(data.end(), payload.begin(), payload.end());
  DWORD n = 0;
  // PIPE_NOWAIT ensures a stalled reader cannot deadlock worker shutdown.
  if (!WriteFile(pipe, data.data(), static_cast<DWORD>(data.size()), &n, nullptr) || n != data.size())
    throw std::runtime_error("Pipe write failed/stalled");
}
void send_error(HANDLE pipe, std::uint64_t session, std::uint32_t request,
                std::uint16_t code, const std::string& text) {
  const auto message = text.substr(0, 1024);
  trace_timing("worker_error", 0, code, message.c_str());
  Bytes bytes(8 + message.size());
  p::WriteU16LE(code, bytes, 0);
  bytes[2] = std::byte{0};
  p::WriteU32LE(static_cast<std::uint32_t>(message.size()), bytes, 4);
  std::memcpy(bytes.data() + 8, message.data(), message.size());
  send(pipe, p::MessageType::Error, session, request, bytes);
}

// Reuse Cycles OutputDriver update_render_tile and the attributed CCSycles PassBuffer.
class FrameOutput final : public ccl::OutputDriver {
  Job& job;
  int width, height;
  Clock::time_point last_update{};
  bool copy(const Tile& tile, bool final) {
    if (!final && (!job.progressive || Clock::now()-last_update < std::chrono::milliseconds(job.persistent ? 50 : 200))) return false;
    if (tile.size.x != width || tile.size.y != height || tile.offset.x || tile.offset.y) {
      job.error = "Expected full-frame output"; return false;
    }
    std::vector<float> pixels(static_cast<size_t>(width)*height*4), top(pixels.size());
    if (!tile.get_pass_pixels("combined",4,pixels.data())) { job.error="Combined pass unavailable"; return false; }
    const size_t stride=static_cast<size_t>(width)*4;
    for(int y=0;y<height;++y)
      std::memcpy(top.data()+static_cast<size_t>(y)*stride,pixels.data()+static_cast<size_t>(height-1-y)*stride,stride*sizeof(float));
    if(job.progressive) {
      if(!job.pass.Update(0,0,width,height,top)) { job.error="Pass buffer update failed"; return false; }
      // Publish generation only after its sample lower bound is visible.
    } else {
      job.pixels.resize(top.size()*sizeof(float));
      std::memcpy(job.pixels.data(),top.data(),job.pixels.size());
    }
    // OutputDriver has now published a rendered pass. Small interactive jobs
    // can finish before Progress's status callback runs; never report zero
    // progress and hold the first-sample guard for its cold-start timeout.
    const unsigned completed=(final && !job.cancel.load())?job.total_samples:1u;
    unsigned observed=job.samples.load(std::memory_order_relaxed);
    while(observed<completed && !job.samples.compare_exchange_weak(observed,completed,std::memory_order_relaxed)){}
    if(job.progressive)job.generation.fetch_add(1,std::memory_order_release);
    last_update=Clock::now();
    return true;
  }
public:
  FrameOutput(Job& j,int w,int h):job(j),width(w),height(h) {}
  void write_render_tile(const Tile& tile) override {
    copy(tile,true);
    job.final_written.store(true,std::memory_order_release);
  }
  bool update_render_tile(const Tile& tile) override { return copy(tile,false); }
};

void render(Job& job, int width, int height, int samples, bool optix, const std::string& scene,
            std::shared_ptr<const cinecycles::scene::Snapshot> snapshot, std::uint64_t revision,
            std::shared_ptr<const d::Model> delta_model, bool navigating) {
  try {
    trace_timing("render_thread_enter",revision);
    const auto type = optix ? ccl::DEVICE_OPTIX : ccl::DEVICE_CPU;
    const auto devices = ccl::Device::available_devices(static_cast<ccl::DeviceTypeMask>(1 << type));
    if (devices.empty()) { job.error_code = 6; throw std::runtime_error("Requested device unavailable; no fallback"); }
    ccl::SessionParams params;
    params.device = devices.front();
    // Preserve UI/viewport CPU headroom for interactive previews. Cycles owns scheduling.
    if (job.progressive && !optix) {
      const unsigned available = std::thread::hardware_concurrency();
      params.threads = static_cast<int>(available > 2 ? available - 2 : 1);
    }
    // Background terminates at the target sample count. Headless=false permits
    // scheduler output updates; no DisplayDriver/OpenGL window is created.
    // Reuse Cycles' viewport scheduler (early updates ~0.1s vs offline 1-2s).
    params.background = !job.persistent; params.headless = !job.progressive;
    params.use_resolution_divider = false;
    params.samples = samples; params.use_auto_tile = false;
    ccl::SceneParams scene_params;
    scene_params.background = !job.persistent;
    if (delta_model) scene_params.bvh_type=ccl::BVH_TYPE_DYNAMIC;
    const bool created = !job.session || job.session->params.modified(params) ||
      (snapshot && job.previous && !cinecycles::worker::SameLayout(*snapshot,*job.previous)) ||
      (delta_model && job.delta_previous && delta_model->epoch != job.delta_previous->epoch) ||
      (delta_model && !job.delta_previous);
    if (created) {
      // Editable ImageTexture nodes now own ImageHandles. Release them while
      // the old scene's ImageManager is still alive, before replacing Session.
      job.delta_scene={};
      job.scene_state = {}; job.previous.reset(); job.delta_previous.reset();
      job.session = std::make_unique<ccl::Session>(params, scene_params);
    }
    auto& session = *job.session;
    if (job.persistent) std::cerr << "Cinecycles session: " << (created ? "created" : "reused") << '\n';
    // The previous render has completed and Session::wait returned before this revision starts.
    // Keep Cycles device/kernels/scene alive. Reuse Blender's reset/start lifecycle.
    session.progress.reset();
    trace_timing("sync_begin",revision);
    cinecycles::worker::SceneSyncStats sync_stats;
    if (delta_model) {
      const ccl::thread_scoped_lock scene_lock(session.scene->mutex);
      const auto mesh_before=job.delta_scene.meshUploads;
      const auto graphs_before=job.delta_scene.materialStructures, sockets_before=job.delta_scene.materialSocketUpdates;
      const auto properties_before=job.delta_scene.objectPropertyUpdates;
      const auto assignments_before=job.delta_scene.assignmentUpdates, metadata_before=job.delta_scene.bindingMetadataUpdates;
      job.delta_scene.Sync(*session.scene,*delta_model,job.delta_previous.get());
      job.delta_previous=delta_model;
      trace_timing(job.delta_scene.meshUploads==mesh_before ? "delta_geometry_retained" : "delta_mesh_changed",revision);
      trace_timing("material_graphs_changed",revision,unsigned(job.delta_scene.materialStructures-graphs_before));
      trace_timing("material_sockets_changed",revision,unsigned(job.delta_scene.materialSocketUpdates-sockets_before));
      trace_timing("object_properties_changed",revision,unsigned(job.delta_scene.objectPropertyUpdates-properties_before));
      trace_timing("assignments_changed",revision,unsigned(job.delta_scene.assignmentUpdates-assignments_before));
      trace_timing("binding_metadata_changed",revision,unsigned(job.delta_scene.bindingMetadataUpdates-metadata_before));
    }
    else if (snapshot) {
      cinecycles::worker::SyncScene(*session.scene, *snapshot, job.previous.get(), job.scene_state, &sync_stats);
      job.previous = snapshot;
    }
    else { if (scene.empty()) { job.error_code=4; throw std::runtime_error("Snapshot required without a test XML fixture"); } ccl::xml_read_file(session.scene.get(), scene.c_str()); }
    trace_timing("sync_done",revision);
    if (snapshot) trace_timing(sync_stats.geometry_changed ? "mesh_uploaded" : "mesh_reused",revision);
    session.scene->camera->set_full_width(width);
    session.scene->camera->set_full_height(height);
    session.scene->camera->compute_auto_viewplane();
    if (created) {
      auto* pass = session.scene->create_node<ccl::Pass>();
      pass->set_name(ccl::ustring("combined")); pass->set_type(ccl::PASS_COMBINED);
    }
    session.set_output_driver(ccl::make_unique<FrameOutput>(job, width, height));
    ccl::BufferParams buffer;
    buffer.width = buffer.full_width = width;
    buffer.height = buffer.full_height = height;
    trace_timing("reset_begin",revision);
    session.set_navigating(navigating);
    session.reset(params, buffer);
    session.set_pause(false);
    if (delta_model) {
      job.applied_epoch=delta_model->epoch; job.applied_scene=delta_model->revision;job.applied_render=revision;
      job.applied.store(true,std::memory_order_release);
      trace_timing("scene_applied",revision);
    }
    trace_timing("reset",revision);
    session.progress.set_update_callback([&] {
      const unsigned completed=static_cast<unsigned>((std::max)(0,session.progress.get_current_sample()));
      unsigned observed=job.samples.load(std::memory_order_relaxed);
      while(observed<completed && !job.samples.compare_exchange_weak(observed,completed,std::memory_order_relaxed)){}
    });
    session.progress.set_cancel_callback([&] {
      if (job.cancel.load()) session.progress.set_cancel("Client cancelled");
    });
    if (!job.cancel) {
      session.start();
      trace_timing("start",revision);
      if (job.persistent) {
        // Interactive Cycles waits after its final tile. Wake and park it without
        // cancelling the device/compiler or destroying its cached state.
        while (!job.cancel && !job.final_written.load(std::memory_order_acquire) &&
               !session.progress.get_error()) Sleep(5);
        session.progress.set_cancel("Revision complete or superseded");
        session.set_pause(true); // Notify the native Cycles wait-for-work condition.
        session.wait();
        session.set_pause(false);
      } else session.wait();
    }
    if (session.progress.get_error()) throw std::runtime_error(session.progress.get_error_message());
    if (job.cancel) { job.error_code = 9; job.error = "Cancelled"; if(!job.progressive) job.pixels.clear(); }
    else if ((job.progressive ? job.generation.load()==0 : job.pixels.empty()) && job.error.empty()) job.error = "Render produced no frame";
  } catch (const std::exception& e) { job.error = e.what(); }
  job.done.store(true, std::memory_order_release);
}

int main(int argc, char** argv) {
  try {
    if ((argc != 5 && argc != 7) || std::string(argv[1]) != "--pipe" || std::string(argv[3]) != "--resources" ||
        (argc == 7 && std::string(argv[5]) != "--scene")) throw std::runtime_error("Usage: --pipe NAME --resources DIR --scene XML");
    ccl::path_init(argv[4]);
    configure_image_working_space();
    if (argc == 7 && !ccl::path_is_file(argv[6])) throw std::runtime_error("Test scene file does not exist");
    const std::string pipe_name = argv[2];
    if (pipe_name.rfind("\\\\.\\pipe\\cinecycles-", 0) != 0) throw std::runtime_error("Invalid pipe namespace");
    Handle pipe(CreateNamedPipeA(pipe_name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
      PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_NOWAIT | PIPE_REJECT_REMOTE_CLIENTS,
      1, 65536, 65536, 0, nullptr));
    if (pipe.value == INVALID_HANDLE_VALUE) throw std::runtime_error("CreateNamedPipe failed");
    const auto connect_deadline = Clock::now() + std::chrono::seconds(30);
    while (!ConnectNamedPipe(pipe.value, nullptr)) {
      const DWORD e = GetLastError();
      if (e == ERROR_PIPE_CONNECTED) break;
      if (e == ERROR_NO_DATA) return 0; // Client connected and closed before acceptance.
      if (e != ERROR_PIPE_LISTENING || Clock::now() > connect_deadline) throw std::runtime_error("Client connection timeout/error");
      Sleep(5);
    }
    Job job;
    Mapping mapping;
    bool hello = false, started = false, notified = false, persistent = false, incremental = false, applied_notified = false;
    bool in_flight = false, multi_light = false, render_tags = false, shading = false, principled = false, mapped_scene = false, area_light = false, uv_attributes = false, material_graph = false, object_properties = false, material_bindings = false, material_images = false;
    std::uint64_t frame_sequence = 0, sent_generation = 0;
    std::uint64_t session_id = 0, revision = 0;
    std::uint32_t start_request = 0, width = 0, height = 0;
    auto publish = [&](bool final) {
      if (job.progressive) {
        auto snapshot=job.pass.Snapshot();
        job.pixels.resize(snapshot.pixels.size()*sizeof(float));
        std::memcpy(job.pixels.data(),snapshot.pixels.data(),job.pixels.size());
      }
      ++frame_sequence;
      const std::string name="Local\\cinecycles-frame-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(frame_sequence);
      trace_bytes("frame",job.pixels);
      mapping.create(name,static_cast<DWORD>(job.pixels.size()));
      std::memcpy(mapping.view,job.pixels.data(),job.pixels.size());
      Bytes frame(48+name.size()+(job.progressive?12:0)+(job.incremental?16:0));
      p::WriteU64LE(revision,frame,0); p::WriteU64LE(frame_sequence,frame,8);
      p::WriteU32LE(width,frame,16); p::WriteU32LE(height,frame,20);
      p::WriteU32LE(width*16,frame,24); p::WriteU32LE(1,frame,28);
      p::WriteU64LE(job.pixels.size(),frame,32); p::WriteU32LE(1,frame,40);
      p::WriteU32LE(static_cast<std::uint32_t>(name.size()),frame,44);
      std::memcpy(frame.data()+48,name.data(),name.size());
      if(job.progressive) {
        p::WriteU32LE(final?1:0,frame,48+name.size());
        p::WriteU32LE((std::min)(job.samples.load(),job.total_samples),frame,52+name.size());
        p::WriteU32LE(job.total_samples,frame,56+name.size());
      }
      if(job.incremental) {
        p::WriteU64LE(job.applied_epoch,frame,60+name.size());
        p::WriteU64LE(job.applied_scene,frame,68+name.size());
      }
      send(pipe.value,p::MessageType::FrameReady,session_id,start_request,frame);
      trace_timing(final?"frame_final":"frame_progress",revision,job.samples.load());
      in_flight=true;
    };

    auto last_activity = Clock::now();
    for (;;) {
      if(started && job.incremental && !applied_notified && job.applied.load(std::memory_order_acquire)) {
        Bytes ack(24);p::WriteU64LE(job.applied_epoch,ack,0);p::WriteU64LE(job.applied_scene,ack,8);p::WriteU64LE(job.applied_render,ack,16);
        send(pipe.value,p::MessageType::SceneApplied,session_id,start_request,ack);applied_notified=true;
      }
      if (started && !notified) {
        const bool done=job.done.load(std::memory_order_acquire);
        if(done && job.thread.joinable()) job.thread.join();
        if(done && !job.error.empty()) {
          send_error(pipe.value,session_id,start_request,job.error_code,job.error); notified=true;
        } else if(!in_flight && (done || (job.progressive && job.generation.load(std::memory_order_acquire)!=sent_generation))) {
          sent_generation=job.generation.load(std::memory_order_acquire);
          publish(done);
          if(done) notified=true;
        }
      }
      DWORD available = 0;
      if (!PeekNamedPipe(pipe.value, nullptr, 0, nullptr, &available, nullptr)) break;
      if (!available) {
        if (!persistent && Clock::now() - last_activity > std::chrono::seconds(120)) break;
        Sleep(5); continue;
      }
      last_activity = Clock::now();
      p::EncodedHeader header;
      if (!read_exact(pipe.value, header.data(), static_cast<DWORD>(header.size()), job)) break;
      const auto decoded = p::DecodeHeader(header);
      if (!decoded) { send_error(pipe.value, 0, 0, 3, "Invalid header/version"); break; }
      const auto& h = decoded.header;
      Bytes payload(h.payload_size);
      if (!read_exact(pipe.value, payload.data(), h.payload_size, job)) break;
      if (!hello) {
        if (h.type != p::MessageType::Hello || !h.session_id) { send_error(pipe.value,h.session_id,h.request_id,3,"HELLO required"); break; }
        const auto handshake = p::DecodeHandshake(payload);
        if (!handshake || handshake.payload.min_version > 1 || handshake.payload.max_version < 1) {
          send_error(pipe.value,h.session_id,h.request_id,2,"No common protocol"); break;
        }
        session_id = h.session_id;
        job.progressive=(handshake.payload.features&p::kFeatureProgressive)!=0;
        persistent=job.progressive && (handshake.payload.features&p::kFeaturePersistent)!=0;
        job.persistent=persistent;
        incremental=persistent && (handshake.payload.features&d::kFeature)!=0;
        uv_attributes=incremental && (handshake.payload.features&d::kFeatureUv)!=0;
        material_graph=incremental && (handshake.payload.features&d::material::kFeature)!=0;
        object_properties=incremental && (handshake.payload.features&d::kFeatureObjectProperties)!=0;
        material_bindings=incremental && (handshake.payload.features&d::binding::kFeature)!=0;
        material_images=material_graph && (handshake.payload.features&d::material::kImageFeature)!=0;
        multi_light=(handshake.payload.features&cinecycles::scene::kFeatureMultiLight)!=0;
        render_tags=(handshake.payload.features&cinecycles::scene::kFeatureRenderTags)!=0;
        shading=(handshake.payload.features&cinecycles::scene::kFeatureShading)!=0;
        principled=(handshake.payload.features&cinecycles::scene::kFeaturePrincipled)!=0;
        mapped_scene=(handshake.payload.features&cinecycles::scene_limits::kFeatureMappedScene)!=0;
        area_light=(handshake.payload.features&cinecycles::scene::kFeatureAreaLight)!=0;
        p::EncodedHandshake ack; p::ProtocolError e;
        if (!p::EncodeHandshake({1,1,p::kFeatureCpu | p::kFeatureOptix | cinecycles::scene::kFeatureSnapshot | (job.progressive?p::kFeatureProgressive:0) | (multi_light?cinecycles::scene::kFeatureMultiLight:0) | (render_tags?cinecycles::scene::kFeatureRenderTags:0) | (shading?cinecycles::scene::kFeatureShading:0) | (principled?cinecycles::scene::kFeaturePrincipled:0) | (mapped_scene?cinecycles::scene_limits::kFeatureMappedScene:0) | (area_light?cinecycles::scene::kFeatureAreaLight:0)}, ack, e)) throw std::runtime_error("Handshake encoding");
        if (persistent) p::WriteU32LE(p::ReadU32LE(ack,4) | p::kFeaturePersistent | (incremental?d::kFeature:0) | (uv_attributes?d::kFeatureUv:0) | (material_graph?d::material::kFeature:0) | (object_properties?d::kFeatureObjectProperties:0) | (material_bindings?d::binding::kFeature:0) | (material_images?d::material::kImageFeature:0),ack,4);
        send(pipe.value,p::MessageType::HelloAck,session_id,h.request_id,Bytes(ack.begin(),ack.end()));
        hello = true; continue;
      }
      if (h.session_id != session_id) { send_error(pipe.value,h.session_id,h.request_id,3,"Session mismatch"); continue; }
      if(h.type==p::MessageType::FrameAck) {
        if(!job.progressive || !in_flight || (notified && !persistent) || payload.size()!=16 ||
           p::ReadU64LE(payload,0)!=revision || p::ReadU64LE(payload,8)!=frame_sequence) {
          send_error(pipe.value,session_id,h.request_id,3,"Invalid frame acknowledgement"); continue;
        }
        mapping.release(); in_flight=false; last_activity=Clock::now(); continue;
      }
      if ((h.type == p::MessageType::Stop || h.type == p::MessageType::Cancel) && payload.size() == 8) {
        if (started && p::ReadU64LE(payload,0) != revision) {
          send_error(pipe.value,session_id,h.request_id,3,"Revision mismatch"); continue;
        }
        if (h.type == p::MessageType::Stop) break;
        if (persistent && notified) continue; // Completion can race a replacement request.
        if (!started || notified) { send_error(pipe.value,session_id,h.request_id,3,"No active render"); continue; }
        job.cancel = true; continue;
      }
      const bool validation_request=h.type==p::MessageType::ValidateScene;
      const bool delta_request=h.type==p::MessageType::LoadScene || h.type==p::MessageType::SceneDelta || validation_request;
      if ((!delta_request && h.type != p::MessageType::StartRender) || (delta_request && !incremental) ||
          (started && (!persistent || !notified || in_flight)) || payload.size() < 24) {
        send_error(pipe.value,session_id,h.request_id,5,"One START_RENDER per connection; unsupported command/payload"); continue;
      }
      trace_timing("start_received",p::ReadU64LE(payload,0));
      trace_bytes("start",payload);
      if (persistent && started && p::ReadU64LE(payload,0) <= revision) {
        send_error(pipe.value,session_id,h.request_id,3,"Revision must increase"); continue;
      }
      const auto requested_revision=p::ReadU64LE(payload,0);
      const auto requested_width=p::ReadU32LE(payload,8),requested_height=p::ReadU32LE(payload,12);
      const auto samples = p::ReadU32LE(payload,16), device = p::ReadU32LE(payload,20);
      if (!requested_revision || !requested_width || !requested_height || static_cast<std::uint64_t>(requested_width)*requested_height > 16777216 ||
          !samples || samples > 1048576 || device > 1 || (!persistent && job.cancel)) {
        send_error(pipe.value,session_id,h.request_id,4,"Invalid dimensions/samples/device/revision/state"); continue;
      }
      std::shared_ptr<cinecycles::scene::Snapshot> snapshot;
      std::shared_ptr<const d::Model> delta_model;bool navigating=false;
      if (payload.size()>24) {
        std::span<const std::byte> scene_data=std::span<const std::byte>(payload).subspan(24);
        Mapping scene_mapping;
        if(scene_data.size()>=4 && p::ReadU32LE(scene_data,0)==cinecycles::scene_limits::kMappedSchema) {
          if(!mapped_scene) {
            send_error(pipe.value,session_id,h.request_id,5,"Mapped scene not negotiated"); continue;
          }
          if(scene_data.size()<12) {
            send_error(pipe.value,session_id,h.request_id,4,"Truncated scene descriptor"); continue;
          }
          const auto size=p::ReadU32LE(scene_data,4), name_size=p::ReadU32LE(scene_data,8);
          if(size<156 || size>cinecycles::scene_limits::kMaxSnapshotBytes || name_size<24 ||
             name_size>127 || scene_data.size()!=12ull+name_size) {
            send_error(pipe.value,session_id,h.request_id,4,"Invalid scene mapping bounds"); continue;
          }
          const std::string name(reinterpret_cast<const char*>(scene_data.data()+12),name_size);
          if(!name.starts_with("Local\\cinecycles-scene-") ||
             name.find_first_not_of("0123456789-",23)!=std::string::npos) {
            send_error(pipe.value,session_id,h.request_id,4,"Invalid scene mapping name"); continue;
          }
          scene_mapping.handle.value=OpenFileMappingA(FILE_MAP_READ,FALSE,name.c_str());
          if(scene_mapping.handle.value)
            scene_mapping.view=MapViewOfFile(scene_mapping.handle.value,FILE_MAP_READ,0,0,size);
          if(!scene_mapping.view) {
            send_error(pipe.value,session_id,h.request_id,4,"Scene mapping unavailable or too short"); continue;
          }
          scene_data={static_cast<const std::byte*>(scene_mapping.view),size};
        }
        if(!delta_request && scene_data.size()>=156 && !mapped_scene &&
           (p::ReadU32LE(scene_data,148)>1000000 || p::ReadU32LE(scene_data,152)>1000000)) {
          send_error(pipe.value,session_id,h.request_id,5,"Expanded scene limits not negotiated"); continue;
        }
        if(!delta_request && scene_data.size()>=4 && p::ReadU32LE(scene_data,0)==2 && !multi_light) {
          send_error(pipe.value,session_id,h.request_id,5,"Multi-light snapshot not negotiated"); continue;
        }
        if(!delta_request && scene_data.size()>=4 && p::ReadU32LE(scene_data,0)==3 && !render_tags) {
          send_error(pipe.value,session_id,h.request_id,5,"Render-tag snapshot not negotiated"); continue;
        }
        if(!delta_request && scene_data.size()>=4 && p::ReadU32LE(scene_data,0)==4 && !shading) {
          send_error(pipe.value,session_id,h.request_id,5,"Shading snapshot not negotiated"); continue;
        }
        if(!delta_request && scene_data.size()>=4 && p::ReadU32LE(scene_data,0)>=5 && !principled) {
          send_error(pipe.value,session_id,h.request_id,5,"Principled snapshot not negotiated"); continue;
        }
        if(!delta_request && scene_data.size()>=4 && p::ReadU32LE(scene_data,0)==6 && !area_light) {
          send_error(pipe.value,session_id,h.request_id,5,"Area light snapshot not negotiated"); continue;
        }
        if(delta_request) {
          Bytes combined(payload.begin(),payload.begin()+24);combined.insert(combined.end(),scene_data.begin(),scene_data.end());
          d::Transaction transaction;std::string error;
          if(!d::Decode(reinterpret_cast<const unsigned char*>(combined.data()),unsigned(combined.size()),transaction,error,uv_attributes,material_graph,object_properties,material_bindings,material_images) ||
             (((h.type==p::MessageType::LoadScene || validation_request)!=bool(transaction.flags&d::kFull)) || (validation_request!=bool(transaction.flags&d::kValidateFlag)))) {
            send_error(pipe.value,session_id,h.request_id,4,error.empty()?"Full/delta command mismatch":error);continue;
          }
          d::Model candidate;const d::Model empty;
          const d::Model& base=(!validation_request && job.delta_previous)?*job.delta_previous:empty;
          if(!base.Apply(transaction,candidate,error)) {
            send_error(pipe.value,session_id,h.request_id,4,error);continue;
          }
          if(validation_request)
          {
            if(!job.session || !job.delta_previous || transaction.epoch!=job.delta_previous->epoch || transaction.scene!=job.delta_previous->revision) {
              send_error(pipe.value,session_id,h.request_id,4,"Validation epoch/revision mismatch");continue;
            }
            bool match=false;
            {const ccl::thread_scoped_lock scene_lock(job.session->scene->mutex);match=job.delta_scene.ValidateNative(*job.session->scene,candidate,error);}
            const std::string report=match?"Native Cycles state matches independent full export":error.substr(0,1024);
            Bytes result(32+report.size());p::WriteU64LE(candidate.epoch,result,0);p::WriteU64LE(candidate.revision,result,8);p::WriteU64LE(requested_revision,result,16);
            p::WriteU32LE(match?1:0,result,24);p::WriteU32LE(unsigned(report.size()),result,28);std::memcpy(result.data()+32,report.data(),report.size());
            send(pipe.value,p::MessageType::SceneValidated,session_id,h.request_id,result);
            candidate=*job.delta_previous;candidate.render=requested_revision; // Resume actual scene, never apply reference.
            trace_timing(match?"native_validation_pass":"native_validation_fail",requested_revision);
          }
          delta_model=std::make_shared<const d::Model>(std::move(candidate));navigating=(transaction.flags&d::kInteractive)!=0;
          trace_timing("delta_validated",requested_revision,unsigned(transaction.operations.size()));
        } else {
        snapshot=std::make_shared<cinecycles::scene::Snapshot>();
        trace_timing("decode_begin",requested_revision);
        if (!cinecycles::scene::Decode(scene_data,*snapshot)) {
          send_error(pipe.value,session_id,h.request_id,4,"Invalid scene snapshot"); continue;
        }
        trace_timing("decode_done",requested_revision);
        }
      }
      revision=requested_revision;width=requested_width;height=requested_height;
      job.cancel=false; job.done=false; job.final_written=false; job.generation=0; job.samples=0;
      job.error.clear(); job.error_code=7; job.pixels.clear();
      notified=false; sent_generation=0;applied_notified=false;job.applied=false;job.incremental=delta_request;
      job.total_samples=samples;
      if(job.progressive && !job.pass.Reset(width,height,4)) {
        send_error(pipe.value,session_id,h.request_id,8,"Pass allocation failed"); continue;
      }
      started = true; start_request = h.request_id;
      job.thread = std::thread(render, std::ref(job), static_cast<int>(width), static_cast<int>(height),
        static_cast<int>(samples), device == 1, argc == 7 ? std::string(argv[6]) : std::string(), snapshot, revision, delta_model, navigating);
    }
    job.cancel = true;
    // Job destructor joins the render thread before the pipe is destroyed.
    return 0;
  } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
