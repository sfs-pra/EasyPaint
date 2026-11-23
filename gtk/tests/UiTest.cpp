/*
 * EasyPaint for GTK - the interface test. It is the program itself with a
 * self test in place of the user: it opens the first window, drives the
 * windows and dialogs through their own methods, and quits. It needs a
 * display; tests/smoke.sh runs it under Xvfb or broadwayd and fails if GTK
 * printed a WARNING or a CRITICAL.
 *
 * Every window and dialog a stage adds gets a block here: construct it,
 * show it, call what its buttons would call, let GTK run, destroy it.
 */
#include <gtk/gtk.h>

#include <stdio.h>
#include <string.h>

#include "App.h"
#include "CanvasView.h"
#include "EffectDialog.h"
#include "MainWindow.h"
#include "Settings.h"
#include "SettingsDialog.h"
#include "SizeDialog.h"
#include "TextWindow.h"
#include "ToolBox.h"

static int sFailures = 0;

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, \
				#condition); \
			sFailures++; \
		} \
	} while (0)


// Lets GTK work for a while: sizes are allocated and windows drawn on its
// frame clock, not at once.
static void
Pump(int milliseconds = 150)
{
	GMainLoop* loop = g_main_loop_new(NULL, FALSE);
	g_timeout_add(milliseconds, +[](gpointer data) -> gboolean {
		g_main_loop_quit((GMainLoop*)data);
		return G_SOURCE_REMOVE;
	}, loop);
	g_main_loop_run(loop);
	g_main_loop_unref(loop);
}


static void
SelfTest()
{
	CHECK(App::Windows().size() == 1);
	if (App::Windows().empty())
		return;
	MainWindow* window = App::Windows()[0];
	CanvasView* canvas = window->Canvas();
	Pump();

	// The main window: a new image of the size in the settings.
	CHECK(canvas->ImageWidth() == gSettings->BaseWidth());
	CHECK(canvas->ImageHeight() == gSettings->BaseHeight());
	CHECK(gtk_widget_get_realized(canvas->Widget()));

	// Every tool can be chosen, and the canvas can be drawn on.
	for (int tool = 0; tool < TOOL_COUNT; tool++) {
		App::SetTool((tool_id)tool);
		CHECK(gSettings->Tool() == tool);
		Pump(20);
	}
	App::SetTool(TOOL_PEN);
	App::SetPenSize(5);
	App::SetColor(0, make_color(255, 0, 0));
	canvas->MouseDown(Point(10, 10), B_PRIMARY_MOUSE_BUTTON);
	canvas->MouseMoved(Point(100, 60), true);
	canvas->MouseUp(Point(100, 60));
	CHECK(canvas->IsModified());
	CHECK(canvas->CanUndo());
	Pump();

	// Menu: effects, undo, tools, zoom and items waiting for later stages.
	App::SetPenSize(1);
	App::SetColor(0, kBackgroundWhite);
	canvas->MouseDown(Point(0, 0), B_PRIMARY_MOUSE_BUTTON);
	canvas->MouseUp(Point(0, 0));
	CHECK(window->ActivateMenu("Negative"));
	Pump();
	CHECK(canvas->Pixels().At(0, 0) == 0xff000000);
	int width = canvas->ImageWidth();
	int height = canvas->ImageHeight();
	CHECK(window->ActivateMenu("Rotate clockwise"));
	Pump();
	CHECK(canvas->ImageWidth() == height);
	CHECK(canvas->ImageHeight() == width);
	CHECK(window->ActivateMenu("Undo"));
	CHECK(window->ActivateMenu("Undo"));
	Pump();
	CHECK(canvas->ImageWidth() == width);
	CHECK(canvas->ImageHeight() == height);
	CHECK(window->ActivateMenu("Line"));
	CHECK(gSettings->Tool() == TOOL_LINE);
	CHECK(window->ActivateMenu("400%"));
	CHECK(canvas->Zoom() == 4);
	CHECK(window->MenuItemSensitive("New…"));
	CHECK(window->MenuItemSensitive("Open…"));
	CHECK(window->MenuItemSensitive("Save"));
	CHECK(window->MenuItemSensitive("Save as…"));
	CHECK(window->MenuItemSensitive("Image size…"));
	CHECK(window->MenuItemSensitive("Canvas size…"));
	CHECK(window->MenuItemSensitive("Settings…"));
	CHECK(window->MenuItemSensitive("Page setup…"));
	CHECK(window->MenuItemSensitive("Print…"));
	CHECK(window->MenuItemSensitive("About EasyPaint…"));
	CHECK(window->MenuItemSensitive("Close"));
	CHECK(window->MenuItemSensitive("Quit"));
	CHECK(window->MenuItemSensitive("Gaussian blur…"));
	CHECK(window->MenuItemSensitive("Sharpen…"));
	CHECK(window->MenuItemSensitive("Custom…"));

	// Tool box: buttons, menu radio items and the pen-size field stay in
	// step with the shared drawing state.
	ToolBox* toolBox = window->ToolPanel();
	gtk_button_clicked(GTK_BUTTON(toolBox->Button(TOOL_LINE)));
	CHECK(gSettings->Tool() == TOOL_LINE);
	App::SetTool(TOOL_FILL);
	CHECK(gtk_toggle_button_get_active(
		GTK_TOGGLE_BUTTON(toolBox->Button(TOOL_FILL))));
	CHECK(window->MenuItemActive("Fill"));
	App::SetPenSize(7);
	CHECK(toolBox->PenSize() == 7);

	// Palette samples set the primary and secondary colours.
	PaletteBar* palette = window->Palette();
	palette->Choose(2, false);
	CHECK(gSettings->PrimaryColor() == make_color(255, 0, 0));
	palette->Choose(4, true);
	CHECK(gSettings->SecondaryColor() == make_color(0, 255, 0));

	// Zooming scrolls so that the point under the pointer stays put.
	canvas->SetZoom(4, Point(100, 60));
	Pump();
	CHECK(canvas->Zoom() == 4);
	canvas->SetZoom(1);
	Pump();

	// File saving and reopening, including a quiet failure.
	CHECK(window->SaveTo("obj/ui-test.png"));
	CHECK(!canvas->IsModified());
	CHECK(strcmp(gtk_window_get_title(GTK_WINDOW(window->Window())),
		"ui-test.png") == 0);
	int savedWidth = canvas->ImageWidth();
	int savedHeight = canvas->ImageHeight();
	CHECK(!window->SaveTo("obj/нет-такого/x.png", true));
	CHECK(App::OpenFile("obj/ui-test.png"));
	Pump();
	CHECK(App::Windows().size() == 2);
	if (App::Windows().size() == 2) {
		CanvasView* reopened = App::Windows()[1]->Canvas();
		CHECK(reopened->ImageWidth() == savedWidth);
		CHECK(reopened->ImageHeight() == savedHeight);
		gtk_widget_destroy(App::Windows()[1]->Window());
		Pump();
		CHECK(App::Windows().size() == 1);
	}

	// The size dialog, without Run(): the test drives its controls.
	SizeDialog dialog(SIZE_CANVAS, 400, 300, GTK_WINDOW(window->Window()));
	gtk_widget_show_all(dialog.Widget());
	Pump();
	dialog.SetKeepAspect(true);
	dialog.SetWidth(200);
	CHECK(dialog.Height() == 150);
	gtk_widget_destroy(dialog.Widget());
	Pump();

	// The effect dialog is modeless to the test: Apply updates its own
	// working copy, and TakeResult hands it to the caller.
	EffectDialog effects(EFFECT_GAUSSIAN_BLUR, canvas->Image(),
		GTK_WINDOW(window->Window()));
	gtk_widget_show_all(effects.Widget());
	Pump();
	effects.Apply();
	Pump();
	Bitmap* result = effects.TakeResult();
	CHECK(result != NULL);
	if (result != NULL) {
		CHECK(result->Width() == canvas->ImageWidth());
		CHECK(result->Height() == canvas->ImageHeight());
		delete result;
	}
	gtk_widget_destroy(effects.Widget());
	Pump();

	// Text is edited in its own window while the canvas holds the frame.
	App::NewImage(120, 60);
	Pump();
	CHECK(App::Windows().size() == 2);
	if (App::Windows().size() == 2) {
		MainWindow* textWindow = App::Windows()[1];
		CanvasView* textCanvas = textWindow->Canvas();
		App::SetTool(TOOL_TEXT);
		textCanvas->MouseDown(Point(10, 10), B_PRIMARY_MOUSE_BUTTON);
		textCanvas->MouseMoved(Point(100, 50), true);
		textCanvas->MouseUp(Point(100, 50));
		Pump();
		CHECK(textWindow->HasTextWindow());
		if (textWindow->Text() != NULL)
			textWindow->Text()->SetText("hello");
		Pump();
		ImageOps::Pixels pixels = textCanvas->Pixels();
		int nonWhite = 0;
		for (int32 y = 0; y < pixels.height; y++) {
			for (int32 x = 0; x < pixels.width; x++) {
				if (pixels.At(x, y) != 0xffffffff)
					nonWhite++;
			}
		}
		CHECK(nonWhite > 0);
		if (textWindow->Text() != NULL)
			textWindow->Text()->Finish(true);
		Pump();
		CHECK(!textWindow->HasTextWindow());
		nonWhite = 0;
		pixels = textCanvas->Pixels();
		for (int32 y = 0; y < pixels.height; y++) {
			for (int32 x = 0; x < pixels.width; x++) {
				if (pixels.At(x, y) != 0xffffffff)
					nonWhite++;
			}
		}
		CHECK(nonWhite == 0);
		gtk_widget_destroy(textWindow->Window());
		Pump();
		CHECK(App::Windows().size() == 1);
	}
	App::SetTool(TOOL_PEN);

	// Settings are accepted by the dialog itself; the smoke script has
	// given the test a private configuration directory.
	SettingsDialog settings(GTK_WINDOW(window->Window()));
	gtk_widget_show_all(settings.Widget());
	Pump();
	settings.SetHistoryDepth(12);
	settings.Accept();
	CHECK(gSettings->HistoryDepth() == 12);
	gtk_widget_destroy(settings.Widget());
	Pump();

	// A second window, as File > New would open, and its end.
	App::NewImage(64, 48);
	Pump();
	CHECK(App::Windows().size() == 2);
	if (App::Windows().size() == 2) {
		gtk_widget_destroy(App::Windows()[1]->Window());
		Pump();
		CHECK(App::Windows().size() == 1);
	}

	while (canvas->CanUndo())
		canvas->Undo();
	CHECK(!canvas->CanUndo());
}


int
main(int argc, char** argv)
{
	int status = App::Run(argc, argv, SelfTest);
	if (status == 0 && sFailures == 0)
		printf("all interface tests passed\n");
	return status != 0 || sFailures != 0 ? 1 : 0;
}
