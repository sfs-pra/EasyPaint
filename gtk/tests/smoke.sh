#!/bin/sh
# Starts easypaint-gtk without a real screen and checks that it comes up and
# stays up, with a new image and with a file, then runs the interface test
# (obj/UiTest), and checks that GTK had nothing to complain about. Run from
# the gtk directory:
#   sh tests/smoke.sh
#
# It uses Xvfb if there is one (and then leaves screenshots in
# obj/smoke-*.png when ffmpeg is installed), or else broadwayd, which comes
# with GTK 3. SMOKE_BACKEND=x11 or SMOKE_BACKEND=broadway picks one.
#
# GDK_BACKEND is always set: without it GTK finds the Wayland session of
# whoever is logged in and opens the windows on their screen instead.

if [ -z "$SMOKE_INSIDE" ]; then
	backend=$SMOKE_BACKEND
	if [ -z "$backend" ]; then
		if command -v xvfb-run >/dev/null 2>&1; then
			backend=x11
		elif command -v broadwayd >/dev/null 2>&1; then
			backend=broadway
		else
			echo "smoke: SKIPPED, neither xvfb-run nor broadwayd is installed"
			exit 0
		fi
	fi
	if [ "$backend" = x11 ]; then
		SMOKE_INSIDE=x11 exec xvfb-run -a -s "-screen 0 1024x768x24" sh "$0"
	fi
	SMOKE_INSIDE=broadway exec sh "$0"
fi

mkdir -p obj
# Its own settings, its own list of recent files and its own instance, not
# the user's.
if [ -z "$SMOKE_DBUS" ]; then
	unset DBUS_SESSION_BUS_ADDRESS
fi
unset WAYLAND_DISPLAY
# GTK 4 asks the session bus for settings even with no window manager. Give
# the test its own bus when there is one, instead of warnings from a failed
# dbus-launch autolaunch.
if [ -z "$SMOKE_DBUS" ] && command -v dbus-run-session >/dev/null 2>&1; then
	SMOKE_DBUS=1 exec dbus-run-session -- sh "$0"
fi
export XDG_CONFIG_HOME="$PWD/obj/smoke-config"
export XDG_DATA_HOME="$PWD/obj/smoke-data"
# GSettings in memory: through the bus above, the file chooser in the UI
# test would save its window size and other settings in the user's dconf.
export GSETTINGS_BACKEND=memory
rm -rf "$XDG_CONFIG_HOME" "$XDG_DATA_HOME"

server=
if [ "$SMOKE_INSIDE" = broadway ]; then
	unset DISPLAY
	export GDK_BACKEND=broadway
	export BROADWAY_DISPLAY=:$((50 + $$ % 40))
	broadwayd --address 127.0.0.1 "$BROADWAY_DISPLAY" > obj/smoke-broadwayd.log 2>&1 &
	server=$!
	sleep 1
else
	export GDK_BACKEND=x11
fi
echo "smoke: using $GDK_BACKEND"

failed=0

# check NAME ARGS...: start the program, wait, see that it is still there.
check() {
	name=$1
	shift
	./easypaint-gtk "$@" > "obj/smoke-$name.log" 2>&1 &
	pid=$!
	sleep 3
	if kill -0 "$pid" 2>/dev/null; then
		echo "smoke $name: running"
	else
		echo "smoke $name: FAILED, the program exited; see obj/smoke-$name.log"
		failed=1
	fi
	if [ "$GDK_BACKEND" = x11 ] && command -v ffmpeg >/dev/null 2>&1; then
		ffmpeg -loglevel error -y -f x11grab -draw_mouse 0 \
			-video_size 1024x768 -i "$DISPLAY" -frames:v 1 \
			"obj/smoke-$name.png"
	fi
	kill "$pid" 2>/dev/null
	wait "$pid" 2>/dev/null
	if grep -E "CRITICAL|WARNING" "obj/smoke-$name.log"; then
		echo "smoke $name: FAILED, GTK complained (above)"
		failed=1
	fi
}

check new
check file ../docs/screenshots/linux-main-window.png

# The interface test opens the windows and dialogs and drives them.
if obj/UiTest > obj/smoke-ui.log 2>&1; then
	echo "smoke ui: passed"
else
	echo "smoke ui: FAILED; see obj/smoke-ui.log"
	failed=1
fi
if grep -E "CRITICAL|WARNING" obj/smoke-ui.log; then
	echo "smoke ui: FAILED, GTK complained (above)"
	failed=1
fi

[ -n "$server" ] && kill "$server" 2>/dev/null
[ "$failed" = 0 ] && echo "smoke: passed"
exit $failed
