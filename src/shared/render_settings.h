// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene_delta_wire.h"
#include "aov.h"
#include "extra_passes.h"
#include "motion_wire.h"
// Explicit field encoding. No SDK, STL, host pointers or raw structure dumps.
namespace cinecycles::render {
constexpr unsigned kSettingsFeature=1u<<27, kFinalFeature=1u<<28, kWindowFeature=1u<<29;
constexpr unsigned kAuxFeature=1u<<30,kDenoiseMessage=20,kDenoiseMagic=0x314e4443;
// Final frame carries AOV planes after RGBA (frame format 3): one plane per bit of Job::passes,
// in aov catalog order, aov::catalog[i].channels floats per pixel, top-down.
// Bytes per pixel = 16 + 4*aov::Channels(Job::passes). (Historic name: the first pass was Z-depth.)
constexpr unsigned kDepthFeature=1u<<16;
// Upper bound for one mapped final frame (RGBA + all planes).
constexpr unsigned long long kMaxFrameBytes=4ull<<30;
constexpr unsigned kSettingsField=2, kJobField=3, kIprPassesField=4, kVersion=1; // kIprPassesField: 8-byte AOV mask (U64 LE) for the persistent IPR session
static_assert(sizeof(float)==4&&sizeof(unsigned)==4&&sizeof(delta::U64)==8,"Render wire requires 32-bit floats/words and 64-bit IDs");
enum Field : unsigned { Samples, Adaptive, Noise, MinSamples, TimeLimit, Seed, AnimatedSeed, Pattern, Scrambling, Subset, SubsetOffset, SubsetLength, MinBounce, TransparentMin, MaxBounce, DiffuseBounce, GlossyBounce, TransmissionBounce, TransparentBounce, ClampDirect, ClampIndirect, FilterGlossy, ReflectCaustics, RefractCaustics, LightTree, LightThreshold, Direct, Indirect, Diffuse, Glossy, Transmission, Emission, AoBounces, AoFactor, AoDistance, AoAdditive, Denoise, DenoiseStart, DenoiseInputs, Exposure, Filter, FilterWidth, Transparent, TransparentGlass, TransparentRoughness, Threads, AutoTile, TileSize, TextureResolution, TextureLimit, TextureCache, SpatialSplit, CompactBvh, UnalignedBvh, CurveSubdivisions, VolumeBounce, VolumeStepRate, VolumeMaxSteps, VolumeBiased, UseDefaultLight, MotionBlur, MotionPosition, ShutterTime, MotionSteps, DeformationBlur, CameraBlur, RollingShutter, RollingDuration, DicingRate, OffscreenDicing, MaxSubdivisions, Count };
enum ValueType { B, I, F };
struct Definition {ValueType type; float initial, minimum, maximum; const char* name; const char* group;};
inline constexpr Definition definitions[Count]={
{I,4096.0f,1.0f,1048576.0f,"Max Samples","Sampling"},
{B,1.0f,0.0f,1.0f,"Adaptive Sampling","Sampling"},
{F,0.01f,0.0f,1.0f,"Noise Threshold","Sampling"},
{I,0.0f,0.0f,1048576.0f,"Min Samples","Sampling"},
{F,0.0f,0.0f,604800.0f,"Time Limit (seconds)","Sampling"},
{I,0.0f,0.0f,16777215.0f,"Seed","Advanced Sampling"},
{B,0.0f,0.0f,1.0f,"Animated Seed","Advanced Sampling"},
{I,1.0f,0.0f,4.0f,"Sampling Pattern","Advanced Sampling"},
{F,1.0f,0.0f,1.0f,"Scrambling Distance","Advanced Sampling"},
{B,0.0f,0.0f,1.0f,"Sample Subset","Advanced Sampling"},
{I,0.0f,0.0f,16777215.0f,"Subset Offset","Advanced Sampling"},
{I,1048576.0f,1.0f,16777216.0f,"Subset Length","Advanced Sampling"},
{I,0.0f,0.0f,1024.0f,"Min Light Bounces","Light Paths"},
{I,0.0f,0.0f,1024.0f,"Min Transparent Bounces","Light Paths"},
{I,12.0f,0.0f,1024.0f,"Total Bounces","Light Paths"},
{I,4.0f,0.0f,1024.0f,"Diffuse Bounces","Light Paths"},
{I,4.0f,0.0f,1024.0f,"Glossy Bounces","Light Paths"},
{I,12.0f,0.0f,1024.0f,"Transmission Bounces","Light Paths"},
{I,8.0f,0.0f,1024.0f,"Transparent Bounces","Light Paths"},
{F,0.0f,0.0f,1000000.0f,"Clamp Direct","Light Paths"},
{F,10.0f,0.0f,1000000.0f,"Clamp Indirect","Light Paths"},
{F,1.0f,0.0f,1000.0f,"Filter Glossy","Light Paths"},
{B,1.0f,0.0f,1.0f,"Reflective Caustics","Light Paths"},
{B,1.0f,0.0f,1.0f,"Refractive Caustics","Light Paths"},
{B,0.0f,0.0f,1.0f,"Light Tree","Light Paths"}, // off: ~30% faster with few lights (measured bmw27); on for many lights
{F,0.0f,0.0f,1.0f,"Light Threshold (Light Tree off)","Light Paths"},
{B,1.0f,0.0f,1.0f,"Direct Light","Lobes and Fast GI"},
{B,1.0f,0.0f,1.0f,"Indirect Light","Lobes and Fast GI"},
{B,1.0f,0.0f,1.0f,"Diffuse","Lobes and Fast GI"},
{B,1.0f,0.0f,1.0f,"Glossy","Lobes and Fast GI"},
{B,1.0f,0.0f,1.0f,"Transmission","Lobes and Fast GI"},
{B,1.0f,0.0f,1.0f,"Emission","Lobes and Fast GI"},
{I,0.0f,0.0f,1024.0f,"Fast GI / AO Bounces (0 disables)","Lobes and Fast GI"},
{F,0.0f,0.0f,1000.0f,"AO Factor","Lobes and Fast GI"},
{F,1000000.0f,0.0f,1000000.0f,"AO Distance (metres)","Lobes and Fast GI"},
{F,0.0f,0.0f,1000.0f,"AO Additive Factor","Lobes and Fast GI"},
{B,0.0f,0.0f,1.0f,"OptiX Denoising","Denoising"},
{I,0.0f,0.0f,1048576.0f,"Denoise Start Sample","Denoising"},
{I,2.0f,0.0f,2.0f,"Denoise Inputs","Denoising"},
{F,1.0f,0.0f,1000000.0f,"Film Exposure (multiplier)","Film"},
{I,0.0f,0.0f,2.0f,"Pixel Filter","Film"},
{F,1.0f,0.01f,100.0f,"Filter Width","Film"},
{B,0.0f,0.0f,1.0f,"Transparent Background","Film"},
{B,0.0f,0.0f,1.0f,"Transparent Glass","Film"},
{F,0.0f,0.0f,1.0f,"Transparent Glass Roughness","Film"},
{I,0.0f,0.0f,1024.0f,"CPU Threads (0 = automatic)","Performance"},
{B,0.0f,0.0f,1.0f,"Final Auto Tiling","Performance"},
{I,2048.0f,8.0f,8192.0f,"Tile Size","Performance"},
{I,1.0f,1.0f,16.0f,"Texture Resolution Divider","Performance"},
{I,0.0f,0.0f,32768.0f,"Texture Size Limit (0 = unlimited)","Performance"},
{B,1.0f,0.0f,1.0f,"Use Existing Texture Cache","Performance"},
{B,0.0f,0.0f,1.0f,"BVH Spatial Splits","Performance"},
{B,1.0f,0.0f,1.0f,"Compact BVH","Performance"},
{B,1.0f,0.0f,1.0f,"Unaligned BVH","Performance"},
{I,3.0f,0.0f,4.0f,"Curve Subdivisions (Hair/Splines)","Curves"},
{I,0.0f,0.0f,1024.0f,"Volume Bounces","Volumes"},
{F,1.0f,0.01f,100.0f,"Volume Step Rate","Volumes"},
{I,1024.0f,2.0f,65536.0f,"Volume Max Steps","Volumes"},
{B,0.0f,0.0f,1.0f,"Biased Volumes (ray marching)","Volumes"},
{B,1.0f,0.0f,1.0f,"Use Default Light","Lights"},
{B,0.0f,0.0f,1.0f,"Motion Blur (Final)","Motion Blur"},
{I,1.0f,0.0f,2.0f,"Position","Motion Blur"},
{F,0.5f,0.01f,10.0f,"Shutter (frames)","Motion Blur"},
{I,1.0f,1.0f,7.0f,"Motion Steps (samples = 2 x steps + 1)","Motion Blur"},
{B,1.0f,0.0f,1.0f,"Deformation Blur","Motion Blur"},
{B,1.0f,0.0f,1.0f,"Camera Motion Blur","Motion Blur"},
{I,0.0f,0.0f,1.0f,"Rolling Shutter","Motion Blur"},
{F,0.1f,0.0f,1.0f,"Rolling Shutter Duration","Motion Blur"},
// G3b adaptive subdivision (Blender Render Properties > Subdivision); IPR keeps its own Dicing Rate.
{F,1.0f,0.1f,1000.0f,"Dicing Rate (pixels)","Subdivision"},
{F,4.0f,1.0f,1000.0f,"Offscreen Dicing Scale","Subdivision"},
{I,12.0f,0.0f,16.0f,"Max Subdivisions","Subdivision"},
};
constexpr unsigned kBytes=12+4*Count;
struct Settings {float values[Count]{}; Settings(){for(unsigned i=0;i<Count;++i)values[i]=definitions[i].initial;} float f(Field k) const{return values[k];} int i(Field k) const{return int(values[k]);} bool b(Field k) const{return values[k]!=0;} };
inline bool Valid(const Settings& s){for(unsigned i=0;i<Count;++i){const float v=s.values[i];const auto& d=definitions[i];if(!delta::Finite(v)||v<d.minimum||v>d.maximum||(d.type!=F&&float(int(v))!=v))return false;}return !s.b(Subset)||s.i(SubsetOffset)<=16777216-s.i(SubsetLength);}
inline bool Encode(const Settings& s,unsigned char* p,unsigned n){if(!p||n!=kBytes||!Valid(s))return false;delta::W32(p,kVersion);delta::W32(p+4,kBytes);delta::W32(p+8,Count);for(unsigned i=0;i<Count;++i){if(definitions[i].type==F)delta::WF(p+12+4*i,s.values[i]);else delta::W32(p+12+4*i,unsigned(s.values[i]));}return true;}
inline bool Decode(const unsigned char* p,unsigned n,Settings& s){if(!p||n!=kBytes||delta::R32(p)!=kVersion||delta::R32(p+4)!=kBytes||delta::R32(p+8)!=Count)return false;for(unsigned i=0;i<Count;++i)s.values[i]=definitions[i].type==F?delta::RF(p+12+4*i):float(delta::R32(p+12+4*i));return Valid(s);}
enum Route : unsigned { Ipr=0, PictureViewer=1, TeamAnimation=2, TeamSingleFrame=3 };
// passes: AOV bit mask over aov::catalog (connected passes only; local Picture Viewer route only). IPR uses Settings field kIprPassesField instead, since its transport extent changes during input.
struct Job {unsigned route=Ipr,frame=0,fullWidth=0,fullHeight=0,x=0,y=0,width=0,height=0;delta::U64 passes=0;};
constexpr unsigned kJobBytes=48;
inline delta::U64 FrameBytes(const Job& j){return delta::U64(j.width)*j.height*(16ull+4ull*aov::Channels(j.passes));}
inline bool Valid(const Job& j){return j.route<=TeamSingleFrame&&j.fullWidth&&j.fullHeight&&j.fullWidth<=1000000&&j.fullHeight<=1000000&&j.width&&j.height&&j.x<=j.fullWidth&&j.y<=j.fullHeight&&j.width<=j.fullWidth-j.x&&j.height<=j.fullHeight-j.y&&delta::U64(j.width)*j.height<=16777216&&
 (j.passes&~aov::ConnectedMask())==0&&(j.passes==0||j.route==PictureViewer)&&FrameBytes(j)<=kMaxFrameBytes;}
inline bool Encode(const Job& j,unsigned char* p,unsigned n){if(!p||n!=kJobBytes||!Valid(j))return false;const unsigned words[12]={kVersion,kJobBytes,j.route,j.frame,j.fullWidth,j.fullHeight,j.x,j.y,j.width,j.height,unsigned(j.passes&0xffffffffu),unsigned(j.passes>>32)};for(unsigned i=0;i<12;++i)delta::W32(p+4*i,words[i]);return true;}
inline bool Decode(const unsigned char* p,unsigned n,Job& j){if(!p||n!=kJobBytes||delta::R32(p)!=kVersion||delta::R32(p+4)!=kJobBytes)return false;j={delta::R32(p+8),delta::R32(p+12),delta::R32(p+16),delta::R32(p+20),delta::R32(p+24),delta::R32(p+28),delta::R32(p+32),delta::R32(p+36),delta::U64(delta::R32(p+40))|(delta::U64(delta::R32(p+44))<<32)};return Valid(j);}
inline bool ValidIprPasses(const unsigned char* p,unsigned n){if(!p||n!=8)return false;const delta::U64 m=delta::U64(delta::R32(p))|(delta::U64(delta::R32(p+4))<<32);return (m&~aov::ConnectedMask())==0;}
} // namespace cinecycles::render
