// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "../../shared/rgba.h"
#include "exr_tag.h"
namespace cinecycles::image_output {
using namespace cinema;
// Input is associated Float32, already in the requested output color space.
// SDK AddChannel's explicit straight flag owns the encoder association contract.
inline maxon::Result<void> Save(const Float32* rgba,Int32 w,Int32 h,const Filename& file,
 Int32 format,Int32 depth,Bool alpha,Bool straight,const maxon::ColorProfile& profile,BaseThread* thread,
 Bool* profileAttached=nullptr) {
 iferr_scope;
 if(!rgba||w<1||h<1||Int64(w)*h>16777216 ||
    !((format==FILTER_PNG&&(depth==8||depth==16)) || (format==FILTER_EXR&&(depth==16||depth==32))))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Unsupported image extent, format or depth."_s);
 // A display/view transform is a processor, not the color space of baked pixels.
 // Passing it as IMAGE profile lets downstream color conversion undo the view.
 if(profile && profile.IsOcioDisplayViewTransform())
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Baked output requires its display color-space profile, not an OCIO view transform."_s);
 AutoAlloc<BaseBitmap> bitmap;
 if(!bitmap||bitmap->Init(w,h,96)!=IMAGERESULT::OK)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 BaseBitmap* coverage=alpha?bitmap->AddChannel(true,straight):nullptr;
 // Refuse an SDK/platform fallback that would quantize coverage before encoding.
 if(alpha&&(!coverage||coverage->GetBt()!=32))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"SDK did not allocate Float32 alpha. No lower-precision file was written."_s);
 // A profile the encoder cannot embed (e.g. an OCIO-only space) is metadata, not
 // pixels: write the file without it and let the caller report the fact.
 if(profileAttached)*profileAttached=false;
 if(profile) { AutoAlloc<ColorProfile> cp(ColorProfile::Alloc(profile));
  if(cp&&bitmap->SetColorProfile(cp)&&profileAttached)*profileAttached=true; }
 maxon::BaseArray<Float32> rgb,a;rgb.Resize(Int(w)*3) iferr_return;a.Resize(w) iferr_return;
 for(Int32 y=0;y<h;++y) {
  if(thread&&thread->TestBreak())return maxon::OperationCancelledError(MAXON_SOURCE_LOCATION);
  for(Int32 x=0;x<w;++x) {
   const auto* p=rgba+(Int(y)*w+x)*4;
   if(!cinecycles::rgba::ValidAlpha(p[3]))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid alpha in output frame."_s);
   a[x]=p[3];const Float factor=straight?cinecycles::rgba::InverseAlpha(p[3]):1;
   for(Int32 c=0;c<3;++c){const Float value=Float(p[c])*factor;
    if(!(value>=-3.402823466e38 && value<=3.402823466e38))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Non-finite/out-of-range RGB at the encoder boundary."_s);
    rgb[Int(x)*3+c]=Float32(value);
   }
  }
  if(!bitmap->SetPixelCnt(0,y,w,reinterpret_cast<UChar*>(rgb.GetFirst()),12,COLORMODE::RGBf,PIXELCNT::NONE) ||
     (alpha&&!coverage->SetPixelCnt(0,y,w,reinterpret_cast<UChar*>(a.GetFirst()),4,COLORMODE::GRAYf,PIXELCNT::NONE)))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot transfer Float32 output pixels."_s);
 }
 if(thread&&thread->TestBreak())return maxon::OperationCancelledError(MAXON_SOURCE_LOCATION);
 SAVEBIT bits=alpha?SAVEBIT::ALPHA:SAVEBIT::NONE;
 if(depth==16)bits|=SAVEBIT::USE16BITCHANNELS;if(depth==32)bits|=SAVEBIT::USE32BITCHANNELS;
 if(bitmap->Save(file,format,nullptr,bits)!=IMAGERESULT::OK)
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cinema image encoder failed."_s);
 return maxon::OK;
}
// One float per pixel (e.g. Z-depth), finite values of any range; EXR32 keeps them exact.
inline maxon::Result<void> SaveGray(const Float32* plane,Int32 w,Int32 h,const Filename& file,Int32 format,Int32 depth,BaseThread* thread) {
 iferr_scope;
 if(!plane||w<1||h<1)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Missing single-channel image."_s);
 MultipassBitmap* bitmap=MultipassBitmap::Alloc(w,h,COLORMODE::GRAYf);
 if(!bitmap)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 finally {MultipassBitmap::Free(bitmap);};
 maxon::BaseArray<Float32> line;line.Resize(w) iferr_return;
 for(Int32 y=0;y<h;++y){
  if(thread&&thread->TestBreak())return maxon::OperationCancelledError(MAXON_SOURCE_LOCATION);
  for(Int32 x=0;x<w;++x){const Float32 v=plane[Int(y)*w+x];line[x]=(v>=-3.0e38f&&v<=3.0e38f)?v:0.0f;}
  if(!bitmap->SetPixelCnt(0,y,w,reinterpret_cast<UChar*>(line.GetFirst()),4,COLORMODE::GRAYf,PIXELCNT::NONE))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot transfer Float32 single-channel image."_s);
 }
 SAVEBIT bits=SAVEBIT::GREYSCALE;if(depth==16)bits|=SAVEBIT::USE16BITCHANNELS;if(depth==32)bits|=SAVEBIT::USE32BITCHANNELS;
 if(bitmap->Save(file,format,nullptr,bits)!=IMAGERESULT::OK)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Single-channel encoder failed."_s);
 return maxon::OK;
}
inline maxon::Result<void> SaveAlpha(const Float32* rgba,Int32 w,Int32 h,const Filename& file,Int32 format,Int32 depth,BaseThread* thread) {
 iferr_scope;
 if(!rgba||w<1||h<1)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Missing alpha image."_s);
 MultipassBitmap* bitmap=MultipassBitmap::Alloc(w,h,COLORMODE::GRAYf);
 if(!bitmap)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 finally {MultipassBitmap::Free(bitmap);};
 maxon::BaseArray<Float32> line;line.Resize(w) iferr_return;
 for(Int32 y=0;y<h;++y){
  if(thread&&thread->TestBreak())return maxon::OperationCancelledError(MAXON_SOURCE_LOCATION);
  for(Int32 x=0;x<w;++x){const auto a=rgba[(Int(y)*w+x)*4+3];
   if(!cinecycles::rgba::ValidAlpha(a))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid separate alpha."_s);line[x]=a;}
  if(!bitmap->SetPixelCnt(0,y,w,reinterpret_cast<UChar*>(line.GetFirst()),4,COLORMODE::GRAYf,PIXELCNT::NONE))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot transfer separate Float32 alpha."_s);
 }
 SAVEBIT bits=SAVEBIT::GREYSCALE;if(depth==16)bits|=SAVEBIT::USE16BITCHANNELS;if(depth==32)bits|=SAVEBIT::USE32BITCHANNELS;
 if(thread&&thread->TestBreak())return maxon::OperationCancelledError(MAXON_SOURCE_LOCATION);
 if(bitmap->Save(file,format,nullptr,bits)!=IMAGERESULT::OK)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Separate alpha encoder failed."_s);
 return maxon::OK;
}
}
