#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# A private PipeWire session for the tests in this directory: its own session bus, PipeWire, WirePlumber
# (hardware monitors off), PipeWire's pulse server, a null sink, a video test source with the Camera
# role, a headless KWin (no lock screen), the permission store and the desktop portal with its KDE backend.
# It never touches the user's session: everything lives in the directory given as <dir> and the pids are
# kept in <dir>/pids.
#
#   session.sh restart-audio <dir>   stops PipeWire, WirePlumber and the pulse server and starts them again
#   session.sh start <dir> [audio|native]   `native` is `audio` without the pulse server.
#   session.sh start <dir> [audio]   prints the environment to export for the clients; with `audio` only the
#                                    bus, PipeWire, WirePlumber, the pulse server and the null sink are started
#   session.sh stop <dir>
set -eu
cmd=${1:?usage: session.sh start|stop <dir>}; dir=$(realpath -m "${2:?usage: session.sh start|stop <dir>}")
# A PIPEWIRE_CONFIG_DIR in the environment keeps the server from reading the configuration below,
# so the null sink is made by hand where it is missing. It does not survive a server restart.
add_null_sink() {
	if ! pw-cli ls Node | grep -q '"pwt-null-sink"'; then
		pw-cli create-node adapter '{ factory.name=support.null-audio-sink node.name=pwt-null-sink node.description="PWT null sink" media.class=Audio/Sink audio.position=[ FL FR ] object.linger=true }' > /dev/null
		sleep 1
	fi
}
if [ "$cmd" = restart-audio ]; then
	export XDG_RUNTIME_DIR=$dir XDG_CONFIG_HOME=$dir/cfg XDG_DATA_HOME=$dir/data XDG_CACHE_HOME=$dir/cache XDG_STATE_HOME=$dir/state
	export DBUS_SESSION_BUS_ADDRESS=unix:path=$dir/bus
	again=() pipewire=
	for p in $(tac "$dir/pids"); do
		n=$(cat /proc/$p/comm 2>/dev/null || true)
		[ "$n" = pipewire ] && pipewire=$p
		case $n in pipewire|wireplumber|pipewire-pulse) kill "$p"; again=("$n" "${again[@]}") ;; esac
	done
	# A server that goes away still accepts connections for a moment, and closes them unanswered. A program
	# that connects again at once must not keep such a connection.
	python3 "$(dirname "$(realpath "$0")")/dying_server.py" "$dir/pipewire-0" "$pipewire" 1.5
	sleep "${3:-2}"
	rm -f "$dir/pipewire-0"
	for n in "${again[@]}"; do
		"$n" >> "$dir/$n.log" 2>&1 < /dev/null & echo $! >> "$dir/pids"
		if [ "$n" = pipewire ]; then
			for i in $(seq 20); do [ -S "$dir/pipewire-0" ] && break; sleep 0.5; done
		fi
	done
	sleep 1
	add_null_sink
	exit 0
fi
if [ "$cmd" = stop ]; then
	for p in $(tac "$dir/pids"); do kill "$p" 2>/dev/null || true; done
	exit 0
fi
mkdir -p "$dir"; chmod 700 "$dir"
export XDG_RUNTIME_DIR=$dir XDG_CONFIG_HOME=$dir/cfg XDG_DATA_HOME=$dir/data XDG_CACHE_HOME=$dir/cache XDG_STATE_HOME=$dir/state
export DBUS_SESSION_BUS_ADDRESS=unix:path=$dir/bus XDG_CURRENT_DESKTOP=KDE XDG_SESSION_TYPE=wayland
mkdir -p "$XDG_CONFIG_HOME/pipewire/pipewire.conf.d" "$XDG_CONFIG_HOME/wireplumber/wireplumber.conf.d" "$XDG_DATA_HOME" "$XDG_CACHE_HOME" "$XDG_STATE_HOME"
cat > "$XDG_CONFIG_HOME/pipewire/pipewire.conf.d/10-test.conf" <<X
context.objects = [
 { factory = adapter
   args = { factory.name = support.null-audio-sink
            node.name = pwt-null-sink
            node.description = "PWT null sink"
            media.class = Audio/Sink
            audio.position = [ FL FR ]
            object.linger = true } }
 { factory = spa-node-factory
   args = { factory.name = videotestsrc
            library.name = videotestsrc/libspa-videotestsrc
            node.name = pwt-camera
            node.description = "PWT test camera"
            media.class = Video/Source
            media.role = Camera
            pattern = 0 } }
]
X
cat > "$XDG_CONFIG_HOME/wireplumber/wireplumber.conf.d/90-nohw.conf" <<X
wireplumber.profiles = {
  main = {
    monitor.alsa = disabled
    monitor.alsa-midi = disabled
    monitor.bluez = disabled
    monitor.bluez-midi = disabled
    monitor.v4l2 = disabled
    monitor.libcamera = disabled
  }
}
X
: > "$dir/pids"
dbus-daemon --session --address="$DBUS_SESSION_BUS_ADDRESS" --print-pid --fork >> "$dir/pids"
spawn() { n=$1; shift; "$@" > "$dir/$n.log" 2>&1 < /dev/null & echo $! >> "$dir/pids"; }
spawn pipewire pipewire
for i in $(seq 20); do [ -S "$dir/pipewire-0" ] && break; sleep 0.5; done
spawn wireplumber wireplumber
if [ "${3:-}" != native ]; then
	spawn pipewire-pulse pipewire-pulse
fi
if [ "${3:-}" = audio ] || [ "${3:-}" = native ]; then
	sleep 1
	add_null_sink
	echo "export XDG_RUNTIME_DIR=$dir DBUS_SESSION_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS"
	exit 0
fi
# KWin restricts org_kde_kwin_fake_input to trusted desktop files; the key
# injector below is a scratch program, so allow it in this private session.
# The virtual backend needs OpenGL for screencasting; with the host's software
# DRM device, kms_swrast provides it without LIBGL_ALWAYS_SOFTWARE.
spawn kwin env KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 KWIN_COMPOSE=O2 MESA_LOADER_DRIVER_OVERRIDE=kms_swrast kwin_wayland --virtual --no-lockscreen --socket pwt-wl --width 1280 --height 720
for i in $(seq 20); do [ -S "$dir/pwt-wl" ] && break; sleep 0.5; done
# The KDE portal backend needs the compositor address in the environment; without
# it, it aborts while trying to connect to the default Wayland socket.
export WAYLAND_DISPLAY=$dir/pwt-wl
# Debian installs the portal programs under /usr/libexec, older systems under
# /usr/lib. Find them at either location so the test session works on both.
find_program() {
	for candidate in "$(command -v "$1" 2>/dev/null || true)" "/usr/libexec/$1" "/usr/lib/$1" "/usr/lib/x86_64-linux-gnu/libexec/$1"; do
		if [ -n "$candidate" ] && [ -x "$candidate" ]; then echo "$candidate"; return; fi
	done
	echo "missing $1" >&2
	exit 1
}
spawn permstore "$(find_program xdg-permission-store)"
spawn portal-kde "$(find_program xdg-desktop-portal-kde)"
sleep 1
spawn portal "$(find_program xdg-desktop-portal)" -r
sleep 2
# The KDE portal only publishes its consent dialog on AT-SPI when accessibility
# is enabled on the private bus. consent.py uses that to accept the dialog when
# a fake key cannot focus it.
if command -v gdbus > /dev/null; then
	gdbus call --address "$DBUS_SESSION_BUS_ADDRESS" --dest org.a11y.Bus \
		--object-path /org/a11y/bus --method org.freedesktop.DBus.Properties.Set \
		org.a11y.Status IsEnabled '<true>' > /dev/null 2>&1 || true
fi
spawn pattern env GDK_BACKEND=wayland WAYLAND_DISPLAY="$dir/pwt-wl" python3 "$(dirname "$(realpath "$0")")/pattern.py"
cat <<X
export XDG_RUNTIME_DIR=$dir DBUS_SESSION_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS WAYLAND_DISPLAY=$dir/pwt-wl XDG_CURRENT_DESKTOP=KDE
X
