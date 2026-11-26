/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 */
#include "Settings.h"

#include <glib.h>


Settings* gSettings = NULL;

static const char* kGroup = "EasyPaint";


// The caller frees it.
static gchar*
SettingsPath()
{
	return g_build_filename(g_get_user_config_dir(), "easypaint",
		"settings.ini", NULL);
}


Settings::Settings()
	:
	fPenSize(1),
	fTool(TOOL_PEN),
	fPreviousTool(TOOL_PEN),
	fTextFont("Sans 12"),
	fBaseWidth(400),
	fBaseHeight(300),
	fHistoryDepth(40),
	fHistoryMemory(512),
	fAutoSave(false),
	fAutoSaveInterval(300),
	fAskCanvasSize(true),
	fRestoreWindowSize(true),
	fWindowWidth(800),
	fWindowHeight(600)
{
	fPrimary = make_color(0, 0, 0);
	fSecondary = make_color(255, 255, 255);
}


// A missing key leaves the default in place.
static void
ReadInt(GKeyFile* file, const char* key, int32& value, int32 minimum)
{
	GError* error = NULL;
	int32 read = g_key_file_get_integer(file, kGroup, key, &error);
	if (error != NULL) {
		g_error_free(error);
		return;
	}
	if (read >= minimum)
		value = read;
}


static void
ReadBool(GKeyFile* file, const char* key, bool& value)
{
	GError* error = NULL;
	gboolean read = g_key_file_get_boolean(file, kGroup, key, &error);
	if (error != NULL) {
		g_error_free(error);
		return;
	}
	value = read;
}


bool
Settings::Load()
{
	gchar* path = SettingsPath();
	GKeyFile* file = g_key_file_new();
	bool loaded = g_key_file_load_from_file(file, path, G_KEY_FILE_NONE, NULL);
	g_free(path);
	if (loaded) {
		ReadInt(file, "base_width", fBaseWidth, 1);
		ReadInt(file, "base_height", fBaseHeight, 1);
		ReadInt(file, "history_depth", fHistoryDepth, 1);
		ReadInt(file, "history_memory_mb", fHistoryMemory, 16);
		ReadBool(file, "autosave", fAutoSave);
		ReadInt(file, "autosave_interval", fAutoSaveInterval, 1);
		ReadBool(file, "ask_canvas_size", fAskCanvasSize);
		ReadBool(file, "restore_window_size", fRestoreWindowSize);
		ReadInt(file, "window_width", fWindowWidth, 200);
		ReadInt(file, "window_height", fWindowHeight, 150);
		gchar* font = g_key_file_get_string(file, kGroup, "text_font", NULL);
		if (font != NULL && font[0] != '\0')
			fTextFont = font;
		g_free(font);
		gchar* folder = g_key_file_get_string(file, kGroup, "last_folder",
			NULL);
		if (folder != NULL)
			fLastFolder = folder;
		g_free(folder);
	}
	g_key_file_free(file);
	return loaded;
}


bool
Settings::Save()
{
	GKeyFile* file = g_key_file_new();
	g_key_file_set_integer(file, kGroup, "base_width", fBaseWidth);
	g_key_file_set_integer(file, kGroup, "base_height", fBaseHeight);
	g_key_file_set_integer(file, kGroup, "history_depth", fHistoryDepth);
	g_key_file_set_integer(file, kGroup, "history_memory_mb", fHistoryMemory);
	g_key_file_set_boolean(file, kGroup, "autosave", fAutoSave);
	g_key_file_set_integer(file, kGroup, "autosave_interval",
		fAutoSaveInterval);
	g_key_file_set_boolean(file, kGroup, "ask_canvas_size", fAskCanvasSize);
	g_key_file_set_boolean(file, kGroup, "restore_window_size",
		fRestoreWindowSize);
	g_key_file_set_integer(file, kGroup, "window_width", fWindowWidth);
	g_key_file_set_integer(file, kGroup, "window_height", fWindowHeight);
	g_key_file_set_string(file, kGroup, "text_font", fTextFont.c_str());
	g_key_file_set_string(file, kGroup, "last_folder", fLastFolder.c_str());

	gchar* path = SettingsPath();
	gchar* directory = g_path_get_dirname(path);
	g_mkdir_with_parents(directory, 0700);
	g_free(directory);
	bool saved = g_key_file_save_to_file(file, path, NULL);
	g_free(path);
	g_key_file_free(file);
	return saved;
}


void
Settings::SetColor(int32 which, rgb_color color)
{
	color.alpha = 255;
	if (which == 0)
		fPrimary = color;
	else
		fSecondary = color;
}


void
Settings::SetPenSize(int32 size)
{
	fPenSize = size;
}


void
Settings::SetTool(tool_id tool)
{
	// The colour picker hands back to the tool that was in use before it.
	if (tool != fTool && fTool != TOOL_COLOR_PICKER)
		fPreviousTool = fTool;
	fTool = tool;
}


void
Settings::SetTextFont(const char* font)
{
	fTextFont = font;
}


void
Settings::SetLastFolder(const char* folder)
{
	fLastFolder = folder;
}


void
Settings::SetBaseSize(int32 width, int32 height)
{
	fBaseWidth = width;
	fBaseHeight = height;
}


void
Settings::SetHistoryDepth(int32 depth)
{
	fHistoryDepth = depth;
}


void
Settings::SetHistoryMemory(int32 megabytes)
{
	fHistoryMemory = megabytes;
}


void
Settings::SetAutoSave(bool enabled, int32 seconds)
{
	fAutoSave = enabled;
	fAutoSaveInterval = seconds;
}


void
Settings::SetAskCanvasSize(bool ask)
{
	fAskCanvasSize = ask;
}


void
Settings::SetRestoreWindowSize(bool restore)
{
	fRestoreWindowSize = restore;
}


void
Settings::SetWindowSize(int32 width, int32 height)
{
	fWindowWidth = width;
	fWindowHeight = height;
}
