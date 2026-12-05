#!/usr/bin/env python3
"""Builds ui/Streameowr.html (one self-contained page) from ui/src. Wood comes from the cat-ui repo."""
import sys,pathlib,subprocess,base64,json,tempfile,os
here=pathlib.Path(__file__).parent
wood=pathlib.Path(sys.argv[1] if len(sys.argv)>1 else here/'src'/'cat-wood.css').read_text()
wood='\n'.join(l for l in wood.splitlines() if l.startswith('.cheek.l{') or l.startswith('.cheek.r{'))
css=(here/'src'/'style.css').read_text().replace('/*WOOD*/',wood+'\n.cheek{background-size:100% 100%;box-shadow:inset 0 0 0 1px rgba(0,0,0,.6)}')
smp={}
for w in sorted((here.parent/'assets'/'pads').glob('*.wav')):
    t=tempfile.mktemp(suffix='.mp3');subprocess.run(['ffmpeg','-y','-loglevel','error','-i',str(w),'-b:a','112k',t],check=True);smp[w.stem]=base64.b64encode(open(t,'rb').read()).decode();os.remove(t)
SMPJS='const SMP='+json.dumps(smp)+';\n'
html=f"""<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Streameowr</title>
<link href="https://fonts.googleapis.com/css2?family=Barlow+Condensed:ital,wght@0,500;0,600;0,700;0,800;0,900;1,900&family=JetBrains+Mono:wght@600;700&display=swap" rel="stylesheet">
<style>
{css}</style></head><body>
{(here/'src'/'body.html').read_text()}<script>
{SMPJS}{(here/'src'/'app.js').read_text()}</script></body></html>
"""
(here/'Streameowr.html').write_text(html);print(len(html))
