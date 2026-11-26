# EasyPaint for GTK 4: the same tools and pixel code as the Haiku version,
# with a GTK interface. Run make in this directory.
#
#   make          -> ./easypaint-gtk
#   make test     -> unit tests of the pixel code, the painter and the tools
#                    (no display needed)
#   make smoke    -> starts the program and the interface test without a
#                    real screen (needs Xvfb or broadwayd)
#   make po-check -> fails if a string of the interface has no translation
#   make install  -> installs the program and its translations under PREFIX
#                    (default ~/.local); DESTDIR is honoured for packaging

NAME     := easypaint-gtk
CXX      ?= g++
CXXFLAGS ?= -O2 -g
PREFIX   ?= $(HOME)/.local
# Where the program looks for its translations once installed
LOCALEDIR ?= $(PREFIX)/share/locale
# One po/<language>.po each
LINGUAS  := ru
GTK_CFLAGS := $(shell pkg-config --cflags gtk4 libwebp)
# libwebp and giflib write the WebP and GIF files gdk-pixbuf can't;
# giflib has no pkg-config file.
GTK_LIBS   := $(shell pkg-config --libs gtk4 libwebp) -lgif
override CXXFLAGS += -std=c++17 -Wall -Wno-deprecated-declarations -I. -I../src/core $(GTK_CFLAGS) \
	-DGETTEXT_PACKAGE=\"$(NAME)\" -DLOCALEDIR=\"$(LOCALEDIR)\"

# The image, the tools and what they draw with: no windows in here, so the
# tests can link it.
CORE_SRCS := CanvasView.cpp Cursors.cpp Effects.cpp ImageIO.cpp Painter.cpp \
             Settings.cpp Tools.cpp ImageOps.cpp
# The windows. Add each new .cpp file here. Main.cpp is only main(), so the
# interface test can link the rest with a main() of its own.
UI_SRCS   := App.cpp EffectDialog.cpp MainWindow.cpp SettingsDialog.cpp \
             TextWindow.cpp ToolBox.cpp SizeDialog.cpp

# ../icons belongs to the Haiku version; icons/ has the GTK port's own.
ICONS     := $(wildcard ../icons/*.png icons/*.png)

vpath %.cpp . ../src/core

CORE_OBJS := $(patsubst %.cpp,obj/%.o,$(CORE_SRCS))
UI_OBJS   := $(patsubst %.cpp,obj/%.o,$(UI_SRCS))
CATALOGS  := $(patsubst %,obj/locale/%/LC_MESSAGES/$(NAME).mo,$(LINGUAS))

all: $(NAME) $(CATALOGS)

obj/%.o: %.cpp
	@mkdir -p obj
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

# Header dependencies, so editing a header rebuilds what includes it
-include $(CORE_OBJS:.o=.d) $(UI_OBJS:.o=.d) obj/Main.d

# The icons, linked into the program
obj/resources.c: easypaint.gresource.xml $(ICONS)
	@mkdir -p obj
	glib-compile-resources --sourcedir=../icons --sourcedir=icons \
		--generate-source \
		--target=$@ $<

obj/resources.o: obj/resources.c
	$(CC) $(GTK_CFLAGS) -c $< -o $@

$(NAME): obj/Main.o $(CORE_OBJS) $(UI_OBJS) obj/resources.o
	$(CXX) $(LDFLAGS) $^ -o $@ $(GTK_LIBS)

obj/locale/%/LC_MESSAGES/$(NAME).mo: po/%.po
	@mkdir -p $(dir $@)
	msgfmt --check -o $@ $<

# Every string marked with _() or N_() must be in every po file.
po-check:
	@mkdir -p obj
	xgettext --from-code=UTF-8 --keyword=_ --keyword=N_ \
		-o obj/$(NAME).pot $(wildcard *.cpp)
	@for language in $(LINGUAS); do \
		msgcmp po/$$language.po obj/$(NAME).pot 2> obj/po-check.log \
			|| { grep -v "is not used" obj/po-check.log; exit 1; }; \
	done
	@echo "po-check: every string is translated"

test: obj/PainterTest obj/ToolsTest obj/SizeModelTest
	$(MAKE) -C .. test
	obj/PainterTest
	obj/ToolsTest
	obj/SizeModelTest

obj/PainterTest: tests/PainterTest.cpp obj/Painter.o obj/ImageOps.o
	$(CXX) $(CXXFLAGS) $^ -o $@ $(GTK_LIBS)

obj/ToolsTest: tests/ToolsTest.cpp $(CORE_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(GTK_LIBS)

obj/SizeModelTest: tests/SizeModelTest.cpp
	$(CXX) $(CXXFLAGS) $^ -o $@

# Needs a display, which tests/smoke.sh provides.
obj/UiTest: tests/UiTest.cpp $(CORE_OBJS) $(UI_OBJS) obj/resources.o
	$(CXX) $(CXXFLAGS) $^ -o $@ $(GTK_LIBS)

smoke: $(NAME) obj/UiTest
	sh tests/smoke.sh

install: all
	install -Dm755 $(NAME) "$(DESTDIR)$(PREFIX)/bin/$(NAME)"
	@for language in $(LINGUAS); do \
		install -Dm644 obj/locale/$$language/LC_MESSAGES/$(NAME).mo \
			"$(DESTDIR)$(LOCALEDIR)/$$language/LC_MESSAGES/$(NAME).mo"; \
	done

clean:
	rm -rf obj $(NAME)

.PHONY: all test smoke po-check install clean
