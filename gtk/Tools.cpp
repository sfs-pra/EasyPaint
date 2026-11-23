/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "Tools.h"

#include <glib/gi18n.h>

#include <math.h>
#include <stdlib.h>

#include <algorithm>

#include "App.h"
#include "Bitmap.h"
#include "CanvasView.h"
#include "Constants.h"
#include "Cursors.h"
#include "ImageIO.h"
#include "ImageOps.h"
#include "Painter.h"
#include "Settings.h"


static const float kGripSize = 6;

static uint32
PixelOf(rgb_color color)
{
	return ImageOps::MakePixel(color.red, color.green, color.blue,
		color.alpha);
}


// #pragma mark - Tool


Tool::Tool(CanvasView* canvas)
	:
	fCanvas(canvas)
{
}


Tool::~Tool()
{
}


void
Tool::MouseMoved(Point point, uint32 buttons)
{
}


void
Tool::MouseUp(Point point, uint32 buttons)
{
}


void
Tool::Finish()
{
}


void
Tool::DrawOverlay(Painter* view)
{
}


GdkCursor*
Tool::Cursor(Point viewPoint)
{
	return Cursors::System(Cursors::CURSOR_CROSS_HAIR);
}


bool
Tool::IsDrawingButton(uint32 buttons)
{
	return (buttons & (B_PRIMARY_MOUSE_BUTTON | B_SECONDARY_MOUSE_BUTTON))
		!= 0;
}


rgb_color
Tool::ColorFor(uint32 buttons)
{
	if ((buttons & B_SECONDARY_MOUSE_BUTTON) != 0)
		return gSettings->SecondaryColor();
	return gSettings->PrimaryColor();
}


void
Tool::SetUpPen(Painter* view, rgb_color color, float size)
{
	view->SetHighColor(color);
	view->SetPenSize(size);
}


void
Tool::DrawDot(Painter* view, Point point, float size)
{
	if (size <= 1.5f)
		view->FillRect(Rect(point, point));
	else
		view->FillEllipse(point, size / 2, size / 2);
}


Rect
Tool::StrokeBounds(Point a, Point b, float size) const
{
	Rect bounds(std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x),
		std::max(a.y, b.y));
	float inset = ceilf(size / 2) + 1;
	return bounds.InsetByCopy(-inset, -inset);
}


// #pragma mark - PenTool


PenTool::PenTool(CanvasView* canvas, bool eraser)
	:
	Tool(canvas),
	fEraser(eraser),
	fDrawing(false),
	fButtons(0)
{
}


void
PenTool::MouseDown(Point point, uint32 buttons)
{
	if (!IsDrawingButton(buttons))
		return;
	fCanvas->PushUndo();
	fDrawing = true;
	fButtons = buttons;
	fLast = point;
	_Stroke(point, point);
}


void
PenTool::MouseMoved(Point point, uint32 buttons)
{
	if (!fDrawing || point == fLast)
		return;
	_Stroke(fLast, point);
	fLast = point;
}


void
PenTool::MouseUp(Point point, uint32 buttons)
{
	fDrawing = false;
}


GdkCursor*
PenTool::Cursor(Point viewPoint)
{
	rgb_color fill = fEraser ? kBackgroundWhite : gSettings->PrimaryColor();
	return Cursors::Brush(gSettings->PenSize() * fCanvas->Zoom(), fill);
}


void
PenTool::_Stroke(Point from, Point to)
{
	float size = gSettings->PenSize();
	Painter* view = fCanvas->BeginDrawing();
	SetUpPen(view, fEraser ? kBackgroundWhite : ColorFor(fButtons), size);
	if (from == to)
		DrawDot(view, to, size);
	else
		view->StrokeLine(from, to);
	fCanvas->EndDrawing();
	fCanvas->InvalidateImage(StrokeBounds(from, to, size));
}


// #pragma mark - SprayTool


static int
RandomBelow(int bound)
{
	return rand() % bound;
}


SprayTool::SprayTool(CanvasView* canvas)
	:
	Tool(canvas),
	fDrawing(false),
	fButtons(0)
{
}


void
SprayTool::MouseDown(Point point, uint32 buttons)
{
	if (!IsDrawingButton(buttons))
		return;
	fCanvas->PushUndo();
	fDrawing = true;
	fButtons = buttons;
	_Spray(point);
}


void
SprayTool::MouseMoved(Point point, uint32 buttons)
{
	if (fDrawing)
		_Spray(point);
}


void
SprayTool::MouseUp(Point point, uint32 buttons)
{
	fDrawing = false;
}


GdkCursor*
SprayTool::Cursor(Point viewPoint)
{
	return Cursors::FromResource("cursor_spray");
}


void
SprayTool::_Spray(Point point)
{
	float size = gSettings->PenSize();
	ImageOps::SprayDot dots[12];
	ImageOps::SprayPattern(size, RandomBelow, dots);

	float dotSize = sqrtf(size);
	Painter* view = fCanvas->BeginDrawing();
	SetUpPen(view, ColorFor(fButtons), dotSize);
	Rect dirty(point, point);
	for (const ImageOps::SprayDot& dot : dots) {
		Point where(point.x + dot.x, point.y + dot.y);
		DrawDot(view, where, dotSize);
		dirty = dirty | Rect(where, where);
	}
	fCanvas->EndDrawing();
	fCanvas->InvalidateImage(dirty.InsetByCopy(-dotSize, -dotSize));
}


// #pragma mark - ShapeTool


ShapeTool::ShapeTool(CanvasView* canvas, shape kind)
	:
	Tool(canvas),
	fShape(kind),
	fDrawing(false),
	fButtons(0)
{
}


void
ShapeTool::MouseDown(Point point, uint32 buttons)
{
	if (!IsDrawingButton(buttons))
		return;
	fCanvas->PushUndo();
	fCanvas->SavePreviewBase();
	fDrawing = true;
	fButtons = buttons;
	fStart = fEnd = point;
	fDrawn = Rect();
	_Redraw();
}


void
ShapeTool::MouseMoved(Point point, uint32 buttons)
{
	if (!fDrawing || point == fEnd)
		return;
	fEnd = point;
	_Redraw();
}


void
ShapeTool::MouseUp(Point point, uint32 buttons)
{
	if (!fDrawing)
		return;
	fEnd = point;
	_Redraw();
	Finish();
}


void
ShapeTool::Finish()
{
	if (!fDrawing)
		return;
	fDrawing = false;
	fCanvas->DropPreviewBase();
}


void
ShapeTool::_Redraw()
{
	fCanvas->RestorePreviewBase();

	float size = gSettings->PenSize();
	Rect rect(std::min(fStart.x, fEnd.x), std::min(fStart.y, fEnd.y),
		std::max(fStart.x, fEnd.x), std::max(fStart.y, fEnd.y));
	Painter* view = fCanvas->BeginDrawing();
	if (fShape == SHAPE_LINE) {
		SetUpPen(view, ColorFor(fButtons), size);
		if (fStart == fEnd)
			DrawDot(view, fStart, size);
		else
			view->StrokeLine(fStart, fEnd);
	} else if (fStart != fEnd) {
		// As in the original: the outline is always the primary colour,
		// and the secondary button fills the shape with the secondary one.
		if ((fButtons & B_SECONDARY_MOUSE_BUTTON) != 0) {
			view->SetHighColor(gSettings->SecondaryColor());
			if (fShape == SHAPE_RECTANGLE)
				view->FillRect(rect);
			else
				view->FillEllipse(rect);
		}
		SetUpPen(view, gSettings->PrimaryColor(), size);
		if (fShape == SHAPE_RECTANGLE)
			view->StrokeRect(rect);
		else
			view->StrokeEllipse(rect);
	}
	fCanvas->EndDrawing();

	Rect drawn = StrokeBounds(fStart, fEnd, size);
	fCanvas->InvalidateImage(fDrawn.IsValid() ? drawn | fDrawn : drawn);
	fDrawn = drawn;
}


// #pragma mark - CurveTool


CurveTool::CurveTool(CanvasView* canvas)
	:
	Tool(canvas),
	fStep(0),
	fDrawing(false),
	fButtons(0)
{
}


void
CurveTool::MouseDown(Point point, uint32 buttons)
{
	if (!IsDrawingButton(buttons))
		return;
	switch (fStep) {
		case 0:
			// One undo step for the whole curve.
			fCanvas->PushUndo();
			fCanvas->SavePreviewBase();
			fPoints[0] = fPoints[1] = fPoints[2] = fPoints[3] = point;
			fStep = 1;
			break;
		case 1:
			fPoints[1] = fPoints[2] = point;
			fStep = 2;
			break;
		case 2:
			fPoints[2] = point;
			fStep = 3;
			break;
	}
	fDrawing = true;
	fButtons = buttons;
	_Redraw();
}


void
CurveTool::MouseMoved(Point point, uint32 buttons)
{
	if (!fDrawing)
		return;
	switch (fStep) {
		case 1:
			fPoints[3] = point;
			break;
		case 2:
			fPoints[1] = fPoints[2] = point;
			break;
		case 3:
			fPoints[2] = point;
			break;
	}
	_Redraw();
}


void
CurveTool::MouseUp(Point point, uint32 buttons)
{
	if (!fDrawing)
		return;
	MouseMoved(point, buttons);
	fDrawing = false;
	if (fStep == 3)
		Finish();
}


void
CurveTool::Finish()
{
	if (fStep == 0)
		return;
	fStep = 0;
	fDrawing = false;
	fCanvas->DropPreviewBase();
}


void
CurveTool::_Redraw()
{
	fCanvas->RestorePreviewBase();
	Painter* view = fCanvas->BeginDrawing();
	float size = gSettings->PenSize();
	SetUpPen(view, ColorFor(fButtons), size);
	if (fPoints[0] == fPoints[3] && fPoints[1] == fPoints[0])
		DrawDot(view, fPoints[0], size);
	else
		view->StrokeBezier(fPoints);
	fCanvas->EndDrawing();
	fCanvas->InvalidateImage(Rect());
}


// #pragma mark - FillTool


FillTool::FillTool(CanvasView* canvas)
	:
	Tool(canvas)
{
}


void
FillTool::MouseDown(Point point, uint32 buttons)
{
	if (!IsDrawingButton(buttons))
		return;
	fCanvas->PushUndo();
	int64 filled = ImageOps::FloodFill(fCanvas->Pixels(), (int32)point.x,
		(int32)point.y, PixelOf(ColorFor(buttons)));
	if (filled == 0) {
		fCanvas->DropLastUndo();
		return;
	}
	fCanvas->SetModified(true);
	fCanvas->InvalidateImage(Rect());
}


GdkCursor*
FillTool::Cursor(Point viewPoint)
{
	return Cursors::FromResource("cursor_fill");
}


// #pragma mark - ColorPickerTool


ColorPickerTool::ColorPickerTool(CanvasView* canvas)
	:
	Tool(canvas),
	fButtons(0)
{
}


void
ColorPickerTool::MouseDown(Point point, uint32 buttons)
{
	fButtons = buttons;
}


void
ColorPickerTool::MouseUp(Point point, uint32 buttons)
{
	rgb_color color;
	if (!IsDrawingButton(fButtons) || !fCanvas->PickColor(point, color))
		return;

	color.alpha = 255;
	App::SetColor((fButtons & B_SECONDARY_MOUSE_BUTTON) != 0 ? 1 : 0, color);

	// Hand back to the tool that was in use before the picker.
	App::SetTool(gSettings->PreviousTool());
}


GdkCursor*
ColorPickerTool::Cursor(Point viewPoint)
{
	return Cursors::FromResource("cursor_pipette");
}


// #pragma mark - MagnifierTool


MagnifierTool::MagnifierTool(CanvasView* canvas)
	:
	Tool(canvas)
{
}


void
MagnifierTool::MouseDown(Point point, uint32 buttons)
{
	if ((buttons & B_SECONDARY_MOUSE_BUTTON) != 0)
		fCanvas->ZoomOut(fCanvas->LastPointer());
	else if ((buttons & B_PRIMARY_MOUSE_BUTTON) != 0)
		fCanvas->ZoomIn(fCanvas->LastPointer());
}


GdkCursor*
MagnifierTool::Cursor(Point viewPoint)
{
	return Cursors::FromResource("cursor_loupe");
}


// #pragma mark - MarqueeTool


MarqueeTool::MarqueeTool(CanvasView* canvas)
	:
	Tool(canvas),
	fHasRect(false),
	fX(0),
	fY(0),
	fWidth(0),
	fHeight(0)
{
}


void
MarqueeTool::DrawOverlay(Painter* view)
{
	if (!fHasRect)
		return;
	Rect frame = fCanvas->ToView(_Rect());
	view->SetHighColor(0, 0, 255);
	view->SetLowColor(255, 255, 255);
	view->StrokeRectDashed(frame);
	view->FillRect(Rect(frame.right + 1, frame.bottom + 1,
		frame.right + kGripSize, frame.bottom + kGripSize));
}


bool
MarqueeTool::_InRect(Point point) const
{
	return fHasRect && _Rect().Contains(point);
}


bool
MarqueeTool::_InGrip(Point viewPoint) const
{
	if (!fHasRect)
		return false;
	Rect frame = fCanvas->ToView(_Rect());
	return viewPoint.x > frame.right && viewPoint.y > frame.bottom
		&& viewPoint.x <= frame.right + kGripSize + 1
		&& viewPoint.y <= frame.bottom + kGripSize + 1;
}


Rect
MarqueeTool::_Rect() const
{
	return Rect(fX, fY, fX + fWidth - 1, fY + fHeight - 1);
}


static Point
ClampToImage(CanvasView* canvas, Point point)
{
	point.x = std::max(0.0f, std::min(point.x, canvas->ImageWidth() - 1.0f));
	point.y = std::max(0.0f, std::min(point.y, canvas->ImageHeight() - 1.0f));
	return point;
}


void
MarqueeTool::_StartDrag(Point point)
{
	fAnchor = ClampToImage(fCanvas, point);
	fX = (int32)fAnchor.x;
	fY = (int32)fAnchor.y;
	fWidth = fHeight = 1;
	fHasRect = true;
}


void
MarqueeTool::_DragTo(Point point)
{
	point = ClampToImage(fCanvas, point);
	fX = (int32)std::min(point.x, fAnchor.x);
	fY = (int32)std::min(point.y, fAnchor.y);
	fWidth = (int32)fabsf(point.x - fAnchor.x) + 1;
	fHeight = (int32)fabsf(point.y - fAnchor.y) + 1;
}


void
MarqueeTool::_Invalidate()
{
	fCanvas->Invalidate();
}


// #pragma mark - SelectionTool


SelectionTool::SelectionTool(CanvasView* canvas)
	:
	MarqueeTool(canvas),
	fState(STATE_IDLE),
	fFloating(NULL)
{
}


SelectionTool::~SelectionTool()
{
	delete fFloating;
}


void
SelectionTool::MouseDown(Point point, uint32 buttons)
{
	if ((buttons & B_SECONDARY_MOUSE_BUTTON) != 0) {
		_ShowMenu();
		return;
	}
	if ((buttons & B_PRIMARY_MOUSE_BUTTON) == 0)
		return;

	if (fHasRect) {
		if (_InGrip(fCanvas->LastPointer())) {
			if (fFloating == NULL)
				_Lift();
			fState = STATE_RESIZING;
			return;
		}
		if (_InRect(point)) {
			if (fFloating == NULL)
				_Lift();
			fGrabOffset = Point(point.x - fX, point.y - fY);
			fState = STATE_MOVING;
			return;
		}
		Finish();
	}

	_StartDrag(point);
	fState = STATE_SELECTING;
	_Invalidate();
}


void
SelectionTool::MouseMoved(Point point, uint32 buttons)
{
	switch (fState) {
		case STATE_SELECTING:
			_DragTo(point);
			break;
		case STATE_MOVING:
			fX = (int32)(point.x - fGrabOffset.x);
			fY = (int32)(point.y - fGrabOffset.y);
			break;
		case STATE_RESIZING:
			fWidth = std::max((int32)1, (int32)point.x - fX + 1);
			fHeight = std::max((int32)1, (int32)point.y - fY + 1);
			break;
		default:
			return;
	}
	_Invalidate();
}


void
SelectionTool::MouseUp(Point point, uint32 buttons)
{
	if (fState == STATE_SELECTING) {
		_DragTo(point);
		// A click without a drag selects nothing.
		fHasRect = fWidth > 1 || fHeight > 1;
		_Invalidate();
		fCanvas->NotifyChanged();
	}
	fState = STATE_IDLE;
}


void
SelectionTool::Finish()
{
	_Commit();
	if (fHasRect) {
		fHasRect = false;
		_Invalidate();
		fCanvas->NotifyChanged();
	}
	fState = STATE_IDLE;
}


void
SelectionTool::DrawOverlay(Painter* view)
{
	if (fFloating != NULL) {
		view->DrawBitmap(fFloating, fFloating->Bounds(),
			fCanvas->ToView(_Rect()));
	}
	MarqueeTool::DrawOverlay(view);
}


GdkCursor*
SelectionTool::Cursor(Point viewPoint)
{
	if (fState == STATE_RESIZING || _InGrip(viewPoint))
		return Cursors::System(Cursors::CURSOR_RESIZE);
	if (fState == STATE_MOVING || _InRect(fCanvas->ToImage(viewPoint)))
		return Cursors::System(Cursors::CURSOR_MOVE);
	return Cursors::System(Cursors::CURSOR_CROSS_HAIR);
}


void
SelectionTool::Copy()
{
	if (!fHasRect)
		return;
	Bitmap* bitmap = _SelectedBitmap();
	ImageIO::CopyToClipboard(bitmap);
	delete bitmap;
}


void
SelectionTool::Delete()
{
	if (!fHasRect)
		return;
	if (fFloating != NULL) {
		// The hole was cleared when the selection was lifted.
		delete fFloating;
		fFloating = NULL;
	} else {
		fCanvas->PushUndo();
		ImageOps::FillRect(fCanvas->Pixels(), fX, fY, fWidth, fHeight,
			PixelOf(kBackgroundWhite));
	}
	fHasRect = false;
	fState = STATE_IDLE;
	fCanvas->SetModified(true);
	_Invalidate();
}


void
SelectionTool::Paste(Bitmap* bitmap, Point where)
{
	Finish();
	fCanvas->PushUndo();
	fFloating = bitmap;
	fX = (int32)where.x;
	fY = (int32)where.y;
	fWidth = bitmap->Width();
	fHeight = bitmap->Height();
	fHasRect = true;
	fState = STATE_IDLE;
	fCanvas->SetModified(true);
	_Invalidate();
}


void
SelectionTool::SelectAll()
{
	Finish();
	fX = fY = 0;
	fWidth = fCanvas->ImageWidth();
	fHeight = fCanvas->ImageHeight();
	fHasRect = true;
	_Invalidate();
	fCanvas->NotifyChanged();
}


// Takes the selected pixels off the image so they can move, leaving a
// white hole, as the original did.
void
SelectionTool::_Lift()
{
	fCanvas->PushUndo();
	fFloating = ImageIO::CopyRect(fCanvas->Image(), _Rect());
	ImageOps::FillRect(fCanvas->Pixels(), fX, fY, fWidth, fHeight,
		PixelOf(kBackgroundWhite));
	fCanvas->SetModified(true);
}


void
SelectionTool::_Commit()
{
	if (fFloating == NULL)
		return;
	Painter* view = fCanvas->BeginDrawing();
	view->DrawBitmap(fFloating, fFloating->Bounds(), _Rect());
	fCanvas->EndDrawing();
	delete fFloating;
	fFloating = NULL;
	fCanvas->SetModified(true);
	_Invalidate();
}


Bitmap*
SelectionTool::_SelectedBitmap() const
{
	if (fFloating == NULL)
		return ImageIO::CopyRect(fCanvas->Image(), _Rect());

	if (fFloating->Width() == fWidth && fFloating->Height() == fHeight)
		return ImageIO::Copy(fFloating);
	Bitmap* scaled = ImageIO::NewImage(fWidth, fHeight);
	if (scaled != NULL)
		ImageOps::Scale(fFloating->Pixels(), scaled->Pixels());
	return scaled;
}


void
SelectionTool::_ShowMenu()
{
	if (fCanvas->OnSelectionMenu)
		fCanvas->OnSelectionMenu();
}


// #pragma mark - TextTool


TextTool::TextTool(CanvasView* canvas)
	:
	MarqueeTool(canvas),
	fSelecting(false),
	fMoving(false),
	fUndoPushed(false),
	fWindowOpen(false)
{
}


TextTool::~TextTool()
{
	_CloseWindow();
}


void
TextTool::MouseDown(Point point, uint32 buttons)
{
	if ((buttons & B_SECONDARY_MOUSE_BUTTON) != 0) {
		if (_InRect(point))
			_OpenWindow();
		return;
	}
	if ((buttons & B_PRIMARY_MOUSE_BUTTON) == 0)
		return;

	if (fHasRect && _InRect(point)) {
		fMoving = true;
		fGrabOffset = Point(point.x - fX, point.y - fY);
		return;
	}
	if (fHasRect)
		Done(false);

	fSelecting = true;
	_StartDrag(point);
	_Invalidate();
}


void
TextTool::MouseMoved(Point point, uint32 buttons)
{
	if (fSelecting) {
		_DragTo(point);
		_Invalidate();
	} else if (fMoving) {
		fX = (int32)(point.x - fGrabOffset.x);
		fY = (int32)(point.y - fGrabOffset.y);
		_Render();
	}
}


void
TextTool::MouseUp(Point point, uint32 buttons)
{
	fMoving = false;
	if (!fSelecting)
		return;
	fSelecting = false;
	_DragTo(point);
	if (fWidth <= 1 && fHeight <= 1) {
		fHasRect = false;
		_Invalidate();
		return;
	}
	fCanvas->SavePreviewBase();
	fUndoPushed = false;
	fText = "";
	_OpenWindow();
	_Invalidate();
}


void
TextTool::Finish()
{
	fSelecting = false;
	fMoving = false;
	if (fHasRect)
		Done(false);
}


GdkCursor*
TextTool::Cursor(Point viewPoint)
{
	if (fMoving || _InRect(fCanvas->ToImage(viewPoint)))
		return Cursors::System(Cursors::CURSOR_MOVE);
	return Cursors::System(Cursors::CURSOR_CROSS_HAIR);
}


void
TextTool::SetText(const char* text)
{
	if (!fHasRect || fSelecting)
		return;
	fText = text;
	if (!fUndoPushed) {
		fCanvas->PushUndo();
		fUndoPushed = true;
	}
	_Render();
}


void
TextTool::Done(bool cancel)
{
	if (!fHasRect)
		return;
	if (cancel || fText.empty()) {
		fCanvas->RestorePreviewBase();
		if (fUndoPushed)
			fCanvas->DropLastUndo();
	}
	_CloseWindow();
	fCanvas->DropPreviewBase();
	fHasRect = false;
	fUndoPushed = false;
	fText = "";
	_Invalidate();
	fCanvas->NotifyChanged();
}


void
TextTool::_Render()
{
	fCanvas->RestorePreviewBase();
	if (!fText.empty()) {
		Painter* view = fCanvas->BeginDrawing();
		view->SetHighColor(gSettings->PrimaryColor());
		view->DrawText(fText.c_str(), _Rect(), gSettings->TextFont());
		fCanvas->EndDrawing();
		fCanvas->SetModified(true);
	}
	_Invalidate();
}


void
TextTool::_OpenWindow()
{
	if (fWindowOpen)
		return;
	fWindowOpen = true;
	if (fCanvas->OnOpenTextWindow)
		fCanvas->OnOpenTextWindow(fText.c_str());
}


void
TextTool::_CloseWindow()
{
	if (!fWindowOpen)
		return;
	fWindowOpen = false;
	if (fCanvas->OnCloseTextWindow)
		fCanvas->OnCloseTextWindow();
}
