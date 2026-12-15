// SPDX-License-Identifier: GPL-3.0-or-later
// VP1 prototype, included at the end of preview_legacy.inc (namespace cinecycles_legacy).
// Cyclex IPR inside the editor view: starts the Cyclex IPR backend (no window needed), renders at the
// pixel size of the view and draws the image through the public BaseDraw::DrawTexture.
// The pump copies a finished IPR bitmap on the main thread; Draw only presents that copy and
// never reads the scene or waits for the worker. Without an IPR frame the view stays as it is.
namespace
{
struct ViewportIprState
{
	cxplat::RwLock lock; // Draw may run outside the main thread.
	// Written on the main thread under the exclusive lock.
	BaseBitmap *image = nullptr;
	Bool enabled = false;
	const BaseDocument *document = nullptr; // Identity only.
	const BaseDraw *view = nullptr;         // Identity only.
	Float x0 = 0, y0 = 0, x1 = 1, y1 = 1;   // Part of the safe frame covered by the image (IPR region).
	// Main thread only.
	const BaseDocument *owner = nullptr;    // Document in which the mode was switched on.
	BaseBitmap *source = nullptr, *work = nullptr;
	ViewportFrameKey key;
	Bool redraw = false;
	Bool start = false; // A session is wanted as soon as the backend is free.
};
ViewportIprState g_viewportIpr;

// Geometry of the frame rendered by the view; GetSafeFrame returns inclusive pixels.
Bool ViewportIprFrame(const BaseDraw *view, Int32& left, Int32& top, Int32& width, Int32& height)
{
	Int32 right = 0, bottom = 0;
	view->GetSafeFrame(&left, &top, &right, &bottom);
	width = right - left + 1;
	height = bottom - top + 1;
	return width > 1 && height > 1 && Int64(width) * height <= 67108864;
}

// Display values as a float texture. Measured in C4D 2026.4 with ACES 1.0 SDR: the viewport shows
// float texture values unchanged, but clips an 8-bit texture at about 208 of 255, with or without
// HUD texture flags. Do not apply any view or inverse view transform here.
Bool PrepareViewportIpr(const maxon::StrongRef<PreparedPreviewFrame>& frame, const BaseBitmap& source, BaseBitmap& target)
{
	const Int32 width = frame ? frame->info.width : source.GetBw(), height = frame ? frame->info.height : source.GetBh();
	if (width <= 0 || height <= 0)
		return false;
	if ((target.GetBw() != width || target.GetBh() != height || target.GetBt() != 96) &&
			target.Init(width, height, 96) != IMAGERESULT::OK)
		return false;
	if (frame)
	{
		// The color pass already produced these floats.
		for (Int32 y = 0; y < height; ++y)
			if (!target.SetPixelCnt(0, y, width, reinterpret_cast<UChar *>(frame->view.GetFirst() + Int(y) * width * 3), 12,
					COLORMODE::RGBf, PIXELCNT::NONE))
				return false;
		return true;
	}
	maxon::BaseArray<UChar> bytes;
	maxon::BaseArray<Float32> floats;
	iferr (bytes.Resize(Int(width) * 3))
		return false;
	iferr (floats.Resize(Int(width) * 3))
		return false;
	for (Int32 y = 0; y < height; ++y)
	{
		source.GetPixelCnt(0, y, width, bytes.GetFirst(), 3, COLORMODE::RGB, PIXELCNT::NONE);
		for (Int32 i = 0; i < width * 3; ++i)
			floats[i] = Float32(bytes[i]) / 255.0f;
		if (!target.SetPixelCnt(0, y, width, reinterpret_cast<UChar *>(floats.GetFirst()), 12, COLORMODE::RGBf, PIXELCNT::NONE))
			return false;
	}
	return true;
}

// Main thread. Bitmaps are prepared outside the Draw lock and swapped in. Locks are only tried:
// a busy frame is picked up by the next call.
void PullViewportIpr(const BaseDocument *document)
{
	ViewportIprState& state = g_viewportIpr;
	if (!state.enabled || !document || document != state.owner)
		return;
	if (!state.source)
		state.source = BaseBitmap::Alloc();
	if (!state.work)
		state.work = BaseBitmap::Alloc();
	if (!state.source || !state.work)
		return;
	ViewportFrameKey next;
	const BaseDocument *frameDocument = state.document;
	const BaseDraw *frameView = state.view;
	Float x0 = 0, y0 = 0, x1 = 1, y1 = 1;
	maxon::StrongRef<PreparedPreviewFrame> frame;
	const PreviewDialog::ViewportCopy result = g_dialog ?
		g_dialog->CopyForViewport(state.key, next, *state.source, frame, frameDocument, frameView, x0, y0, x1, y1) :
		PreviewDialog::ViewportCopy::Empty;
	if (result == PreviewDialog::ViewportCopy::Busy || result == PreviewDialog::ViewportCopy::Same)
		return;
	// A frame of another document counts as no image.
	if (result == PreviewDialog::ViewportCopy::Empty || frameDocument != document)
	{
		if (!state.view || !state.lock.TryLock())
			return;
		state.key = ViewportFrameKey();
		state.document = nullptr;
		state.view = nullptr;
		state.lock.Unlock();
		EventAdd(); // Back to the normal view.
		return;
	}
	const UInt64 prepareStart = MonotonicUs();
	if (!PrepareViewportIpr(frame, *state.source, *state.work))
		return;
	// The view keeps an uploaded texture per bitmap and re-uploads it when the dirty count changes:
	// one upload per new frame instead of one per view redraw.
	state.work->SetDirty();
	Trace(kTraceViewportPrepareUs, nullptr, 0, 0, Int32(MonotonicUs() - prepareStart));
	if (!state.lock.TryLock())
		return;
	BaseBitmap *previous = state.image;
	state.image = state.work;
	state.work = previous;
	state.key = next;
	state.document = frameDocument;
	state.view = frameView;
	state.x0 = x0; state.y0 = y0; state.x1 = x1; state.y1 = y1;
	state.lock.Unlock();
	state.redraw = true;
}

// Main thread. A null document switches the mode off.
void SetViewportIpr(const BaseDocument *owner)
{
	ViewportIprState& state = g_viewportIpr;
	state.lock.Lock();
	state.enabled = owner != nullptr;
	state.owner = owner;
	state.redraw = false;
	state.start = owner != nullptr;
	state.key = ViewportFrameKey();
	state.document = nullptr;
	state.view = nullptr;
	state.lock.Unlock();
	if (!owner && g_dialog)
	{
		g_dialog->StopForViewport();
		g_dialog->RedrawImage();
	}
	EventAdd(); // Redraws the views, updates the check mark and makes the pump query GetTimer again.
}

void DrawViewportIpr(BaseDocument *document, BaseDraw *view, SCENEHOOKDRAW flags)
{
	ViewportIprState& state = g_viewportIpr;
	if (!document || !view || !(flags & SCENEHOOKDRAW::DRAW_PASS))
		return;
	// Timers do not run during a modal viewport drag.
	if (GeIsMainThread())
		PullViewportIpr(document);
	state.lock.LockShared();
	finally { state.lock.UnlockShared(); };
	if (!state.enabled || !state.image || document != state.document || view != state.view)
		return;
	const Int32 imageWidth = state.image->GetBw(), imageHeight = state.image->GetBh();
	Int32 left, top, width, height;
	if (imageWidth <= 0 || imageHeight <= 0 || !ViewportIprFrame(view, left, top, width, height))
		return;
	const Float l = left + Floor(state.x0 * width + 0.5), r = left + Floor(state.x1 * width + 0.5);
	const Float t = top + Floor(state.y0 * height + 0.5), b = top + Floor(state.y1 * height + 0.5);
	const Bool exact = Int32(r - l) == imageWidth && Int32(b - t) == imageHeight;
	const Vector points[4] = { Vector(l, t, 0), Vector(r, t, 0), Vector(r, b, 0), Vector(l, b, 0) };
	const Vector colors[4] = { Vector(1), Vector(1), Vector(1), Vector(1) };
	const Vector normals[4] = { Vector(0, 0, 1), Vector(0, 0, 1), Vector(0, 0, 1), Vector(0, 0, 1) };
	const Vector uvs[4] = { Vector(0, 0, 0), Vector(1, 0, 0), Vector(1, 1, 0), Vector(0, 1, 0) };
	// Not TEMPORARY: a temporary texture is uploaded again at every view redraw (~11 MB float at 720p,
	// dozens of redraws per second during navigation). The cached one follows the bitmap dirty count.
	const DRAW_TEXTUREFLAGS texture = DRAW_TEXTUREFLAGS::ALLOW_FLOATINGPOINT |
		(exact ? DRAW_TEXTUREFLAGS::INTERPOLATION_NEAREST : DRAW_TEXTUREFLAGS::INTERPOLATION_LINEAR);
	const UInt64 drawStart = MonotonicUs();
	finally { Trace(kTraceViewportDrawUs, view, 0, 0, Int32(MonotonicUs() - drawStart)); };
	const GeData useZ = view->GetDrawParam(DRAW_PARAMETER_USE_Z);
	finally
	{
		view->SetDrawParam(DRAW_PARAMETER_USE_Z, useZ);
		view->SetMatrix_Matrix(nullptr, Matrix());
	};
	view->SetMatrix_Screen();
	view->SetLightList(BDRAW_SETLIGHTLIST_NOLIGHTS);
	view->SetTransparency(0);
	view->SetDrawParam(DRAW_PARAMETER_USE_Z, GeData(false));
	view->DrawTexture(state.image, points, colors, normals, uvs, 4, DRAW_ALPHA::NONE, texture);
}

Bool ViewportIprEnabled() { return g_viewportIpr.enabled; }

// One render pixel per screen pixel: Preview scale and the Render Settings size are not used here.
Bool ViewportIprSize(BaseDocument *document, Int32& width, Int32& height)
{
	if (!g_viewportIpr.enabled || !document || document != g_viewportIpr.owner)
		return false;
	BaseDraw *view = document->GetRenderBaseDraw();
	if (!view)
		view = document->GetActiveBaseDraw(); // Same fallback as the camera reader.
	RenderData *data = document->GetActiveRenderData();
	Int32 left, top, w, h;
	// Non-square pixels keep the Render Settings size: the view frame is already stretched.
	if (!view || !data || Abs(lux::Real(*data, RDATA_PIXELASPECT, 1) - 1) > 0.0001 ||
			!ViewportIprFrame(view, left, top, w, h) || Int64(w) * h > 16777216)
		return false;
	width = w;
	height = h;
	return true;
}

class ViewportIprPump final : public MessageData
{
	Int32 GetTimer() override
	{
		return g_viewportIpr.enabled || (g_dialog && g_dialog->Headless()) ? 30 : 0;
	}
	static void RedrawIfNew(BaseDocument *document)
	{
		PullViewportIpr(document);
		if (!g_viewportIpr.redraw)
			return;
		g_viewportIpr.redraw = false;
		// The stored view is an identity; redraw it only while the document still owns it.
		for (Int32 i = 0; i < document->GetBaseDrawCount(); ++i)
			if (BaseDraw *view = document->GetBaseDraw(i); view && view == g_viewportIpr.view)
				DrawViews(DRAWFLAGS::ONLY_BASEDRAW | DRAWFLAGS::NO_EXPRESSIONS | DRAWFLAGS::NO_ANIMATION | DRAWFLAGS::FORCEFULLREDRAW, view);
	}
	Bool CoreMessage(Int32 id, const BaseContainer&) override
	{
		if (!g_dialog || !GeIsMainThreadAndNoDrawThread())
			return true;
		if (!g_viewportIpr.enabled)
		{
			// Drain a stopped session that has no window timer.
			if (id == MSG_TIMER && g_dialog->Headless())
			{
				g_dialog->SyncHeadless();
				g_dialog->HeadlessTick();
				g_dialog->FinishHeadless();
			}
			return true;
		}
		BaseDocument *document = GetActiveDocument();
		// Switching, closing or opening a document switches the mode off.
		if (!document || document != g_viewportIpr.owner)
		{
			SetViewportIpr(nullptr);
			return true;
		}
		if (id == kCinecyclesPreviewEventId)
		{
			// Prepared frame: show it without waiting for the timer.
			g_dialog->PresentForViewport();
			RedrawIfNew(document);
			return true;
		}
		if (id != MSG_TIMER)
			return true;
		g_dialog->SyncHeadless();
		g_dialog->HeadlessTick();
		if (g_viewportIpr.start && (g_dialog->SessionLive() || !g_dialog->BackendBusy()))
		{
			g_viewportIpr.start = false;
			if (!g_dialog->SessionLive())
				g_dialog->StartForViewport();
		}
		else if (!g_viewportIpr.start && g_dialog->Headless() && !g_dialog->BackendBusy())
		{
			// The start failed or the session ended and no window shows why.
			const String reason = String("Cyclex IPR (Viewport): ") + g_dialog->StatusText();
			GePrint(reason);
			StatusSetText(reason);
			SetViewportIpr(nullptr);
			return true;
		}
		RedrawIfNew(document);
		return true;
	}
};

// One command of the Cyclex IPR menu in the view panel.
class ViewportActionCommand final : public CommandData
{
	const Int32 _action;

	static Int32 NavigationEdge(Int32 action)
	{
		return action == kViewportNav192 ? 192 : (action == kViewportNav384 ? 384 : 768);
	}
	Bool IsSetting() const
	{
		return _action == kViewportFinalQuality || _action == kViewportDenoise ||
			_action == kViewportNavAuto || (_action >= kViewportNav192 && _action <= kViewportNavFull);
	}

public:
	explicit ViewportActionCommand(Int32 action) : _action(action) { }
	Int32 GetState(BaseDocument *document, GeDialog *) override
	{
		if (!g_dialog)
			return 0;
		Bool enabled = g_dialog->SessionLive(), checked = false;
		if (IsSetting())
		{
			// Stored in the document, available without a running IPR.
			BaseVideoPost *settings = FindRenderSettings(document);
			if (!settings)
				return 0;
			const BaseContainer& bc = settings->GetDataInstanceRef();
			const Bool finalQuality = bc.GetBool(kIprUseFinalId, false);
			const Int32 resolution = bc.GetInt32(kInputResolutionId, 2);
			enabled = true;
			if (_action == kViewportFinalQuality)
				checked = finalQuality;
			else if (_action == kViewportDenoise)
			{
				enabled = !finalQuality;
				render::Settings values;
				checked = ReadRenderSettings(bc, true, 0, values) && values.b(render::Denoise);
			}
			else if (_action == kViewportNavFull)
				checked = resolution == 1;
			else if (_action == kViewportNavAuto)
				checked = resolution == 2;
			else
				checked = resolution == 0 && bc.GetInt32(kInteractiveEdgeId, 192) == NavigationEdge(_action);
		}
		else if (_action == kViewportPause)
		{
			enabled = g_dialog->PauseAvailable();
			checked = enabled && g_dialog->SessionPaused();
		}
		else if (_action == kViewportClay)
		{
			enabled = g_dialog->ClayAvailable();
			checked = g_dialog->Clay();
		}
		else if (_action == kViewportCopyImage)
			enabled = g_dialog->HasImage();
		else if (_action == kViewportGreyscale)
			checked = g_dialog->Greyscale();
		else if (_action == kViewportRgba || _action == kViewportRgb || _action == kViewportAlpha)
			checked = g_dialog->Channel() == (_action == kViewportRgba ? 2 : (_action == kViewportRgb ? 0 : 1));
		return (enabled ? CMD_ENABLED : 0) | (checked ? CMD_VALUE : 0);
	}
	Bool Execute(BaseDocument *document, GeDialog *) override
	{
		if (!g_dialog || !document || !(GetState(document, nullptr) & CMD_ENABLED))
			return true;
		if (IsSetting())
		{
			BaseVideoPost *settings = FindRenderSettings(document);
			document->StartUndo();
			document->AddUndo(UNDOTYPE::CHANGE, settings);
			BaseContainer& bc = settings->GetDataInstanceRef();
			if (_action == kViewportFinalQuality)
				bc.SetBool(kIprUseFinalId, !bc.GetBool(kIprUseFinalId, false));
			else if (_action == kViewportDenoise)
			{
				render::Settings values;
				if (ReadRenderSettings(bc, true, 0, values))
					bc.SetBool(SettingId(render::Denoise, true), !values.b(render::Denoise));
			}
			else if (_action == kViewportNavFull)
				bc.SetInt32(kInputResolutionId, 1);
			else if (_action == kViewportNavAuto)
				bc.SetInt32(kInputResolutionId, 2);
			else
			{
				bc.SetInt32(kInputResolutionId, 0);
				bc.SetInt32(kInteractiveEdgeId, NavigationEdge(_action));
			}
			bc.SetInt32(kSettingsSchemaId, 1);
			settings->SetDirty(DIRTYFLAGS::DATA);
			document->EndUndo();
		}
		else
		{
			// Stop also ends the viewport mode; a windowless session is stopped by it already.
			if (_action == kViewportStop && g_viewportIpr.enabled)
				SetViewportIpr(nullptr);
			if (_action != kViewportStop || g_dialog->SessionLive())
				g_dialog->ViewportCommand(_action);
		}
		EventAdd(); // Updates the check marks.
		return true;
	}
};

Bool RegisterViewportActions()
{
	struct Entry { Int32 action; const char *name; const char *help; };
	static constexpr Entry entries[] = {
		{ kViewportPause, "Pause IPR", "Pause or resume the running Cyclex IPR" },
		{ kViewportReload, "Reload IPR Scene", "Restart the Cyclex IPR and send the whole scene again" },
		{ kViewportStop, "Stop IPR", "Stop the Cyclex IPR" },
		{ kViewportFinalQuality, "IPR Final Quality", "Preview with the Final render settings" },
		{ kViewportDenoise, "IPR Denoise", "Denoise the Cyclex IPR" },
		{ kViewportClay, "IPR Clay", "Show the scene with a clay material" },
		{ kViewportRgba, "IPR Channel: RGBA", "Show color over the alpha checker" },
		{ kViewportRgb, "IPR Channel: RGB", "Show color only" },
		{ kViewportAlpha, "IPR Channel: Alpha", "Show alpha only" },
		{ kViewportGreyscale, "IPR Greyscale", "Show luminance" },
		{ kViewportNav192, "IPR Navigation: 192 px (fastest)", "Image size while the scene is being changed" },
		{ kViewportNav384, "IPR Navigation: 384 px", "Image size while the scene is being changed" },
		{ kViewportNav768, "IPR Navigation: 768 px", "Image size while the scene is being changed" },
		{ kViewportNavFull, "IPR Navigation: Full Resolution", "Keep the full image size while the scene is being changed" },
		{ kViewportCopyImage, "Copy IPR Image", "Copy the current IPR image to the clipboard" },
		{ kViewportNavAuto, "IPR Navigation: Automatic", "Choose the image size from the measured render time while the camera moves" },
	};
	static_assert(sizeof(entries) / sizeof(entries[0]) == kViewportActionCount, "Every view panel action needs a command");
	for (const Entry& entry : entries)
		if (!RegisterCommandPlugin(kCyclexViewportActionBase + entry.action, String(entry.name), PLUGINFLAG_HIDEPLUGINMENU, nullptr,
				String(entry.help), NewObjClear(ViewportActionCommand, entry.action)))
			return false;
	return true;
}

class ViewportIprCommand final : public CommandData
{
	Int32 GetState(BaseDocument *, GeDialog *) override
	{
		return CMD_ENABLED | (g_viewportIpr.enabled ? CMD_VALUE : 0);
	}
	Bool Execute(BaseDocument *, GeDialog *) override
	{
		const Bool enable = !g_viewportIpr.enabled;
		SetViewportIpr(enable ? GetActiveDocument() : nullptr);
		// One display at a time: the window gives its running session to the viewport.
		if (enable && g_dialog)
			g_dialog->HandOverToViewport();
		return true;
	}
};
}

Bool RegisterViewportIpr();
Bool RegisterViewportIpr()
{
	AutoAlloc<BaseBitmap> icon;
	BaseBitmap *menuIcon = icon && cinecycles::LoadCyclexIcon(icon, "cyclex_ipr_viewport"_s) ? static_cast<BaseBitmap *>(icon) : nullptr;
	return RegisterMessagePlugin(kCyclexViewportIprEventId, "Cyclex IPR (Viewport) pump"_s, 0, NewObjClear(ViewportIprPump)) &&
		RegisterCommandPlugin(kCyclexViewportIprCommandId, "Cyclex IPR (Viewport)"_s, 0, menuIcon,
			"Start the Cyclex IPR and show it in the Render View at the view resolution"_s,
			NewObjClear(ViewportIprCommand)) &&
		RegisterViewportActions();
}
void ShutdownViewportIpr();
void ShutdownViewportIpr()
{
	g_viewportIpr.lock.Lock();
	g_viewportIpr.enabled = false;
	g_viewportIpr.document = nullptr;
	g_viewportIpr.view = nullptr;
	g_viewportIpr.owner = nullptr;
	BaseBitmap::Free(g_viewportIpr.image);
	BaseBitmap::Free(g_viewportIpr.source);
	BaseBitmap::Free(g_viewportIpr.work);
	g_viewportIpr.lock.Unlock();
}
