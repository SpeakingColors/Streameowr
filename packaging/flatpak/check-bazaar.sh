#!/bin/bash
# Opens the file in Bazaar the way a double click does, reads the window and presses Install.
f=$(realpath "$1"); id=io.github.SpeakingColors.Streameowr; bz=io.github.kolunmi.Bazaar
if [ -z "$IN_BUS" ]; then sudo apt-get install -yq xdotool tesseract-ocr openbox adwaita-icon-theme python3-pil >/dev/null; export IN_BUS=1 XDG_RUNTIME_DIR=/run/user/$(id -u); exec dbus-run-session -- bash "$0" "$f"; fi
Xvfb :78 -screen 0 1400x1000x24 & sleep 2; export DISPLAY=:78 GSK_RENDERER=cairo LIBGL_ALWAYS_SOFTWARE=1; openbox & sleep 1
dbus-update-activation-environment DISPLAY XDG_RUNTIME_DIR
# like Bazzite: Flathub is set up for the whole computer, and this user may install (there the password question answers this)
sudo flatpak remote-add --system --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
echo 'polkit.addRule(function(a, s) { if (a.id.indexOf("org.freedesktop.Flatpak.") == 0) { polkit.log("ask " + a.id); return polkit.Result.YES; } });' | sudo tee /etc/polkit-1/rules.d/01-test.rules >/dev/null; sudo systemctl restart polkit; sleep 2
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak install --user -y --noninteractive flathub $bz > b.log 2>&1 || { echo "::warning::Bazaar did not install: $(tail -n 2 b.log | tr '\n' ' ')"; exit 1; }
v=$(flatpak info --user $bz | sed -n 's/^ *Version: *//p')
flatpak run --env=GSK_RENDERER=cairo --filesystem="$(dirname "$f")" --command=bazaar-daemon $bz "$f" > bz.log 2>&1 & 
see() { import -window root s.png; convert s.png -resize 200% -colorspace gray s2.png; tesseract s2.png - --psm 11 tsv 2>/dev/null > s.tsv; tesseract s2.png - --psm 11 2>/dev/null | tr -s '\n' ' '; }
for i in $(seq 1 20); do sleep 5; t=$(see); echo "$t" | grep -qi "streameowr" && break; done
echo "::notice::Bazaar $v shows: $(echo "$t" | head -c 700)"
# the Install button is the blue one on the row of the app's name (a word or only an icon, depending on the width)
sleep 5; see >/dev/null
xy=$(python3 - <<'P'
from PIL import Image
import csv
rows=[r for r in csv.reader(open("s.tsv"),delimiter="\t",quoting=csv.QUOTE_NONE) if len(r)>11 and "treameowr" in r[11]]
im=Image.open("s.png").convert("RGB"); W,H=im.size
if rows:
    x0=int(rows[0][6])//2; y0=(int(rows[0][7])+int(rows[0][9])//2)//2
    b=[(x,y) for y in range(max(0,y0-70),min(H,y0+110)) for x in range(max(0,x0-60),min(W,x0+520)) if (lambda r,g,b: b>190 and b-r>110 and 90<g<175)(*im.getpixel((x,y)))]
    if len(b)>150: print(sorted(p[0] for p in b)[len(b)//2], sorted(p[1] for p in b)[len(b)//2])
P
); echo "::notice::install button at: $xy"
[ -n "$xy" ] && { xdotool mousemove $xy; sleep 1; xdotool click 1; }
for i in $(seq 1 24); do sleep 5; flatpak info $id >/dev/null 2>&1 && break; done
if flatpak info $id > in.log 2>&1; then echo "::notice::asked for: $(sudo journalctl -u polkit --no-pager -o cat | grep -o "ask org[A-Za-z.-]*" | sort | uniq -c | tr -s "\n " " ")"; echo "::notice::Bazaar installed it: $(grep -E 'Version|Installation|Origin' in.log | tr -s ' \n' ' '); window: $(see | head -c 300)"; else echo "::warning::not installed through Bazaar here: $(see | head -c 500) LOG $(tail -n 4 bz.log | tr '\n' ' ' | head -c 700)"; exit 1; fi
