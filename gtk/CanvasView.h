/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * The image and everything done to it: zoom, undo history, tool dispatch,
 * the canvas grip. It works without a widget (the tests use it that way);
 * Widget() makes the GtkDrawingArea that shows it.
 */
#ifndef CANVAS_VIEW_H
#define CANVAS_VIEW_H

#include <cairo.h>
#include <glib.h>

#include <deque>
#include <vector>
#include <functional>

#include "Bitmap.h"
#include "Constants.h"
#include "ImageOps.h"

typedef struct _GtkWidget GtkWidget;
typedef struct _GtkAdjustment GtkAdjustment;
class Painter;
class Tool;
class SelectionTool;
class TextTool;


class CanvasView {
public:
								// Takes ownership of image.
	explicit					CanvasView(Bitmap* image);
								~CanvasView();

	// The drawing area, made on the first call. Put it in a
	// GtkScrolledWindow.
			GtkWidget*			Widget();

	// What the Haiku version posted to its window. Any may be empty.
			std::function<void()>	OnChanged;
			// inside: the pointer is over the image, at the image point
			// where. hasColor: the colour picker is showing color.
			std::function<void(bool inside, Point where, bool hasColor,
				rgb_color color)>	OnPointer;
			std::function<void()>	OnSelectionMenu;
			std::function<void(const char* text)>	OnOpenTextWindow;
			std::function<void()>	OnCloseTextWindow;

	// The image
			Bitmap*				Image() const { return fImage; }
			int32				ImageWidth() const;
			int32				ImageHeight() const;
			Rect				ImageBounds() const;
			ImageOps::Pixels	Pixels() const;
			Bitmap*				CopyImage() const;
			// Takes ownership. The old image goes on the undo history if
			// pushUndo is set.
			void				ReplaceImage(Bitmap* image, bool pushUndo);

			bool				IsModified() const { return fModified; }
			bool				IsBusy() const;
			void				SetModified(bool modified);

	// Drawing into the image, for the tools. The painter is valid until
	// EndDrawing().
			Painter*			BeginDrawing();
			void				EndDrawing();
			void				SavePreviewBase();
			void				RestorePreviewBase();
			void				DropPreviewBase();

	// Undo history
			void				PushUndo();
			void				DropLastUndo();
			void				Undo();
			void				Redo();
			bool				CanUndo() const { return !fUndo.empty(); }
			bool				CanRedo() const { return !fRedo.empty(); }

	// Selection and clipboard
			bool				HasSelection() const;
			// The selection in image pixels, also while it is dragged
			// out; invalid if there is none.
			Rect				SelectionRect() const;
			void				Cut();
			void				Copy();
			void				Paste();
			void				SelectAll();
			void				DeleteSelection();
			void				FinishTools();
			void				ToolChanged();
			void				SetText(const char* text);
			void				TextDone(bool cancel);

	// Image menu and effects
			void				ApplySimpleEffect(effect_id effect);
			void				ResizeImage(int32 width, int32 height);
			void				ResizeCanvas(int32 width, int32 height);
			void				Rotate(bool clockwise);

	// Zoom. keepAt is a point of the widget; (-1, -1) means the middle of
	// what is visible.
			float				Zoom() const { return fZoom; }
			void				SetZoom(float zoom, Point keepAt
									= Point(-1, -1));
			void				ZoomIn(Point keepAt = Point(-1, -1));
			void				ZoomOut(Point keepAt = Point(-1, -1));
			// The whole image in what the scrolled window shows, at most
			// at 100 %.
			void				ZoomToFit();
			// The zoom that fits a width x height image into an area of
			// the scrolled window, the canvas grip included.
	static	float				FitZoom(int32 width, int32 height,
									float areaWidth, float areaHeight);
			// True if the whole image fits at 100 %.
			bool				FitsAtFullSize() const;

private:
			bool				_FitArea(float* width, float* height) const;

public:

	// Coordinates: "view" is the widget, in pixels from its top left.
			Point				ToImage(Point viewPoint) const;
			Rect				ToView(Rect imageRect) const;
			Point				ToView(Point imagePoint) const;
			bool				PickColor(Point imagePoint,
									rgb_color& color) const;

	// Called by the tools
			void				Invalidate();
			void				InvalidateImage(Rect imageRect);
			void				NotifyChanged();
			void				UpdateCursor();
			Point				LastPointer() const { return fLastPointer; }

	// Events, in widget coordinates. buttons: B_PRIMARY_MOUSE_BUTTON or
	// B_SECONDARY_MOUSE_BUTTON. The widget's signal handlers call these;
	// so do the tests.
			void				MouseDown(Point where, uint32 buttons);
			void				MouseMoved(Point where, bool buttonDown);
			void				MouseExited();
			void				MouseUp(Point where);
			// keyval: a GDK_KEY_ value. True if the key was used.
			bool				KeyDown(uint32 keyval);
			bool				KeyUp(uint32 keyval);
			// A wheel step: dy is the scroll delta, positive down. With
			// control held it zooms around where. Returns true if used.
			bool				ScrollWheel(double dy, Point where,
									bool control);
			// Moving the picture with the middle button or Space and the
			// left one. Points are on the screen: the widget moves under
			// the pointer as the picture scrolls.
			void				BeginPan(Point screen);
			void				PanTo(Point screen);
			void				EndPan();
			void				Draw(cairo_t* context);

private:
								CanvasView(const CanvasView&);
			CanvasView&			operator=(const CanvasView&);

			Tool*				_CurrentTool() const;
			bool				_InCanvasGrip(Point viewPoint) const;
			// The part of the widget the scrolled window shows.
			Rect				_VisibleRect() const;
			// The scroll bars' adjustments; false if not in a scrolled
			// window.
			bool				_Adjustments(GtkAdjustment** horizontal,
									GtkAdjustment** vertical) const;
			void				_UpdateWidgetSize();
			void				_ApplyPendingScroll();
			void				_SetCursorFor(Point viewPoint);
			void				_TrimHistory(std::deque<Bitmap*>& history);
			void				_ClearHistory(std::deque<Bitmap*>& history);
			void				_ImageSizeChanged();
			void				_DrawCheckerboard(cairo_t* context, Rect rect);
			// The image halved level times, each pixel the average of
			// 2 x 2 below it; made when first needed after a change.
			cairo_surface_t*	_Halved(int level);
			void				_DropHalves();

			GtkWidget*			fWidget;
			Bitmap*				fImage;
			Painter*			fPainter;
			Bitmap*				fPreviewBase;
			std::deque<Bitmap*>	fUndo;
			std::deque<Bitmap*>	fRedo;

			Tool*				fTools[TOOL_COUNT];
			SelectionTool*		fSelectionTool;
			TextTool*			fTextTool;
			Tool*				fActiveTool;	// the tool that got MouseDown

			float				fZoom;
			bool				fModified;
			uint32				fButtons;
			// The GDK button that started the drag, 0 if none.
			uint32				fPressedButton;

			bool				fResizingCanvas;
			Bitmap*				fResizeOriginal;

			Point				fLastPointer;
			// Where to scroll once the widget has its new size.
			bool				fHasPendingScroll;
			Point				fPendingScroll;
			guint				fScrollSource;

			bool				fSpaceDown;
			bool				fPanning;
			Point				fPanOrigin;		// on the screen
			Point				fPanScroll;		// the scroll bars then
			// Ctrl and a touchpad: the part of a zoom step not made yet.
			double				fZoomScroll;

			// For drawing zoomed out: fHalves[0] is half the size, [1] a
			// quarter, ...
			std::vector<cairo_surface_t*>	fHalves;
};

#endif	// CANVAS_VIEW_H
