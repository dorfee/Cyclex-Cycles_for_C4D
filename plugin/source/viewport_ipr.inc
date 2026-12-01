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

// Main thread. Both locks are only tried: a busy frame is picked up by the next call.
void PullViewportIpr(const BaseDocument *document, const BaseDraw *renderView)
{
	ViewportIprState& state = g_viewportIpr;
	if (!state.enabled || !state.lock.TryLock())
		return;
	finally { state.lock.Unlock(); };
	if (!state.image)
		state.image = BaseBitmap::Alloc();
	if (!state.image)
		return;
	ViewportFrameKey next;
	const PreviewDialog::ViewportCopy result = g_dialog ?
		g_dialog->CopyForViewport(state.key, next, *state.image, state.document, state.view,
			state.x0, state.y0, state.x1, state.y1) : PreviewDialog::ViewportCopy::Empty;
	if (result == PreviewDialog::ViewportCopy::Busy || result == PreviewDialog::ViewportCopy::Same)
		return;
	if (result == PreviewDialog::ViewportCopy::Copied)
	{
		state.key = next;
		state.grid = false;
		state.redraw = true;
		return;
	}
	// No IPR image: the grid follows the Render View and its size.
	Int32 left, top, width, height;
	if (!document || !renderView || !ViewportIprFrame(renderView, left, top, width, height))
		return;
	if (state.grid && state.document == document && state.view == renderView &&
			state.image->GetBw() == width && state.image->GetBh() == height)
		return;
	state.key = ViewportFrameKey();
	state.document = document;
	state.view = renderView;
	state.x0 = state.y0 = 0;
	state.x1 = state.y1 = 1;
	state.grid = BuildViewportIprGrid(state.image, width, height);
	if (!state.grid)
		state.image->FlushAll();
	state.redraw = true;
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
	// The bitmap is already display-referred, as HUD images are.
	DRAW_TEXTUREFLAGS texture = view->GetPreferredHUDTextureFlags() & ~DRAW_TEXTUREFLAGS::INTERPOLATION_MASK;
	texture |= DRAW_TEXTUREFLAGS::TEMPORARY |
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
		if (id != MSG_TIMER || !g_viewportIpr.enabled || !GeIsMainThreadAndNoDrawThread())
			return true;
		BaseDocument *document = GetActiveDocument();
		if (!document)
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
		g_viewportIpr.lock.Lock();
		g_viewportIpr.enabled = !g_viewportIpr.enabled;
		g_viewportIpr.grid = false;
		g_viewportIpr.key = ViewportFrameKey();
		g_viewportIpr.document = nullptr;
		g_viewportIpr.view = nullptr;
		g_viewportIpr.lock.Unlock();
		EventAdd(); // Redraws the views, updates the check mark and makes the pump query GetTimer again.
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
	BaseBitmap::Free(g_viewportIpr.image);
	g_viewportIpr.lock.Unlock();
}
