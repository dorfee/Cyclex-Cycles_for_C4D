// SPDX-License-Identifier: GPL-3.0-or-later
// Optional approximate texture-set reconstruction; not a foreign graph adapter.
// Public SDK strings/URLs + our existing native B/C nodes. Unknown/ambiguous
// files remain loose. Sources and limits are recorded in REUSE_MAP.md.
static String ImageDisplayName(const maxon::Url& url)
{
 String name(url.GetName()), text(url.GetUrl());
 Int32 start=0,end=0;
 if (text.FindFirst("?name="_s,&start) || text.FindFirst("&name="_s,&start))
 {
  start+=6;
  if (!text.FindFirst("&"_s,&end,start)) end=Int32(text.GetLength());
  if (end>start) name=text.SubStr(start,end-start);
 }
 return name;
}
static Bool TextureWord(const String& name,const char *word)
{
 const String token(word);Int32 pos=0;Int start=0;
 const auto alnum=[](Utf32Char c)->Bool {return (c>='a' && c<='z') || (c>='0' && c<='9');};
 while (name.FindFirst(token,&pos,start))
 {
  const Int end=pos+token.GetLength();
  if ((!pos || !alnum(name[pos-1])) && (end==name.GetLength() || !alnum(name[end]))) return true;
  start=pos+1;
 }
 return false;
}
// One unique candidate per slot. No nearest filename, material-name or layer
// guessing, and no routing displacement/packed-channel/AO files as base color.
static Int TextureRole(const SourceImage& image)
{
 const String name=ImageDisplayName(image.url).ToLower();
 Bool roles[6] = {
  TextureWord(name,"basecolor") || TextureWord(name,"base_color") || TextureWord(name,"albedo") || TextureWord(name,"diffuse") || TextureWord(name,"color") || TextureWord(name,"colour"),
  TextureWord(name,"roughness") || TextureWord(name,"rough") || TextureWord(name,"glossiness") || TextureWord(name,"gloss"),
  TextureWord(name,"metalness") || TextureWord(name,"metallic"),
  TextureWord(name,"opacity") || TextureWord(name,"alpha") || TextureWord(name,"mask"),
  TextureWord(name,"normal") || TextureWord(name,"normalgl") || TextureWord(name,"normaldx") || TextureWord(name,"nrm"),
  TextureWord(name,"bump") || TextureWord(name,"height")
 };
 if (TextureWord(name,"displacement") || TextureWord(name,"orm") || TextureWord(name,"arm")) return -1;
 Int selected=-1;
 for (Int i=0;i<6;++i) if (roles[i]) {if (selected>=0) return -1;selected=i;}
 return selected;
}
static maxon::Result<void> ConnectTextureSet(Plan& p)
{
 iferr_scope;
 if (!p.imagesOnly) return maxon::OK; // Existing translated values/wires win.
 Int counts[6]={},candidates[6]={};
 for (Int i=0;i<p.sourceImages.GetCount();++i)
 {
  const Int role=TextureRole(p.sourceImages[i]);
  if (role>=0) {++counts[role];candidates[role]=i;}
 }
 const char *ports[]={"base_color","roughness","metallic","alpha","normal","normal"};
 Int connected=0;
 for (Int role=0;role<6;++role)
 {
  if (!counts[role]) continue;
  if (counts[role]!=1)
  {
   p.details+=String("  [TEXTURE SET] Ambiguous ")+String(role==5?"height/bump":ports[role])+String("; candidates stay unconnected.\n");
   continue;
  }
  const auto& source=p.sourceImages[candidates[role]];
  auto& field=p.fields.Append() iferr_return;
  field.port=ports[role];field.image=source.url;field.color=role==0;field.data=role!=0;
  field.normal=role==4;field.bump=role==5;
  field.value=role==4?Vector(.5,.5,1):(role==1?Vector(.5):(role==2?Vector(0):Vector(1)));
  // A filename identifies a guessed channel, not its encoding or gamut.
  // The converter's explicit Source/Auto policy restores known source metadata.
  field.colorspace=role==0?"auto"_s:"non_color"_s;
  const String name=ImageDisplayName(source.url).ToLower();
  if(role==1 && (TextureWord(name,"glossiness") || TextureWord(name,"gloss")))
  {field.multiplier=Vector(-1);field.offset=Vector(1);}
  if (field.normal && (TextureWord(name,"normaldx") || TextureWord(name,"directx"))) field.normalConvention="directx";
  p.details+=String("  [TEXTURE SET APPROXIMATION] ")+ImageDisplayName(source.url)+String(" -> ")+
   String(role==5?"Bump.Height (distance 0.1 cm; adjust manually)":(role==4?"Normal Map -> Normal":ports[role]))+String("\n");
  ++connected;++p.imageCount;
 }
 p.textureSet=connected>0;
 if (p.textureSet)
  p.details+="  [TEXTURE SET] Filenames do not reproduce source layers, correction, curves or displacement. Applying this approximation requires the separate Apply guessed PBR option; image-only fallbacks always preserve assignments.\n"_s;
 return maxon::OK;
}
