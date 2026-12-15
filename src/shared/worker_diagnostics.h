// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene_delta_wire.h"
namespace cinecycles::diagnostic
{
// Optional, negotiated observations. Never scene edits, ACKs or fatal Error packets.
constexpr unsigned kFeature=1u<<25, kMessage=19, kVersion=1, kHeader=80, kMaxBytes=2048;
// Progress: keepalive while a revision prepares without frames; it also resets the client's silence timeout.
enum Kind : unsigned { Binding=1, Image=2, Light=3, Overflow=4, Progress=5 };
enum State : unsigned { Warning=1, Restored=2, Info=3 };
inline bool Utf8(const unsigned char *p,unsigned n)
{
 for(unsigned i=0;i<n;)
 {
  const unsigned first=p[i++];if(first<0x80)continue;
  unsigned tail=0,code=0,minimum=0;
  if(first>=0xc2 && first<=0xdf){tail=1;code=first&31;minimum=0x80;}
  else if(first>=0xe0 && first<=0xef){tail=2;code=first&15;minimum=0x800;}
  else if(first>=0xf0 && first<=0xf4){tail=3;code=first&7;minimum=0x10000;}
  else return false;
  if(n-i<tail)return false;
  while(tail--){const unsigned c=p[i++];if((c&0xc0)!=0x80)return false;code=(code<<6)|(c&63);}
  if(code<minimum || code>0x10ffff || (code>=0xd800 && code<=0xdfff))return false;
 }
 return true;
}
inline bool Valid(const unsigned char *p,unsigned n)
{
 if(!p || n<=kHeader || n>kMaxBytes || delta::R32(p)!=kVersion ||
    delta::R32(p+4)<Binding || delta::R32(p+4)>Progress ||
    delta::R32(p+8)<Warning || delta::R32(p+8)>Info ||
    delta::R32(p+72)!=n-kHeader || delta::R32(p+76) || p[n-1]) return false;
 for(unsigned i=kHeader;i+1<n;++i) if(!p[i])return false;
 return Utf8(p+kHeader,n-kHeader-1);
}
}
