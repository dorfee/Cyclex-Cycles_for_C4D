// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
namespace cinecycles
{
enum class FeedbackLevel { Info, Warning, Error };
struct FeedbackContext
{
 cinema::String document, path;
 cinema::UInt64 epoch=0, entity=0;
 cinema::Int32 layer=0, parameter=0;
};
// Main-thread publication. Never call from Draw. No scene pointers retained.
void Feedback(FeedbackLevel level, const cinema::String& code, const cinema::String& text,
 const FeedbackContext& context=FeedbackContext());
void FeedbackBeginSnapshot(const FeedbackContext&);
void FeedbackEndSnapshot(const FeedbackContext&);
void FeedbackResolved(const cinema::String& code, const FeedbackContext& context=FeedbackContext());
// Owned text only; safe for passive viewport callbacks, including Draw/jobs.
// Queue copies bounded UTF-8/context; main event performs all UI/file work.
// Adjacent equal local messages coalesce with an exact occurrence count;
// severity/context changes and worker observations keep their queue order.
// Normal drains process the entry prefix with a cooperative 4ms dequeue target;
// pending work schedules a continuation. Export/shutdown drain the entry prefix.
// JSONL repeats aggregate at 1s, with final counts on resolve/export/shutdown.
void FeedbackDeferred(FeedbackLevel,const cinema::String& code,const cinema::String& text,
 const FeedbackContext& context=FeedbackContext());
// Transport callback: copies UTF-8 only; main event performs UI/file work.
void FeedbackWorker(const char *text, unsigned size, cinema::UInt64 epoch, bool error, const char *document=nullptr);
// Owned strings only; registered by scene capture outside Draw.
void FeedbackSession(const cinema::String& document,cinema::UInt64 epoch);
void FeedbackEntity(cinema::UInt64 epoch,cinema::UInt64 id,const cinema::String& path);
void FeedbackWorkerDiagnostic(const unsigned char *data,unsigned size,const char *document);
void FeedbackFlush();
void FeedbackShutdown();
cinema::Int FeedbackWarnings();
cinema::Bool OpenFeedback();
cinema::Bool RegisterFeedback();
}
