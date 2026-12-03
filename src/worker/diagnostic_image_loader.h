// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene/image_oiio.h"
#include "shared/worker_diagnostics.h"
#include <functional>
#include <mutex>
#include <set>
namespace cinecycles::worker
{
// Public Cycles loader remains responsible for decoding/cache/color. This adapter
// only observes its return values, including lazy tile reads; no probe/bake/I/O.
class DiagnosticImageLoader final : public ccl::OIIOImageLoader
{
 std::function<void(unsigned,const std::string&)> report_;
 std::mutex state_mutex_;
 std::set<std::string> failed_;
 bool overflow_=false;
 void observe(bool ok,const std::string& stage)
 {
  std::lock_guard<std::mutex> lock(state_mutex_);
  if(!ok && !failed_.count(stage))
  {
   if(failed_.size()<4096){failed_.insert(stage);report_(diagnostic::Warning,stage+" failed: "+original_filepath_);}
   else if(!overflow_){overflow_=true;report_(diagnostic::Warning,"Additional image tile failures omitted: "+original_filepath_);}
  }
  else if(ok && failed_.erase(stage) && failed_.empty() && !overflow_)
   report_(diagnostic::Restored,stage+" restored; no remaining observed failures: "+original_filepath_);
 }
public:
 DiagnosticImageLoader(const std::string& file,std::function<void(unsigned,const std::string&)> report)
  :ccl::OIIOImageLoader(file),report_(std::move(report)) {}
 bool load_metadata(ccl::ImageMetaData& metadata,const ccl::ImageLoaderParams& params,ccl::Progress& progress) override
 {const bool ok=ccl::OIIOImageLoader::load_metadata(metadata,params,progress);observe(ok,"metadata");return ok;}
 bool load_pixels(const ccl::ImageMetaData& metadata,void *pixels) override
 {const bool ok=ccl::OIIOImageLoader::load_pixels(metadata,pixels);observe(ok,"pixels");return ok;}
 bool load_pixels_tile(const ccl::ImageMetaData& metadata,int level,int64_t x,int64_t y,int64_t w,int64_t h,
  int64_t xs,int64_t ys,int64_t padding,ccl::ExtensionType extension,uint8_t *pixels) override
 {
  const bool ok=ccl::OIIOImageLoader::load_pixels_tile(metadata,level,x,y,w,h,xs,ys,padding,extension,pixels);
  observe(ok,"tile pixels mip="+std::to_string(level)+" x="+std::to_string(x)+" y="+std::to_string(y));return ok;
 }
};
}
