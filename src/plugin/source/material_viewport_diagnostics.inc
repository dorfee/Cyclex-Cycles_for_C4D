// SPDX-License-Identifier: GPL-3.0-or-later
// V0 only: public SDK registry/graph inspection and opt-in bounded observation.
// No exchange instantiation, graph transaction, preview evaluation or scene edit.
namespace viewportdiag43
{
enum Stage { ExchangeInit, Query, Parameters, Defaults, Configure, ProviderInit, Rejected, Decode,
 Compute, Output, Cancelled, Failure, StageCount };
const char *const names[] = { "exchange.initialize", "exchange.query", "exchange.parameters", "exchange.defaults",
 "exchange.configure", "provider.initialize", "provider.fallback", "provider.decode", "provider.compute",
 "provider.output", "provider.cancelled", "failure" };
const maxon::Id kTraceId("org.cinecycles.viewport.v0.exchange");
const maxon::Id kTraceDocument("org.cinecycles.viewport.v0.document");
const maxon::Id kTraceMaterial("org.cinecycles.viewport.v0.material");
SRWLOCK lock = SRWLOCK_INIT;
volatile LONG active = 0;
alignas(8) volatile LONG64 nextId = 0;
UInt64 deadline = 0, capture = 0, counts[StageCount]{};
String captureDocument;

static UInt64 NewId() { return UInt64(InterlockedIncrement64(&nextId)); }
static Bool Enabled() { return InterlockedCompareExchange(&active, 0, 0) != 0; }
static void Owner(const maxon::nodes::NodesGraphModelRef& graph, FeedbackContext& context)
{
 if (!GeIsMainThreadAndNoDrawThread() || context.path.IsPopulated()) return;
 auto *material = NodeMaterial::GetMaterial(graph);
 if (!material) return;
 context.path = material->GetName();
 if (material->GetDocument()) context.document = material->GetDocument()->GetDocumentName().GetString();
}
// Counters include every observed call; only the first eight of each stage
// enter Feedback. An idle redraw must not emit a JSONL line indefinitely.
static Bool Reserve(Stage stage, UInt64& serial)
{
 if (!Enabled()) return false;
 AcquireSRWLockExclusive(&lock);
 const Bool live = active && GetTickCount64() < deadline;
 UInt64 number = 0;
 if (live) { number = ++counts[stage]; serial = capture; }
 ReleaseSRWLockExclusive(&lock);
 return live && number <= 8;
}
static void Record(Stage stage, UInt64 instance, const String& detail, const FeedbackContext& context)
{
 UInt64 serial = 0;
 if (!Reserve(stage, serial)) return;
 const String text = String("capture=") + String::IntToString(Int64(serial)) +
  String(" instance=") + String::IntToString(Int64(instance)) + String(" | ") + detail.SubStr(0, 4096);
 FeedbackDeferred(stage == Failure ? FeedbackLevel::Warning : FeedbackLevel::Info,
  String("viewport.v0.") + String(names[stage]), text, context);
}
static void Error(UInt64 instance, const char *where, const maxon::Error& error, const FeedbackContext& context)
{
 if (Enabled()) Record(Failure, instance, String(where) + String(": ") + String(error.ToString()), context);
 // Addressed historical status also survives outside an explicitly enabled V0
 // window. Info avoids leaving an unmanaged active-warning counter after edits.
 FeedbackDeferred(FeedbackLevel::Info, String("viewport.exchange.error.") + String(where),
  String(where) + String(": ") + String(error.ToString()) + String(" | viewport uses available fallback"), context);
}
static void Stop(const String& reason)
{
 if (!GeIsMainThreadAndNoDrawThread() || !Enabled()) return;
 UInt64 snapshot[StageCount]{};
 AcquireSRWLockExclusive(&lock);
 InterlockedExchange(&active, 0);
 for (Int i = 0; i < StageCount; ++i) snapshot[i] = counts[i];
 ReleaseSRWLockExclusive(&lock);
 FeedbackFlush();
 String text = reason + String("; capture=") + String::IntToString(Int64(capture));
 for (Int i = 0; i < StageCount; ++i)
  text += String("\n") + String(names[i]) + String("=") + String::IntToString(Int64(snapshot[i]));
 text += String("\nZero calls only means none observed in this window; cached materials may not request exchange again. No conclusion about RS provider behavior.");
 FeedbackContext context; context.document = captureDocument;
 Feedback(FeedbackLevel::Info, "viewport.v0.summary"_s, text, context);
}
static void ParametersSnapshot(UInt64 instance, const maxon::DataDictionary& parameters, UInt stamp,
 const FeedbackContext& context)
{
 iferr_scope_handler { Error(instance, "parameter diagnostic", err, context); return; };
 UInt64 serial = 0;
 if (!Reserve(Parameters, serial)) return;
 String text = String("capture=") + String::IntToString(Int64(serial)) + String(" instance=") +
  String::IntToString(Int64(instance)) + String(" stamp=") + String::IntToString(Int64(stamp));
 Int shown = 0;
 for (const auto& entry : parameters)
 {
  if (shown++ >= 32) break;
  text += String("\n") + String(entry.GetKey().ToString());
  if (entry.GetValue().GetType() != maxon::GetDataType<maxon::nodes::PackedMaterialParameter>())
   { text += String(" [unexpected parameter type]"); continue; }
  const auto& value = entry.GetValue().Get<maxon::nodes::PackedMaterialParameter>() iferr_return;
  text += String(value._isConstant ? " constant=" : " textured; fallback=") +
   String(value._value.ToString()).SubStr(0, 128) + String(" timestamp=") +
   String::IntToString(Int64(value._dynamicTimestamp));
 }
 FeedbackDeferred(FeedbackLevel::Info, "viewport.v0.exchange.parameters"_s, text, context);
}
static maxon::Result<void> Space(const maxon::Id& id, const FeedbackContext& context)
{
 iferr_scope;
 namespace ns = maxon::nodes::NODESPACE;
 const auto data = maxon::nodes::NodeSpaceHelpersInterface::GetNodeSpaceData(id);
 String text = String("space=") + String(id.ToString()) + String(" registry_data=") +
  String::IntToString(data.GetCount());
 const auto exchange = data.Get(ns::MATERIALEXCHANGECLASS, maxon::Class<maxon::nodes::MaterialExchangeRef>());
 text += String(" exchange_class=") + (exchange ? String(exchange.GetId().ToString()) : String("null"));
 const auto bundles = data.Get(ns::MATERIALEXCHANGEBUNDLEIDS, maxon::Array<maxon::Id>());
 text += String(" bundles=[");
 for (const auto& bundle : bundles) text += String(bundle.ToString()) + String(" ");
 text += String("] renderers=[");
 const auto renderers = data.Get(ns::RENDERERS, maxon::Array<maxon::Int>());
 for (const auto renderer : renderers) text += String::IntToString(renderer) + String(" ");
 text += String("] end_assets=[");
 const auto ends = data.Get(ns::MATERIALENDNODEIDS, maxon::Array<maxon::Id>());
 for (const auto& end : ends) text += String(end.ToString()) + String(" ");
 text += String("] | registration inspected only; class/provider NOT instantiated.");
 Feedback(FeedbackLevel::Info, String("viewport.v0.space.") + String(id.ToString()), text, context);
 return maxon::OK;
}
static maxon::Result<void> Material(BaseMaterial *material, BaseDocument *document)
{
 iferr_scope;
 FeedbackContext context; context.document = document->GetDocumentName().GetString(); context.path = material->GetName();
 String text = String("type=") + String::IntToString(material->GetType()) +
  String(" nodeBased=") + String::IntToString(material->IsNodeBased());
 if (!material->IsNodeBased())
 { Feedback(FeedbackLevel::Info, "viewport.v0.material"_s, text + String(" | classic material; no node graph query"), context); return maxon::OK; }
 const auto refs = material->GetAllNimbusRefs() iferr_return;
 Int spaces = 0;
 for (const auto& entry : refs)
 {
  if (spaces++ >= 8) { text += String("\nAdditional spaces omitted by diagnostic bound."); break; }
  Space(entry.GetKey(), context) iferr_return;
 }
 auto *nodeMaterial = static_cast<NodeMaterial *>(material);
 const maxon::Id ids[] = { kSpace, maxon::Id("com.redshift3d.redshift4c4d.class.nodespace"),
  maxon::nodes::MaterialNodeSpaces::Standard.GetId() };
 for (const auto& id : ids)
 {
  const Bool has = nodeMaterial->HasSpace(id);
  text += String("\nspace=") + String(id.ToString()) + String(" HasSpace=") + String::IntToString(has);
  // GetGraph is an accessor, including its explicit Invalid Space error. Never
  // call CreateDefaultGraph/CreateEmptyGraph to make this inspection succeed.
  iferr (const auto graph = nodeMaterial->GetGraph(id))
   { text += String(" GetGraph error=") + String(err.ToString()); }
  else
  {
   text += String(" GetGraph=available stamp=") + String::IntToString(Int64(UInt64(graph.GetModificationStamp())));
   maxon::NodePath end, solo;
   iferr (nodeMaterial->GetMaterialNodePath(id, end)) { text += String(" end error=") + String(err.ToString()); }
   else { text += String(" end=") + String(end.ToString()); }
   iferr (nodeMaterial->GetSoloNodePath(id, solo)) { text += String(" solo error=") + String(err.ToString()); }
   else { text += String(" solo=") + String(solo.ToString()); }
  }
 }
 Feedback(FeedbackLevel::Info, "viewport.v0.material"_s, text, context);
 return maxon::OK;
}
class Command final : public CommandData
{
public:
 Bool Execute(BaseDocument *document, GeDialog *) override
 {
  iferr_scope_handler
  {
   FeedbackContext context; if (document) context.document = document->GetDocumentName().GetString();
   Feedback(FeedbackLevel::Warning, "viewport.v0.inspection"_s, String(err.ToString()), context);
   return true;
  };
  if (!document || !GeIsMainThreadAndNoDrawThread()) return false;
  if (Enabled()) { Stop("Stopped by user"_s); return true; }
  captureDocument = document->GetDocumentName().GetString();
  AcquireSRWLockExclusive(&lock);
  ++capture; for (auto& count : counts) count = 0;
  deadline = GetTickCount64() + 60000; InterlockedExchange(&active, 1);
  ReleaseSRWLockExclusive(&lock);
  FeedbackContext context; context.document = captureDocument;
  auto *renderData = document->GetActiveRenderData();
  Feedback(FeedbackLevel::Info, "viewport.v0.begin"_s,
   String("plugin=") + String(CINECYCLES_BUILD_ID) + String(" renderer=") +
   String::IntToString(renderData ? renderData->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE) : NOTOK) +
   String(" active_space=") + String(GetActiveNodeSpaceId().ToString()) +
   String(" | 60 s observation; run command again to stop. No redraw/evaluation requested; no scene edits, baking, bridge, or IPR."), context);
  Space(kSpace, context) iferr_return;
  BaseMaterial *selected = document->GetActiveMaterial();
  if (selected) Material(selected, document) iferr_return;
  Int total = 0, inspected = selected ? 1 : 0;
  for (BaseMaterial *material = document->GetFirstMaterial(); material; material = material->GetNext())
  {
   ++total;
   if (material != selected && inspected < 64)
    { Material(material, document) iferr_return; ++inspected; }
  }
  Feedback(FeedbackLevel::Info, "viewport.v0.inventory"_s,
   String("materials=") + String::IntToString(total) + String(" inspected=") + String::IntToString(inspected) +
   String(" limit=64, active material first. Missing Cyclex graph does not establish the color of C4D's fallback."), context);
  return true;
 }
};
// Node-editor previews are computed on jobs, where documents must not be touched.
// The main-thread timer keeps the active document folder for relative image paths.
maxon::Spinlock previewDirectoryLock;
Filename previewDirectory;
static Filename PreviewDocumentDirectory()
{
 previewDirectoryLock.Lock();const Filename directory=previewDirectory;previewDirectoryLock.Unlock();
 return directory;
}
static void RefreshPreviewDocumentDirectory()
{
 if (!GeIsMainThreadAndNoDrawThread()) return;
 BaseDocument *document = GetActiveDocument();
 const Filename directory = document ? document->GetDocumentPath() : Filename();
 previewDirectoryLock.Lock();previewDirectory=directory;previewDirectoryLock.Unlock();
}
// Image sequences: a viewport plan is a snapshot of one document frame, and
// Cinema does not re-query a material's exchange when only the time changes.
// GetMaterialParameters marks owners whose plan plays a sequence; on a frame
// change the main thread updates exactly those materials of the active document.
// Pointers are only compared with the live material list, never dereferenced.
maxon::Spinlock sequenceLock;
maxon::HashSet<BaseMaterial*> sequenceMaterials;
Int previewFrame = 0, sequenceFrame = 0;
Float previewFps = 30;
BaseDocument *sequenceDocument = nullptr;
static void PreviewFrame(Int& frame, Float& fps)
{
 sequenceLock.Lock();frame=previewFrame;fps=previewFps;sequenceLock.Unlock();
}
static void MarkSequenceMaterial(BaseMaterial *material, Bool sequence)
{
 if (!material || !GeIsMainThreadAndNoDrawThread()) return;
 sequenceLock.Lock();
 if (sequence) { iferr(sequenceMaterials.Insert(material)) {} }
 else sequenceMaterials.Erase(material);
 sequenceLock.Unlock();
}
static void RefreshSequenceFrames()
{
 if (!GeIsMainThreadAndNoDrawThread()) return;
 BaseDocument *document = GetActiveDocument();
 if (!document) return;
 const Float fps = Float(document->GetFps());
 const Int frame = Int(document->GetTime().GetFrame(document->GetFps()));
 sequenceLock.Lock();
 previewFrame = frame; previewFps = fps;
 const Bool changed = document != sequenceDocument || frame != sequenceFrame;
 sequenceDocument = document; sequenceFrame = frame;
 const Bool any = !sequenceMaterials.IsEmpty();
 sequenceLock.Unlock();
 if (!changed || !any) return;
 Bool updated = false;
 for (BaseMaterial *material = document->GetFirstMaterial(); material; material = material->GetNext())
 {
  sequenceLock.Lock();const Bool marked = sequenceMaterials.Contains(material);sequenceLock.Unlock();
  if (!marked) continue;
  // Same notification as a new material: the viewport asks the exchange again.
  material->Message(MSG_UPDATE); material->Update(false, true); updated = true;
 }
 if (updated) EventAdd();
}
class Pump final : public MessageData
{
 Int32 GetTimer() override { return 500; }
 Bool CoreMessage(Int32, const BaseContainer&) override
 {
  RefreshPreviewDocumentDirectory();
  RefreshSequenceFrames();
  if (Enabled() && GetTickCount64() >= deadline) Stop("Observation window completed"_s);
  return true;
 }
};
}
Bool RegisterViewportDiagnostics()
{
 return RegisterMessagePlugin(kCinecyclesViewportDiagnosticsEventId, "Cyclex viewport V0 timer"_s,
  0, NewObjClear(viewportdiag43::Pump)) &&
  RegisterCommandPlugin(kCinecyclesViewportDiagnosticsCommandId, "Viewport Diagnostics V0"_s,
   PLUGINFLAG_HIDEPLUGINMENU, nullptr, "Inspect material spaces and observe existing viewport callbacks for 60 seconds"_s,
   NewObjClear(viewportdiag43::Command));
}
void ShutdownViewportDiagnostics() { viewportdiag43::Stop("Plugin shutdown"_s); }
