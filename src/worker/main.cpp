// SPDX-License-Identifier: GPL-3.0-or-later
// Native worker: negotiated persistent IPR, immutable acknowledged RGBA32F mappings.
#include "worker/worker_platform.h"
#include <algorithm>
#include <array>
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
#include <deque>
#include "shared/worker_diagnostics.h"
#include "shared/preview_control.h"
#include "shared/protocol_v1.h"
#include "shared/build_identity.h"
#include "shared/gpu_backend.h"
#include "device/device.h"
#ifdef WITH_CUDA
#include "device/cuda/device_impl.h"
#endif
#include "worker/fault_diagnostics.h"
#include "worker/device_diagnostics.h"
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
#include "worker/render_settings.h"
#include "worker/extra_passes.h"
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
  linear->setName("Cyclex Linear Rec.709");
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
  // ACEScg (AP1, D60) -> linear Rec.709 (D65), Bradford; standard ACES matrix.
  auto acescg = OCIO::ColorSpace::Create();
  acescg->setName("ACEScg");
  acescg->addAlias("acescg");
  acescg->addAlias("lin_ap1");
  acescg->addAlias("lin_ap1_scene");
  acescg->addAlias("ACES - ACEScg");
  auto ap1 = OCIO::MatrixTransform::Create();
  const double m[16] = { 1.70505, -0.62179, -0.08326, 0, -0.13026, 1.14080, -0.01055, 0, -0.02400, -0.12897, 1.15297, 0, 0, 0, 0, 1 };
  ap1->setMatrix(m);
  acescg->setTransform(ap1, OCIO::COLORSPACE_DIR_TO_REFERENCE);
  config->addColorSpace(acescg);
  // Auto without a file colorspace hint: 8-bit -> sRGB, float -> linear. Cycles
  // (since d161ffe7) maps the "sRGB" space to scene_linear_srgb (stored as sRGB,
  // decoded by the kernel); its own no-role fallback, u_colorspace_srgb, would
  // encode already sRGB-encoded bytes a second time. No arbitrary profiles
  // are advertised without an explicit conversion into the working space.
  config->setRole("default_byte", srgb->getName());
  config->setRole("default_float", linear->getName());
  OCIO::SetCurrentConfig(config);
  const char *inherited = std::getenv("OCIO");
  if (inherited && *inherited) std::cerr << "Cyclex: worker images use Linear Rec.709; inherited OCIO profile is overridden in this worker process. Supported image spaces: sRGB, Linear sRGB, ACEScg, Non-Color.\n";
#endif
}

namespace p = cinecycles::protocol;
static_assert(unsigned(p::MessageType::PreviewControl)==cinecycles::preview_control::kRequest &&
  unsigned(p::MessageType::PreviewControlApplied)==cinecycles::preview_control::kApplied, "Preview control IDs differ");
namespace d = cinecycles::delta;
using Bytes = std::vector<std::byte>;
using Clock = std::chrono::steady_clock;

// Optional, explicitly enabled diagnostic capture. No files without the env var.
static void trace_bytes(const char* kind, const Bytes& bytes) {
  const char* directory=std::getenv("CINECYCLES_WORKER_TRACE_DIR");
  if (!directory || !*directory) return;
  const std::string path=std::string(directory)+"/"+kind+"-"+std::to_string(cinecycles::worker::os::ProcessId())+".bin";
  std::ofstream output(path,std::ios::binary|std::ios::trunc);
  output.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
}
// Diagnostic worker-side milestones use the same monotonic Windows clock as
// the host CSV. One file per worker process, no scene data or pixels.
static void trace_timing(const char* stage, std::uint64_t revision, unsigned samples=0, const char* detail=nullptr) noexcept {
  try {
  cinecycles::worker::FaultLog().Record(stage,revision,samples,detail);
  static std::mutex guard;
  std::lock_guard<std::mutex> lock(guard);
  const auto temp=cinecycles::worker::os::TempDirectory();
  if(temp.empty()) return;
  const auto path=temp/("Cinecycles-worker-"+std::to_string(cinecycles::worker::os::ProcessId())+".csv");
  std::error_code exists_error;
  const bool fresh=!std::filesystem::exists(path,exists_error);
  std::ofstream output(path,std::ios::app);
  if(!output) return;
  if(fresh) output<<"ms,stage,revision,samples,detail\n";
  output<<cinecycles::worker::os::NowMs()<<','<<stage<<','<<revision<<','<<samples<<",\"";
  if(detail) for(const char* p=detail;*p;++p) {
    if(*p=='\"') output<<'\"';
    output<<(*p=='\r'||*p=='\n'?' ':*p);
  }
  output<<"\"\n";
  }catch(...){}
}
struct Job {
  // Declared before Session: loader callbacks cannot outlive their queue.
  std::mutex diagnostic_mutex;
  std::deque<Bytes> diagnostics;
  unsigned diagnostics_lost=0;
  bool report_diagnostics=false;
  std::atomic<std::uint64_t> diagnostic_epoch{0},diagnostic_scene{0},diagnostic_render{0};
  void observe(unsigned kind,unsigned state,d::U64 object,d::U64 material,d::U64 binding,
      unsigned parameter,unsigned flags,unsigned uv,const std::string& text) {
    namespace q=cinecycles::diagnostic;
    if(!report_diagnostics)return;
    unsigned n=unsigned((std::min)(text.size(),size_t(q::kMaxBytes-q::kHeader-1)));
    while(n && !p::IsValidUtf8(std::span<const std::byte>(reinterpret_cast<const std::byte*>(text.data()),n)))--n;
    Bytes bytes(q::kHeader+n+1,std::byte{0});
    p::WriteU32LE(q::kVersion,bytes,0);p::WriteU32LE(kind,bytes,4);p::WriteU32LE(state,bytes,8);p::WriteU32LE(flags,bytes,12);
    p::WriteU64LE(diagnostic_epoch.load(),bytes,16);p::WriteU64LE(diagnostic_scene.load(),bytes,24);p::WriteU64LE(diagnostic_render.load(),bytes,32);
    p::WriteU64LE(object,bytes,40);p::WriteU64LE(material,bytes,48);p::WriteU64LE(binding,bytes,56);
    p::WriteU32LE(parameter,bytes,64);p::WriteU32LE(uv,bytes,68);p::WriteU32LE(n+1,bytes,72);
    if(n)std::memcpy(bytes.data()+q::kHeader,text.data(),n);
    std::lock_guard<std::mutex> lock(diagnostic_mutex);
    if(diagnostics.size()<1024)diagnostics.push_back(std::move(bytes));else ++diagnostics_lost;
  }
  std::atomic<bool> cancel{false}, done{false};
  // One atomic snapshot couples sequence and desired flag; only render() calls
  // Session::set_pause while a revision is active. Control thread owns the pipe.
  std::atomic<std::uint64_t> pause_requested{0}, pause_applied{0};
  std::atomic<bool> final_written{false};
  // wake: control loop (frame, scene applied, done). render_wake: render() (final tile, cancel, pause).
  cinecycles::platform::Waiter wake,render_wake;
  std::thread thread;
  Bytes pixels;
  cinecycles::worker::PassBuffer pass,net_albedo,net_normal;
  // AOV planes (frame format 3): one buffer per bit of aov_mask, in aov catalog order.
  std::vector<std::unique_ptr<cinecycles::worker::PassBuffer>> aov_buffers;
  std::vector<unsigned> aov_index;
  std::uint64_t aov_mask=0,aov_created=0;
  // Light Group / Puzzle Matte planes (after the catalog planes, aov_buffers[aov_index.size()+p]).
  cinecycles::extra::Spec extra,extra_created;
  cinecycles::worker::extra_passes::MatteLookup matte_lookup;
  bool motion_blur=false; // Final with motion blur: Cycles writes no motion vector pass (zeros are sent)
  bool collect_aux=false,want_depth=false,collect_depth=false; // want_depth: negotiated kDepthFeature (Final AOV planes)
  std::atomic<std::uint64_t> generation{0};
  std::atomic<unsigned> samples{0};
  bool progressive = false;
  bool persistent = false;
  // Persistent IPR route: early frames every 50 ms. Persistent final routes (warm final
  // worker, shader balls) keep the 200 ms cadence of a one-shot final render.
  bool interactive = false;
  unsigned total_samples = 0;
  std::string error;
  std::uint16_t error_code = 7;
  std::mutex error_mutex,stage_mutex;
  std::string previous_stage;std::uint64_t stage_tick=0;
  bool device_failed=false; // Latched for this connection; explicit Reload creates a new worker.
  std::string delta_keys;
  std::atomic<bool> cancel_observed{false};
  // This Session has passed its kernel loading. Cycles writes constant memory in
  // update_camera_resolution even after a cancelled first Scene::update, before any CUDA
  // module exists ("Invalid handle in cuModuleGetGlobal ... kernel_params", TODO DG2): a
  // cancel is passed on only after "Updating Background" (set after kernels load) or a sample.
  std::atomic<bool> kernels_loaded{false};
  std::atomic<bool> cancel_deferred{false};
  void fail(const std::string& text,std::uint16_t code=7) {
    std::lock_guard<std::mutex> lock(error_mutex);
    if(error.empty()){error=text;error_code=code;}
  }
  std::unique_ptr<ccl::Session> session;
  cinecycles::worker::SceneState scene_state;
  std::shared_ptr<const cinecycles::scene::Snapshot> previous;
  std::shared_ptr<const d::Model> delta_previous;
  cinecycles::worker::DeltaScene delta_scene;
  std::array<unsigned char,cinecycles::render::kBytes> last_settings{};bool have_settings=false;
  ccl::SceneParams previous_scene_params;
  unsigned window_x=0,window_y=0;
  std::atomic<std::uint64_t> cancel_tick{0};
  bool partial_dumped=false;
  std::atomic<bool> applied{false};
  std::uint64_t applied_epoch=0,applied_scene=0,applied_render=0;
  bool incremental=false;
  ~Job() { cancel = true; if (thread.joinable()) thread.join(); }
};

// Never block the control loop on a partial client message.
bool read_exact(cinecycles::worker::os::Channel& pipe, std::byte* output, std::size_t size, Job& job) {
  using cinecycles::worker::os::ReadStatus;
  const ReadStatus status = pipe.ReadExact(output, size, Clock::now() + std::chrono::seconds(120));
  if (status == ReadStatus::Broken || status == ReadStatus::Timeout) job.cancel = true;
  return status == ReadStatus::Ok;
}
void send(cinecycles::worker::os::Channel& pipe, p::MessageType type, std::uint64_t session,
          std::uint32_t request, const Bytes& payload) {
  p::EncodedHeader header;
  p::ProtocolError error;
  if (!p::EncodeHeader({type, static_cast<std::uint32_t>(payload.size()), session, request}, header, error))
    throw std::runtime_error("Invalid outbound header");
  Bytes data(header.begin(), header.end());
  data.insert(data.end(), payload.begin(), payload.end());
  // PIPE_NOWAIT / bounded socket write: a stalled reader cannot deadlock worker shutdown.
  pipe.WriteAll(data.data(), data.size());
}
void send_error(cinecycles::worker::os::Channel& pipe, std::uint64_t session, std::uint32_t request,
                std::uint16_t code, const std::string& text, std::uint64_t revision=0) {
  auto message = text.substr(0, 1024);
  while(!message.empty() && !p::IsValidUtf8(std::span<const std::byte>(reinterpret_cast<const std::byte*>(message.data()),message.size())))message.pop_back();
  trace_timing("worker_error", revision, code, message.c_str());
  Bytes bytes(8 + message.size());
  p::WriteU16LE(code, bytes, 0);
  bytes[2] = std::byte{0};
  p::WriteU32LE(static_cast<std::uint32_t>(message.size()), bytes, 4);
  std::memcpy(bytes.data() + 8, message.data(), message.size());
  send(pipe, p::MessageType::Error, session, request, bytes);
}

// aov catalog index -> Cycles pass type (connected passes only; PASS_NONE = not available).
inline ccl::PassType AovPassType(unsigned index) {
  switch(index){
    case 0:return ccl::PASS_DEPTH;case 1:return ccl::PASS_POSITION;case 2:return ccl::PASS_NORMAL;case 3:return ccl::PASS_ROUGHNESS;case 4:return ccl::PASS_UV;
    case 5:return ccl::PASS_DIFFUSE_COLOR;case 6:return ccl::PASS_DIFFUSE_DIRECT;case 7:return ccl::PASS_DIFFUSE_INDIRECT;
    case 8:return ccl::PASS_GLOSSY_COLOR;case 9:return ccl::PASS_GLOSSY_DIRECT;case 10:return ccl::PASS_GLOSSY_INDIRECT;
    case 11:return ccl::PASS_TRANSMISSION_COLOR;case 12:return ccl::PASS_TRANSMISSION_DIRECT;case 13:return ccl::PASS_TRANSMISSION_INDIRECT;
    case 14:return ccl::PASS_EMISSION;case 15:return ccl::PASS_BACKGROUND;case 16:return ccl::PASS_AO;case 20:return ccl::PASS_MOTION;
    case 25:return ccl::PASS_VOLUME_DIRECT;case 26:return ccl::PASS_VOLUME_INDIRECT;
    case 27:return ccl::PASS_DENOISING_ALBEDO;case 28:return ccl::PASS_DENOISING_NORMAL;
    default:return ccl::PASS_NONE;
  }
}
// Reuse Cycles OutputDriver update_render_tile and the attributed CCSycles PassBuffer.
class FrameOutput final : public ccl::OutputDriver {
  Job& job;
  int width, height;
  Clock::time_point last_update{};
  bool copy(const Tile& tile, bool final) {
    // The client already has a frame of this revision and asked for the next one.
    if (job.persistent && job.cancel.load() && job.generation.load()) return false;
    if (!final && (!job.progressive || Clock::now()-last_update < std::chrono::milliseconds(job.interactive ? 50 : 200))) return false;
    // Relative to the rendered buffer: Cycles keeps full_x/full_y out of the output tile offset.
    const int x=tile.offset.x,bottom=tile.offset.y;
    const int w=tile.size.x,h=tile.size.y,y=height-bottom-h;
    if(w<=0||h<=0||x<0||y<0||w>width-x||h>height-y){
      job.fail("Invalid output tile bounds: tile "+std::to_string(x)+","+std::to_string(bottom)+" "+std::to_string(w)+"x"+std::to_string(h)+
        " frame "+std::to_string(width)+"x"+std::to_string(height)+" window "+std::to_string(job.window_x)+","+std::to_string(job.window_y));
      return false;
    }
    std::vector<float> pixels(size_t(w)*h*4),top(pixels.size());
    if(!tile.get_pass_pixels("combined",4,pixels.data())){job.fail("Combined pass unavailable");return false;}
    const size_t stride=size_t(w)*4;
    for(int row=0;row<h;++row)std::memcpy(top.data()+size_t(row)*stride,pixels.data()+size_t(h-1-row)*stride,stride*sizeof(float));
    if(job.collect_aux){
      for(unsigned channel=0;channel<2;++channel){std::vector<float> aux(size_t(w)*h*3),flipped(aux.size());
        if(!tile.get_pass_pixels(channel?"net_normal":"net_albedo",3,aux.data())){if(final){job.fail("Internal denoise auxiliary pass unavailable");return false;}continue;}
        for(int row=0;row<h;++row)std::memcpy(flipped.data()+size_t(row)*w*3,aux.data()+size_t(h-1-row)*w*3,size_t(w)*3*sizeof(float));
        if(!(channel?job.net_normal:job.net_albedo).Update(x,y,w,h,flipped)){job.fail("Internal denoise pass tile bounds");return false;}
      }
    }
    if(job.collect_depth){
      for(size_t k=0;k<job.aov_index.size();++k){
        const unsigned index=job.aov_index[k],channels=cinecycles::aov::catalog[index].channels;
        std::vector<float> plane(size_t(w)*h*channels),flipped(plane.size());
        const std::string name=std::string("cx_")+cinecycles::aov::catalog[index].name;
        if(!tile.get_pass_pixels(name,int(channels),plane.data())){if(index==20&&job.motion_blur)std::fill(plane.begin(),plane.end(),0.0f);else{if(final){job.fail((std::string("AOV pass unavailable: ")+name).c_str());return false;}continue;}}
        const size_t stride=size_t(w)*channels;
        for(int row=0;row<h;++row)std::memcpy(flipped.data()+size_t(row)*stride,plane.data()+size_t(h-1-row)*stride,stride*sizeof(float));
        if(!job.aov_buffers[k]->Update(x,y,w,h,flipped)){job.fail("AOV pass tile bounds");return false;}
      }
      namespace xp=cinecycles::worker::extra_passes;
      const size_t base=job.aov_index.size(),count=size_t(w)*h,stride=size_t(w)*3;
      auto store=[&](size_t slot,const float* plane)->bool{
        std::vector<float> flipped(count*3);
        for(int row=0;row<h;++row)std::memcpy(flipped.data()+size_t(row)*stride,plane+size_t(h-1-row)*stride,stride*sizeof(float));
        if(!job.aov_buffers[slot]->Update(x,y,w,h,flipped)){job.fail("Extra pass tile bounds");return false;}
        return true;
      };
      for(unsigned g=0;g<job.extra.groups;++g){
        std::vector<float> plane(count*3);
        const std::string name=xp::LightGroupPassName(job.extra.group[g]);
        if(!tile.get_pass_pixels(name,3,plane.data())){if(final){job.fail("Light Group pass unavailable: "+name);return false;}continue;}
        if(!store(base+g,plane.data()))return false;
      }
      if(job.extra.remainder){
        std::vector<float> plane(count*3);
        if(tile.get_pass_pixels(xp::RemainderPassName(),3,plane.data())){if(!store(base+job.extra.groups,plane.data()))return false;}
        else if(final){job.fail("Light Group Remainder pass unavailable");return false;}
      }
      if(job.extra.mattes){
        std::vector<std::vector<float>> ranks(cinecycles::extra::kCryptoLayers,std::vector<float>(count*4));
        bool ok=true;
        for(unsigned l=0;l<cinecycles::extra::kCryptoLayers&&ok;++l)ok=tile.get_pass_pixels(xp::CryptoPassName(l),4,ranks[l].data());
        if(!ok){if(final){job.fail("Cryptomatte pass unavailable for Puzzle Matte");return false;}}
        else{
          std::vector<std::vector<float>> mattes;
          xp::ResolveMattes(job.extra,job.matte_lookup,ranks,count,mattes);
          for(unsigned m=0;m<job.extra.mattes;++m)if(!store(base+cinecycles::extra::ColorPlanes(job.extra)+m,mattes[m].data()))return false;
        }
      }
    }
    if(!job.pass.Update(x,y,w,h,top)){job.fail("Pass buffer tile update failed");return false;}
    if(!job.progressive){auto image=job.pass.Snapshot();job.pixels.resize(image.pixels.size()*sizeof(float));std::memcpy(job.pixels.data(),image.pixels.data(),job.pixels.size());}
    // OutputDriver has now published a rendered pass. Small interactive jobs
    // can finish before Progress's status callback runs; never report zero
    // progress and hold the first-sample guard for its cold-start timeout.
    const unsigned completed=1u; // Do not report the max limit as actual samples after adaptive/time-limited completion.
    unsigned observed=job.samples.load(std::memory_order_relaxed);
    while(observed<completed && !job.samples.compare_exchange_weak(observed,completed,std::memory_order_relaxed)){}
    if(job.progressive){job.generation.fetch_add(1,std::memory_order_release);job.wake.Notify();}
    last_update=Clock::now();
    return true;
  }
public:
  FrameOutput(Job& j,int w,int h):job(j),width(w),height(h) {}
  void write_render_tile(const Tile& tile) override {
    copy(tile,true);
    job.final_written.store(true,std::memory_order_release);
    job.render_wake.Notify();
  }
  bool update_render_tile(const Tile& tile) override { return copy(tile,false); }
};

void render(Job& job, int width, int height, int samples, unsigned device, const std::string& scene,
            std::shared_ptr<const cinecycles::scene::Snapshot> snapshot, std::uint64_t revision,
            std::shared_ptr<const d::Model> delta_model, bool navigating) {
  struct Completion {
    Job& job;std::uint64_t revision;
    ~Completion() {trace_timing("render_done",revision,job.error.empty()?0:job.error_code,job.error.c_str());job.done.store(true,std::memory_order_release);job.wake.Notify();}
  } completion{job,revision};
  device = cinecycles::backend::Local(device); // a scene saved on the other platform asks for its GPU
  const bool gpu = device != cinecycles::backend::kCpu;
  try {
    cinecycles::worker::FaultLog().Context(delta_model?delta_model->epoch:0,delta_model?delta_model->revision:0,revision);
    trace_timing("render_thread_enter",revision);
    const auto type = device == cinecycles::backend::kMetal ? ccl::DEVICE_METAL : device == cinecycles::backend::kOptix ? ccl::DEVICE_OPTIX : ccl::DEVICE_CPU;
    const auto devices = ccl::Device::available_devices(static_cast<ccl::DeviceTypeMask>(1 << type));
    if (devices.empty()) { job.error_code = 6; throw std::runtime_error(cinecycles::worker::DeviceUnavailableReason(type)); }
    auto settings=cinecycles::worker::RenderSettings(delta_model.get(),samples);
    auto request=cinecycles::worker::RenderJob(delta_model.get(),width,height);
    // IPR: the AOV set is fixed per persistent session and travels in its own Settings field.
    if(request.route==cinecycles::render::Ipr&&request.passes==0&&job.want_depth){
      if(const auto* b=delta_model?delta_model->Get(d::Settings,1,cinecycles::render::kIprPassesField):nullptr){
        if(!cinecycles::render::ValidIprPasses(b->data(),unsigned(b->size())))throw std::runtime_error("Invalid IPR AOV mask");
        request.passes=d::U64(d::R32(b->data()))|(d::U64(d::R32(b->data()+4))<<32);
      }
      // A full reload packet of the same session may omit the field: keep the session's pass set.
      else if(job.persistent&&job.session)request.passes=job.aov_created;
      if(d::U64(width)*height*(16ull+4ull*cinecycles::aov::Channels(request.passes))>cinecycles::render::kMaxFrameBytes)throw std::runtime_error("IPR AOV frame exceeds the transport limit; disable some AOVs or lower the IPR resolution");
    }
    job.collect_aux=request.route==cinecycles::render::TeamSingleFrame&&settings.b(cinecycles::render::Denoise);
    if(job.collect_aux){if(!job.net_albedo.Reset(width,height,3)||!job.net_normal.Reset(width,height,3))throw std::bad_alloc();settings.values[cinecycles::render::Denoise]=0;}
    // AOV planes (frame format 3): local Final via the render job, IPR via kIprPassesField.
    job.aov_mask=job.want_depth && !job.collect_aux ? request.passes : 0;
    // Light Group / Puzzle Matte planes (IPR and local Final), fixed per session like the AOV mask.
    job.extra={};
    if(job.want_depth && !job.collect_aux){
      if(const auto* b=delta_model?delta_model->Get(d::Settings,1,cinecycles::extra::kField):nullptr){
        if(!cinecycles::extra::Decode(b->data(),unsigned(b->size()),job.extra))throw std::runtime_error("Invalid Light Group / Puzzle Matte pass set");
      }
      else if(job.persistent&&job.session)job.extra=job.extra_created;
    }
    job.collect_depth=job.aov_mask!=0||!cinecycles::extra::Empty(job.extra);
    if(d::U64(width)*height*(16ull+4ull*(cinecycles::aov::Channels(job.aov_mask)+cinecycles::extra::Channels(job.extra)))>cinecycles::render::kMaxFrameBytes)
      throw std::runtime_error("AOV / Light Group / Puzzle Matte frame exceeds the transport limit; disable some passes or lower the resolution");
    if(job.aov_mask & ~cinecycles::aov::ConnectedMask())throw std::runtime_error("Requested AOV pass is not connected");
    job.aov_index.clear();job.aov_buffers.clear();
    for(unsigned i=0;i<cinecycles::aov::kCount;++i)if(job.aov_mask&(1ull<<i)){
      auto buffer=std::make_unique<cinecycles::worker::PassBuffer>();
      if(!buffer->Reset(width,height,int(cinecycles::aov::catalog[i].channels)))throw std::bad_alloc();
      job.aov_index.push_back(i);job.aov_buffers.push_back(std::move(buffer));
    }
    for(unsigned p=0;p<cinecycles::extra::Planes(job.extra);++p){
      auto buffer=std::make_unique<cinecycles::worker::PassBuffer>();
      if(!buffer->Reset(width,height,3))throw std::bad_alloc();
      job.aov_buffers.push_back(std::move(buffer));
    }
    ccl::DeviceInfo denoise_device=devices.front();
#if defined(__APPLE__)
    // As Blender: OIDN on the render device when it supports it (Metal), else on the CPU.
    if(settings.b(cinecycles::render::Denoise) && !(denoise_device.denoisers&cinecycles::worker::Denoiser())) {
      const auto cpu=ccl::Device::available_devices(ccl::DEVICE_MASK_CPU);
      if(!cpu.empty() && (cpu.front().denoisers&cinecycles::worker::Denoiser())) denoise_device=cpu.front();
    }
#endif
    if(settings.b(cinecycles::render::Denoise) && !(denoise_device.denoisers&cinecycles::worker::Denoiser()))
      throw std::runtime_error(cinecycles::worker::kDenoiserMissing);
    job.window_x=request.x;job.window_y=request.fullHeight-request.y-request.height;
    ccl::SessionParams params;
    params.device = devices.front();
    // Preserve UI/viewport CPU headroom for interactive previews. Cycles owns scheduling.
    if (job.progressive && !gpu) {
      const unsigned available = std::thread::hardware_concurrency();
      params.threads = static_cast<int>(available > 2 ? available - 2 : 1);
    }
    // Background terminates at the target sample count. Headless=false permits
    // scheduler output updates; no DisplayDriver/OpenGL window is created.
    // Reuse Cycles' viewport scheduler (early updates ~0.1s vs offline 1-2s).
    const bool interactive_session=job.persistent&&request.route==cinecycles::render::Ipr;
    job.interactive=interactive_session;
    params.background = !interactive_session; params.headless = !job.progressive;
    params.use_resolution_divider = false;
    params.samples = samples; params.use_auto_tile = false;
    if(settings.b(cinecycles::render::Denoise))params.denoise_device=denoise_device;
    ccl::SceneParams scene_params;
    scene_params.background = !interactive_session;
    if (delta_model) scene_params.bvh_type=ccl::BVH_TYPE_DYNAMIC;
    cinecycles::worker::SessionSettings(settings,params,scene_params,request.route!=cinecycles::render::Ipr);
    const bool created = !job.session || job.session->params.modified(params) || scene_params.modified(job.previous_scene_params) ||
      (snapshot && job.previous && !cinecycles::worker::SameLayout(*snapshot,*job.previous)) ||
      (delta_model && job.delta_previous && delta_model->epoch != job.delta_previous->epoch) ||
      (delta_model && !job.delta_previous);
    if (created) {
      job.kernels_loaded=false;
      // Editable ImageTexture nodes now own ImageHandles. Release them while
      // the old scene's ImageManager is still alive, before replacing Session.
      job.delta_scene={};
      job.scene_state = {}; job.previous.reset(); job.delta_previous.reset();
      job.session = std::make_unique<ccl::Session>(params, scene_params);
      job.previous_scene_params=scene_params;
    }
    job.diagnostic_epoch=delta_model?delta_model->epoch:0;
    job.diagnostic_scene=delta_model?delta_model->revision:0;
    job.diagnostic_render=revision;
    if(job.report_diagnostics)
      job.delta_scene.diagnostic=[&job](unsigned kind,unsigned state,d::U64 object,d::U64 material,d::U64 binding,unsigned parameter,unsigned flags,unsigned uv,const std::string& text)
      {job.observe(kind,state,object,material,binding,parameter,flags,uv,text);};
    else job.delta_scene.diagnostic={};
    auto& session = *job.session;
    // Read PCI identity before rendering, without invoking a CUDA synchronization.
    // Never query the CUDA context for telemetry after a device error.
    if(created) {
    std::string pci;
#ifdef WITH_CUDA
    if(session.device && (session.device->info.type==ccl::DEVICE_CUDA || session.device->info.type==ccl::DEVICE_OPTIX) && !session.device->have_error()) {
      char bus[32]{};
#ifdef WITH_CUDA_DYNLOAD
      if(cuDeviceGetPCIBusId)
#endif
        if(cuDeviceGetPCIBusId(bus,int(sizeof(bus)),static_cast<ccl::CUDADevice*>(session.device.get())->cuDevice)==CUDA_SUCCESS)pci=bus;
    }
#endif
    try {cinecycles::worker::FaultLog().Select(device==cinecycles::backend::kMetal?"Metal":gpu?"OptiX":"CPU",params.device.description,params.device.id,pci,params.device.display_device);}
    catch(...) {trace_timing("telemetry_unavailable",revision);}
    } else {
      try {cinecycles::worker::FaultLog().Before();}catch(...) {trace_timing("telemetry_unavailable",revision);}
    }
    trace_timing("scene_mutation_begin",revision,0,"See prior session_wait_returned/render_done/render_joined; GPU drain is not proven by wait alone");
    if (job.persistent) std::cerr << "Cyclex session: " << (created ? "created" : "reused") << '\n';
    // The previous render has completed and Session::wait returned before this revision starts.
    // Keep Cycles device/kernels/scene alive. Reuse Blender's reset/start lifecycle.
    session.progress.reset();
    trace_timing("sync_begin",revision);
    cinecycles::worker::SceneSyncStats sync_stats;
    if (delta_model) {
      const ccl::thread_scoped_lock scene_lock(session.scene->mutex);
      const auto mesh_before=job.delta_scene.meshUploads;
      const auto curves_before=job.delta_scene.curveUploads;
      const auto graphs_before=job.delta_scene.materialStructures, sockets_before=job.delta_scene.materialSocketUpdates;
      const auto properties_before=job.delta_scene.objectPropertyUpdates;
      const auto assignments_before=job.delta_scene.assignmentUpdates, metadata_before=job.delta_scene.bindingMetadataUpdates;
      job.delta_scene.Sync(*session.scene,*delta_model,job.delta_previous.get());
      job.delta_previous=delta_model;
      if(!job.persistent){
        // Non-persistent final render: Sync is done and no later delta can read geometry; drop the blobs.
        const std::size_t before=delta_model->BlobBytes();
        auto light=std::make_shared<const d::Model>(delta_model->WithoutGeometry());
        delta_model=light; job.delta_previous=light;
        const std::string detail=std::to_string(before)+" -> "+std::to_string(light->BlobBytes())+" bytes";
        trace_timing("model_bytes",revision,0,detail.c_str());
      }
      trace_timing(job.delta_scene.meshUploads!=mesh_before ? "delta_mesh_changed" : (job.delta_scene.curveUploads!=curves_before ? "delta_curves_changed" : "delta_geometry_retained"),revision);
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
    if(delta_model)trace_timing("delta_applied_to_scene",revision,0,job.delta_keys.c_str());
    if (snapshot) trace_timing(sync_stats.geometry_changed ? "mesh_uploaded" : "mesh_reused",revision);
    unsigned char settings_bytes[cinecycles::render::kBytes];
    if(!cinecycles::render::Encode(settings,settings_bytes,sizeof(settings_bytes)))throw std::runtime_error("Invalid effective render settings");
    if(created||!job.have_settings||std::memcmp(settings_bytes,job.last_settings.data(),sizeof(settings_bytes))){cinecycles::worker::IntegratorSettings(settings,*session.scene);std::memcpy(job.last_settings.data(),settings_bytes,sizeof(settings_bytes));job.have_settings=true;}
    job.motion_blur=request.route!=cinecycles::render::Ipr&&settings.b(cinecycles::render::MotionBlur);
    cinecycles::worker::MotionSettings(settings,*session.scene,request.route!=cinecycles::render::Ipr,(job.aov_mask>>20)&1);
    session.scene->camera->set_full_width(int(request.fullWidth));
    session.scene->camera->set_full_height(int(request.fullHeight));
    session.scene->camera->compute_auto_viewplane();
    if(delta_model) cinecycles::worker::ApplyCameraViewplane(*session.scene->camera,*delta_model);
    cinecycles::worker::SubdivisionCamera(settings,*session.scene);
    if (created) {
      auto* pass = session.scene->create_node<ccl::Pass>();
      pass->set_name(ccl::ustring("combined")); pass->set_type(ccl::PASS_COMBINED);
    }
    // Film::finalize_passes converts DENOISED passes to NOISY when denoise is off.
    // A persistent IPR reuses these Pass objects: restore the named output mode
    // on each revision, otherwise OFF -> ON keeps exporting the noisy buffer.
    for(ccl::Pass* pass : session.scene->passes){
      if(pass->get_type()==ccl::PASS_COMBINED && pass->get_name()==ccl::ustring("combined"))
        pass->set_mode(settings.b(cinecycles::render::Denoise)?ccl::PassMode::DENOISED:ccl::PassMode::NOISY);
    }
    if(job.collect_aux && created){
      auto* a=session.scene->create_node<ccl::Pass>();a->set_name(ccl::ustring("net_albedo"));a->set_type(ccl::PASS_DENOISING_ALBEDO);a->set_mode(ccl::PassMode::NOISY);
      auto* n=session.scene->create_node<ccl::Pass>();n->set_name(ccl::ustring("net_normal"));n->set_type(ccl::PASS_DENOISING_NORMAL);n->set_mode(ccl::PassMode::NOISY);
    }
    if(created)job.aov_created=0;
    if(job.aov_mask!=job.aov_created){
      // Cycles passes are created with the session; a reused session cannot change its pass set.
      if(!created)throw std::runtime_error("AOV pass set changed on a reused session; restart the IPR");
      for(unsigned index:job.aov_index){
        const ccl::PassType type=AovPassType(index);
        if(type==ccl::PASS_NONE)throw std::runtime_error("AOV pass has no Cycles type");
        auto* aov=session.scene->create_node<ccl::Pass>();
        aov->set_name(ccl::ustring(std::string("cx_")+cinecycles::aov::catalog[index].name));aov->set_type(type);
      }
      job.aov_created=job.aov_mask;
    }
    if(created)job.extra_created={};
    if(!cinecycles::extra::Same(job.extra,job.extra_created)){
      if(!created)throw std::runtime_error("Light Group / Puzzle Matte pass set changed on a reused session; restart the IPR");
      cinecycles::worker::extra_passes::CreatePasses(*session.scene,job.extra);
      job.extra_created=job.extra;
    }
    {
      // Puzzle Mattes: Cryptomatte object ids of this revision's objects -> Pass Index.
      const ccl::thread_scoped_lock scene_lock(session.scene->mutex);
      cinecycles::worker::extra_passes::ApplyRemainder(*session.scene,job.extra);
      cinecycles::worker::extra_passes::BuildLookup(*session.scene,job.extra,job.matte_lookup);
    }
    session.set_output_driver(ccl::make_unique<FrameOutput>(job, width, height));
    ccl::BufferParams buffer;
    buffer.width=buffer.window_width=width;buffer.height=buffer.window_height=height;
    buffer.full_width=int(request.fullWidth);buffer.full_height=int(request.fullHeight);
    buffer.full_x=int(job.window_x);buffer.full_y=int(job.window_y);
    trace_timing("reset_begin",revision);
    session.set_navigating(navigating);
    session.reset(params, buffer);
    const auto initial_pause=job.pause_requested.load(std::memory_order_acquire);
    session.set_pause(interactive_session && (initial_pause&1));
    if(interactive_session)job.pause_applied.store(initial_pause,std::memory_order_release);
    if (delta_model) {
      job.applied_epoch=delta_model->epoch; job.applied_scene=delta_model->revision;job.applied_render=revision;
      job.applied.store(true,std::memory_order_release);
      job.wake.Notify();
      trace_timing("scene_applied",revision);
    }
    trace_timing("reset",revision);
    job.previous_stage.clear();job.stage_tick=cinecycles::worker::os::NowMs();
    session.progress.set_update_callback([&job,&session,revision] {
      std::string status,substatus;session.progress.get_status(status,substatus);
      {std::lock_guard<std::mutex> lock(job.stage_mutex);if(status!=job.previous_stage){const auto now=cinecycles::worker::os::NowMs();if(!job.previous_stage.empty())trace_timing("cycles_stage_completed",revision,unsigned(now-job.stage_tick),job.previous_stage.c_str());job.previous_stage=status;job.stage_tick=now;trace_timing("cycles_stage_begin",revision,0,status.c_str());}}

      const unsigned completed=static_cast<unsigned>((std::max)(0,session.progress.get_current_sample()));
      if(!job.kernels_loaded.load(std::memory_order_relaxed) && (completed>0 || status=="Updating Background"))job.kernels_loaded.store(true,std::memory_order_release);
      unsigned observed=job.samples.load(std::memory_order_relaxed);
      while(observed<completed && !job.samples.compare_exchange_weak(observed,completed,std::memory_order_relaxed)){}
    });
    session.progress.set_cancel_callback([&job,&session,revision] {
      if (job.cancel.load()) {
        if(!job.kernels_loaded.load(std::memory_order_acquire)) {
          if(!job.cancel_deferred.exchange(true))trace_timing("cancel_deferred_until_kernels",revision);
          return;
        }
        if(!job.cancel_observed.exchange(true))trace_timing("cancel_observed",revision);
        session.progress.set_cancel("Client cancelled");
      }
    });
    if (!job.cancel) {
      session.start();
      trace_timing("start",revision);
      if (interactive_session) {
        // Interactive Cycles waits after its final tile. Wake and park it without
        // cancelling the device/compiler or destroying its cached state.
        while (!(job.cancel && job.kernels_loaded.load(std::memory_order_acquire)) && !job.final_written.load(std::memory_order_acquire) &&
               !session.progress.get_error())
        {
          const auto wanted=job.pause_requested.load(std::memory_order_acquire);
          if(wanted!=job.pause_applied.load(std::memory_order_relaxed))
          {
            session.set_pause((wanted&1)!=0);
            job.pause_applied.store(wanted,std::memory_order_release);
            trace_timing((wanted&1)?"pause_applied":"resume_applied",revision,0,("sequence="+std::to_string(wanted>>1)).c_str());
          }
          job.render_wake.Wait(5); // Timeout only covers a session error.
        }
        if(job.cancel.load() && !job.cancel_observed.exchange(true))trace_timing("cancel_observed",revision);
        trace_timing("session_cancel_requested",revision,0,job.cancel.load()?"client superseded/cancelled":"final tile or error");
        session.progress.set_cancel("Revision complete or superseded");
        // At least one transition must notify wait-for-work, including when
        // the user already paused it. A repeated set_pause(true) alone would
        // not wake that condition variable after progress cancellation.
        session.set_pause(true);
        session.set_pause(false);
        trace_timing("session_wait_begin",revision);
        session.wait();
        trace_timing("session_wait_returned",revision,0,"Cycles session thread parked/ending; no independent GPU queue drain assertion");
        session.set_pause(false);
      } else {
        trace_timing("session_wait_begin",revision);
        session.wait();
        trace_timing("session_wait_returned",revision);
      }
    }
    {double total=0,rendered=0;session.progress.get_time(total,rendered);const std::string times="total_s="+std::to_string(total)+" render_s="+std::to_string(rendered)+" non_render_s="+std::to_string((std::max)(0.0,total-rendered));trace_timing("frame_times",revision,0,times.c_str());}
    if (session.progress.get_error()) throw std::runtime_error(session.progress.get_error_message());
    if (job.cancel) { job.fail("Cancelled",9); if(!job.progressive) job.pixels.clear(); }
    else if (job.progressive ? job.generation.load()==0 : job.pixels.empty()) job.fail("Render produced no frame");
  } catch (const std::exception& e) { job.fail(e.what(),job.error_code); }
  // Preserve the first cause even if a later pass-copy or cancellation error arrives.
  if(job.session && job.session->device && job.session->device->have_error() && gpu) {
    job.device_failed=true;
    try {cinecycles::worker::FaultLog().DeviceError(job.session->device->error_message());}catch(...){}
    if(job.error.empty() || job.error_code==9) {job.error=job.session->device->error_message();job.error_code=7;}
  }
  if(gpu && (job.error.find("CUDA")!=std::string::npos || job.error.find("OptiX")!=std::string::npos || job.error.find("OPTIX")!=std::string::npos || (device==cinecycles::backend::kMetal && job.error.find("Metal")!=std::string::npos)))job.device_failed=true;
  // A faulted GPU context can block the Session destructor forever, and then done is never
  // published and the client never hears the error. Abandon the Session and its scene
  // mirrors instead: this connection is latched, and the client ends the process.
  if(job.device_failed){(void)job.session.release();trace_timing("session_abandoned",revision,0,"device fault");}
  else if(!job.persistent){job.delta_scene={};job.scene_state={};job.session.reset();trace_timing("session_destroyed",revision);}
  try {cinecycles::worker::FaultLog().After();}catch(...){}
  // Completion publishes done after all diagnostic writes, including exception exits.
}

#include "worker/net_denoise.h"

int main(int argc, char** argv) {
  try {
    if ((argc != 5 && argc != 7) || std::string(argv[1]) != "--pipe" || std::string(argv[3]) != "--resources" ||
        (argc == 7 && std::string(argv[5]) != "--scene")) throw std::runtime_error("Usage: --pipe NAME --resources DIR --scene XML");
    ccl::path_init(argv[4]);
    cinecycles::worker::InstallCyclesLog();
    configure_image_working_space();
    if (argc == 7 && !ccl::path_is_file(argv[6])) throw std::runtime_error("Test scene file does not exist");
    cinecycles::worker::os::Channel pipe;
    if (!pipe.Accept(argv[2])) return 0; // Client connected and closed before acceptance.
    Job job;
    cinecycles::worker::os::FrameMapping mapping;
    unsigned agreed_features=0;
    bool hello = false, started = false, notified = false, persistent = false, incremental = false, applied_notified = false;
    bool in_flight = false, multi_light = false, render_tags = false, shading = false, principled = false, mapped_scene = false, area_light = false, uv_attributes = false, material_graph = false, object_properties = false, material_bindings = false, material_images = false;
    // Staged final scene (d::kPartial): parts are stored here and merged into one transaction by the last part.
    d::Transaction staged;std::set<d::Key> staged_keys;bool staging=false;
    std::uint64_t frame_sequence = 0, sent_generation = 0;
    std::uint64_t session_id = 0, revision = 0;
    std::uint64_t control_epoch = 0, pause_notified = 0;
    bool preview_route = false;
    std::uint32_t start_request = 0, width = 0, height = 0;
    auto last_sign = Clock::now(); // last frame or keepalive sent to the client
    auto publish = [&](bool final) {
      last_sign = Clock::now();
      if (job.progressive) {
        auto snapshot=job.pass.Snapshot();
        job.pixels.resize(snapshot.pixels.size()*sizeof(float));
        std::memcpy(job.pixels.data(),snapshot.pixels.data(),job.pixels.size());
      }
      if(job.collect_aux){auto a=job.net_albedo.Snapshot(),n=job.net_normal.Snapshot();const size_t bytes=a.pixels.size()*sizeof(float),rgba=job.pixels.size();job.pixels.resize(rgba+bytes*2);std::memcpy(job.pixels.data()+rgba,a.pixels.data(),bytes);std::memcpy(job.pixels.data()+rgba+bytes,n.pixels.data(),bytes);}
      if(job.collect_depth)for(auto& buffer:job.aov_buffers){auto plane=buffer->Snapshot();const size_t bytes=plane.pixels.size()*sizeof(float),rgba=job.pixels.size();job.pixels.resize(rgba+bytes);std::memcpy(job.pixels.data()+rgba,plane.pixels.data(),bytes);}
      ++frame_sequence;
      trace_bytes("frame",job.pixels);
      void* view=mapping.create(pipe,frame_sequence,job.pixels.size());
      std::memcpy(view,job.pixels.data(),job.pixels.size());
      mapping.publish();
      const std::string& name=mapping.name();
      Bytes frame(48+name.size()+(job.progressive?12:0)+(job.incremental?16:0));
      p::WriteU64LE(revision,frame,0); p::WriteU64LE(frame_sequence,frame,8);
      p::WriteU32LE(width,frame,16); p::WriteU32LE(height,frame,20);
      p::WriteU32LE(width*16,frame,24); p::WriteU32LE(job.collect_aux?2:(job.collect_depth?3:1),frame,28);
      p::WriteU64LE(job.pixels.size(),frame,32); p::WriteU32LE(1,frame,40);
      p::WriteU32LE(static_cast<std::uint32_t>(name.size()),frame,44);
      std::memcpy(frame.data()+48,name.data(),name.size());
      if(job.progressive) {
        p::WriteU32LE(final?1:0,frame,48+name.size());
        p::WriteU32LE((std::min)(job.samples.load(),job.total_samples),frame,52+name.size());
        p::WriteU32LE(job.total_samples,frame,56+name.size());
      }
      if(job.incremental) {
        // Follows the optional progressive block; fixed 60/68 overran a non-progressive frame.
        const size_t base=48+name.size()+(job.progressive?12:0);
        p::WriteU64LE(job.applied_epoch,frame,base);
        p::WriteU64LE(job.applied_scene,frame,base+8);
      }
      send(pipe,p::MessageType::FrameReady,session_id,start_request,frame);
      trace_timing(final?"frame_final":"frame_progress",revision,job.samples.load());
      in_flight=true;
    };

    std::string terminal_error;
    auto last_activity = Clock::now();
    for (;;) {
      // Only the control thread writes the pipe. Bounded batches preserve ACK/cancel service.
      // Drain before terminal frames: the client may wait for a new revision after one.
      for(unsigned batch=0;batch<4;++batch) {
        Bytes observation;unsigned lost=0;
        {std::lock_guard<std::mutex> lock(job.diagnostic_mutex);
         if(!job.diagnostics.empty()){observation=std::move(job.diagnostics.front());job.diagnostics.pop_front();}
         lost=job.diagnostics_lost;job.diagnostics_lost=0;}
        if(lost)job.observe(cinecycles::diagnostic::Overflow,cinecycles::diagnostic::Warning,0,0,0,0,0,0,"Worker diagnostic queue overflow: "+std::to_string(lost));
        if(observation.empty())break;
        send(pipe,p::MessageType::Diagnostic,session_id,start_request,observation);
      }
      // Scene preparation (kernel load, a large BVH) can run for minutes without a frame, and the
      // client gives up after its silence timeout. While a revision runs, say so every 10 s.
      if(started && !notified && job.report_diagnostics && !job.done.load(std::memory_order_acquire) &&
         Clock::now()-last_sign>=std::chrono::seconds(10))
      {
        last_sign=Clock::now();
        std::string stage;{std::lock_guard<std::mutex> lock(job.stage_mutex);stage=job.previous_stage;}
        job.observe(cinecycles::diagnostic::Progress,cinecycles::diagnostic::Info,0,0,0,0,0,0,
          "Worker busy: "+(stage.empty()?std::string("preparing the scene"):stage));
        trace_timing("keepalive",revision,0,stage.c_str());
        continue; // drain it now
      }
      bool diagnostics_pending=false;
      {std::lock_guard<std::mutex> lock(job.diagnostic_mutex);diagnostics_pending=!job.diagnostics.empty() || job.diagnostics_lost;}
      if(started && job.incremental && !applied_notified && job.applied.load(std::memory_order_acquire)) {
        Bytes ack(24);p::WriteU64LE(job.applied_epoch,ack,0);p::WriteU64LE(job.applied_scene,ack,8);p::WriteU64LE(job.applied_render,ack,16);
        send(pipe,p::MessageType::SceneApplied,session_id,start_request,ack);applied_notified=true;
        trace_timing("scene_applied_ack_sent",revision);
      }
      if(started && preview_route && control_epoch)
      {
        // A finished revision is already idle. Retain the pause policy for its
        // successor; do not touch its Session from the transport/control thread.
        if(job.done.load(std::memory_order_acquire) && (job.error.empty() || job.error_code==9))
          job.pause_applied.store(job.pause_requested.load(std::memory_order_acquire),std::memory_order_release);
        const auto applied=job.pause_applied.load(std::memory_order_acquire);
        if(applied && applied!=pause_notified && applied==job.pause_requested.load(std::memory_order_acquire))
        {
          Bytes ack(cinecycles::preview_control::kBytes);
          cinecycles::preview_control::Encode(reinterpret_cast<unsigned char*>(ack.data()),control_epoch,applied>>1,(applied&1)!=0);
          send(pipe,p::MessageType::PreviewControlApplied,session_id,start_request,ack);
          pause_notified=applied;
          trace_timing("preview_control_ack",revision,0,("sequence="+std::to_string(applied>>1)).c_str());
        }
      }
      if(started&&!job.done.load(std::memory_order_acquire)&&job.cancel.load()&&job.cancel_tick.load()&&!job.partial_dumped&&cinecycles::worker::os::NowMs()-job.cancel_tick.load()>1000){
        job.partial_dumped=true;const auto report=cinecycles::worker::FaultLog().Dump("Cancellation still pending; partial cached snapshot before render join",9,false);
        std::cerr<<"Cyclex pending cleanup report: "<<report<<'\n';
      }
      if (started && !notified) {
        const bool done=job.done.load(std::memory_order_acquire);
        if(done && job.thread.joinable()) {job.thread.join();trace_timing("render_joined",revision);}
        if(done && !job.error.empty()) {
          std::string message=job.error;
          if(job.error_code!=9) {
            trace_timing("error_observed",revision,job.error_code,job.error.c_str());
            const auto path=cinecycles::worker::FaultLog().Dump(job.error,job.error_code,job.device_failed);
            try {
              // The wire retains its 1024-byte contract; full history and original cause live in JSON.
              const std::string suffix=" | "+cinecycles::worker::FaultLog().Summary()+" report="+(path.empty()?"unavailable":path);
              if(suffix.size()<1000) {
                std::string original=job.error.substr(0,1024-suffix.size());
                while(!original.empty() && !p::IsValidUtf8(std::span<const std::byte>(reinterpret_cast<const std::byte*>(original.data()),original.size())))original.pop_back();
                message=original+suffix;
              }
              else message=job.error.substr(0,300)+" | report="+(path.empty()?"unavailable":path);
            }catch(...){}
          }
          terminal_error=message;
          send_error(pipe,session_id,start_request,job.error_code,message,revision); notified=true;
          // Do not reset a poisoned device or accept another revision on this connection.
          // The client receives the first error and stops; only explicit Reload launches anew.
          // Keep the pipe readable until the client consumes the error and closes it.
          // Subsequent scene commands are rejected by the device-fault latch below.
        } else if(!in_flight && !(persistent && pipe.Available()!=0) && (!done || !diagnostics_pending) && (done || (job.progressive && job.generation.load(std::memory_order_acquire)!=sent_generation))) {
          sent_generation=job.generation.load(std::memory_order_acquire);
          publish(done);
          if(done) notified=true;
        }
      }
      const int available = pipe.Available();
      if (available < 0) break;
      if (!available) {
        if (!persistent && Clock::now() - last_activity > std::chrono::seconds(120)) break;
        // Render events wake the loop; the pipe itself is polled, finely only around activity.
        const bool active=in_flight || (started && !notified) || Clock::now()-last_activity<std::chrono::seconds(1);
        job.wake.Wait(active?1:5); continue;
      }
      last_activity = Clock::now();
      p::EncodedHeader header;
      if (!read_exact(pipe, header.data(), header.size(), job)) break;
      const auto decoded = p::DecodeHeader(header);
      if (!decoded) { send_error(pipe, 0, 0, 3, "Invalid header/version"); break; }
      const auto& h = decoded.header;
      Bytes payload(h.payload_size);
      if (!read_exact(pipe, payload.data(), h.payload_size, job)) break;
      if (!hello) {
        if (h.type != p::MessageType::Hello || !h.session_id) { send_error(pipe,h.session_id,h.request_id,3,"HELLO required"); break; }
        const auto handshake = p::DecodeHandshake(payload);
        if (!handshake || handshake.payload.min_version > 1 || handshake.payload.max_version < 1) {
          send_error(pipe,h.session_id,h.request_id,2,"No common protocol"); break;
        }
        session_id = h.session_id;
        job.progressive=(handshake.payload.features&p::kFeatureProgressive)!=0;
        persistent=job.progressive && (handshake.payload.features&p::kFeaturePersistent)!=0;
        job.persistent=persistent;
        const bool final_model=job.progressive && (handshake.payload.features&cinecycles::render::kFinalFeature)!=0;
        incremental=(persistent||final_model) && (handshake.payload.features&d::kFeature)!=0;
        uv_attributes=incremental && (handshake.payload.features&d::kFeatureUv)!=0;
        material_graph=incremental && (handshake.payload.features&d::material::kFeature)!=0 &&
          (handshake.payload.features&d::material::kContextFeature)!=0 &&
          (handshake.payload.features&d::material::kChannelFeature)!=0 &&
          (handshake.payload.features&d::material::kLayerFeature)!=0;
        object_properties=incremental && (handshake.payload.features&d::kFeatureObjectProperties)!=0;
        material_bindings=incremental && (handshake.payload.features&d::binding::kFeature)!=0;
        material_images=material_graph && (handshake.payload.features&d::material::kImageFeature)!=0;
        multi_light=(handshake.payload.features&cinecycles::scene::kFeatureMultiLight)!=0;
        render_tags=(handshake.payload.features&cinecycles::scene::kFeatureRenderTags)!=0;
        shading=(handshake.payload.features&cinecycles::scene::kFeatureShading)!=0;
        principled=(handshake.payload.features&cinecycles::scene::kFeaturePrincipled)!=0;
        mapped_scene=(handshake.payload.features&cinecycles::scene_limits::kFeatureMappedScene)!=0;
        area_light=(handshake.payload.features&cinecycles::scene::kFeatureAreaLight)!=0;
        const unsigned device_features=p::kFeatureCpu|(ccl::Device::available_devices(ccl::DEVICE_MASK_OPTIX).empty()?0u:p::kFeatureOptix);
        p::EncodedHandshake ack; p::ProtocolError e;
        if (!p::EncodeHandshake({1,1,device_features | cinecycles::scene::kFeatureSnapshot | (job.progressive?p::kFeatureProgressive:0) | (multi_light?cinecycles::scene::kFeatureMultiLight:0) | (render_tags?cinecycles::scene::kFeatureRenderTags:0) | (shading?cinecycles::scene::kFeatureShading:0) | (principled?cinecycles::scene::kFeaturePrincipled:0) | (mapped_scene?cinecycles::scene_limits::kFeatureMappedScene:0) | (area_light?cinecycles::scene::kFeatureAreaLight:0)}, ack, e)) throw std::runtime_error("Handshake encoding");
        if (persistent) p::WriteU32LE(p::ReadU32LE(ack,4) | p::kFeaturePersistent | (incremental?d::kFeature:0) | (uv_attributes?d::kFeatureUv:0) | (material_graph?d::material::kFeature:0) | (object_properties?d::kFeatureObjectProperties:0) | (material_bindings?d::binding::kFeature:0) | (material_images?d::material::kImageFeature:0) | (material_graph?d::material::kContextFeature | d::material::kChannelFeature | d::material::kLayerFeature | ((handshake.payload.features&d::material::kPbrFeature)?d::material::kPbrFeature:0):0),ack,4);
        if(incremental) p::WriteU32LE(p::ReadU32LE(ack,4)|d::kFeature|(uv_attributes?d::kFeatureUv:0)|(material_graph?d::material::kFeature|d::material::kContextFeature|d::material::kChannelFeature|d::material::kLayerFeature|(handshake.payload.features&d::material::kPbrFeature):0)|(object_properties?d::kFeatureObjectProperties:0)|(material_bindings?d::binding::kFeature:0)|(material_images?d::material::kImageFeature:0),ack,4);
        p::WriteU32LE(p::ReadU32LE(ack,4)|(handshake.payload.features&(cinecycles::render::kSettingsFeature|cinecycles::render::kFinalFeature|cinecycles::render::kWindowFeature|cinecycles::render::kAuxFeature|(job.progressive?cinecycles::render::kDepthFeature:0u))),ack,4);
        job.want_depth=job.progressive && (handshake.payload.features&cinecycles::render::kDepthFeature)!=0; // Final AOV planes and IPR AOV preview
        if (incremental && (handshake.payload.features & d::kFeatureParticle))
            p::WriteU32LE(p::ReadU32LE(ack,4) | d::kFeatureParticle, ack,4);
        const bool report_identity=(handshake.payload.features&cinecycles::identity::kFeature)!=0;
        if (incremental && (handshake.payload.features&d::kFeatureCamera)) p::WriteU32LE(p::ReadU32LE(ack,4)|d::kFeatureCamera,ack,4);
        if (report_identity) p::WriteU32LE(p::ReadU32LE(ack,4)|cinecycles::identity::kFeature,ack,4);
        if(material_bindings && (handshake.payload.features&d::binding::kNativeShadingFeature))
            p::WriteU32LE(p::ReadU32LE(ack,4)|d::binding::kNativeShadingFeature,ack,4);
        job.report_diagnostics=(handshake.payload.features&cinecycles::diagnostic::kFeature)!=0;
        if(job.report_diagnostics)p::WriteU32LE(p::ReadU32LE(ack,4)|cinecycles::diagnostic::kFeature,ack,4);
        send(pipe,p::MessageType::HelloAck,session_id,h.request_id,Bytes(ack.begin(),ack.end()));
        if (report_identity) {
          std::string info="worker=" CINECYCLES_WORKER_BUILD_ID " cycles=" CINECYCLES_CYCLES_SHA " protocol=1 MaterialDesc=6 LightDesc=1 PreviewControl=1 MaterialNodes=14 CurveDesc=2 Subdivision=1 MeshAttributes=1";
#if defined(WITH_OPENVDB) && defined(WITH_NANOVDB)
          info+=" VolumeDesc=1"; // V2 grids need Cycles built with OpenVDB + NanoVDB.
#endif
#if defined(__APPLE__)
          // ROADMAP B2.4/B2.5: named capabilities, announced only when Cycles reports them.
          if(!ccl::Device::available_devices(ccl::DEVICE_MASK_METAL).empty()) {info+=" ";info+=cinecycles::backend::kMetalToken;}
          {const auto cpu=ccl::Device::available_devices(ccl::DEVICE_MASK_CPU);if(!cpu.empty()&&(cpu.front().denoisers&ccl::DENOISER_OPENIMAGEDENOISE)) {info+=" ";info+=cinecycles::backend::kOidnToken;}}
#endif
          Bytes bytes(info.size()+1);std::memcpy(bytes.data(),info.c_str(),info.size()+1);
          send(pipe,p::MessageType::BuildInfo,session_id,h.request_id,bytes);
        }
        agreed_features=p::ReadU32LE(ack,4);
        hello = true; continue;
      }
      if (h.session_id != session_id) { send_error(pipe,h.session_id,h.request_id,3,"Session mismatch"); continue; }
      if(h.type==p::MessageType::FrameAck) {
        if(!job.progressive || !in_flight || payload.size()!=16 ||
           p::ReadU64LE(payload,0)!=revision || p::ReadU64LE(payload,8)!=frame_sequence) {
          send_error(pipe,session_id,h.request_id,3,"Invalid frame acknowledgement"); continue;
        }
        trace_timing("frame_ack",revision,0,std::to_string(frame_sequence).c_str());
        mapping.release(); in_flight=false; last_activity=Clock::now(); continue;
      }
      if ((h.type == p::MessageType::Stop || h.type == p::MessageType::Cancel) && payload.size() == 8) {
        if (started && p::ReadU64LE(payload,0) != revision) {
          send_error(pipe,session_id,h.request_id,3,"Revision mismatch"); continue;
        }
        trace_timing(h.type==p::MessageType::Stop?"stop_received":"cancel_received",revision);
        if (h.type == p::MessageType::Stop) break;
        if (persistent && notified) continue; // Completion can race a replacement request.
        if (!started || notified) { send_error(pipe,session_id,h.request_id,3,"No active render"); continue; }
        job.cancel_tick=cinecycles::worker::os::NowMs();job.cancel = true; job.render_wake.Notify(); continue;
      }
      if(job.device_failed) {
        trace_timing("request_rejected_device_fault",revision);
        send_error(pipe,session_id,h.request_id,job.error_code,terminal_error,revision);
        continue;
      }
      if(h.type==p::MessageType::PreviewControl)
      {
        namespace pc=cinecycles::preview_control;
        const auto* data=reinterpret_cast<const unsigned char*>(payload.data());
        if(!persistent || !incremental || !started || !preview_route ||
            !pc::Valid(data,unsigned(payload.size())) || d::R64(data)!=control_epoch)
        {send_error(pipe,session_id,start_request,3,"Invalid PreviewControl epoch/route/payload",revision);continue;}
        const auto incoming=(d::R64(data+8)<<1)|d::R32(data+16);
        const auto previous=job.pause_requested.load(std::memory_order_acquire);
        if((incoming>>1)<(previous>>1))continue; // Retired command, never undo a newer click.
        if((incoming>>1)==(previous>>1) && incoming!=previous)
        {send_error(pipe,session_id,start_request,3,"Conflicting PreviewControl sequence",revision);continue;}
        if(incoming==previous)pause_notified=0; // Idempotent retry may receive the ACK again.
        else {job.pause_requested.store(incoming,std::memory_order_release);job.render_wake.Notify();}
        trace_timing((incoming&1)?"pause_requested":"resume_requested",revision,0,("sequence="+std::to_string(incoming>>1)).c_str());
        continue;
      }
      const bool denoise_request=h.type==p::MessageType::DenoiseFrame;
      const bool validation_request=h.type==p::MessageType::ValidateScene;
      const bool delta_request=h.type==p::MessageType::LoadScene || h.type==p::MessageType::SceneDelta || validation_request;
      if ((!delta_request && !denoise_request && h.type != p::MessageType::StartRender) || (delta_request && !incremental) ||
          (started && (!persistent || !notified || in_flight)) || payload.size() < 24) {
        send_error(pipe,session_id,h.request_id,5,"One START_RENDER per connection; unsupported command/payload"); continue;
      }
      trace_timing("start_received",p::ReadU64LE(payload,0));
      trace_bytes("start",payload);
      if (persistent && started && p::ReadU64LE(payload,0) <= revision) {
        send_error(pipe,session_id,h.request_id,3,"Revision must increase"); continue;
      }
      const auto requested_revision=p::ReadU64LE(payload,0);
      const auto requested_width=p::ReadU32LE(payload,8),requested_height=p::ReadU32LE(payload,12);
      const auto samples = p::ReadU32LE(payload,16), device = p::ReadU32LE(payload,20);
      if (!requested_revision || !requested_width || !requested_height || static_cast<std::uint64_t>(requested_width)*requested_height > 16777216 ||
          !samples || samples > 1048576 || device > cinecycles::backend::kMetal || (!persistent && job.cancel)) {
        send_error(pipe,session_id,h.request_id,4,"Invalid dimensions/samples/device/revision/state"); continue;
      }
      std::shared_ptr<const Bytes> denoise_input;
      std::shared_ptr<cinecycles::scene::Snapshot> snapshot;
      std::shared_ptr<const d::Model> delta_model;bool navigating=false;
      if (payload.size()>24) {
        std::span<const std::byte> scene_data=std::span<const std::byte>(payload).subspan(24);
        cinecycles::worker::os::SceneMapping scene_mapping;
        if(scene_data.size()>=4 && p::ReadU32LE(scene_data,0)==cinecycles::scene_limits::kMappedSchema) {
          if(!mapped_scene) {
            send_error(pipe,session_id,h.request_id,5,"Mapped scene not negotiated"); continue;
          }
          if(scene_data.size()<12) {
            send_error(pipe,session_id,h.request_id,4,"Truncated scene descriptor"); continue;
          }
          const auto size=p::ReadU32LE(scene_data,4), name_size=p::ReadU32LE(scene_data,8);
          if(size<156 || size>cinecycles::scene_limits::kMaxSnapshotBytes || name_size<24 ||
             name_size>127 || scene_data.size()!=12ull+name_size) {
            send_error(pipe,session_id,h.request_id,4,"Invalid scene mapping bounds"); continue;
          }
          const std::string name(reinterpret_cast<const char*>(scene_data.data()+12),name_size);
          const auto opened=scene_mapping.open(pipe,name,size);
          if(opened==cinecycles::worker::os::SceneMapping::Open::BadName) {
            send_error(pipe,session_id,h.request_id,4,"Invalid scene mapping name"); continue;
          }
          if(opened!=cinecycles::worker::os::SceneMapping::Open::Ok) {
            send_error(pipe,session_id,h.request_id,4,"Scene mapping unavailable or too short"); continue;
          }
          scene_data={static_cast<const std::byte*>(scene_mapping.view()),size};
        }
        if(!delta_request && scene_data.size()>=156 && !mapped_scene &&
           (p::ReadU32LE(scene_data,148)>1000000 || p::ReadU32LE(scene_data,152)>1000000)) {
          send_error(pipe,session_id,h.request_id,5,"Expanded scene limits not negotiated"); continue;
        }
        if(!delta_request && scene_data.size()>=4 && p::ReadU32LE(scene_data,0)==2 && !multi_light) {
          send_error(pipe,session_id,h.request_id,5,"Multi-light snapshot not negotiated"); continue;
        }
        if(!delta_request && scene_data.size()>=4 && p::ReadU32LE(scene_data,0)==3 && !render_tags) {
          send_error(pipe,session_id,h.request_id,5,"Render-tag snapshot not negotiated"); continue;
        }
        if(!delta_request && scene_data.size()>=4 && p::ReadU32LE(scene_data,0)==4 && !shading) {
          send_error(pipe,session_id,h.request_id,5,"Shading snapshot not negotiated"); continue;
        }
        if(!delta_request && scene_data.size()>=4 && p::ReadU32LE(scene_data,0)>=5 && !principled) {
          send_error(pipe,session_id,h.request_id,5,"Principled snapshot not negotiated"); continue;
        }
        if(!delta_request && scene_data.size()>=4 && p::ReadU32LE(scene_data,0)==6 && !area_light) {
          send_error(pipe,session_id,h.request_id,5,"Area light snapshot not negotiated"); continue;
        }
        if(denoise_request){
          if(!(agreed_features&cinecycles::render::kAuxFeature)||device!=1||samples!=1||scene_data.size()!=24ull+std::uint64_t(requested_width)*requested_height*40){send_error(pipe,session_id,h.request_id,4,"Invalid/unnegotiated server denoise input");continue;}
          denoise_input=std::make_shared<const Bytes>(scene_data.begin(),scene_data.end());
        }else if(delta_request) {
          Bytes combined(payload.begin(),payload.begin()+24);combined.insert(combined.end(),scene_data.begin(),scene_data.end());
          d::Transaction transaction;std::string error;
          if(!d::Decode(reinterpret_cast<const unsigned char*>(combined.data()),unsigned(combined.size()),transaction,error,uv_attributes,material_graph,object_properties,material_bindings,material_images,(agreed_features & d::kFeatureParticle)!=0,true) ||
             (((h.type==p::MessageType::LoadScene || validation_request)!=bool(transaction.flags&d::kFull)) || (validation_request!=bool(transaction.flags&d::kValidateFlag)))) {
            staging=false;staged=d::Transaction{};staged_keys.clear();
            send_error(pipe,session_id,h.request_id,4,error.empty()?"Full/delta command mismatch":error);continue;
          }
          // Staged load: only final LoadScene may be split, validation/deltas never.
          if((transaction.flags&d::kPartial)||staging) {
            const bool valid_stage=h.type==p::MessageType::LoadScene && !validation_request && (transaction.flags&d::kFull) &&
              !(transaction.flags&(d::kValidateFlag|d::kInteractive)) && !started;
            const bool same_header=!staging || (transaction.render==staged.render && transaction.epoch==staged.epoch &&
              transaction.base==staged.base && transaction.scene==staged.scene && transaction.width==staged.width &&
              transaction.height==staged.height && transaction.samples==staged.samples && transaction.device==staged.device);
            bool duplicate=false;
            if(valid_stage && same_header)
              for(const auto& op:transaction.operations)
                if(!staged_keys.insert(op.key).second){duplicate=true;break;}
            if(!valid_stage || !same_header || duplicate) {
              staging=false;staged=d::Transaction{};staged_keys.clear();
              send_error(pipe,session_id,h.request_id,4,!valid_stage?"Staged scene part not allowed here":(!same_header?"Staged scene parts disagree":"Duplicate field across staged scene parts"));continue;
            }
            if(!staging){staged=transaction;staged.operations.clear();staging=true;}
            staged.operations.insert(staged.operations.end(),transaction.operations.begin(),transaction.operations.end());
            if(transaction.flags&d::kPartial) {
              // Part stored (values were copied out of the mapping by Decode): acknowledge so the client can release it.
              Bytes ack(24);p::WriteU64LE(transaction.epoch,ack,0);p::WriteU64LE(transaction.scene,ack,8);p::WriteU64LE(requested_revision,ack,16);
              send(pipe,p::MessageType::SceneApplied,session_id,h.request_id,ack);
              continue;
            }
            // Last part: render the merged scene exactly like a single-buffer LoadScene.
            transaction.operations=std::move(staged.operations);
            staging=false;staged=d::Transaction{};staged_keys.clear();
          }
          cinecycles::worker::FaultLog().Context(transaction.epoch,transaction.scene,requested_revision);
          std::string operations="base="+std::to_string(transaction.base)+" scene="+std::to_string(transaction.scene)+" flags="+std::to_string(transaction.flags);
          // Keys only: no scene blobs. Count and mark truncation rather than guessing missing operations.
          for(size_t i=0;i<transaction.operations.size() && operations.size()<1100;++i) {
            const auto& op=transaction.operations[i];
            operations+=" [kind="+std::to_string(op.key.kind)+" id="+std::to_string(op.key.id)+" field="+std::to_string(op.key.field)+(op.value?" set]":" delete]");
          }
          if(operations.size()>=1100)operations+=" [keys truncated; count in value]";
          trace_timing("delta_decoded",requested_revision,unsigned(transaction.operations.size()),operations.c_str());
          job.delta_keys=operations;
          d::Model candidate;const d::Model empty;
          const d::Model& base=(!validation_request && job.delta_previous)?*job.delta_previous:empty;
          bool incompatible=false;
          for(const auto& op:transaction.operations) {
            if(op.key.kind==d::Settings && op.key.field==cinecycles::render::kSettingsField && !(agreed_features&cinecycles::render::kSettingsFeature))incompatible=true;
            if(op.key.kind==d::Settings && op.key.field==cinecycles::render::kJobField && !(agreed_features&cinecycles::render::kWindowFeature))incompatible=true;
            if(op.key.kind==d::Camera && op.key.field>=4 && !(agreed_features&d::kFeatureCamera)) incompatible=true;
            if(op.key.kind==d::Material && op.key.field==d::material::kGraphField && d::R32(op.value->data())>=6 && !(agreed_features&d::material::kPbrFeature)) incompatible=true;
          }
          if(incompatible){send_error(pipe,session_id,h.request_id,5,"Extended material/camera capability was not negotiated");continue;}
          if(!base.Apply(transaction,candidate,error)) {
            send_error(pipe,session_id,h.request_id,4,error);continue;
          }
          {
            const auto config=cinecycles::worker::RenderSettings(&candidate,int(samples));
            const auto job_spec=cinecycles::worker::RenderJob(&candidate,int(requested_width),int(requested_height));
            if(job_spec.route==cinecycles::render::TeamSingleFrame&&config.b(cinecycles::render::Denoise)&&!(agreed_features&cinecycles::render::kAuxFeature)){send_error(pipe,session_id,h.request_id,5,"Internal NET denoise passes were not negotiated");continue;}
          }
          if(validation_request)
          {
            if(!job.session || !job.delta_previous || transaction.epoch!=job.delta_previous->epoch || transaction.scene!=job.delta_previous->revision) {
              send_error(pipe,session_id,h.request_id,4,"Validation epoch/revision mismatch");continue;
            }
            bool match=false;
            {const ccl::thread_scoped_lock scene_lock(job.session->scene->mutex);match=job.delta_scene.ValidateNative(*job.session->scene,candidate,error);}
            const std::string report=match?"Native Cycles state matches independent full export":error.substr(0,1024);
            Bytes result(32+report.size());p::WriteU64LE(candidate.epoch,result,0);p::WriteU64LE(candidate.revision,result,8);p::WriteU64LE(requested_revision,result,16);
            p::WriteU32LE(match?1:0,result,24);p::WriteU32LE(unsigned(report.size()),result,28);std::memcpy(result.data()+32,report.data(),report.size());
            send(pipe,p::MessageType::SceneValidated,session_id,h.request_id,result);
            candidate=*job.delta_previous;candidate.render=requested_revision; // Resume actual scene, never apply reference.
            trace_timing(match?"native_validation_pass":"native_validation_fail",requested_revision);
          }
          delta_model=std::make_shared<const d::Model>(std::move(candidate));navigating=(transaction.flags&d::kInteractive)!=0;
          trace_timing("delta_validated",requested_revision,unsigned(transaction.operations.size()));
        } else {
        snapshot=std::make_shared<cinecycles::scene::Snapshot>();
        trace_timing("decode_begin",requested_revision);
        if (!cinecycles::scene::Decode(scene_data,*snapshot)) {
          send_error(pipe,session_id,h.request_id,4,"Invalid scene snapshot"); continue;
        }
        trace_timing("decode_done",requested_revision);
        }
      }
      preview_route=persistent && delta_model &&
        cinecycles::worker::RenderJob(delta_model.get(),int(requested_width),int(requested_height)).route==cinecycles::render::Ipr;
      control_epoch=delta_model?delta_model->epoch:0;
      revision=requested_revision;width=requested_width;height=requested_height;
      job.cancel_observed=false;job.cancel_deferred=false;job.cancel_tick=0;job.partial_dumped=false;
      job.cancel=false; job.done=false; job.final_written=false; job.generation=0; job.samples=0;
      job.error.clear(); job.error_code=7; job.pixels.clear();
      notified=false; sent_generation=0;applied_notified=false;job.applied=false;job.incremental=delta_request;
      job.total_samples=samples;
      if(!job.pass.Reset(width,height,4)) {
        send_error(pipe,session_id,h.request_id,8,"Pass allocation failed"); continue;
      }
      started = true; start_request = h.request_id;
      if(denoise_input){job.collect_aux=false;job.thread=std::thread(denoise_net_frame,std::ref(job),int(width),int(height),denoise_input,revision);continue;}
      job.thread = std::thread(render, std::ref(job), static_cast<int>(width), static_cast<int>(height),
        static_cast<int>(samples), device, argc == 7 ? std::string(argv[6]) : std::string(), snapshot, revision, delta_model, navigating);
      // The thread owns its copy; a non-persistent loop must not keep the full Model alive.
      if(!persistent) delta_model.reset();
    }
    job.cancel = true;
    if(!job.done.load()&&started)cinecycles::worker::FaultLog().Dump("Transport closing before render completion; cached pre-join snapshot",9,false);
    else if(started)cinecycles::worker::FaultLog().Dump("Worker shutdown; cached lifecycle/VRAM snapshot",0,job.device_failed);
    // Job destructor joins the render thread before the pipe is destroyed.
    return 0;
  } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
