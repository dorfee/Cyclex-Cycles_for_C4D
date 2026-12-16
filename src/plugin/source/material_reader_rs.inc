// SPDX-License-Identifier: GPL-3.0-or-later
// Read public graph links; SDK Material Exchange remains the parameter adapter.
// Port identifiers cross-checked against local public Redshift graph exports.
static maxon::Result<maxon::Id> RsAsset(const maxon::GraphNode& node)
{ iferr_scope;const auto a=node.GetValue(maxon::nodes::AssetId).GetValueOrDefault() iferr_return;return a.Get<0>(); }
static maxon::Result<maxon::GraphNode> RsPort(const maxon::GraphNode& node,const maxon::Id& asset,const char *suffix)
{ return node.GetInputs().FindChild(maxon::Id::GetConcatenated(asset.GetCString(),".",suffix)); }
// Maxon asset materials wrap RS nodes in groups (no asset id) and route values through
// net.maxon.node.type / reroute pass-throughs. Follow a wire across those boundaries to
// the producing output port of a real node. An unconnected group input (or pass-through
// input) ends the chain: that INPORT holds the value the group exposes. Invalid = unlinked.
static maxon::Result<maxon::GraphNode> RsResolve(const maxon::GraphNode& input,Bool *rejected)
{
 iferr_scope;
 maxon::GraphNode wire=ImageSource(input,rejected) iferr_return;
 for(Int step=0;step<64 && wire.IsValid();++step)
 {
  if(wire.GetKind()==maxon::NODE_KIND::INPORT)
  {
   // A group input seen from inside: continue outside the group, or stop at its value.
   const auto outside=ImageSource(wire,rejected) iferr_return;
   if(!outside.IsValid())return wire;
   wire=outside;continue;
  }
  if(wire.GetKind()!=maxon::NODE_KIND::OUTPORT)return wire;
  const auto node=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
  const auto asset=RsAsset(node) iferr_return;
  if(asset.IsEmpty())
  {
   // Group output: its value comes from the inner node wired to it.
   const auto inner=ImageSource(wire,rejected) iferr_return;
   if(!inner.IsValid())return maxon::GraphNode();
   wire=inner;continue;
  }
  if(asset==maxon::Id("net.maxon.node.type") || asset==maxon::Id("net.maxon.node.reroute"))
  {
   const auto in=node.GetInputs().FindChild(maxon::Id("in")) iferr_return;
   if(!in.IsValid())return maxon::GraphNode();
   const auto next=ImageSource(in,rejected) iferr_return;
   if(!next.IsValid())return in;
   wire=next;continue;
  }
  return wire;
 }
 if(wire.IsValid())return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"RS group/reroute chain is too deep."_s);
 return wire;
}
// The producing output port, or invalid when the input is unlinked or ends at a group value.
static maxon::Result<maxon::GraphNode> RsSource(const maxon::GraphNode& input,Bool *rejected)
{
 iferr_scope;
 const auto wire=RsResolve(input,rejected) iferr_return;
 if(wire.IsValid() && wire.GetKind()==maxon::NODE_KIND::OUTPORT)return wire;
 return maxon::GraphNode();
}
static maxon::Result<Vector> RsConstant(const maxon::GraphNode& input,const Vector& fallback)
{
 iferr_scope;
 if(!input.IsValid()) return fallback;
 // A port fed by a group input takes the value exposed on that group.
 maxon::GraphNode port=input;
 if(input.GetKind()==maxon::NODE_KIND::INPORT)
 {
  Bool rejected=false;const auto holder=RsResolve(input,&rejected) iferr_return;
  if(holder.IsValid() && holder.GetKind()==maxon::NODE_KIND::INPORT)port=holder;
 }
 const auto data=port.GetValue(maxon::PortValue,maxon::DataType::DefaultValue()) iferr_return;
 Vector out;
 const auto stored=data.Get<maxon::Data>() iferr_return;
 const Bool numeric=MathVector(stored,out) iferr_return;
 if(numeric) return out;
 if(data.GetType()==maxon::GetDataType<maxon::Float32>()) {const auto v=data.Get<maxon::Float32>() iferr_return;return Vector(v);}
 // RS enum ports are Int64 in the public C4D graph, even for values 0/1.
 if (data.GetType() == maxon::GetDataType<maxon::Int64>())
 {
  const auto v = data.Get<maxon::Int64>() iferr_return;
  return Vector(Float(v));
 }
 if(data.GetType()==maxon::GetDataType<maxon::Int32>()) {const auto v=data.Get<maxon::Int32>() iferr_return;return Vector(v);}
 if(data.GetType()==maxon::GetDataType<maxon::Bool>()) {const auto v=data.Get<maxon::Bool>() iferr_return;return Vector(v?1:0);}
 return fallback;
}
// Constant value of a parameter port, folding the small math chains asset materials
// use to derive projection settings (e.g. Scale = 1 / Size, Rotation radians -> degrees).
// Sets varying when the value depends on a texture or an unsupported node.
static maxon::Result<Vector> RsNumber(const maxon::GraphNode& port,const Vector& fallback,Bool& varying,UInt32 depth=0)
{
 iferr_scope;
 if(!port.IsValid())return fallback;
 if(depth>=16){varying=true;return fallback;}
 Bool rejected=false;const auto wire=RsSource(port,&rejected) iferr_return;
 if(!wire.IsValid())return RsConstant(port,fallback);
 const auto node=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
 const auto asset=RsAsset(node) iferr_return;
 const auto in=[&](const char *suffix,const Vector& value)->maxon::Result<Vector>
 {iferr_scope;const auto p=RsPort(node,asset,suffix) iferr_return;return RsNumber(p,value,varying,depth+1);};
 const String name=String(asset.ToString());
 const auto is=[&](const char *core,const char *vector)->Bool
 {return name==String("com.redshift3d.redshift4c4d.nodes.core.")+String(core) || (vector && name==String("com.redshift3d.redshift4c4d.nodes.core.")+String(vector));};
 if(is("rsmathdiv","rsmathdivvector"))
 {
  const Vector a=in("input1",Vector(1)) iferr_return;const Vector b=in("input2",Vector(1)) iferr_return;
  return Vector(b.x!=0?a.x/b.x:0,b.y!=0?a.y/b.y:0,b.z!=0?a.z/b.z:0);
 }
 if(is("rsmathmul","rsmathmulvector"))
 {const Vector a=in("input1",Vector(1)) iferr_return;const Vector b=in("input2",Vector(1)) iferr_return;return Vector(a.x*b.x,a.y*b.y,a.z*b.z);}
 if(is("rsmathadd","rsmathaddvector"))
 {const Vector a=in("input1",Vector(0)) iferr_return;const Vector b=in("input2",Vector(0)) iferr_return;return a+b;}
 if(is("rsmathsub","rsmathsubvector"))
 {const Vector a=in("input1",Vector(0)) iferr_return;const Vector b=in("input2",Vector(0)) iferr_return;return a-b;}
 if(is("rsmathinv","rsmathinvvector"))
 {const Vector a=in("input",Vector(0)) iferr_return;return Vector(1)-a;}
 if(is("rsmathrange",nullptr))
 {
  const Vector x=in("input",Vector(0)) iferr_return;
  const Vector oldMin=in("old_min",Vector(0)) iferr_return;const Vector oldMax=in("old_max",Vector(1)) iferr_return;
  const Vector newMin=in("new_min",Vector(0)) iferr_return;const Vector newMax=in("new_max",Vector(1)) iferr_return;
  const Vector clamp=in("clamp",Vector(0)) iferr_return;
  const Float span=oldMax.x-oldMin.x;Float t=span!=0?(x.x-oldMin.x)/span:0;
  if(clamp.x!=0)t=ClampValue(t,Float(0),Float(1));
  return Vector(newMin.x+t*(newMax.x-newMin.x));
 }
 if(name==String("com.redshift3d.redshift4c4d.nodes.core.rscolorconstant"))
 {const auto c=RsPort(node,asset,"color") iferr_return;return RsConstant(c,fallback);}
 varying=true;return RsConstant(port,fallback);
}
// Collect connected ports, including nested bundle inputs. Count the actual
// active wires before deciding whether a one-input approximation is unambiguous.
static maxon::Result<void> RsLinkedInputs(const maxon::GraphNode& root,maxon::BaseArray<maxon::GraphNode>& inputs,UInt32 depth=0)
{
 iferr_scope;
 if(depth>=16 || inputs.GetCount()>=128)
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("RS connected-input hierarchy limit."));
 if(root.GetKind()==maxon::NODE_KIND::INPORT)
 {
  Bool rejected=false;const auto wire=RsSource(root,&rejected) iferr_return;
  if(wire.IsValid()){inputs.Append(root) iferr_return;return maxon::OK;}
 }
 root.GetChildren([&](const maxon::GraphNode& child)->maxon::Result<Bool>
 {iferr_scope;RsLinkedInputs(child,inputs,depth+1) iferr_return;return true;}) iferr_return;
 return maxon::OK;
}
static maxon::Result<Bool> RsFileField(Plan& p,const maxon::GraphNode& node,const maxon::Id& asset,Field& field,const String& path)
{
 iferr_scope;
 const auto bundle=RsPort(node,asset,"tex0") iferr_return;
 if(!bundle.IsValid())return false;
 const auto file=bundle.FindChild(maxon::Id("path")) iferr_return;
 if(!file.IsValid())return false;
 const auto data=file.GetValue(maxon::PortValue,maxon::DataType::DefaultValue()) iferr_return;
 if(data.GetType()==maxon::GetDataType<maxon::Url>()){field.image=data.Get<maxon::Url>() iferr_return;}
 else if(data.GetType()==maxon::GetDataType<maxon::String>())
 {const auto value=data.Get<maxon::String>() iferr_return;field.image.SetUrl(value,true) iferr_return;}
 else {Issue(p,path+String(" unknown image URL datatype; reference inventory retained."));return false;}
 if(field.image.IsEmpty())return false;
 const auto color=bundle.FindChild(maxon::Id("colorspace")) iferr_return;
 if(color.IsValid())
 {
  const auto space=color.GetValue(maxon::PortValue,maxon::DataType::DefaultValue()) iferr_return;
  String source;
  if(space.GetType()==maxon::GetDataType<maxon::String>())
  { const auto value=space.Get<maxon::String>() iferr_return;source=String(value); }
  else source=String(space.ToString());
  field.sourceColorspace=source;
  const String name=source.ToUpper();
  const auto contains=[&](const char *token)->Bool {Int32 found=0;return name.FindFirst(String(token),&found);};
  // Preserve an explicitly linear Rec.709/sRGB source; generic "Linear" may
  // mean the RS rendering space (e.g. ACEScg) and cannot be assumed Rec.709.
  // Names from the RS/Cinema ACES studio config, Blender and OCIO builtin aliases.
  const Bool linear=contains("LINEAR") || contains("LIN_") || contains("LIN ");
  const Bool rec709=contains("SRGB") || contains("REC.709") || contains("REC709");
  if(contains("RAW") || contains("NON-COLOR") || contains("NON_COLOR") || contains("NONCOLOR") || name==String("DATA"))field.colorspace="non_color"_s;
  else if(contains("ACESCG") || contains("AP1"))field.colorspace="acescg"_s;
  else if(!contains("ACES") && linear && rec709)field.colorspace="linear_srgb"_s;
  else if(!linear && !contains("ACES") && contains("SRGB"))field.colorspace="srgb"_s;
  else if(source.IsPopulated() && !contains("AUTO"))
  {field.unsupportedColorspace=true;Issue(p,path+String(" unsupported explicit image color space '")+source+String("'; image link retained with adapter fallback. No source-gamut conversion was applied."));}
 }
 field.path=path;
 RememberImage(p,field.image,path) iferr_return;
 return true;
}
maxon::Result<void> RetainRsInputs(Plan&,const maxon::GraphNode&,const Field&,const String&,maxon::BaseArray<maxon::NodePath>&,UInt32);
static maxon::Result<Int> RsExpression(Plan& p,const maxon::GraphNode& input,const Field& target,const String& sourcePath,maxon::BaseArray<maxon::NodePath>& visiting,UInt32 depth=0)
{
 iferr_scope;
 if(!input.IsValid()) return -1;
 if(depth>=32) {Issue(p,sourcePath+String(" RS expression depth limit; slot constant."));return -1;}
 Bool rejected=false;
 const auto wire=RsSource(input,&rejected) iferr_return;
 if(!wire.IsValid()) return -1;
 const auto node=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
 const auto nodePath=node.GetPath();
 for(const auto& v:visiting)if(v==nodePath){Issue(p,sourcePath+String(" cyclic RS graph; slot constant."));return -1;}
 visiting.Append(nodePath) iferr_return;finally{iferr(visiting.Erase(visiting.GetCount()-1)) {}};
 const auto asset=RsAsset(node) iferr_return;
 const String here=sourcePath+String(" / ")+String(asset.ToString());
 const String previousPath=p.diagnosticPath;p.diagnosticPath=here;finally{p.diagnosticPath=previousPath;};
 const maxon::Id texture("com.redshift3d.redshift4c4d.nodes.core.texturesampler");
 if(asset==texture)
 {
  Expression e;e.kind=1;e.image=target;e.image.expression=-1;e.image.multiplier=Vector(1);e.image.offset=Vector(0);
  const Bool found=RsFileField(p,node,asset,e.image,here) iferr_return;
  if(!found)return -1;
  const auto output=wire.GetId();
  if(output==maxon::Id::GetConcatenated(asset.GetCString(),".","outalpha"))e.image.channel=String("A");
  else if(output==maxon::Id::GetConcatenated(asset.GetCString(),".","outr"))e.image.channel=String("R");
  else if(output==maxon::Id::GetConcatenated(asset.GetCString(),".","outg"))e.image.channel=String("G");
  else if(output==maxon::Id::GetConcatenated(asset.GetCString(),".","outb"))e.image.channel=String("B");
  const auto scale=RsPort(node,asset,"scale") iferr_return;
  const auto offset=RsPort(node,asset,"offset") iferr_return;
  for(Int32 i=0;i<2;++i)
  {
   const auto port=i?offset:scale;
   if(!port.IsValid())continue;
   const auto v=port.GetValue(maxon::PortValue,maxon::DataType::DefaultValue()) iferr_return;
   if(v.GetType()==maxon::GetDataType<maxon::Vector2d>())
   {const auto vec=v.Get<maxon::Vector2d>() iferr_return;if(i)e.image.uvOffset=Vector(vec.x,vec.y,0);else e.image.uvScale=Vector(vec.x,vec.y,1);}
  }
  RememberImage(p,e.image.image,here) iferr_return;TextureNote(p,here+String(" [connected] -> ")+String(e.image.image.GetUrl()));
  const Int id=ExpressionNode(p,static_cast<Expression&&>(e)) iferr_return;
  const auto multiplier=RsPort(node,asset,output==maxon::Id::GetConcatenated(asset.GetCString(),".","outalpha")?"alpha_multiplier":"color_multiplier") iferr_return;
  const auto add=RsPort(node,asset,output==maxon::Id::GetConcatenated(asset.GetCString(),".","outalpha")?"alpha_offset":"color_offset") iferr_return;
  const Vector m=RsConstant(multiplier,Vector(1)) iferr_return;
  const Vector o=RsConstant(add,Vector(0)) iferr_return;
  if(m==Vector(1) && o==Vector(0))return id;
  Expression adjust;adjust.kind=4;adjust.a=id;adjust.multiplier=m;adjust.value=o;
  return ExpressionNode(p,static_cast<Expression&&>(adjust));
 }
 if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rscolorsplitter"))
 {
  Field channel=target;
  const auto output=wire.GetId();
  if(output==maxon::Id::GetConcatenated(asset.GetCString(),".","outr"))channel.channel=String("R");
  else if(output==maxon::Id::GetConcatenated(asset.GetCString(),".","outg"))channel.channel=String("G");
  else if(output==maxon::Id::GetConcatenated(asset.GetCString(),".","outb"))channel.channel=String("B");
  else if(output==maxon::Id::GetConcatenated(asset.GetCString(),".","outa"))channel.channel=String("A");
  else {Issue(p,here+String(" unknown channel output; slot constant."));return -1;}
  const auto port=RsPort(node,asset,"input") iferr_return;return RsExpression(p,port,channel,here,visiting,depth+1);
 }
 if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rscolormaker"))
 {
  const char *ports[]={"red","green","blue"};Int channels[3]{};
  const Int selected=target.channel==String("R")?0:(target.channel==String("G")?1:(target.channel==String("B")?2:-1));
  if(selected>=0)
  {
   const auto port=RsPort(node,asset,ports[selected]) iferr_return;
   Field scalar=target;scalar.color=false;scalar.data=true;scalar.normal=false;scalar.channel=String("RGB");
   const Int source=RsExpression(p,port,scalar,here,visiting,depth+1) iferr_return;
   if(source>=0)return source;
   const auto value=RsConstant(port,Vector(0)) iferr_return;return Constant(p,value);
  }
  for(Int i=0;i<3;++i)
  {
   const auto port=RsPort(node,asset,ports[i]) iferr_return;
   Field scalar=target;scalar.normal=false;scalar.color=false;scalar.data=true;scalar.channel=String("RGB");
   Int source=RsExpression(p,port,scalar,here+String(" / ")+String(ports[i]),visiting,depth+1) iferr_return;
   if(source<0){const auto value=RsConstant(port,Vector(0)) iferr_return;source=Constant(p,value) iferr_return;}
   Expression axis;axis.kind=4;axis.a=source;axis.multiplier=Vector(i==0?1:0,i==1?1:0,i==2?1:0);
   channels[i]=ExpressionNode(p,static_cast<Expression&&>(axis)) iferr_return;
  }
  Expression add;add.kind=8;add.a=channels[0];add.b=channels[1];const Int rg=ExpressionNode(p,static_cast<Expression&&>(add)) iferr_return;
  Expression rgb;rgb.kind=8;rgb.a=rg;rgb.b=channels[2];return ExpressionNode(p,static_cast<Expression&&>(rgb));
 }

 if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rscolorlayer"))
 {
  Bool saved=false;
  const auto retain=[&]()->maxon::Result<void>
  {if(saved)return maxon::OK;saved=true;return RetainRsInputs(p,node,target,here,visiting,depth+1);};
  // Public RS ports (SDK resources + renderEngine). Existing neutral Mix,
  // Multiply and Add expressions keep IPR and editable B/C graphs identical.
  // This is a color-only adapter; do not claim full Porter-Duff compositing.
  if(wire.GetId()!=maxon::Id::GetConcatenated(asset.GetCString(),".","outcolor"))
  {retain() iferr_return;Issue(p,here+String(" Color Layer alpha/unknown output is not translated; slot constant."));return -1;}
  const auto value=[&](const maxon::GraphNode& port,const Field& field,const Vector& fallback,const String& label)->maxon::Result<Int>
  {
   iferr_scope;
   const Int expression=RsExpression(p,port,field,label,visiting,depth+1) iferr_return;
   if(expression>=0)return expression;
   const auto constant=RsConstant(port,fallback) iferr_return;
   return Constant(p,constant);
  };
  const auto base=RsPort(node,asset,"base_color") iferr_return;
  Int result=value(base,target,target.value,here+String(" / base_color")) iferr_return;
  const auto advancedPort=RsPort(node,asset,"advanced_mode") iferr_return;
  const auto advanced=RsConstant(advancedPort,Vector(0)) iferr_return;
  Bool advancedLinked=false;const auto advancedWire=RsSource(advancedPort,&advancedLinked) iferr_return;
  if(advanced.x!=0 || advancedWire.IsValid() || advancedLinked)
  {retain() iferr_return;Issue(p,here+String(" advanced alpha/overlay compositing is not translated; declared Base retained."));return result;}
  const char *layers[]={"layer1","layer2","layer3","layer4","layer5","layer6","layer7"};
  for(const char *layer:layers)
  {
   const auto port=[&](const char *suffix)->maxon::Result<maxon::GraphNode>
   {
    const auto& prefix=maxon::Id::GetConcatenated(asset.GetCString(),".",layer);
    return node.GetInputs().FindChild(maxon::Id::GetConcatenated(prefix.GetCString(),"_",suffix));
   };
   const String layerPath=here+String(" / ")+String(layer);
   const auto enablePort=port("enable") iferr_return;
   if(!enablePort.IsValid())continue;
   const auto enabled=RsConstant(enablePort,Vector(0)) iferr_return;
   Bool rejectedEnable=false;const auto enableWire=RsSource(enablePort,&rejectedEnable) iferr_return;
   if(enableWire.IsValid() || rejectedEnable)
   {retain() iferr_return;Issue(p,layerPath+String(" linked Enable is not translated; layer omitted."));continue;}
   if(!enabled.x)continue;
   const auto modePort=port("blend_mode") iferr_return;
   const auto mode=RsConstant(modePort,Vector(-1)) iferr_return;
   Bool rejectedMode=false;const auto modeWire=RsSource(modePort,&rejectedMode) iferr_return;
   if(modeWire.IsValid() || rejectedMode || (mode.x!=0 && mode.x!=2 && mode.x!=4))
   {retain() iferr_return;Issue(p,layerPath+String(" unsupported Blend Mode=")+String::FloatToString(mode.x)+String("; previous layers retained."));continue;}
   const auto maskPort=port("mask") iferr_return;
   Field scalar=target;scalar.color=false;scalar.data=true;scalar.normal=false;scalar.channel=String("RGB");
   const auto maskValue=RsConstant(maskPort,Vector(1)) iferr_return;
   const Int mask=RsExpression(p,maskPort,scalar,layerPath+String(" / mask"),visiting,depth+1) iferr_return;
   if(mask<0 && maskValue.x<=0)continue;
   const auto colorPort=port("color") iferr_return;
   const Int color=value(colorPort,target,Vector(0),layerPath+String(" / color")) iferr_return;
   Int blended=color;
   if(mode.x==2 || mode.x==4)
   {
    Expression arithmetic;arithmetic.kind=mode.x==2?8:6;arithmetic.a=result;arithmetic.b=color;
    blended=ExpressionNode(p,static_cast<Expression&&>(arithmetic)) iferr_return;
   }
   Expression mix;mix.kind=2;mix.a=result;mix.b=blended;mix.mask=mask;
   mix.factor=mask>=0?1.0:Min(1.0,Max(0.0,maskValue.x));
   result=ExpressionNode(p,static_cast<Expression&&>(mix)) iferr_return;
   TextureNote(p,layerPath+String(" -> color-only ")+String(mode.x==0?"Normal":(mode.x==2?"Add":"Multiply"))+String(" with mask."));
  }
  Issue(p,here+String(" Color Layer approximated with Normal/Add/Multiply and masks; implicit/premultiplied alpha is not reproduced."));
  return result;
 }
 // Linked expression of an input, or its (group-resolved) constant.
 const auto valueOf=[&](const maxon::GraphNode& port,const Field& field,const Vector& fallback,const String& label)->maxon::Result<Int>
 {
  iferr_scope;
  const Int linked=RsExpression(p,port,field,label,visiting,depth+1) iferr_return;
  if(linked>=0)return linked;
  const auto constant=RsConstant(port,fallback) iferr_return;
  return Constant(p,constant);
 };
 Field scalarTarget=target;scalarTarget.color=false;scalarTarget.data=true;scalarTarget.normal=false;scalarTarget.channel=String("RGB");
 if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rscolormix"))
 {
  // RS Color Mix: lerp(Input 1, Input 2, Mix Amount). A constant amount of 0/1 selects one input.
  const auto in1=RsPort(node,asset,"input1") iferr_return;const auto in2=RsPort(node,asset,"input2") iferr_return;
  const auto amountPort=RsPort(node,asset,"mixamount") iferr_return;
  Bool varying=false;const Vector amount=RsNumber(amountPort,Vector(0),varying) iferr_return;
  if(!varying && amount.x<=0)return valueOf(in1,target,Vector(1),here+String(" / input1"));
  if(!varying && amount.x>=1)return valueOf(in2,target,Vector(1),here+String(" / input2"));
  Expression mix;mix.kind=2;
  mix.a=valueOf(in1,target,Vector(1),here+String(" / input1")) iferr_return;
  mix.b=valueOf(in2,target,Vector(1),here+String(" / input2")) iferr_return;
  if(varying){mix.mask=RsExpression(p,amountPort,scalarTarget,here+String(" / mixamount"),visiting,depth+1) iferr_return;}
  mix.factor=mix.mask>=0?1.0:ClampValue(amount.x,Float(0),Float(1));
  return ExpressionNode(p,static_cast<Expression&&>(mix));
 }
 if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rsmathinv") || asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rsmathinvvector") ||
    asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rscolorinvert"))
 {
  // 1 - x, exact (Multiply -1, Offset 1).
  const auto invertInput=RsPort(node,asset,"input") iferr_return;
  const Int a=valueOf(invertInput,target,Vector(0),here+String(" / input")) iferr_return;
  Expression invert;invert.kind=4;invert.a=a;invert.multiplier=Vector(-1);invert.value=Vector(1);
  return ExpressionNode(p,static_cast<Expression&&>(invert));
 }
 if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rsmathrange"))
 {
  // RS Change Range: newMin + (x - oldMin) / (oldMax - oldMin) * (newMax - newMin), as Multiply/Offset.
  const auto rangeInput=RsPort(node,asset,"input") iferr_return;
  Bool varying=false;
  const auto number=[&](const char *suffix,Float fallback)->maxon::Result<Float>
  {iferr_scope;const auto port=RsPort(node,asset,suffix) iferr_return;const Vector v=RsNumber(port,Vector(fallback),varying) iferr_return;return v.x;};
  const Float oldMin=number("old_min",0) iferr_return;const Float oldMax=number("old_max",1) iferr_return;
  const Float newMin=number("new_min",0) iferr_return;const Float newMax=number("new_max",1) iferr_return;
  const Float clamp=number("clamp",0) iferr_return;
  if(varying)Issue(p,here+String(" linked range bounds evaluated at their stored values."));
  const Float span=oldMax-oldMin;const Float m=span!=0?(newMax-newMin)/span:0;
  const Int linked=RsExpression(p,rangeInput,target,here+String(" / input"),visiting,depth+1) iferr_return;
  if(linked<0)
  {
   const auto x=RsConstant(rangeInput,Vector(0)) iferr_return;Float t=span!=0?(x.x-oldMin)/span:0;
   if(clamp!=0)t=ClampValue(t,Float(0),Float(1));
   return Constant(p,Vector(newMin+t*(newMax-newMin)));
  }
  // Texture input spans 0..1; an old range covering it never clamps.
  if(clamp!=0 && (Min(oldMin,oldMax)>0 || Max(oldMin,oldMax)<1))
   Issue(p,here+String(" Clamp To New Range is not reproduced for values outside the old range."));
  Expression range;range.kind=4;range.a=linked;range.multiplier=Vector(m);range.value=Vector(newMin-oldMin*m);
  return ExpressionNode(p,static_cast<Expression&&>(range));
 }
 if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.triplanar"))
 {
  if(wire.GetId()!=maxon::Id::GetConcatenated(asset.GetCString(),".","outcolor"))
  {Issue(p,here+String(" TriPlanar alpha output is not translated; slot constant."));return -1;}
  Bool varying=false;
  const auto number=[&](const char *suffix,const Vector& fallback)->maxon::Result<Vector>
  {iferr_scope;const auto port=RsPort(node,asset,suffix) iferr_return;return RsNumber(port,fallback,varying);};
  Expression tri;tri.kind=10;
  const Vector same=number("sameimageoneachaxis",Vector(1)) iferr_return;tri.tri.same=same.x!=0;
  const Vector blend=number("blendamount",Vector(.1)) iferr_return;tri.tri.blend=ClampValue(blend.x,Float(0),Float(1));
  const Vector curve=number("blendcurve",Vector(2)) iferr_return;tri.tri.curve=ClampValue(curve.x,Float(.01),Float(64));
  tri.tri.scale=number("scale",Vector(.01)) iferr_return;
  tri.tri.offset=number("offset",Vector(0)) iferr_return;
  tri.tri.rotation=number("rotation",Vector(0)) iferr_return;
  const Vector space=number("projspacetype",Vector(1)) iferr_return;
  const Vector unit=number("worldspaceunit",Vector(65536)) iferr_return;
  if(varying)Issue(p,here+String(" linked TriPlanar settings evaluated at their stored values."));
  // RS enum: World, Object, Reference. Reference needs RS's reference object, which is not exchanged.
  tri.tri.space=space.x==0?0:1;
  if(space.x==2)Issue(p,here+String(" TriPlanar Reference space mapped to Object space."));
  // Automatic = scene units (Cinema centimetres), the Cyclex node's World Space Unit 1.
  if(unit.x!=65536)Issue(p,here+String(" TriPlanar explicit World Space Unit is not translated; scene units are used."));
  for(Int i=0;i<3;++i)if(tri.tri.scale[i]==0)tri.tri.scale[i]=1e-6;
  const char *images[]={"imagex","imagey","imagez"};Int *slots[]={&tri.a,&tri.b,&tri.mask};
  for(Int i=0;i<(tri.tri.same?1:3);++i)
  {
   const auto port=RsPort(node,asset,images[i]) iferr_return;
   *slots[i]=valueOf(port,target,Vector(.8),here+String(" / ")+String(images[i])) iferr_return;
  }
  TextureNote(p,here+String(" -> Cyclex Triplanar"));
  return ExpressionNode(p,static_cast<Expression&&>(tri));
 }
 const char *primary=nullptr;
 if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rscolorcorrection") ||
    asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rscolorcorrection2") ||
    asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rsramp") ||
    asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rsscalarramp") ||
    asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rsrgbcurves"))primary="input";
 if(primary)
 {
  Issue(p,here+String(" correction/ramp/curves bypassed through declared primary input."));
  const auto port=RsPort(node,asset,primary) iferr_return;
  const Int linked=RsExpression(p,port,target,here,visiting,depth+1) iferr_return;
  return PreservedBypass(p,linked,here+String(" / ")+String(primary));
 }
 if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rsmathmul") || asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rscolormul") || asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rsmathadd") || asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rscoloradd"))
 {
  const auto a=RsPort(node,asset,"input1") iferr_return;const auto b=RsPort(node,asset,"input2") iferr_return;
  if(!a.IsValid() || !b.IsValid()) {Issue(p,here+String(" unrecognized multiply inputs; slot constant."));return -1;}
  Int av=RsExpression(p,a,target,here+String(" / input1"),visiting,depth+1) iferr_return;
  Int bv=RsExpression(p,b,target,here+String(" / input2"),visiting,depth+1) iferr_return;
  if(av<0){const auto value=RsConstant(a,Vector(1)) iferr_return;av=Constant(p,value) iferr_return;}
  if(bv<0){const auto value=RsConstant(b,Vector(1)) iferr_return;bv=Constant(p,value) iferr_return;}
  Expression e;e.kind=(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rsmathadd") || asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rscoloradd"))?8:6;e.a=av;e.b=bv;return ExpressionNode(p,static_cast<Expression&&>(e));
 }
 // Only a declared constant asset is a constant. An unknown output's
 // stored default is not proof that its varying graph can be evaluated.
 if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rscolorconstant"))
 {
  const auto color=RsPort(node,asset,"color") iferr_return;
  const auto value=RsConstant(color,target.value) iferr_return;return Constant(p,value);
 }
 maxon::BaseArray<maxon::GraphNode> inputs;
 const auto sourceInputs=node.GetInputs() iferr_return;RsLinkedInputs(sourceInputs,inputs) iferr_return;
 if(inputs.GetCount()==1)
 {
  const String path=here+String(" / ")+String(inputs[0].GetId().ToString());
  Issue(p,path+String(" unsupported node bypassed through its only linked input; operation not reproduced."));
  const Int linked=RsExpression(p,inputs[0],target,path,visiting,depth+1) iferr_return;
  return PreservedBypass(p,linked,path);
 }
 for(const auto& port:inputs)
 {
  const String path=here+String(" / ")+String(port.GetId().ToString());
  const Int linked=RsExpression(p,port,target,path,visiting,depth+1) iferr_return;
  RetainBranch(p,linked,path+String(" -> ")+String(target.port)) iferr_return;
 }
 Issue(p,here+String(" ambiguous/no linked input; slot constant; linked recovery chains retained without guessing."));return -1;
}
// Keep linked chains of an unsupported multi-input operation for editing.
// Their roots are never material fields, so IPR does not load these resources.
maxon::Result<void> RetainRsInputs(Plan& p,const maxon::GraphNode& node,const Field& target,const String& path,maxon::BaseArray<maxon::NodePath>& visiting,UInt32 depth)
{
 iferr_scope;
 maxon::BaseArray<maxon::GraphNode> inputs;const auto sourceInputs=node.GetInputs() iferr_return;RsLinkedInputs(sourceInputs,inputs) iferr_return;
 for(const auto& input:inputs)
 {
  if(p.expressions.GetCount()>192){Issue(p,path+String(" recovery budget reached; original graph/image inventory retained."));break;}
  const String label=path+String(" / ")+String(input.GetId().ToString());
  const Int expression=RsExpression(p,input,target,label,visiting,depth) iferr_return;
  RetainBranch(p,expression,label+String(" -> ")+String(target.port)) iferr_return;
 }
 return maxon::OK;
}
static maxon::Result<void> ReadRsInput(Plan& p,const maxon::GraphNode& surface,const maxon::Id& asset,Field& field,const char *suffix)
{
 iferr_scope;
 const auto input=RsPort(surface,asset,suffix) iferr_return;
 if(!input.IsValid())return maxon::OK; // ready SDK exchange/default remains authoritative.
 const String path=p.source->GetName()+String(" / ")+String(asset.ToString())+String(" / ")+String(suffix);
 p.diagnosticPath=path;p.diagnosticLayer=0;p.diagnosticParameter=0;field.path=path;field.layer=field.parameter=0;
 field.value=RsConstant(input,field.value) iferr_return;
 // An audited branch replaces export instructions atomically, never applies both.
 field.textureProblem=String();field.image=maxon::Url();field.multiplier=Vector(1);field.offset=Vector(0);field.uvScale=Vector(1);field.uvOffset=Vector(0);
 maxon::BaseArray<maxon::NodePath> visiting;
 iferr(field.expression=RsExpression(p,input,field,path,visiting))
 {
  if(err.IsInstanceOf<maxon::OutOfMemoryError>())return err;
  if(!err.IsInstanceOf<maxon::IllegalArgumentError>())return err;
  field.expression=-1;Issue(p,path+String(" -> slot constant: ")+String(err.ToString()));
 }
 if(String(field.port)==String("alpha") && (field.value.x!=field.value.y || field.value.x!=field.value.z))Issue(p,path+String(" RGB Opacity reduced to luminance."));
 return maxon::OK;
}
static maxon::Result<void> RsWeight(Plan& p,const maxon::GraphNode& surface,const maxon::Id& asset,Field& f,const char *port)
{
 iferr_scope;
 Field weight;weight.port="weight";weight.value=Vector(1);weight.data=true;
 ReadRsInput(p,surface,asset,weight,port) iferr_return;
 if(weight.expression<0) {f.value*=weight.value.x;f.multiplier*=weight.value.x;f.offset*=weight.value.x;return maxon::OK;}
 Int a=f.expression;
 if(a<0) {a=Constant(p,f.value) iferr_return;}
 Expression e;e.kind=6;e.a=a;e.b=weight.expression;f.expression=ExpressionNode(p,static_cast<Expression&&>(e)) iferr_return;
 f.multiplier=Vector(1);f.offset=Vector(0);return maxon::OK;
}
static maxon::Result<void> ReadRsNormal(Plan& p,const maxon::GraphNode& input,const String& path,UInt32 depth=0)
{
 iferr_scope;
 if(!input.IsValid())return maxon::OK;
 if(depth>=16){Issue(p,path+String(" normal wrapper cycle/depth limit; geometric normal retained."));return maxon::OK;}
 Bool rejected=false;const auto source=RsSource(input,&rejected) iferr_return;if(!source.IsValid())return maxon::OK;
 const auto node=source.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;const auto asset=RsAsset(node) iferr_return;
 if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.bumpblender"))
 {
  Issue(p,path+String(" Bump Blender approximated as Normal Map -> Bump; only supported active inputs retained."));
  const auto base=RsPort(node,asset,"baseinput") iferr_return;ReadRsNormal(p,base,path+String(" / baseinput"),depth+1) iferr_return;
  const char *inputs[]={"bumpinput0","bumpinput1","bumpinput2"},*weights[]={"bumpweight0","bumpweight1","bumpweight2"};
  for(Int i=0;i<3;++i)
  {
   const auto weightPort=RsPort(node,asset,weights[i]) iferr_return;const auto weight=RsConstant(weightPort,Vector(i?0:1)) iferr_return;if(weight.x<=0)continue;
   const Int count=p.fields.GetCount();const auto bump=RsPort(node,asset,inputs[i]) iferr_return;ReadRsNormal(p,bump,path+String(" / ")+String(inputs[i]),depth+1) iferr_return;
   for(Int f=count;f<p.fields.GetCount();++f)p.fields[f].normalStrength*=weight.x;
  }
  return maxon::OK;
 }
 if(asset!=maxon::Id("com.redshift3d.redshift4c4d.nodes.core.bumpmap"))
 {
  maxon::BaseArray<maxon::GraphNode> inputs;const auto sourceInputs=node.GetInputs() iferr_return;RsLinkedInputs(sourceInputs,inputs) iferr_return;
  if(inputs.GetCount()==1)
  {Issue(p,path+String(" normal wrapper bypassed through its only linked input."));return ReadRsNormal(p,inputs[0],path+String(" / ")+String(asset.ToString()),depth+1);}
  Field target;target.port="normal";target.value=Vector(.5,.5,1);target.normal=true;
  for(const auto& port:inputs)
  {maxon::BaseArray<maxon::NodePath> visiting;const Int linked=RsExpression(p,port,target,path,visiting) iferr_return;RetainBranch(p,linked,path+String(" / ")+String(port.GetId().ToString())+String(" -> Normal")) iferr_return;}
  Issue(p,path+String(" unsupported ambiguous normal branch -> geometric normal; source chains retained."));return maxon::OK;
 }
 const auto enabledPort=RsPort(node,asset,"inuse") iferr_return;const auto enabled=RsConstant(enabledPort,Vector(1)) iferr_return;if(!enabled.x)return maxon::OK;
 const auto kindPort=RsPort(node,asset,"inputtype") iferr_return;const auto kind=RsConstant(kindPort,Vector(0)) iferr_return;
 for(const auto& old:p.fields)if(old.expression>=0 && old.normalStrength>0 && ((kind.x==0 && old.bump)||(kind.x!=0 && old.normal))){Issue(p,path+String(" additional normal/bump lobe omitted; first supported lobe retained."));return maxon::OK;}
 auto *f=AddField(p,kind.x==0?"bump":"normal",maxon::Id(kind.x==0?"rs.bump":"rs.normal"),kind.x==0?Vector(0):Vector(.5,.5,1)) iferr_return;
 f->bump=kind.x==0;f->normal=!f->bump;
 ReadRsInput(p,node,asset,*f,"input") iferr_return;
 const auto strength=RsPort(node,asset,"scale") iferr_return;const auto value=RsConstant(strength,Vector(1)) iferr_return;f->normalStrength=f->bump?Abs(value.x):Max(0.0,value.x);f->bumpInvert=f->bump && value.x<0;
 const auto flip=RsPort(node,asset,"flipy") iferr_return;const auto y=RsConstant(flip,Vector(0)) iferr_return;f->normalConvention=y.x?String("directx"):String("opengl");
 if(kind.x!=0 && kind.x!=1) {f->normalStrength=0;Issue(p,path+String(" object-space Normal is not translated."));}
 return maxon::OK;
}
static maxon::Result<void> ReadRsSurfaceFields(Plan& p,const maxon::GraphNode& surface,const maxon::Id& asset,Bool open)
{
 iferr_scope;
 // Existing exchange normal must not be combined a second time with direct normal.
 for(Int i=p.fields.GetCount()-1;i>=0;--i){ if(p.fields[i].normal || p.fields[i].bump){ p.fields.Erase(i) iferr_return; } }
 struct Mapping{const char *target,*standard,*open;};
 const Mapping ports[]={
  {"base_color","base_color","base_color"},{"roughness","refl_roughness","specular_roughness"},
  {"metallic","metalness","base_metalness"},{"ior","refl_ior","specular_ior"},{"specular","refl_weight","specular_weight"},
  {"transmission","refr_weight","transmission_weight"},{"alpha","opacity_color","geometry_opacity"},
  {"emission_color","emission_color","emission_color"},{"emission_strength","emission_weight","emission_luminance"},
  {"coat","coat_weight","coat_weight"},{"coat_color","coat_color","coat_color"},{"coat_roughness","coat_roughness","coat_roughness"},
  {"coat_ior","coat_ior","coat_ior"},{"sheen","sheen_weight","fuzz_weight"},{"sheen_color","sheen_color","fuzz_color"},{"sheen_roughness","sheen_roughness","fuzz_roughness"},
  {"diffuse_roughness","diffuse_roughness","base_diffuse_roughness"},{"specular_tint","refl_color","specular_color"},
  {"anisotropy","refl_aniso","specular_roughness_anisotropy"},
  {"thin_film_thickness","thinfilm_thickness","thin_film_thickness"},{"thin_film_ior","thinfilm_ior","thin_film_ior"},
  {"subsurface","ms_amount","subsurface_weight"},{"subsurface_anisotropy","ms_phase","subsurface_scatter_anisotropy"}};
 for(const auto& m:ports){ for(auto& f:p.fields){ if(String(f.port)==String(m.target))
  { ReadRsInput(p,surface,asset,f,open?m.open:m.standard) iferr_return; } } }
 auto *base = Target(p, ss::BASE_COLOR.GetId());
 if (base)
 {
  RsWeight(p, surface, asset, *base, open ? "base_weight" : "base_color_weight") iferr_return;
 }
 auto *spec=Target(p,ss::SPECULAR.GetId());const auto specPort=RsPort(surface,asset,open?"specular_weight":"refl_weight") iferr_return;if(spec && specPort.IsValid()){spec->value*=.5;spec->multiplier*=.5;spec->offset*=.5;}
 auto *trans=Target(p,ss::TRANSMISSION.GetId());auto *ior=Target(p,ss::SPECULAR_IOR.GetId());
 if(trans && ior && (trans->value.x>0 || trans->expression>=0) && !open)
 {
  const auto port=RsPort(surface,asset,"refr_ior") iferr_return;const auto refraction=RsConstant(port,ior->value) iferr_return;
  if(refraction!=ior->value) {Issue(p,String("Reflection/Refraction IOR differ; active Transmission selects Refraction IOR."));ior->value=refraction;ior->expression=-1;}
 }
 const auto normal=RsPort(surface,asset,open?"geometry_normal":"bump_input") iferr_return;
 ReadRsNormal(p,normal,p.source->GetName()+String(" / Normal")) iferr_return;
 // Anisotropy: RS Standard uses -1..1 (negative = 90 degrees rotated); Cycles 0..1.
 if(auto *aniso=FieldByPort(p,"anisotropy"))
 {
  if(aniso->value.x<0){aniso->value=Vector(-aniso->value.x);Issue(p,String("Negative RS anisotropy mapped to its magnitude; direction is not rotated."));}
  if(open && (aniso->value.x>0 || aniso->expression>=0))Issue(p,String("OpenPBR roughness anisotropy approximated by Cycles anisotropy."));
  if(!open)
  {
   const auto rotationPort=RsPort(surface,asset,"refl_aniso_rotation") iferr_return;const auto rotation=RsConstant(rotationPort,Vector(0)) iferr_return;
   if(rotation.x!=0)Issue(p,String("RS anisotropy rotation is not translated; Cycles tangent rotation stays 0."));
  }
 }
 // Thin film: RS Standard thickness in nm; OpenPBR in micrometres and gated by thin_film_weight.
 if(auto *film=FieldByPort(p,"thin_film_thickness"))
 {
  if(open)
  {
   ScaleField(*film,1000);
   const auto weightPort=RsPort(surface,asset,"thin_film_weight") iferr_return;const auto weight=RsConstant(weightPort,Vector(0)) iferr_return;
   if(weight.x<=0){film->value=Vector(0);film->expression=-1;film->image=maxon::Url();}
   else if(weight.x<1)Issue(p,String("Partial OpenPBR thin film weight is applied as full thin film."));
  }
 }
 // Emission: OpenPBR emission_luminance is in nits; Redshift renders radiance = nits / 683
 // (measured against RS 2026-12-05: 100 nits -> 0.1465). RS Standard emission_weight is radiance already.
 if(open)if(auto *emission=FieldByPort(p,"emission_strength"))ScaleField(*emission,1.0/683.0);
 // Subsurface: Cycles scatters Base Color with radius * scale (metres).
 {
  const auto radiusPort=RsPort(surface,asset,open?"subsurface_radius_scale":"ms_radius") iferr_return;
  const auto scalePort=RsPort(surface,asset,open?"subsurface_radius":"ms_radius_scale") iferr_return;
  if(radiusPort.IsValid())
  {
   p.subsurfaceRadius=RsConstant(radiusPort,Vector(1)) iferr_return;p.subsurfaceRadiusSet=true;
  }
  auto *scale=FieldByPort(p,"subsurface_scale");
  if(scale && scalePort.IsValid())
  {
   const auto value=RsConstant(scalePort,Vector(1)) iferr_return;
   scale->value=Vector(value.x*.01);scale->expression=-1;scale->image=maxon::Url();
  }
  auto *weight=FieldByPort(p,"subsurface");
  if(weight && (weight->value.x>0 || weight->expression>=0))
  {
   const auto colorPort=RsPort(surface,asset,open?"subsurface_color":"ms_color") iferr_return;const auto color=RsConstant(colorPort,Vector(1)) iferr_return;
   auto *baseField=FieldByPort(p,"base_color");
   if(baseField && color!=baseField->value)Issue(p,String("Subsurface color differs from Base Color; Cycles scatters with Base Color."));
   if(!open)Issue(p,String("RS Standard multiple scattering mapped to Cycles random-walk subsurface (approximate)."));
  }
 }
 trans=Target(p,ss::TRANSMISSION.GetId());
 const auto thinPort=RsPort(surface,asset,open?"geometry_thin_walled":"refr_thin_walled") iferr_return;
 const auto thin=RsConstant(thinPort,Vector(0)) iferr_return;
 if(trans && thin.x && (trans->value.x>0 || trans->expression>=0))Issue(p,String("Thin-walled transmission is approximated by Principled transmission."));
 for(const char *port:{open?"transmission_color":"refr_color"})
 {
  const auto colorPort=RsPort(surface,asset,port) iferr_return;const auto color=RsConstant(colorPort,Vector(1)) iferr_return;
  if(color!=Vector(1))Issue(p,String(port)+String(" tint is not translated; weight/roughness/IOR are retained."));
 }
 return maxon::OK;
}
// RS Output.Displacement <- RS Displacement (Height Field): offset = remap(TexMap) * Scale along
// the normal. Cycles Displacement computes (Height - Midlevel) * Scale, so the linear remap
// folds into Midlevel/Scale exactly. Material Output method Both: true displacement where the
// object is subdivided (Cyclex Object tag), bump elsewhere.
static maxon::Result<void> ReadRsDisplacement(Plan& p,const maxon::GraphNode& output,const maxon::Id& outputAsset)
{
 iferr_scope;
 const auto port=RsPort(output,outputAsset,"displacement") iferr_return;
 if(!port.IsValid())return maxon::OK;
 Bool rejected=false;const auto wire=RsSource(port,&rejected) iferr_return;
 if(!wire.IsValid())return maxon::OK;
 const auto node=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
 const auto asset=RsAsset(node) iferr_return;
 const String path=p.source->GetName()+String(" / Displacement");
 if(asset!=maxon::Id("com.redshift3d.redshift4c4d.nodes.core.displacement"))
 {Issue(p,path+String(" ")+String(asset.ToString())+String(" is not translated; no displacement."));return maxon::OK;}
 Bool varying=false;
 const auto number=[&](const char *suffix,Float fallback)->maxon::Result<Float>
 {iferr_scope;const auto in=RsPort(node,asset,suffix) iferr_return;const Vector v=RsNumber(in,Vector(fallback),varying) iferr_return;return v.x;};
 const Float encoding=number("map_encoding",2) iferr_return;
 if(encoding!=2){Issue(p,path+String(" vector displacement map is not translated; only Height Field is."));return maxon::OK;}
 const Float scale=number("scale",1) iferr_return;
 const Float oldMin=number("oldrange_min",0) iferr_return;const Float oldMax=number("oldrange_max",1) iferr_return;
 const Float newMin=number("newrange_min",0) iferr_return;const Float newMax=number("newrange_max",1) iferr_return;
 if(varying)Issue(p,path+String(" linked displacement settings evaluated at their stored values."));
 const Float span=oldMax-oldMin;const Float m=span!=0?(newMax-newMin)/span:0;const Float o=newMin-oldMin*m;
 if(m==0 || scale==0){Issue(p,path+String(" zero displacement range/scale; no displacement."));return maxon::OK;}
 const auto texmap=RsPort(node,asset,"texmap") iferr_return;
 Field height;height.port="displacement";height.data=true;height.value=Vector(0);height.path=path;
 maxon::BaseArray<maxon::NodePath> visiting;
 const Int expression=RsExpression(p,texmap,height,path,visiting) iferr_return;
 if(expression<0){Issue(p,path+String(" has no linked height map; no displacement."));return maxon::OK;}
 p.displacement=expression;
 p.displacementScale=m*scale;          // Cinema scene units (cm)
 p.displacementMidlevel=-o/m;
 TextureNote(p,path+String(" -> Cyclex Displacement, scale=")+String::FloatToString(p.displacementScale)+
  String(" midlevel=")+String::FloatToString(p.displacementMidlevel)+String(", method Both. Add Cyclex Object > Subdivision for true displacement."));
 return maxon::OK;
}
struct RsAlternateSurface { maxon::GraphNode source;String path; };
static maxon::Result<Bool> AuditRsGraph(Plan& p)
{
 iferr_scope;
 if(p.space!=maxon::Id("com.redshift3d.redshift4c4d.class.nodespace"))return false;
 auto *owner=static_cast<NodeMaterial*>(p.source);const auto graph=owner->GetGraph(p.space) iferr_return;
 maxon::NodePath path;owner->GetMaterialNodePath(p.space,path) iferr_return;
 if(path.IsEmpty()){Issue(p,String("RS graph has no end node; SDK exchange retained."));return false;}
 auto surface=graph.GetNode(path);maxon::Id asset;
 maxon::BaseArray<maxon::GraphNode> sprites;
 maxon::BaseArray<RsAlternateSurface> alternates;
 maxon::BaseArray<maxon::NodePath> visiting;
 Bool recognized=false;
 for(Int depth=0;depth<16;++depth)
 {
  const auto nodePath=surface.GetPath();
  for(const auto& old:visiting)if(old==nodePath){Issue(p,String("Cyclic RS Surface wrappers; SDK exchange retained."));return false;}
  visiting.Append(nodePath) iferr_return;asset=RsAsset(surface) iferr_return;
  if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.openpbrmaterial") || asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.standardmaterial"))
  {recognized=true;break;}
  const char *primary=nullptr;
  if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.output") || asset==maxon::Id("com.redshift3d.redshift4c4d.node.output"))
  {primary="surface";if(depth==0){ReadRsDisplacement(p,surface,asset) iferr_return;}}
  else if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.sprite"))
  {primary="input";sprites.Append(surface) iferr_return;}
  else if(asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.rayswitch"))
  {
   primary="cameracolor";
   const auto backSwitch=RsPort(surface,asset,"cameraswitchfrontback") iferr_return;
   const auto back=RsConstant(backSwitch,Vector(0)) iferr_return;
   const char *ports[]={"cameracolorback","reflectioncolor","reflectioncolorback","refractioncolor","refractioncolorback","gicolor","gicolorback"};
   for(const char *name:ports)
   {
    const auto port=RsPort(surface,asset,name) iferr_return;Bool rejected=false;const auto wire=RsSource(port,&rejected) iferr_return;
    if(!wire.IsValid())continue;
    auto& entry=alternates.Append() iferr_return;entry.source=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
    entry.path=p.source->GetName()+String(" / ")+String(nodePath.ToString())+String(" / ")+String(name);
   }
   Issue(p,p.source->GetName()+String(" / ")+String(nodePath.ToString())+String(" Ray Switch approximated by declared front camera shader for all rays; back/ray-specific linked inputs retained for editing. front/back=")+String::FloatToString(back.x));
  }
  else
  {
   maxon::BaseArray<maxon::GraphNode> inputs;const auto sourceInputs=surface.GetInputs() iferr_return;RsLinkedInputs(sourceInputs,inputs) iferr_return;
   if(inputs.GetCount()!=1){Issue(p,String("RS Surface wrapper has ambiguous inputs; SDK exchange retained."));return false;}
   Bool rejected=false;const auto wire=RsSource(inputs[0],&rejected) iferr_return;
   if(!wire.IsValid())return false;
   Issue(p,String(asset.ToString())+String(" Surface wrapper bypassed through its only linked input."));
   surface=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;continue;
  }
  const auto input=RsPort(surface,asset,primary) iferr_return;Bool rejected=false;const auto wire=RsSource(input,&rejected) iferr_return;
  if(!wire.IsValid()){Issue(p,String(asset.ToString())+String(" missing declared Surface input; SDK exchange retained."));return false;}
  surface=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
 }
 if(!recognized){Issue(p,String("RS Surface wrapper depth/unsupported target; SDK exchange retained."));return false;}
 ReadRsSurfaceFields(p,surface,asset,asset==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.openpbrmaterial")) iferr_return;
 // Sprite's actual texture stays connected to opacity. Existing Image Alpha
 // and scalar RGB->luminance are reused; native hard cutoff is an explicit
 // continuous-opacity approximation until a negotiated Math node is available.
 for(const auto& sprite:sprites)
 {
  const auto kind=RsAsset(sprite) iferr_return;
  const String label=p.source->GetName()+String(" / ")+String(sprite.GetPath().ToString())+String(" / Sprite opacity");
  auto *alpha=Target(p,ss::OPACITY.GetId());if(!alpha)continue;
  Field mask;mask.port="alpha";mask.value=Vector(1);mask.data=true;
  Int input=-1;
  const auto stencil=RsPort(sprite,kind,"bake_shader_input") iferr_return;
  Bool rejected=false;const auto stencilWire=RsSource(stencil,&rejected) iferr_return;
  if(stencilWire.IsValid())
  {maxon::BaseArray<maxon::NodePath> chain;input=RsExpression(p,stencil,mask,label,chain) iferr_return;}
  else
  {
   const Bool found=RsFileField(p,sprite,kind,mask,label) iferr_return;
   if(found)
   {
    const auto modePort=RsPort(sprite,kind,"mode") iferr_return;const auto mode=RsConstant(modePort,Vector(-1)) iferr_return;
    if(mode.x!=0 && mode.x!=1){Issue(p,label+String(" unsupported Sprite mode; mask retained in source inventory."));continue;}
    // MCP native proxy description: graph=1 -> selected From Alpha (native1001).
    mask.channel=mode.x==1?String("A"):String("RGB");
    const auto repeats=RsPort(sprite,kind,"repeats") iferr_return;
    if(repeats.IsValid())
    {const auto value=repeats.GetValue(maxon::PortValue,maxon::DataType::DefaultValue()) iferr_return;if(value.GetType()==maxon::GetDataType<maxon::Vector2d>()){const auto uv=value.Get<maxon::Vector2d>() iferr_return;mask.uvScale=Vector(uv.x,uv.y,1);}}
    Expression image;image.kind=1;image.image=mask;input=ExpressionNode(p,static_cast<Expression&&>(image)) iferr_return;
   }
  }
  if(input<0){Issue(p,label+String(" no supported stencil; source Surface opacity retained."));continue;}
  const auto gammaPort=RsPort(sprite,kind,"tex0_gamma") iferr_return;const auto gamma=RsConstant(gammaPort,Vector(1)) iferr_return;
  if(gamma.x!=1)Issue(p,label+String(" custom Sprite gamma omitted; mask is approximate."));
  const auto uvPort=RsPort(sprite,kind,"tspace_id") iferr_return;
  if(uvPort.IsValid())
  {
   const auto value=uvPort.GetValue(maxon::PortValue,maxon::DataType::DefaultValue()) iferr_return;
   if(value.GetType()==maxon::GetDataType<maxon::String>())
   {const auto uv=value.Get<maxon::String>() iferr_return;if(uv.IsPopulated()){RetainBranch(p,input,label+String(" named UV ")+String(uv)) iferr_return;Issue(p,label+String(" named Sprite UV is not translated; original Surface opacity retained."));continue;}}
  }
  input=PreservedBypass(p,input,label+String(" continuous approximation")) iferr_return;
  Int original=alpha->expression;if(original<0){original=Constant(p,alpha->value) iferr_return;}
  Expression product;product.kind=6;product.a=original;product.b=input;alpha->expression=ExpressionNode(p,static_cast<Expression&&>(product)) iferr_return;
  alpha->image=maxon::Url();alpha->multiplier=Vector(1);alpha->offset=Vector(0);
  const auto thresholdPort=RsPort(sprite,kind,"threshold") iferr_return;const auto threshold=RsConstant(thresholdPort,Vector(.5)) iferr_return;
  Issue(p,label+String(" -> Surface.Alpha; hard cutoff=")+String::FloatToString(threshold.x)+String(" approximated by continuous opacity; RS unlimited cutout trace semantics are not reproduced."));
 }
 // Preserve alternate PBR inputs as connected, labelled recovery islands.
 // Source expressions share Plan indices; only fields are temporarily swapped.
 for(const auto& alternate:alternates)
 {
  if(p.expressions.GetCount()>192){Issue(p,String("Alternate shader recovery budget reached; main Surface preserved."));break;}
  const auto kind=RsAsset(alternate.source) iferr_return;
  if(kind!=maxon::Id("com.redshift3d.redshift4c4d.nodes.core.openpbrmaterial") && kind!=maxon::Id("com.redshift3d.redshift4c4d.nodes.core.standardmaterial"))
  {Issue(p,alternate.path+String(" non-PBR alternate retained in the original RS graph/image inventory."));continue;}
  auto mainFields=static_cast<maxon::BaseArray<Field>&&>(p.fields);
  const Vector mainRadius=p.subsurfaceRadius;const Bool mainRadiusSet=p.subsurfaceRadiusSet;
  finally{p.fields=static_cast<maxon::BaseArray<Field>&&>(mainFields);p.subsurfaceRadius=mainRadius;p.subsurfaceRadiusSet=mainRadiusSet;};
  p.fields.Reset();DefaultFields(p) iferr_return;
  iferr(ReadRsSurfaceFields(p,alternate.source,kind,kind==maxon::Id("com.redshift3d.redshift4c4d.nodes.core.openpbrmaterial")))
  {
   if(!err.IsInstanceOf<maxon::IllegalArgumentError>())return err;
   Issue(p,alternate.path+String(" recovery incomplete: ")+String(err.ToString())+String("; main Surface preserved."));
  }
  for(const auto& field:p.fields)
   RetainBranch(p,field.expression,alternate.path+String(" -> ")+String(field.port)) iferr_return;
 }
 return true;
}
