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
#include "ImageIO.h"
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


// Shows a dialog the way gtk_dialog_run() does, which is only
// gtk_widget_show() on the dialog, and checks that what it contains is
// visible too: a dialog that forgets gtk_widget_show_all() on its content
// comes up as an empty box with the buttons.
static bool
ShowLikeRun(GtkWidget* dialog)
{
	gtk_widget_show(dialog);
	Pump();
	GtkWidget* area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
	bool visible = true;
	GList* children = gtk_container_get_children(GTK_CONTAINER(area));
	if (children == NULL)
		visible = false;
	for (GList* child = children; child != NULL; child = child->next) {
		if (!gtk_widget_get_visible(GTK_WIDGET(child->data)))
			visible = false;
	}
	g_list_free(children);
	return visible;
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
	// The tool buttons keep their own size: a wide widget below them in
	// the grid (the pen size field once) stretches both columns.
	GtkAllocation button;
	gtk_widget_get_allocation(toolBox->Button(TOOL_PEN), &button);
	fprintf(stderr, "tool button: %d x %d\n", button.width, button.height);
	CHECK(button.width <= 40);

	// Palette samples set the primary and secondary colours. A drawing
	// area only gets clicks if it asked for them, which Choose() can't
	// show, so check that too.
	PaletteBar* palette = window->Palette();
	palette->Choose(2, false);
	CHECK(gSettings->PrimaryColor() == make_color(255, 0, 0));
	palette->Choose(4, true);
	CHECK(gSettings->SecondaryColor() == make_color(0, 255, 0));
	GList* samples = gtk_container_get_children(
		GTK_CONTAINER(palette->Widget()));
	for (GList* sample = samples; sample != NULL; sample = sample->next) {
		GtkWidget* widget = GTK_WIDGET(sample->data);
		if (GTK_IS_DRAWING_AREA(widget))
			CHECK((gtk_widget_get_events(widget) & GDK_BUTTON_PRESS_MASK) != 0);
	}
	g_list_free(samples);
	for (int which = 0; which < 2; which++) {
		CHECK((gtk_widget_get_events(toolBox->Swatch(which))
			& GDK_BUTTON_PRESS_MASK) != 0);
	}

	// Zooming scrolls so that the point under the pointer stays put.
	canvas->SetZoom(4, Point(100, 60));
	Pump();
	CHECK(canvas->Zoom() == 4);
	{
		// The middle button (or Space and the left one) moves the
		// picture with the pointer.
		GtkScrolledWindow* scroller = GTK_SCROLLED_WINDOW(
			gtk_widget_get_ancestor(canvas->Widget(),
				GTK_TYPE_SCROLLED_WINDOW));
		GtkAdjustment* horizontal = gtk_scrolled_window_get_hadjustment(
			scroller);
		GtkAdjustment* vertical = gtk_scrolled_window_get_vadjustment(
			scroller);
		gtk_adjustment_set_value(horizontal, 100);
		gtk_adjustment_set_value(vertical, 100);
		canvas->BeginPan(Point(500, 400));
		canvas->PanTo(Point(450, 370));
		canvas->EndPan();
		CHECK(gtk_adjustment_get_value(horizontal) == 150);
		CHECK(gtk_adjustment_get_value(vertical) == 130);
		CHECK(canvas->KeyDown(GDK_KEY_space));
		CHECK(canvas->KeyUp(GDK_KEY_space));
		CHECK(!canvas->KeyUp(GDK_KEY_space));

		// Ctrl and the mouse wheel zoom; the wheel alone scrolls.
		GdkSeat* seat = gdk_display_get_default_seat(
			gtk_widget_get_display(canvas->Widget()));
		auto wheel = [&](GdkScrollDirection direction, guint state) {
			GdkEvent* event = gdk_event_new(GDK_SCROLL);
			event->scroll.window = GDK_WINDOW(g_object_ref(
				gtk_widget_get_window(canvas->Widget())));
			event->scroll.direction = direction;
			event->scroll.state = state;
			event->scroll.x = 200;
			event->scroll.y = 150;
			gdk_event_set_device(event, gdk_seat_get_pointer(seat));
			gtk_widget_event(canvas->Widget(), event);
			gdk_event_free(event);
			Pump(50);
		};
		wheel(GDK_SCROLL_UP, GDK_CONTROL_MASK);
		CHECK(canvas->Zoom() == 8);
		wheel(GDK_SCROLL_DOWN, GDK_CONTROL_MASK);
		CHECK(canvas->Zoom() == 4);
		wheel(GDK_SCROLL_UP, 0);
		CHECK(canvas->Zoom() == 4);
	}
	canvas->SetZoom(1);
	Pump();

	// The status bar shows the selection's size while it is dragged out
	// and as long as it is there.
	App::SetTool(TOOL_SELECTION);
	canvas->MouseDown(Point(10, 10), B_PRIMARY_MOUSE_BUTTON);
	canvas->MouseMoved(Point(59, 29), true);
	CHECK(strcmp(window->SelectionStatus(), "Selection: 50 x 20") == 0);
	canvas->MouseUp(Point(59, 29));
	CHECK(strcmp(window->SelectionStatus(), "Selection: 50 x 20") == 0);
	App::SetTool(TOOL_PEN);
	CHECK(window->SelectionStatus()[0] == '\0');

	// File saving and reopening, including a quiet failure.
	// Changes not yet saved show as "*" before the name.
	CHECK(canvas->IsModified());
	CHECK(gtk_window_get_title(GTK_WINDOW(window->Window()))[0] == '*');
	CHECK(window->SaveTo("obj/ui-test.png"));
	{
		// A saved file goes on the list of recent files (the smoke script
		// gave the test its own), which File > Recent files shows.
		gchar* current_dir = g_get_current_dir();
		gchar* saved = g_build_filename(current_dir, "obj", "ui-test.png",
			NULL);
		gchar* uri = g_filename_to_uri(saved, NULL, NULL);
		// GTK looks up the file's type before it adds it.
		Pump(500);
		CHECK(gtk_recent_manager_has_item(gtk_recent_manager_get_default(),
			uri));
		g_free(uri);
		g_free(saved);
		g_free(current_dir);
		CHECK(window->MenuItemSensitive("Recent files"));
	}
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
	CHECK(ShowLikeRun(dialog.Widget()));
	dialog.SetKeepAspect(true);
	dialog.SetWidth(200);
	CHECK(dialog.Height() == 150);
	gtk_widget_destroy(dialog.Widget());
	Pump();

	// The effect dialog is modeless to the test: Apply updates its own
	// working copy, and TakeResult hands it to the caller.
	EffectDialog effects(EFFECT_GAUSSIAN_BLUR, canvas->Image(),
		GTK_WINDOW(window->Window()));
	CHECK(ShowLikeRun(effects.Widget()));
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

	// Save as: the type list sets the format. It starts at the type of the
	// file's extension, choosing a type changes the extension in the name,
	// and the path saved to gets the chosen type's extension.
	{
		GtkWidget* save = MainWindow::NewSaveDialog(
			GTK_WINDOW(window->Window()), "/tmp/picture.jpg");
		GtkFileChooser* chooser = GTK_FILE_CHOOSER(save);
		gtk_widget_show(save);
		Pump();
		GSList* filters = gtk_file_chooser_list_filters(chooser);
		CHECK(g_slist_length(filters) == (guint)ImageIO::kFileTypeCount);
		GtkFileFilter* current = gtk_file_chooser_get_filter(chooser);
		CHECK(current != NULL && strncmp(gtk_file_filter_get_name(current),
			"JPEG", 4) == 0);
		GtkFileFilter* gif = (GtkFileFilter*)g_slist_nth_data(filters, 5);
		CHECK(strncmp(gtk_file_filter_get_name(gif), "GIF", 3) == 0);
		gtk_file_chooser_set_filter(chooser, gif);
		Pump();
		gchar* name = gtk_file_chooser_get_current_name(chooser);
		CHECK(name != NULL && strcmp(name, "picture.gif") == 0);
		g_free(name);
		// Typed without an extension, or with another one: the list wins.
		gtk_file_chooser_set_current_name(chooser, "drawing.png");
		Pump();
		std::string path = MainWindow::SaveDialogPath(save);
		CHECK(g_str_has_suffix(path.c_str(), "/drawing.gif"));
		g_slist_free(filters);
		gtk_widget_destroy(save);

		// A new image starts as PNG, in the folder used last.
		// Not the current folder, where the dialog would start anyway.
		gchar* current_dir = g_get_current_dir();
		gchar* here = g_build_filename(current_dir, "obj", NULL);
		g_free(current_dir);
		gSettings->SetLastFolder(here);
		save = MainWindow::NewSaveDialog(GTK_WINDOW(window->Window()), "");
		current = gtk_file_chooser_get_filter(GTK_FILE_CHOOSER(save));
		CHECK(current != NULL && strncmp(gtk_file_filter_get_name(current),
			"PNG", 3) == 0);
		// The dialog takes the folder once it is shown.
		gtk_widget_show(save);
		Pump();
		gchar* folder = gtk_file_chooser_get_current_folder(
			GTK_FILE_CHOOSER(save));
		fprintf(stderr, "save folder: %s (want %s)\n", folder, here);
		CHECK(folder != NULL && strcmp(folder, here) == 0);
		g_free(folder);
		g_free(here);
		gtk_widget_destroy(save);
	}

	// Settings are accepted by the dialog itself; the smoke script has
	// given the test a private configuration directory.
	SettingsDialog settings(GTK_WINDOW(window->Window()));
	CHECK(ShowLikeRun(settings.Widget()));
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

	// A picture bigger than the window opens fitted into it.
	App::NewImage(3000, 2000);
	Pump(300);
	CHECK(App::Windows().size() == 2);
	if (App::Windows().size() == 2) {
		MainWindow* big = App::Windows()[1];
		fprintf(stderr, "fitted zoom: %g\n", big->Canvas()->Zoom());
		CHECK(big->Canvas()->Zoom() < 1);
		big->Canvas()->SetZoom(1);
		CHECK(big->ActivateMenu("Fit to window"));
		CHECK(big->Canvas()->Zoom() < 1);
		gtk_widget_destroy(big->Window());
		Pump();
	}

	{
		// A picture bigger than the canvas grows it, and comes in whole;
		// one undo takes the paste and the growth back.
		int32 width = canvas->ImageWidth();
		int32 height = canvas->ImageHeight();
		Bitmap* bigger = ImageIO::NewImage(width + 50, height + 20);
		ImageIO::CopyToClipboard(bigger);
		delete bigger;
		Pump();
		CHECK(window->ActivateMenu("Paste"));
		Pump();
		CHECK(canvas->ImageWidth() == width + 50);
		CHECK(canvas->ImageHeight() == height + 20);
		Rect pasted = canvas->SelectionRect();
		CHECK(pasted.left == 0 && pasted.top == 0);
		CHECK(pasted.IntegerWidth() + 1 == width + 50);
		CHECK(window->ActivateMenu("Undo"));
		Pump();
		CHECK(canvas->ImageWidth() == width);
		CHECK(canvas->ImageHeight() == height);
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
