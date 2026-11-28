/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "CanvasView.h"

#include <gtk/gtk.h>

#include <math.h>

#include <algorithm>

#include "Cursors.h"
#include "ImageIO.h"
#include "Painter.h"
#include "Settings.h"
#include "Tools.h"


static const float kGripSize = 6;
// 2 %, so a fitted 12 megapixel photo still fits a small window.
static const float kMinZoom = 0.02f;
static const float kMaxZoom = 16.0f;


CanvasView::CanvasView(Bitmap* image)
	:
	fWidget(NULL),
	fImage(image),
	fPainter(NULL),
	fPreviewBase(NULL),
	fActiveTool(NULL),
	fZoom(1.0f),
	fModified(false),
	fButtons(0),
	fPressedButton(0),
	fResizingCanvas(false),
	fResizeOriginal(NULL),
	fLastPointer(-1, -1),
	fHasPendingScroll(false),
	fScrollSource(0),
	fSpaceDown(false),
	fPanning(false),
	fZoomScroll(0)
{
	fSelectionTool = new SelectionTool(this);
	fTextTool = new TextTool(this);
	fTools[TOOL_SELECTION] = fSelectionTool;
	fTools[TOOL_ERASER] = new PenTool(this, true);
	fTools[TOOL_COLOR_PICKER] = new ColorPickerTool(this);
	fTools[TOOL_MAGNIFIER] = new MagnifierTool(this);
	fTools[TOOL_PEN] = new PenTool(this, false);
	fTools[TOOL_LINE] = new ShapeTool(this, ShapeTool::SHAPE_LINE);
	fTools[TOOL_SPRAY] = new SprayTool(this);
	fTools[TOOL_FILL] = new FillTool(this);
	fTools[TOOL_RECTANGLE] = new ShapeTool(this, ShapeTool::SHAPE_RECTANGLE);
	fTools[TOOL_ELLIPSE] = new ShapeTool(this, ShapeTool::SHAPE_ELLIPSE);
	fTools[TOOL_CURVE] = new CurveTool(this);
	fTools[TOOL_TEXT] = fTextTool;
}


CanvasView::~CanvasView()
{
	// Whoever listened is going away with us.
	OnChanged = nullptr;
	OnPointer = nullptr;
	OnSelectionMenu = nullptr;
	OnOpenTextWindow = nullptr;
	OnCloseTextWindow = nullptr;

	if (fScrollSource != 0) {
		g_source_remove(fScrollSource);
		fScrollSource = 0;
	}
	if (fWidget != NULL) {
		g_signal_handlers_disconnect_by_data(fWidget, this);
		if (gtk_widget_get_parent(fWidget) != NULL)
			gtk_widget_unparent(fWidget);
		g_object_unref(fWidget);
		fWidget = NULL;
	}
	for (int32 i = 0; i < TOOL_COUNT; i++)
		delete fTools[i];
	_ClearHistory(fUndo);
	_ClearHistory(fRedo);
	delete fPainter;
	delete fPreviewBase;
	delete fResizeOriginal;
	_DropHalves();
	delete fImage;
}


// #pragma mark - The widget


// The buttons the tools know about; 0 for any other.
static uint32
ButtonFor(guint gdkButton)
{
	if (gdkButton == GDK_BUTTON_PRIMARY)
		return B_PRIMARY_MOUSE_BUTTON;
	if (gdkButton == GDK_BUTTON_SECONDARY)
		return B_SECONDARY_MOUSE_BUTTON;
	return 0;
}


GtkWidget*
CanvasView::Widget()
{
	if (fWidget != NULL)
		return fWidget;

	fWidget = gtk_drawing_area_new();
	// Ours until the destructor, whatever the containers do.
	g_object_ref_sink(fWidget);
	gtk_widget_set_focusable(fWidget, TRUE);
	gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(fWidget),
		+[](GtkDrawingArea*, cairo_t* context, int, int, gpointer self) {
			((CanvasView*)self)->Draw(context);
		}, this, NULL);

	// A press or release of any button. The tools get the primary and the
	// secondary one; the middle one (or Space and the left one) pans.
	GtkGesture* click = gtk_gesture_click_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(click), 0);
	g_signal_connect(click, "pressed", G_CALLBACK(
		+[](GtkGesture* gesture, int nPress, double x, double y,
			gpointer data) {
			CanvasView* self = (CanvasView*)data;
			if (nPress != 1)
				return;
			guint button = gtk_gesture_single_get_current_button(
				GTK_GESTURE_SINGLE(gesture));
			GdkModifierType state = (GdkModifierType)0;
			GdkEvent* event = gtk_event_controller_get_current_event(
				GTK_EVENT_CONTROLLER(gesture));
			if (event != NULL)
				state = gdk_event_get_modifier_state(event);
			gtk_widget_grab_focus(self->fWidget);
			if (self->fPressedButton == 0
				&& (button == GDK_BUTTON_MIDDLE
					|| (button == GDK_BUTTON_PRIMARY
						&& self->fSpaceDown))) {
				self->fPressedButton = button;
				double rootX = x;
				double rootY = y;
				if (event != NULL)
					gdk_event_get_position(event, &rootX, &rootY);
				self->BeginPan(Point(rootX, rootY));
				return;
			}
			uint32 buttons = ButtonFor(button);
			if (buttons == 0 || self->fPressedButton != 0)
				return;
			// Control-click is the secondary button for one-button mice.
			if (buttons == B_PRIMARY_MOUSE_BUTTON
				&& (state & GDK_CONTROL_MASK) != 0) {
				buttons = B_SECONDARY_MOUSE_BUTTON;
			}
			self->fPressedButton = button;
			self->MouseDown(Point(x, y), buttons);
		}), this);
	g_signal_connect(click, "released", G_CALLBACK(
		+[](GtkGesture* gesture, int, double x, double y, gpointer data) {
			CanvasView* self = (CanvasView*)data;
			guint button = gtk_gesture_single_get_current_button(
				GTK_GESTURE_SINGLE(gesture));
			if (button != self->fPressedButton)
				return;
			self->fPressedButton = 0;
			if (self->fPanning) {
				self->EndPan();
				return;
			}
			self->MouseUp(Point(x, y));
		}), this);
	gtk_widget_add_controller(fWidget, GTK_EVENT_CONTROLLER(click));

	GtkEventController* motion = gtk_event_controller_motion_new();
	g_signal_connect(motion, "motion", G_CALLBACK(
		+[](GtkEventController* controller, double x, double y, gpointer data) {
			CanvasView* self = (CanvasView*)data;
			if (self->fPanning) {
				GdkEvent* event = gtk_event_controller_get_current_event(
					controller);
				double rootX = x;
				double rootY = y;
				if (event != NULL)
					gdk_event_get_position(event, &rootX, &rootY);
				self->PanTo(Point(rootX, rootY));
				return;
			}
			self->MouseMoved(Point(x, y), self->fPressedButton != 0);
		}), this);
	g_signal_connect(motion, "leave", G_CALLBACK(
		+[](GtkEventController*, gpointer self) {
			((CanvasView*)self)->MouseExited();
		}), this);
	gtk_widget_add_controller(fWidget, motion);

	GtkEventController* scroll = gtk_event_controller_scroll_new(
		GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
	g_signal_connect(scroll, "scroll", G_CALLBACK(
		+[](GtkEventController* controller, double, double dy,
			gpointer data) -> gboolean {
			CanvasView* self = (CanvasView*)data;
			GdkEvent* event = gtk_event_controller_get_current_event(
				controller);
			bool control = event != NULL
				&& (gdk_event_get_modifier_state(event)
					& GDK_CONTROL_MASK) != 0;
			// Without Ctrl the scrolled window scrolls the picture.
			if (!control)
				return GDK_EVENT_PROPAGATE;
			Point where = self->fLastPointer;
			if (where.x < 0)
				where = Point(0, 0);
			self->ScrollWheel(dy, where, true);
			return GDK_EVENT_STOP;
		}), this);
	gtk_widget_add_controller(fWidget, scroll);

	GtkEventController* key = gtk_event_controller_key_new();
	g_signal_connect(key, "key-pressed", G_CALLBACK(
		+[](GtkEventController*, guint keyval, guint, GdkModifierType,
			gpointer self) -> gboolean {
			return ((CanvasView*)self)->KeyDown(keyval);
		}), this);
	g_signal_connect(key, "key-released", G_CALLBACK(
		+[](GtkEventController*, guint keyval, guint, GdkModifierType,
			gpointer self) {
			((CanvasView*)self)->KeyUp(keyval);
		}), this);
	gtk_widget_add_controller(fWidget, key);

	// Space let go in another window must not stay held here.
	GtkEventController* focus = gtk_event_controller_focus_new();
	g_signal_connect(focus, "leave", G_CALLBACK(
		+[](GtkEventController*, gpointer self) {
			((CanvasView*)self)->KeyUp(GDK_KEY_space);
		}), this);
	gtk_widget_add_controller(fWidget, focus);

	g_signal_connect(fWidget, "realize", G_CALLBACK(
		+[](GtkWidget*, gpointer self) {
			((CanvasView*)self)->UpdateCursor();
		}), this);
	// The scroll bars only know the new size once it is allocated, so a
	// zoom scrolls when the widget's size changes.
	g_signal_connect(fWidget, "notify::width", G_CALLBACK(
		+[](GObject*, GParamSpec*, gpointer self) {
			((CanvasView*)self)->_ApplyPendingScroll();
		}), this);
	g_signal_connect(fWidget, "notify::height", G_CALLBACK(
		+[](GObject*, GParamSpec*, gpointer self) {
			((CanvasView*)self)->_ApplyPendingScroll();
		}), this);

	_UpdateWidgetSize();
	return fWidget;
}


// #pragma mark - The image


int32
CanvasView::ImageWidth() const
{
	return fImage->Width();
}


int32
CanvasView::ImageHeight() const
{
	return fImage->Height();
}


Rect
CanvasView::ImageBounds() const
{
	return fImage->Bounds();
}


ImageOps::Pixels
CanvasView::Pixels() const
{
	return fImage->Pixels();
}


Bitmap*
CanvasView::CopyImage() const
{
	return ImageIO::Copy(fImage);
}


void
CanvasView::ReplaceImage(Bitmap* image, bool pushUndo)
{
	if (image == NULL)
		return;
	if (pushUndo)
		PushUndo();

	delete fImage;
	fImage = image;

	delete fPreviewBase;
	fPreviewBase = NULL;
	SetModified(true);
	_ImageSizeChanged();
}


bool
CanvasView::IsBusy() const
{
	return fActiveTool != NULL || fResizingCanvas || HasSelection()
		|| fTextTool->IsEditing();
}


void
CanvasView::SetModified(bool modified)
{
	fModified = modified;
	NotifyChanged();
}


// #pragma mark - Drawing for the tools


Painter*
CanvasView::BeginDrawing()
{
	delete fPainter;
	fPainter = new Painter(fImage);
	return fPainter;
}


void
CanvasView::EndDrawing()
{
	delete fPainter;
	fPainter = NULL;
	// Through SetModified() the first time, so the window title shows it.
	if (!fModified)
		SetModified(true);
}


void
CanvasView::SavePreviewBase()
{
	delete fPreviewBase;
	fPreviewBase = ImageIO::Copy(fImage);
}


void
CanvasView::RestorePreviewBase()
{
	if (fPreviewBase == NULL)
		return;
	ImageOps::Pixels from = fPreviewBase->Pixels();
	ImageOps::Blit(from, 0, 0, from.width, from.height, fImage->Pixels(),
		0, 0);
}


void
CanvasView::DropPreviewBase()
{
	delete fPreviewBase;
	fPreviewBase = NULL;
}


// #pragma mark - Undo


void
CanvasView::PushUndo()
{
	Bitmap* snapshot = ImageIO::Copy(fImage);
	if (snapshot == NULL)
		return;
	fUndo.push_back(snapshot);
	_TrimHistory(fUndo);
	_ClearHistory(fRedo);
	NotifyChanged();
}


void
CanvasView::DropLastUndo()
{
	if (fUndo.empty())
		return;
	delete fUndo.back();
	fUndo.pop_back();
	NotifyChanged();
}


void
CanvasView::Undo()
{
	FinishTools();
	if (fUndo.empty())
		return;
	Bitmap* previous = fUndo.back();
	fUndo.pop_back();
	fRedo.push_back(ImageIO::Copy(fImage));
	ReplaceImage(previous, false);
}


void
CanvasView::Redo()
{
	FinishTools();
	if (fRedo.empty())
		return;
	Bitmap* next = fRedo.back();
	fRedo.pop_back();
	fUndo.push_back(ImageIO::Copy(fImage));
	_TrimHistory(fUndo);
	ReplaceImage(next, false);
}


void
CanvasView::_TrimHistory(std::deque<Bitmap*>& history)
{
	size_t depth = std::max(gSettings->HistoryDepth(), (int32)1);
	size_t limit = (size_t)std::max(gSettings->HistoryMemory(), (int32)1)
		* 1024 * 1024;
	size_t bytes = 0;
	for (Bitmap* bitmap : history)
		bytes += (size_t)bitmap->Width() * bitmap->Height() * 4;
	// The oldest steps go first; the last one stays even if it alone is
	// over the limit, or there would be no undo at all.
	while (history.size() > depth
		|| (history.size() > 1 && bytes > limit)) {
		Bitmap* oldest = history.front();
		bytes -= (size_t)oldest->Width() * oldest->Height() * 4;
		delete oldest;
		history.pop_front();
	}
}


void
CanvasView::_ClearHistory(std::deque<Bitmap*>& history)
{
	for (Bitmap* bitmap : history)
		delete bitmap;
	history.clear();
}


// #pragma mark - Selection and clipboard


bool
CanvasView::HasSelection() const
{
	return fSelectionTool->HasSelection();
}


Rect
CanvasView::SelectionRect() const
{
	return HasSelection() ? fSelectionTool->Bounds() : Rect();
}


void
CanvasView::Cut()
{
	if (!HasSelection())
		return;
	fSelectionTool->Copy();
	fSelectionTool->Delete();
}


void
CanvasView::Copy()
{
	fSelectionTool->Copy();
}


void
CanvasView::Paste()
{
	Bitmap* bitmap = ImageIO::PasteFromClipboard();
	if (bitmap == NULL)
		return;

	// A picture bigger than the canvas grows it, as in the Qt 6 EasyPaint.
	int32 width = std::max(ImageWidth(), bitmap->Width());
	int32 height = std::max(ImageHeight(), bitmap->Height());
	bool grow = width != ImageWidth() || height != ImageHeight();
	if (grow) {
		ResizeCanvas(width, height);
		// It fails quietly when there's no memory for the bigger image.
		grow = ImageWidth() == width && ImageHeight() == height;
	}

	// Paste at the top left of what's visible, moved back so all of it is
	// on the canvas.
	Point where = ToImage(_VisibleRect().LeftTop());
	where.x = std::max(0.0f, std::min(where.x,
		(float)(ImageWidth() - bitmap->Width())));
	where.y = std::max(0.0f, std::min(where.y,
		(float)(ImageHeight() - bitmap->Height())));
	for (int32 i = 0; i < TOOL_COUNT; i++) {
		if (i != TOOL_SELECTION)
			fTools[i]->Finish();
	}
	fSelectionTool->Paste(bitmap, where);
	// One undo takes back both: the step of the paste only holds the
	// grown blank canvas.
	if (grow)
		DropLastUndo();
}


void
CanvasView::SelectAll()
{
	FinishTools();
	fSelectionTool->SelectAll();
}


void
CanvasView::DeleteSelection()
{
	fSelectionTool->Delete();
}


void
CanvasView::FinishTools()
{
	for (int32 i = 0; i < TOOL_COUNT; i++)
		fTools[i]->Finish();
}


void
CanvasView::ToolChanged()
{
	FinishTools();
	UpdateCursor();
	Invalidate();
}


void
CanvasView::SetText(const char* text)
{
	fTextTool->SetText(text);
}


void
CanvasView::TextDone(bool cancel)
{
	fTextTool->Done(cancel);
}


// #pragma mark - Image menu and effects


void
CanvasView::ApplySimpleEffect(effect_id effect)
{
	FinishTools();
	PushUndo();
	// These do arithmetic on the colours, which is wrong on
	// premultiplied pixels.
	ImageIO::Unpremultiply(fImage);
	ImageOps::Pixels pixels = Pixels();
	switch (effect) {
		case EFFECT_GRAY:
			ImageOps::Gray(pixels);
			break;
		case EFFECT_NEGATIVE:
			ImageOps::Negative(pixels);
			break;
		case EFFECT_BINARIZATION:
			ImageOps::Binarize(pixels, 128);
			break;
		case EFFECT_GAMMA:
			ImageOps::Gamma(pixels, 2.0);
			break;
		default:
			break;
	}
	ImageIO::Premultiply(fImage);
	SetModified(true);
	Invalidate();
}


void
CanvasView::ResizeImage(int32 width, int32 height)
{
	FinishTools();
	if (width < 1 || height < 1)
		return;
	Bitmap* scaled = ImageIO::NewImage(width, height);
	if (scaled == NULL)
		return;
	// Smoothed, unlike a dragged selection: since cairo 1.14 "good" also
	// averages the pixels when shrinking.
	cairo_t* context = cairo_create(scaled->Surface());
	cairo_scale(context, (double)width / ImageWidth(),
		(double)height / ImageHeight());
	cairo_set_source_surface(context, fImage->Surface(), 0, 0);
	cairo_pattern_set_filter(cairo_get_source(context), CAIRO_FILTER_GOOD);
	// Or the edges fade into the transparent outside.
	cairo_pattern_set_extend(cairo_get_source(context), CAIRO_EXTEND_PAD);
	cairo_set_operator(context, CAIRO_OPERATOR_SOURCE);
	cairo_paint(context);
	cairo_destroy(context);
	ReplaceImage(scaled, true);
}


void
CanvasView::ResizeCanvas(int32 width, int32 height)
{
	FinishTools();
	if (width < 1 || height < 1)
		return;
	Bitmap* canvas = ImageIO::NewImage(width, height);
	if (canvas == NULL)
		return;
	ImageOps::Pixels from = Pixels();
	ImageOps::Blit(from, 0, 0, from.width, from.height, canvas->Pixels(),
		0, 0);
	ReplaceImage(canvas, true);
}


void
CanvasView::Rotate(bool clockwise)
{
	FinishTools();
	Bitmap* rotated = ImageIO::NewImage(ImageHeight(), ImageWidth());
	if (rotated == NULL)
		return;
	ImageOps::Rotate90(Pixels(), rotated->Pixels(), clockwise);
	ReplaceImage(rotated, true);
}


// #pragma mark - Zoom


void
CanvasView::SetZoom(float zoom, Point keepAt)
{
	zoom = std::min(std::max(zoom, kMinZoom), kMaxZoom);
	if (zoom == fZoom)
		return;

	// Keep the image point under keepAt (a view point) where it is on
	// screen, or else the middle of the view.
	Rect bounds = _VisibleRect();
	if (bounds.IsValid()) {
		if (keepAt.x < 0) {
			keepAt = Point(bounds.left + bounds.Width() / 2,
				bounds.top + bounds.Height() / 2);
		}
		Point imagePoint(keepAt.x / fZoom, keepAt.y / fZoom);
		Point onScreen = keepAt - bounds.LeftTop();
		fPendingScroll.x = std::max(0.0f,
			floorf(imagePoint.x * zoom - onScreen.x));
		fPendingScroll.y = std::max(0.0f,
			floorf(imagePoint.y * zoom - onScreen.y));
		fHasPendingScroll = true;
	}

	fZoom = zoom;
	_UpdateWidgetSize();
	if (fHasPendingScroll && fScrollSource == 0) {
		fScrollSource = g_idle_add(+[](gpointer data) -> gboolean {
			CanvasView* self = (CanvasView*)data;
			self->fScrollSource = 0;
			self->_ApplyPendingScroll();
			return G_SOURCE_REMOVE;
		}, this);
	}
	Invalidate();
	UpdateCursor();
	NotifyChanged();
}


void
CanvasView::ZoomIn(Point keepAt)
{
	// To the next power of two, also from a fitted zoom such as 37 %.
	SetZoom(exp2f(floorf(log2f(fZoom) + 1e-4f) + 1), keepAt);
}


void
CanvasView::ZoomOut(Point keepAt)
{
	SetZoom(exp2f(ceilf(log2f(fZoom) - 1e-4f) - 1), keepAt);
}


float
CanvasView::FitZoom(int32 width, int32 height, float areaWidth,
	float areaHeight)
{
	if (width < 1 || height < 1)
		return 1;
	float zoom = std::min((areaWidth - kGripSize - 1) / width,
		(areaHeight - kGripSize - 1) / height);
	return std::min(std::max(zoom, kMinZoom), 1.0f);
}


// The scrolled window's adjustments have a page size only once it has been
// laid out. Until then their values are all zero; the widget's own size is
// the visible area in that case.
bool
CanvasView::_FitArea(float* width, float* height) const
{
	Rect visible = _VisibleRect();
	if (visible.IsValid() && visible.Width() > 0 && visible.Height() > 0) {
		*width = visible.Width() + 1;
		*height = visible.Height() + 1;
		return true;
	}
	GtkWidget* scroller = fWidget == NULL ? NULL
		: gtk_widget_get_ancestor(fWidget, GTK_TYPE_SCROLLED_WINDOW);
	if (scroller == NULL)
		return false;
	*width = gtk_widget_get_width(scroller);
	*height = gtk_widget_get_height(scroller);
	return *width > 0 && *height > 0;
}


bool
CanvasView::FitsAtFullSize() const
{
	float width, height;
	if (!_FitArea(&width, &height))
		return true;
	return FitZoom(ImageWidth(), ImageHeight(), width, height) >= 1;
}


void
CanvasView::ZoomToFit()
{
	float width, height;
	if (!_FitArea(&width, &height))
		return;
	SetZoom(FitZoom(ImageWidth(), ImageHeight(), width, height), Point(0, 0));
}


// #pragma mark - Coordinates


Point
CanvasView::ToImage(Point viewPoint) const
{
	return Point(floorf(viewPoint.x / fZoom), floorf(viewPoint.y / fZoom));
}


Rect
CanvasView::ToView(Rect imageRect) const
{
	return Rect(imageRect.left * fZoom, imageRect.top * fZoom,
		(imageRect.right + 1) * fZoom - 1, (imageRect.bottom + 1) * fZoom - 1);
}


Point
CanvasView::ToView(Point imagePoint) const
{
	return Point(imagePoint.x * fZoom, imagePoint.y * fZoom);
}


bool
CanvasView::PickColor(Point imagePoint, rgb_color& color) const
{
	ImageOps::Pixels pixels = Pixels();
	int32 x = (int32)imagePoint.x;
	int32 y = (int32)imagePoint.y;
	if (!pixels.Contains(x, y))
		return false;
	uint32 pixel = pixels.At(x, y);
	uint32 alpha = ImageOps::Alpha(pixel);
	// The pixels are premultiplied.
	uint32 divisor = alpha == 0 ? 255 : alpha;
	color = make_color(std::min(255u, ImageOps::Red(pixel) * 255 / divisor),
		std::min(255u, ImageOps::Green(pixel) * 255 / divisor),
		std::min(255u, ImageOps::Blue(pixel) * 255 / divisor), alpha);
	return true;
}


// #pragma mark - Called by the tools


void
CanvasView::Invalidate()
{
	// Whatever changed, the halved copies may show the old picture.
	_DropHalves();
	if (fWidget != NULL)
		gtk_widget_queue_draw(fWidget);
}


void
CanvasView::InvalidateImage(Rect imageRect)
{
	_DropHalves();
	if (fWidget == NULL)
		return;
	if (!imageRect.IsValid())
		imageRect = ImageBounds();
	gtk_widget_queue_draw(fWidget);
}


void
CanvasView::NotifyChanged()
{
	if (OnChanged)
		OnChanged();
}


void
CanvasView::UpdateCursor()
{
	_SetCursorFor(fLastPointer);
}


// #pragma mark - Events


void
CanvasView::MouseDown(Point where, uint32 buttons)
{
	if (fWidget != NULL)
		gtk_widget_grab_focus(fWidget);
	fLastPointer = where;
	fButtons = buttons;

	if ((buttons & B_PRIMARY_MOUSE_BUTTON) != 0 && _InCanvasGrip(where)) {
		FinishTools();
		PushUndo();
		fResizingCanvas = true;
		fResizeOriginal = ImageIO::Copy(fImage);
		return;
	}

	fActiveTool = _CurrentTool();
	fActiveTool->MouseDown(ToImage(where), buttons);
}


void
CanvasView::MouseMoved(Point where, bool buttonDown)
{
	fLastPointer = where;

	if (fResizingCanvas) {
		int32 width = std::max((int32)1, (int32)(where.x / fZoom));
		int32 height = std::max((int32)1, (int32)(where.y / fZoom));
		if (width != ImageWidth() || height != ImageHeight()) {
			Bitmap* canvas = ImageIO::NewImage(width, height);
			if (canvas != NULL) {
				ImageOps::Pixels from = fResizeOriginal->Pixels();
				ImageOps::Blit(from, 0, 0, from.width, from.height,
					canvas->Pixels(), 0, 0);
				ReplaceImage(canvas, false);
			}
		}
		return;
	}

	Point point = ToImage(where);
	if (fActiveTool != NULL) {
		if (buttonDown)
			fActiveTool->MouseMoved(point, fButtons);
	} else
		_CurrentTool()->MouseMoved(point, 0);

	_SetCursorFor(fLastPointer);

	if (!OnPointer)
		return;
	rgb_color color = make_color(0, 0, 0);
	bool inside = point.x >= 0 && point.y >= 0 && point.x < ImageWidth()
		&& point.y < ImageHeight();
	bool hasColor = inside && gSettings->Tool() == TOOL_COLOR_PICKER
		&& PickColor(point, color);
	OnPointer(inside, point, hasColor, color);
}


void
CanvasView::MouseExited()
{
	fLastPointer = Point(-1, -1);
	if (OnPointer)
		OnPointer(false, Point(), false, make_color(0, 0, 0));
}


void
CanvasView::MouseUp(Point where)
{
	if (fResizingCanvas) {
		fResizingCanvas = false;
		delete fResizeOriginal;
		fResizeOriginal = NULL;
		UpdateCursor();
		return;
	}
	if (fActiveTool != NULL) {
		Tool* tool = fActiveTool;
		fActiveTool = NULL;
		tool->MouseUp(ToImage(where), fButtons);
	}
	fButtons = 0;
}


bool
CanvasView::KeyDown(uint32 keyval)
{
	switch (keyval) {
		case GDK_KEY_Delete:
		case GDK_KEY_KP_Delete:
		case GDK_KEY_BackSpace:
			if (HasSelection()) {
				DeleteSelection();
				return true;
			}
			break;
		case GDK_KEY_Escape:
			FinishTools();
			return true;
		case GDK_KEY_space:
			// Held, it turns the left button into a hand.
			if (!fSpaceDown) {
				fSpaceDown = true;
				UpdateCursor();
			}
			return true;
	}
	return false;
}


bool
CanvasView::KeyUp(uint32 keyval)
{
	if (keyval != GDK_KEY_space || !fSpaceDown)
		return false;
	fSpaceDown = false;
	UpdateCursor();
	return true;
}


bool
CanvasView::ScrollWheel(double dy, Point where, bool control)
{
	if (!control)
		return false;
	// A touchpad sends fractions of a step; keep the rest for next time.
	fZoomScroll += dy;
	double steps = trunc(fZoomScroll);
	fZoomScroll -= steps;
	for (; steps < 0; steps++)
		ZoomIn(where);
	for (; steps > 0; steps--)
		ZoomOut(where);
	return true;
}


void
CanvasView::BeginPan(Point screen)
{
	GtkAdjustment* horizontal;
	GtkAdjustment* vertical;
	if (!_Adjustments(&horizontal, &vertical))
		return;
	fPanning = true;
	fPanOrigin = screen;
	fPanScroll = Point(gtk_adjustment_get_value(horizontal),
		gtk_adjustment_get_value(vertical));
	UpdateCursor();
}


void
CanvasView::PanTo(Point screen)
{
	GtkAdjustment* horizontal;
	GtkAdjustment* vertical;
	if (!fPanning || !_Adjustments(&horizontal, &vertical))
		return;
	// The adjustments keep the values within the picture.
	gtk_adjustment_set_value(horizontal,
		fPanScroll.x - (screen.x - fPanOrigin.x));
	gtk_adjustment_set_value(vertical,
		fPanScroll.y - (screen.y - fPanOrigin.y));
}


void
CanvasView::EndPan()
{
	fPanning = false;
	UpdateCursor();
}


cairo_surface_t*
CanvasView::_Halved(int level)
{
	while ((int)fHalves.size() < level) {
		cairo_surface_t* larger = fHalves.empty() ? fImage->Surface()
			: fHalves.back();
		int width = cairo_image_surface_get_width(larger);
		int height = cairo_image_surface_get_height(larger);
		cairo_surface_t* half = cairo_image_surface_create(
			CAIRO_FORMAT_ARGB32, std::max(1, (width + 1) / 2),
			std::max(1, (height + 1) / 2));
		cairo_t* context = cairo_create(half);
		cairo_scale(context, 0.5, 0.5);
		cairo_set_source_surface(context, larger, 0, 0);
		// At exactly half the size, bilinear filtering samples between
		// four pixels: their average.
		cairo_pattern_set_filter(cairo_get_source(context),
			CAIRO_FILTER_BILINEAR);
		cairo_set_operator(context, CAIRO_OPERATOR_SOURCE);
		cairo_paint(context);
		cairo_destroy(context);
		fHalves.push_back(half);
	}
	return fHalves[level - 1];
}


void
CanvasView::_DropHalves()
{
	for (cairo_surface_t* half : fHalves)
		cairo_surface_destroy(half);
	fHalves.clear();
}


void
CanvasView::_DrawCheckerboard(cairo_t* context, Rect rect)
{
	// Shows through where the image is transparent.
	static cairo_surface_t* sSquares = NULL;
	if (sSquares == NULL) {
		sSquares = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 16, 16);
		cairo_t* squares = cairo_create(sSquares);
		cairo_set_source_rgb(squares, 1, 1, 1);
		cairo_paint(squares);
		cairo_set_source_rgb(squares, 0.8, 0.8, 0.8);
		cairo_rectangle(squares, 8, 0, 8, 8);
		cairo_rectangle(squares, 0, 8, 8, 8);
		cairo_fill(squares);
		cairo_destroy(squares);
	}
	cairo_save(context);
	cairo_set_source_surface(context, sSquares, 0, 0);
	cairo_pattern_set_extend(cairo_get_source(context), CAIRO_EXTEND_REPEAT);
	cairo_rectangle(context, rect.left, rect.top, rect.Width() + 1,
		rect.Height() + 1);
	cairo_fill(context);
	cairo_restore(context);
}


void
CanvasView::Draw(cairo_t* context)
{
	Rect imageRect = ToView(ImageBounds());

	// The grey desk around the image.
	cairo_set_source_rgb(context, 0.5, 0.5, 0.5);
	cairo_paint(context);

	_DrawCheckerboard(context, imageRect);

	// cairo only draws what is inside the clip, so there is no need to
	// work out the visible part.
	cairo_save(context);
	cairo_rectangle(context, imageRect.left, imageRect.top,
		imageRect.Width() + 1, imageRect.Height() + 1);
	cairo_clip(context);
	cairo_surface_t* source = fImage->Surface();
	double scale = fZoom;
	cairo_filter_t filter = CAIRO_FILTER_NEAREST;
	if (fZoom < 1) {
		// Zoomed out, a photo shown with only some of its pixels ripples.
		// Bilinear filtering averages neighbours, which is enough down to
		// half the size; further down, start from a halved copy.
		filter = CAIRO_FILTER_BILINEAR;
		int level = 0;
		while (scale < 0.5) {
			scale *= 2;
			level++;
		}
		if (level > 0)
			source = _Halved(level);
	}
	cairo_scale(context, scale, scale);
	cairo_set_source_surface(context, source, 0, 0);
	// Zoomed in, whole square pixels.
	cairo_pattern_set_filter(cairo_get_source(context), filter);
	cairo_paint(context);
	cairo_restore(context);

	Painter painter(context);

	// The canvas grip.
	painter.SetHighColor(0, 0, 0);
	painter.FillRect(Rect(imageRect.right + 1, imageRect.bottom + 1,
		imageRect.right + kGripSize, imageRect.bottom + kGripSize));

	Tool* tool = _CurrentTool();
	tool->DrawOverlay(&painter);
	// The text tool's frame stays visible while its window is open.
	if (tool != fTextTool)
		fTextTool->DrawOverlay(&painter);
}


// #pragma mark - Private


Tool*
CanvasView::_CurrentTool() const
{
	tool_id tool = gSettings->Tool();
	if (tool < 0 || tool >= TOOL_COUNT)
		tool = TOOL_PEN;
	return fTools[tool];
}


bool
CanvasView::_InCanvasGrip(Point viewPoint) const
{
	Rect imageRect = ToView(ImageBounds());
	return viewPoint.x > imageRect.right && viewPoint.y > imageRect.bottom
		&& viewPoint.x <= imageRect.right + kGripSize + 1
		&& viewPoint.y <= imageRect.bottom + kGripSize + 1;
}


Rect
CanvasView::_VisibleRect() const
{
	GtkAdjustment* horizontal;
	GtkAdjustment* vertical;
	if (!_Adjustments(&horizontal, &vertical))
		return Rect();
	float left = gtk_adjustment_get_value(horizontal);
	float top = gtk_adjustment_get_value(vertical);
	return Rect(left, top,
		left + gtk_adjustment_get_page_size(horizontal) - 1,
		top + gtk_adjustment_get_page_size(vertical) - 1);
}


bool
CanvasView::_Adjustments(GtkAdjustment** horizontal,
	GtkAdjustment** vertical) const
{
	GtkWidget* scroller = fWidget == NULL ? NULL
		: gtk_widget_get_ancestor(fWidget, GTK_TYPE_SCROLLED_WINDOW);
	if (scroller == NULL)
		return false;
	*horizontal = gtk_scrolled_window_get_hadjustment(
		GTK_SCROLLED_WINDOW(scroller));
	*vertical = gtk_scrolled_window_get_vadjustment(
		GTK_SCROLLED_WINDOW(scroller));
	return true;
}


void
CanvasView::_UpdateWidgetSize()
{
	if (fWidget == NULL)
		return;
	gtk_widget_set_size_request(fWidget,
		(int)ceilf(ImageWidth() * fZoom + kGripSize + 1),
		(int)ceilf(ImageHeight() * fZoom + kGripSize + 1));
}


void
CanvasView::_ApplyPendingScroll()
{
	if (!fHasPendingScroll)
		return;
	GtkAdjustment* horizontal;
	GtkAdjustment* vertical;
	if (!_Adjustments(&horizontal, &vertical))
		return;
	fHasPendingScroll = false;
	gtk_adjustment_set_value(horizontal, fPendingScroll.x);
	gtk_adjustment_set_value(vertical, fPendingScroll.y);
}


void
CanvasView::_SetCursorFor(Point viewPoint)
{
	if (fWidget == NULL)
		return;
	if (fPanning || fSpaceDown) {
		gtk_widget_set_cursor(fWidget,
			Cursors::System(Cursors::CURSOR_MOVE));
		return;
	}
	if (fResizingCanvas || (viewPoint.x >= 0 && _InCanvasGrip(viewPoint))) {
		gtk_widget_set_cursor(fWidget,
			Cursors::System(Cursors::CURSOR_RESIZE));
		return;
	}
	gtk_widget_set_cursor(fWidget, _CurrentTool()->Cursor(viewPoint));
}


void
CanvasView::_ImageSizeChanged()
{
	_UpdateWidgetSize();
	Invalidate();
	NotifyChanged();
}
