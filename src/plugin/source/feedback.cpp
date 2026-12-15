// SPDX-License-Identifier: GPL-3.0-or-later
// Native dockable SDK dialog; no renderer, scene evaluation or work from Draw.
#include "feedback.h"
#include "../../shared/worker_diagnostics.h"
#include "plugin_ids.h"
#include "c4d_messagedata.h"
#include "c4d_thread.h"
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wchar.h>
#else
#include "diagnostic_file.h"
#include "../../core/platform/win32_compat.h"
#endif
#include <string.h>
namespace cinecycles
{
using namespace cinema;
static void DrainFeedback(Bool force);
namespace
{
struct Entry { FeedbackLevel level=FeedbackLevel::Info; String code,text; FeedbackContext context; UInt64 ms=0,loggedAt=0; Int repeats=1,loggedRepeats=0; Bool active=true,seen=true; };
maxon::BaseArray<Entry> entries;
UInt64 serial=0, viewSerial=0;
Int warnings=0;
#if defined(_WIN32)
HANDLE journal=INVALID_HANDLE_VALUE;
wchar_t journalPath[MAX_PATH]{};
#else
// UTF-8 JSONL journal in $TMPDIR; same name pattern as the Windows journal.
diagnostics::File journal;
String journalPath;
#endif
Bool stopping=false,flushing=false,dirtyRepeats=false;
constexpr UInt64 kRepeatJournalIntervalMs=1000,kDrainSliceMs=4;
struct Pending { char text[65536]{}; char document[4096]{}; UInt64 epoch=0; Bool error=false;
 unsigned char observation[diagnostic::kMaxBytes]{};unsigned observationSize=0;UInt32 occurrences=1;
 Bool local=false;FeedbackLevel localLevel=FeedbackLevel::Info;
 char localCode[128]{};char localPath[1024]{};UInt64 localEntity=0;Int32 localLayer=0,localParameter=0; };
Pending pending[128],overflowScratch; UInt32 first=0,count=0,lost=0;
char lostCode[128]{}; // Code of the first dropped item since the last drain step.
void NoteLost(const char *code) { if(!lost++)strncpy_s(lostCode,code,_TRUNCATE); }
String diagnosticDocument;
UInt64 diagnosticEpoch=0;
maxon::HashMap<UInt64,String> diagnosticEntities;
SRWLOCK queueLock=SRWLOCK_INIT;
Bool Contains(const String& value,const String& query) { Int32 position=0;return value.FindFirst(query,&position); }
String Level(FeedbackLevel v) { return v==FeedbackLevel::Error ? String("Error") : v==FeedbackLevel::Warning ? String("Warning") : String("Info"); }
String Escape(const String& s)
{
 String r;
 for (Int i=0;i<s.GetLength();++i)
 {
  const auto c=s[i];
  if (c=='"') r+=String("\\\""); else if (c=='\\') r+=String("\\\\");
  else if (c=='\n') r+=String("\\n"); else if (c=='\r') r+=String("\\r"); else if (c=='\t') r+=String("\\t");
  else if (c>=32) r+=s.SubStr(i,1);
 }
 return r;
}
#if defined(_WIN32)
Bool WriteUtf8(HANDLE file,const String& s)
{
 iferr_scope_handler { return false; };
 const Int n=s.GetCStringLen(STRINGENCODING::UTF8);
 maxon::BaseArray<Char> bytes; bytes.Resize(n+1) iferr_return;
 s.GetCString(bytes.GetFirst(),n+1,STRINGENCODING::UTF8);
 DWORD written=0;
 return WriteFile(file,bytes.GetFirst(),DWORD(n),&written,nullptr) && written==DWORD(n);
}
#else
Bool WriteUtf8(diagnostics::File& file,const String& s)
{
 iferr_scope_handler { return false; };
 const Int n=s.GetCStringLen(STRINGENCODING::UTF8);
 maxon::BaseArray<Char> bytes; bytes.Resize(n+1) iferr_return;
 s.GetCString(bytes.GetFirst(),n+1,STRINGENCODING::UTF8);
 return file.Write(bytes.GetFirst(),n);
}
#endif
String Json(const Entry& e,const String& action)
{
 return String("{\"ms\":")+String::IntToString(Int64(e.ms))+String(",\"action\":\"")+action+String("\",\"level\":\"")+Level(e.level)+
  String("\",\"code\":\"")+Escape(e.code)+String("\",\"document\":\"")+Escape(e.context.document)+String("\",\"epoch\":")+
  String::IntToString(Int64(e.context.epoch))+String(",\"entity\":")+String::IntToString(Int64(e.context.entity))+
  String(",\"layer\":")+String::IntToString(e.context.layer)+String(",\"parameter\":")+String::IntToString(e.context.parameter)+
  String(",\"path\":\"")+Escape(e.context.path)+String("\",\"repeat\":")+String::IntToString(e.repeats)+
  String(",\"message\":\"")+Escape(e.text)+String("\"}\n");
}
void Log(Entry& e,const String& action)
{
#if defined(_WIN32)
 if (journal==INVALID_HANDLE_VALUE && !journalPath[0])
 {
  wchar_t temp[MAX_PATH]{};
  if (GetTempPathW(MAX_PATH,temp))
  {
   swprintf_s(journalPath,L"%sCyclex-Feedback-%lu-%llu.jsonl",temp,GetCurrentProcessId(),GetTickCount64());
   journal=CreateFileW(journalPath,FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
  }
  if (journal==INVALID_HANDLE_VALUE) GePrint(String("Cyclex Feedback: cannot create JSONL journal in Temp."));
 }
 if (journal!=INVALID_HANDLE_VALUE && !WriteUtf8(journal,Json(e,action)))
  GePrint(String("Cyclex Feedback: journal write failed."));
#else
 if (!journal.IsOpen() && journalPath.IsEmpty())
 {
  const String temp=diagnostics::TempDirectory();
  if (temp.IsPopulated())
  {
   journalPath=temp+String("Cyclex-Feedback-")+String::IntToString(Int64(GetCurrentProcessId()))+String("-")+String::IntToString(Int64(GetTickCount64()))+String(".jsonl");
   if (!journal.Open(journalPath,true)) journalPath=String(" "); // Do not retry every entry.
  }
  if (!journal.IsOpen()) GePrint(String("Cyclex Feedback: cannot create JSONL journal in Temp."));
 }
 if (journal.IsOpen() && !WriteUtf8(journal,Json(e,action)))
  GePrint(String("Cyclex Feedback: journal write failed."));
#endif
 e.loggedAt=GetTickCount64();e.loggedRepeats=e.repeats;
}
void FlushRepeats(Bool force=false)
{
 if(!dirtyRepeats)return;
 const UInt64 now=GetTickCount64();dirtyRepeats=false;
 for(auto& e:entries)if(e.repeats!=e.loggedRepeats)
 {
  if(force || now-e.loggedAt>=kRepeatJournalIntervalMs)Log(e,"repeat"_s);
  else dirtyRepeats=true;
 }
}
Bool SameLocal(const Pending& a,const Pending& b)
{
 return a.local && b.local && a.localLevel==b.localLevel && a.epoch==b.epoch &&
  a.localEntity==b.localEntity && a.localLayer==b.localLayer && a.localParameter==b.localParameter &&
  strcmp(a.localCode,b.localCode)==0 && strcmp(a.text,b.text)==0 &&
  strcmp(a.document,b.document)==0 && strcmp(a.localPath,b.localPath)==0;
}
Bool Same(const Entry& e,const String& code,const FeedbackContext& c)
{ return e.active && e.code==code && e.context.document==c.document && e.context.epoch==c.epoch && e.context.entity==c.entity && e.context.path==c.path && e.context.layer==c.layer && e.context.parameter==c.parameter; }
class Display final:public GeDialog
{
 UInt64 seen=~UInt64(0),clearedAt=0;
 String Contents()
 {
  Bool info=true,warning=true,error=true; String search,r;
  GetBool(10,info);GetBool(11,warning);GetBool(12,error);GetString(13,search);
  for (Int i=0;i<entries.GetCount();++i)
  {
   const auto& e=entries[i];
   if(e.ms<=clearedAt)continue;
   if ((e.level==FeedbackLevel::Info&&!info)||(e.level==FeedbackLevel::Warning&&!warning)||(e.level==FeedbackLevel::Error&&!error)) continue;
   String line=Level(e.level)+String(" [")+e.code+String("] ")+e.context.document+String(" epoch=")+String::IntToString(Int64(e.context.epoch))+String(" ")+e.context.path+String("\n")+e.text;
   if (!e.active) line+=String(" [resolved]");
   if (e.repeats>1) line+=String(" (x")+String::IntToString(e.repeats)+String(")");
   if (search.IsPopulated() && !Contains(line,search)) continue;
   r+=line+String("\n\n");
  }
  return r;
 }
 void Refresh() { SetString(20,Contents());seen=serial; }
public:
 Bool CreateLayout() override
 {
  SetTitle(String("Cyclex Feedback Display"));
  GroupBegin(1,BFH_SCALEFIT,0,1,String(""),0);
  AddCheckbox(10,BFH_LEFT,0,0,String("Info"));AddCheckbox(11,BFH_LEFT,0,0,String("Warning"));AddCheckbox(12,BFH_LEFT,0,0,String("Error"));
  AddEditText(13,BFH_SCALEFIT,200,0);AddButton(14,BFH_LEFT,0,0,String("Copy"));AddButton(15,BFH_LEFT,0,0,String("Export JSONL"));AddButton(16,BFH_LEFT,0,0,String("Clear view"));GroupEnd();
  AddMultiLineEditText(20,BFH_SCALEFIT|BFV_SCALEFIT,700,420,DR_MULTILINE_READONLY|DR_MULTILINE_WORDWRAP|DR_MULTILINE_MONOSPACED);
  return true;
 }
 Bool InitValues() override { SetBool(10,true);SetBool(11,true);SetBool(12,true);SetTimer(250);Refresh();return true; }
 void Timer(const BaseContainer&) override { FeedbackFlush();if (seen!=serial) Refresh(); }
 Bool Command(Int32 id,const BaseContainer&) override
 {
  if (id==14) CopyToClipboard(Contents());
  else if (id==16) { clearedAt=GetTickCount64();++serial; }
  else if (id==15)
  {
   Filename file;
   if (file.FileSelect(FILESELECTTYPE::ANYTHING,FILESELECT::SAVE,String("Export full Cyclex Feedback journal")))
   {
#if defined(_WIN32)
    DrainFeedback(true);FlushRepeats(true); if (journal!=INVALID_HANDLE_VALUE) FlushFileBuffers(journal);
    maxon::Utf16CharBuffer path;
    iferr (file.GetString().GetUtf16(path)) { return true; }
    maxon::BaseArray<wchar_t> wide;
    iferr (wide.Resize(path.GetCount()+1)) { return true; }
    for (Int i=0;i<path.GetCount();++i) wide[i]=wchar_t(path[i]);
    wide[path.GetCount()]=0;
    if (!CopyFileW(journalPath,wide.GetFirst(),FALSE)) GePrint(String("Cyclex Feedback: export failed."));
#else
    DrainFeedback(true);FlushRepeats(true); if (journal.IsOpen()) journal.Flush();
    if (!journal.IsOpen() || !GeFCopyFile(Filename(journalPath),file,GE_FCOPY_OVERWRITE)) GePrint(String("Cyclex Feedback: export failed."));
#endif
   }
  }
  Refresh();return true;
 }
 Bool RestoreLayout(void *secret) { return GeDialog::RestoreLayout(kCinecyclesFeedbackCommandId,0,secret); }
};
// GeDialog's constructor calls C4DOS_Cd->Alloc. Construct it only after the
// host initializes the Cinema API, just like PreviewCommand owns PreviewDialog.
Display *display=nullptr;
class Command final:public CommandData
{
 Display _dialog;
public:
 Command() { display=&_dialog; }
 ~Command() { display=nullptr; }
 Bool Execute(BaseDocument*,GeDialog*) override { return OpenFeedback(); }
 Bool RestoreLayout(void *secret) override { return _dialog.RestoreLayout(secret); }
};
class Pump final:public MessageData
{
 Int32 GetTimer() override { return 500; }
 Bool CoreMessage(Int32,const BaseContainer&) override { FeedbackFlush();return true; }
};
}
static void PublishFeedback(FeedbackLevel level,const String& code,const String& text,const FeedbackContext& context,UInt32 occurrences)
{
 if (stopping || !GeIsMainThreadAndNoDrawThread()) return;
 for (auto& e:entries)
  if (Same(e,code,context) && e.level==level && e.text==text)
  {
   e.seen=true;e.repeats+=Int(Min(UInt64(occurrences),UInt64(LIMIT<Int>::MAX-e.repeats)));
   e.ms=GetTickCount64();
   if(e.ms-e.loggedAt>=kRepeatJournalIntervalMs)Log(e,"repeat"_s);
   else if(e.repeats!=e.loggedRepeats)dirtyRepeats=true;
   ++serial;return;
  }
 for(auto& e:entries)if(Same(e,code,context)) {e.active=false;if(e.level!=FeedbackLevel::Info)--warnings;Log(e,String("resolved"));}
 if (entries.GetCount()>=10000)
 {
  if (entries[0].repeats!=entries[0].loggedRepeats)Log(entries[0],"repeat"_s);
  const Bool warningRemoved=entries[0].active && entries[0].level!=FeedbackLevel::Info;
  iferr(entries.Erase(0)){GePrint(String("Cyclex Feedback: cannot trim message view."));return;}
  if(warningRemoved)--warnings;
  ++viewSerial;
 }
 Entry e;e.level=level;e.code=code;e.text=text;e.context=context;e.ms=GetTickCount64();e.repeats=Int(Min(UInt64(occurrences),UInt64(LIMIT<Int>::MAX)));
 iferr (entries.Append(e)) { GePrint(String("Cyclex Feedback: out of memory."));return; }
 Log(entries[entries.GetCount()-1],"message"_s);++serial;if(!flushing)SpecialEventAdd(kCinecyclesFeedbackEventId);
 if (level!=FeedbackLevel::Info) ++warnings;
 if (level==FeedbackLevel::Error) OpenFeedback();
}
void Feedback(FeedbackLevel level,const String& code,const String& text,const FeedbackContext& context)
{
 PublishFeedback(level,code,text,context,1);
}
void FeedbackBeginSnapshot(const FeedbackContext& c)
{
 for(auto& e:entries)if(e.active && e.context.document==c.document && e.context.entity==c.entity && e.context.epoch==c.epoch && Contains(e.code,String("material.")))e.seen=false;
}
void FeedbackEndSnapshot(const FeedbackContext& c)
{
 for(auto& e:entries)if(e.active && !e.seen && e.context.document==c.document && e.context.entity==c.entity && e.context.epoch==c.epoch && Contains(e.code,String("material.")))
 {e.active=false;if(e.level!=FeedbackLevel::Info)--warnings;Log(e,String("resolved"));++serial;if(!flushing)SpecialEventAdd(kCinecyclesFeedbackEventId);}
}
void FeedbackResolved(const String& code,const FeedbackContext& c)
{
 if (!GeIsMainThreadAndNoDrawThread()) return;
 for (auto& e:entries) if (Same(e,code,c))
 { e.active=false;if(e.level!=FeedbackLevel::Info)--warnings;Log(e,String("resolved"));++serial;if(!flushing)SpecialEventAdd(kCinecyclesFeedbackEventId); }
}
void FeedbackDeferred(FeedbackLevel level,const String& code,const String& text,const FeedbackContext& context)
{
 AcquireSRWLockExclusive(&queueLock);
 const Bool wake=count==0;
 // Encode into the unused ring slot; only a full queue needs a scratch slot.
 // Compare the tail only: A,B,A must preserve event order and state transitions.
 auto& p=count<128?pending[(first+count)%128]:overflowScratch;
 p.local=true;p.observationSize=0;p.localLevel=level;p.occurrences=1;
 p.localCode[0]=p.text[0]=p.document[0]=p.localPath[0]=0;
 code.GetCString(p.localCode,sizeof(p.localCode),STRINGENCODING::UTF8);
 text.GetCString(p.text,sizeof(p.text),STRINGENCODING::UTF8);
 context.document.GetCString(p.document,sizeof(p.document),STRINGENCODING::UTF8);
 context.path.GetCString(p.localPath,sizeof(p.localPath),STRINGENCODING::UTF8);
 p.localCode[sizeof(p.localCode)-1]=p.text[sizeof(p.text)-1]=p.document[sizeof(p.document)-1]=p.localPath[sizeof(p.localPath)-1]=0;
 p.epoch=context.epoch;p.localEntity=context.entity;p.localLayer=context.layer;p.localParameter=context.parameter;
 Bool merged=false;
 if(count)
 {
  auto& tail=pending[(first+count-1)%128];
  if(tail.occurrences!=~UInt32(0) && SameLocal(tail,p)){++tail.occurrences;merged=true;}
 }
 // Full ring: fold into any identical queued item instead of dropping it.
 // Order is already lost at this point; keeping the count is more useful.
 for(UInt32 i=count;!merged && count==128 && i-->0;)
 {
  auto& q=pending[(first+i)%128];
  if(q.occurrences!=~UInt32(0) && SameLocal(q,p)){++q.occurrences;merged=true;}
 }
 if(!merged){if(count<128)++count;else NoteLost(p.localCode);}
 ReleaseSRWLockExclusive(&queueLock);
 if(wake)SpecialEventAdd(kCinecyclesFeedbackEventId);
}
void FeedbackWorker(const char *text,unsigned size,UInt64 epoch,bool error,const char *document)
{
 AcquireSRWLockExclusive(&queueLock);
 const Bool wake=count==0;
 if (count<128)
 {
  auto& p=pending[(first+count)%128];p.occurrences=1;const unsigned n=size<sizeof(p.text)-1?size:unsigned(sizeof(p.text)-1);
  p.local=false;p.observationSize=0;memcpy(p.text,text,n);p.text[n]=0;p.document[0]=0;if(document)strncpy_s(p.document,document,_TRUNCATE);p.epoch=epoch;p.error=error;++count;
 }
 else NoteLost(error?"worker.error":"worker.identity");
 ReleaseSRWLockExclusive(&queueLock);
 if(wake)SpecialEventAdd(kCinecyclesFeedbackEventId);
}
void FeedbackSession(const String& document,UInt64 epoch)
{
 if(!GeIsMainThreadAndNoDrawThread())return;
 diagnosticDocument=document;diagnosticEpoch=epoch;diagnosticEntities.Reset();
}
void FeedbackEntity(UInt64 epoch,UInt64 id,const String& path)
{
 if(!GeIsMainThreadAndNoDrawThread() || epoch!=diagnosticEpoch || !id)return;
 if(String *old=diagnosticEntities.FindValue(id)){if(*old!=path)*old=path;return;}
 iferr(diagnosticEntities.Insert(id,path))Feedback(FeedbackLevel::Error,"feedback.entity"_s,"Cannot retain diagnostic entity path."_s);
}
void FeedbackWorkerDiagnostic(const unsigned char *data,unsigned size,const char *document)
{
 if(!diagnostic::Valid(data,size))return; // Transport already validates before dispatch.
 AcquireSRWLockExclusive(&queueLock);
 const Bool wake=count==0;
 if(count<128)
 {
  auto& p=pending[(first+count)%128];p.occurrences=1;p.local=false;p.observationSize=size;memcpy(p.observation,data,size);
  p.document[0]=0;if(document)strncpy_s(p.document,document,_TRUNCATE);++count;
 }
 else NoteLost("worker.diagnostic");
 ReleaseSRWLockExclusive(&queueLock);if(wake)SpecialEventAdd(kCinecyclesFeedbackEventId);
}
static void DrainFeedback(Bool force)
{
 if (!GeIsMainThreadAndNoDrawThread() || stopping || flushing) return;
 const UInt64 serialBefore=serial,started=GetTickCount64();flushing=true;
 AcquireSRWLockShared(&queueLock);const UInt32 available=count;ReleaseSRWLockShared(&queueLock);
 // Only drain the prefix present at entry. New producers cannot extend this
 // call indefinitely; a cooperative slice leaves the rest to the next event.
 const UInt32 limit=Max(UInt32(1),available);
 finally
 {
  flushing=false;
  AcquireSRWLockShared(&queueLock);const Bool remaining=count!=0 || lost!=0;ReleaseSRWLockShared(&queueLock);
  if(serial!=serialBefore || remaining)SpecialEventAdd(kCinecyclesFeedbackEventId);
 };
 for (UInt32 drained=0;drained<limit;++drained)
 {
  if(!force && drained && GetTickCount64()-started>=kDrainSliceMs)break;
  Pending p; UInt32 dropped=0; char droppedCode[128]{};
  AcquireSRWLockExclusive(&queueLock);
  const Bool ready=count!=0;
  if (ready) { p=pending[first];first=(first+1)%128;--count; }
  dropped=lost;lost=0;if(dropped)memcpy(droppedCode,lostCode,sizeof(droppedCode));ReleaseSRWLockExclusive(&queueLock);
  // Lost diagnostics never affect rendering; do not pop the window open for them.
  if (dropped) Feedback(FeedbackLevel::Warning,String("feedback.overflow"),String("Diagnostic queue full: ")+String::IntToString(Int64(dropped))+
   String(" diagnostic message(s) dropped, first code '")+String(droppedCode,STRINGENCODING::UTF8)+String("'. Rendering is not affected."));
  if (!ready) break;
  if(p.local)
  {
   FeedbackContext c;c.document=String(p.document,STRINGENCODING::UTF8);c.path=String(p.localPath,STRINGENCODING::UTF8);
   c.epoch=p.epoch;c.entity=p.localEntity;c.layer=p.localLayer;c.parameter=p.localParameter;
   PublishFeedback(p.localLevel,String(p.localCode,STRINGENCODING::UTF8),String(p.text,STRINGENCODING::UTF8),c,p.occurrences);continue;
  }
  if(p.observationSize)
  {
   const auto *b=p.observation;const UInt64 epoch=delta::R64(b+16);
   const String document(p.document,STRINGENCODING::UTF8);
   if(epoch!=diagnosticEpoch || document!=diagnosticDocument)continue;
   const unsigned kind=delta::R32(b+4),state=delta::R32(b+8);
   const UInt64 object=delta::R64(b+40),material=delta::R64(b+48),binding=delta::R64(b+56);
   FeedbackContext c;c.document=document;c.epoch=epoch;c.entity=object?object:material;c.parameter=Int32(delta::R32(b+64));
   const String *label=diagnosticEntities.FindValue(kind==diagnostic::Binding?binding:material);
   if(!label)label=diagnosticEntities.FindValue(object);
   c.path=label?*label:String("Entity ")+String::IntToString(Int64(c.entity));
   // Binding/node identity stays in the key even if several nodes share one material.
   const String code=String(kind==diagnostic::Binding?"worker.binding.":(kind==diagnostic::Image?"worker.image.":(kind==diagnostic::Progress?"worker.progress.":"worker.diagnostic.")))+
       String::IntToString(Int64(kind))+String(".")+String::IntToString(Int64(binding));
   String text=String(reinterpret_cast<const Char*>(b+diagnostic::kHeader),STRINGENCODING::UTF8)+
       String(" | scene_revision=")+String::IntToString(Int64(delta::R64(b+24)))+
       String(" render_revision=")+String::IntToString(Int64(delta::R64(b+32)));
   if(state==diagnostic::Restored)
   {FeedbackResolved(code,c);Feedback(FeedbackLevel::Info,code+String(".restored"),text,c);}
   else Feedback(state==diagnostic::Warning?FeedbackLevel::Warning:FeedbackLevel::Info,code,text,c);
   continue;
  }
  FeedbackContext c;c.epoch=p.epoch;c.document=String(p.document,STRINGENCODING::UTF8);
  Feedback(p.error?FeedbackLevel::Error:FeedbackLevel::Info,p.error?String("worker.error"):String("worker.identity"),String(p.text,STRINGENCODING::UTF8),c);
 }
 FlushRepeats();
}
void FeedbackFlush() { DrainFeedback(false); }
void FeedbackShutdown() { DrainFeedback(true);FlushRepeats(true);stopping=true;if(display)display->Close();
#if defined(_WIN32)
 if(journal!=INVALID_HANDLE_VALUE){CloseHandle(journal);journal=INVALID_HANDLE_VALUE;}
#else
 journal.Close();
#endif
}
Int FeedbackWarnings() { return warnings; }
Bool OpenFeedback() { return display && display->Open(DLG_TYPE::ASYNC,kCinecyclesFeedbackCommandId,-1,-1,820,500); }
Bool RegisterFeedback()
{
 stopping=false;
 return RegisterCommandPlugin(kCinecyclesFeedbackCommandId,String("Cyclex Feedback Display"),PLUGINFLAG_HIDEPLUGINMENU,nullptr,String("Material, camera and worker diagnostics"),NewObjClear(Command)) &&
  RegisterMessagePlugin(kCinecyclesFeedbackEventId,String("Cyclex Feedback pump"),0,NewObjClear(Pump));
}
}
