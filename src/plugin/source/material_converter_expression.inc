// SPDX-License-Identifier: GPL-3.0-or-later
// Author the same neutral expressions used by Portable. Source links unchanged.
static maxon::Result<maxon::GraphNode> ExpressionOutput(const maxon::nodes::NodesGraphModelRef& graph,const Plan& plan,Int index,maxon::BaseArray<ImageCache>& images,maxon::BaseArray<maxon::GraphNode>& outputs,UInt32 depth=0)
{
 iferr_scope;
 if(index<0) return maxon::GraphNode();
 if(depth>=32 || index>=plan.expressions.GetCount()) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Invalid converter expression."));
 if(outputs[index].IsValid())return outputs[index];
 const auto translate=[&]()->maxon::Result<maxon::GraphNode>
 {
 iferr_scope;
 const auto& e=plan.expressions[index];
 if(e.kind==1)
 {
  const auto node=Image(graph,e.image,images) iferr_return;
  const auto& f=e.image;
  const char *port=f.channel==String("A")?"alpha":(f.channel==String("R")?"red":(f.channel==String("G")?"green":(f.channel==String("B")?"blue":(f.color||f.normal?"color":"value"))));
  return node.GetOutputs().FindChild(maxon::Id(port));
 }
 if(e.kind==3)
 {
  const auto node=Add(graph,"org.cinecycles.node.color_adjust","Constant") iferr_return;
  Set(node,"input",maxon::Color(e.value.x,e.value.y,e.value.z)) iferr_return;
  Set(node,"multiplier",maxon::Color(1)) iferr_return;Set(node,"offset",maxon::Color(0)) iferr_return;
  return node.GetOutputs().FindChild(maxon::Id("color"));
 }
 if(e.kind==10)
 {
  const auto node=Add(graph,"org.cinecycles.node.triplanar","Triplanar") iferr_return;
  Set(node,"same_image",e.tri.same) iferr_return;
  Set(node,"blend_amount",e.tri.blend) iferr_return;Set(node,"blend_curve",e.tri.curve) iferr_return;
  Set(node,"world_space_unit",e.tri.unit) iferr_return;
  Set(node,"scale",e.tri.scale) iferr_return;Set(node,"offset",e.tri.offset) iferr_return;Set(node,"rotation",e.tri.rotation) iferr_return;
  Option(node,"projection_space",e.tri.space==0?"world":"object") iferr_return;
  const char *ports[]={"image_x","image_y","image_z"};const Int inputs[]={e.a,e.b,e.mask};
  for(Int axis=0;axis<(e.tri.same?1:3);++axis)
  {
   const auto source=ExpressionOutput(graph,plan,inputs[axis],images,outputs,depth+1) iferr_return;
   if(source.IsValid()){Connect(source,node,ports[axis]) iferr_return;}
  }
  return node.GetOutputs().FindChild(maxon::Id("color"));
 }
 const auto a=ExpressionOutput(graph,plan,e.a,images,outputs,depth+1) iferr_return;
 if(!a.IsValid()) return maxon::GraphNode();
 if(e.kind==4)
 {
  const auto node=Add(graph,"org.cinecycles.node.color_adjust","Multiply / offset") iferr_return;
  if(e.label.IsPopulated()) {node.SetValue(maxon::NODE::BASE::NAME,static_cast<const maxon::String&>(e.label)) iferr_return;}
  Set(node,"multiplier",maxon::Color(e.multiplier.x*e.factor,e.multiplier.y*e.factor,e.multiplier.z*e.factor)) iferr_return;Set(node,"offset",maxon::Color(e.value.x,e.value.y,e.value.z)) iferr_return;
  Connect(a,node,"input") iferr_return;return node.GetOutputs().FindChild(maxon::Id("color"));
 }
 if(e.kind==6 || e.kind==8)
 {
  const auto b=ExpressionOutput(graph,plan,e.b,images,outputs,depth+1) iferr_return;if(!b.IsValid())return maxon::GraphNode();
  const auto node=Add(graph,"org.cinecycles.node.color_adjust","Multiply") iferr_return;
  Set(node,"offset",maxon::Color(0)) iferr_return;Connect(a,node,"input") iferr_return;Connect(b,node,e.kind==8?"offset":"multiplier") iferr_return;
  return node.GetOutputs().FindChild(maxon::Id("color"));
 }
 const auto b=ExpressionOutput(graph,plan,e.b,images,outputs,depth+1) iferr_return;
 if(!b.IsValid()) return a;
 const auto node=Add(graph,"org.cinecycles.node.mix_color","Fusion Normal / Mix") iferr_return;
 Set(node,"factor",e.factor) iferr_return;Connect(a,node,"base") iferr_return;Connect(b,node,"layer") iferr_return;
 if(e.mask>=0)
 {
  const auto mask=ExpressionOutput(graph,plan,e.mask,images,outputs,depth+1) iferr_return;
  if(mask.IsValid())
  {
   const auto multiply=Add(graph,"org.cinecycles.node.mask_multiply","Mask strength") iferr_return;
   Set(multiply,"strength",e.factor) iferr_return;Connect(mask,multiply,"mask") iferr_return;
   const auto output=multiply.GetOutputs().FindChild(maxon::Id("value")) iferr_return;
   Connect(output,node,"factor") iferr_return;
  }
 }
 return node.GetOutputs().FindChild(maxon::Id("color"));
 };
 const auto output=translate() iferr_return;outputs[index]=output;return output;
}
