// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "preview_display.h"
#include "../res/description/vpcyclex.h"
#include "../../shared/aov.h"
#include "../../shared/extra_passes.h"
namespace cinecycles::save_here {
using namespace cinema;
// Save Here lives inside the Cyclex Render Settings node (first tab, CC_TAB_SAVEHERE):
// every value is stored in that node's container, IDs 5000..5599.
constexpr Int32 Save=5000,File=5001,Format=5002,Depth=5003,Alpha=5004,Straight=5005,
 Separate=5006,Dither=5007,Overwrite=5009,PostEffects=5015,
 // Color of the Save Here file. Preset fills the fields below it; editing a field makes it Custom.
 Preset=5020,FileCorrections=5021,FileView=5022,FileViewName=5023,FileDisplay=5024,FileDisplayName=5025,
 Encoding=5026,LinearSpace=5027,LinearSpaceName=5028,Precision=5029,
 Writes=5030,VsIpr=5031,FileTag=5032, // read-only
 FileConfig=5033,FileConfigPath=5034, // OCIO config of the file: From IPR / Document / Cinema / Blender / Custom
 // Cinema Save (native buffer): what Cyclex hands to Picture Viewer, Cinema Save and Multi-Pass.
 BufferSpace=5040,NativeCorrections=5041,CinemaWrites=5042,VsSaveHere=5043, // last two read-only
 AovNotConnected=5100, // + catalog index: readonly rows of passes that are not connected yet
 // Z pass options (catalog index 0): 0 Distance in scene cm, 1 Normalized 0..1 by Near/Far.
 AovDepthMode=5201,AovDepthNear=5202,AovDepthFar=5203,AovDepthInvert=5204,
 // AOV mode; former private file fields below are reserved for scene compatibility.
 AovMode=5205,AovFile=5206,AovOverwrite=5207,
 AovMultiPart=5209,AovAutoCrop=5210,AovCompression=5211,AovStorage=5212, // [X] not connected
 AovSummary=5213,
 AovSetupMultiPass=5214, // retired button ID, reserved for scene compatibility
 // Per pass (connected catalog index i): AovPassBase + 4*i + {0 Output, 1 Format, 2 Depth}.
 AovPassBase=5300,
 // Light Groups (one Combined pass per Light Group name found in Cyclex tags) and
 // Puzzle Mattes (slot k: AovMatteBase + 4*k + {0 enabled, 1 Red, 2 Green, 3 Blue Pass Index}).
 AovLightGroups=5560,AovMatteBase=5561,AovLightRemainder=5593,AovRefreshLayers=5594,
 // Description-only sub-category groups (filters) of the Save Here and AOV tabs.
 GroupFile=5800,GroupAlpha=5801,GroupColor=5802,GroupAov=5803,GroupInfo=5804,GroupAovMain=5805,GroupAovZ=5806,
 GroupAovLightGroups=5807,GroupAovMattes=5808,GroupNative=5809,
 GroupPassBase=6000, // + catalog index: one folding group per connected pass
 FirstId=5000,LastId=5599;
// Z pass values: Distance (scene cm, raw), Normalized by Minimum/Maximum Depth, or Normalized by this
// frame's own nearest/farthest surface (Auto; visible at once, but the range changes per frame).
constexpr Int32 DepthDistance=0,DepthNormalized=1,DepthAuto=2;
// Nearest/farthest surface of a Z plane (worker metres, 0 = background) in scene cm.
inline Bool ZRange(const Float32* plane,Int count,Float& nearCm,Float& farCm){
 nearCm=1e30;farCm=-1e30;
 for(Int i=0;i<count;++i)if(plane[i]>0){const Float cm=Float(plane[i])*100.0;if(cm<nearCm)nearCm=cm;if(cm>farCm)farCm=cm;}
 return farCm>=nearCm;
}
// One Z value as written: Distance = scene cm (background 0); Normalized/Auto = 0..1, background 1, optional invert.
inline Float32 ZValue(Float32 metres,Int32 mode,Float nearCm,Float farCm,Bool invert){
 if(mode==DepthDistance)return Float32(Float(metres)*100.0);
 const Float range=farCm-nearCm;
 Float n=metres>0?(range>0?(Float(metres)*100.0-nearCm)/range:0.0):1.0;
 n=n<0?0:(n>1?1:n);return Float32(invert?1-n:n);
}
// AOV Mode gates native Cinema AOV buffer requests.
constexpr Int32 AovEnabled=0,AovDisabled=1;
inline Bool AovActive(const BaseContainer& b){return b.GetInt32(AovMode,AovDisabled)==AovEnabled;}
// Native Cinema AOV output; values 2/3 are legacy aliases, retained for saved scenes.
constexpr Int32 PassOff=0,PassMultiPass=1,PassFile=2,PassBoth=3;
// Preserve both older layouts: Output/Format/Depth and Claude's Name/Enabled.
// Slot 2 was a depth (8/16/32); new explicit bool 0/1 takes precedence. Slot 3 was unused.
inline Int32 PassNameId(UInt i){return AovPassBase+Int32(i)*4+3;}
inline Int32 PassEnabledId(UInt i){return AovPassBase+Int32(i)*4+2;}
inline Int32 PassOf(Int32 id){return id>=AovPassBase&&id<AovPassBase+Int32(aov::kCount)*4?(id-AovPassBase)/4:-1;}
inline Bool PassEnabled(const BaseContainer& b,UInt i){
 const Int32 base=AovPassBase+Int32(i)*4;
 const GeData* enabled=b.GetDataPointer(PassEnabledId(i));
 if(enabled&&enabled->GetType()==DA_LONG&&(enabled->GetInt32()==0||enabled->GetInt32()==1))return enabled->GetInt32()==1;
 const GeData* old=b.GetDataPointer(base);
 if(old&&old->GetType()==DA_LONG)return old->GetInt32()>=PassMultiPass&&old->GetInt32()<=PassBoth;
 const GeData* checkbox=b.GetDataPointer(base+1);
 return checkbox&&checkbox->GetType()==DA_LONG&&checkbox->GetInt32()==1;
}
inline Int32 PassOutput(const BaseContainer& b,UInt i){
 if(!aov::Connected(unsigned(i)))return PassOff;
 return PassEnabled(b,i)?PassMultiPass:PassOff;
}
inline Bool ToMultiPass(Int32 o){return o!=PassOff;}
// Stable native AOV sub-ID; catalog indices and saved parameter IDs never change.
inline Int32 BufferId(UInt i){return Int32(i)+1;}
inline UInt64 MultiPassMask(const BaseContainer& b){UInt64 m=0;if(AovActive(b))for(UInt i=0;i<aov::kCount;++i)if(ToMultiPass(PassOutput(b,i)))m|=UInt64(1)<<i;return m;}
// Light Groups / Puzzle Mattes (extra planes after the catalog AOVs; see shared/extra_passes.h).
constexpr UInt kMatteSlots=extra::kMaxMattes;
inline Int32 MatteId(UInt k,UInt slot){return AovMatteBase+Int32(k)*4+Int32(slot);}
inline Int32 MatteOf(Int32 id){return id>=AovMatteBase&&id<AovMatteBase+Int32(kMatteSlots)*4?(id-AovMatteBase)/4:-1;}
inline Bool LightGroupsOn(const BaseContainer& b){return AovActive(b)&&b.GetBool(AovLightGroups,false);}
inline UInt MatteIndex(const BaseContainer& b,UInt k,UInt channel){const Int32 v=b.GetInt32(MatteId(k,1+channel));return v>0&&v<=Int32(extra::kMaxPassId)?UInt(v):0;}
inline Bool MatteOn(const BaseContainer& b,UInt k){return AovActive(b)&&b.GetBool(MatteId(k,0),false)&&(MatteIndex(b,k,0)||MatteIndex(b,k,1)||MatteIndex(b,k,2));}
// Native Cinema AOV sub-IDs: catalog passes use 1..64, mattes 1001.., light groups 0x01xxxxxx (name hash).
inline Int32 MatteBufferId(UInt k){return 1001+Int32(k);}
inline Int32 LightGroupBufferId(UInt32 hash){return Int32(0x01000000u|(hash&0x00FFFFFFu));}
inline Bool IsExtraBufferId(Int32 id){return (id>=MatteBufferId(0)&&id<MatteBufferId(kMatteSlots))||(UInt32(id)&0xFF000000u)==0x01000000u;}
inline String MatteName(UInt k){return String("PuzzleMatte")+String::UIntToString(k+1);}
inline String LightGroupLayerName(const String& group){return String("LG_")+group;}
constexpr UInt32 kRemainderHash=0; // buffer key of the Remainder layer (real group hashes are never 0)
// Native layer label.
inline String PassLabel(UInt i){return String(aov::Label(unsigned(i)));}
// Name passed to Cinema Multi-Pass: the user's string, or the short default label if empty.
inline String PassShort(UInt i){return String(aov::ShortLabel(unsigned(i)));}
inline String PassName(const BaseContainer& b,UInt i){
 const GeData* d=b.GetDataPointer(PassNameId(i));
 if(!d)d=b.GetDataPointer(AovPassBase+Int32(i)*4); // Claude name layout
 const String s=d&&d->GetType()==DA_STRING?d->GetString():String();
 return s.IsPopulated()?s:PassShort(i);
}
// ---- Color of the Save Here file --------------------------------------------------------
// Preset fills the fields; any field edit that leaves the preset's values makes it Custom.
constexpr Int32 PresetAsIpr=0,PresetPhotoshop=1,PresetAfterEffects=2,PresetAfterEffectsAces=3,PresetNukeAces=4,
 PresetDisplayLinear=5,PresetSceneDocument=6,PresetSceneRec709=7,PresetCustom=8;
constexpr Int32 FromIpr=0,StageOff=1,StageNamed=2;         // Corrections (no Named), View, Display
constexpr Int32 EncodingCurve=0,EncodingLinearLight=1;     // display picture: as on screen / linear light (EXR)
constexpr Int32 SpaceDocument=0,SpaceRec709=1,SpaceNamed=2; // scene linear: document render space / Cycles / OCIO name
constexpr Int32 PrecisionSameAsIpr=0,PrecisionExact=1;
constexpr Int32 ConfigFromIpr=0,ConfigDocument=1,ConfigCinema=2,ConfigBlender=3,ConfigCustom=4;
// Dropdown values of name lists (View, Display, Linear Space; IPR Display/View): fixed entries
// first, then kNameBase + index into the config's list, kMissingName = stored name not in it.
// The container keeps the mode (FromIpr/Off/Named) and the name as text, never the index.
constexpr Int32 kNameBase=100,kMissingName=99;
// Cinema Save (native buffer).
constexpr Int32 BufferDocument=0,BufferRec709=1;
inline Bool IsParameter(Int32 id){return id>=FirstId&&id<=LastId;}
// Preset values. Format/depth/buffer < 0 = the preset leaves them as they are.
struct PresetValues{Int32 corrections,view,display,encoding,space,precision,format,depth,buffer;};
inline PresetValues PresetOf(Int32 preset){
 switch(preset){
  case PresetPhotoshop:       return {FromIpr,FromIpr,FromIpr,EncodingCurve,SpaceDocument,PrecisionExact,FILTER_PNG,16,-1};
  case PresetAfterEffects:    return {FromIpr,StageOff,StageOff,EncodingCurve,SpaceRec709,PrecisionExact,FILTER_EXR,16,BufferRec709};
  case PresetAfterEffectsAces:
  case PresetNukeAces:        return {FromIpr,StageOff,StageOff,EncodingCurve,SpaceDocument,PrecisionExact,FILTER_EXR,16,BufferDocument};
  case PresetDisplayLinear:   return {FromIpr,FromIpr,FromIpr,EncodingLinearLight,SpaceDocument,PrecisionSameAsIpr,FILTER_EXR,-1,-1};
  case PresetSceneDocument:   return {FromIpr,StageOff,StageOff,EncodingCurve,SpaceDocument,PrecisionSameAsIpr,-1,-1,-1};
  case PresetSceneRec709:     return {FromIpr,StageOff,StageOff,EncodingCurve,SpaceRec709,PrecisionSameAsIpr,-1,-1,-1};
  default:                    return {FromIpr,FromIpr,FromIpr,EncodingCurve,SpaceDocument,PrecisionSameAsIpr,-1,-1,-1}; // As IPR
 }
}
inline Bool IsPresetField(Int32 id){
 return id==FileConfig||id==FileConfigPath||id==FileCorrections||id==FileView||id==FileViewName||id==FileDisplay||id==FileDisplayName||id==Encoding||
  id==LinearSpace||id==LinearSpaceName||id==Precision||id==Format||id==Depth||id==BufferSpace;
}
// The file is scene linear when its display stage is off (View then has no meaning).
inline Bool SceneLinear(const BaseContainer& b,const presentation::Options& ipr){
 const Int32 d=b.GetInt32(FileDisplay,FromIpr);return d==StageOff||(d==FromIpr&&!ipr.display);
}
inline Bool PresetMatches(const BaseContainer& b,Int32 preset){
 if(preset==PresetCustom)return true;
 const PresetValues v=PresetOf(preset);
 const Int32 display=b.GetInt32(FileDisplay,FromIpr);
 if(b.GetInt32(FileConfig,ConfigFromIpr)!=ConfigFromIpr)return false;
 if(b.GetInt32(FileCorrections,FromIpr)!=v.corrections||display!=v.display||b.GetInt32(Precision,PrecisionSameAsIpr)!=v.precision)return false;
 if(v.display!=StageOff&&(b.GetInt32(FileView,FromIpr)!=v.view||b.GetInt32(Encoding,EncodingCurve)!=v.encoding))return false;
 if(v.display==StageOff&&b.GetInt32(LinearSpace,SpaceDocument)!=v.space)return false;
 if(v.format>=0&&b.GetInt32(Format,FILTER_PNG)!=v.format)return false;
 if(v.depth>=0&&b.GetInt32(Depth,16)!=v.depth)return false;
 if(v.buffer>=0&&b.GetInt32(BufferSpace,BufferDocument)!=v.buffer)return false;
 return true;
}
inline void ApplyPreset(BaseContainer& b,Int32 preset){
 if(preset==PresetCustom)return;
 const PresetValues v=PresetOf(preset);
 b.SetInt32(FileConfig,ConfigFromIpr);
 b.SetInt32(FileCorrections,v.corrections);b.SetInt32(FileView,v.view);b.SetInt32(FileDisplay,v.display);
 b.SetInt32(Encoding,v.encoding);b.SetInt32(LinearSpace,v.space);b.SetInt32(Precision,v.precision);
 if(v.format>=0)b.SetInt32(Format,v.format);
 if(v.depth>=0)b.SetInt32(Depth,v.depth);
 else if(b.GetInt32(Format,FILTER_PNG)==FILTER_EXR&&b.GetInt32(Depth,16)==8)b.SetInt32(Depth,16);
 if(v.buffer>=0)b.SetInt32(BufferSpace,v.buffer);
}
// The file's colour, resolved against the IPR Look (single source for Prepare and the read-only rows).
struct FileColor{
 presentation::Options options; // display/tone/corrections/names/config/exact as applied to the file
 Bool scene=false;              // no view/display: scene-linear numbers
 Bool rec709=false;             // scene: keep Cycles' linear Rec.709
 String spaceName;              // scene: named OCIO space (empty = render space)
 Bool linearLight=false;        // display picture stored as linear light (EXR only)
 Bool otherConfig=false;        // the file uses another OCIO config than the IPR
};
inline Filename FileConfigOf(const BaseContainer& b,const Filename& ipr){
 switch(b.GetInt32(FileConfig,ConfigFromIpr)){
  case ConfigDocument:return Filename();
  case ConfigCinema:return presentation::CinemaConfig();
  case ConfigBlender:return presentation::BlenderConfig();
  case ConfigCustom:return b.GetFilename(FileConfigPath);
  default:return ipr;
 }
}
inline FileColor ResolveFile(const BaseContainer& b){
 FileColor f;f.options=presentation::Read(&b);auto& o=f.options;
 if(b.GetInt32(FileCorrections,FromIpr)==StageOff)o.corrections=false;
 const Int32 display=b.GetInt32(FileDisplay,FromIpr),view=b.GetInt32(FileView,FromIpr);
 { // Another config: the IPR's display/view names belong to the IPR's config; use this one's defaults.
  const Filename config=FileConfigOf(b,o.config);
  if(!(config==o.config)){o.config=config;f.otherConfig=true;o.displayName=String();o.viewName=String();}
 }
 if(display==StageOff)o.display=false;else if(display==StageNamed){o.display=true;o.displayName=b.GetString(FileDisplayName);}
 if(view==StageOff)o.tone=false;else if(view==StageNamed){o.tone=true;o.viewName=b.GetString(FileViewName);}
 if(!o.display)o.tone=false;
 if(b.GetInt32(Precision,PrecisionSameAsIpr)==PrecisionExact)o.exact=true;
 f.scene=!o.display;
 if(f.scene){
  const Int32 space=b.GetInt32(LinearSpace,SpaceDocument);
  f.rec709=space==SpaceRec709;
  if(space==SpaceDocument)o.config=Filename(); // the document's own config and render space
  if(space==SpaceNamed)f.spaceName=b.GetString(LinearSpaceName);
 } else f.linearLight=b.GetInt32(Encoding,EncodingCurve)==EncodingLinearLight&&b.GetInt32(Format,FILTER_PNG)==FILTER_EXR;
 return f;
}
// Read-only rows: Writes / vs IPR / File tag (Save Here) and Cinema Save writes / vs Save Here.
String WritesText(const BaseContainer& renderer,BaseDocument* doc);
String VsIprText(const BaseContainer& renderer);
String FileTagText(const BaseContainer& renderer,BaseDocument* doc);
String CinemaWritesText(const BaseContainer& renderer,BaseDocument* doc);
String VsSaveHereText(const BaseContainer& renderer,BaseDocument* doc);
// Called from MSG_DESCRIPTION_POSTSETPARAMETER: Preset applies its values, a field edit sets Custom.
void AfterEdit(BaseContainer& renderer,Int32 changed);
// EXR convention is associated (premultiplied) RGBA; Straight applies to PNG only.
inline Bool StraightFor(const BaseContainer& b){return b.GetBool(Straight,true)&&b.GetInt32(Format,FILTER_PNG)!=FILTER_EXR;}
// New Render Settings: Save is OFF (no path yet), everything else at its useful default.
inline void Init(BaseContainer& b){
 b.SetBool(Save,false);b.SetInt32(Format,FILTER_PNG);b.SetInt32(Depth,16);
 for(Int32 id:{Alpha,Straight})b.SetBool(id,true);
 b.SetInt32(Preset,PresetAsIpr);ApplyPreset(b,PresetAsIpr);
 b.SetString(FileViewName,String());b.SetString(FileDisplayName,String());b.SetString(LinearSpaceName,String());
 b.SetFilename(FileConfigPath,Filename());
 b.SetInt32(BufferSpace,BufferDocument);b.SetInt32(NativeCorrections,FromIpr);
 b.SetBool(Overwrite,false);b.SetBool(Separate,false);
 b.SetInt32(AovDepthMode,DepthAuto);b.SetFloat(AovDepthNear,0);b.SetFloat(AovDepthFar,10000);b.SetBool(AovDepthInvert,false);
 b.SetInt32(AovMode,AovDisabled);b.SetFilename(AovFile,Filename(String("$prj_AOV")));b.SetBool(AovOverwrite,false);
 b.SetBool(AovMultiPart,false);b.SetBool(AovAutoCrop,false);b.SetInt32(AovCompression,0);b.SetInt32(AovStorage,0);
 for(UInt i=0;i<aov::kCount;++i)if(aov::Connected(unsigned(i))){b.SetString(PassNameId(i),PassShort(i));b.SetBool(PassEnabledId(i),false);}
 b.SetBool(AovLightGroups,false);b.SetBool(AovLightRemainder,false);
 for(UInt k=0;k<kMatteSlots;++k){b.SetBool(MatteId(k,0),false);for(UInt c=0;c<3;++c)b.SetInt32(MatteId(k,1+c),Int32(k*3+c+1));}
}
// Legacy beauty writer only. AOV pixels and files belong to Cinema's native pipeline.
struct Job {
 Bool enabled=false,beauty=false,alpha=true,straight=true,overwrite=false,separate=false;
 Int32 format=FILTER_PNG,depth=16;
 Bool tagExr=false;   // EXR: write `chromaticities` of the pixels' primaries
 Bool shown=false;    // display picture as on screen: clamp 0..1 like the IPR
 Bool linearLight=false; // display picture stored as linear light (encoder removes the display curve)
 Filename file,alphaFile;
 maxon::StrongRef<presentation::Snapshot> look;
 maxon::BaseArray<Float32> raw;
};
// Adds the Save Here groups/parameters to the renderer description (first tab). The node
// (may be null) supplies the OCIO names of the View / Display / Linear Space dropdowns.
Bool BuildDescription(Description* desc,const GeListNode* node);
// Dropdown <-> stored mode + name (FileView, FileDisplay, LinearSpace): see kNameBase.
Bool IsNameChoice(Int32 id);
Bool GetNameChoice(const BaseContainer& renderer,BaseDocument* doc,Int32 id,GeData& out);
void SetNameChoice(BaseContainer& renderer,BaseDocument* doc,Int32 id,Int32 value);
// Readonly result line of the AOV tab (what is written where).
String AovChain(const BaseContainer& renderer,Bool cinemaMultiPass);
// Stored value of a parameter missing from an older node (same defaults as Init).
Bool Default(const BaseContainer& renderer,Int32 id,GeData& out);
Bool Enabling(const BaseContainer& renderer,Int32 id);
// Called during a native parameter edit; uses the host's existing Undo block.
Bool SyncMultiPass(BaseVideoPost* renderer);
maxon::Result<void> Prepare(Job&,BaseVideoPost*,VideoPostStruct*,Bool region);
maxon::Result<void> Write(Job&,Int32 w,Int32 h,BaseThread*);
}
