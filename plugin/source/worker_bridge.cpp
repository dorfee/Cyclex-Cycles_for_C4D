// SPDX-License-Identifier: GPL-3.0-or-later
// Pixel-buffer/color path adapted from Maxon's SDK examples_ocio.cpp,
// OcioAwareRenderer::Execute (SDK 2026.3). Native process path follows LuxC4D's
// explicit-argument external renderer launch, with owned handles and deadlines.
#include "../../core/worker_client.h"
#include "../../core/worker_location.h"
#include "maxon/utilities/undef_win_macros.h"

#include "../res/description/vpcinecycles.h"
#include "c4d_shader.h"
#include "ddoc.h"
#include "scene_bridge.h"
#include "lux_parameter_access.h"

namespace cinecycles
{
using namespace cinema;
namespace
{
struct Output
{
	VideoPostStruct *vps;
	VPBuffer *buffer;
	const OcioConverter *ocio;
	Bool basicNonlinear;
	maxon::BaseArray<Float32> line;
};
bool
Cancelled(void *data)
{
	const auto *output = static_cast<Output *>(data);
	return output->vps->thread && output->vps->thread->TestBreak();
}
bool
WriteFrame(void *data, const float *pixels, unsigned width, unsigned height)
{
	iferr_scope_handler
	{
		return false;
	};
	auto& output = *static_cast<Output *>(data);
	// Validate the callback extent before indexing or writing the SDK buffer.
	if (!pixels || width != static_cast<unsigned>(output.buffer->GetBw()) ||
			height != static_cast<unsigned>(output.buffer->GetBh()))
		return false;
	output.line.Resize(static_cast<Int>(width) * 4) iferr_return;
	for (unsigned y = 0; y < height; ++y)
	{
		if (Cancelled(data))
			return false;
		for (unsigned x = 0; x < width; ++x)
		{
			const float *p = pixels + (static_cast<UInt64>(y) * width + x) * 4;
			Vector color(p[0], p[1], p[2]);
			if (output.ocio)
				color = output.ocio->TransformColor(color, COLORSPACETRANSFORMATION::OCIO_LINEAR_TO_RENDERING);
			else if (output.basicNonlinear)
				color = Vector(BasicTransformColor(color, COLORSPACETRANSFORMATION::LINEAR_TO_SRGB));
			const Int i = static_cast<Int>(x) * 4;
			output.line[i] = static_cast<Float32>(color.x);
			output.line[i + 1] = static_cast<Float32>(color.y);
			output.line[i + 2] = static_cast<Float32>(color.z);
			output.line[i + 3] = p[3];
		}
		if (!output.buffer->SetLine(
					0, static_cast<Int32>(y), static_cast<Int32>(width), output.line.GetFirst(), 32, false))
			return false;
	}
	return true;
}
}

RENDERRESULT
RenderWithWorker(BaseVideoPost *node, VideoPostStruct *vps)
{
	iferr_scope_handler
	{
		return RENDERRESULT::OUTOFMEMORY;
	};
	if (!node || !vps || !vps->doc || !vps->render)
		return RENDERRESULT::FAILED;
	VPBuffer *buffer = vps->render->GetBuffer(VPBUFFER_RGBA, NOTOK);
	if (!buffer || buffer->GetBt() != 32 || buffer->GetCpp() != 4)
	{
		GePrint("Cinecycles: first bridge requires a 32-bit RGBA output buffer."_s);
		return RENDERRESULT::FAILED;
	}
	wchar_t directory[16000]{};
	if (!runtime::ResolveWorkerFolder(directory, 16000))
	{
		GePrint(
			"Cinecycles: worker folder is not configured or is invalid. Select the folder in Cinecycles Preview and press Start/Render to save it. An explicit CINECYCLES_WORKER_DIR overrides the saved folder."_s);
		return RENDERRESULT::FAILED;
	}
	wchar_t executable[16384];
	if (swprintf_s(executable, L"%s\\cinecycles_worker.exe", directory) < 0)
		return RENDERRESULT::FAILED;
	Bytes snapshot;
	String error;
	if (!ExportSnapshot(vps->doc, vps->thread, buffer->GetBw(), buffer->GetBh(), snapshot, error))
	{
		GePrint(error);
		return vps->thread && vps->thread->TestBreak() ? RENDERRESULT::USERBREAK : RENDERRESULT::FAILED;
	}
	Bytes payload;
	payload.Resize(24 + snapshot.GetCount()) iferr_return;
	UChar *bytes = payload.GetFirst();
	ClearMem(bytes, payload.GetCount());
	client::Put64(bytes, 1);
	client::Put32(bytes + 8, static_cast<unsigned>(buffer->GetBw()));
	client::Put32(bytes + 12, static_cast<unsigned>(buffer->GetBh()));
	const BaseContainer& settings = node->GetDataInstanceRef();
	const Int32 samples = settings.GetInt32(CC_FINAL_SAMPLES, 256), device = settings.GetInt32(CC_DEVICE, 1);
	if (samples < 1 || samples > 1048576 || device < 0 || device > 1)
		return RENDERRESULT::FAILED;
	client::Put32(bytes + 16, static_cast<unsigned>(samples));
	client::Put32(bytes + 20, static_cast<unsigned>(device));
	CopyMem(snapshot.GetFirst(), bytes + 24, snapshot.GetCount());
	Output output{ vps, buffer, nullptr, false, {} };
	if (lux::Integer(*vps->doc, DOCUMENT_COLOR_MANAGEMENT) == DOCUMENT_COLOR_MANAGEMENT_OCIO)
	{
		output.ocio = OcioConverter::Init(vps->doc) iferr_return;
	}
	else
	{
		const InitRenderStruct renderInit(vps->doc);
		output.basicNonlinear = !renderInit.linear_workflow;
	}
	client::Options options{};
	options.executable = executable;
	options.resources = directory;
	options.payload = bytes;
	options.payload_size = static_cast<unsigned>(payload.GetCount());
	options.width = static_cast<unsigned>(buffer->GetBw());
	options.height = static_cast<unsigned>(buffer->GetBh());
	options.revision = 1;
	options.cancelled = Cancelled;
	options.frame = WriteFrame;
	options.context = &output;
	const client::Result result = client::Run(options);
	if (result == client::Result::Ok)
		return RENDERRESULT::OK;
	if (result == client::Result::Cancelled)
		return RENDERRESULT::USERBREAK;
	GePrint("Cinecycles: worker bridge failed. Result code:"_s);
	GePrint(String::IntToString(static_cast<Int32>(result)));
	return RENDERRESULT::FAILED;
}
}
