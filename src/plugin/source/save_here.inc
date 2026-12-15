// SPDX-License-Identifier: GPL-3.0-or-later
// Native VideoPost/description/token/image encoder adapter. No private UI/codecs.
#include "save_here.h"
#include "extra_layout.h"
#include "image_output.h"
#include "ocio_names.h"
#include "../../shared/aov.h"
#include "../../core/worker_client.h"
#include "maxon/utilities/undef_win_macros.h"
#include "lib_token.h"
#include "customgui_filename.h"
#include "feedback.h"
namespace cinecycles::save_here {
namespace {
#if defined(_WIN32)
maxon::Result<void> NativePath(const String& string,wchar_t (&out)[32768]) {
 iferr_scope;maxon::Utf16CharBuffer text;string.GetUtf16(text) iferr_return;
 if(text.GetCount()>=32768)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output path is too long."));
 for(Int i=0;i<text.GetCount();++i){if(text[i]=='$')return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Unresolved output token."));out[i]=wchar_t(text[i]);}
 out[text.GetCount()]=0;return maxon::OK;
}
maxon::Result<void> NativePath(const Filename& file,wchar_t (&out)[32768]){return NativePath(file.GetString(),out);}
// Joins as text: Filename operators drop the folders of a relative path ("./ren/x/0000.exr"
// became <project>/0000.exr). GetFullPathNameW then resolves "." / ".." and slashes.
String JoinPath(const String& base,const String& relative) {
 String joined=base;
 const Int count=joined.GetLength();
 if(count>0&&joined[count-1]!='\\'&&joined[count-1]!='/')joined+=String("\\");
 return joined+relative;
}
maxon::Result<Filename> Canonical(const Filename& file,const Filename& base) {
 iferr_scope;
 wchar_t source[32768]{},path[32768]{};NativePath(file,source) iferr_return;
 if(!(source[0]&&source[1]==':'&&(source[2]=='\\'||source[2]=='/'))&&!(source[0]=='\\'&&source[1]=='\\')) {
  if(!base.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Use an absolute path for an unsaved document."));
  NativePath(JoinPath(base.GetString(),file.GetString()),source) iferr_return;
 }
 const DWORD count=GetFullPathNameW(source,32768,path,nullptr);
 if(!count||count>=32768)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot resolve output path."));
 return Filename(String(reinterpret_cast<const maxon::Utf16Char*>(path)));
}
#else
// UTF-8 POSIX path; tokens must already be resolved, as on Windows.
maxon::Result<void> NativePath(const Filename& file,char (&out)[32768]) {
 const String text=file.GetString();
 Int32 position=0;
 if(text.FindFirst(String("$"),&position))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Unresolved output token."));
 const Int32 size=text.GetCString(out,sizeof(out),STRINGENCODING::UTF8);
 if(size<=0||size>=Int32(sizeof(out))-1)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output path is too long."));
 return maxon::OK;
}
// Lexical normalisation like GetFullPathNameW: resolves "." and "..", no symlink or
// existence check (the output file usually does not exist yet).
maxon::Result<Filename> Canonical(const Filename& file,const Filename& base) {
 iferr_scope;
 char source[32768]{};NativePath(file,source) iferr_return;
 if(source[0]!='/') {
  if(!base.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Use an absolute path for an unsaved document."));
  // Text join, as on Windows: Filename operators drop the folders of a relative path.
  String joined=base.GetString();
  if(joined.GetLength()>0&&joined[joined.GetLength()-1]!='/')joined+=String("/");
  NativePath(Filename(joined+file.GetString()),source) iferr_return;
  if(source[0]!='/')return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot resolve output path."));
 }
 char path[32768]{};Int length=0;
 const char* p=source;
 while(*p) {
  while(*p=='/')++p;
  const char* start=p;while(*p&&*p!='/')++p;
  const Int part=Int(p-start);
  if(!part||(part==1&&start[0]=='.'))continue;
  if(part==2&&start[0]=='.'&&start[1]=='.'){while(length>0&&path[length-1]!='/')--length;if(length>0)--length;continue;}
  if(length+1+part>=Int(sizeof(path)))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output path is too long."));
  path[length++]='/';memcpy(path+length,start,size_t(part));length+=part;
 }
 if(!length)path[length++]='/';
 path[length]=0;
 String text;text.SetCString(path,length,STRINGENCODING::UTF8);
 return Filename(text);
}
#endif
}
// ---- Description (first Render Settings tab "Save Here") -------------------------------
namespace {
Bool AddGroup(Description* desc,Int32 id,const char* name,Int32 parent,Bool opened) {
 BaseContainer group=GetCustomDataTypeDefault(DTYPE_GROUP);group.SetString(DESC_NAME,String(name));
 group.SetInt32(DESC_DEFAULT,opened?1:0);group.SetInt32(DESC_COLUMNS,1);
 return desc->SetParameter(DescID::Create(DescLevel(id,DTYPE_GROUP,0)),group,parent?DescID::Create(DescLevel(parent,DTYPE_GROUP,0)):ConstDescIDLevel(0));
}
Bool AddRow(Description* desc,Int32 group,Int32 id,Int32 type,const String& name,const BaseContainer* cycle=nullptr) {
 BaseContainer p=GetCustomDataTypeDefault(type);p.SetString(DESC_NAME,name);p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
 if(cycle){p.SetContainer(DESC_CYCLE,*cycle);p.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_CYCLE);}
 return desc->SetParameter(DescID::Create(DescLevel(id,type,0)),p,DescID::Create(DescLevel(group,DTYPE_GROUP,0)));
}
// Name entries of a dropdown (kNameBase + index), plus the stored name when this config lacks it.
void AddNames(BaseContainer& cycle,const maxon::BaseArray<String>& list,const String& stored,Bool named) {
 for(Int i=0;i<list.GetCount();++i)cycle.SetString(kNameBase+Int32(i),list[i]);
 if(named&&stored.IsPopulated()&&presentation::IndexOf(list,stored)==NOTOK)cycle.SetString(kMissingName,stored+String(" (missing in this config)"));
}
// Lists of the file's config: displays, the views of the file's display, colour spaces.
presentation::OcioNames ListNames(const BaseContainer& b,BaseDocument* doc) {
 presentation::Options o=ResolveFile(b).options;
 o.display=true;o.config=FileConfigOf(b,presentation::Read(&b).config); // also while the file is scene linear
 return presentation::Names(doc,o);
}
Int32 NameIdOf(Int32 id){return id==FileView?FileViewName:id==FileDisplay?FileDisplayName:LinearSpaceName;}
const maxon::BaseArray<String>& ListOf(const presentation::OcioNames& n,Int32 id){return id==FileView?n.views:id==FileDisplay?n.displays:n.spaces;}
}
Bool IsNameChoice(Int32 id){return id==FileView||id==FileDisplay||id==LinearSpace;}
Bool GetNameChoice(const BaseContainer& b,BaseDocument* doc,Int32 id,GeData& out) {
 const Int32 mode=b.GetInt32(id,0);
 if(mode!=StageNamed){out=GeData(mode);return true;} // StageNamed == SpaceNamed
 const presentation::OcioNames names=ListNames(b,doc);
 const Int32 index=presentation::IndexOf(ListOf(names,id),b.GetString(NameIdOf(id)));
 out=GeData(index==NOTOK?kMissingName:kNameBase+index);return true;
}
void SetNameChoice(BaseContainer& b,BaseDocument* doc,Int32 id,Int32 value) {
 if(value==kMissingName)return; // keep the stored name
 if(value>=kNameBase){
  const presentation::OcioNames names=ListNames(b,doc);
  const auto& list=ListOf(names,id);const Int index=value-kNameBase;
  if(index<list.GetCount()){b.SetInt32(id,StageNamed);b.SetString(NameIdOf(id),list[index]);}
 } else b.SetInt32(id,value);
 // Views belong to a display: a named view the new display lacks falls back to From IPR.
 if(id==FileDisplay&&b.GetInt32(FileView,FromIpr)==StageNamed&&
    presentation::IndexOf(ListNames(b,doc).views,b.GetString(FileViewName))==NOTOK)b.SetInt32(FileView,FromIpr);
}
// Native AOV selection. Cinema Save owns all file/encoder settings.
static Bool BuildAov(Description* desc) {
 const Int32 tab=CC_TAB_AOV;
 if(!AddGroup(desc,tab,"AOV",0,true))return false;
 if(!AddGroup(desc,GroupAovMain,"Output",tab,true))return false;
 {
  BaseContainer mode;mode.SetString(AovEnabled,String("Enabled"));mode.SetString(AovDisabled,String("Disabled"));
  if(!AddRow(desc,GroupAovMain,AovMode,DTYPE_LONG,String("Mode"),&mode))return false;
  if(!AddRow(desc,GroupAovMain,AovSummary,DTYPE_STRING,String("Result")))return false;
 }
 // Connected passes: one compact row each = [on] [Multi-Pass layer name, default = short label].
 {
  const Int32 group=GroupPassBase;
  BaseContainer g=GetCustomDataTypeDefault(DTYPE_GROUP);g.SetString(DESC_NAME,String("Passes (tick = Multi-Pass, name = layer)"));g.SetInt32(DESC_DEFAULT,1);g.SetInt32(DESC_COLUMNS,2);
  if(!desc->SetParameter(DescID::Create(DescLevel(group,DTYPE_GROUP,0)),g,DescID::Create(DescLevel(tab,DTYPE_GROUP,0))))return false;
  for(UInt i=0;i<aov::kCount;++i) {
   if(!aov::Connected(unsigned(i)))continue;
   if(!AddRow(desc,group,PassEnabledId(i),DTYPE_BOOL,PassLabel(i)))return false;
   if(!AddRow(desc,group,PassNameId(i),DTYPE_STRING,String("")))return false;
  }
 }
 // Light Groups: one Combined pass per Light Group name of the Cyclex Light / Object tags.
 if(!AddGroup(desc,GroupAovLightGroups,"Light Groups",tab,true))return false;
 if(!AddRow(desc,GroupAovLightGroups,AovLightGroups,DTYPE_BOOL,String("Light Groups (LG_<name>)")))return false;
 if(!AddRow(desc,GroupAovLightGroups,AovLightRemainder,DTYPE_BOOL,String("Remainder (LG_Remainder)")))return false;
 {
  BaseContainer button=GetCustomDataTypeDefault(DTYPE_BUTTON);button.SetString(DESC_NAME,String("Refresh Multi-Pass Layers"));
  if(!desc->SetParameter(DescID::Create(DescLevel(AovRefreshLayers,DTYPE_BUTTON,0)),button,DescID::Create(DescLevel(GroupAovLightGroups,DTYPE_GROUP,0))))return false;
 }
 // Puzzle Mattes: R/G/B = objects whose Cyclex Object tag Pass Index matches (antialiased, from Cryptomatte).
 {
  BaseContainer g=GetCustomDataTypeDefault(DTYPE_GROUP);g.SetString(DESC_NAME,String("Puzzle Matte (Pass Index, 0 = off)"));
  g.SetInt32(DESC_DEFAULT,1);g.SetInt32(DESC_COLUMNS,4);
  if(!desc->SetParameter(DescID::Create(DescLevel(GroupAovMattes,DTYPE_GROUP,0)),g,DescID::Create(DescLevel(tab,DTYPE_GROUP,0))))return false;
  for(UInt k=0;k<kMatteSlots;++k){
   if(!AddRow(desc,GroupAovMattes,MatteId(k,0),DTYPE_BOOL,MatteName(k)))return false;
   for(UInt c=0;c<3;++c){
    BaseContainer p=GetCustomDataTypeDefault(DTYPE_LONG);p.SetString(DESC_NAME,String(c==0?"R":(c==1?"G":"B")));
    p.SetInt32(DESC_MIN,0);p.SetInt32(DESC_MAX,Int32(extra::kMaxPassId));p.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
    if(!desc->SetParameter(DescID::Create(DescLevel(MatteId(k,1+c),DTYPE_LONG,0)),p,DescID::Create(DescLevel(GroupAovMattes,DTYPE_GROUP,0))))return false;
   }
  }
 }
 // Interpretation of the native Z layer.
 if(!AddGroup(desc,GroupAovZ,"Z options",tab,false))return false;
 {
  BaseContainer cycle;cycle.SetString(DepthAuto,String("Auto range (per frame)"));
  cycle.SetString(DepthNormalized,String("Normalized 0..1 (Min/Max Depth)"));
  cycle.SetString(DepthDistance,String("Distance (cm, OpenEXR)"));
  if(!AddRow(desc,GroupAovZ,AovDepthMode,DTYPE_LONG,String("Depth Mode"),&cycle))return false;
  for(Int32 id:{AovDepthNear,AovDepthFar}){
   BaseContainer range=GetCustomDataTypeDefault(DTYPE_REAL);range.SetString(DESC_NAME,String(id==AovDepthNear?"Minimum Depth":"Maximum Depth"));
   range.SetInt32(DESC_UNIT,DESC_UNIT_METER);range.SetFloat(DESC_MIN,0);range.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
   if(!desc->SetParameter(DescID::Create(DescLevel(id,DTYPE_REAL,0)),range,DescID::Create(DescLevel(GroupAovZ,DTYPE_GROUP,0))))return false;
  }
  if(!AddRow(desc,GroupAovZ,AovDepthInvert,DTYPE_BOOL,String("Invert (near = white)")))return false;
 }
 // Not connected yet (need extra scene export): readonly list.
 if(!AddGroup(desc,GroupAov,"Not connected yet",tab,false))return false;
 for(UInt i=0;i<aov::kCount;++i) {
  if(aov::Connected(unsigned(i)))continue;
  BaseContainer p=GetCustomDataTypeDefault(DTYPE_STATICTEXT);
  p.SetString(DESC_NAME,String("[X] ")+String(aov::catalog[i].name)+String(" — ")+String(aov::catalog[i].requirement));
  if(!desc->SetParameter(DescID::Create(DescLevel(AovNotConnected+Int32(i),DTYPE_STATICTEXT,0)),p,DescID::Create(DescLevel(GroupAov,DTYPE_GROUP,0))))return false;
 }
 return true;
}
Bool BuildDescription(Description* desc,const GeListNode* node) {
 if(!desc)return false;
 if(!AddGroup(desc,CC_TAB_SAVEHERE,"Save Here",0,true))return false;
 const Int32 tab=CC_TAB_SAVEHERE;
 // Filter 1: file
 if(!AddGroup(desc,GroupFile,"File",tab,true))return false;
 if(!AddRow(desc,GroupFile,Save,DTYPE_BOOL,String("Save Here (write a file after the final render)")))return false;
 {
  BaseContainer file=GetCustomDataTypeDefault(DTYPE_FILENAME);file.SetString(DESC_NAME,String("File"));
  file.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);file.SetInt32(DESC_CUSTOMGUI,CUSTOMGUI_FILENAME);
  file.SetBool(FILENAME_TOKENPOPUP,true);file.SetBool(FILENAME_SAVE,true);
  if(!desc->SetParameter(DescID::Create(DescLevel(File,DTYPE_FILENAME,0)),file,DescID::Create(DescLevel(GroupFile,DTYPE_GROUP,0))))return false;
 }
 {
  BaseContainer cycle;cycle.SetString(FILTER_PNG,String("PNG"));cycle.SetString(FILTER_EXR,String("OpenEXR"));
  if(!AddRow(desc,GroupFile,Format,DTYPE_LONG,String("Format"),&cycle))return false;
  BaseContainer bits;bits.SetString(8,String("8 Bit/Channel"));bits.SetString(16,String("16 Bit/Channel"));bits.SetString(32,String("32 Bit Float/Channel"));
  if(!AddRow(desc,GroupFile,Depth,DTYPE_LONG,String("Depth (PNG 8/16, EXR 16/32)"),&bits))return false;
 }
 if(!AddRow(desc,GroupFile,Overwrite,DTYPE_BOOL,String("Overwrite Existing Files")))return false;
 // Filter 2: alpha
 if(!AddGroup(desc,GroupAlpha,"Alpha",tab,true))return false;
 if(!AddRow(desc,GroupAlpha,Alpha,DTYPE_BOOL,String("Alpha Channel (embedded RGBA)")))return false;
 if(!AddRow(desc,GroupAlpha,Straight,DTYPE_BOOL,String("Straight Alpha (PNG; EXR is associated)")))return false;
 if(!AddRow(desc,GroupAlpha,Separate,DTYPE_BOOL,String("Separate Alpha (extra _alpha file)")))return false;
 // Filter 3: colour of the file. Preset fills the fields; the read-only rows say what is written.
 if(!AddGroup(desc,GroupColor,"Color",tab,true))return false;
 {
  BaseContainer preset;
  preset.SetString(PresetAsIpr,String("As IPR (bit-exact)"));
  preset.SetString(PresetPhotoshop,String("Photoshop / Web (PNG 16, display sRGB)"));
  preset.SetString(PresetAfterEffects,String("After Effects (EXR half, linear Rec.709)"));
  preset.SetString(PresetAfterEffectsAces,String("After Effects ACES (EXR half, linear ACEScg)"));
  preset.SetString(PresetNukeAces,String("Nuke ACES (EXR half, linear ACEScg)"));
  preset.SetString(PresetDisplayLinear,String("Display picture, linear light (EXR)"));
  preset.SetString(PresetSceneDocument,String("Scene linear, document render space"));
  preset.SetString(PresetSceneRec709,String("Scene linear, Rec.709 (Cycles native)"));
  preset.SetString(PresetCustom,String("Custom"));
  if(!AddRow(desc,GroupColor,Preset,DTYPE_LONG,String("Preset"),&preset))return false;
  // OCIO names of the file's config (cached; empty without a document or OCIO).
  const BaseContainer* settings=node?&static_cast<const BaseList2D*>(node)->GetDataInstanceRef():nullptr;
  BaseDocument* doc=node?const_cast<BaseDocument*>(node->GetDocument()):nullptr;
  presentation::OcioNames names;
  if(settings&&doc)names=ListNames(*settings,doc);
  BaseContainer config;config.SetString(ConfigFromIpr,String("From IPR"));config.SetString(ConfigDocument,String("Document"));
  config.SetString(ConfigCinema,String("C4D / Redshift (ACES)"));config.SetString(ConfigBlender,String("Blender (AgX, Filmic)"));config.SetString(ConfigCustom,String("Custom File..."));
  if(!AddRow(desc,GroupColor,FileConfig,DTYPE_LONG,String("OCIO Config"),&config))return false;
  {
   BaseContainer file=GetCustomDataTypeDefault(DTYPE_FILENAME);file.SetString(DESC_NAME,String("Config File"));file.SetInt32(DESC_ANIMATE,DESC_ANIMATE_OFF);
   if(!desc->SetParameter(DescID::Create(DescLevel(FileConfigPath,DTYPE_FILENAME,0)),file,DescID::Create(DescLevel(GroupColor,DTYPE_GROUP,0))))return false;
  }
  BaseContainer corrections;corrections.SetString(FromIpr,String("From IPR"));corrections.SetString(StageOff,String("Off (raw render)"));
  if(!AddRow(desc,GroupColor,FileCorrections,DTYPE_LONG,String("Corrections"),&corrections))return false;
  BaseContainer display;display.SetString(FromIpr,String("From IPR"));display.SetString(StageOff,String("Off (scene linear)"));
  AddNames(display,names.displays,settings?settings->GetString(FileDisplayName):String(),settings&&settings->GetInt32(FileDisplay,FromIpr)==StageNamed);
  if(!AddRow(desc,GroupColor,FileDisplay,DTYPE_LONG,String("Display"),&display))return false;
  BaseContainer view;view.SetString(FromIpr,String("From IPR"));view.SetString(StageOff,String("Off (no tone mapping)"));
  AddNames(view,names.views,settings?settings->GetString(FileViewName):String(),settings&&settings->GetInt32(FileView,FromIpr)==StageNamed);
  if(!AddRow(desc,GroupColor,FileView,DTYPE_LONG,String("View Transform"),&view))return false;
  BaseContainer encoding;encoding.SetString(EncodingCurve,String("Display curve (as on screen)"));encoding.SetString(EncodingLinearLight,String("Linear light (EXR)"));
  if(!AddRow(desc,GroupColor,Encoding,DTYPE_LONG,String("Encoding"),&encoding))return false;
  BaseContainer space;space.SetString(SpaceDocument,String("Document render space"));space.SetString(SpaceRec709,String("Rec.709 (Cycles native)"));
  AddNames(space,names.spaces,settings?settings->GetString(LinearSpaceName):String(),settings&&settings->GetInt32(LinearSpace,SpaceDocument)==SpaceNamed);
  if(!AddRow(desc,GroupColor,LinearSpace,DTYPE_LONG,String("Linear Space"),&space))return false;
  BaseContainer precision;precision.SetString(PrecisionSameAsIpr,String("Same as IPR"));precision.SetString(PrecisionExact,String("Exact"));
  if(!AddRow(desc,GroupColor,Precision,DTYPE_LONG,String("Precision"),&precision))return false;
  if(!AddRow(desc,GroupColor,Writes,DTYPE_STRING,String("Writes")))return false;
  if(!AddRow(desc,GroupColor,VsIpr,DTYPE_STRING,String("vs IPR")))return false;
  if(!AddRow(desc,GroupColor,FileTag,DTYPE_STRING,String("File Tag")))return false;
  if(!AddRow(desc,GroupColor,Dither,DTYPE_BOOL,String("[X] Dithering (not connected)")))return false;
  if(!AddRow(desc,GroupColor,PostEffects,DTYPE_BOOL,String("[X] RenderView Post Effects (not connected)")))return false;
 }
 // Filter 4: what Cyclex hands to Cinema (Picture Viewer, Cinema Save, Multi-Pass).
 if(!AddGroup(desc,GroupNative,"Cinema Save (native)",tab,true))return false;
 {
  BaseContainer buffer;buffer.SetString(BufferDocument,String("Document render space"));buffer.SetString(BufferRec709,String("Rec.709 (Cycles native)"));
  if(!AddRow(desc,GroupNative,BufferSpace,DTYPE_LONG,String("Buffer Space"),&buffer))return false;
  BaseContainer corrections;corrections.SetString(FromIpr,String("From IPR"));corrections.SetString(StageOff,String("Off (raw render)"));
  if(!AddRow(desc,GroupNative,NativeCorrections,DTYPE_LONG,String("Corrections"),&corrections))return false;
  if(!AddRow(desc,GroupNative,CinemaWrites,DTYPE_STRING,String("Cinema Save writes")))return false;
  if(!AddRow(desc,GroupNative,VsSaveHere,DTYPE_STRING,String("vs Save Here")))return false;
 }
 return BuildAov(desc);
}
// ---- Read-only colour rows ----------------------------------------------------------------
namespace {
String CorrectionNames(const presentation::Options& o) {
 if(!o.corrections)return String();
 String list;
 const auto add=[&](Bool on,const char* name){if(on){if(list.IsPopulated())list+=String(", ");list+=String(name);}};
 add(o.exposureOn&&o.exposure!=0,"Exposure");add(o.gammaOn&&o.gamma!=1,"Gamma");add(o.saturationOn&&o.saturation!=1,"Saturation");
 return list;
}
// Names of the active OCIO spaces. A config other than the document's is named by its own defaults.
void SpaceNames(BaseDocument* doc,const presentation::Options& o,String& render,String& display,String& view) {
 // Defaults of this config (cached), overridden by explicitly chosen names.
 presentation::Options probe=o;probe.display=true;
 const presentation::OcioNames names=presentation::Names(doc,probe);
 if(names.ocio){render=names.render;display=names.display;view=names.view;}
 else{render=String("Linear Rec.709");display=String("sRGB");view=String("Standard");}
 if(o.displayName.IsPopulated())display=o.displayName;
 if(o.viewName.IsPopulated())view=o.viewName;
}
// Colour space the file's pixels are in (also selects the EXR chromaticities).
String PixelSpace(const FileColor& f,BaseDocument* doc) {
 String render,display,view;SpaceNames(doc,f.options,render,display,view);
 if(!f.scene)return display;
 if(f.rec709)return String("Linear Rec.709");
 return f.spaceName.IsPopulated()?f.spaceName:render;
}
}
String WritesText(const BaseContainer& b,BaseDocument* doc) {
 const FileColor f=ResolveFile(b);const auto& o=f.options;
 String render,display,view;SpaceNames(doc,o,render,display,view);
 const String corrections=CorrectionNames(o);
 String text=String("Cycles Rec.709")+(corrections.IsPopulated()?String(" -> ")+corrections:String());
 if(f.scene)return text+String(" -> ")+PixelSpace(f,doc)+String(" (scene linear, no view)");
 text+=String(" -> ")+render;
 if(o.tone)text+=String(" -> ")+view;
 text+=String(" -> ")+display+(f.linearLight?String(" as linear light"):String(" curve, clamped 0..1"));
 return text+(o.exact?String(" | exact"):String(" | 65^3 LUT"));
}
String VsIprText(const BaseContainer& b) {
 const FileColor f=ResolveFile(b);const auto& o=f.options;const auto ipr=presentation::Read(&b);
 String differs;
 const auto add=[&](const char* what){if(differs.IsPopulated())differs+=String(", ");differs+=String(what);};
 if(f.otherConfig&&!f.scene)add("other OCIO config");
 if(o.corrections!=ipr.corrections)add("Corrections Off");
 if(f.scene!=!ipr.display)add(f.scene?"scene linear (no view/display)":"display on");
 else if(f.scene&&!f.rec709)add("scene linear converted to another space");
 if(!f.scene){
  if(o.displayName!=ipr.displayName)add("other display");
  if(o.tone!=ipr.tone)add(o.tone?"tone mapping on":"tone mapping off");
  else if(o.tone&&o.viewName!=ipr.viewName)add("other view");
  if(f.linearLight)add("linear light");
  if(o.exact!=ipr.exact)add(o.exact?"exact (IPR uses the LUT)":"LUT (IPR is exact)");
 } else if(!ipr.display&&f.rec709)add("not clamped");
 if(differs.IsPopulated())return String("Differs: ")+differs;
 const Bool png8=b.GetInt32(Format,FILTER_PNG)==FILTER_PNG&&b.GetInt32(Depth,16)==8;
 return png8?String("Identical (bit-exact; display overlays not written)"):String("Identical before 8-bit rounding (display overlays not written)");
}
String FileTagText(const BaseContainer& b,BaseDocument* doc) {
 const FileColor f=ResolveFile(b);const String space=PixelSpace(f,doc);
 if(b.GetInt32(Format,FILTER_PNG)==FILTER_EXR){
  const auto primaries=exr_tag::PrimariesFor(space);
  const String values=f.scene?String("scene-linear values"):f.linearLight?String("linear-light values"):String("display-encoded values (EXR has no curve tag)");
  return (primaries==exr_tag::Primaries::None?String("no chromaticities (unknown primaries of ")+space+String(")"):
   String("chromaticities ")+String(exr_tag::Name(primaries))+String(" (")+space+String(")"))+String(", ")+values;
 }
 return String("PNG colour profile: ")+space+(f.scene?String(" (linear values in PNG look dark)"):String());
}
String CinemaWritesText(const BaseContainer& b,BaseDocument* doc) {
 const Bool ocio=doc&&doc->GetDataInstanceRef().GetInt32(DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO;
 String render=String("Linear Rec.709");
 if(ocio&&b.GetInt32(BufferSpace,BufferDocument)==BufferDocument){maxon::CString r,d,v,t;doc->GetActiveOcioColorSpacesNames(r,d,v,t);render=String(r);}
 auto o=presentation::Read(&b);if(b.GetInt32(NativeCorrections,FromIpr)==StageOff)o.corrections=false;
 const String corrections=CorrectionNames(o);
 return String("Scene linear, ")+render+(corrections.IsPopulated()?String(" + ")+corrections:String())+
  String(" | EXR/TIFF float: these numbers; 8/16-bit formats: Cinema applies its view when Bake View Transform is on");
}
String VsSaveHereText(const BaseContainer& b,BaseDocument* doc) {
 if(!b.GetBool(Save,false))return String("Save Here is off");
 const FileColor f=ResolveFile(b);
 if(!f.scene)return String("Different: Save Here writes the display picture, Cinema Save scene-linear numbers");
 const Bool ocio=doc&&doc->GetDataInstanceRef().GetInt32(DOCUMENT_COLOR_MANAGEMENT)==DOCUMENT_COLOR_MANAGEMENT_OCIO;
 const Bool nativeRec709=!ocio||b.GetInt32(BufferSpace,BufferDocument)==BufferRec709;
 const Bool fileRec709=f.rec709||(!ocio&&f.spaceName.IsEmpty());
 const Bool sameSpace=f.rec709||f.spaceName.IsEmpty()?fileRec709==nativeRec709:false;
 // "From IPR" means the IPR's own Corrections switch, on both sides.
 const Bool nativeCorrections=b.GetInt32(NativeCorrections,FromIpr)!=StageOff&&presentation::Read(&b).corrections;
 const Bool sameCorrections=nativeCorrections==f.options.corrections;
 if(sameSpace&&sameCorrections)return String("Same numbers (scene linear, same space and corrections)");
 return String("Different: ")+(sameSpace?String("corrections"):String("colour space"))+(sameSpace||sameCorrections?String():String(" and corrections"));
}
void AfterEdit(BaseContainer& b,Int32 changed) {
 const Int32 preset=b.GetInt32(Preset,PresetAsIpr);
 if(changed==Preset){ApplyPreset(b,preset);return;}
 if(IsPresetField(changed)&&!PresetMatches(b,preset))b.SetInt32(Preset,PresetCustom);
}
String AovChain(const BaseContainer& b,Bool cinemaMultiPass) {
 if(!AovActive(b))return String("AOV is Disabled.");
 const UInt64 mask=MultiPassMask(b);
 if(!mask)return String("AOV is Enabled, but every pass is Off.");
 String names;
 for(UInt i=0;i<aov::kCount;++i)if(mask&(UInt64(1)<<i)){if(names.IsPopulated())names+=String(", ");names+=PassName(b,i);}
 return String("Cinema AOV: ")+names+(cinemaMultiPass?
  String(" | Names and enabled passes sync automatically. File settings: Cinema Save > Multi-Pass Image."):
  String(" | Cinema Multi-Pass is OFF. Enable it in Render Settings > Multi-Pass. File settings: Save > Multi-Pass Image."));
}
Bool Default(const BaseContainer& b,Int32 id,GeData& out) {
 const Int32 pass=PassOf(id);
 if(pass>=0){ // always normalized: stale values of another type never reach the UI
  const Int32 slot=(id-AovPassBase)%4;
  if(slot==3)out=GeData(PassName(b,UInt(pass)));else if(slot==2)out=GeData(PassEnabled(b,UInt(pass)));else return false;
  return true;
 }
 if(b.GetDataPointer(id))return false;
 if(id==AovLightGroups||id==AovLightRemainder){out=GeData(false);return true;}
 {const Int32 matte=MatteOf(id);if(matte>=0){const Int32 slot=(id-AovMatteBase)%4;out=slot?GeData(Int32(matte*3+slot)):GeData(false);return true;}}
 if(id==File){out=GeData(Filename());return true;}
 if(id==Format){out=GeData(Int32(FILTER_PNG));return true;}
 if(id==Depth){out=GeData(Int32(16));return true;}
 if(id==AovCompression||id==AovStorage){out=GeData(Int32(0));return true;}
 // Colour fields: As IPR values; the Cinema buffer follows the document's render space.
 if(id==FileConfigPath){out=GeData(Filename());return true;}
 if(id==Preset||id==FileConfig||id==FileCorrections||id==FileView||id==FileDisplay||id==Encoding||id==LinearSpace||id==Precision||
    id==BufferSpace||id==NativeCorrections){out=GeData(Int32(0));return true;}
 if(id==FileViewName||id==FileDisplayName||id==LinearSpaceName){out=GeData(String());return true;}
 if(id==AovDepthMode){out=GeData(Int32(DepthAuto));return true;}
 if(id==AovMode){out=GeData(AovDisabled);return true;}
 if(id==AovFile){out=GeData(Filename(String("$prj_AOV")));return true;}
 if(id==AovOverwrite||id==AovMultiPart||id==AovAutoCrop){out=GeData(false);return true;}
 if(id==AovDepthNear){out=GeData(Float(0));return true;}
 if(id==AovDepthFar){out=GeData(Float(10000));return true;}
 if(id==Alpha||id==Straight){out=GeData(true);return true;}
 if(id==Save||id==Separate||id==Dither||id==Overwrite||id==PostEffects||id==AovDepthInvert){out=GeData(false);return true;}
 return false;
}
Bool Enabling(const BaseContainer& b,Int32 key) {
 if(key==Writes||key==VsIpr||key==FileTag||key==CinemaWrites||key==VsSaveHere||
    key==AovSummary||key==Dither||key==PostEffects||key==AovMultiPart||key==AovAutoCrop||key==AovCompression||key==AovStorage)return false;
 // Cinema Save (native buffer): independent of Save Here.
 if(key==BufferSpace||key==NativeCorrections)return true;
 // AOV tab: independent of Save Here, gated by its own Mode.
 if(key==AovMode)return true;
 const Bool aovOn=AovActive(b);
 if(key==AovFile||key==AovOverwrite)return false; // retired custom AOV file settings
 {const Int32 pass=PassOf(key);if(pass>=0)return aovOn;}
 if(key==AovLightGroups)return aovOn;
 if(key==AovLightRemainder)return aovOn&&b.GetBool(AovLightGroups,false);
 if(key==AovRefreshLayers)return aovOn&&b.GetBool(AovLightGroups,false);
 {const Int32 matte=MatteOf(key);if(matte>=0)return aovOn&&((key-AovMatteBase)%4==0||b.GetBool(MatteId(UInt(matte),0),false));}
 const Bool zOn=aovOn&&PassOutput(b,0)!=PassOff;
 if(key==AovDepthMode)return zOn;
 if(key==AovDepthNear||key==AovDepthFar)return zOn&&b.GetInt32(AovDepthMode,DepthAuto)==DepthNormalized;
 if(key==AovDepthInvert)return zOn&&b.GetInt32(AovDepthMode,DepthAuto)!=DepthDistance;
 if(key==Save)return true;
 if(!b.GetBool(Save,false))return false;
 // Straight also shapes the RGB file when only Separate Alpha is written.
 if(key==Straight)return (b.GetBool(Alpha,true)||b.GetBool(Separate,false))&&b.GetInt32(Format,FILTER_PNG)!=FILTER_EXR;
 // Colour: As IPR shows its values greyed; other presets stay editable (an edit makes Custom).
 if(key==Preset)return true;
 if(IsPresetField(key)&&key!=Format&&key!=Depth&&key!=BufferSpace) {
  if(b.GetInt32(Preset,PresetAsIpr)==PresetAsIpr)return false;
  const Bool scene=SceneLinear(b,presentation::Read(&b));
  if(key==FileConfigPath)return b.GetInt32(FileConfig,ConfigFromIpr)==ConfigCustom;
  if(key==FileView||key==Precision)return !scene;
  if(key==FileViewName)return !scene&&b.GetInt32(FileView,FromIpr)==StageNamed;
  if(key==FileDisplayName)return b.GetInt32(FileDisplay,FromIpr)==StageNamed;
  if(key==Encoding)return !scene&&b.GetInt32(Format,FILTER_PNG)==FILTER_EXR;
  if(key==LinearSpace)return scene;
  if(key==LinearSpaceName)return scene&&b.GetInt32(LinearSpace,SpaceDocument)==SpaceNamed;
 }
 return true;
}
Bool SyncMultiPass(BaseVideoPost* renderer) {
 BaseDocument* doc=renderer?renderer->GetDocument():nullptr;
 if(!doc)return true; // detached descriptions/clones have no native output list
 // Find this node's owner, including child RenderData; active RenderData can be another preset.
 RenderData* owner=nullptr;
 for(RenderData* rd=doc->GetFirstRenderData();rd&&!owner;) {
  for(BaseVideoPost* vp=rd->GetFirstVideoPost();vp;vp=vp->GetNext())if(vp==renderer){owner=rd;break;}
  if(rd->GetDown())rd=rd->GetDown();
  else{while(rd&&!rd->GetNext())rd=rd->GetUp();if(rd)rd=rd->GetNext();}
 }
 if(!owner)return true;
 const auto& settings=renderer->GetDataInstanceRef();
 const UInt64 mask=MultiPassMask(settings);
 ExtraLayout extraLayout;
 iferr(BuildExtra(settings,doc,extraLayout))return false;
 const Bool extraOn=!extra::Empty(extraLayout.spec);
 MultipassObject* existing[aov::kCount]{};
 MultipassObject* pending[aov::kCount]{};
 finally {for(auto* mp:pending)if(mp){BaseList2D* owned=mp;BaseList2D::Free(owned);}};
 for(MultipassObject* mp=owner->GetFirstMultipass();mp;mp=mp->GetNext()) {
  const auto& b=mp->GetDataInstanceRef();
  if(b.GetInt32(MULTIPASSOBJECT_TYPE)!=VPBUFFER_AOV)continue;
  const Int32 index=b.GetInt32(MULTIPASSOBJECT_AOVBUFFER)-1;
  if(index>=0&&index<Int32(aov::kCount)&&aov::Connected(unsigned(index)))existing[index]=mp;
 }
 for(UInt i=0;i<aov::kCount;++i)if((mask&(UInt64(1)<<i))&&!existing[i]) {
  pending[i]=static_cast<MultipassObject*>(MultipassObject::Alloc(Zmultipass));
  if(!pending[i])return false;
  auto& b=pending[i]->GetDataInstanceRef();
  b.SetInt32(MULTIPASSOBJECT_TYPE,VPBUFFER_AOV);b.SetInt32(MULTIPASSOBJECT_AOVBUFFER,BufferId(i));
  pending[i]->SetName(PassName(settings,i));
 }
 // MSG_DESCRIPTION_POSTSETPARAMETER runs inside Cinema's parameter Undo block.
 // Add native list/flag changes there; do not start a second nested Undo block.
 auto& output=owner->GetDataInstanceRef();
 if((mask||extraOn)&&(!output.GetBool(RDATA_MULTIPASS_ENABLE)||!output.GetBool(RDATA_MULTIPASS_SUFFIX)||!output.GetBool(RDATA_MULTIPASS_USERNAMES))) {
  doc->AddUndo(UNDOTYPE::CHANGE,owner);
  output.SetBool(RDATA_MULTIPASS_ENABLE,true);output.SetBool(RDATA_MULTIPASS_SUFFIX,true);output.SetBool(RDATA_MULTIPASS_USERNAMES,true);
 }
 for(UInt i=0;i<aov::kCount;++i) {
  if(pending[i]){auto* mp=pending[i];owner->InsertMultipass(mp,nullptr);doc->AddUndo(UNDOTYPE::NEWOBJ,mp);pending[i]=nullptr;}
 }
 // Update all matching entries (also handles duplicates created by earlier manual setup).
 for(MultipassObject* mp=owner->GetFirstMultipass();mp;mp=mp->GetNext()) {
  const auto& b=mp->GetDataInstanceRef();
  if(b.GetInt32(MULTIPASSOBJECT_TYPE)!=VPBUFFER_AOV)continue;
  const Int32 index=b.GetInt32(MULTIPASSOBJECT_AOVBUFFER)-1;
  if(index<0||index>=Int32(aov::kCount)||!aov::Connected(unsigned(index)))continue;
  const Bool enabled=(mask&(UInt64(1)<<UInt(index)))!=0;
  const String name=PassName(settings,UInt(index));
  if(mp->GetName()==name&&mp->GetBit(BIT_VPDISABLED)==!enabled)continue;
  doc->AddUndo(UNDOTYPE::CHANGE,mp);
  mp->SetName(name);if(enabled)mp->DelBit(BIT_VPDISABLED);else mp->SetBit(BIT_VPDISABLED);
 }
 // Light Group / Puzzle Matte layers: create missing entries, rename, disable the ones no longer requested.
 for(Int plane=0;plane<extraLayout.buffers.GetCount();++plane) {
  const Int32 buffer=extraLayout.buffers[plane];Bool found=false;
  for(MultipassObject* mp=owner->GetFirstMultipass();mp&&!found;mp=mp->GetNext()) {
   const auto& b=mp->GetDataInstanceRef();
   found=b.GetInt32(MULTIPASSOBJECT_TYPE)==VPBUFFER_AOV&&b.GetInt32(MULTIPASSOBJECT_AOVBUFFER)==buffer;
  }
  if(found)continue;
  auto* mp=static_cast<MultipassObject*>(MultipassObject::Alloc(Zmultipass));
  if(!mp)return false;
  auto& b=mp->GetDataInstanceRef();b.SetInt32(MULTIPASSOBJECT_TYPE,VPBUFFER_AOV);b.SetInt32(MULTIPASSOBJECT_AOVBUFFER,buffer);
  mp->SetName(extraLayout.layers[plane]);owner->InsertMultipass(mp,nullptr);doc->AddUndo(UNDOTYPE::NEWOBJ,mp);
 }
 for(MultipassObject* mp=owner->GetFirstMultipass();mp;mp=mp->GetNext()) {
  const auto& b=mp->GetDataInstanceRef();
  if(b.GetInt32(MULTIPASSOBJECT_TYPE)!=VPBUFFER_AOV)continue;
  const Int32 buffer=b.GetInt32(MULTIPASSOBJECT_AOVBUFFER);
  if(!IsExtraBufferId(buffer))continue;
  Int plane=-1;for(Int i=0;i<extraLayout.buffers.GetCount();++i)if(extraLayout.buffers[i]==buffer){plane=i;break;}
  const Bool enabled=plane>=0;
  const String name=enabled?extraLayout.layers[plane]:mp->GetName();
  if(mp->GetName()==name&&mp->GetBit(BIT_VPDISABLED)==!enabled)continue;
  doc->AddUndo(UNDOTYPE::CHANGE,mp);
  mp->SetName(name);if(enabled)mp->DelBit(BIT_VPDISABLED);else mp->SetBit(BIT_VPDISABLED);
 }
 owner->Message(MSG_UPDATE);EventAdd();return true;
}
maxon::Result<void> Prepare(Job& out,BaseVideoPost* renderer,VideoPostStruct* vps,Bool region) {
 iferr_scope;
 // Optional legacy beauty writer. AOV saving is exclusively owned by Cinema.
 const auto& b=renderer->GetDataInstanceRef();
 Bool beauty=b.GetBool(Save,false);
 // Save Here switched on without a File is a missing setting, not a reason to stop the render
 // (Multi-Pass layers and AOV files still work): report it and write no Save Here file.
 if(beauty&&!b.GetFilename(File).IsPopulated()){
  FeedbackContext context;context.document=vps->doc->GetDocumentName().GetString();
  FeedbackDeferred(FeedbackLevel::Warning,String("save_here.no_file"),String("Save Here is on but File is empty: no Save Here file is written; the render continues. Set File (e.g. ren/$prj) or turn Save Here off."),context);
  beauty=false;
 }
 if(!beauty)return maxon::OK;
 auto* rd=vps->doc->GetActiveRenderData();
 if(vps->net||region)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Save Here currently requires a local full frame; turn it off for Region/Team Render."));
 if(beauty&&(b.GetBool(Dither)||b.GetBool(PostEffects)))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Dithering and RenderView Post Effects are not connected yet."));
 const BaseContainer effective=vps->render->GetRenderData();
 const Int32 frame=vps->time.GetFrame(vps->fps);
 const RenderPathData data(vps->doc,rd,&effective,vps->doc->GetTakeData()?vps->doc->GetTakeData()->GetCurrentTake():nullptr,frame);
 String digits=String::IntToString(frame);
 while(digits.GetLength()<4)digits=String("0")+digits;
 if(beauty) {
  out.format=b.GetInt32(Format,FILTER_PNG);out.depth=b.GetInt32(Depth,16);
  if(!((out.format==FILTER_PNG&&(out.depth==8||out.depth==16))||(out.format==FILTER_EXR&&(out.depth==16||out.depth==32))))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Select PNG8/16 or EXR16/32 explicitly."));
  out.separate=b.GetBool(Separate,false);out.alpha=b.GetBool(Alpha,true);out.straight=StraightFor(b);out.overwrite=b.GetBool(Overwrite,false);
  const Filename authored=b.GetFilename(File);
  if(!authored.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Save Here: File is empty."));
  // Cinema rule: folders are relative to the document and created when missing ("ren/$prj"
  // writes into <project>/ren/). The file name is the resolved name, "_", the frame number
  // (4 digits) and the format extension: "ren/save3/$prj" gives ren/save3/<project>_0001.exr,
  // "beauty/shot" gives beauty/shot_0001.exr. A path ending in a folder ("ren/") gives 0001.exr.
  const Filename converted=FilenameConvertTokens(authored,&data);
  // Split the path text ourselves: Filename::GetDirectory() drops the folder of a relative path
  // ("ren/shot/shot" must stay ren/shot/ + shot_0000.png, relative to the project).
  const auto splitPath=[](const String& text,String& folderText,String& nameText) {
   Int32 cut=-1;
   for(Int32 i=Int32(text.GetLength())-1;i>=0;--i){const UInt32 c=UInt32(text[i]);if(c=='/'||c=='\\'){cut=i;break;}}
   folderText=cut>=0?text.SubStr(0,cut+1):String(); // keeps the trailing separator
   nameText=cut>=0?text.SubStr(cut+1,text.GetLength()-cut-1):text;
  };
  String convertedFolder,convertedName;
  splitPath(converted.GetString(),convertedFolder,convertedName);
  { // A typed extension ("shot.png") is not part of the frame name.
   Int32 dot=-1;for(Int32 i=Int32(convertedName.GetLength())-1;i>0;--i)if(convertedName[i]=='.'){dot=i;break;}
   if(dot>0&&convertedName.GetLength()-dot<=5)convertedName=convertedName.SubStr(0,dot);
  }
  const String prefix=convertedName.IsPopulated()?convertedName+String("_"):String();
  const String fileText=prefix+digits+(out.format==FILTER_PNG?String(".png"):String(".exr"));
  // No folder typed: next to the project. Otherwise the typed folder, absolute or relative to the project.
  const Filename target=convertedFolder.IsPopulated()?Filename(convertedFolder+fileText):vps->doc->GetDocumentPath()+fileText;
  out.file=Canonical(target,vps->doc->GetDocumentPath()) iferr_return;
  if(!GeFExist(out.file.GetDirectory(),true)&&!GeFCreateDirRec(out.file.GetDirectory()))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Save Here: cannot create output folder: ")+out.file.GetDirectory().GetString());
  if(GeFExist(out.file)&&!out.overwrite)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Output exists; enable Overwrite Existing Files explicitly."));
  if(out.separate) {
   out.alphaFile=out.file;out.alphaFile.SetSuffix(String());out.alphaFile.SetFile(out.alphaFile.GetFileString()+(out.format==FILTER_PNG?String("_alpha.png"):String("_alpha.exr")));
   if(GeFExist(out.alphaFile)&&!out.overwrite)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Separate alpha file exists; enable Overwrite explicitly."));
  }
  // Cinema Save / Multi-Pass in the same folder are fine when the names cannot meet. Cinema
  // appends frame digits, separators, pass names and extensions to its name; Save Here writes
  // <name>_<frame>[_alpha].<ext>. A collision needs one name to start with the other.
  for(const Int32 kind:{0,1}) {
   if(!effective.GetBool(kind==0?RDATA_SAVEIMAGE:RDATA_MULTIPASS_SAVEIMAGE))continue;
   if(kind==1&&!effective.GetBool(RDATA_MULTIPASS_ENABLE))continue;
   const auto native=effective.GetFilename(kind==0?RDATA_PATH:RDATA_MULTIPASS_FILENAME);
   const String what=kind==0?String("Cinema Save"):String("Cinema Multi-Pass Save");
   if(!native.IsPopulated())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,what+String(" has no explicit path; cannot exclude an output collision."));
   const auto nativePath=Canonical(FilenameConvertTokens(native,&data),vps->doc->GetDocumentPath()) iferr_return;
   if(nativePath.GetDirectory().GetString().ToLower()!=out.file.GetDirectory().GetString().ToLower())continue;
   String nativeName=nativePath.GetFileString();
   {Int32 dot=-1;for(Int32 i=Int32(nativeName.GetLength())-1;i>0;--i)if(nativeName[i]=='.'){dot=i;break;}
    if(dot>0&&nativeName.GetLength()-dot<=5)nativeName=nativeName.SubStr(0,dot);}
   const String a=nativeName.ToLower(),c=convertedName.ToLower();
   Int32 at=-1;
   const Bool meet=a.IsEmpty()||c.IsEmpty()||(a.FindFirst(c,&at)&&at==0)||(c.FindFirst(a,&at)&&at==0);
   if(meet)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,what+String(" (\"")+nativeName+String("\") and Save Here (\"")+convertedName+
    String("\") write into the same folder and one name starts with the other, so their files can collide: ")+out.file.GetDirectory().GetString()+
    String(". Change one of the names or folders."));
  }
  const FileColor color=ResolveFile(b);
  if(color.scene) {
   out.look=presentation::MakeSceneLinear(vps->doc,color.options,color.rec709,color.spaceName) iferr_return;
  } else {
   // Same Make as the IPR: with the same options (and Fast precision) the same 65^3 cube is baked.
   out.look=presentation::Make(vps->doc,color.options) iferr_return;
  }
  out.beauty=true;
  out.shown=!color.scene&&!color.linearLight;
  out.linearLight=color.linearLight;
  out.tagExr=out.format==FILTER_EXR;
  FeedbackContext context;context.document=vps->doc->GetDocumentName().GetString();
  FeedbackDeferred(FeedbackLevel::Info,String("save_here.processing"),WritesText(b,vps->doc)+String(" | ")+VsIprText(b)+
   String(" | resolved view=")+out.look->viewLabel+String(" display=")+out.look->displayLabel+String(" file=")+out.file.GetString(),context);
 }
 out.enabled=true;
 return maxon::OK;
}
maxon::Result<void> Write(Job& job,Int32 w,Int32 h,BaseThread* thread) {
 iferr_scope;if(!job.enabled)return maxon::OK;
 if(job.beauty) {
  if(!job.look||job.raw.GetCount()!=Int(w)*h*4)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("No complete owned RGBA frame for Save Here."));
  maxon::BaseArray<Vector32> input,converted;input.Resize(w) iferr_return;converted.Resize(w) iferr_return;
  for(Int32 y=0;y<h;++y) {
   if(thread&&thread->TestBreak())return maxon::OperationCancelledError(MAXON_SOURCE_LOCATION);
   for(Int32 x=0;x<w;++x)input[x]=presentation::PrepareStraight(*job.look,job.raw.GetFirst()+(Int(y)*w+x)*4);
   // Exactly the IPR pixel path (preview_legacy Run): identity copy, the 65^3 cube when the
   // snapshot baked one (Fast precision), otherwise the exact converter.
   if(job.look->identity){for(Int32 x=0;x<w;++x)converted[x]=input[x];}
   else if(job.look->lut)job.look->lut->Apply(input.GetFirst(),converted.GetFirst(),w);
   else job.look->converter.Convert(maxon::ImageConstBuffer(reinterpret_cast<const maxon::Pix*>(input.GetFirst()),maxon::PixelFormats::RGB::F32()),
    maxon::ImageMutableBuffer(reinterpret_cast<maxon::Pix*>(converted.GetFirst()),maxon::PixelFormats::RGB::F32()),w) iferr_return;
   for(Int32 x=0;x<w;++x){auto* p=job.raw.GetFirst()+(Int(y)*w+x)*4;
    for(Int32 c=0;c<3;++c){
     Float32 v=converted[x][c];
     if(job.shown){
      v=presentation::Unit(v); // the IPR's SDR clamp
      // PNG 8: the IPR byte UChar(v*255+.5), stored a quarter step above the code so any
      // encoder rounding (truncate, round, +0.5) lands on that same byte.
      if(job.format==FILTER_PNG&&job.depth==8)v=(Float32(UChar(v*255+.5f))+.25f)/255.f;
     }
     p[c]=v*p[3];
    }
   }
  }
  static volatile LONG sequence=0;
  Filename temporary=job.file;temporary.SetSuffix(String());temporary.SetFile(temporary.GetFileString()+String("_cyclex_part_")+String::UIntToString(UInt64(GetCurrentProcessId()))+String("_")+String::IntToString(Int32(InterlockedIncrement(&sequence)))+(job.format==FILTER_PNG?String(".png"):String(".exr")));
  if(GeFExist(temporary))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Temporary output already exists."));
  Filename alphaTemporary=temporary;alphaTemporary.SetSuffix(String());alphaTemporary.SetFile(alphaTemporary.GetFileString()+(job.format==FILTER_PNG?String("_alpha.png"):String("_alpha.exr")));
  if(job.separate&&GeFExist(alphaTemporary))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Temporary alpha already exists."));
  Bool ownAlpha=false;
  finally {if(GeFExist(temporary))GeFKill(temporary);if(ownAlpha&&GeFExist(alphaTemporary))GeFKill(alphaTemporary);};
  // The encoder converts from the attached profile to the file's own convention, so the profile
  // decides the numbers. Measured (2026-12-07): EXR + sRGB display profile = the display curve is
  // removed (linear light). So EXR gets the linear default profile whenever the numbers must
  // stay as computed (display curve, scene linear); the EXR chromaticities tag names the space.
  // Linear light keeps the display profile on purpose. PNG keeps the space of its pixels.
  maxon::ColorProfile outputProfile=job.look->displayProfile;
  if(job.format==FILTER_EXR&&!job.linearLight)outputProfile=maxon::ColorSpaces::RGBspace().GetDefaultLinearColorProfile();
  if(outputProfile && outputProfile.IsOcioDisplayViewTransform())outputProfile=maxon::ColorProfile();
  Bool profileAttached=false;
  image_output::Save(job.raw.GetFirst(),w,h,temporary,job.format,job.depth,job.alpha,job.straight&&(job.alpha||job.separate),outputProfile,thread,&profileAttached) iferr_return;
  if(outputProfile&&!profileAttached)
   FeedbackDeferred(FeedbackLevel::Warning,String("save_here.profile"),String("The encoder did not accept the output color profile (")+job.look->displayLabel+
    String("); pixels are written in that space without an embedded profile: ")+job.file.GetString());
  if(job.tagExr) {
   // The pixels are in displayLabel's space (rendering space for Scene Linear, the display otherwise).
   const auto primaries=exr_tag::PrimariesFor(job.look->displayLabel);
   Bool tagged=false;
   iferr(tagged=exr_tag::Tag(temporary,primaries))
    FeedbackDeferred(FeedbackLevel::Warning,String("save_here.exr_tag"),String("EXR written without a chromaticities tag: ")+job.file.GetString());
   if(tagged)FeedbackDeferred(FeedbackLevel::Info,String("save_here.exr_tag"),String("EXR tagged with ")+String(exr_tag::Name(primaries))+String(" chromaticities (")+job.look->displayLabel+String(")."));
  }
  if(job.separate){ownAlpha=true;image_output::SaveAlpha(job.raw.GetFirst(),w,h,alphaTemporary,job.format,job.depth,thread) iferr_return;}
  if(thread&&thread->TestBreak())return maxon::OperationCancelledError(MAXON_SOURCE_LOCATION);
#if defined(_WIN32)
  wchar_t from[32768]{},to[32768]{};NativePath(temporary,from) iferr_return;NativePath(job.file,to) iferr_return;
  if(!MoveFileExW(from,to,job.overwrite?MOVEFILE_REPLACE_EXISTING:0))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot publish output file; the prior destination was retained."));
  if(job.separate) {
   NativePath(alphaTemporary,from) iferr_return;NativePath(job.alphaFile,to) iferr_return;
   if(!MoveFileExW(from,to,job.overwrite?MOVEFILE_REPLACE_EXISTING:0))
    return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Beauty was published, but separate alpha publication failed. This frame is incomplete."));
  }
#else
  // Atomic rename; without Overwrite an existing destination is kept (RENAME_EXCL).
  char from[32768]{},to[32768]{};NativePath(temporary,from) iferr_return;NativePath(job.file,to) iferr_return;
  if(renamex_np(from,to,job.overwrite?0:RENAME_EXCL)!=0)
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot publish output file; the prior destination was retained."));
  if(job.separate) {
   NativePath(alphaTemporary,from) iferr_return;NativePath(job.alphaFile,to) iferr_return;
   if(renamex_np(from,to,job.overwrite?0:RENAME_EXCL)!=0)
    return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Beauty was published, but separate alpha publication failed. This frame is incomplete."));
  }
#endif
 }
 return maxon::OK;
}
}
