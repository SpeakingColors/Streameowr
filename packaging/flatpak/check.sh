#!/bin/bash
# On a computer with Flatpak and no store set up: install with the command Gear Updater uses, open it, remove it; then update an older version.
#   bash packaging/flatpak/check.sh FILE.flatpak OLDER.flatpak      (for a clean test machine, not for your own computer)
f=$(realpath "$1"); older=$(realpath "$2"); id=io.github.SpeakingColors.Streameowr
fail() { echo "::error::$*"; exit 1; }
if [ -z "$IN_BUS" ]; then
  sudo apt-get update -q; sudo apt-get install -yq flatpak xvfb x11-utils dbus-user-session dbus-x11 imagemagick >/dev/null || fail "tools"
  sudo sysctl -w kernel.apparmor_restrict_unprivileged_userns=0 || true
  export IN_BUS=1 XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
  sudo mkdir -p "$XDG_RUNTIME_DIR"; sudo chown "$(id -u)" "$XDG_RUNTIME_DIR"; chmod 700 "$XDG_RUNTIME_DIR"
  exec dbus-run-session -- bash "$0" "$f" "$older"
fi
Xvfb :77 -screen 0 1920x1200x24 & sleep 2; export DISPLAY=:77
dbus-update-activation-environment DISPLAY XDG_RUNTIME_DIR
[ -z "$(flatpak remotes --columns=name)" ] || fail "this computer already has a store, the test would prove nothing"
put() { flatpak install --user -y --noninteractive --reinstall "$2" > i.log 2>&1 || { cat i.log; fail "$1: $(tail -n 3 i.log | tr '\n' ' ')"; }; }
put "first install" "$f"; flatpak list --user --columns=application,version,branch,origin; ver=$(flatpak info --user $id | sed -n 's/^ *Version: *//p')
e=$HOME/.local/share/flatpak/exports/share; [ -f "$e/applications/$id.desktop" ] && [ -n "$(find "$e/icons" -name "$id.png")" ] || fail "no menu entry or icon"
grep -q "^Exec=.*flatpak run" "$e/applications/$id.desktop" || fail "menu entry does not start it"
flatpak run --command=sh $id -c 'ffmpeg -hide_banner -version | head -1; ldd /app/bin/Streameowr | grep "not found"' | tee l.log; grep -q "not found" l.log && fail "missing libraries: $(grep 'not found' l.log | tr '\n' ' ')"; grep -q "ffmpeg version" l.log || fail "no ffmpeg inside"
flatpak run $id > x.log 2>&1 & sleep 15
xwininfo -root -tree | grep -i "streameowr" || { cat x.log; fail "no window: $(tail -n 3 x.log | tr '\n' ' ')"; }
import -window root x11.png; c=$(identify -format %k x11.png); [ "$c" -gt 2000 ] || fail "the window looks empty ($c colours)"
flatpak kill $id; sleep 2
gone() { flatpak uninstall --user -y --noninteractive $id >/dev/null || fail "remove"; [ ! -e "$e/applications/$id.desktop" ] || fail "menu entry left behind"; }
gone; put "older version" "$older"; was=$(flatpak info --user --show-commit $id)
k="$HOME/.var/app/$id/config/Studio 87/Streameowr"; mkdir -p "$k"; echo keep > "$k/keep.txt"
put "update" "$f"; [ "$(flatpak info --user --show-commit $id)" != "$was" ] || fail "still the old build after the update"; [ -f "$k/keep.txt" ] || fail "settings lost by an update"
gone; echo "::notice::clean computer: version $ver installed without a store, opened ($c colours), older version updated with settings kept, removed"; exit 0
