// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Owned presentation snapshots. Public Maxon OCIO/ICC processors; no tone curves,
// scene/graph reads, SDK bitmaps or file access on the preparation thread.
#include "c4d.h"
#include "../../shared/rgba.h"
#include "feedback.h"
#include "ddoc.h"
#include "c4d_shader.h"
#include "maxon/gfx_image_colorprofile.h"
#include "maxon/gfx_image_colorspaces.h"
#include "maxon/gfx_image_pixelformats.h"
#include "maxon/parallelfor.h"
namespace cinecycles {
namespace presentation {
using namespace cinema;
constexpr Int32 Group=3900, DisplayEnabled=3901, ToneEnabled=3902, DisplayName=3903,
 ViewName=3904, ConfigFile=3905, Exposure=3906, Gamma=3907, Saturation=3908, Info=3909, CorrectionsEnabled=3910,
 ConfigSource=3911, // 0 document, 1 Cinema 4D / Redshift, 2 Blender, 3 custom; absent = Cinema (default)
 // Per-stage switches inside the Corrections block (each ANDed with CorrectionsEnabled).
 ExposureEnabled=3912, GammaEnabled=3913, SaturationEnabled=3914, ConfigFileName=3915, ConfigBrowse=3916,
 DocumentSettings=3917, // button: open Project Settings > Color Management (OCIO config = Document)
 // Processing chain as a column: one read-only row per stage (StageRows .. StageRows+kStageCount-1).
 ProcessingGroup=3918, StageRows=3920,
 ViewPrecision=3919; // 0 Fast (65^3 LUT, the default), 1 Exact (OCIO converter per pixel)
constexpr Int32 kStageCount=6;
constexpr Int32 PrecisionFast=0,PrecisionExact=1;
struct Options {
 Bool display=true, tone=true, corrections=true;
 Bool exact=false; // View Precision: true = no LUT, the exact converter
 String displayName, viewName;
 Filename config;
 Float exposure=0, gamma=1, saturation=1;
 Bool exposureOn=true, gammaOn=true, saturationOn=true;
 Bool operator==(const Options& b) const {
  return exposureOn==b.exposureOn && gammaOn==b.gammaOn && saturationOn==b.saturationOn && display==b.display && tone==b.tone && corrections==b.corrections && displayName==b.displayName && viewName==b.viewName &&
   config==b.config && exposure==b.exposure && gamma==b.gamma && saturation==b.saturation && exact==b.exact;
 }
};
// OCIO configs offered by the Config source menu (paths, so documents stay plain data).
// Cinema 4D / Redshift: the ACES config installed with Cinema (Redshift/res/core/Data/
// OCIO/config.ocio; sRGB / ACES 1.0 SDR-video), referenced in place, never copied.
// GeGetStartupPath is the install folder (checked on macOS 2027); the resource folder is
// a second route. Both are walked up a few levels. Empty when not installed.
inline Filename CinemaConfig() {
 const Filename starts[]={GeGetStartupPath(),GeGetC4DPath(C4D_PATH_RESOURCE)};
 for(const Filename& start:starts) {
  Filename folder=start;
  for(Int32 level=0;level<6 && folder.IsPopulated();++level) {
   const Filename config=folder+"Redshift"_s+"res"_s+"core"_s+"Data"_s+"OCIO"_s+"config.ocio"_s;
   if(GeFExist(config))return config;
   folder=folder.GetDirectory();
  }
 }
 return Filename();
}
// Bundled Blender config: Standard, AgX, Filmic, False Color, ACES ...
inline Filename BlenderConfig() {return GeGetPluginPath()+"res"_s+"ocio"_s+"blender"_s+"config.ocio"_s;}
// New Cyclex Render Settings (and settings that never chose a source) use the C4D / Redshift
// ACES config installed with Cinema, so IPR and Picture Viewer match. Without that config
// (Redshift not installed) the default falls back to the document's colour management.
inline Options Defaults() {Options o;o.config=CinemaConfig();return o;}
inline Bool Valid(const Options& o) {
 return o.exposure>=-20 && o.exposure<=20 && o.gamma>=.1 && o.gamma<=4 && o.saturation>=0 && o.saturation<=2;
}
inline Bool SameProfile(const Options& a,const Options& b) {
 return a.display==b.display && a.tone==b.tone && a.config==b.config && a.displayName==b.displayName && a.viewName==b.viewName && a.exact==b.exact;
}
inline Bool HasSettings(const BaseContainer& bc) {
 for(Int32 id=DisplayEnabled;id<=CorrectionsEnabled;++id)if(id!=Info && bc.GetDataPointer(id))return true;
 return false;
}
inline UInt64 DocumentStamp(BaseDocument* doc) {
 if(!doc)return 0;
 maxon::CString render,display,view,thumbnail;doc->GetActiveOcioColorSpacesNames(render,display,view,thumbnail);
 UInt64 stamp=UInt64(doc->GetDataInstanceRef().GetInt32(DOCUMENT_COLOR_MANAGEMENT));
 for(const auto* name:{&render,&display,&view})stamp=(stamp*1099511628211ull)^UInt64(name->GetHashCode());
 return stamp^UInt64(doc->GetOcioConfigPath().GetString().GetHashCode());
}
// Config source shown in the Render Settings menu (same values as ConfigSource).
inline Int32 SourceOf(const BaseContainer& bc) {
 const Int32 source=bc.GetInt32(ConfigSource,-1);
 if(source>=0)return source;
 if(bc.GetFilename(ConfigFile).IsPopulated())return 3;
 return Defaults().config.IsPopulated()?1:0;
}
inline Options Read(const BaseContainer* bc) {
 Options o; if(!bc)return Defaults(); // no Cyclex settings yet: same defaults as new Render Settings
 o.display=bc->GetBool(DisplayEnabled,true);o.tone=bc->GetBool(ToneEnabled,true);o.corrections=bc->GetBool(CorrectionsEnabled,true);
 o.displayName=bc->GetString(DisplayName);o.viewName=bc->GetString(ViewName);o.config=bc->GetFilename(ConfigFile);
 // Settings saved before ConfigSource existed (or never set) with no file: Defaults
 // (C4D / Redshift ACES when installed, otherwise Document).
 // Bundled sources are re-resolved to this machine's plugin folder, so a scene saved on
 // Windows opens on macOS (and back) with the same Look.
 const Int32 source=bc->GetInt32(ConfigSource,-1);
 if(source==1)o.config=CinemaConfig();
 else if(source==2)o.config=BlenderConfig();
 else if(source==0)o.config=Filename(); // Document: a leftover custom path must not apply
 else if(source<0 && !o.config.IsPopulated())o.config=Defaults().config;
 o.exposure=bc->GetFloat(Exposure,0);o.gamma=bc->GetFloat(Gamma,1);o.saturation=bc->GetFloat(Saturation,1);
 o.exposureOn=bc->GetBool(ExposureEnabled,true);o.gammaOn=bc->GetBool(GammaEnabled,true);o.saturationOn=bc->GetBool(SaturationEnabled,true);
 o.exact=bc->GetInt32(ViewPrecision,PrecisionFast)==PrecisionExact;return o;
}
inline void Write(BaseContainer& bc,const Options& o) {
 bc.SetBool(DisplayEnabled,o.display);bc.SetBool(ToneEnabled,o.tone);bc.SetBool(CorrectionsEnabled,o.corrections);
 bc.SetString(DisplayName,o.displayName);bc.SetString(ViewName,o.viewName);bc.SetFilename(ConfigFile,o.config);
 bc.SetInt32(ConfigSource,!o.config.IsPopulated()?0:o.config==CinemaConfig()?1:o.config==BlenderConfig()?2:3);
 bc.SetFloat(Exposure,o.exposure);bc.SetFloat(Gamma,o.gamma);bc.SetFloat(Saturation,o.saturation);
 bc.SetBool(ExposureEnabled,o.exposureOn);bc.SetBool(GammaEnabled,o.gammaOn);bc.SetBool(SaturationEnabled,o.saturationOn);
 bc.SetInt32(ViewPrecision,o.exact?PrecisionExact:PrecisionFast);
}
inline maxon::Result<void> Configure(BaseDocument* source,const Options& o,BaseDocument* scratch) {
 iferr_scope;
 if(!source || !scratch)return maxon::NullptrError(MAXON_SOURCE_LOCATION,"Missing color document."_s);
 BaseDocument::CopyLinearWorkflow(source,scratch,false);scratch->UpdateOcioColorSpaces();
 if(o.config.IsPopulated()) {
  if(!scratch->SetParameter(ConstDescIDLevel(DOCUMENT_COLOR_MANAGEMENT),GeData(Int32(DOCUMENT_COLOR_MANAGEMENT_OCIO)),DESCFLAGS_SET::NONE))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot enable OCIO on the color-only document."_s);
  GeData previous;
  if(!scratch->GetParameter(ConstDescIDLevel(DOCUMENT_OCIO_CONFIG),previous,DESCFLAGS_GET::NONE))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot read the native OCIO config parameter."_s);
  if(previous.GetType()!=DA_STRING && previous.GetType()!=DA_FILENAME)
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Unsupported native OCIO config datatype: ")+String::IntToString(previous.GetType()));
  const GeData configValue=previous.GetType()==DA_STRING?GeData(o.config.GetString()):GeData(o.config);
  if(!scratch->SetParameter(ConstDescIDLevel(DOCUMENT_OCIO_CONFIG),configValue,DESCFLAGS_SET::NONE))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot apply OCIO config to the color-only document."_s);
  scratch->UpdateOcioColorSpaces();
  // The copied document still names its own render space/display/view (Cinema's default
  // config: ACEScg / sRGB / ACES 2.0 SDR-video). A config that lacks those names (the
  // bundled ACES config calls the display "sRGB - Display") then offers no views and
  // no OCIO converter. Fall back to the config's own first entry for each name that does
  // not exist in it; explicitly chosen display/view names are applied further below.
  {
   const Int32 categories[]={DOCUMENT_OCIO_RENDER_COLORSPACE,DOCUMENT_OCIO_DISPLAY_COLORSPACE,DOCUMENT_OCIO_VIEW_TRANSFORM};
   for(Int32 category:categories) {
    maxon::CString renderName,displayName,viewName,thumbnailName;
    scratch->GetActiveOcioColorSpacesNames(renderName,displayName,viewName,thumbnailName);
    const maxon::CString& active=category==DOCUMENT_OCIO_RENDER_COLORSPACE?renderName:category==DOCUMENT_OCIO_DISPLAY_COLORSPACE?displayName:viewName;
    if(scratch->GetColorSpaceIdFromName(category,active)!=NOTOK)continue;
    if(scratch->SetParameter(DescID::Create(DescLevel(category)),GeData(Int32(0)),DESCFLAGS_SET::NONE))scratch->UpdateOcioColorSpaces();
   }
  }
  if(!scratch->GetColorConverter()->IsOcioConverter()) {
   // The default config must never stop rendering: if this Cinema cannot load it, keep
   // the document's own colour management. A config the user picked still fails loudly.
   if(!(o.config==CinemaConfig()))
    return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"The selected OCIO config could not be loaded."_s);
   BaseDocument::CopyLinearWorkflow(source,scratch,false);scratch->UpdateOcioColorSpaces();
   FeedbackDeferred(FeedbackLevel::Warning,"color.fallback"_s,String("Cinema 4D / Redshift OCIO config was not loaded (")+o.config.GetString()+
    String("); this view uses the document colour management instead (")+
    String(scratch->GetDataInstanceRef().GetInt32(DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO?"OCIO":"Basic")+String(")."));
  }
 }
 if(scratch->GetDataInstanceRef().GetInt32(DOCUMENT_COLOR_MANAGEMENT)!=DOCUMENT_COLOR_MANAGEMENT_OCIO) {
  if(o.displayName.IsPopulated() || o.viewName.IsPopulated())
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Choose an OCIO config before selecting a display/view."_s);
  return maxon::OK;
 }
 // The public API returns a non-null dummy converter on an invalid config.
 // Detect that documented fallback instead of advertising an OCIO view as ready.
 if(!scratch->GetColorConverter()->IsOcioConverter())
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Document OCIO configuration is unavailable; no display/view substitution was made."_s);
 for(Int32 category:{DOCUMENT_OCIO_DISPLAY_COLORSPACE,DOCUMENT_OCIO_VIEW_TRANSFORM}) {
  const String& name=category==DOCUMENT_OCIO_DISPLAY_COLORSPACE?o.displayName:o.viewName;
  if(name.IsEmpty())continue;
  const Int32 index=scratch->GetColorSpaceIdFromName(category,maxon::CString(name));
  if(index==NOTOK) {
   // A stored name from another config (settings saved before the config changed, or a
   // scene from another machine): use this config's default entry and say so, instead of
   // failing every frame.
   FeedbackDeferred(FeedbackLevel::Warning,"color.missing_name"_s,String("OCIO ")+String(category==DOCUMENT_OCIO_DISPLAY_COLORSPACE?"display":"view")+
    String(" \"")+name+String("\" is not in the selected config; its default is used. Choose a display/view again to store a valid one."));
   continue;
  }
  if(!scratch->SetParameter(DescID::Create(DescLevel(category)),GeData(index),DESCFLAGS_SET::NONE))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Unavailable OCIO display/view: ")+name);
  scratch->UpdateOcioColorSpaces();
 }
 return maxon::OK;
}
struct Reference {
 Int32 width=0,height=0;
 maxon::BaseArray<Float32> rgba; // decoded sRGB display image, straight alpha
};
// The OCIO view (ACES 2.0 especially) costs ~80 ns/pixel on the CPU: a full-resolution IPR
// frame spent ~165 ms in Convert. The view is baked once per profile into a 65^3 cube over a
// log2 shaper (-8..+12 stops) and applied with tetrahedral interpolation (~5 ns/pixel). The
// cube is checked against the exact converter on build; above kLutTolerance it is dropped
// and Convert stays in use. File output (Save Here) keeps the exact converter.
struct DisplayLut {
 static constexpr Int32 kSize=65;
 static constexpr Float32 kLow=-8.f,kHigh=12.f,kOffset=1.f/256.f;
 // Acceptance: at most 0.5% of probes off by more than 1/255, none by more than 8/255.
 // View transforms have creases (gamut clamps, hue-dependent modifiers) that any cube rounds:
 // ACES 1.0 SDR-video measured 6.4/255 max on a single saturated probe, 0.37% above 1/255.
 static constexpr Float32 kLutTolerance=8.f/255.f,kLutStep=1.f/255.f,kLutStepShare=.005f;
 maxon::BaseArray<Float32> cube; // kSize^3 RGB, red fastest
 Float32 maxError=0,stepShare=0; // stepShare: share of probes above kLutStep
 Bool Acceptable() const {return maxError<=kLutTolerance && stepShare<=kLutStepShare;}
 static Float32 Shape(Float32 v) { // linear -> lattice coordinate 0..kSize-1
  const Float32 t=(Ln(Max(v,0.f)+kOffset)*1.44269504f-kLow)/(kHigh-kLow); // log2
  return ClampValue(t,0.f,1.f)*Float32(kSize-1);
 }
 static Float32 Unshape(Int32 i) {
  return Float32(Pow(2.0,Float(kLow)+(Float(kHigh)-Float(kLow))*Float(i)/Float(kSize-1)))-kOffset;
 }
 void Apply(const Vector32* in,Vector32* out,Int count) const {
  const Float32* c=cube.GetFirst();
  constexpr Int s1=3,s2=Int(kSize)*3,s3=Int(kSize)*kSize*3;
  for(Int i=0;i<count;++i) {
   const Float32 fr=Shape(in[i].x),fg=Shape(in[i].y),fb=Shape(in[i].z);
   const Int32 r=Min(Int32(fr),kSize-2),g=Min(Int32(fg),kSize-2),b=Min(Int32(fb),kSize-2);
   const Float32 dr=fr-Float32(r),dg=fg-Float32(g),db=fb-Float32(b);
   const Float32* p0=c+Int(b)*s3+Int(g)*s2+Int(r)*s1;
   const Float32* p7=p0+s1+s2+s3;
   const Float32 *pa,*pb;Float32 w0,wa,wb,w7;
   // Tetrahedral: walk the cube diagonal through the two vertices of the largest deltas.
   if(dr>=dg){
    if(dg>=db){pa=p0+s1;pb=p0+s1+s2;w0=1-dr;wa=dr-dg;wb=dg-db;w7=db;}
    else if(dr>=db){pa=p0+s1;pb=p0+s1+s3;w0=1-dr;wa=dr-db;wb=db-dg;w7=dg;}
    else{pa=p0+s3;pb=p0+s1+s3;w0=1-db;wa=db-dr;wb=dr-dg;w7=dg;}
   } else {
    if(db>=dg){pa=p0+s3;pb=p0+s2+s3;w0=1-db;wa=db-dg;wb=dg-dr;w7=dr;}
    else if(db>=dr){pa=p0+s2;pb=p0+s2+s3;w0=1-dg;wa=dg-db;wb=db-dr;w7=dr;}
    else{pa=p0+s2;pb=p0+s1+s2;w0=1-dg;wa=dg-dr;wb=dr-db;w7=db;}
   }
   for(Int32 k=0;k<3;++k)out[i][k]=w0*p0[k]+wa*pa[k]+wb*pb[k]+w7*p7[k];
  }
 }
};
// Bakes converter into a cube with its probe statistics; nullptr when the bake itself fails.
inline maxon::StrongRef<DisplayLut> BakeDisplayLut(const maxon::ColorProfileConvert& converter) {
 iferr_scope_handler{return maxon::StrongRef<DisplayLut>();};
 constexpr Int32 n=DisplayLut::kSize;
 maxon::StrongRef<DisplayLut> lut=NewObj(DisplayLut) iferr_return;
 lut->cube.Resize(Int(n)*n*n*3) iferr_return;
 Float32 axis[n];for(Int32 i=0;i<n;++i)axis[i]=DisplayLut::Unshape(i);
 Vector32* cube=reinterpret_cast<Vector32*>(lut->cube.GetFirst());
 // Lattice inputs are written in place, then converted slice by slice (Convert is const, shared).
 for(Int32 b=0;b<n;++b)for(Int32 g=0;g<n;++g)for(Int32 r=0;r<n;++r)cube[(Int(b)*n+g)*n+r]=Vector32(axis[r],axis[g],axis[b]);
 maxon::BaseArray<Vector32> lattice;lattice.Resize(Int(n)*n*n) iferr_return;
 CopyMem(cube,lattice.GetFirst(),Int(n)*n*n*SIZEOF(Vector32));
 maxon::ParallelFor::Dynamic(Int32(0),n,[&](Int32 b)->maxon::Result<void> {
  iferr_scope;
  const Int first=Int(b)*n*n;
  converter.Convert(maxon::ImageConstBuffer(reinterpret_cast<const maxon::Pix*>(lattice.GetFirst()+first),maxon::PixelFormats::RGB::F32()),
   maxon::ImageMutableBuffer(reinterpret_cast<maxon::Pix*>(cube+first),maxon::PixelFormats::RGB::F32()),n*n) iferr_return;
  return maxon::OK;
 }) iferr_return;
 for(Int i=0;i<Int(n)*n*n*3;++i)if(!(lut->cube[i]>-1e30f && lut->cube[i]<1e30f))return maxon::StrongRef<DisplayLut>();
 // Check off-lattice: a deterministic spread of 4096 colours, display-referred error after the SDR clamp.
 constexpr Int32 probes=4096;
 maxon::BaseArray<Vector32> probeData;probeData.Resize(probes*3) iferr_return;
 Vector32 *in=probeData.GetFirst(),*exact=in+probes,*approx=exact+probes;
 UInt32 seed=0x9E3779B9u;
 const auto next=[&seed](){seed=seed*1664525u+1013904223u;return Float32(seed>>8)/Float32(1u<<24);};
 for(Int32 i=0;i<probes;++i) {
  const Float32 level=Float32(Pow(2.0,-8.0+14.0*next())); // 2^-8..2^6, the range that reaches the screen
  in[i]=Vector32(level*next(),level*next(),level*next());
 }
 converter.Convert(maxon::ImageConstBuffer(reinterpret_cast<const maxon::Pix*>(in),maxon::PixelFormats::RGB::F32()),
  maxon::ImageMutableBuffer(reinterpret_cast<maxon::Pix*>(exact),maxon::PixelFormats::RGB::F32()),probes) iferr_return;
 lut->Apply(in,approx,probes);
 Int32 steps=0;
 for(Int32 i=0;i<probes;++i) {
  Float32 worst=0;
  for(Int32 k=0;k<3;++k) {
   const Float32 e=Abs(ClampValue(exact[i][k],0.f,1.f)-ClampValue(approx[i][k],0.f,1.f));
   if(!(e<=worst))worst=e; // NaN lands here and fails the tolerance
  }
  if(!(worst<=lut->maxError))lut->maxError=worst;
  if(!(worst<=DisplayLut::kLutStep))++steps;
 }
 lut->stepShare=Float32(steps)/probes;
 return lut; // the caller applies kLutTolerance and journals maxError
}
struct Snapshot {
 maxon::ColorProfileConvert converter;
 maxon::StrongRef<DisplayLut> lut; // IPR fast path for converter; null = use converter
 Float32 lutError=-1,lutShare=0; // last bake: max probe error (-1 = not baked), share above 1/255 (journal only)
 Bool identity=false; // Output transform OFF: linear->linear, converter not initialized.
 maxon::ColorProfile viewProfile,displayProfile;
 maxon::StrongRef<Reference> reference;
 Float gain=1,gamma=1,saturation=1,imageOpacity=.5,renderOpacity=1,split=.5; // split: wipe x, 0..1
 Bool imageEnabled=true,renderEnabled=true,useAlpha=true;
 Int32 channel=2,position=1,fit=0; // RGB/Alpha/RGBA, >=3: IPR AOV plane channel-3 (mask order); under/over/wipe; cover/contain/stretch
 Bool blackWhite=false; // B/W toggle: Rec.709 luminance of the RGB or RGBA display
 UInt64 generation=0;
 String summary,displayLabel,viewLabel;
 Bool ocio=false;
};
// Which of Exposure / Gamma / Saturation are active, e.g. "Corrections (Exposure, Saturation)".
inline String CorrectionsText(const Options& o) {
 if(!o.corrections)return String("Corrections OFF");
 String list;
 const auto add=[&](Bool on,const char* name){if(on){if(list.IsPopulated())list+=String(", ");list+=String(name);}};
 add(o.exposureOn,"Exposure");add(o.gammaOn,"Gamma");add(o.saturationOn,"Saturation");
 return list.IsEmpty()?String("Corrections (no active stage)"):String("Corrections (")+list+String(")");
}
inline void UpdateAdjustments(Snapshot& s,const Options& o) {
 s.gain=o.corrections&&o.exposureOn?Pow(2.0,o.exposure):1;
 s.gamma=o.corrections&&o.gammaOn?o.gamma:1;s.saturation=o.corrections&&o.saturationOn?o.saturation:1;
 s.summary=String(o.display?"SDR preview | Scene Linear -> ":"Linear preview (screen clamped) | Scene Linear -> ")+
  CorrectionsText(o)+String(" -> ")+
  (o.display && o.tone && s.ocio?s.viewLabel:String("Tonemap OFF"))+String(" -> ")+
  (o.display?s.displayLabel:String("Linear"));
}
inline String SettingsSummary(const Options& o) {
 return String("Scene Linear -> ")+CorrectionsText(o)+
  String(" -> ")+(o.display&&o.tone?String("OCIO view (when available)"):String("Tonemap OFF"))+
  String(" -> ")+(o.display?(o.displayName.IsPopulated()?o.displayName:String("sRGB / document display")):String("Linear"))+
  String(" | RGBA; alpha unchanged. Image layers: preview PNG only.");
}
// Short form for the Processing column: "Exposure, Gamma", "None" or "Off".
inline String CorrectionsList(const Options& o) {
 if(!o.corrections)return String("Off");
 String list;
 const auto add=[&](Bool on,const char* name){if(on){if(list.IsPopulated())list+=String(", ");list+=String(name);}};
 add(o.exposureOn,"Exposure");add(o.gammaOn,"Gamma");add(o.saturationOn,"Saturation");
 return list.IsEmpty()?String("None"):list;
}
// The same chain, one stage per row (Color / Output > Processing).
inline const char* StageName(Int32 index) {
 const char* names[kStageCount]={"Input","Corrections","View","Display","Channels","Layers"};
 return index>=0 && index<kStageCount?names[index]:"";
}
inline String StageText(const Options& o,Int32 index) {
 switch(index) {
  case 0: return String("Scene Linear");
  case 1: return CorrectionsList(o);
  case 2: return o.display&&o.tone?String("OCIO view"):String("Off");
  case 3: return o.display?(o.displayName.IsPopulated()?o.displayName:String("Document display")):String("Linear (off)");
  case 4: return String("RGBA, alpha as is");
  case 5: return String("Preview only");
  default: return String();
 }
}
inline maxon::Result<maxon::StrongRef<Snapshot>> Make(BaseDocument* doc,const Options& o) {
 iferr_scope;
 if(!Valid(o))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid display exposure/gamma/saturation."_s);
 maxon::StrongRef<Snapshot> s=NewObj(Snapshot) iferr_return;
 const auto linear=maxon::ColorSpaces::RGBspace().GetDefaultLinearColorProfile();
 auto target=o.display?maxon::ColorSpaces::RGBspace().GetDefaultNonlinearColorProfile():linear;
 String display="OFF (raw linear)"_s,view="OFF"_s;
 if(o.display) {
  // A disabled output transform must not load/validate an unused OCIO config.
  // Keep the authored options for the next ON, without mutating source settings.
  AutoAlloc<BaseDocument> scratch;
  Configure(doc,o,scratch) iferr_return;
  display="sRGB"_s;view="Standard"_s;
  const Bool ocioActive=scratch->GetDataInstanceRef().GetInt32(DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO;
  if(ocioActive) {
   maxon::ColorProfile render,displayProfile,viewProfile,thumbnail;
   scratch->GetOcioProfiles(render,displayProfile,viewProfile,thumbnail);
   if(!render || !displayProfile || (o.tone && !viewProfile))
    return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"OCIO did not provide the required rendering/display/view profiles."_s);
   target=o.tone?viewProfile:displayProfile;s->displayProfile=displayProfile;s->ocio=true;
   maxon::CString renderName,displayName,viewName,thumbnailName;
   scratch->GetActiveOcioColorSpacesNames(renderName,displayName,viewName,thumbnailName);
   display=String(displayName);view=o.tone?String(viewName):"OFF"_s;
  }
  // Every resolved profile is journaled (repeats collapse to xN), so IPR, Picture Viewer
  // and file output can be compared: which config, OCIO or Basic, display and view.
  const String configText=o.config.IsPopulated()?o.config.GetString():String("document");
  FeedbackDeferred(FeedbackLevel::Info,"color.profile"_s,String("config=")+configText+String(" | colour management=")+String(ocioActive?"OCIO":"Basic")+
   String(" | display=")+display+String(" | view=")+view+String(" | tone=")+String(o.tone?"on":"off")+
   String(" | doc=")+(doc?doc->GetDocumentName().GetString():String("none")));
 }
 if(!s->displayProfile)s->displayProfile=target;
 s->viewProfile=target;
 s->identity=!o.display; // Same-profile ColorProfileConvert fails in Convert; copy instead.
 if(!s->identity) {s->converter=maxon::ColorProfileConvertInterface::Init(maxon::PixelFormats::RGB::F32(),linear,
  maxon::PixelFormats::RGB::F32(),target,maxon::COLORCONVERSIONINTENT::ABSOLUTE_COLORIMETRIC,
  maxon::COLORCONVERSIONFLAGS::NONE) iferr_return;
  // View Precision Exact: no cube, every pixel goes through the converter.
  if(o.exact)FeedbackDeferred(FeedbackLevel::Info,"color.lut"_s,"View Precision Exact: exact OCIO conversion, no LUT"_s);
  else {
   if(const maxon::StrongRef<DisplayLut> lut=BakeDisplayLut(s->converter)) {
    s->lutError=lut->maxError;
    s->lutShare=lut->stepShare;
    if(lut->Acceptable())s->lut=lut;
   }
   const String measured=String("max error ")+String::FloatToString(s->lutError*255.f)+String("/255, ")+
    String::FloatToString(s->lutShare*100.f)+String("% of probes above 1/255");
   FeedbackDeferred(FeedbackLevel::Info,"color.lut"_s,s->lut?String("IPR view baked to 65^3 LUT, ")+measured:
    s->lutError<0?String("IPR view LUT bake failed; exact OCIO conversion is used"):
    String("IPR view LUT rejected (")+measured+String("); exact OCIO conversion is used"));
  }
 }
 s->displayLabel=display;s->viewLabel=view;UpdateAdjustments(*s,o);
 return s;
}
// Scene-linear output: common corrections, no view/display transform. Cycles renders in
// linear Rec.709. rec709 = keep those numbers. Otherwise the OCIO rendering space of the
// config in o.config (empty = the document's): spaceName empty = that config's render
// space (e.g. ACEScg), else the named colour space of that config.
inline maxon::Result<maxon::StrongRef<Snapshot>> MakeSceneLinear(BaseDocument* doc,const Options& o,Bool rec709=false,const String& spaceName=String()) {
 iferr_scope;
 Options linear=o;linear.tone=false;linear.display=false;
 maxon::StrongRef<Snapshot> s=Make(doc,linear) iferr_return;
 s->viewLabel="Scene Linear (no view)"_s;
 if(rec709){s->displayLabel="Linear Rec.709"_s;return s;}
 Options probe=o;probe.display=true;probe.displayName=String();probe.viewName=String();
 AutoAlloc<BaseDocument> scratch;
 Configure(doc,probe,scratch) iferr_return;
 if(scratch->GetDataInstanceRef().GetInt32(DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO) {
  if(spaceName.IsPopulated()) {
   const Int32 index=scratch->GetColorSpaceIdFromName(DOCUMENT_OCIO_RENDER_COLORSPACE,maxon::CString(spaceName));
   if(index==NOTOK || !scratch->SetParameter(DescID::Create(DescLevel(DOCUMENT_OCIO_RENDER_COLORSPACE)),GeData(index),DESCFLAGS_SET::NONE))
    return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Unavailable OCIO colour space: ")+spaceName);
   scratch->UpdateOcioColorSpaces();
  }
  maxon::ColorProfile render,display,view,thumbnail;
  scratch->GetOcioProfiles(render,display,view,thumbnail);
  if(!render)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"OCIO did not provide the rendering-space profile for scene-linear output."_s);
  s->converter=maxon::ColorProfileConvertInterface::Init(maxon::PixelFormats::RGB::F32(),maxon::ColorSpaces::RGBspace().GetDefaultLinearColorProfile(),
   maxon::PixelFormats::RGB::F32(),render,maxon::COLORCONVERSIONINTENT::ABSOLUTE_COLORIMETRIC,maxon::COLORCONVERSIONFLAGS::NONE) iferr_return;
  s->viewProfile=render;s->displayProfile=render;s->ocio=true;s->identity=false;
  maxon::CString renderName,displayName,viewName,thumbnailName;
  scratch->GetActiveOcioColorSpacesNames(renderName,displayName,viewName,thumbnailName);
  s->displayLabel=String(renderName);
 } else s->displayLabel="Linear Rec.709"_s;
 s->viewLabel="Scene Linear (no view)"_s;
 return s;
}
inline maxon::Result<maxon::StrongRef<Reference>> LoadReference(const Filename& file) {
 iferr_scope;
 // Let the SDK loader choose the native bitmap depth; read float scanlines below.
 BaseBitmap* bitmap=nullptr;
 const IMAGERESULT loaded=BaseBitmap::Init(bitmap,file);
 finally {BaseBitmap::Free(bitmap);};
 if(loaded!=IMAGERESULT::OK || !bitmap)
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot decode the reference image."_s);
 const Int32 w=bitmap->GetBw(),h=bitmap->GetBh();
 if(w<1 || h<1 || w>8192 || h>8192 || Int64(w)*h>16777216)
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Reference image exceeds the 16 megapixel / 8192 edge preview limit."_s);
 maxon::StrongRef<Reference> result=NewObj(Reference) iferr_return;
 result->width=w;result->height=h;result->rgba.Resize(Int(w)*h*4) iferr_return;
 const BaseBitmap* alpha=bitmap->GetInternalChannel();
 const auto* embedded=bitmap->GetColorProfile();
 const auto srgb=maxon::ColorSpaces::RGBspace().GetDefaultNonlinearColorProfile();
 const auto inputProfile=embedded && embedded->GetInternalProfile()?embedded->GetInternalProfile():srgb;
 const auto convert=maxon::ColorProfileConvertInterface::Init(maxon::PixelFormats::RGB::F32(),inputProfile,
  maxon::PixelFormats::RGB::F32(),srgb,maxon::COLORCONVERSIONINTENT::ABSOLUTE_COLORIMETRIC,
  maxon::COLORCONVERSIONFLAGS::NONE) iferr_return;
 maxon::BaseArray<Vector32> input,output;input.Resize(w) iferr_return;output.Resize(w) iferr_return;
 maxon::BaseArray<Float32> alphaRow;
 if(alpha){alphaRow.Resize(w) iferr_return;}
 for(Int32 y=0;y<h;++y) {
  bitmap->GetPixelCnt(0,y,w,reinterpret_cast<UChar*>(input.GetFirst()),Int32(sizeof(Vector32)),COLORMODE::RGBf,PIXELCNT::NONE);
  if(alpha)alpha->GetPixelCnt(0,y,w,reinterpret_cast<UChar*>(alphaRow.GetFirst()),Int32(sizeof(Float32)),COLORMODE::GRAYf,PIXELCNT::NONE);
  for(Int32 x=0;x<w;++x) {
   const Float32 a=alpha?alphaRow[x]:1;
   if(!(a>-1e30f && a<1e30f))
    return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Non-finite reference image alpha."_s);
   for(Int32 c=0;c<3;++c)if(!(input[x][c]>-1e30f && input[x][c]<1e30f))
    return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Non-finite reference image color."_s);
   // Alpha is data: no ICC/view conversion and no 8-bit intermediate.
   result->rgba[(Int(y)*w+x)*4+3]=ClampValue(a,Float32(0),Float32(1));
  }
  const maxon::ImageConstBuffer source(reinterpret_cast<const maxon::Pix*>(input.GetFirst()),maxon::PixelFormats::RGB::F32());
  const maxon::ImageMutableBuffer target(reinterpret_cast<maxon::Pix*>(output.GetFirst()),maxon::PixelFormats::RGB::F32());
  convert.Convert(source,target,w) iferr_return;
  for(Int32 x=0;x<w;++x) {
   auto* p=result->rgba.GetFirst()+(Int(y)*w+x)*4;
   p[0]=output[x].x;p[1]=output[x].y;p[2]=output[x].z;
  }
 }
 return result;
}
inline Float32 Unit(Float v) {return Float32(ClampValue(v,Float(0),Float(1)));}
inline void ReferencePixel(const Snapshot& s,Int32 x,Int32 y,Int32 w,Int32 h,Float32* p,Float opacity) {
 p[0]=p[1]=p[2]=p[3]=0;if(!s.imageEnabled || !s.reference)return;
 const auto& r=*s.reference;Float u=(Float(x)+.5)/w,v=(Float(y)+.5)/h;
 if(s.fit!=2) {
  const Float scale=s.fit==0?Max(Float(w)/r.width,Float(h)/r.height):Min(Float(w)/r.width,Float(h)/r.height);
  u=((Float(x)+.5)-(w-r.width*scale)*.5)/(r.width*scale);
  v=((Float(y)+.5)-(h-r.height*scale)*.5)/(r.height*scale);
 }
 if(u<0 || v<0 || u>=1 || v>=1)return;
 const auto* sample=r.rgba.GetFirst()+(Int(Min(r.height-1,Int32(v*r.height)))*r.width+Min(r.width-1,Int32(u*r.width)))*4;
 p[3]=Unit(sample[3]*opacity);for(Int32 c=0;c<3;++c)p[c]=sample[c]*p[3];
}
inline Vector32 AdjustLinear(const Snapshot& s,const Vector32& color) {
 Vector32 c=color*Float32(s.gain);
 if(s.gamma!=1)for(Int32 k=0;k<3;++k)c[k]=Float32((c[k]<0?-1:1)*Pow(Abs(Float(c[k])),1.0/s.gamma));
 if(s.saturation!=1) {
  const Float32 luma=c.x*.2126f+c.y*.7152f+c.z*.0722f;
  for(Int32 k=0;k<3;++k)c[k]=Float32(luma+(c[k]-luma)*s.saturation);
 }
 return c;
}
// Shared linear adjustment stage for RenderView and native Picture Viewer.
// The display conversion is applied later by the preview converter or by Cinema.
inline Vector32 PrepareStraight(const Snapshot& s,const Float32* rgba) {
 const Float inverseAlpha=cinecycles::rgba::InverseAlpha(rgba[3]);
 return AdjustLinear(s,Vector32(Float32(rgba[0]*inverseAlpha),Float32(rgba[1]*inverseAlpha),Float32(rgba[2]*inverseAlpha)));
}
inline Vector32 PrepareAssociated(const Snapshot& s,const Float32* rgba) {
 return PrepareStraight(s,rgba)*rgba[3];
}
// Associated Float32 RGBA is the image; checker and channel inspection are display only.
inline void ComposeRgba(const Snapshot& s,const Vector32& converted,const Float32* raw,Int32 x,Int32 y,Int32 w,Int32 h,Float32* out) {
 // Wipe (position 2): reference at full strength left of the split, render right of it.
 const Bool wipe=s.position==2;
 Float32 image[4];ReferencePixel(s,x,y,w,h,image,wipe?1:s.imageOpacity);
 const Float32 ra=s.renderEnabled?Unit(s.renderOpacity*(s.useAlpha?Unit(raw[3]):1)):0;
 if(wipe) {
  const Int32 edge=Int32(s.split*w+.5);
  if(s.imageEnabled && s.reference && x==edge){out[0]=out[1]=out[2]=out[3]=1;return;} // 1 px divider
  const Bool left=x<edge;
  out[3]=left?image[3]+ra*(1-image[3]):ra;
  for(Int32 k=0;k<3;++k){const Float32 render=Unit(converted[k])*ra;out[k]=left?image[k]+render*(1-image[3]):render;}
  return;
 }
 out[3]=s.position==0?ra+image[3]*(1-ra):image[3]+ra*(1-image[3]);
 for(Int32 k=0;k<3;++k) {
  // Keep the existing SDR presentation clamp before alpha-over.
  const Float32 render=Unit(converted[k])*ra;
  out[k]=s.position==0?render+image[k]*(1-ra):image[k]+render*(1-image[3]);
 }
}
// Display values 0..1 as shown on screen; the viewport IPR draws them without the 8-bit step.
inline Vector32 DisplayColor(const Snapshot& s,const Vector32& converted,const Float32* raw,const Float32* rgba,Int32 x,Int32 y) {
 if(s.channel==1)return Vector32(Unit(raw[3]));
 Vector32 c=converted;
 // RGB shows the composite too while a reference is visible, so references work in every mode.
 if(s.channel==0 && s.imageEnabled && s.reference)for(Int32 k=0;k<3;++k)c[k]=rgba[k];
 if(s.channel==2) { // RGBA composite; AOV planes (channel>=3) are shown opaque like RGB
  const Float32 checker=((x/12+y/12)&1)? .18f:.25f;
  for(Int32 k=0;k<3;++k)c[k]=rgba[k]+checker*(1-rgba[3]);
 }
 if(s.blackWhite)c=Vector32(c.x*.2126f+c.y*.7152f+c.z*.0722f);
 for(Int32 k=0;k<3;++k)c[k]=Unit(c[k]);
 return c;
}
inline void DisplayPixel(const Snapshot& s,const Vector32& converted,const Float32* raw,const Float32* rgba,Int32 x,Int32 y,UChar* out) {
 const Vector32 c=DisplayColor(s,converted,raw,rgba,x,y);
 for(Int32 k=0;k<3;++k)out[k]=UChar(c[k]*255+.5f);
}

} // presentation
} // cinecycles
