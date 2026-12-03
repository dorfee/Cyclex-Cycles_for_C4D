// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
// Adds the OpenEXR `chromaticities` header attribute to a finished single-part EXR.
// Cinema's EXR encoder writes no colour-space tag, so viewers assume Rec.709 primaries even for
// ACEScg data. Only the header grows: the chunk offset table (absolute file offsets) is shifted by
// the inserted bytes, pixel chunks are copied unchanged. Anything unexpected leaves the file as is.
namespace cinecycles::exr_tag {
using namespace cinema;
enum class Primaries:Int32 {None=0,Rec709=1,AP1=2,AP0=3,Rec2020=4};
// Chosen from the OCIO name of the colour space the pixels are written in.
inline Primaries PrimariesFor(const String& label) {
 const String l=label.ToLower();Int32 at=0;
 if(l.FindFirst(String("2065"),&at))return Primaries::AP0;
 if(l.FindFirst(String("acescg"),&at))return Primaries::AP1;
 if(l.FindFirst(String("2020"),&at)||l.FindFirst(String("2100"),&at))return Primaries::Rec2020;
 if(l.FindFirst(String("p3"),&at)||l.FindFirst(String("adobe"),&at)||l.FindFirst(String("prophoto"),&at))return Primaries::None;
 return Primaries::Rec709;
}
inline const char* Name(Primaries p) {
 switch(p){case Primaries::AP0:return "ACES2065-1 (AP0)";case Primaries::AP1:return "ACEScg (AP1)";case Primaries::Rec2020:return "Rec.2020";
  case Primaries::Rec709:return "Rec.709/sRGB";default:return "";}
}
// Returns true when the tag was written, false when the file was left untouched (already tagged,
// multipart/deep, unknown layout). Errors are real I/O failures; the caller reports them.
inline maxon::Result<Bool> Tag(const Filename& file,Primaries primaries) {
 iferr_scope;
 if(primaries==Primaries::None)return false;
 maxon::BaseArray<UChar> in;
 {
  AutoAlloc<BaseFile> f;
  if(!f||!f->Open(file,FILEOPEN::READ))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot reopen the EXR to tag it."_s);
  const Int64 length=f->GetLength();
  if(length<64||length>Int64(2000000000))return false;
  in.Resize(Int(length)) iferr_return;
  if(f->ReadBytes(in.GetFirst(),Int(length))!=Int(length))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot read the EXR to tag it."_s);
 }
 const Int size=in.GetCount();
 if(in[0]!=0x76||in[1]!=0x2f||in[2]!=0x31||in[3]!=0x01)return false;
 if(in[5]&(0x08|0x10))return false; // deep or multipart: not handled
 // Walk the attributes; stop at the header's terminating zero byte.
 Int p=8;
 while(p<size&&in[p]!=0) {
  Int nameEnd=p;while(nameEnd<size&&in[nameEnd]!=0)++nameEnd;
  if(nameEnd-p==14&&memcmp(in.GetFirst()+p,"chromaticities",14)==0)return false; // keep the author's tag
  Int typeEnd=nameEnd+1;while(typeEnd<size&&in[typeEnd]!=0)++typeEnd;
  if(typeEnd+5>size)return false;
  const UInt32 attributeSize=UInt32(in[typeEnd+1])|UInt32(in[typeEnd+2])<<8|UInt32(in[typeEnd+3])<<16|UInt32(in[typeEnd+4])<<24;
  p=typeEnd+5+Int(attributeSize);
 }
 if(p>=size)return false;
 const Int headerEnd=p+1; // first byte after the terminator = start of the offset table
 if(headerEnd+8>size)return false;
 UInt64 first=0;for(Int i=0;i<8;++i)first|=UInt64(in[headerEnd+i])<<(8*i);
 // The first chunk follows the table directly, so (first - headerEnd) / 8 is the table length.
 if(first<UInt64(headerEnd+8)||first>UInt64(size)||(first-UInt64(headerEnd))%8!=0)return false;
 const Int tableCount=Int((first-UInt64(headerEnd))/8);
 static const Float32 table[5][8]={{0,0,0,0,0,0,0,0},
  {.64f,.33f,.30f,.60f,.15f,.06f,.3127f,.3290f},          // Rec.709
  {.713f,.293f,.165f,.830f,.128f,.044f,.32168f,.33767f},  // ACEScg AP1
  {.7347f,.2653f,0.f,1.f,.0001f,-.0770f,.32168f,.33767f}, // ACES2065-1 AP0
  {.708f,.292f,.170f,.797f,.131f,.046f,.3127f,.3290f}};   // Rec.2020
 const Float32* v=table[Int(primaries)];
 maxon::BaseArray<UChar> attribute;
 const char* label="chromaticities";
 for(Int pass=0;pass<2;++pass) { // attribute name, then attribute type (both "chromaticities")
  for(const char* c=label;*c;++c) { attribute.Append(UChar(*c)) iferr_return; }
  attribute.Append(UChar(0)) iferr_return;
 }
 for(Int i=0;i<4;++i) { attribute.Append(UChar((32>>(8*i))&0xff)) iferr_return; } // 32 bytes of data
 for(Int k=0;k<8;++k) {
  UInt32 bits;memcpy(&bits,&v[k],4);
  for(Int i=0;i<4;++i) { attribute.Append(UChar((bits>>(8*i))&0xff)) iferr_return; }
 }
 const Int delta=attribute.GetCount();
 maxon::BaseArray<UChar> out;out.Resize(size+delta) iferr_return;
 memcpy(out.GetFirst(),in.GetFirst(),size_t(p));                         // header up to the terminator
 memcpy(out.GetFirst()+p,attribute.GetFirst(),size_t(delta));            // new attribute
 memcpy(out.GetFirst()+p+delta,in.GetFirst()+p,size_t(size-p));          // terminator, table, chunks
 for(Int k=0;k<tableCount;++k) {
  UChar* e=out.GetFirst()+headerEnd+delta+k*8;
  UInt64 offset=0;for(Int i=0;i<8;++i)offset|=UInt64(e[i])<<(8*i);
  if(offset==0)continue; // unwritten chunk
  offset+=UInt64(delta);for(Int i=0;i<8;++i)e[i]=UChar((offset>>(8*i))&0xff);
 }
 // Write beside the original, then swap, so a failed write never damages the source.
 Filename tagged=file;tagged.SetSuffix(String());tagged.SetFile(tagged.GetFileString()+String("_tag.exr"));
 if(GeFExist(tagged))GeFKill(tagged);
 {
  AutoAlloc<BaseFile> f;
  if(!f||!f->Open(tagged,FILEOPEN::WRITE)){return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot create the tagged EXR."_s);}
  const Bool ok=f->WriteBytes(out.GetFirst(),out.GetCount());f->Close();
  if(!ok){GeFKill(tagged);return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot write the tagged EXR."_s);}
 }
 if(!GeFKill(file)||!GeFRename(tagged,file)){return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Cannot replace the EXR with its tagged copy."_s);}
 return true;
}
}
