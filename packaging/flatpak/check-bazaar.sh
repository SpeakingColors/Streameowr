#!/bin/bash
# Opens the file in Bazaar the way a double click does, reads the window and presses Install.
f=$(realpath "$1"); id=io.github.SpeakingColors.Streameowr; bz=io.github.kolunmi.Bazaar
if [ -z "$IN_BUS" ]; then sudo apt-get install -yq xdotool tesseract-ocr openbox adwaita-icon-theme >/dev/null; export IN_BUS=1 XDG_RUNTIME_DIR=/run/user/$(id -u); exec dbus-run-session -- bash "$0" "$f"; fi
Xvfb :78 -screen 0 1400x1000x24 & sleep 2; export DISPLAY=:78 GSK_RENDERER=cairo LIBGL_ALWAYS_SOFTWARE=1; openbox & sleep 1
dbus-update-activation-environment DISPLAY XDG_RUNTIME_DIR
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak install --user -y --noninteractive flathub $bz > b.log 2>&1 || { echo "::warning::Bazaar did not install: $(tail -n 2 b.log | tr '\n' ' ')"; exit 1; }
v=$(flatpak info --user $bz | sed -n 's/^ *Version: *//p')
flatpak run --env=GSK_RENDERER=cairo --filesystem="$(dirname "$f")" --command=bazaar-daemon $bz "$f" > bz.log 2>&1 & 
see() { import -window root s.png; convert s.png -resize 200% -colorspace gray s2.png; tesseract s2.png - --psm 11 tsv 2>/dev/null > s.tsv; tesseract s2.png - --psm 11 2>/dev/null | tr -s '\n' ' '; }
for i in $(seq 1 20); do sleep 5; t=$(see); echo "$t" | grep -qi "streameowr" && break; done
echo "::notice::Bazaar $v shows: $(echo "$t" | head -c 700)"
# the button is white on blue: read the negative too, and take the word Install that stands alone
btn() { for n in "" "-negate"; do convert s.png -resize 300% -colorspace gray $n -threshold ${1}% s3.png; tesseract s3.png - --psm 11 tsv 2>/dev/null | awk -F'\t' '$12=="Install"{print int(($7+$9/2)/3), int(($8+$10/2)/3)}'; done; }
sleep 3; see >/dev/null; for th in 50 35 65 80; do xy=$(btn $th | tail -1); [ -n "$xy" ] && break; done; echo "::notice::install button at: $xy"
if [ -n "$xy" ]; then xdotool mousemove $xy; sleep 1; xdotool click 1; else xdotool key Tab; sleep 1; xdotool key Return; fi
for i in $(seq 1 24); do sleep 5; flatpak info $id >/dev/null 2>&1 && break; done
if flatpak info $id > in.log 2>&1; then echo "::notice::Bazaar installed it: $(grep -E 'Version|Installation|Origin' in.log | tr -s ' \n' ' '); window: $(see | head -c 300)"; else echo "::warning::not installed through Bazaar here: $(see | head -c 500) LOG $(tail -n 4 bz.log | tr '\n' ' ' | head -c 700)"; exit 1; fi
