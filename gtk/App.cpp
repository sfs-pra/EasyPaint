/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "App.h"

#include <gtk/gtk.h>
#include <glib/gi18n.h>

#include <locale.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "ImageIO.h"
#include "MainWindow.h"
#include "Settings.h"


static GtkApplication* sApplication = NULL;
static std::vector<MainWindow*> sWindows;
static void (*sSelfTest)() = NULL;


static void
UpdateWindows()
{
	for (MainWindow* window : sWindows)
		window->UpdateState();
}


namespace App {


void
SetTool(tool_id tool)
{
	if (tool < 0 || tool >= TOOL_COUNT)
		return;
	gSettings->SetTool(tool);
	UpdateWindows();
}


void
SetColor(int32 which, rgb_color color)
{
	gSettings->SetColor(which, color);
	UpdateWindows();
}


void
SetPenSize(int32 size)
{
	gSettings->SetPenSize(size);
	UpdateWindows();
}


void
SettingsChanged()
{
	for (MainWindow* window : sWindows)
		window->SettingsChanged();
}


void
NewImage(int32 width, int32 height)
{
	Bitmap* image = ImageIO::NewImage(width, height);
	if (image == NULL) {
		GtkWidget* alert = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL,
			GTK_MESSAGE_ERROR, GTK_BUTTONS_OK, "%s",
			_("There isn't enough memory for an image that size."));
		gtk_dialog_run(GTK_DIALOG(alert));
		gtk_widget_destroy(alert);
		return;
	}
	sWindows.push_back(new MainWindow(sApplication, image, NULL));
}


bool
OpenFile(const char* path)
{
	Bitmap* image = ImageIO::Load(path);
	if (image == NULL) {
		gchar* name = g_path_get_basename(path);
		GtkWidget* alert = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL,
			GTK_MESSAGE_WARNING, GTK_BUTTONS_OK,
			_("Can't open file \"%s\"."), name);
		g_free(name);
		gtk_dialog_run(GTK_DIALOG(alert));
		gtk_widget_destroy(alert);
		return false;
	}
	sWindows.push_back(new MainWindow(sApplication, image, path));
	AddRecent(path);
	return true;
}


void
AddRecent(const char* path)
{
	gchar* uri = g_filename_to_uri(path, NULL, NULL);
	if (uri == NULL) {
		// A relative path, from the command line.
		gchar* absolute = g_canonicalize_filename(path, NULL);
		uri = g_filename_to_uri(absolute, NULL, NULL);
		g_free(absolute);
	}
	if (uri != NULL)
		gtk_recent_manager_add_item(gtk_recent_manager_get_default(), uri);
	g_free(uri);
}


void
WindowClosed(MainWindow* window)
{
	sWindows.erase(std::remove(sWindows.begin(), sWindows.end(), window),
		sWindows.end());
}


const std::vector<MainWindow*>&
Windows()
{
	return sWindows;
}

}	// namespace App


static void
PrintUsage()
{
	printf("EasyPaint - simple graphics painting program\n"
		"Usage: easypaint-gtk [options] [filename ...]\n\n"
		"Options:\n"
		"\t-h, --help\t\tshow this help message and exit\n"
		"\t-v, --version\t\tshow program's version number and exit\n");
}


int
App::Run(int argc, char** argv, void (*selfTest)())
{
	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
			PrintUsage();
			return 0;
		}
		if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--version") == 0) {
			printf("%s\n", APP_VERSION);
			return 0;
		}
	}

	// The translations, if this language has one installed.
	setlocale(LC_ALL, "");
	bindtextdomain(GETTEXT_PACKAGE, LOCALEDIR);
	bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");
	textdomain(GETTEXT_PACKAGE);

	gSettings = new Settings();
	gSettings->Load();
	sSelfTest = selfTest;

	// Starting it again opens the files in windows of the running one.
	// The self test must not end up in somebody's running EasyPaint.
	sApplication = gtk_application_new(APP_ID, selfTest != NULL
		? G_APPLICATION_NON_UNIQUE : G_APPLICATION_HANDLES_OPEN);
	g_signal_connect(sApplication, "activate", G_CALLBACK(
		+[](GApplication* application, gpointer) {
			App::NewImage(gSettings->BaseWidth(), gSettings->BaseHeight());
			if (sSelfTest == NULL)
				return;
			g_idle_add(+[](gpointer application) -> gboolean {
				sSelfTest();
				g_application_quit(G_APPLICATION(application));
				return G_SOURCE_REMOVE;
			}, application);
		}), NULL);
	g_signal_connect(sApplication, "open", G_CALLBACK(
		+[](GApplication*, GFile** files, gint count, const gchar*,
			gpointer) {
			bool opened = false;
			for (gint i = 0; i < count; i++) {
				gchar* path = g_file_get_path(files[i]);
				if (path != NULL && App::OpenFile(path))
					opened = true;
				g_free(path);
			}
			// Don't leave the application running with no window.
			if (!opened && sWindows.empty()) {
				App::NewImage(gSettings->BaseWidth(),
					gSettings->BaseHeight());
			}
		}), NULL);
	g_signal_connect(sApplication, "shutdown", G_CALLBACK(
		+[](GApplication*, gpointer) {
			// The self test runs with settings of its own making.
			if (sSelfTest == NULL)
				gSettings->Save();
		}), NULL);

	int status = g_application_run(G_APPLICATION(sApplication), argc, argv);
	g_object_unref(sApplication);
	sApplication = NULL;
	delete gSettings;
	gSettings = NULL;
	return status;
}
