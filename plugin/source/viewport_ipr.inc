// SPDX-License-Identifier: GPL-3.0-or-later
// VP1 prototype, included at the end of preview_legacy.inc (namespace cinecycles_legacy).
// Shows the Cyclex IPR image inside the editor view through the public BaseDraw::DrawTexture.
// The pump copies a finished IPR bitmap on the main thread; Draw only presents that copy and
// never reads the scene or waits for the worker. Without an IPR frame a 1:1 test grid is shown.
namespace
{
struct ViewportIprState
{
	cxplat::RwLock lock; // Draw may run outside the main thread.
	// Written on the main thread under the exclusive lock.
	BaseBitmap *image = nullptr;
	Bool enabled = false, grid = false;
	const BaseDocument *document = nullptr; // Identity only.
	const BaseDraw *view = nullptr;         // Identity only.
	Float x0 = 0, y0 = 0, x1 = 1, y1 = 1;   // Part of the safe frame covered by the image (IPR region).
	// Main thread only.
	const BaseDocument *owner = nullptr;    // Document in which the mode was switched on.
	BaseBitmap *source = nullptr, *work = nullptr;
	ViewportFrameKey key;
	Bool redraw = false;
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

// Red one-pixel border (clipping/offset), one-pixel checker (filtering), grey and RGB ramps (color).
Bool BuildViewportIprGrid(BaseBitmap *image, Int32 width, Int32 height)
{
	if (image->Init(width, height, 24) != IMAGERESULT::OK)
		return false;
	maxon::BaseArray<UChar> row;
	iferr (row.Resize(Int(width) * 3))
		return false;
	for (Int32 y = 0; y < height; ++y)
	{
		for (Int32 x = 0; x < width; ++x)
		{
			UChar *pixel = row.GetFirst() + Int(x) * 3;
			Int32 r, g, b;
			if (x == 0 || y == 0 || x == width - 1 || y == height - 1)
			{
				r = 255; g = 0; b = 0;
			}
			else if (x < width / 2)
			{
				r = g = b = ((x + y) & 1) ? 255 : 0;
			}
			else
			{
				const Int32 band = Min(Int32(4), y * 5 / height);
				const Int32 ramp = Int32(Int64(x - width / 2) * 255 / Max(Int32(1), width - width / 2 - 1));
				r = band == 0 || band == 1 ? ramp : 0;
				g = band == 0 || band == 2 ? ramp : 0;
				b = band == 0 || band == 3 ? ramp : 0;
				if (band == 4)
					r = g = b = 128;
			}
			pixel[0] = UChar(r); pixel[1] = UChar(g); pixel[2] = UChar(b);
		}
		if (!image->SetPixelCnt(0, y, width, row.GetFirst(), 3, COLORMODE::RGB, PIXELCNT::NONE))
			return false;
	}
	return true;
}

// Display values as a float texture. Measured in C4D 2026.4 with ACES 1.0 SDR: the viewport shows
// float texture values unchanged, but clips an 8-bit texture at about 208 of 255, with or without
// HUD texture flags. Do not apply any view or inverse view transform here.
Bool PrepareViewportIpr(const BaseBitmap& source, BaseBitmap& target)
{
	const Int32 width = source.GetBw(), height = source.GetBh();
	if (width <= 0 || height <= 0)
		return false;
	if ((target.GetBw() != width || target.GetBh() != height || target.GetBt() != 96) &&
			target.Init(width, height, 96) != IMAGERESULT::OK)
		return false;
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
void PullViewportIpr(const BaseDocument *document, const BaseDraw *renderView)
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
	const PreviewDialog::ViewportCopy result = g_dialog ?
		g_dialog->CopyForViewport(state.key, next, *state.source, frameDocument, frameView, x0, y0, x1, y1) :
		PreviewDialog::ViewportCopy::Empty;
	if (result == PreviewDialog::ViewportCopy::Busy || result == PreviewDialog::ViewportCopy::Same)
		return;
	Bool grid = false;
	// A frame of another document counts as no image.
	if (result == PreviewDialog::ViewportCopy::Empty || frameDocument != document)
	{
		// The grid follows the Render View and its size.
		Int32 left, top, width, height;
		if (!renderView || !ViewportIprFrame(renderView, left, top, width, height))
			return;
		if (state.grid && state.view == renderView && state.image &&
				state.image->GetBw() == width && state.image->GetBh() == height)
			return;
		if (!BuildViewportIprGrid(state.source, width, height))
			return;
		grid = true;
		next = ViewportFrameKey();
		frameDocument = document;
		frameView = renderView;
		x0 = y0 = 0;
		x1 = y1 = 1;
	}
	if (!PrepareViewportIpr(*state.source, *state.work) || !state.lock.TryLock())
		return;
	BaseBitmap *previous = state.image;
	state.image = state.work;
	state.work = previous;
	state.grid = grid;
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
	state.grid = state.redraw = false;
	state.key = ViewportFrameKey();
	state.document = nullptr;
	state.view = nullptr;
	state.lock.Unlock();
	EventAdd(); // Redraws the views, updates the check mark and makes the pump query GetTimer again.
}

void DrawViewportIpr(BaseDocument *document, BaseDraw *view, SCENEHOOKDRAW flags)
{
	ViewportIprState& state = g_viewportIpr;
	if (!document || !view || !(flags & SCENEHOOKDRAW::DRAW_PASS))
		return;
	// Timers do not run during a modal viewport drag.
	if (GeIsMainThread())
		PullViewportIpr(document, document->GetRenderBaseDraw());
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
	const DRAW_TEXTUREFLAGS texture = DRAW_TEXTUREFLAGS::TEMPORARY | DRAW_TEXTUREFLAGS::ALLOW_FLOATINGPOINT |
		(exact ? DRAW_TEXTUREFLAGS::INTERPOLATION_NEAREST : DRAW_TEXTUREFLAGS::INTERPOLATION_LINEAR);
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

class ViewportIprPump final : public MessageData
{
	Int32 GetTimer() override { return g_viewportIpr.enabled ? 40 : 0; }
	Bool CoreMessage(Int32 id, const BaseContainer&) override
	{
		if (!g_viewportIpr.enabled || !GeIsMainThreadAndNoDrawThread())
			return true;
		BaseDocument *document = GetActiveDocument();
		// Switching, closing or opening a document switches the mode off.
		if (!document || document != g_viewportIpr.owner)
		{
			SetViewportIpr(nullptr);
			return true;
		}
		if (id != MSG_TIMER)
			return true;
		PullViewportIpr(document, document->GetRenderBaseDraw());
		if (!g_viewportIpr.redraw)
			return true;
		g_viewportIpr.redraw = false;
		// The stored view is an identity; redraw it only while the document still owns it.
		for (Int32 i = 0; i < document->GetBaseDrawCount(); ++i)
			if (BaseDraw *view = document->GetBaseDraw(i); view && view == g_viewportIpr.view)
				DrawViews(DRAWFLAGS::ONLY_BASEDRAW | DRAWFLAGS::NO_EXPRESSIONS | DRAWFLAGS::NO_ANIMATION | DRAWFLAGS::FORCEFULLREDRAW, view);
		return true;
	}
};

class ViewportIprCommand final : public CommandData
{
	Int32 GetState(BaseDocument *, GeDialog *) override
	{
		return CMD_ENABLED | (g_viewportIpr.enabled ? CMD_VALUE : 0);
	}
	Bool Execute(BaseDocument *, GeDialog *) override
	{
		SetViewportIpr(g_viewportIpr.enabled ? nullptr : GetActiveDocument());
		return true;
	}
};
}

Bool RegisterViewportIpr();
Bool RegisterViewportIpr()
{
	AutoAlloc<BaseBitmap> icon;
	BaseBitmap *menuIcon = icon && cinecycles::LoadCyclexObjectIcon(icon) ? static_cast<BaseBitmap *>(icon) : nullptr;
	return RegisterMessagePlugin(kCyclexViewportIprEventId, "Cyclex IPR (Viewport) pump"_s, 0, NewObjClear(ViewportIprPump)) &&
		RegisterCommandPlugin(kCyclexViewportIprCommandId, "Cyclex IPR (Viewport)"_s, 0, menuIcon,
			"Show the Cyclex IPR image in the Render View; a 1:1 test grid is shown while there is no image"_s,
			NewObjClear(ViewportIprCommand));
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
