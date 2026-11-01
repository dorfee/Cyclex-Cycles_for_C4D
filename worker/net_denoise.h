// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "integrator/denoiser.h"
#include "session/display_driver.h"
// Included after Job/transport definitions in worker/main.cpp.
void denoise_net_frame(Job& job,int width,int height,std::shared_ptr<const Bytes> input,std::uint64_t revision){
 struct Completion{Job& j;~Completion(){j.done.store(true,std::memory_order_release);}} complete{job};
 try{
  const auto* p=reinterpret_cast<const unsigned char*>(input->data());const size_t count=size_t(width)*height;
  if(input->size()!=24+count*40||cinecycles::delta::R32(p)!=cinecycles::render::kDenoiseMagic||cinecycles::delta::R32(p+4)!=1||cinecycles::delta::R32(p+8)>2||cinecycles::delta::R32(p+12)!=unsigned(width)||cinecycles::delta::R32(p+16)!=unsigned(height))throw std::runtime_error("Invalid assembled denoise frame");
  for(size_t k=0;k<count*10;++k)if(!cinecycles::delta::Finite(cinecycles::delta::RF(p+24+k*4)))throw std::runtime_error("Non-finite assembled denoise image");
  const auto devices=ccl::Device::available_devices(ccl::DEVICE_MASK_OPTIX);if(devices.empty()||!(devices.front().denoisers&ccl::DENOISER_OPTIX))throw std::runtime_error("Server OptiX denoiser unavailable; no fallback");
  ccl::SessionParams params;params.device=devices.front();params.background=true;params.headless=true;ccl::SceneParams scene_params;
  job.session=std::make_unique<ccl::Session>(params,scene_params);
  std::string pci;
#ifdef WITH_CUDA
  if(job.session->device&&!job.session->device->have_error()){
    char bus[32]{};
#ifdef WITH_CUDA_DYNLOAD
    if(cuDeviceGetPCIBusId)
#endif
      if(cuDeviceGetPCIBusId(bus,int(sizeof(bus)),static_cast<ccl::CUDADevice*>(job.session->device.get())->cuDevice)==CUDA_SUCCESS)pci=bus;
  }
#endif
  cinecycles::worker::FaultLog().Select("OptiX denoiser",params.device.description,params.device.id,pci,params.device.display_device);
  ccl::BufferParams bp;bp.width=bp.full_width=bp.window_width=width;bp.height=bp.full_height=bp.window_height=height;
  auto pass=[&](ccl::PassType type,ccl::PassMode mode){ccl::BufferPass value;value.type=type;value.mode=mode;value.offset=0;bp.passes.push_back(value);};
  pass(ccl::PASS_COMBINED,ccl::PassMode::NOISY);pass(ccl::PASS_COMBINED,ccl::PassMode::DENOISED);pass(ccl::PASS_DENOISING_ALBEDO,ccl::PassMode::NOISY);pass(ccl::PASS_DENOISING_NORMAL,ccl::PassMode::NOISY);bp.update_passes();
  ccl::RenderBuffers buffer(job.session->device.get());buffer.reset(bp);buffer.zero();
  const int color=bp.get_pass_offset(ccl::PASS_COMBINED,ccl::PassMode::NOISY),out=bp.get_pass_offset(ccl::PASS_COMBINED,ccl::PassMode::DENOISED);
  const int albedo=bp.get_pass_offset(ccl::PASS_DENOISING_ALBEDO),normal=bp.get_pass_offset(ccl::PASS_DENOISING_NORMAL);
  for(int y=0;y<height;++y)for(int x=0;x<width;++x){const size_t source=size_t(height-1-y)*width+x,dest=(size_t(y)*width+x)*bp.pass_stride;float* row=buffer.buffer.data()+dest;
   for(unsigned c=0;c<4;++c)row[color+c]=cinecycles::delta::RF(p+24+(source*4+c)*4);
   for(unsigned c=0;c<3;++c){row[albedo+c]=cinecycles::delta::RF(p+24+(count*4+source*3+c)*4);row[normal+c]=cinecycles::delta::RF(p+24+(count*7+source*3+c)*4);}
  }
  buffer.copy_to_device();ccl::DenoiseParams dp;dp.use=true;dp.type=ccl::DENOISER_OPTIX;const auto inputs=cinecycles::delta::R32(p+8);dp.passes=inputs==0?ccl::DENOISER_PASS_NONE:inputs==1?ccl::DENOISER_PASS_ALBEDO:ccl::DENOISER_PASS_ALBEDO|ccl::DENOISER_PASS_NORMAL;
  auto denoiser=ccl::Denoiser::create(job.session->device.get(),nullptr,dp,ccl::GraphicsInteropDevice());if(!denoiser)throw std::runtime_error("Could not create server denoiser");denoiser->is_cancelled_cb=[&]{return job.cancel.load();};
  trace_timing("net_denoise_begin",revision);
  if(!denoiser->load_kernels(&job.session->progress))throw std::runtime_error("Server denoise kernel preparation failed");
  if(!denoiser->denoise_buffer(bp,bp,&buffer,1,false)||!buffer.copy_from_device())throw std::runtime_error(job.session->device->have_error()?job.session->device->error_message():"Server denoise failed/cancelled");
  std::vector<float> rgba(count*4);
  for(int y=0;y<height;++y)for(int x=0;x<width;++x){const float* row=buffer.buffer.data()+(size_t(height-1-y)*width+x)*bp.pass_stride+out;std::memcpy(rgba.data()+(size_t(y)*width+x)*4,row,4*sizeof(float));}
  if(!job.pass.Update(0,0,width,height,rgba))throw std::runtime_error("Denoised frame bounds");job.samples=1;job.generation=1;job.final_written=true;trace_timing("net_denoise_done",revision);
 }catch(const std::exception& e){job.fail(e.what(),job.cancel?9:7);if(job.session&&job.session->device->have_error()){job.device_failed=true;cinecycles::worker::FaultLog().DeviceError(job.session->device->error_message());if(job.error.empty()||job.error_code==9){job.error=job.session->device->error_message();job.error_code=7;}}}
 if(job.session){job.session.reset();trace_timing("denoise_session_destroyed",revision);}
 cinecycles::worker::FaultLog().After();
}
