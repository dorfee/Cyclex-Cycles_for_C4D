// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "preview_display.h"
namespace cinecycles::save_here {
using namespace cinema;
constexpr Int32 Save=1000,File=1001,Format=1002,Depth=1003,Alpha=1004,Straight=1005,
 Separate=1006,Dither=1007,Corrections=1010,Tone=1011,Display=1012,PostEffects=1013,
 Overwrite=1014,Summary=1015,AovGroup=2000,AovBase=2100;
struct Job {
 Bool enabled=false,alpha=true,straight=true,overwrite=false,separate=false;
 Int32 format=FILTER_PNG,depth=16;
 Filename file,alphaFile;
 maxon::StrongRef<presentation::Snapshot> look;
 maxon::BaseArray<Float32> raw;
};
Bool Register();
maxon::Result<void> Prepare(Job&,BaseVideoPost*,VideoPostStruct*,Bool region);
maxon::Result<void> Write(Job&,Int32 w,Int32 h,BaseThread*);
}
