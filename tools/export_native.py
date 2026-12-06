#!/usr/bin/env python3
"""Reads the approved page (ui/Streameowr.html) and writes what the native app needs:
layout templates with colours for every theme, effect and scene data, logo pictures and pad sounds.
Run after every change to the page: python3 tools/export_native.py"""
import asyncio, json, base64, struct, os, sys
from playwright.async_api import async_playwright
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)));OUT=ROOT+'/native/app/data';FD=ROOT+'/native/app/fonts'
JS=r"""
(()=>{const st=document.createElement('style');st.textContent='*,*::before,*::after{transition:none!important;animation:none!important}';document.head.appendChild(st);
const TM=[];for(const t of THEMES)for(const m of ['dark','light'])TM.push([t[0],m]);
const argb=c=>{const m=/rgba?\(([^)]+)\)/.exec(c);if(!m)return 0;const p=m[1].split(/[, \/]+/).filter(Boolean).map(Number);const a=p.length>3?p[3]:1;return (((Math.round(a*255)&255)<<24)|((p[0]&255)<<16)|((p[1]&255)<<8)|(p[2]&255))>>>0;};
const cvs=document.createElement('canvas').getContext('2d');const anyc=c=>{cvs.fillStyle='#000';cvs.fillStyle=c;const v=cvs.fillStyle;if(v[0]==='#'){return (0xff000000|parseInt(v.slice(1),16))>>>0;}return argb(v);};
const grad=bi=>{if(!bi||bi==='none')return null;const m=/^(linear)-gradient\((.*)\)$/.exec(bi);if(!m)return null;const parts=[];let d=0,cur='';for(const ch of m[2]){if(ch==='(')d++;if(ch===')')d--;if(ch===','&&d===0){parts.push(cur.trim());cur='';}else cur+=ch;}parts.push(cur.trim());
  let ang=180;if(/deg$/.test(parts[0])){ang=parseFloat(parts.shift());}else if(/^to /.test(parts[0])){parts.shift();}
  const stops=parts.map(p=>{const mm=/^(.*?\)|#\w+|\w+)\s*([\d.]+%)?/.exec(p);return [mm&&mm[2]?parseFloat(mm[2])/100:-1,anyc(mm?mm[1]:p)];});
  stops.forEach((s,i)=>{if(s[0]<0)s[0]=i===0?0:i===stops.length-1?1:i/(stops.length-1);});return {a:ang,s:stops};};
window.__tpl=(root,skip)=>{const z=zoom,R=root.getBoundingClientRect(),els=[],nodes=[];
  const walk=el=>{if(el!==root&&skip&&el.matches(skip))return;const cs=getComputedStyle(el);if(cs.display==='none'||cs.visibility==='hidden')return;const r=el.getBoundingClientRect();
    let tn=null,text='';for(const n of el.childNodes)if(n.nodeType===3&&n.textContent.trim()){tn=tn||n;text+=n.textContent;}text=text.replace(/\s+/g,' ').trim();if(cs.textTransform==='uppercase')text=text.toUpperCase();
    const o={x:+((r.left-R.left)/z).toFixed(2),y:+((r.top-R.top)/z).toFixed(2),w:+(r.width/z).toFixed(2),h:+(r.height/z).toFixed(2),c:typeof el.className==='string'?el.className:'',tag:el.tagName.toLowerCase()};
    if(el.id)o.id=el.id;if(el.dataset.pid)o.pid=el.dataset.pid;if(el.dataset.tip)o.tip=el.dataset.tip;if(el.dataset.cnt)o.cnt=el.dataset.cnt;
    o.bw=parseFloat(cs.borderTopWidth)||0;o.rad=Math.min(parseFloat(cs.borderTopLeftRadius)||0,o.h/2);if(parseFloat(cs.opacity)<1)o.op=parseFloat(cs.opacity);
    if(tn){const rg=document.createRange();rg.selectNodeContents(tn);const t=rg.getBoundingClientRect();o.t=text;o.tr=[+((t.left-R.left)/z).toFixed(2),+((t.top-R.top)/z).toFixed(2),+(t.width/z).toFixed(2),+(t.height/z).toFixed(2)];
      const pl=parseFloat(cs.paddingLeft)||0,pr=parseFloat(cs.paddingRight)||0,cl=r.left/z+pl+o.bw,cr=r.right/z-pr-o.bw,tl=t.left/z,trr=t.right/z;const dc=Math.abs((tl+trr)/2-(cl+cr)/2),dl=Math.abs(tl-cl),dr=Math.abs(trr-cr);o.al=dc<1.6&&dl>1.6?1:(dr<dl&&dr<1.6?2:0);
      o.f=[parseFloat(cs.fontSize),parseInt(cs.fontWeight)||400,parseFloat(cs.letterSpacing)||0,/Mono/.test(cs.fontFamily)?1:0,cs.fontStyle==='italic'?1:0];}
    els.push(el);nodes.push(o);for(const c of el.children)walk(c);};walk(root);
  const cols=nodes.map(()=>({bg:[],bd:[],tx:[],gr:[],kc:[],on:[],cur:[],oc:[]}));const t0=WIN.dataset.theme,m0=WIN.dataset.mode;
  const rd=(el)=>{const cs=getComputedStyle(el);return [argb(cs.backgroundColor),cs.borderTopWidth!=='0px'?argb(cs.borderTopColor):0,argb(cs.color)];};
  for(const [t,m] of TM){WIN.dataset.theme=t;WIN.dataset.mode=m;els.forEach((el,i)=>{const cs=getComputedStyle(el),c=cols[i];c.bg.push(argb(cs.backgroundColor));c.bd.push(cs.borderTopWidth!=='0px'?argb(cs.borderTopColor):0);c.tx.push(argb(cs.color));c.gr.push(grad(cs.backgroundImage));
      if(el.classList.contains('kn'))c.kc.push(anyc(cs.getPropertyValue('--kc').trim()||'#fff'));
      if(el.matches('.hb,.sb,.tabs b,.chips b,.sd b,.lst b')){const had=el.classList.contains('on'),hc=el.classList.contains('cur');el.classList.remove('on','cur','has');c.off=c.off||[];c.off.push(rd(el));el.classList.add('on');c.on.push(rd(el));if(el.matches('.chips b')){el.classList.add('cur');c.oc.push(rd(el));el.classList.remove('on');c.cur.push(rd(el));el.classList.remove('cur');}
        if(el.matches('.sb.f')){el.classList.remove('on');el.classList.add('has');c.cur.push(rd(el));el.classList.remove('has');}el.classList.toggle('on',had);el.classList.toggle('cur',hc);}});}
  WIN.dataset.theme=t0;WIN.dataset.mode=m0;
  const same=a=>a.every(v=>JSON.stringify(v)===JSON.stringify(a[0]));
  nodes.forEach((o,i)=>{const c=cols[i];for(const k of ['bg','bd','tx']){if(c[k].some(v=>v>>>24))o[k]=same(c[k])?c[k][0]:c[k];}if(c.gr.some(Boolean))o.gr=same(c.gr)?c.gr[0]:c.gr;if(c.kc.length)o.kc=c.kc;for(const k of ['off','on','cur','oc'])if(c[k]&&c[k].length)o[k]=c[k];});
  return {w:+(R.width/z).toFixed(2),h:+(R.height/z).toFixed(2),n:nodes};};
window.__tok=()=>{const names=['bg','panel','panel2','line','disp','text','dim','a1','a2','a3','a4','title','sel','selb','blue','trk'];const o={};const t0=WIN.dataset.theme,m0=WIN.dataset.mode;for(const [t,m] of TM){WIN.dataset.theme=t;WIN.dataset.mode=m;const cs=getComputedStyle(WIN);for(const n of names)(o[n]=o[n]||[]).push(anyc(cs.getPropertyValue('--'+n).trim()));}WIN.dataset.theme=t0;WIN.dataset.mode=m0;return {names:TM.map(x=>x[0]+'-'+x[1]),tok:o};};
window.__rect=el=>{const r=el.getBoundingClientRect(),R=WIN.getBoundingClientRect();return [(r.left-R.left)/zoom,(r.top-R.top)/zoom,r.width/zoom,r.height/zoom].map(v=>+v.toFixed(2));};
})()"""
def wav(path,b64,sr):
    raw=base64.b64decode(b64)
    with open(path,'wb') as f:
        f.write(b'RIFF'+struct.pack('<I',36+len(raw))+b'WAVEfmt '+struct.pack('<IHHIIHH',16,1,1,sr,sr*2,2,16)+b'data'+struct.pack('<I',len(raw))+raw)
async def main():
    os.makedirs(OUT,exist_ok=True)
    async with async_playwright() as p:
        b=await p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--autoplay-policy=no-user-gesture-required','--allow-file-access-from-files'])
        pg=await b.new_page(viewport={'width':1500,'height':1160},device_scale_factor=2)
        await pg.route('**/fonts.googleapis.com/**',lambda r: r.abort());await pg.route('**/fonts.gstatic.com/**',lambda r: r.abort())
        await pg.goto('file://'+ROOT+'/ui/Streameowr.html')
        ff=''.join("@font-face{font-family:'%s';font-weight:%d;font-style:%s;src:url('file://%s/%s')}"%(fam,w,st,FD,fn) for fam,w,st,fn in [('Barlow Condensed',500,'normal','BarlowCondensed-Medium.ttf'),('Barlow Condensed',600,'normal','BarlowCondensed-SemiBold.ttf'),('Barlow Condensed',700,'normal','BarlowCondensed-Bold.ttf'),('Barlow Condensed',800,'normal','BarlowCondensed-ExtraBold.ttf'),('Barlow Condensed',900,'normal','BarlowCondensed-Black.ttf'),('Barlow Condensed',900,'italic','BarlowCondensed-BlackItalic.ttf'),('JetBrains Mono',600,'normal','JetBrainsMono-SemiBold.ttf'),('JetBrains Mono',700,'normal','JetBrainsMono-Bold.ttf')])
        await pg.add_style_tag(content=ff);await pg.evaluate("document.fonts.ready");await pg.wait_for_timeout(1500)
        print('zoom',await pg.evaluate("zoom"),'fonts',await pg.evaluate("[...document.fonts].filter(f=>f.status==='loaded').length"))
        await pg.evaluate(JS);await pg.evaluate("setTheme('purr','dark')")
        M={}
        M['model']=await pg.evaluate("""()=>({ver:VER,fxo:FXO,fxd:FXD,fxp:FXP,stk:STK,apre:APRE,pt:PT,keys:KEYS,pcol:PCOL,din:DIN,dout:DOUT,themes:THEMES,modes:MODES,mshort:MSHORT,sk:SK,curv:CURV,wetk:WETK,kcol:KCOL,
          scenes:SC.filter(s=>s.fac).map(s=>({name:s.name,d:s.d})),pads:Object.keys(PGEN)})""")
        M['tokens']=await pg.evaluate("__tok()")
        T={}
        T['win']=await pg.evaluate("__tpl(WIN,'#sIn>*,#sOut>*,#padg>*,#video,#rt,#tip,#menu,#toast,#ov,#logo *,#brand *,#hist *,input')")
        T['strip_in']=await pg.evaluate("__tpl(INS[0].el)");T['strip_out']=await pg.evaluate("__tpl(OUTS[0].el)")
        G={'sIn':await pg.evaluate("__rect($('#sIn'))"),'sOut':await pg.evaluate("__rect($('#sOut'))"),'padg':await pg.evaluate("__rect($('#padg'))"),'pads':await pg.evaluate("__rect($('#pads'))"),
           'strip0':await pg.evaluate("__rect(INS[0].el)"),'strip1':await pg.evaluate("__rect(INS[1].el)"),'pad0':await pg.evaluate("__rect(PADS[0].el)"),'pad1':await pg.evaluate("__rect(PADS[1].el)"),'pad8':await pg.evaluate("__rect(PADS[8].el)"),
           'logo':await pg.evaluate("__rect($('#logo'))"),'brand':await pg.evaluate("__rect($('#brand'))"),'right':await pg.evaluate("__rect($('#right'))"),'left':await pg.evaluate("__rect($('#left'))"),'main':await pg.evaluate("__rect($('#main'))"),
           'cheekL':await pg.evaluate("__rect($('.cheek.l'))"),'cheekR':await pg.evaluate("__rect($('.cheek.r'))")}
        await pg.click('#scN');await pg.wait_for_timeout(300)
        T['pad']=await pg.evaluate("__tpl(PADS[0].el)")
        await pg.evaluate("applySnap(SC[0].d)")
        await pg.evaluate("openFx(INS[0],true)");await pg.wait_for_timeout(200)
        G['fx']=await pg.evaluate("__rect(INS[0].fxEl)");G['strip1fx']=await pg.evaluate("__rect(INS[1].el)");G['Wfx']=await pg.evaluate("W")
        for k in M['model']['fxo']:
            await pg.evaluate("k=>{INS[0].cur=k;fxBuild(INS[0]);}",k);T['fx_'+k]=await pg.evaluate("__tpl(INS[0].fxEl)")
        await pg.evaluate("openFx(INS[0],false)")
        await pg.click('#bVid');await pg.wait_for_timeout(300)
        G['video']=await pg.evaluate("__rect($('#video'))");G['Wvid']=await pg.evaluate("W");T['video']=await pg.evaluate("__tpl($('#video'),'.vctl *,.flr,.flt')")
        await pg.click('#bVid');await pg.wait_for_timeout(200)
        await pg.click('#tRt');await pg.wait_for_timeout(300);G['rt']=await pg.evaluate("__rect($('#rt'))");T['rt']=await pg.evaluate("__tpl($('#rt'))");await pg.click('#tMix');await pg.wait_for_timeout(200)
        M['tpl']=T;M['geo']=G
        # pictures: logo and brand for every theme and mode, wood cheeks once
        os.makedirs(OUT+'/img',exist_ok=True)
        for i,nm in enumerate(M['tokens']['names']):
            t,m=nm.split('-');await pg.evaluate("([t,m])=>setTheme(t,m)",[t,m]);await pg.wait_for_timeout(60)
            await pg.locator('#logo').screenshot(path=OUT+'/img/logo_%d.png'%i,omit_background=True);await pg.locator('#brand').screenshot(path=OUT+'/img/brand_%d.png'%i,omit_background=True)
        await pg.evaluate("setTheme('purr','dark')")
        await pg.locator('.cheek.l').screenshot(path=OUT+'/img/cheek_l.png');await pg.locator('.cheek.r').screenshot(path=OUT+'/img/cheek_r.png')
        # factory pad sounds
        os.makedirs(OUT+'/snd',exist_ok=True)
        for i,nm in enumerate(M['model']['pads']):
            r=await pg.evaluate("""n=>{const b=PGEN[n](),d=b.getChannelData(0),o=new Int16Array(d.length);for(let i=0;i<d.length;i++)o[i]=Math.max(-32767,Math.min(32767,Math.round(d[i]*32767)));const u=new Uint8Array(o.buffer);let s='';for(let i=0;i<u.length;i+=8192)s+=String.fromCharCode.apply(null,u.subarray(i,i+8192));return [btoa(s),b.sampleRate];}""",nm)
            wav(OUT+'/snd/pad_%d.wav'%i,r[0],r[1])
            import re,shutil;real=ROOT+'/assets/pads/'+re.sub('[^a-z]+','_',nm.lower())+'.wav'
            if os.path.exists(real): shutil.copy(real,OUT+'/snd/pad_%d.wav'%i)
        json.dump(M,open(OUT+'/model.json','w'),separators=(',',':'))
        print('model',os.path.getsize(OUT+'/model.json'),{k:len(v['n']) for k,v in T.items()});print(json.dumps(G))
        await b.close()
asyncio.run(main())
