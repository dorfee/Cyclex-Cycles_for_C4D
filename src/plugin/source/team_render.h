// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "c4d_videopostdata.h"
#include "lib_net.h"
#include "scene_bridge.h"
#include "../../shared/scene_limits.h"
#include "../../core/render_capabilities.h"
namespace cinecycles {
struct TeamFrame;
constexpr unsigned kNetMagic=0x31525443,kNetHeader=64,kNetMessage=1987654322;
enum NetOperation:unsigned {NetAcquire=1,NetHello=2,NetSubmit=3,NetPulse=4,NetAbort=5,NetLeave=6};
enum NetReply:unsigned {NetWait=0,NetTask=1,NetDone=2,NetRejected=3,NetAccepted=4,NetStale=5};
Bool IsTeamSingleFrame(const cinema::VideoPostStruct*);
Bool BeginTeamFrame(TeamFrame*&,cinema::BaseVideoPost*,cinema::BaseDocument*,cinema::RenderJob*,const cinema::NetRenderData*,cinema::MultipassBitmap*,cinema::BaseThread*,cinema::Int32&);
void EndTeamFrame(TeamFrame*&);
Bool TeamFrameMessage(TeamFrame*,const cinema::C4DUuid&,const cinema::NetRenderBuffer&,cinema::NetRenderBuffer*);
cinema::VPBuffer* TeamFrameBuffer(TeamFrame*,cinema::Bool alpha);
Bool TeamFramePreview(TeamFrame*,Bytes&,render::Job&,cinema::UInt64&);
Bool TeamFrameResult(TeamFrame*,Bytes&,render::Job&,cinema::String&);
void TeamFrameCompleted(TeamFrame*,cinema::Bool);
cinema::Bool TeamFrameClientsClosed(TeamFrame*);
cinema::RENDERRESULT RenderTeamWithWorker(cinema::BaseVideoPost*,cinema::VideoPostStruct*,TeamFrame*);
}
