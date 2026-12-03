// SPDX-License-Identifier: GPL-3.0-or-later
// Converter-only input decoding policy. No pixel transform or worker change.
enum class TextureColorPolicy { Source=0, Auto=1 };
struct TextureAuditRow { String material,texture,source,target,decision; };
struct ConversionReport
{
 maxon::BaseArray<TextureAuditRow> textures;
 String summary;
 Int omittedTextures=0;
 Bool cancelled=false,changed=false;
};
static String TextureSpaceName(const String& space)
{
 if(space=="srgb"_s)return "sRGB"_s;
 if(space=="linear_srgb"_s)return "Linear sRGB"_s;
 if(space=="acescg"_s)return "ACEScg"_s;
 if(space=="non_color"_s)return "Non-Color / Raw"_s;
 return "Auto"_s;
}
// Capture source color metadata before an images-only fallback discards fields.
// Conflicting uses of one file must not turn into an arbitrary fallback profile.
static void RememberTextureSpaces(Plan& plan)
{
 const auto remember=[&](const Field& field)
 {
  if(field.image.IsEmpty())return;
  const auto reference=SourceImageReference(plan,field.image);
  for(auto& image:plan.sourceImages)
  {
   if(image.url!=reference)continue;
   const String label=field.sourceColorspace.IsPopulated()?field.sourceColorspace:TextureSpaceName(field.colorspace);
   // The inventory has one loose node per URL. Prefer a color use when that
   // same URL is also used as data; active uses keep separate Field metadata.
   if(image.hasColorspace && image.colorspaceIsData!=field.data)
   {
    if(field.data)continue;
    image.hasColorspace=false;image.ambiguousColorspace=false;
   }
   const String encoding=field.data?String("non_color"):field.colorspace;
   const Bool unsupported=!field.data && field.unsupportedColorspace;
   if(image.hasColorspace && (image.colorspace!=encoding || image.unsupportedColorspace!=unsupported || (unsupported && image.sourceColorspace!=label)))
    image.ambiguousColorspace=true;
   else
   {image.colorspace=encoding;image.sourceColorspace=label;image.unsupportedColorspace=unsupported;image.colorspaceIsData=field.data;image.hasColorspace=true;}
  }
 };
 for(const auto& field:plan.fields)remember(field);
 for(const auto& expression:plan.expressions)if(expression.kind==1)remember(expression.image);
}
static maxon::Result<Bool> ApplyTextureColorPolicy(Plan& plan,TextureColorPolicy policy,ConversionReport& result)
{
 iferr_scope;
 Bool valid=true;
 const Int firstRow=result.textures.GetCount();
 const auto apply=[&](Field& field,const String& context)->maxon::Result<void>
 {
  iferr_scope;
  if(field.image.IsEmpty())return maxon::OK;
  Bool ambiguous=false;
  // Only a synthetic filename fallback may borrow metadata by URL. An original
  // node with no explicit profile must keep its own Auto, even if another node
  // reads the same file with a different explicit profile.
  if(plan.textureSet && field.sourceColorspace.IsEmpty() && !field.data)
  {
   const auto reference=SourceImageReference(plan,field.image);
   for(const auto& image:plan.sourceImages)if(image.url==reference && image.hasColorspace)
   {
    field.colorspace=image.colorspace;field.sourceColorspace=image.sourceColorspace;
    field.unsupportedColorspace=image.unsupportedColorspace;ambiguous=image.ambiguousColorspace;break;
   }
  }
  const String source=ambiguous?String("Conflicting source profiles"):
   (field.sourceColorspace.IsPopulated()?field.sourceColorspace:TextureSpaceName(field.colorspace));
  String decision;
  const Bool blocked=policy==TextureColorPolicy::Source && !field.data && (field.unsupportedColorspace || ambiguous);
  if(field.data){field.colorspace="non_color"_s;decision="Data channel"_s;}
  else if(policy==TextureColorPolicy::Auto){field.colorspace="auto"_s;decision="Image Texture Auto (explicit choice)"_s;}
  else if(blocked)
  {
   // One unknown profile must not drop the whole material: this texture falls
   // back to Image Texture Auto and the report names it for manual review.
   field.colorspace="auto"_s;decision="Unknown source profile -> Auto (verify)"_s;
   plan.details+=String("  [COLOR SPACE APPROXIMATION] ")+context+String(" | ")+source+String("; decoded as Auto. Set the Image node Color Space manually if the result differs.\n");
  }
  else decision=field.colorspace=="auto"_s?String("No explicit source profile -> Auto"):String("Preserved from source node");
  const String target=TextureSpaceName(field.colorspace);
  const String texture=ImageDisplayName(field.image)+String(" / ")+context;
  if(result.textures.GetCount()<2000)
   {result.textures.Append(TextureAuditRow{plan.source->GetName(),texture,source,target,decision}) iferr_return;}
  else ++result.omittedTextures;
  plan.details+=String("  [TEXTURE INPUT] ")+texture+String(" | ")+source+String(" -> ")+target+String(" | ")+decision+String("\n");
  return maxon::OK;
 };
 for(auto& field:plan.fields)
  {apply(field,field.path.IsPopulated()?field.path:String(field.port?field.port:"Image")) iferr_return;}
 for(auto& expression:plan.expressions)if(expression.kind==1)
  {apply(expression.image,expression.image.path.IsPopulated()?expression.image.path:String("Shader image")) iferr_return;}
 // Inventory-only nodes have no active destination. Preserve their known input
 // profile too, rather than losing it when the supported Surface was discarded.
 for(auto& image:plan.sourceImages)
 {
  Bool connected=false;
  for(const auto& field:plan.fields)if(field.image.IsPopulated() && SourceImageReference(plan,field.image)==image.url){connected=true;break;}
  if(!connected)for(const auto& expression:plan.expressions)
   if(expression.kind==1 && expression.image.image.IsPopulated() && SourceImageReference(plan,expression.image.image)==image.url){connected=true;break;}
  if(connected)continue;
  Field loose;loose.image=image.url;loose.colorspace=image.colorspace;loose.data=image.colorspaceIsData;
  loose.sourceColorspace=image.ambiguousColorspace?String("Conflicting source profiles"):image.sourceColorspace;
  loose.unsupportedColorspace=image.unsupportedColorspace || image.ambiguousColorspace;
  apply(loose,"Unconnected source image"_s) iferr_return;
  image.colorspace=loose.colorspace;
 }
 if(!valid)for(Int i=firstRow;i<result.textures.GetCount();++i)
 {result.textures[i].target="Not converted"_s;result.textures[i].decision+="; material skipped"_s;}
 return valid;
}
