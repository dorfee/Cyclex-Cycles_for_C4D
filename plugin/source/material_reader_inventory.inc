// SPDX-License-Identifier: GPL-3.0-or-later
// Reference-only inventory, deliberately independent of the translated graph.
maxon::Result<void> NativeImageUses(Plan&,BaseShader*,const String&,maxon::BaseArray<BaseShader*>&,UInt32);
static maxon::Result<void> LayerImageUses(Plan& p,LayerShaderLayer *layer,const String& path,maxon::BaseArray<BaseShader*>& visiting,UInt32 depth)
{
 iferr_scope;
 if(depth>=32)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Layer inventory depth limit."));
 UInt32 count=0;
 for(;layer;layer=layer->GetNext())
 {
  if(++count>1024)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Layer inventory cycle/limit."));
  const String here=path+String(" / Layer ")+layer->GetName(p.source->GetDocument());GeData value;
  if(layer->GetType()==TypeFolder)
  {
   if(layer->GetParameter(LAYER_S_PARAM_FOLDER_FIRSTCHILD,value))
   {LayerImageUses(p,static_cast<LayerShaderLayer*>(value.GetVoid()),here,visiting,depth+1) iferr_return;}
  }
  else { if(layer->GetType()==TypeShader && layer->GetParameter(LAYER_S_PARAM_SHADER_LINK,value))
  {
   auto *link=static_cast<BaseLink*>(value.GetVoid());auto *node=link?link->GetLink(p.source->GetDocument()):nullptr;
   if(node && node->IsInstanceOf(Xbase))
   {NativeImageUses(p,static_cast<BaseShader*>(node),here,visiting,depth+1) iferr_return;}
  } }
 }
 return maxon::OK;
}
maxon::Result<void> NativeImageUses(Plan& p,BaseShader *shader,const String& path,maxon::BaseArray<BaseShader*>& visiting,UInt32 depth)
{
 iferr_scope;
 if(!shader || depth>=32)return maxon::OK;
 for(auto *v:visiting)if(v==shader)return maxon::OK;
 visiting.Append(shader) iferr_return;finally{iferr(visiting.Erase(visiting.GetCount()-1)) {}};
 const String here=path+String(" / ")+shader->GetName();
 if(shader->IsInstanceOf(Xbitmap))
 {
  const auto file=NativeParameter(shader,BITMAPSHADER_FILENAME) iferr_return;
  if(file.GetType()==DA_FILENAME) {RememberImage(p,cinema::MaxonConvert(file.GetFilename(),MAXONCONVERTMODE::NONE),here) iferr_return;}
 }
 if(shader->IsInstanceOf(Xlayer)) {LayerImageUses(p,static_cast<LayerShader*>(shader)->GetFirstLayer(),here,visiting,depth+1) iferr_return;}
 const auto& data=shader->GetDataInstanceRef();
 for(Int32 i=0;data.GetIndexId(i)!=NOTOK;++i)
 {
  const Int32 id=data.GetIndexId(i);const GeData value=data.GetData(id);
  if(value.GetType()!=DA_ALIASLINK)continue;
  auto *node=value.GetLink(p.source->GetDocument());
  if(node && node->IsInstanceOf(Xbase))
  {NativeImageUses(p,static_cast<BaseShader*>(node),here+String(" / parameter=")+String::IntToString(id),visiting,depth+1) iferr_return;}
 }
 return maxon::OK;
}
static maxon::Result<void> NativeMaterialImageUses(Plan& p)
{
 iferr_scope;
 const auto& data=p.source->GetDataInstanceRef();maxon::BaseArray<BaseShader*> visiting;
 for(Int32 i=0;data.GetIndexId(i)!=NOTOK;++i)
 {
  const Int32 id=data.GetIndexId(i);const GeData value=data.GetData(id);
  if(value.GetType()!=DA_ALIASLINK)continue;
  auto *node=value.GetLink(p.source->GetDocument());if(!node || !node->IsInstanceOf(Xbase))continue;
  String path=p.source->GetName();
  auto *material=static_cast<Material*>(p.source);
  for(Int32 l=0;l<material->GetReflectionLayerCount();++l)
  {
   auto *layer=material->GetReflectionLayerIndex(l);
   if(layer && id>=layer->GetDataID() && id<layer->GetDataID()+REFLECTION_LAYER_LAYER_SIZE)
    path+=String(" / Reflectance '")+layer->GetName()+String("' layer=")+String::IntToString(layer->GetLayerID())+String(" data=")+String::IntToString(layer->GetDataID());
  }
  NativeImageUses(p,static_cast<BaseShader*>(node),path+String(" / parameter=")+String::IntToString(id),visiting,0) iferr_return;
 }
 return maxon::OK;
}
