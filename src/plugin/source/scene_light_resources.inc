// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside IncrementalScene; safe data observer only, existing async resolver.
maxon::Result<void> ExtendedLightFields(UInt64 id,PointLight& light,LightState& state,Bool& pending)
{
 iferr_scope;
 pending=false;
 if(!motionOnly)
 {
  String image,ies;
  auto resolve=[&](const String& source,String& local)->maxon::Result<Bool>
  {
   iferr_scope;
   if(source.IsEmpty())return true;
   Bool rejected=false;
   Bool ready=false;
   iferr(ready=ResolveLightResource(source,document,state.paths,local,rejected))
   {
    if(!rejected)return err;
    light.warning+=String("Resource unavailable, constant color retained: ")+source+String(" | ")+String(err.ToString())+String(". ");
    local=String();return true;
   }
   if(ready && local.IsPopulated() && !GeFExist(Filename(local)))
   {light.warning+=String("Missing file: ")+source+String("; constant color retained. ");local=String();}
   return ready;
  };
  const Bool colorReady=resolve(light.image,image) iferr_return;
  const Bool iesReady=resolve(light.ies,ies) iferr_return;
  pending=!colorReady||!iesReady;
  if(pending)
  {
   if(!state.pending)
   {
    state.pending=true;++stats.pendingImages;
    if(!referenceOnly){FeedbackContext c;c.document=document->GetDocumentName().GetString();c.epoch=mailbox?mailbox->Epoch():1;c.entity=id;
     state.resources=c;Feedback(FeedbackLevel::Info,"light.loading"_s,String("Resolving light resources: ")+light.image+String(" ")+light.ies,c);}
   }
   return maxon::OK; // Keep last complete light, including its graph and resource pins.
  }
  if(state.pending){state.pending=false;--stats.pendingImages;
   if(!referenceOnly){FeedbackContext c;c.document=document->GetDocumentName().GetString();c.epoch=mailbox?mailbox->Epoch():1;c.entity=id;FeedbackResolved("light.loading"_s,c);}}
  if(light.ies.IsPopulated() && ies.IsEmpty())
  {light.strength=Vector(0);light.warning+="IES emitter disabled until its profile is available; no omnidirectional substitution. "_s;}
  state.image=image;state.ies=ies;
  if(!referenceOnly)
  {
   FeedbackContext c;c.document=document->GetDocumentName().GetString();c.epoch=mailbox?mailbox->Epoch():1;c.entity=id;state.resources=c;
   if(light.warning!=state.warningAudit)
   {
    if(light.warning.IsPopulated())Feedback(FeedbackLevel::Warning,"light.approximation"_s,light.warning,c);
    else FeedbackResolved("light.approximation"_s,c);
    state.warningAudit=light.warning;
   }
   const String resources=(image.IsPopulated() || ies.IsPopulated())?String("color=")+image+String(" IES=")+ies:String();
   if(resources!=state.resourceAudit)
   {
    if(resources.IsPopulated())Feedback(FeedbackLevel::Info,"light.resource"_s,resources,c);
    else FeedbackResolved("light.resource"_s,c);
    state.resourceAudit=resources;
   }
  }
 }
 UChar ext[delta::lighting::kBytes]{};
 Put32(ext,1);Put32(ext+4,light.flags);Put32(ext+8,light.bounces);Put32(ext+12,light.projection);Put32(ext+16,light.colorspace);
 PutFloat(ext+20,light.angle);PutFloat(ext+24,light.blend);PutFloat(ext+28,light.sunAngle);PutFloat(ext+32,light.iesStrength);
 Put32(ext+36,light.falloff);PutFloat(ext+40,light.falloffRadius);
 if(!delta::lighting::Valid(ext,sizeof(ext)))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid LightDesc v1 values."_s);
 Add({id,delta::Light,delta::lighting::kField},ext,sizeof(ext)) iferr_return;
 // kSky goes with every extended light, so a light that stops being a sky clears it.
 SkyField(id,light) iferr_return;
 for(UInt32 field:{delta::lighting::kImage,delta::lighting::kIes})
 {
  const String& text=field==delta::lighting::kImage?state.image:state.ies;
  const Int length=text.GetCStringLen(STRINGENCODING::UTF8);
  if(length<0 || length>=delta::lighting::kMaxPath)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Light resource path too long."_s);
  Bytes bytes;bytes.Resize(length+1) iferr_return;text.GetCString(reinterpret_cast<Char*>(bytes.GetFirst()),length+1,STRINGENCODING::UTF8);
  Add({id,delta::Light,field},bytes.GetFirst(),bytes.GetCount()) iferr_return;
 }
 return maxon::OK;
}
maxon::Result<void> SkyField(UInt64 id,const PointLight& light)
{
 iferr_scope;
 UChar sky[delta::lighting::kSkyBytes]{};
 Put32(sky,delta::lighting::kSkyVersion);Put32(sky+4,light.skyModel);
 Put32(sky+8,(light.sky?delta::lighting::Enabled:0)|(light.skySunDisc?delta::lighting::SunDisc:0));
 PutFloat(sky+12,light.skyTurbidity);PutFloat(sky+16,light.skyGroundAlbedo);PutFloat(sky+20,light.skyOzone);
 PutFloat(sky+24,light.skySunSize);PutFloat(sky+28,light.skySunIntensity);
 PutFloat(sky+32,light.skySun.x);PutFloat(sky+36,light.skySun.y);PutFloat(sky+40,light.skySun.z);
 if(!delta::lighting::ValidSky(sky,sizeof(sky)))return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid light sky values."_s);
 Add({id,delta::Light,delta::lighting::kSky},sky,sizeof(sky)) iferr_return;
 return maxon::OK;
}
