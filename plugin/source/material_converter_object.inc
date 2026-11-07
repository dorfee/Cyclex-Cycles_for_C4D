// SPDX-License-Identifier: GPL-3.0-or-later
// Public Trsobject type and parameter IDs from the installed Redshift
// res/description/trsobject.h (2026/2027). No RS implementation/API dependency.
#ifdef GetObject
#undef GetObject // windows.h maps it to GetObjectW; BaseTag::GetObject is meant here.
#endif
static maxon::Result<Int32> RsObjectInteger(BaseTag *tag,Int32 id)
{
 iferr_scope;
 GeData value;
 if(!tag->GetParameter(CreateDescID(DescLevel(id)),value,DESCFLAGS_GET::NONE) ||
    (value.GetType()!=DA_LONG && value.GetType()!=DA_LLONG))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot read RS Object parameter ")+String::IntToString(id)+String(" on ")+tag->GetObject()->GetName());
 const Int64 number=value.GetType()==DA_LLONG?value.GetInt64():value.GetInt32();
 if(number<0 || number>2147483647)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"RS Object parameter outside supported range."_s);
 return Int32(number);
}
// Called on an owned detached target before publication. Animated RS tags must
// be rejected by GatherSceneTags: static values are not animation transfer.
static maxon::Result<void> PrepareRsObjectTag(BaseTag *source,BaseTag *target,String& report)
{
 iferr_scope;
 auto& data=target->GetDataInstanceRef();
 const Int32 visibility=RsObjectInteger(source,2999) iferr_return;
 if(visibility)
 {
  const Int32 secondary=RsObjectInteger(source,2001) iferr_return;
  const Int32 from[]={2000,2010,2006,2007,2001,2002};
  for(Int32 i=0;i<6;++i)
  {
   const Int32 visible=RsObjectInteger(source,from[i]) iferr_return;
   data.SetBool(CC_OBJECT_RAY_CAMERA+i,visible && (i==0 || i==5 || secondary));
  }
  data.SetBool(CC_OBJECT_OVERRIDE_VISIBILITY,true);
  data.SetInt32(CC_OBJECT_SEEDED_GROUPS,data.GetInt32(CC_OBJECT_SEEDED_GROUPS)|1);
  report+="  [APPROXIMATION] RS primary/secondary/reflection/refraction/GI visibility mapped to Cycles ray masks; volume follows secondary. RS caster/receiver controls have no identical Cycles mapping.\n"_s;
 }
 const Int32 objectId=RsObjectInteger(source,1999) iferr_return;
 if(objectId)
 {
  const Int32 id=RsObjectInteger(source,1000) iferr_return;
  data.SetInt32(CC_OBJECT_PASS_ID,id);data.SetBool(CC_OBJECT_OVERRIDE_ID,true);
  data.SetInt32(CC_OBJECT_SEEDED_GROUPS,data.GetInt32(CC_OBJECT_SEEDED_GROUPS)|8);
 }
 report+=String("  [RS OBJECT] ")+source->GetObject()->GetName()+String(" -> Cyclex Object; visibility=")+String::IntToString(visibility)+
  String(" ID=")+String::IntToString(objectId)+String(". Original RS tag retained; existing Cyclex tags are never overwritten.\n");
 report+="  [NOT TRANSFERRED] Matte/shadow catcher, tessellation/displacement, motion blur, trace sets, curves/particles and per-lobe caster/receiver settings remain in RS. No unsupported parameter is activated in Cyclex. Static capture only.\n"_s;
 return maxon::OK;
}
