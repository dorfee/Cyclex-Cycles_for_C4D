// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "preview_display.h"
namespace cinecycles::save_here {
using namespace cinema;
constexpr Int32 Save=1000,File=1001,Format=1002,Depth=1003,Alpha=1004,Straight=1005,
 Separate=1006,Dither=1007,Corrections=1010,Tone=1011,Display=1012,PostEffects=1013,
 Overwrite=1014,Summary=1015,Output=1016,AovGroup=2000,AovBase=2100,
 // Z-depth AOV (catalog index 0): 0 Distance in scene cm, 1 Normalized 0..1 by Near/Far.
 AovDepthMode=2001,AovDepthNear=2002,AovDepthFar=2003,AovDepthInvert=2004;
constexpr Int32 DepthDistance=0,DepthNormalized=1;
// Output color: 0 Auto (EXR -> Scene Linear, PNG -> Display), 1 Display, 2 Scene Linear.
constexpr Int32 OutputAuto=0,OutputDisplay=1,OutputLinear=2;
inline Int32 OutputMode(const BaseContainer& b){
 // Effects saved before Output Color existed keep their former display-referred
 // output; only new effects (Init writes Auto) follow the EXR -> Scene Linear rule.
 if(!b.GetDataPointer(Output))return OutputDisplay;
 const Int32 mode=b.GetInt32(Output,OutputAuto);
 if(mode==OutputDisplay||mode==OutputLinear)return mode;
 return b.GetInt32(Format,FILTER_PNG)==FILTER_EXR?OutputLinear:OutputDisplay;
}
// EXR convention is associated (premultiplied) RGBA; Straight applies to PNG only.
inline Bool StraightFor(const BaseContainer& b){return b.GetBool(Straight,true)&&b.GetInt32(Format,FILTER_PNG)!=FILTER_EXR;}
struct Job {
 Bool enabled=false,alpha=true,straight=true,overwrite=false,separate=false;
 Int32 format=FILTER_PNG,depth=16;
 Bool zdepth=false,zInvert=false;Int32 zMode=DepthDistance;Float zNear=0,zFar=10000;
 Filename zFile;
 maxon::BaseArray<Float32> rawDepth; // worker units (metres), top-down, 0 = background
 Filename file,alphaFile;
 maxon::StrongRef<presentation::Snapshot> look;
 maxon::BaseArray<Float32> raw;
};
Bool Register();
maxon::Result<void> Prepare(Job&,BaseVideoPost*,VideoPostStruct*,Bool region);
maxon::Result<void> Write(Job&,Int32 w,Int32 h,BaseThread*);
}
