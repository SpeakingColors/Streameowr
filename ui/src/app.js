'use strict';
/* Streameowr interface and browser sound engine. Studio 87. AGPL-3.0-or-later. No network, no data collection. */
const $=s=>document.querySelector(s), WIN=$('#win'), STAGE=$('#stage');
const h=(t,c,html,par)=>{const e=document.createElement(t);if(c)e.className=c;if(html!=null)e.innerHTML=html;if(par)par.appendChild(e);return e;};
const clamp=(v,a,b)=>v<a?a:v>b?b:v, db2lin=d=>Math.pow(10,d/20), lin2db=l=>l>1e-6?20*Math.log10(l):-120;
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const MAXCH=12, VER='0.10.0';
const SET={theme:'purr',mode:'dark',tips:true,midi:{},dock:'right',disp:'clock',dtext:'',upd:1};
try{Object.assign(SET,JSON.parse(localStorage.getItem('streameowr.settings3')||'{}'));}catch(e){}
if(SET.theme==='light'){SET.theme='purr';SET.mode='light';}
const saveSet=()=>{try{localStorage.setItem('streameowr.settings3',JSON.stringify(SET));}catch(e){}};
let zoom=1,view='mix',learn=false,learnTgt=null,nIn=8,nOut=8,videoOn=false,progOn=true;

/* ---------- info display, history, toast ---------- */
let infoT=0;const HIST=[];
let INFO={a:'',b:'',c:''};function info(a,b,c){INFO={a:String(a),b:String(b),c:c||''};infoT=performance.now();}
function toast(t){const e=$('#toast');e.textContent=t;e.style.display='block';clearTimeout(toast.t);toast.t=setTimeout(()=>e.style.display='none',1900);}
function hist(p,prev){if(HIST[0]&&HIST[0].p===p){HIST[0].now=p.val;}else{HIST.unshift({p,prev,now:p.val});if(HIST.length>7)HIST.pop();}
  $('#hist').innerHTML=HIST.map((x,i)=>`<div data-h="${i}" style="cursor:pointer;white-space:nowrap;overflow:hidden;text-overflow:ellipsis"><span style="color:var(--a1)">↶</span> ${esc(x.p.full())} <span style="color:var(--a4)">${esc(x.p.fmt(x.now))}</span></div>`).join('');}
$('#hist').addEventListener('click',e=>{const d=e.target.closest('[data-h]');if(!d)return;const x=HIST[+d.dataset.h];x.p.set(x.prev,true);toast('Back to '+x.p.fmt(x.prev));});

/* ---------- parameters: every control is one of these, so MIDI and scenes reach everything ---------- */
const P={};
function param(id,label,min,max,def,unit,o){o=o||{};
  const p={id,label,min,max,def,val:def,unit:unit||'',log:!!o.log,tog:!!o.tog,trig:!!o.trig,own:o.own||'',els:[],cb:[],
    norm(){return p.log?Math.log(p.val/min)/Math.log(max/min):(p.val-min)/(max-min);},
    fromNorm(n){n=clamp(n,0,1);return p.log?min*Math.pow(max/min,n):min+n*(max-min);},
    fmt(v){if(o.fmt)return o.fmt(v);if(p.tog)return v?'ON':'OFF';const a=Math.abs(v);const s=a>=1000?(v/1000).toFixed(2).replace(/\.?0+$/,'')+' k':a>=100?v.toFixed(0):a>=10?v.toFixed(1):v.toFixed(2);return (p.unit==='dB'&&v>0?'+':'')+s+(p.unit?(a>=1000?p.unit:' '+p.unit):'');},
    full(){return (typeof p.own==='function'?p.own():p.own)+(p.own?' · ':'')+label;},
    set(v,loud){v=clamp(v,min,max);if(p.tog)v=v>=.5?1:0;const prev=p.val;p.val=v;for(const f of p.cb)f(v);for(const e of p.els)e.upd();
      if(loud){info(p.full().toUpperCase(),p.fmt(v),typeof o.hint==='function'?o.hint():o.hint||'');if(prev!==v&&!p.trig)hist(p,prev);}},
    setNorm(n,loud){p.set(p.fromNorm(n),loud);}};
  P[id]=p;return p;}
function bindCtl(el,p){el.dataset.pid=p.id;el.style.position=el.style.position||'relative';if(SET.midi&&Object.values(SET.midi).includes(p.id))el.classList.add('mapped');
  el.addEventListener('pointerdown',e=>{if(learn){e.stopImmediatePropagation();e.preventDefault();setLearn(p,el);}},true);}
function dragCtl(el,p,axis,range){let s=null;
  el.addEventListener('pointerdown',e=>{if(learn||e.button)return;ensureAudio();el.setPointerCapture(e.pointerId);s={x:e.clientX,y:e.clientY,n:p.norm()};p.set(p.val,true);});
  el.addEventListener('pointermove',e=>{if(!s)return;const d=axis==='x'?(e.clientX-s.x):(s.y-e.clientY);p.setNorm(s.n+d/zoom/(range()*(e.shiftKey?4:1)),true);});
  const up=()=>{s=null;};el.addEventListener('pointerup',up);el.addEventListener('pointercancel',up);
  el.addEventListener('dblclick',()=>{if(!learn)p.set(p.def,true);});
  el.addEventListener('wheel',e=>{e.preventDefault();p.setNorm(p.norm()-Math.sign(e.deltaY)*(e.shiftKey?.005:.02),true);},{passive:false});}
function knob(p,col,par,showVal,tip){const w=h('div','kw',null,par);w.style.setProperty('--c',col);const k=h('div','kn','<i></i>',w);h('span',null,esc(p.label),w);const em=showVal?h('em',null,'',w):null;
  const bi=p.min<0&&p.max>0&&!p.log;k.upd=()=>{const n=p.norm();k.style.setProperty('--v',n.toFixed(4));k.style.setProperty('--a',(bi?Math.min(n,.5):0).toFixed(4));k.style.setProperty('--b',(bi?Math.max(n,.5):n).toFixed(4));if(em)em.textContent=p.fmt(p.val);};p.els.push(k);k.upd();bindCtl(k,p);dragCtl(k,p,'y',()=>150);if(tip)w.dataset.tip=tip;return w;}
function fader(p,par,tip){const f=h('div','fd','<b></b>',par),b=f.firstChild;f.upd=()=>{const H=f.offsetHeight||100,ch=b.offsetHeight||30;b.style.top=((1-p.norm())*(H-ch))+'px';if(f.sH!==H){f.sH=H;f.querySelectorAll('.fs').forEach(x=>x.remove());for(const d of [10,5,0,-5,-10,-20,-30,-50]){const n=d>=0?.75+d/40:.75*(1-Math.pow(-d/60,1/1.5));const e=h('span','fs',d>0?'+'+d:String(d),f);e.style.top=((1-n)*(H-ch)+ch/2)+'px';}}};
  p.els.push(f);bindCtl(f,p);dragCtl(f,p,'y',()=>(f.offsetHeight||100)-30);if(tip)f.dataset.tip=tip;return f;}
function hslider(p,par,label){p.els=p.els.filter(e=>e.isConnected!==false);const r=h('div','hs',null,par);h('span',null,label,r);const s=h('div','hsl','<b></b>',r),em=h('em',null,'',r);
  s.upd=()=>{s.firstChild.style.left=(p.norm()*100)+'%';em.textContent=p.fmt(p.val);};p.els.push(s);s.upd();bindCtl(s,p);dragCtl(s,p,'x',()=>s.offsetWidth||200);return r;}
function toggle(p,el){p.els=p.els.filter(e=>e.isConnected!==false||e===el);el.upd=()=>el.classList.toggle('on',!!p.val);p.els.push(el);el.upd();bindCtl(el,p);el.addEventListener('click',()=>{if(learn)return;ensureAudio();p.set(p.val?0:1,true);});return el;}
const fad2db=n=>n<=0?-Infinity:n>=.75?(n-.75)/.25*10:-60*Math.pow(1-n/.75,1.5);
const fad2lin=n=>n<=0?0:db2lin(fad2db(n))*Math.min(1,n/.03);
const fadFmt=n=>{const d=fad2db(n);return d===-Infinity?'-inf dB':(d>0?'+':'')+d.toFixed(1)+' dB';};

/* ---------- sound engine ---------- */
const AC=window.AudioContext||window.webkitAudioContext;const ctx=new AC({latencyHint:'interactive'});
const sm=(ap,v,t)=>ap.setTargetAtTime(v,ctx.currentTime,t||.012);
const G=(v)=>{const g=ctx.createGain();g.gain.value=v==null?1:v;return g;};
const BQ=(type,f,q,g)=>{const b=ctx.createBiquadFilter();b.type=type;b.frequency.value=f;if(q!=null)b.Q.value=q;if(g!=null)b.gain.value=g;return b;};
const AN=()=>{const a=ctx.createAnalyser();a.fftSize=1024;a.smoothingTimeConstant=0;return a;};
const TD=new Float32Array(1024);
function peakDb(an){an.getFloatTimeDomainData(TD);let m=0;for(let i=0;i<1024;i++){const a=TD[i]<0?-TD[i]:TD[i];if(a>m)m=a;}return lin2db(m);}
let audioOn=false;
function ensureAudio(){if(ctx.state!=='running')ctx.resume().then(()=>{audioOn=true;pwrUpd();}).catch(()=>{});}
function pwrUpd(){const on=ctx.state==='running';$('#pwr').classList.toggle('on',on);$('#pwr').textContent=on?'■ AUDIO ON':'▶ AUDIO OFF';$('#eState').textContent=on?'running':'stopped';
  $('#eSr').textContent=(ctx.sampleRate/1000).toFixed(1)+' kHz';$('#eLat').textContent=(((ctx.baseLatency||0)+(ctx.outputLatency||0))*1000).toFixed(1)+' ms';}
$('#pwr').addEventListener('click',()=>{if(ctx.state==='running')ctx.suspend().then(pwrUpd);else ensureAudio();});

/* master */
const M={in:G(),mono:G(),dim:G(),fad:G(),mute:G(),lim:ctx.createDynamicsCompressor(),spl:ctx.createChannelSplitter(2),aL:AN(),aR:AN(),src:5,dev:0,pk:[-120,-120],hold:[-120,-120],clip:0};
M.lim.threshold.value=-1;M.lim.knee.value=0;M.lim.ratio.value=20;M.lim.attack.value=.001;M.lim.release.value=.08;
M.in.connect(M.mono);M.mono.connect(M.dim);M.dim.connect(M.fad);M.fad.connect(M.mute);M.mute.connect(M.lim);M.lim.connect(ctx.destination);M.lim.connect(M.spl);M.spl.connect(M.aL,0);M.spl.connect(M.aR,1);
const own=s=>()=>s.name;
const mp={fad:param('m.fader','Level',0,1,.75,'',{own:'Master',fmt:fadFmt}),mute:param('m.mute','Mute',0,1,0,'',{tog:1,own:'Master'}),dim:param('m.dim','Dim',0,1,0,'',{tog:1,own:'Master',hint:'drops the master by 20 dB'}),
  mono:param('m.mono','Mono',0,1,0,'',{tog:1,own:'Master'}),lim:param('m.limit','Safety limiter',0,1,1,'',{tog:1,own:'Master'})};
mp.fad.cb.push(v=>sm(M.fad.gain,fad2lin(v)));mp.mute.cb.push(v=>sm(M.mute.gain,v?0:1,.006));mp.dim.cb.push(v=>sm(M.dim.gain,v?.1:1,.02));
mp.mono.cb.push(v=>{M.mono.channelCount=v?1:2;M.mono.channelCountMode=v?'explicit':'max';});
mp.lim.cb.push(v=>{M.lim.ratio.value=v?20:1;M.lim.threshold.value=v?-1:0;});
M.fad.gain.value=fad2lin(.75);

/* ---------- effects ---------- */
const FXO=['gate','eq','deess','comp','ott','pitch','robot','devil','chorus','phaser','delay','reverb','clip','limit'];
const FXD={
 gate:{n:'Noise Gate',c:'#6CC9F5',p:[['thr','THRESH',-80,0,-45,'dB'],['range','RANGE',0,80,40,'dB'],['rel','RELEASE',20,1000,180,'ms',1]],tip:'Closes the channel when you are not talking, so keyboard and room noise stay out.'},
 eq:{n:'Equalizer',c:'#02EBBA',p:[['lf','LOW',30,400,100,'Hz',1],['mf','LO MID',150,2000,500,'Hz',1],['hf','HI MID',1000,10000,3000,'Hz',1],['tf','HIGH',3000,16000,9000,'Hz',1],['mq','LO MID Q',.3,8,1,'',1],['lg','LOW',-15,15,0,'dB'],['mg','LO MID',-15,15,0,'dB'],['hg','HI MID',-15,15,0,'dB'],['tg','HIGH',-15,15,0,'dB'],['hq','HI MID Q',.3,8,1,'',1]],tip:'Four bands. Drag the dots on the curve or use the knobs.'},
 deess:{n:'De-Esser',c:'#FFD100',p:[['freq','FREQ',3000,10000,6000,'Hz',1],['thr','THRESH',-60,0,-32,'dB'],['amt','AMOUNT',2,12,6,':1']],tip:'Tames sharp S and T sounds without dulling the voice.'},
 comp:{n:'Compressor',c:'#A43DFF',p:[['thr','THRESH',-60,0,-22,'dB'],['ratio','RATIO',1,20,3.5,':1',1],['att','ATTACK',.1,100,8,'ms',1],['rel','RELEASE',20,1000,160,'ms',1],['knee','KNEE',0,30,12,'dB'],['makeup','MAKEUP',0,24,4,'dB'],['dry','DRY',0,100,0,'%'],['wet','WET',0,100,100,'%']],tip:'Evens out loud and quiet moments so the voice sits steady.'},
 ott:{n:'OTT',c:'#FF9000',p:[['depth','DEPTH',0,100,60,'%'],['time','TIME',10,300,100,'%',1],['low','LOW',-12,12,0,'dB'],['mid','MID',-12,12,0,'dB'],['high','HIGH',-12,12,0,'dB']],tip:'Over the top three band squeeze: loud, bright and in your face. Depth blends it in.'},
 pitch:{n:'Voice Pitch',c:'#FF7BB1',p:[['semi','PITCH',-12,12,0,'st'],['dry','DRY',0,100,0,'%'],['wet','WET',0,100,100,'%']],tip:'Moves the voice up or down, from deep to chipmunk.'},
 robot:{n:'Robot Voice',c:'#6CC9F5',p:[['freq','CARRIER',20,400,70,'Hz',1],['metal','METAL',0,90,55,'%'],['tone','TONE',800,12000,5000,'Hz',1],['dry','DRY',0,100,0,'%'],['wet','WET',0,100,100,'%']],tip:'A smooth, musical robot: ring tone plus a metal resonance.'},
 devil:{n:'Evil Devil Voice',c:'#FF1383',p:[['semi','PITCH',-12,-1,-6,'st'],['growl','GROWL',0,100,35,'%'],['dark','DARK',600,12000,3200,'Hz',1],['dry','DRY',0,100,15,'%'],['wet','WET',0,100,100,'%']],tip:'Deep, dark and growly. Keep a little Dry in for words to stay clear.'},
 chorus:{n:'Chorus',c:'#CD92FE',p:[['rate','RATE',.05,5,.6,'Hz',1],['depth','DEPTH',0,100,45,'%'],['dry','DRY',0,100,100,'%'],['wet','WET',0,100,50,'%']],tip:'Wide, silky doubling.'},
 phaser:{n:'Phaser',c:'#FF7BB1',p:[['rate','RATE',.03,6,.35,'Hz',1],['depth','DEPTH',0,100,70,'%'],['fb','FEEDBACK',0,90,45,'%'],['dry','DRY',0,100,100,'%'],['wet','WET',0,100,70,'%']],tip:'Slow, swirling sweep. Classic on voices and whole mixes.'},
 delay:{n:'Delay',c:'#FFA600',p:[['time','TIME',40,1200,330,'ms',1],['fb','FEEDBACK',0,90,35,'%'],['tone','TONE',500,14000,4500,'Hz',1],['dry','DRY',0,100,100,'%'],['wet','WET',0,100,30,'%']],tip:'Echoes that get softer and darker each repeat.'},
 reverb:{n:'Reverb',c:'#02EBBA',p:[['decay','DECAY',.2,8,1.6,'s',1],['pre','PREDELAY',0,200,20,'ms'],['locut','LOW CUT',20,800,180,'Hz',1],['hicut','HIGH CUT',1500,16000,6500,'Hz',1],['dry','DRY',0,100,100,'%'],['wet','WET',0,100,22,'%']],tip:'Room to hall. Low cut and high cut keep the tail clean and smooth.'},
 clip:{n:'Soft Clipper',c:'#FF9000',p:[['drive','DRIVE',0,24,6,'dB'],['ceil','CEILING',-12,0,-1,'dB'],['soft','SOFTNESS',0,100,60,'%']],tip:'Rounds off peaks for loudness, oversampled so it stays smooth.'},
 limit:{n:'Limiter',c:'#FF1383',p:[['gain','GAIN',0,18,0,'dB'],['ceil','CEILING',-12,0,-1,'dB'],['rel','RELEASE',10,500,80,'ms',1]],tip:'Always last in the chain. Nothing gets louder than the ceiling.'}};
function wetdry(){const o={in:G(),dry:G(),wet:G(),out:G()};o.in.connect(o.dry);o.dry.connect(o.out);o.wet.connect(o.out);return o;}
function shifter(){const T=.1,n=Math.round(T*ctx.sampleRate),rb=ctx.createBuffer(1,n,ctx.sampleRate),wb=ctx.createBuffer(1,n,ctx.sampleRate),r=rb.getChannelData(0),w=wb.getChannelData(0);
  for(let i=0;i<n;i++){r[i]=i/n;const s=Math.sin(Math.PI*i/n);w[i]=s*s;}
  const o={in:G(),out:G(),d:[],mg:[]};const t0=ctx.currentTime+.05;
  for(let v=0;v<2;v++){const d=ctx.createDelay(1),vg=G(0),mg=G(0),rs=ctx.createBufferSource(),ws=ctx.createBufferSource();rs.buffer=rb;ws.buffer=wb;rs.loop=ws.loop=true;
    rs.connect(mg);mg.connect(d.delayTime);ws.connect(vg.gain);o.in.connect(d);d.connect(vg);vg.connect(o.out);rs.start(t0,v*T/2);ws.start(t0,v*T/2);o.d.push(d);o.mg.push(mg);}
  o.semi=st=>{const r=Math.pow(2,st/12),D=Math.abs(1-r)*T+.0005;for(let v=0;v<2;v++){if(r<=1){sm(o.d[v].delayTime,.001,.02);sm(o.mg[v].gain,D,.02);}else{sm(o.d[v].delayTime,D+.001,.02);sm(o.mg[v].gain,-D,.02);}}};return o;}
function tanhCurve(k){const n=2048,c=new Float32Array(n);for(let i=0;i<n;i++){const x=i/(n-1)*2-1;c[i]=Math.tanh(x*k)/Math.tanh(k);}return c;}
function clipCurve(soft){const n=4096,c=new Float32Array(n),kn=1-soft*.7;for(let i=0;i<n;i++){const x=(i/(n-1)*2-1)*2,a=Math.abs(x);let y=a<kn?a:kn+(1-kn)*Math.tanh((a-kn)/(1-kn));c[i]=Math.sign(x)*Math.min(1,y);}return c;}
function makeIR(sec){const sr=ctx.sampleRate,n=Math.round(sr*Math.min(8,sec)*1.15),b=ctx.createBuffer(2,n,sr);for(let c=0;c<2;c++){const d=b.getChannelData(c);let lp=0;for(let i=0;i<n;i++){const t=i/sr,e=Math.pow(10,-3*t/sec);lp+=( (Math.random()*2-1)-lp)*(.25+.75*Math.exp(-t*3/sec));d[i]=lp*e*(i<sr*.004?i/(sr*.004):1);}}return b;}
const BUILD={
 gate(){const o={in:G(),g:G(),out:G(),open:1};o.in.connect(o.g);o.g.connect(o.out);o.v={};o.set=(k,v)=>{o.v[k]=v;};
  o.tick=db=>{const want=db>o.v.thr?1:db2lin(-o.v.range);if(want!==o.open){o.open=want;o.g.gain.setTargetAtTime(want,ctx.currentTime,want===1?.003:o.v.rel/3000);}};o.gr=()=>o.open===1?0:-o.v.range;return o;},
 eq(){const f=[BQ('lowshelf',100),BQ('peaking',500,1,0),BQ('peaking',3000,1,0),BQ('highshelf',9000)],o={in:G(),out:G(),f};o.in.connect(f[0]);f[0].connect(f[1]);f[1].connect(f[2]);f[2].connect(f[3]);f[3].connect(o.out);
  const m={lf:[0,'frequency'],lg:[0,'gain'],mf:[1,'frequency'],mg:[1,'gain'],mq:[1,'Q'],hf:[2,'frequency'],hg:[2,'gain'],hq:[2,'Q'],tf:[3,'frequency'],tg:[3,'gain']};o.set=(k,v)=>sm(f[m[k][0]][m[k][1]],v);return o;},
 deess(){const o={in:G(),out:G()},lp=[BQ('lowpass',6000,.707),BQ('lowpass',6000,.707)],hp=[BQ('highpass',6000,.707),BQ('highpass',6000,.707)],c=ctx.createDynamicsCompressor();c.attack.value=.001;c.release.value=.06;c.knee.value=6;
  o.in.connect(lp[0]);lp[0].connect(lp[1]);lp[1].connect(o.out);o.in.connect(hp[0]);hp[0].connect(hp[1]);hp[1].connect(c);c.connect(o.out);o.c=c;
  o.set=(k,v)=>{if(k==='freq')[...lp,...hp].forEach(b=>sm(b.frequency,v));if(k==='thr')sm(c.threshold,v);if(k==='amt')sm(c.ratio,v);};o.gr=()=>c.reduction;return o;},
 comp(){const o=wetdry(),c=ctx.createDynamicsCompressor(),mk=G();o.in.connect(c);c.connect(mk);mk.connect(o.wet);o.c=c;
  o.set=(k,v)=>{if(k==='thr')sm(c.threshold,v);if(k==='ratio')sm(c.ratio,v);if(k==='att')sm(c.attack,v/1000);if(k==='rel')sm(c.release,v/1000);if(k==='knee')sm(c.knee,v);if(k==='makeup')sm(mk.gain,db2lin(v));if(k==='dry')sm(o.dry.gain,v/100);if(k==='wet')sm(o.wet.gain,v/100);};o.gr=()=>c.reduction;return o;},
 ott(){const o=wetdry(),two=(t,f)=>{const a=BQ(t,f,.707),b=BQ(t,f,.707);a.connect(b);return [a,b];},l=two('lowpass',120),m1=two('highpass',120),m2=two('lowpass',2500),hh=two('highpass',2500);o.c=[];o.bg=[];
  o.in.connect(l[0]);o.in.connect(m1[0]);m1[1].connect(m2[0]);o.in.connect(hh[0]);[l[1],m2[1],hh[1]].forEach(n=>{const c=ctx.createDynamicsCompressor(),g=G(db2lin(10));c.threshold.value=-36;c.ratio.value=8;c.knee.value=6;c.attack.value=.004;c.release.value=.1;n.connect(c);c.connect(g);g.connect(o.wet);o.c.push(c);o.bg.push(g);});
  o.set=(k,v)=>{if(k==='depth'){sm(o.wet.gain,v/100);sm(o.dry.gain,1-v/100);}if(k==='time')o.c.forEach(c=>sm(c.release,.1*v/100));const i=['low','mid','high'].indexOf(k);if(i>=0)sm(o.bg[i].gain,db2lin(10+v));};o.gr=()=>Math.min(o.c[0].reduction,o.c[1].reduction,o.c[2].reduction);return o;},
 pitch(){const o=wetdry(),s=shifter();o.in.connect(s.in);s.out.connect(o.wet);o.set=(k,v)=>{if(k==='semi')s.semi(v);if(k==='dry')sm(o.dry.gain,v/100);if(k==='wet')sm(o.wet.gain,v/100);};return o;},
 robot(){const o=wetdry(),ring=G(0),osc=ctx.createOscillator(),cd=ctx.createDelay(.1),fb=G(.5),lp=BQ('lowpass',5000,.7),mix=G(.8);osc.type='sine';osc.connect(ring.gain);osc.start();cd.delayTime.value=.009;
  o.in.connect(ring);ring.connect(lp);ring.connect(cd);cd.connect(fb);fb.connect(cd);cd.connect(lp);lp.connect(mix);mix.connect(o.wet);
  o.set=(k,v)=>{if(k==='freq')sm(osc.frequency,v);if(k==='metal')sm(fb.gain,v/100*.9);if(k==='tone')sm(lp.frequency,v);if(k==='dry')sm(o.dry.gain,v/100);if(k==='wet')sm(o.wet.gain,v/100);};return o;},
 devil(){const o=wetdry(),s=shifter(),pre=G(1),ws=ctx.createWaveShaper(),lp=BQ('lowpass',3200,.7),ls=BQ('lowshelf',180,null,5);ws.oversample='4x';ws.curve=tanhCurve(2);
  o.in.connect(s.in);s.out.connect(pre);pre.connect(ws);ws.connect(ls);ls.connect(lp);lp.connect(o.wet);
  o.set=(k,v)=>{if(k==='semi')s.semi(v);if(k==='growl'){ws.curve=tanhCurve(.6+v/100*7);}if(k==='dark')sm(lp.frequency,v);if(k==='dry')sm(o.dry.gain,v/100);if(k==='wet')sm(o.wet.gain,v/100);};return o;},
 chorus(){const o=wetdry(),lfo=ctx.createOscillator(),lfo2=ctx.createOscillator(),mer=ctx.createChannelMerger(2);lfo.start();lfo2.start();o.dg=[];
  [lfo,lfo2].forEach((l,i)=>{const d=ctx.createDelay(.1),dg=G(.003);d.delayTime.value=.014+i*.006;l.connect(dg);dg.connect(d.delayTime);o.in.connect(d);d.connect(mer,0,i);o.dg.push(dg);});mer.connect(o.wet);
  o.set=(k,v)=>{if(k==='rate'){sm(lfo.frequency,v);sm(lfo2.frequency,v*1.13);}if(k==='depth')o.dg.forEach(g=>sm(g.gain,v/100*.006));if(k==='dry')sm(o.dry.gain,v/100);if(k==='wet')sm(o.wet.gain,v/100);};return o;},
 phaser(){const o=wetdry(),lfo=ctx.createOscillator(),lg=G(600),fb=G(.4),ap=[];lfo.start();lfo.connect(lg);let prev=o.in;for(let i=0;i<6;i++){const a=BQ('allpass',900+i*180,.6);lg.connect(a.frequency);prev.connect(a);prev=a;ap.push(a);}prev.connect(fb);fb.connect(ap[0]);prev.connect(o.wet);
  o.set=(k,v)=>{if(k==='rate')sm(lfo.frequency,v);if(k==='depth')sm(lg.gain,v*8);if(k==='fb')sm(fb.gain,v/100*.85);if(k==='dry')sm(o.dry.gain,v/100);if(k==='wet')sm(o.wet.gain,v/100);};return o;},
 delay(){const o=wetdry(),d=ctx.createDelay(1.5),fb=G(.35),lp=BQ('lowpass',4500,.7);o.in.connect(d);d.connect(lp);lp.connect(fb);fb.connect(d);lp.connect(o.wet);
  o.set=(k,v)=>{if(k==='time')sm(d.delayTime,v/1000,.05);if(k==='fb')sm(fb.gain,v/100);if(k==='tone')sm(lp.frequency,v);if(k==='dry')sm(o.dry.gain,v/100);if(k==='wet')sm(o.wet.gain,v/100);};return o;},
 reverb(){const o=wetdry(),pd=ctx.createDelay(.3),cv=ctx.createConvolver(),hp=BQ('highpass',180,.7),lp=BQ('lowpass',6500,.7);o.in.connect(pd);pd.connect(cv);cv.connect(hp);hp.connect(lp);lp.connect(o.wet);let t=0;
  o.set=(k,v)=>{if(k==='decay'){clearTimeout(t);t=setTimeout(()=>{cv.buffer=makeIR(v);},cv.buffer?70:0);}if(k==='pre')sm(pd.delayTime,v/1000);if(k==='locut')sm(hp.frequency,v);if(k==='hicut')sm(lp.frequency,v);if(k==='dry')sm(o.dry.gain,v/100);if(k==='wet')sm(o.wet.gain,v/100);};return o;},
 clip(){const o={in:G(),out:G()},pre=G(),ws=ctx.createWaveShaper(),post=G();ws.oversample='4x';ws.curve=clipCurve(.6);o.in.connect(pre);pre.connect(ws);ws.connect(post);post.connect(o.out);
  o.set=(k,v)=>{if(k==='drive')sm(pre.gain,db2lin(v)*.5);if(k==='ceil')sm(post.gain,db2lin(v));if(k==='soft')ws.curve=clipCurve(v/100);};return o;},
 limit(){const o={in:G(),out:G()},pre=G(),c=ctx.createDynamicsCompressor();c.knee.value=0;c.ratio.value=20;c.attack.value=.001;o.in.connect(pre);pre.connect(c);c.connect(o.out);o.c=c;
  o.set=(k,v)=>{if(k==='gain')sm(pre.gain,db2lin(v));if(k==='ceil')sm(c.threshold,v);if(k==='rel')sm(c.release,v/1000);};o.gr=()=>c.reduction;return o;}};

/* ---------- effect hosts: channels and pads share one effects engine ---------- */
function addFx(s,sid){s.fx={};s.cur=s.cur||'eq';const nm=()=>s.name;
  s.fxon=param(sid+'.fxon','FX power',0,1,1,'',{tog:1,own:nm,hint:'all effects of this channel on or off at once'});s.fxon.cb.push(()=>rechain(s));
  for(const k of FXO){const D=FXD[k],f={k,node:null,p:{}};const fo={own:()=>s.name+' · '+D.n};
    f.p.on=param(sid+'.'+k+'.on','On',0,1,0,'',{tog:1,own:fo.own});f.p.out=param(sid+'.'+k+'.out','Output',-24,12,0,'dB',fo);
    for(const a of D.p){const pp=f.p[a[0]]=param(sid+'.'+k+'.'+a[0],a[1],a[2],a[3],a[4],a[5],{log:a[6],own:fo.own});pp.cb.push(v=>{if(f.node)f.node.set(a[0],v);});}
    f.p.out.cb.push(v=>{if(f.node)sm(f.node.out.gain,db2lin(v));});f.p.on.cb.push(()=>rechain(s));s.fx[k]=f;}}
/* presets: one list per effect, and whole stacks */
const FXP={gate:{Gentle:{thr:-50,range:20,rel:250},Tight:{thr:-38,range:60,rel:90}},
 eq:{'Voice Clarity':{lf:90,lg:-3,mf:350,mg:-2,hf:3200,hg:3,tf:9000,tg:2},'Radio':{lf:120,lg:3,mf:400,mg:-3,hf:3500,hg:4,tf:10000,tg:2},'Warm':{lf:140,lg:3,hf:3000,hg:-1.5,tf:8000,tg:-3},'Telephone':{lf:400,lg:-15,mf:1200,mg:8,mq:1.2,tf:3000,tg:-15},'Bass Cut':{lf:160,lg:-12}},
 deess:{Soft:{freq:6500,thr:-28,amt:4},Strong:{freq:5500,thr:-38,amt:9}},
 comp:{'Voice Level':{thr:-22,ratio:3.5,att:8,rel:160,knee:12,makeup:4},'Podcast':{thr:-28,ratio:5,att:5,rel:120,knee:8,makeup:7},'Squash':{thr:-36,ratio:12,att:1,rel:80,knee:4,makeup:12},'Parallel':{thr:-40,ratio:10,att:2,rel:100,makeup:12,dry:100,wet:45}},
 ott:{Light:{depth:30},Classic:{depth:60},Smash:{depth:100,time:60},'Bright':{depth:55,high:5,low:-2}},
 pitch:{'Chipmunk':{semi:7},'Helium':{semi:12},'Deep':{semi:-4},'Giant':{semi:-9},'Octave Down':{semi:-12}},
 robot:{Classic:{freq:70,metal:55,tone:5000},Dalek:{freq:32,metal:20,tone:3500},'Metal Bot':{freq:140,metal:85,tone:8000}},
 devil:{Demon:{semi:-6,growl:35,dark:3200,dry:15},'Dark Lord':{semi:-10,growl:65,dark:1800,dry:0},'Whisper Beast':{semi:-4,growl:15,dark:5000,dry:30}},
 chorus:{Wide:{rate:.6,depth:45,wet:50},Thick:{rate:1.4,depth:80,wet:75},Slow:{rate:.15,depth:60,wet:45},Ensemble:{rate:.9,depth:95,wet:90}},
 phaser:{'Slow Swirl':{rate:.2,depth:80,fb:55,wet:75},'Jet':{rate:.08,depth:100,fb:80,wet:85},'Wobble':{rate:3,depth:50,fb:30,wet:60}},
 delay:{Slap:{time:110,fb:10,wet:35},Echo:{time:330,fb:35,wet:30},Canyon:{time:620,fb:65,tone:2500,wet:45}},
 reverb:{Room:{decay:.6,pre:5,wet:18},Hall:{decay:2.4,pre:25,wet:25},Cathedral:{decay:5.5,pre:45,hicut:5000,wet:35},Drenched:{decay:6,pre:40,dry:60,wet:80}},
 clip:{Warm:{drive:6,ceil:-1,soft:80},Hard:{drive:14,ceil:-1,soft:15},Crunch:{drive:22,ceil:-3,soft:40}},
 limit:{Safe:{gain:0,ceil:-1,rel:80},Loud:{gain:8,ceil:-1,rel:60},'Very Loud':{gain:14,ceil:-.5,rel:40}}};
const STK={'Clean Voice':{eq:FXP.eq['Voice Clarity'],comp:FXP.comp['Voice Level'],limit:{}},'Radio Host':{gate:{},eq:FXP.eq.Radio,deess:{},comp:FXP.comp.Podcast,limit:{gain:4}},'Telephone':{eq:FXP.eq.Telephone,clip:{drive:10},limit:{}},
 'Dream Drenched':{chorus:FXP.chorus.Wide,delay:{time:420,fb:55,wet:40},reverb:FXP.reverb.Drenched,limit:{}},'Villain':{devil:FXP.devil.Demon,reverb:{decay:3.2,wet:28},limit:{}},'Ensemble':{chorus:{rate:.9,depth:95,wet:90},phaser:{rate:.2,depth:80,fb:55,wet:60},limit:{}},'Big Echo':{delay:FXP.delay.Canyon,reverb:FXP.reverb.Hall,limit:{}},'Robot':{robot:{},limit:{}},'Chipmunk':{pitch:{semi:7},limit:{}},'OTT Loud':{ott:{depth:70},limit:{gain:3}},'All off':{}};
let UFX={},USTK={};try{UFX=JSON.parse(localStorage.getItem('streameowr.fxp')||'{}')||{};USTK=JSON.parse(localStorage.getItem('streameowr.stk')||'{}')||{};}catch(e){}
const saveUP=()=>{try{localStorage.setItem('streameowr.fxp',JSON.stringify(UFX));localStorage.setItem('streameowr.stk',JSON.stringify(USTK));}catch(e){}};
function fxSet(s,k,vals,keepOn){const f=s.fx[k];for(const a of FXD[k].p){const v=vals&&typeof vals[a[0]]==='number'?vals[a[0]]:a[4];f.p[a[0]].set(v);}f.p.out.set(vals&&typeof vals._out==='number'?vals._out:0);if(!keepOn)f.p.on.set(1);}
function fxVals(s,k){const o={};for(const a of FXD[k].p)o[a[0]]=+s.fx[k].p[a[0]].val.toFixed(4);o._out=s.fx[k].p.out.val;return o;}
function stackOf(n){return USTK[n]||STK[n]||{};}
function applyStack(s,st){for(const k of FXO){if(st&&st[k]&&typeof st[k]==='object')fxSet(s,k,st[k]);else s.fx[k].p.on.set(0);}s.fxon.set(1);}
function stackNow(s){const o={};for(const k of FXO)if(s.fx[k].p.on.val)o[k]=fxVals(s,k);return o;}
function fxSnap(s){const o={fxon:s.fxon.val,k:{}};for(const k of FXO)o.k[k]={on:s.fx[k].p.on.val,v:fxVals(s,k)};return o;}
function fxRestore(s,o){for(const k of FXO){fxSet(s,k,o.k[k].v,true);s.fx[k].p.on.set(o.k[k].on);}s.fxon.set(o.fxon);}
/* ---------- channel strips ---------- */
const INS=[],OUTS=[];
const SRC=['Hardware In 1','Hardware In 2','Capture card (Xbox)','App: Discord','App: Music player','App: Web browser','App: OBS / Streamlabs','App: Game','Computer sound (loopback)','Sound pads','Hardware In 3','Hardware In 4'];
const TEST=['Off','Voice','Voice 2','Game','Music','Keys','Dings'];
const DEST=['Hardware Out 1/2 (headphones)','Hardware Out 3/4','Streameowr Out 1/2','Streameowr Out 3/4','Streameowr Out 5/6','Streameowr Out 7/8','Streameowr Out 9/10','Streameowr Out 11/12','Not connected'];
const DIN=[['Mic',0,1],['Game',2,3],['Chat',3,0],['Music',4,4],['Browser',5,0],['Computer',8,0],['SFX',9,0],['Aux',1,0],['In 9',10,0],['In 10',11,0],['In 11',10,0],['In 12',11,0]];
const DOUT=[['Stream Mix',2],['Mic Only',3],['Game Only',4],['SFX Only',5],['Chat Only',6],['Phones',0],['Xbox Send',1],['Record',7],['Out 9',8],['Out 10',8],['Out 11',8],['Out 12',8]];
const DSEND=j=>i=>j===0||j===5||j===7?true:j===1?i===0:j===2?i===1:j===3?i===6:j===4?i===2:j===6?(i===0||i===6):false;
function mkStrip(kind,i){const d=kind==='in'?DIN[i]:DOUT[i];const sid=kind+i;
  const s={kind,i,sid,name:d[0],fx:{},fxOpen:false,cur:'eq',lvl:-120,hold:-120,holdT:0,
    input:G(),trim:G(),lo:BQ('lowshelf',120,null,0),mid:BQ('peaking',1000,.8,0),hi:BQ('highshelf',6000,null,0),cin:G(),cout:G(),fad:G(fad2lin(.75)),mute:G(),an:AN(),anPre:AN(),anPost:AN()};
  s.input.connect(s.trim);s.trim.connect(s.lo);s.lo.connect(s.mid);s.mid.connect(s.hi);s.hi.connect(s.cin);s.cin.connect(s.cout);s.pan=ctx.createStereoPanner();s.cout.connect(s.fad);s.fad.connect(s.pan);s.pan.connect(s.mute);s.mute.connect(s.an);s.cin.connect(s.anPre);s.cout.connect(s.anPost);
  const o={own:own(s)};
  s.p={trim:param(sid+'.trim','GAIN',-24,24,0,'dB',o),hi:param(sid+'.hi','HIGH',-15,15,0,'dB',o),mid:param(sid+'.mid','MID',-15,15,0,'dB',o),lo:param(sid+'.lo','LOW',-15,15,0,'dB',o),
    fad:param(sid+'.fader','Fader',0,1,.75,'',{own:own(s),fmt:fadFmt}),mute:param(sid+'.mute','Mute',0,1,0,'',{tog:1,own:own(s)}),solo:param(sid+'.solo',kind==='in'?'Solo':'Listen',0,1,0,'',{tog:1,own:own(s)})};
  s.p.pan=param(sid+'.pan','Pan',-100,100,0,'',{own:own(s),fmt:v=>Math.abs(v)<.5?'CENTRE':(v<0?'L ':'R ')+Math.abs(v).toFixed(0)});s.p.pan.cb.push(v=>sm(s.pan.pan,v/100));s.p.trim.cb.push(v=>sm(s.trim.gain,db2lin(v)));s.p.hi.cb.push(v=>sm(s.hi.gain,v));s.p.mid.cb.push(v=>sm(s.mid.gain,v));s.p.lo.cb.push(v=>sm(s.lo.gain,v));
  s.p.fad.cb.push(v=>sm(s.fad.gain,fad2lin(v)));s.p.mute.cb.push(updMutes);
  s.p.solo.cb.push(v=>{if(kind==='out'){if(v){OUTS.forEach(x=>{if(x!==s&&x.p.solo.val)x.p.solo.set(0);});setMon(i);}else if(M.src===i&&!OUTS.some(x=>x.p.solo.val)){}}updMutes();});
  addFx(s,sid);
  if(kind==='in'){s.src=d[1];s.test=d[2];s.sends=[];s.sg=[];s.tsrc=null;s.fileBuf=null;}else{s.dest=d[1];s.mon=G(0);s.mute.connect(s.mon);s.mon.connect(M.in);}
  return s;}
function rechain(s){s.cin.disconnect();s.cin.connect(s.anPre);let prev=s.cin;
  for(const k of (s.ord||FXO)){const f=s.fx[k];if(f.node)f.node.out.disconnect();if(!f.p.on.val||!s.fxon.val)continue;
    if(!f.node){f.node=BUILD[k]();for(const a of FXD[k].p)f.node.set(a[0],f.p[a[0]].val);f.node.out.gain.value=db2lin(f.p.out.val);}
    prev.connect(f.node.in);prev=f.node.out;}
  prev.connect(s.cout);if(s.el)s.el.querySelector('.sb.f').classList.toggle('has',FXO.some(k=>s.fx[k].p.on.val));if(s.fxOpen&&s.fxEl&&s.fxEl.isConnected)fxChips(s);}
function updMutes(){const any=INS.some((s,i)=>i<nIn&&s.p.solo.val);INS.forEach((s,i)=>{const off=i>=nIn||s.p.mute.val||(any&&!s.p.solo.val);sm(s.mute.gain,off?0:1,.006);});
  OUTS.forEach((s,i)=>sm(s.mute.gain,i>=nOut||s.p.mute.val?0:1,.006));}
function setMon(j){M.src=j;OUTS.forEach((o,i)=>sm(o.mon.gain,i===j?1:0,.01));OUTS.forEach((o,i)=>{if(o.p.solo.val&&i!==j)o.p.solo.set(0);});selUpd();}
for(let i=0;i<MAXCH;i++)OUTS.push(mkStrip('out',i));
for(let i=0;i<MAXCH;i++){const s=mkStrip('in',i);INS.push(s);for(let j=0;j<MAXCH;j++){const on=i<8&&j<8?DSEND(j)(i):false;s.sends[j]=on;const g=G(on?1:0);s.mute.connect(g);g.connect(OUTS[j].input);s.sg[j]=g;}}
function setSend(i,j,on){INS[i].sends[j]=on;sm(INS[i].sg[j].gain,on?1:0,.01);}

/* ---------- test signals, so every channel can be heard and tuned without any gear ---------- */
const TB={};
function offline(sec,fn){const sr=ctx.sampleRate,oc=new OfflineAudioContext(2,Math.round(sr*sec),sr);fn(oc,sr);return oc.startRendering();}
function noiseBuf(oc,sec){const b=oc.createBuffer(1,Math.round(oc.sampleRate*sec),oc.sampleRate),d=b.getChannelData(0);for(let i=0;i<d.length;i++)d[i]=Math.random()*2-1;return b;}
function voice(f0){return offline(4,(oc)=>{const o=oc.createOscillator(),g=oc.createGain(),f1=oc.createBiquadFilter(),f2=oc.createBiquadFilter(),f3=oc.createBiquadFilter(),mx=oc.createGain();o.type='sawtooth';f1.type=f2.type=f3.type='bandpass';f1.Q.value=6;f2.Q.value=9;f3.Q.value=8;f3.frequency.value=2700;
  o.connect(g);g.connect(f1);g.connect(f2);g.connect(f3);f1.connect(mx);f2.connect(mx);const g3=oc.createGain();g3.gain.value=.35;f3.connect(g3);g3.connect(mx);mx.gain.value=1.5;mx.connect(oc.destination);g.gain.value=0;
  const V=[[730,1090],[270,2290],[570,840],[440,1020],[300,870],[660,1720],[530,1840]];const syl=[.05,.3,.52,.8,1.25,1.5,1.72,2.0,2.5,2.72,2.95,3.3];
  syl.forEach((t,i)=>{const v=V[(i*3+Math.round(f0))%V.length],len=.16+((i*7)%5)*.03,f=f0*(1+.12*Math.sin(i*1.7))*(i%4===3?.88:1);o.frequency.setValueAtTime(f*1.04,t);o.frequency.linearRampToValueAtTime(f*.96,t+len);
    f1.frequency.setValueAtTime(v[0],t);f2.frequency.setValueAtTime(v[1],t);g.gain.setValueAtTime(0,t);g.gain.linearRampToValueAtTime(.5,t+.025);g.gain.setValueAtTime(.5,t+len-.05);g.gain.linearRampToValueAtTime(0,t+len);});
  const nb=noiseBuf(oc,.2);[.22,1.17,1.94,3.22].forEach(t=>{const n=oc.createBufferSource(),hp=oc.createBiquadFilter(),ng=oc.createGain();n.buffer=nb;hp.type='highpass';hp.frequency.value=5500;ng.gain.setValueAtTime(0,t);ng.gain.linearRampToValueAtTime(.28,t+.02);ng.gain.linearRampToValueAtTime(0,t+.11);n.connect(hp);hp.connect(ng);ng.connect(oc.destination);n.start(t);});
  o.start();});}
const GEN={Voice:()=>voice(118),'Voice 2':()=>voice(205),
 Game:()=>offline(4,oc=>{const n=oc.createBufferSource(),lp=oc.createBiquadFilter(),g=oc.createGain();n.buffer=noiseBuf(oc,4);lp.type='lowpass';lp.frequency.value=160;g.gain.value=.9;n.connect(lp);lp.connect(g);g.connect(oc.destination);n.start();
  [.3,.55,.8,2.1,2.3].forEach(t=>{const o=oc.createOscillator(),og=oc.createGain();o.type='square';o.frequency.setValueAtTime(1800,t);o.frequency.exponentialRampToValueAtTime(220,t+.16);og.gain.setValueAtTime(.16,t);og.gain.exponentialRampToValueAtTime(.001,t+.18);o.connect(og);og.connect(oc.destination);o.start(t);o.stop(t+.2);});
  [1.3,3.1].forEach(t=>{const b=oc.createBufferSource(),bl=oc.createBiquadFilter(),bg=oc.createGain();b.buffer=noiseBuf(oc,.9);bl.type='lowpass';bl.frequency.setValueAtTime(2400,t);bl.frequency.exponentialRampToValueAtTime(120,t+.8);bg.gain.setValueAtTime(.7,t);bg.gain.exponentialRampToValueAtTime(.001,t+.85);b.connect(bl);bl.connect(bg);bg.connect(oc.destination);b.start(t);});}),
 Music:()=>offline(4,oc=>{const ch=[[220,261.6,329.6],[174.6,220,261.6],[261.6,329.6,392],[196,246.9,293.7]];const lp=oc.createBiquadFilter();lp.type='lowpass';lp.frequency.value=2600;lp.connect(oc.destination);
  ch.forEach((c,b)=>{c.forEach(f=>{const o=oc.createOscillator(),g=oc.createGain();o.type='sawtooth';o.frequency.value=f;o.detune.value=(Math.random()-.5)*14;g.gain.setValueAtTime(0,b);g.gain.linearRampToValueAtTime(.07,b+.05);g.gain.setValueAtTime(.07,b+.9);g.gain.linearRampToValueAtTime(0,b+1);o.connect(g);g.connect(lp);o.start(b);o.stop(b+1);});
   for(let k=0;k<8;k++){const t=b+k*.125,o=oc.createOscillator(),g=oc.createGain();o.type='triangle';o.frequency.value=c[k%3]*2;g.gain.setValueAtTime(.12,t);g.gain.exponentialRampToValueAtTime(.001,t+.11);o.connect(g);g.connect(oc.destination);o.start(t);o.stop(t+.12);}
   for(let k=0;k<2;k++){const t=b+k*.5,o=oc.createOscillator(),g=oc.createGain();o.frequency.setValueAtTime(150,t);o.frequency.exponentialRampToValueAtTime(45,t+.12);g.gain.setValueAtTime(.6,t);g.gain.exponentialRampToValueAtTime(.001,t+.3);o.connect(g);g.connect(oc.destination);o.start(t);o.stop(t+.32);}});}),
 Keys:()=>offline(4,oc=>{[[0,[261.6,329.6,392,493.9]],[2,[220,261.6,329.6,440]]].forEach(([t,c])=>c.forEach((f,i)=>{const o=oc.createOscillator(),g=oc.createGain();o.frequency.value=f;g.gain.setValueAtTime(0,t+i*.04);g.gain.linearRampToValueAtTime(.14,t+i*.04+.02);g.gain.exponentialRampToValueAtTime(.001,t+1.9);o.connect(g);g.connect(oc.destination);o.start(t);o.stop(t+2);}));}),
 Dings:()=>offline(4,oc=>{[[.4,1318],[.55,1760],[2.6,1568]].forEach(([t,f])=>{const o=oc.createOscillator(),g=oc.createGain();o.frequency.value=f;g.gain.setValueAtTime(.3,t);g.gain.exponentialRampToValueAtTime(.001,t+.7);o.connect(g);g.connect(oc.destination);o.start(t);o.stop(t+.75);});})};
function setTest(s,t){s.test=t;const tok=s.tok=(s.tok||0)+1;if(s.tsrc){try{s.tsrc.stop();}catch(e){}s.tsrc.disconnect();s.tsrc=null;}
  const name=t===-1?'file':TEST[t];if(!t)return;const go=buf=>{if(s.tok!==tok)return;const n=ctx.createBufferSource();n.buffer=buf;n.loop=true;const tg=G(.45);n.connect(tg);tg.connect(s.input);n.start();s.tsrc=n;};
  if(t===-1){if(s.fileBuf)go(s.fileBuf);return;}(TB[name]||(TB[name]=GEN[name]())).then(go);}

/* ---------- sound pads: played like drum pads, each with its own small sound editor ---------- */
const PCOL=['#FF7BB1','#FFD100','#01FCDC','#CD92FE','#FF9000','#6CC9F5','#FF1383','#02EBBA'];
const KEYS=['1','2','3','4','5','6','7','8','Q','W','E','R','T','Y','U','I'];
const MODES={oneshot:'One shot: plays to its end',gate:'Hold: plays only while pressed',loop:'Loop: press again to stop'};
const MSHORT={oneshot:'',gate:'HOLD',loop:'LOOP'};
const VFX={none:'No visual',confetti:'Confetti',flash:'Flash',shake:'Shake',hearts:'Hearts',text:'Big text (pad name)'};
function gen(sec,fn){const sr=ctx.sampleRate,n=Math.round(sr*sec),b=ctx.createBuffer(1,n,sr),d=b.getChannelData(0);for(let i=0;i<n;i++)d[i]=fn(i/sr,i,sec);const f=Math.round(sr*.004);for(let i=0;i<f;i++){d[i]*=i/f;d[n-1-i]*=i/f;}return b;}
const saw=(t,f)=>2*((t*f)%1)-1, sq=(t,f)=>((t*f)%1)<.5?1:-1, TAU=Math.PI*2;
const PGEN={
 'Air Horn':()=>gen(1.2,(t,i,s)=>Math.tanh((saw(t,233)+saw(t,277.2)+saw(t,349.2)+saw(t,466.2)*.6)*.9)*.5*Math.min(1,(s-t)*6)),
 'Alarm':()=>gen(1.6,(t,i,s)=>sq(t,Math.floor(t/.13)%2?660:880)*.28*(t>1.3?(s-t)/.3:1)),
 'Ba Dum Tss':()=>gen(1.3,t=>{let v=0;const hit=(t0,f)=>{const x=t-t0;return x<0?0:Math.sin(TAU*(f*x+40*x*Math.exp(-x*20)))*Math.exp(-x*14);};v+=hit(0,150)*.8+hit(.22,110)*.8;if(t>.5)v+=(Math.random()*2-1)*Math.exp(-(t-.5)*5)*.45;return v;}),
 'Boing':()=>gen(.9,t=>Math.sin(TAU*(180*t+30*Math.sin(TAU*9*t)*Math.exp(-t*3)))*Math.exp(-t*4)*.7),
 'Laser':()=>gen(.35,t=>Math.sin(TAU*(2200*t-2600*t*t))*Math.exp(-t*7)*.6),
 'Bleep':()=>gen(1.5,t=>Math.sin(TAU*1000*t)*.4),
 'Sad Trombone':()=>gen(2.2,t=>{const n=[[0,233],[.45,220],[.9,207.6],[1.35,196]];let f=196,x=t;for(const a of n)if(t>=a[0]){f=a[1];x=t-a[0];}const last=t>=1.35,vib=last?1+.02*Math.sin(TAU*5.5*t):1;const e=last?Math.min(1,(2.2-t)*2.5):Math.exp(-x*2.2);return Math.tanh(saw(t,f*vib*(last?1-.05*(t-1.35):1))*1.4)*.4*e*Math.min(1,x*40);}),
 'Bass Drop':()=>gen(1.8,t=>Math.sin(TAU*(130*t-28*t*t))*Math.min(1,(1.8-t)*2)*.85),
 'Ding':()=>gen(1.1,t=>(Math.sin(TAU*1318.5*t)+Math.sin(TAU*1975.5*t)*.5)*Math.exp(-t*4)*.4),
 'Clap':()=>gen(.5,t=>{let e=0;for(const d of [0,.012,.024,.04])if(t>=d)e=Math.max(e,Math.exp(-(t-d)*(d===.04?16:90)));return (Math.random()*2-1)*e*.6;}),
 'Riser':()=>gen(2,t=>((Math.random()*2-1)*.25+Math.sin(TAU*(200*t+300*t*t))*.3)*Math.pow(t/2,2)),
 'Ta-Da':()=>gen(1.3,t=>{const x=t<.14?t:t-.14,c=t<.14?[392,493.9,587.3]:[523.3,659.3,784];let v=0;for(const f of c)v+=saw(t,f);return Math.tanh(v*.7)*.8*Math.exp(-x*(t<.14?6:2.4));})};
const SNAME={gabber_kick:'Gabber Kick',sparkle:'Sparkle',snare:'Snare',snare_roll:'Snare Roll',fart_1:'Fart 1',fart_2:'Fart 2',fart_3:'Fart 3',fart_4:'Fart 4',fart_5:'Fart 5 (long)',fart_medley:'Fart Medley',laser_1:'Laser 1',laser_2:'Laser 2',space_laser:'Space Laser',wow:'Wow',boom:'Boom',sad_trombone_2:'Sad Trombone 2'};
for(const k in SNAME)PGEN[SNAME[k]]=()=>SBUF[k]||gen(.05,()=>0);
const PADS=[];const PDEF=[['Air Horn','gate','none'],['Alarm','gate','flash'],['Ba Dum Tss','oneshot','none'],['Fart 1','oneshot','shake'],['Sparkle','oneshot','none'],['Bleep','gate','none'],['Sad Trombone','oneshot','none'],['Bass Drop','gate','shake'],['Ding','oneshot','hearts'],['Gabber Kick','oneshot','none'],['Snare Roll','oneshot','none'],['Ta-Da','oneshot','confetti'],['Tape Stop','oneshot','none',{ch:[0,1],lasts:0,end:'cut',fade:1.5,steps:[{kind:'tape',at:0,semi:-12,over:1.5,curve:'slow',stack:'Dream Drenched',fin:0}]}],['Dream Verb','oneshot','none',{ch:[0,2],lasts:0,end:'fade',fade:2,steps:[{kind:'stack',at:0,stack:'Dream Drenched',fin:.4,semi:-12,over:1.5,curve:'slow'}]}],['Game Over','oneshot','none',{ch:[0,1],lasts:5,end:'fade',fade:1.5,steps:[{kind:'tape',at:0,semi:-12,over:2,curve:'slow',stack:'Big Echo',fin:0},{kind:'stack',at:2,stack:'Big Echo',fin:.3,semi:-12,over:1.5,curve:'slow'}]}],['FX Off','oneshot','none',{ch:[0],lasts:0,end:'cut',fade:1.5,steps:[{kind:'bypass',at:0,stack:'All off',fin:0,semi:-12,over:1.5,curve:'lin'}]}]];
const padBus=G(.6);padBus.connect(INS[6].input);
PDEF.forEach((d,i)=>{const pd={i,name:d[0],gen:d[0],mode:d[1],cut:true,choke:false,vfx:d[2],snd:true,col:PCOL[i%8],buf:null,rbuf:null,pk:null,voices:[],looping:false};const o={own:()=>pd.name||'Pad '+(i+1)};
  pd.p=param('pad'+i,'Pad',0,1,0,'',{trig:1,tog:1,own:o.own});pd.p.cb.push(v=>{if(v)padDown(pd);else padUp(pd);});
  pd.q={start:param('pad'+i+'.start','Start',0,1,0,'',{own:o.own,fmt:v=>(v*100).toFixed(1)+' %'}),end:param('pad'+i+'.end','End',0,1,1,'',{own:o.own,fmt:v=>(v*100).toFixed(1)+' %'}),
    fin:param('pad'+i+'.fin','Fade in',0,500,0,'ms',o),fout:param('pad'+i+'.fout','Fade out',0,2000,0,'ms',o),gain:param('pad'+i+'.gain','Level',-24,24,0,'dB',o),semi:param('pad'+i+'.semi','Pitch',-12,12,0,'st',o),rev:param('pad'+i+'.rev','Reverse',0,1,0,'',{tog:1,own:o.own})};
  pd.h={kind:'pad',sid:'pad'+i+'fx',cur:'limit',fxOpen:false,el:null,cin:G(),cout:G(),anPre:AN(),anPost:AN(),get name(){return pd.name||'Pad '+(i+1);}};pd.h.cin.connect(pd.h.cout);pd.h.cin.connect(pd.h.anPre);pd.h.cout.connect(pd.h.anPost);pd.h.cout.connect(padBus);addFx(pd.h,pd.h.sid);pd.act=d[3]?JSON.parse(JSON.stringify(d[3])):{ch:[0],lasts:0,end:'cut',fade:1.5,steps:[]};pd.actOn=false;pd.run=null;if(d[3]){pd.snd=false;pd.gen='';}
  pd.q.start.cb.push(v=>{if(v>pd.q.end.val-.01)pd.q.end.set(Math.min(1,v+.01));});pd.q.end.cb.push(v=>{if(v<pd.q.start.val+.01)pd.q.start.set(Math.max(0,v-.01));});PADS.push(pd);});
const SBUF={};const SKEY=n=>{for(const k in (typeof SNAME==='object'?SNAME:{}))if(SNAME[k]===n)return k;return n.toLowerCase().replace(/[^a-z]+/g,'_');};
if(typeof SMP==='object')for(const k in SMP){const bin=atob(SMP[k]),u=new Uint8Array(bin.length);for(let i=0;i<bin.length;i++)u[i]=bin.charCodeAt(i);ctx.decodeAudioData(u.buffer).then(b=>{SBUF[k]=b;PADS.forEach(pd=>{if(pd.gen&&SKEY(pd.gen)===k){pd.buf=null;pd.rbuf=null;pd.pk=null;}});},()=>{});}
function padBuf(pd){if(!pd.buf&&pd.gen&&PGEN[pd.gen])pd.buf=SBUF[SKEY(pd.gen)]||PGEN[pd.gen]();return pd.buf;}
function padSrc(pd){const b=padBuf(pd);if(!b||!pd.q.rev.val)return b;if(!pd.rbuf){pd.rbuf=ctx.createBuffer(b.numberOfChannels,b.length,b.sampleRate);for(let c=0;c<b.numberOfChannels;c++){const s=b.getChannelData(c),d=pd.rbuf.getChannelData(c),n=b.length;for(let i=0;i<n;i++)d[i]=s[n-1-i];}}return pd.rbuf;}
function padSet(pd,buf,name){padStop(pd);pd.buf=buf;pd.rbuf=null;pd.pk=null;pd.gen='';if(name!=null)pd.name=name;for(const k in pd.q)pd.q[k].set(pd.q[k].def);padDraw(pd);}
function padStop(pd,tc){const t=ctx.currentTime;tc=tc||.004;for(const v of pd.voices){v.g.gain.cancelScheduledValues(t);v.g.gain.setTargetAtTime(0,t,tc);try{v.n.stop(t+tc*7);}catch(e){}}pd.voices=[];pd.looping=false;if(pd.el)pd.el.classList.remove('hit');}
function padStopAll(){PADS.forEach(p=>padStop(p,.008));info('SOUND PADS','STOPPED','all pads cut');}
function padDown(pd,vel){ensureAudio();if(!pd.name&&!pd.buf&&!hasAct(pd)){info('PAD '+(pd.i+1),'EMPTY','drop a sound here, or press ⋯');return;}
  if(pd.vfx!=='none')fireVfx(pd.vfx,pd);if(hasAct(pd)){if(pd.actOn)actStop(pd);else actStart(pd);}if(pd.mode==='loop'&&pd.looping){padStop(pd,.01);return;}
  const buf=pd.snd?padSrc(pd):null;pd.t0=performance.now();
  info('PAD '+(pd.i+1)+' · '+KEYS[pd.i],pd.name.toUpperCase(),hasAct(pd)?(pd.actOn?'ACTION ON · ':'ACTION OFF · ')+pd.act.steps.map(x=>x.kind==='stack'?x.stack:SK[x.kind]).join(' → '):MODES[pd.mode]+(pd.cut?'':' · layers')+(pd.vfx!=='none'?' · '+VFX[pd.vfx]:''));
  if(!buf){pd.el.classList.add('hit');setTimeout(()=>pd.el.classList.remove('hit'),160);return;}
  if(pd.choke)PADS.forEach(o=>{if(o!==pd)padStop(o);});if(pd.cut)padStop(pd);pd.el.classList.add('hit');
  const q=pd.q,D=buf.duration,a=q.start.val,b=Math.max(q.end.val,a+.002),off=(q.rev.val?1-b:a)*D,len=Math.max(.005,(b-a)*D),rate=Math.pow(2,q.semi.val/12),real=len/rate,gl=db2lin(q.gain.val)*(vel==null?1:vel),fin=Math.min(q.fin.val/1000,real),fout=Math.min(q.fout.val/1000,real-fin),t=ctx.currentTime;
  const n=ctx.createBufferSource(),g=G(0);n.buffer=buf;n.playbackRate.value=rate;g.gain.setValueAtTime(fin>0?0:gl,t);if(fin>0)g.gain.linearRampToValueAtTime(gl,t+fin);n.connect(g);g.connect(pd.h.cin);
  if(pd.mode==='loop'){n.loop=true;n.loopStart=off;n.loopEnd=off+len;n.start(t,off);}else{if(fout>0){g.gain.setValueAtTime(gl,t+real-fout);g.gain.linearRampToValueAtTime(0,t+real);}n.start(t,off,len);}
  pd.dur=real;const v={n,g};pd.voices.push(v);pd.looping=n.loop;n.onended=()=>{pd.voices=pd.voices.filter(x=>x!==v);if(!pd.voices.length)pd.el.classList.remove('hit');};}
function padUp(pd){if(pd.mode==='gate'){padStop(pd,.012);if(pd.actOn)actStop(pd);}}
/* pad actions: one press runs timed steps on chosen channels (FX stacks, tape stop, effects on or off), for a set time, then cuts or fades out */
const SK={stack:'FX stack',tape:'Tape stop (pitch drop)',param:'Move one control',bypass:'Effects on / off'},CURV={lin:'Even',slow:'Slow start',fast:'Fast start',pts:'Drawn by hand'},WETK={ott:'depth',pitch:'wet',robot:'wet',devil:'wet',chorus:'wet',phaser:'wet',delay:'wet',reverb:'wet'};let PSTEP=0;
function shape(x,c,pts){if(c==='pts'&&pts&&pts.length>1){if(x<=pts[0][0])return pts[0][1];for(let i=1;i<pts.length;i++)if(x<=pts[i][0]){const a=pts[i-1],b=pts[i];return a[1]+(b[1]-a[1])*(x-a[0])/Math.max(1e-6,b[0]-a[0]);}return pts[pts.length-1][1];}return c==='slow'?Math.pow(x,2.2):c==='fast'?1-Math.pow(1-x,2.2):x;}
const hasAct=pd=>pd.act.steps.length>0;
function actHosts(pd){const hs=pd.act.ch.filter(i=>i<nIn).map(i=>INS[i]);for(const i of (pd.act.outs||[]))if(i<nOut)hs.push(OUTS[i]);if(pd.act.self)hs.push(pd.h);return hs;}
function actFinish(pd){const r=pd.run;if(!r)return;r.hs.forEach((s,i)=>fxRestore(s,r.saved[i]));pd.run=null;r.hs.forEach(s=>{if(s.fxOpen)fxBuild(s);});}
function actStart(pd){if(pd.run)actFinish(pd);const hs=actHosts(pd);pd.actOn=true;pd.el.classList.add('act');pd.run={t0:performance.now(),hs,saved:hs.map(fxSnap),done:pd.act.steps.map(()=>false),ramps:[],ending:false};}
function actStep(pd,st,t){const r=pd.run;for(const s of r.hs){
    if(st.kind==='bypass')s.fxon.set(s.fxon.val?0:1);
    if(st.kind==='tape'){fxSet(s,'pitch',{semi:0,dry:0,wet:100});s.fxon.set(1);r.ramps.push({p:s.fx.pitch.p.semi,from:0,to:st.semi,t0:t,dur:st.over*1000,c:st.curve,pts:st.pts});}
    if(st.kind==='param'&&s.fx[st.fx]&&s.fx[st.fx].p[st.prm]){const f=s.fx[st.fx];f.p.on.set(1);s.fxon.set(1);f.p[st.prm].set(st.from);r.ramps.push({p:f.p[st.prm],from:st.from,to:st.to,t0:t,dur:st.over*1000,c:st.curve,pts:st.pts});}
    if(st.kind==='stack'){const d=stackOf(st.stack);for(const k of FXO){if(!d[k]||typeof d[k]!=='object')continue;fxSet(s,k,d[k]);const w=WETK[k];if(w&&st.fin>0){const p=s.fx[k].p[w],to=p.val;p.set(0);r.ramps.push({p,from:0,to,t0:t,dur:st.fin*1000,c:'lin'});}}s.fxon.set(1);}
    if(s.fxOpen)fxBuild(s);}}
function actStop(pd){const r=pd.run,a=pd.act;pd.actOn=false;pd.el.classList.remove('act');if(!r||r.ending)return;r.ending=true;r.ramps=[];const t=performance.now(),fade=a.end==='fade'?a.fade*1000:160;
  for(const s of r.hs)for(const k of FXO){const f=s.fx[k];if(!f.p.on.val)continue;if(k==='pitch'&&Math.abs(f.p.semi.val)>.01)r.ramps.push({p:f.p.semi,from:f.p.semi.val,to:0,t0:t,dur:Math.min(fade,a.end==='fade'?fade:160),c:'lin'});
    else if(WETK[k]&&a.end==='fade'&&k!=='pitch')r.ramps.push({p:f.p[WETK[k]],from:f.p[WETK[k]].val,to:0,t0:t,dur:fade,c:'lin'});}
  r.endAt=t+(r.ramps.length?Math.max(...r.ramps.map(x=>x.dur)):0);}
function actTick(t){for(const pd of PADS){const r=pd.run;if(!r)continue;const el=(t-r.t0)/1000;
    if(!r.ending){pd.act.steps.forEach((st,i)=>{if(!r.done[i]&&el>=st.at){r.done[i]=true;actStep(pd,st,t);}});if(pd.act.lasts>0&&el>=pd.act.lasts)actStop(pd);}
    r.ramps=r.ramps.filter(q=>{const x=clamp((t-q.t0)/Math.max(1,q.dur),0,1);q.p.set(q.from+(q.to-q.from)*shape(x,q.c,q.pts));return x<1;});
    if(r.ending&&t>=r.endAt)actFinish(pd);}}
function actLen(a){let m=1;for(const s of a.steps)m=Math.max(m,s.at+(s.kind==='tape'||s.kind==='param'?s.over:s.kind==='stack'?Math.max(s.fin,.5):.3));return a.lasts>0?a.lasts:m+.5;}
function loadFile(file,cb){if(!file)return;if(!/^audio\//.test(file.type)&&!/\.(wav|mp3|ogg|flac|m4a|aac)$/i.test(file.name)){toast('That is not a sound file');return;}
  const r=new FileReader();r.onload=()=>ctx.decodeAudioData(r.result).then(b=>cb(b,file.name.replace(/\.[^.]+$/,'').slice(0,18)),()=>toast('Could not read that sound'));r.readAsArrayBuffer(file);}
function dropZone(el,cb){el.addEventListener('dragover',e=>{e.preventDefault();el.classList.add('drop');});el.addEventListener('dragleave',()=>el.classList.remove('drop'));
  el.addEventListener('drop',e=>{e.preventDefault();el.classList.remove('drop');ensureAudio();loadFile(e.dataTransfer.files[0],cb);});}
function padDraw(pd){const e=pd.el;if(!e)return;e.className='pad'+(pd.name?'':' empty');e.style.setProperty('--pc',pd.col);const tag=[hasAct(pd)?'ACTION':'',MSHORT[pd.mode],pd.cut?'':'LAYER',pd.vfx!=='none'?'✦':'',pd.snd||hasAct(pd)?'':'MUTE'].filter(Boolean).join(' · ');
  e.innerHTML=`<i class="led"></i><kbd>${KEYS[pd.i]}</kbd><small>${tag}</small><em class="pe" data-tip="Pad menu: edit and trim the sound, load or replace, rename, mode, visual effect, colour, delete.">⋯</em><span>${esc(pd.name||'drop a sound')}</span><u></u>`;}
function padLoad(pd){fileFor=(b,n)=>{padSet(pd,b,n);toast('Loaded on pad '+(pd.i+1)+': '+n);if(PEDIT&&PEDIT.pd===pd)padEdit(pd);};$('#file').click();}
function padClear(pd){padStop(pd);pd.buf=null;pd.rbuf=null;pd.pk=null;pd.gen='';pd.name='';pd.vfx='none';pd.mode='oneshot';pd.cut=true;pd.choke=false;if(pd.run){actStop(pd);actFinish(pd);}pd.act={ch:[0],lasts:0,end:'cut',fade:1.5,steps:[]};pd.snd=true;applyStack(pd.h,{});for(const k in pd.q)pd.q[k].set(pd.q[k].def);padDraw(pd);}
function buildPads(){const g=$('#padg');PADS.forEach(pd=>{const e=pd.el=h('div','pad',null,g);e.dataset.tip='Play it like a drum pad. Hold pads sound only while pressed, one shots play through, pressing again cuts and restarts. Drop a sound file on it. Right click or ⋯ for the menu.';padDraw(pd);bindCtl(e,pd.p);
  e.addEventListener('pointerdown',ev=>{if(learn)return;if(ev.target.classList.contains('pe')||ev.button===2){ev.preventDefault();ev.stopPropagation();padMenu(pd,ev);return;}if(ev.button)return;e.setPointerCapture(ev.pointerId);padDown(pd);});
  e.addEventListener('pointerup',ev=>{if(!ev.target.classList.contains('pe'))padUp(pd);});e.addEventListener('pointercancel',()=>padUp(pd));
  e.addEventListener('contextmenu',ev=>{ev.preventDefault();ev.stopPropagation();if($('#menu').style.display!=='block')padMenu(pd,ev);});dropZone(e,(b,n)=>{padSet(pd,b,n);toast('Loaded on pad '+(pd.i+1)+': '+n);});});
  $('#padStop').onclick=padStopAll;$('#padDet').onclick=()=>FL.pads?dock('pads'):detach('pads');floatDrag('pads',$('#pads .rowh'));floatUI('pads');}
function padMenu(pd,ev){const has=!!(pd.name||pd.buf);const it=[{ctl:pd.q.gain,host:pd.h},['Edit: sound, effects, action…',()=>padEdit(pd)],['Load or replace sound…',()=>padLoad(pd)],['Pick a built-in sound…',()=>setTimeout(()=>menu(Object.keys(PGEN).sort().map(n=>[n,()=>{padStop(pd);pd.buf=null;pd.rbuf=null;pd.pk=null;pd.gen=n;pd.name=n.slice(0,18);pd.snd=true;for(const k in pd.q)pd.q[k].set(pd.q[k].def);padDraw(pd);toast('Pad '+(pd.i+1)+': '+n);}]),pd.el),0)],['Rename',()=>askText('Pad name',pd.name,v=>{pd.name=v.slice(0,18);padDraw(pd);})],'-',
   ...Object.keys(MODES).map(m=>[(pd.mode===m?'● ':'○ ')+MODES[m],()=>{padStop(pd);pd.mode=m;padDraw(pd);}]),'-',
   [(pd.cut?'● ':'○ ')+'Pressing again cuts and restarts',()=>{pd.cut=true;padDraw(pd);}],[(pd.cut?'○ ':'● ')+'Pressing again layers on top',()=>{pd.cut=false;padDraw(pd);}],[(pd.choke?'✓ ':'   ')+'Cuts all other pads',()=>{pd.choke=!pd.choke;}],[(pd.snd?'✓ ':'   ')+'Plays its sound',()=>{pd.snd=!pd.snd;padDraw(pd);}],'-',
   ...Object.keys(VFX).map(v=>[(pd.vfx===v?'● ':'○ ')+VFX[v],()=>{pd.vfx=v;padDraw(pd);if(v!=='none'&&!videoOn)toast('Open VIDEO to see visual effects');}]),'-',{sw:PCOL,pick:c=>{pd.col=c;padDraw(pd);}},
   ['Picture action…',()=>setTimeout(()=>menu([['','No picture action'],['replay','Save replay'],['screen:soon','Screen: Starting soon'],['screen:brb','Screen: Be right back'],['screen:break','Screen: Break'],['screen:paused','Screen: Paused'],['screen:welcome','Screen: Welcome'],['screen:bye','Screen: Thanks for watching'],['screen:off','All screens off']].map(q=>[((pd.pic||'')===q[0]?'● ':'○ ')+q[1],()=>{pd.pic=q[0];if(q[0]&&!pd.name)pd.name=q[1].replace('Screen: ','').slice(0,18);padDraw(pd);toast('Picture actions work in the installed app');}]),ev))],
   ['MIDI learn this pad',()=>{setLearnMode(true);setLearn(pd.p,pd.el);}],['Delete sound and clear pad',()=>padClear(pd)]];menu(has?it:[it[1],it[2],it[3],it[4],'-',it[it.length-3],it[it.length-2]],ev);}
let fileFor=null;$('#file').addEventListener('change',e=>{const f=e.target.files[0];e.target.value='';if(fileFor)loadFile(f,fileFor);});
/* the pad sound editor */
let PEDIT=null;
function numBox(par,get,set,min,max,fmt,tip){const e=h('div','nb',null,par);e.dataset.tip=tip+' Drag up or down, or use the mouse wheel.';const upd=()=>{e.textContent=fmt(get());};upd();let s=null;
  e.addEventListener('pointerdown',ev=>{e.setPointerCapture(ev.pointerId);s={y:ev.clientY,v:get()};});e.addEventListener('pointermove',ev=>{if(!s)return;set(clamp(Math.round((s.v+(s.y-ev.clientY)/zoom*(max-min)/160)*20)/20,min,max));upd();});
  const up=()=>{s=null;};e.addEventListener('pointerup',up);e.addEventListener('pointercancel',up);e.addEventListener('wheel',ev=>{ev.preventDefault();set(clamp(Math.round((get()-Math.sign(ev.deltaY)*(max-min)/60)*20)/20,min,max));upd();},{passive:false});return e;}
function padActUI(pd,d){const ag=d.querySelector('#ag'),ch=d.querySelector('#ach'),sl=d.querySelector('#asl'),a=pd.act,re=()=>{if(pd.actOn||pd.run){actStop(pd);actFinish(pd);}padDraw(pd);padEdit(pd);};ag.innerHTML='';ch.innerHTML='';sl.innerHTML='';
  const l=h('span',null,'CHANNELS',ch);l.style.cssText='font-size:11px;font-weight:800;letter-spacing:.14em;color:var(--dim);margin-right:6px';INS.slice(0,nIn).forEach((s,i)=>{const b=h('b',a.ch.includes(i)?'on':'',esc(s.name),ch);b.style.cssText='font-size:11.5px;padding:3px 9px;line-height:15px';b.dataset.tip='Click to include or leave out this channel.';b.onclick=()=>{const j=a.ch.indexOf(i);if(j>=0)a.ch.splice(j,1);else a.ch.push(i);b.classList.toggle('on',a.ch.includes(i));};});a.outs=a.outs||[];OUTS.slice(0,nOut).forEach((s,i)=>{const b=h('b',a.outs.includes(i)?'on':'','→ '+esc(s.name),ch);b.style.cssText='font-size:11.5px;padding:3px 9px;line-height:15px';b.dataset.tip='Outputs can get the automation too: click to include or leave out this output.';b.onclick=()=>{if(pd.run){actStop(pd);actFinish(pd);}const j=a.outs.indexOf(i);if(j>=0)a.outs.splice(j,1);else a.outs.push(i);b.classList.toggle('on',a.outs.includes(i));};});
  const kv=(t)=>h('div','kv',t+' ',ag);{const e0=h('div','sel','PICK ONE…',kv('PRESETS'));e0.dataset.tip='Ready made automations: tape stop, drenched in echo with a fade out, ensemble swell and more. Pick one, then change anything you like.';e0.onclick=()=>menu(Object.keys(APRE).map(n=>[n,()=>{const c=JSON.parse(JSON.stringify(APRE[n]));c.ch=a.ch;if(pd.run){actStop(pd);actFinish(pd);}pd.act=c;PSTEP=0;if(!pd.name)pd.name=n.split(',')[0].split('(')[0].trim().slice(0,18);padDraw(pd);padEdit(pd);}]),e0);}numBox(kv('LASTS'),()=>a.lasts,v=>{a.lasts=v;},0,30,v=>v>0?v.toFixed(2)+' s':'until pressed again','How long the action runs. At 0 it stays until you press the pad again (or let go, on a Hold pad).');
  {const es=h('div','sel',null,kv('PAD SOUND'));es.dataset.tip='Whether the sound on this pad goes through the automation too, or stays clean while the automation works on the channels underneath. Example: a clean boom and crash on top, tape stop on voice and game below.';selBox(es,()=>['Stays clean','Gets the automation too'],()=>a.self?1:0,i=>{if(pd.run){actStop(pd);actFinish(pd);}a.self=!!i;});}
  const e2=h('div','sel',null,kv('THEN'));e2.dataset.tip='What happens when it ends: cut back at once, or fade the effects out nicely.';selBox(e2,()=>['Cuts back at once','Fades out'],()=>a.end==='fade'?1:0,i=>{a.end=i?'fade':'cut';re();});
  if(a.end==='fade')numBox(kv('FADE OUT'),()=>a.fade,v=>{a.fade=v;},.1,10,v=>v.toFixed(2)+' s','How long the fade out takes.');
  a.steps.forEach((st,i)=>{const r=h('div','ast',null,sl);r.addEventListener('pointerdown',()=>{PSTEP=i;},true);h('span',null,String(i+1),r);const ks=Object.keys(SK),k=h('div','sel',null,r);k.dataset.tip='What this step does.';selBox(k,()=>ks.map(x=>SK[x]),()=>ks.indexOf(st.kind),x=>{st.kind=ks[x];re();});
    numBox(r,()=>st.at,v=>{st.at=v;},0,30,v=>'at '+v.toFixed(2)+' s','When this step starts, counted from the press.');
    if(st.kind==='stack'){const names=()=>[...Object.keys(STK),...Object.keys(USTK)],e=h('div','sel',null,r);e.dataset.tip='Which chain of effects lands on the channels. It is added on top of what is already running.';selBox(e,names,()=>names().indexOf(st.stack),x=>{st.stack=names()[x];});numBox(r,()=>st.fin,v=>{st.fin=v;},0,10,v=>'fade in '+v.toFixed(2)+' s','How long the effects take to come in.');}
    if(st.kind==='param'){const fk=FXO,e=h('div','sel',null,r);e.dataset.tip='Which effect this step works on. It is switched on when the step starts.';selBox(e,()=>fk.map(k=>FXD[k].n),()=>fk.indexOf(st.fx),x=>{st.fx=fk[x];const a0=FXD[st.fx].p[0];st.prm=a0[0];st.from=a0[4];st.to=a0[3];re();});
      const pl=FXD[st.fx].p,pa=pl.find(a=>a[0]===st.prm)||pl[0],e2=h('div','sel',null,r);e2.dataset.tip='Which control of that effect moves.';selBox(e2,()=>pl.map(a=>a[1]+(a[5]?' ('+a[5]+')':'')),()=>pl.indexOf(pa),x=>{const a1=pl[x];st.prm=a1[0];st.from=a1[4];st.to=a1[3];re();});const pf=INS[0].fx[st.fx].p[pa[0]].fmt;
      numBox(r,()=>st.from,v=>{st.from=v;},pa[2],pa[3],v=>'from '+pf(v),'Where the control starts.');numBox(r,()=>st.to,v=>{st.to=v;},pa[2],pa[3],v=>'to '+pf(v),'Where the control ends up.');numBox(r,()=>st.over,v=>{st.over=v;},.1,20,v=>'over '+v.toFixed(2)+' s','How long the move takes.');const cs=Object.keys(CURV),e3=h('div','sel',null,r);e3.style.flex='.7 1 0';e3.dataset.tip='The shape of the move. Or draw your own on the timeline above.';selBox(e3,()=>cs.map(x=>CURV[x]),()=>cs.indexOf(st.curve),x=>{st.curve=cs[x];if(st.curve==='pts'&&!st.pts)st.pts=[[0,0],[.5,.5],[1,1]];});}
    if(st.kind==='tape'){numBox(r,()=>st.semi,v=>{st.semi=v;},-12,12,v=>'to '+(v>0?'+':'')+v.toFixed(1)+' st','Where the pitch ends up, in semitones.');numBox(r,()=>st.over,v=>{st.over=v;},.1,10,v=>'over '+v.toFixed(2)+' s','How long the pitch takes to get there.');const cs=Object.keys(CURV),e=h('div','sel',null,r);e.dataset.tip='The shape of the fall: even, slow at first then fast, or fast at first then slow.';selBox(e,()=>cs.map(x=>CURV[x]),()=>cs.indexOf(st.curve),x=>{st.curve=cs[x];if(st.curve==='pts'&&!st.pts)st.pts=[[0,0],[.5,.5],[1,1]];});}
    const x=h('div','hb','✕',r);x.dataset.tip='Remove this step.';x.onclick=()=>{a.steps.splice(i,1);re();};});
  if(a.steps.length<4){const b=h('div','hb',a.steps.length?'+ ADD STEP':'+ ADD AN ACTION STEP',sl);b.style.cssText='align-self:flex-start;padding:4px 12px;font-size:11px';b.dataset.tip='Steps run on a timeline after the press: for example a tape stop at 0 s, then an echo stack at 2 s.';b.onclick=()=>{a.steps.push(mkStep({at:a.steps.length?Math.round(actLen({steps:a.steps,lasts:0})*2)/2:0}));PSTEP=a.steps.length-1;re();};}}
function mkStep(o){return Object.assign({kind:'stack',at:0,stack:'Dream Drenched',fin:.3,semi:-12,over:1.5,curve:'slow',fx:'eq',prm:'tg',from:0,to:-15,pts:null},o);}
const APRE={'Tape stop':{lasts:0,end:'cut',fade:1.5,steps:[mkStep({kind:'tape'})]},'Tape stop, then big echo (Game Over)':{lasts:5,end:'fade',fade:1.5,steps:[mkStep({kind:'tape',over:2}),mkStep({at:2,stack:'Big Echo'})]},'Drenched in echo, fades out':{lasts:6,end:'fade',fade:3,steps:[mkStep({stack:'Dream Drenched',fin:.4})]},'Ensemble swell (chorus and phaser)':{lasts:0,end:'fade',fade:2,steps:[mkStep({stack:'Ensemble',fin:1.5})]},'Phaser speeds up':{lasts:0,end:'fade',fade:1,steps:[mkStep({kind:'param',fx:'phaser',prm:'rate',from:.1,to:5,over:4,curve:'slow'})]},'Under water (highs sink away)':{lasts:0,end:'fade',fade:.8,steps:[mkStep({kind:'param',fx:'eq',prm:'tg',from:0,to:-15,over:1.2,curve:'fast'}),mkStep({kind:'param',fx:'eq',prm:'hg',from:0,to:-14,over:1.2,curve:'fast'})]},'Chipmunk rise':{lasts:0,end:'cut',fade:1,steps:[mkStep({kind:'param',fx:'pitch',prm:'semi',from:0,to:12,over:2,curve:'lin'})]},'Robot takeover':{lasts:0,end:'fade',fade:1,steps:[mkStep({stack:'Robot',fin:.6})]},'Villain voice':{lasts:0,end:'cut',fade:1,steps:[mkStep({stack:'Villain',fin:0})]},'Effects off':{lasts:0,end:'cut',fade:1,steps:[mkStep({kind:'bypass'})]}};
function tlLanes(a,H){const n=a.steps.length,sel=clamp(PSTEP,0,n-1),big=n>1?(H-16)*.58:H-16,sm=n>1?((H-16)-big)/(n-1):0;let y=2;return a.steps.map((st,i)=>{const hh=i===sel?big:sm,o={y,h:Math.max(5,hh-2)};y+=hh;return o;});}
const canCurve=st=>st.kind==='tape'||st.kind==='param';
function stepPts(st){return st.curve==='pts'&&st.pts?st.pts:[[0,0],[.25,shape(.25,st.curve)],[.5,shape(.5,st.curve)],[.75,shape(.75,st.curve)],[1,1]];}
function stepName(st){return st.kind==='stack'?st.stack:st.kind==='param'?FXD[st.fx].n+' · '+(FXD[st.fx].p.find(a=>a[0]===st.prm)||[0,st.prm])[1]:SK[st.kind];}
function actDrawTL(pd,g,W,H){scopeBg(g,W,H);const a=pd.act,T=actLen(a),X=t=>6+t/T*(W-12);const cols={stack:'#02EBBA',tape:'#FF7BB1',bypass:'#FFD100',param:'#6CC9F5'};
  for(let s=0;s<=T;s+=T>12?5:1){num(g,s+'s',X(s)+2,H-3,'#6CC9F5');g.fillStyle='rgba(108,201,245,.25)';g.fillRect(X(s),0,1,H);}
  const L=tlLanes(a,H);a.steps.forEach((st,i)=>{const y=L[i].y,hh=L[i].h,x0=X(st.at),ln=canCurve(st)?st.over:st.kind==='stack'?st.fin:0,x1=X(Math.min(T,st.at+ln)),xe=X(T),c=cols[st.kind],sel=i===clamp(PSTEP,0,a.steps.length-1);g.fillStyle=c;g.globalAlpha=sel?.22:.14;g.fillRect(x0,y,xe-x0,hh);g.globalAlpha=1;
    g.beginPath();g.moveTo(x0,y+hh);for(let q=0;q<=40;q++){const xx=x0+(x1-x0)*q/40;g.lineTo(xx,y+hh-shape(q/40,canCurve(st)?st.curve:'lin',st.pts)*hh);}g.lineTo(xe,y);glow(g,c,sel?2:1.3,sel?8:4);
    if(sel&&canCurve(st)){for(const p of stepPts(st)){g.fillStyle=st.curve==='pts'?'#fff':c;g.beginPath();g.arc(x0+(x1-x0)*p[0],y+hh-p[1]*hh,st.curve==='pts'?4:2.5,0,7);g.fill();}lab(g,'CLICK THE LINE: ADD A DOT · DRAG · DOUBLE CLICK: REMOVE',W-250,y+hh-5,'#FFA600',9);}
    lab(g,(i+1)+' · '+stepName(st).toUpperCase(),x0+5,y+(hh>26?12:hh/2+3),'#fff',9);if(sel){g.strokeStyle='#fff';g.globalAlpha=.5;g.strokeRect(x0+.5,y+.5,xe-x0-1,hh-1);g.globalAlpha=1;}});
  if(a.lasts>0){g.fillStyle='#FF1383';g.fillRect(X(a.lasts)-1,0,2,H);}if(pd.run&&!pd.run.ending){g.fillStyle='#fff';g.fillRect(X(Math.min(T,(performance.now()-pd.run.t0)/1000)),0,1.5,H);}
  if(!a.steps.length)lab(g,'NO AUTOMATION YET · ADD A STEP BELOW, OR PICK A PRESET',W/2-130,H/2+3,'#6CC9F5',11);}
function tlEdit(pd,cv,W,H){let drag=null;const where=e=>{const r=cv.getBoundingClientRect(),px=(e.clientX-r.left)/zoom,py=(e.clientY-r.top)/zoom,a=pd.act,T=actLen(a),L=tlLanes(a,H);let li=L.findIndex(l=>py>=l.y&&py<=l.y+l.h+2);return{px,py,a,T,L,li};};
  const frac=(w,st)=>{const l=w.L[clamp(PSTEP,0,w.a.steps.length-1)],x0=6+st.at/w.T*(W-12),x1=6+Math.min(w.T,st.at+st.over)/w.T*(W-12);return[clamp((w.px-x0)/Math.max(1,x1-x0),0,1),clamp(1-(w.py-l.y)/l.h,0,1),x1-x0,l.h];};
  cv.addEventListener('pointerdown',e=>{const w=where(e);if(w.li<0)return;if(w.li!==PSTEP){PSTEP=w.li;return;}const st=w.a.steps[w.li];if(!canCurve(st))return;if(st.curve!=='pts'){st.pts=stepPts(st).map(p=>p.slice());st.curve='pts';selUpd();}
    const [fx,fy,wx,wy]=frac(w,st);let k=st.pts.findIndex(p=>Math.hypot((p[0]-fx)*wx,(p[1]-fy)*wy)<9);if(k<0){if(st.pts.length>=12||fx<=0||fx>=1)return;st.pts.push([fx,fy]);st.pts.sort((p,q)=>p[0]-q[0]);k=st.pts.findIndex(p=>p[0]===fx);}drag={st,k};cv.setPointerCapture(e.pointerId);});
  cv.addEventListener('pointermove',e=>{if(!drag)return;const w=where(e),[fx,fy]=frac(w,drag.st),P=drag.st.pts,k=drag.k;P[k][1]=fy;if(k>0&&k<P.length-1)P[k][0]=clamp(fx,P[k-1][0]+.01,P[k+1][0]-.01);});
  const up=()=>{drag=null;};cv.addEventListener('pointerup',up);cv.addEventListener('pointercancel',up);
  cv.addEventListener('dblclick',e=>{const w=where(e),st=w.a.steps[PSTEP];if(!st||!canCurve(st)||st.curve!=='pts')return;const [fx,fy,wx,wy]=frac(w,st),k=st.pts.findIndex(p=>Math.hypot((p[0]-fx)*wx,(p[1]-fy)*wy)<9);if(k>0&&k<st.pts.length-1)st.pts.splice(k,1);});}
function padPeaks(pd){const b=padBuf(pd);if(!b)return null;if(pd.pk)return pd.pk;const N=720,d=b.getChannelData(0),st=d.length/N,pk=new Float32Array(N*2);for(let x=0;x<N;x++){let lo=1,hi=-1;const a=Math.floor(x*st),e=Math.min(d.length,Math.floor((x+1)*st)+1),step=Math.max(1,Math.floor((e-a)/200));for(let i=a;i<e;i+=step){const v=d[i];if(v<lo)lo=v;if(v>hi)hi=v;}pk[x*2]=lo;pk[x*2+1]=hi;}return pd.pk=pk;}
function padEdit(pd){const d=dlg(`<h2>PAD ${pd.i+1} · ${esc(pd.name||'EMPTY')}</h2><div style="display:flex;gap:16px"><div style="flex:1;min-width:0"><canvas id="pw"></canvas><div class="g2" id="pg"></div>
  <div class="g2"><div class="kv">WHEN PRESSED <div class="sel" id="e1"></div></div><div class="kv">PRESSED AGAIN <div class="sel" id="e2"></div></div><div class="kv">OTHER PADS <div class="sel" id="e3"></div></div><div class="kv">VISUAL EFFECT <div class="sel" id="e4"></div></div></div>
  <div class="bar"><div class="hb go" id="b1">▶ PLAY</div><div class="hb" id="b2">■ STOP</div><div class="hb" id="b3">LOAD OR REPLACE…</div><div class="hb" id="b4">RENAME</div><div class="hb" id="b5">NORMALIZE</div><div class="hb" id="b6">REVERSE</div><div class="hb" id="b7">RESET EDITS</div><div class="hb" id="b8">DELETE SOUND</div><div class="hb" id="b9">CLEAR WHOLE PAD</div><div class="hb" id="b10">CUT</div><div class="hb" id="b11">COPY</div><div class="hb" id="b12">PASTE</div><div class="hb" id="b13">CROP</div></div>
  <div class="bar"><div class="sw" id="esw"><span style="font-size:12px;letter-spacing:.14em;font-weight:800;color:var(--dim)">COLOUR</span></div></div>
  <h2 style="font-size:14px;margin:12px 0 4px">ACTION · QUICK AUTOMATION ON ONE PRESS</h2><canvas id="atl"></canvas><div class="chips" id="ach" style="margin-top:6px"></div><div class="g2" id="ag" style="grid-template-columns:1fr 1fr 1fr;margin-top:4px"></div><div id="asl" style="display:flex;flex-direction:column;gap:4px;margin-top:6px"></div></div><div class="fxp" id="pfx" style="align-self:flex-start;height:398px"></div></div>`,1190);
  pd.h.fxEl=d.querySelector('#pfx');pd.h.fxOpen=true;fxBuild(pd.h);padActUI(pd,d);[...d.querySelectorAll('h2')].pop().dataset.tip='An action is a quick, DAW-like automation that one pad press fires: effects come in, controls move along curves you draw, on the channels you choose, for as long as you set, then it cuts or fades back to how things were.';const tlc=d.querySelector('#atl');tlc.dataset.tip='The automation on a timeline. Each bar is a step. Click a bar to select it, then click its line to add dots and drag them to draw your own curve. The pink line is where it ends, the white line shows it running.';const tlg=sizeCanvas(tlc,814,112);tlEdit(pd,tlc,814,112);
  const q=pd.q,pg=d.querySelector('#pg');[['start','START'],['end','END'],['fin','FADE IN'],['fout','FADE OUT'],['gain','LEVEL'],['semi','PITCH']].forEach(a=>hslider(q[a[0]],pg,a[1]));
  const tips={e1:'One shot plays to its end. Hold plays only while the pad is pressed, like finger drumming. Loop keeps going until pressed again.',e2:'Cut: pressing again stops the sound and restarts it. Layer: every press adds another copy on top.',e3:'Choose whether this pad silences every other pad when it starts.',e4:'A visual effect fired on the program picture together with the sound.'};for(const k in tips)d.querySelector('#'+k).dataset.tip=tips[k];
  const mk=Object.keys(MODES),vk=Object.keys(VFX);selBox(d.querySelector('#e1'),()=>mk.map(m=>MODES[m]),()=>mk.indexOf(pd.mode),i=>{padStop(pd);pd.mode=mk[i];padDraw(pd);});
  selBox(d.querySelector('#e2'),()=>['Cuts itself and restarts','Layers on top'],()=>pd.cut?0:1,i=>{pd.cut=!i;padDraw(pd);});selBox(d.querySelector('#e3'),()=>['Keep playing','Get cut by this pad'],()=>pd.choke?1:0,i=>{pd.choke=!!i;});
  selBox(d.querySelector('#e4'),()=>vk.map(v=>VFX[v]),()=>vk.indexOf(pd.vfx),i=>{pd.vfx=vk[i];padDraw(pd);});
  const B=(id,tip,fn)=>{const b=d.querySelector('#'+id);b.dataset.tip=tip;b.onclick=fn;return b;};
  B('b1','Plays the pad with the current edits.',()=>padDown(pd));B('b2','Stops it.',()=>padStop(pd,.01));B('b3','Pick a sound file from your computer for this pad.',()=>padLoad(pd));B('b4','Change the name on the pad.',()=>askText('Pad name',pd.name,v=>{pd.name=v.slice(0,18);padDraw(pd);padEdit(pd);}));
  B('b5','Sets the level so the loudest point of the kept part sits at -1 dB.',()=>{const b=padBuf(pd);if(!b)return;const x=b.getChannelData(0),a=Math.floor(q.start.val*x.length),e=Math.floor(q.end.val*x.length);let m=0;for(let i=a;i<e;i++){const v=Math.abs(x[i]);if(v>m)m=v;}if(m>0)q.gain.set(-1-lin2db(m),true);});
  toggle(q.rev,B('b6','Plays the sound backwards.',()=>{}));q.rev.cb.length=0;q.rev.cb.push(()=>{padStop(pd);});
  B('b7','Puts trim, fades, level and pitch back to normal.',()=>{for(const k in q)q[k].set(q[k].def);});B('b8','Removes only the sound. The name, the effects and the automation stay, and this window stays open so you can load another sound or set up an action.',()=>{padStop(pd);pd.buf=null;pd.rbuf=null;pd.pk=null;pd.gen='';for(const k of ['start','end','fin','fout','rev'])q[k].set(q[k].def);padDraw(pd);padEdit(pd);});{const seg=()=>{const b=padBuf(pd);if(!b)return null;const n=b.length,a=Math.floor(q.start.val*n),e=Math.max(a+1,Math.floor(q.end.val*n));return{b,n,a,e};};
   const put=(parts,ch,sr)=>{const len=parts.reduce((t,x)=>t+x[2]-x[1],0);if(len<8){toast('Nothing would be left');return;}const nb=ctx.createBuffer(ch,len,sr);for(let c=0;c<ch;c++){const d0=nb.getChannelData(c);let o=0;for(const [src,x,y] of parts){d0.set(src.getChannelData(Math.min(c,src.numberOfChannels-1)).subarray(x,y),o);o+=y-x;}}padStop(pd);pd.buf=nb;pd.rbuf=null;pd.pk=null;pd.gen='';q.start.set(0);q.end.set(1);padEdit(pd);};
   const grab=g=>{const c=ctx.createBuffer(g.b.numberOfChannels,g.e-g.a,g.b.sampleRate);for(let k=0;k<c.numberOfChannels;k++)c.getChannelData(k).set(g.b.getChannelData(k).subarray(g.a,g.e));window.PCLIP=c;};
   B('b10','Cut: removes the part between the start and end lines and keeps it for PASTE.',()=>{const g=seg();if(!g)return;grab(g);put([[g.b,0,g.a],[g.b,g.e,g.n]],g.b.numberOfChannels,g.b.sampleRate);});
   B('b11','Copy: keeps the part between the start and end lines for PASTE, on this pad or another one.',()=>{const g=seg();if(!g)return;grab(g);toast('Copied '+((g.e-g.a)/g.b.sampleRate).toFixed(2)+' s');});
   B('b12','Paste: puts the copied part in at the start line. On an empty pad it becomes the sound.',()=>{const c=window.PCLIP;if(!c){toast('Nothing copied yet');return;}const g=seg();if(!g){padStop(pd);pd.buf=c;pd.rbuf=null;pd.pk=null;pd.gen='';if(!pd.name)pd.name='Pasted';padDraw(pd);padEdit(pd);return;}put([[g.b,0,g.a],[c,0,c.length],[g.b,g.a,g.n]],Math.max(g.b.numberOfChannels,c.numberOfChannels),g.b.sampleRate);});
   B('b13','Crop: keeps only the part between the start and end lines.',()=>{const g=seg();if(g)put([[g.b,g.a,g.e]],g.b.numberOfChannels,g.b.sampleRate);});}
  B('b9','Empties everything on this pad: sound, name, effects and automation. This window stays open.',()=>{padClear(pd);padEdit(pd);});
  const sw=d.querySelector('#esw');PCOL.forEach(c=>{const i=h('i',c===pd.col?'on':'',null,sw);i.style.background=c;i.onclick=()=>{pd.col=c;padDraw(pd);sw.querySelectorAll('i').forEach(x=>x.classList.toggle('on',x===i));};});
  const cv=d.querySelector('#pw'),g=sizeCanvas(cv,814,170);cv.dataset.tip='The sound. Drag the green line to set where it starts and the pink line to set where it ends. The yellow lines are the fades.';let drag=null;const X=e=>clamp((e.clientX-cv.getBoundingClientRect().left)/zoom/814,0,1);
  cv.addEventListener('pointerdown',e=>{const x=X(e);drag=Math.abs(x-q.start.val)<=Math.abs(x-q.end.val)?q.start:q.end;cv.setPointerCapture(e.pointerId);drag.set(x,true);});cv.addEventListener('pointermove',e=>{if(drag)drag.set(X(e),true);});const up=()=>{drag=null;};cv.addEventListener('pointerup',up);cv.addEventListener('pointercancel',up);
  PEDIT={pd,draw(){actDrawTL(pd,tlg,814,112);const W=814,H=170,M=H/2;scopeBg(g,W,H);const pk=padPeaks(pd),a=q.start.val,b=q.end.val,rev=q.rev.val;if(!pk){g.fillStyle='#6CC9F5';g.font='800 16px "Barlow Condensed", sans-serif';g.fillText('EMPTY PAD · LOAD A SOUND OR DROP ONE ON THE PAD',200,M+5);return;}
    const amp=db2lin(q.gain.val);g.beginPath();for(let x=0;x<W;x++){const i=Math.min(719,Math.floor((rev?W-1-x:x)/W*720));g.moveTo(x+.5,M-clamp(pk[i*2+1]*amp,-1,1)*(M-10));g.lineTo(x+.5,M-clamp(pk[i*2]*amp,-1,1)*(M-10)+.6);}glow(g,'#5ff0d0',1,5);
    g.fillStyle='rgba(2,5,5,.72)';g.fillRect(0,0,a*W,H);g.fillRect(b*W,0,W-b*W,H);const b0=padBuf(pd),len=(b-a)*b0.duration,fi=Math.min(q.fin.val/1000,len)/b0.duration*W,fo=Math.min(q.fout.val/1000,len)/b0.duration*W;
    g.strokeStyle='#FFD100';g.lineWidth=1.5;g.beginPath();g.moveTo(a*W,H-6);g.lineTo(a*W+fi,8);g.lineTo(b*W-fo,8);g.lineTo(b*W,H-6);g.stroke();
    for(const [v,c,t] of [[a,'#02EBBA','START'],[b,'#FF1383','END']]){g.fillStyle=c;g.fillRect(v*W-1,0,2,H);g.font='800 10px "Barlow Condensed", sans-serif';g.fillText(t,v===a?v*W+5:v*W-26,H-8);}
    if(pd.voices.length&&pd.dur){const ph=((performance.now()-pd.t0)/1000/pd.dur)%1;g.fillStyle='#fff';g.fillRect((a+(b-a)*ph)*W,0,1.5,H);}
    g.font='700 10px "JetBrains Mono", monospace';g.fillStyle='#FFA600';g.fillText((len/Math.pow(2,q.semi.val/12)).toFixed(2)+' s kept of '+b0.duration.toFixed(2)+' s',8,14);}};}

/* ---------- menus, dropdowns, tips, dialogs ---------- */
function dpos(e){const r=WIN.getBoundingClientRect();return{x:(e.clientX-r.left)/zoom,y:(e.clientY-r.top)/zoom};}
let MENUM=null;function menu(items,at){const m=$('#menu');m.innerHTML='';MENUM=null;items.forEach(it=>{if(it==='-'){h('hr',null,null,m);return;}if(it.ctl){const w=h('div','mctl',null,m);hslider(it.ctl,w,'LEVEL').dataset.tip='Pad level, up to +24 dB. Add the Clipper or Limiter in the pad effects to push it hard without clipping.';const c=h('canvas',null,null,w);MENUM={g:sizeCanvas(c,250,12),host:it.host,l:-120};return;}if(it.sw){const d=h('div','sw',null,m);it.sw.forEach(c=>{const i=h('i',null,null,d);i.style.background=c;i.onclick=()=>{it.pick(c);closeMenu();};});return;}
   const b=h('b',it[2]?'on':null,esc(it[0]),m);b.onclick=()=>{closeMenu();it[1]();};});
  m.style.display='block';let x,y;if(at.clientX!=null){const p=dpos(at);x=p.x;y=p.y;}else{const r=at.getBoundingClientRect(),w=WIN.getBoundingClientRect();x=(r.left-w.left)/zoom;y=(r.bottom-w.top)/zoom+2;m.style.minWidth=Math.max(170,r.width/zoom)+'px';}
  const W=WIN.offsetWidth,H=WIN.offsetHeight;x=Math.min(x,W-m.offsetWidth-40);y=Math.min(y,H-m.offsetHeight-8);m.style.left=Math.max(34,x)+'px';m.style.top=Math.max(4,y)+'px';}
function closeMenu(){const m=$('#menu');m.style.display='none';m.style.minWidth='';MENUM=null;}
document.addEventListener('pointerdown',e=>{if(!e.target.closest('#menu'))closeMenu();},true);
const SELS=[];function selBox(el,opts,get,pick){el.upd=()=>{const o=opts();el.textContent=o[get()]!=null?o[get()]:'';};el.addEventListener('click',()=>{if(learn)return;menu(opts().map((t,i)=>[t,()=>{pick(i);selUpd();},i===get()]),el);});SELS.push(el);el.upd();return el;}
function selUpd(){for(let i=SELS.length-1;i>=0;i--){if(SELS[i].isConnected)SELS[i].upd();else if(SELS.length>60)SELS.splice(i,1);}}
let tipT=0;document.addEventListener('pointerover',e=>{const t=e.target.closest('[data-tip]');clearTimeout(tipT);$('#tip').style.display='none';if(!t||!SET.tips||e.pointerType==='touch')return;
  tipT=setTimeout(()=>{const T=$('#tip');T.textContent=t.dataset.tip;T.style.display='block';const r=t.getBoundingClientRect(),w=WIN.getBoundingClientRect();let x=(r.left-w.left)/zoom,y=(r.bottom-w.top)/zoom+6;
   x=clamp(x,36,WIN.offsetWidth-T.offsetWidth-36);if(y+T.offsetHeight>WIN.offsetHeight-6)y=(r.top-w.top)/zoom-T.offsetHeight-6;T.style.left=x+'px';T.style.top=y+'px';},800);});
document.addEventListener('pointerdown',()=>{clearTimeout(tipT);$('#tip').style.display='none';},true);
function endEdit(){if(PEDIT){PEDIT.pd.h.fxOpen=false;PEDIT.pd.h.fg=null;}PEDIT=null;}
function dlg(html,w){endEdit();$('#dlg').style.width=(w||640)+'px';$('#dlg').innerHTML='<span class="x">✕</span>'+html;$('#ov').style.display='flex';$('#dlg .x').onclick=closeDlg;return $('#dlg');}
function closeDlg(){$('#ov').style.display='none';endEdit();}
$('#ov').addEventListener('pointerdown',e=>{if(e.target.id==='ov')closeDlg();});
function askText(title,val,ok){const d=dlg(`<h2>${esc(title)}</h2><input type="text" id="at" maxlength="40"><div class="bar"><div class="hb go" id="aok">OK</div><div class="hb" id="ano">CANCEL</div></div>`);const i=d.querySelector('#at');i.value=val||'';i.focus();i.select();
  const go=()=>{closeDlg();ok(i.value.trim());};d.querySelector('#aok').onclick=go;d.querySelector('#ano').onclick=closeDlg;i.onkeydown=e=>{if(e.key==='Enter')go();e.stopPropagation();};}

/* ---------- build the strips ---------- */
const KCOL={trim:'#FFD100',hi:'#6CC9F5',mid:'#A43DFF',lo:'#FF1383'};
function buildStrip(s,par){const e=s.el=h('div','strip',null,par);
  knob(s.p.trim,KCOL.trim,e,false,'Gain: sets how hot the signal comes in. Double click for 0 dB.');knob(s.p.hi,KCOL.hi,e,false,'High: air and sparkle.');knob(s.p.mid,KCOL.mid,e,false,'Mid: body and presence.');knob(s.p.lo,KCOL.lo,e,false,'Low: bass and weight.');
  const nm=h('div','nm',esc(s.name),e);nm.dataset.tip='Double click to rename.';nm.addEventListener('dblclick',()=>{const i=document.createElement('input');i.value=s.name;i.maxLength=14;nm.textContent='';nm.appendChild(i);i.focus();i.select();
    const done=()=>{s.name=i.value.trim()||s.name;nm.textContent=s.name;rtBuild();selUpd();};i.onblur=done;i.onkeydown=ev=>{ev.stopPropagation();if(ev.key==='Enter')i.blur();};});s.nm=nm;
  {const hr=hslider(s.p.pan,e,'');hr.dataset.tip='Pan: L is left, C is the centre, R is right. Double click for the centre.';h('div','pl','<span>L</span><span>C</span><span>R</span>',hr.querySelector('.hsl'));}
  const fz=h('div','fz',null,e);fader(s.p.fad,fz,'Level. Double click for 0 dB. Hold Shift for fine moves.');const c=s.cv=h('canvas','mt',null,fz);c.dataset.tip='Level after the fader, in dB. Blue is safe, purple is hot, pink is clipping.';
  const bt=h('div','bt',null,fz);toggle(s.p.mute,h('div','sb m','M',bt)).dataset.tip='Mute';toggle(s.p.solo,h('div','sb s','S',bt)).dataset.tip=s.kind==='in'?'Solo: hear only this input.':'Listen: put this output on the master.';
  const fb=h('div','sb f','FX',bt);fb.dataset.tip='Opens the effects of this channel right beside it.';fb.addEventListener('click',()=>{if(learn)return;openFx(s,!s.fxOpen);});
  toggle(s.fxon,h('div','sb p','⏻',bt)).dataset.tip='FX power: every effect of this channel on or off in one click. MIDI learnable.';
  if(s.kind==='in')dropZone(e,(b,n)=>{s.fileBuf=b;setTest(s,-1);toast(s.name+' now plays '+n);rtBuild();});}
function sizeCanvas(c,w,hh){c.style.width=w+'px';c.style.height=hh+'px';c.width=w*2;c.height=hh*2;const g=c.getContext('2d');g.setTransform(2,0,0,2,0,0);return g;}
const MY=(db,H)=>4+(1-(clamp(db,-60,6)+60)/66)*(H-8);
function drawMeter(g,x,w,H,lvl,hold){g.fillStyle='#000';g.fillRect(x,2,w,H-4);const y=MY(lvl,H),y12=MY(-12,H),y0=MY(0,H),b=H-4;
  if(lvl>-60){g.fillStyle='#6CC9F5';g.fillRect(x,Math.max(y,y12),w,b-Math.max(y,y12));if(y<y12){g.fillStyle='#A43DFF';g.fillRect(x,Math.max(y,y0),w,y12-Math.max(y,y0));}if(y<y0){g.fillStyle='#FF1383';g.fillRect(x,y,w,y0-y);}}
  g.fillStyle='rgba(0,0,0,.6)';for(let yy=3;yy<H-2;yy+=3)g.fillRect(x,yy,w,1);
  if(hold>-60){g.fillStyle=hold>=0?'#FF1383':hold>-12?'#A43DFF':'#6CC9F5';g.fillRect(x,MY(hold,H)-1,w,1.5);}}
function meterScale(g,x,H,list){g.font='600 7.5px "JetBrains Mono", monospace';g.textBaseline='middle';for(const d of list){const y=MY(d,H);g.fillStyle=d>=0?'#FF7BB1':d>=-12?'#CD92FE':'#6CC9F5';g.fillText(d===0?'0':String(d),x+3,y);g.fillRect(x,y-.5,2,1);}}
function buildRows(){for(const [arr,par,n] of [[INS,$('#sIn'),nIn],[OUTS,$('#sOut'),nOut]]){par.innerHTML='';arr.forEach((s,i)=>{s.els=null;if(i<n){if(!s.el)buildStrip(s,par);else par.appendChild(s.el);if(s.fxOpen)par.appendChild(s.fxEl);}else if(s.fxOpen)openFx(s,false,true);});}
  $('#nIn').textContent=nIn;$('#nOut').textContent=nOut;$('#sIn').classList.toggle('tight',nIn>9);$('#sOut').classList.toggle('tight',nOut>9);layout();updMutes();INS.forEach((s,i)=>{if(i>=nIn&&s.tsrc)setTest(s,0);});rtBuild();}
function refit(){for(const s of [...INS,...OUTS]){if(!s.el||!s.el.isConnected)continue;const H=s.cv.parentNode.offsetHeight;if(H>0){s.g=sizeCanvas(s.cv,27,H);s.H=H;}for(const k in s.p)s.p[k].els.forEach(e=>e.upd());}mp.fad.els.forEach(e=>e.upd());}
document.addEventListener('click',e=>{const c=e.target.closest('[data-cnt]');if(!c)return;const k=c.dataset.cnt;if(k==='in+'&&nIn<MAXCH)nIn++;if(k==='in-'&&nIn>2)nIn--;if(k==='out+'&&nOut<MAXCH)nOut++;if(k==='out-'&&nOut>2)nOut--;
  if(M.src>=nOut)setMon(0);buildRows();info(k[0]==='i'?'INPUT CHANNELS':'OUTPUT CHANNELS',String(k[0]==='i'?nIn:nOut),'2 to '+MAXCH+' per row');});

/* ---------- the effects view that opens to the right of a channel ---------- */
function openFx(s,on,quiet){for(const x of [...INS,...OUTS])if(x!==s&&x.kind===s.kind&&x.fxOpen)openFx(x,false,true);
  s.fxOpen=on;s.el&&s.el.classList.toggle('open',on);s.el&&s.el.querySelector('.sb.f').classList.toggle('on',on);
  if(!on){if(s.fxEl){s.fxEl.remove();}if(!quiet)layout();return;}
  if(!s.fxEl){s.fxEl=h('div','fxp');}s.el.after(s.fxEl);fxBuild(s);layout();info(s.name.toUpperCase(),'EFFECTS',FXD[s.cur].n);}
function fxChips(s){const c=s.fxEl.querySelector('.chips');c.innerHTML='';FXO.forEach(k=>{const b=h('b',(s.fx[k].p.on.val?'on ':'')+(k===s.cur?'cur':''),FXD[k].n.replace('Evil Devil Voice','Devil').replace('Soft Clipper','Clip').replace('De-Esser','DeEss').replace('Limiter','Limit').replace('Noise Gate','Gate').replace('Equalizer','EQ').replace('Compressor','Comp').replace('Voice Pitch','Pitch').replace('Robot Voice','Robot'),c);
   b.dataset.tip=FXD[k].n+': click to show it, click again to switch it on or off. Right click to move it earlier or later in the chain.';b.onclick=()=>{if(s.cur===k)s.fx[k].p.on.set(s.fx[k].p.on.val?0:1,true);else{s.cur=k;fxBuild(s);}};
   b.addEventListener('contextmenu',ev=>{ev.preventDefault();ev.stopPropagation();const mv=d=>{const o=(s.ord||FXO).slice(),i=o.indexOf(k),j=clamp(i+d,0,o.length-1);[o[i],o[j]]=[o[j],o[i]];s.ord=o;rechain(s);toast('Chain: '+(o.filter(x=>s.fx[x].p.on.val).map(x=>FXD[x].n).join(' → ')||'nothing switched on'));};menu([['Move earlier in the chain',()=>mv(-1)],['Move later in the chain',()=>mv(1)],['Back to the usual order',()=>{s.ord=null;rechain(s);toast('Usual order restored');}]],b);});});}
function fxPresetRow(s,e){const r=h('div','fxh',null,e),k=s.cur;const mkSel=(txt,tip,items)=>{const b=h('div','sel',txt,r);b.dataset.tip=tip;b.onclick=()=>{if(!learn)menu(items(),b);};return b;};const add=(tip,fn)=>{const b=h('div','hb','+',r);b.style.padding='2px 8px';b.dataset.tip=tip;b.onclick=fn;};
  mkSel('PRESETS','Presets for this one effect. Yours are marked with a star.',()=>{const it=Object.keys(FXP[k]||{}).map(n=>[n,()=>{fxSet(s,k,FXP[k][n]);fxBuild(s);info(s.name.toUpperCase()+' · '+FXD[k].n.toUpperCase(),n.toUpperCase(),'preset loaded');}]);const u=UFX[k]||{};if(Object.keys(u).length)it.push('-');for(const n in u)it.push(['★ '+n,()=>{fxSet(s,k,u[n]);fxBuild(s);}]);if(Object.keys(u).length)it.push('-',['Delete my presets for this effect',()=>{delete UFX[k];saveUP();}]);it.push('-',['Back to default',()=>{fxSet(s,k,{},true);fxBuild(s);}]);return it;});
  add('Save the current settings of this effect as your own preset.',()=>askText('Name for this '+FXD[k].n+' preset','My '+FXD[k].n,n=>{if(!n)return;(UFX[k]=UFX[k]||{})[n.slice(0,24)]=fxVals(s,k);saveUP();toast('Saved preset: '+n);}));
  mkSel('STACKS','Whole chains: loads every effect of this channel at once. Yours are marked with a star.',()=>{const ap=n=>()=>{applyStack(s,stackOf(n));const on=FXO.find(x=>s.fx[x].p.on.val);if(on)s.cur=on;fxBuild(s);info(s.name.toUpperCase(),n.toUpperCase(),'FX stack loaded');};const it=Object.keys(STK).map(n=>[n,ap(n)]);if(Object.keys(USTK).length)it.push('-');for(const n in USTK)it.push(['★ '+n,ap(n)]);if(Object.keys(USTK).length)it.push('-',['Delete my stacks',()=>{USTK={};saveUP();}]);return it;});
  add('Save the whole chain that is on right now as your own stack.',()=>askText('Name for this FX stack','My stack',n=>{if(!n)return;USTK[n.slice(0,24)]=stackNow(s);saveUP();toast('Saved stack: '+n);}));}
function fxBuild(s){const e=s.fxEl,k=s.cur,D=FXD[k],f=s.fx[k];e.innerHTML='';for(const kk of FXO)for(const pn in s.fx[kk].p)s.fx[kk].p[pn].els=s.fx[kk].p[pn].els.filter(x=>!e.contains(x)&&x.isConnected);
  const hd=h('div','fxh',null,e);const sel=h('div','sel',null,hd);sel.dataset.tip='Pick which effect to look at. A dot means it is switched on.';
  selBox(sel,()=>FXO.map(x=>(s.fx[x].p.on.val?'● ':'○ ')+FXD[x].n),()=>FXO.indexOf(s.cur),i=>{s.cur=FXO[i];fxBuild(s);});
  const onb=h('div','hb','ON',hd);onb.style.padding='2px 10px';toggle(f.p.on,onb);onb.dataset.tip='Switch this effect on or off.';if(s.kind!=='pad'){const x=h('div','hb','✕',hd);x.style.padding='2px 8px';x.onclick=()=>openFx(s,false);}
  fxPresetRow(s,e);
  h('div','chips',null,e);fxChips(s);
  const d=h('div','fxd',null,e);d.dataset.tip=D.tip;const cv=h('canvas',null,null,d);s.fg=sizeCanvas(cv,304,FH);s.fcv=cv;
  const kg=h('div','fxk',null,e);for(const a of D.p)knob(f.p[a[0]],a[0]==='dry'?'#6CC9F5':a[0]==='wet'?'#02EBBA':D.c,kg,true,(PT[a[0]]||(k==='eq'?(a[5]==='Hz'?'Where this band sits.':a[5]==='dB'?'Boost or cut for this band.':'Width of this band: higher is narrower.'):a[1]))+' Drag up or down, Shift for fine moves, double click to reset.');
  hslider(f.p.out,e,'OUTPUT').dataset.tip='Output level of this effect, to match loudness with it on and off.';
  if(k==='eq')eqDrag(s,cv);}
const PT={thr:'Threshold: the level where the effect starts to work.',ratio:'Ratio: how hard it squeezes above the threshold.',att:'Attack: how fast it reacts.',rel:'Release: how fast it lets go.',knee:'Knee: how gently it eases in.',makeup:'Makeup: brings the level back up after squeezing.',dry:'Dry: the untouched sound.',wet:'Wet: the effected sound.',range:'Range: how much quieter the channel gets when the gate is closed.',freq:'The frequency this effect works around.',amt:'Amount: how strongly sharp sounds are pulled down.',semi:'Pitch in semitones.',metal:'Metal: adds a ringing, metallic resonance.',tone:'Tone: darker to the left, brighter to the right.',growl:'Growl: adds grit and drive.',dark:'Dark: lower is darker.',rate:'Rate: speed of the movement.',depth:'Depth: strength of the movement.',time:'Time between repeats.',fb:'Feedback: how many repeats you get.',decay:'Decay: how long the tail rings.',pre:'Predelay: a gap before the reverb starts, keeps words clear.',locut:'Low cut: removes rumble from the tail.',hicut:'High cut: keeps the tail smooth, not hissy.',drive:'Drive: pushes into the clipper.',ceil:'Ceiling: the loudest the signal may get.',soft:'Softness: rounder or harder clipping.',gain:'Gain into the limiter.'};
const EQB=[['lf','lg'],['mf','mg'],['hf','hg'],['tf','tg']],FX0=22,FX1=20000,PW=268,FH=134,FM=FH/2;
const fx2x=f=>Math.log(f/FX0)/Math.log(FX1/FX0)*PW, x2f=x=>FX0*Math.pow(FX1/FX0,clamp(x/PW,0,1)), g2y=g=>FM-g/18*(FM-10);
function eqDrag(s,cv){let b=-1;const f=s.fx.eq;cv.style.cursor='grab';cv.style.touchAction='none';
  cv.addEventListener('pointerdown',e=>{const r=cv.getBoundingClientRect(),x=(e.clientX-r.left)/zoom,y=(e.clientY-r.top)/zoom;let best=1e9;EQB.forEach((q,i)=>{const d=Math.hypot(fx2x(f.p[q[0]].val)-x,g2y(f.p[q[1]].val)-y);if(d<best){best=d;b=i;}});if(best>28){b=-1;return;}cv.setPointerCapture(e.pointerId);if(!f.p.on.val)f.p.on.set(1);});
  cv.addEventListener('pointermove',e=>{if(b<0)return;const r=cv.getBoundingClientRect(),x=(e.clientX-r.left)/zoom,y=(e.clientY-r.top)/zoom;f.p[EQB[b][0]].set(x2f(x),true);f.p[EQB[b][1]].set((FM-y)/(FM-10)*18,true);});
  const up=()=>{b=-1;};cv.addEventListener('pointerup',up);cv.addEventListener('pointercancel',up);}
const FR=new Float32Array(134),MG=new Float32Array(134),PH=new Float32Array(134),TOT=new Float32Array(134);for(let i=0;i<134;i++)FR[i]=x2f(i*2);
const SP=new Uint8Array(512),W1=new Float32Array(1024),W2=new Float32Array(1024);
/* the scope look shared by every screen: near-black green, fine grid, glowing traces, coloured captions */
function scopeBg(g,w,hh,fade){g.fillStyle=fade?'rgba(4,9,8,'+fade+')':'#040908';g.fillRect(0,0,w,hh);g.strokeStyle='rgba(46,104,92,.20)';g.lineWidth=1;g.beginPath();for(let x=.5;x<w;x+=22){g.moveTo(x,0);g.lineTo(x,hh);}for(let y=.5;y<hh;y+=22){g.moveTo(0,y);g.lineTo(w,y);}g.stroke();}
function glow(g,col,lw,blur){g.lineJoin='round';g.shadowColor=col;g.shadowBlur=blur==null?10:blur;g.strokeStyle=col;g.lineWidth=lw;g.stroke();g.shadowBlur=0;}
function lab(g,t,x,y,c,sz){g.font='800 '+(sz||9.5)+'px "Barlow Condensed", sans-serif';g.fillStyle=c;g.fillText(t,x,y);}
function num(g,t,x,y,c){g.font='600 7.5px "JetBrains Mono", monospace';g.fillStyle=c;g.fillText(t,x,y);}
function dynCurve(g,fn,inDb,col){scopeBg(g,PW,FH);const X=d=>(d+60)/60*(PW-78)+22,Y=d=>FH-16-(d+60)/60*(FH-30);g.strokeStyle='rgba(46,104,92,.5)';g.lineWidth=1;g.beginPath();for(const d of [-48,-36,-24,-12,0]){g.moveTo(X(d),Y(-60));g.lineTo(X(d),Y(0));g.moveTo(X(-60),Y(d));g.lineTo(X(0),Y(d));}g.stroke();
  for(const d of [-48,-24,0]){num(g,d,X(d)-6,FH-5,'#6CC9F5');num(g,d,3,Y(d)+3,'#CD92FE');}
  g.strokeStyle='#3d5a55';g.setLineDash([3,3]);g.beginPath();g.moveTo(X(-60),Y(-60));g.lineTo(X(0),Y(0));g.stroke();g.setLineDash([]);
  g.beginPath();for(let d=-60;d<=0;d+=.5){const y=Y(clamp(fn(d),-60,0));d===-60?g.moveTo(X(d),y):g.lineTo(X(d),y);}glow(g,col,2);
  const id=clamp(inDb,-60,0);g.fillStyle='#FFD100';g.shadowColor='#FFD100';g.shadowBlur=10;g.beginPath();g.arc(X(id),Y(clamp(fn(id),-60,0)),4,0,7);g.fill();g.shadowBlur=0;lab(g,'IN dB →',X(-60)+4,13,'#6CC9F5');lab(g,'OUT dB ↑',X(-60)+4,25,'#CD92FE');}
function drawFx(s){const g=s.fg,k=s.cur,f=s.fx[k],v={};for(const n in f.p)v[n]=f.p[n].val;const pre=peakDb(s.anPre);s.anPre.getFloatTimeDomainData(W1);const post=peakDb(s.anPost);s.anPost.getFloatTimeDomainData(W2);
  s.fi=Math.max(pre,(s.fi||-120)-1.2);s.fo=Math.max(post,(s.fo||-120)-1.2);const D=FXD[k],on=f.p.on.val,col=on?D.c:'#5b6b68';let gr=0;
  if(k==='eq'){scopeBg(g,PW,FH);s.anPost.getByteFrequencyData(SP);g.fillStyle='rgba(108,201,245,.13)';g.beginPath();g.moveTo(0,FH);const ny=ctx.sampleRate/2;for(let x=0;x<PW;x+=2){const bin=Math.min(511,Math.round(x2f(x)/ny*512));g.lineTo(x,FH-SP[bin]/255*(FH-8));}g.lineTo(PW,FH);g.fill();
    g.strokeStyle='rgba(46,104,92,.6)';g.beginPath();g.moveTo(0,FM+.5);g.lineTo(PW,FM+.5);g.stroke();
    const live=f.node&&ctx.state==='running';TOT.fill(1);if(live)for(const b of f.node.f){b.getFrequencyResponse(FR,MG,PH);for(let i=0;i<134;i++)TOT[i]*=MG[i];}
    g.beginPath();for(let i=0;i<134;i++){const y=live?g2y(lin2db(TOT[i])):eqApprox(v,FR[i]);i?g.lineTo(i*2,y):g.moveTo(0,y);}glow(g,col,2);
    EQB.forEach((q,i)=>{const x=fx2x(v[q[0]]),y=g2y(v[q[1]]),c=['#FF1383','#A43DFF','#6CC9F5','#FFD100'][i];g.fillStyle=c;g.shadowColor=c;g.shadowBlur=8;g.beginPath();g.arc(x,y,5.5,0,7);g.fill();g.shadowBlur=0;g.fillStyle='#040908';g.font='700 7.5px "JetBrains Mono", monospace';g.fillText(i+1,x-2.2,y+2.7);});
    for(const fr of [100,1000,10000])num(g,fr>=1000?fr/1000+'k':fr,fx2x(fr)-6,FH-4,'#6CC9F5');num(g,'+18',3,12,'#CD92FE');num(g,'0 dB',3,FM-3,'#CD92FE');num(g,'-18',3,FH-14,'#CD92FE');lab(g,'DRAG THE DOTS',PW-64,13,'#FFA600',9);}
  else if(k==='comp'||k==='limit'||k==='deess'||k==='gate'){const fn=k==='gate'?d=>d>v.thr?d:d-v.range:k==='limit'?d=>Math.min(d+v.gain,v.ceil):k==='deess'?d=>d<v.thr?d:v.thr+(d-v.thr)/v.amt:d=>{const kn=v.knee,o=d-v.thr;return (o<=-kn/2?d:o>=kn/2?v.thr+o/v.ratio:d+(1/v.ratio-1)*Math.pow(o+kn/2,2)/(2*Math.max(kn,.01)))+v.makeup;};
    dynCurve(g,fn,s.fi,col);gr=f.node&&f.node.gr&&on?f.node.gr():0;s.gr=Math.min(gr,(s.gr||0)+.8);
    const gx=PW-40,gh=FH-30;g.fillStyle='#000';g.fillRect(gx,14,10,gh);g.fillStyle='#FF9000';g.fillRect(gx,14,10,clamp(-s.gr/24,0,1)*gh);lab(g,'GR',gx,FH-4,'#FF9000');num(g,s.gr.toFixed(1),gx+13,20,'#FFA600');num(g,'-12',gx+13,14+gh/2+3,'#FFA600');num(g,'-24',gx+13,14+gh,'#FFA600');}
  else if(k==='ott'){scopeBg(g,PW,FH);const bw=(PW-40)/3;['LOW','MID','HIGH'].forEach((n,i)=>{const x=14+i*(bw+6),r=f.node&&on?-f.node.c[i].reduction:0;s['og'+i]=Math.max(r,(s['og'+i]||0)-.7);const hh=clamp(s['og'+i]/30,0,1)*(FH-42);g.fillStyle='#000';g.fillRect(x,18,bw,FH-42);g.fillStyle='#FF9000';g.shadowColor='#FF9000';g.shadowBlur=8;g.fillRect(x,18,bw,hh);g.shadowBlur=0;const gy=18+(FH-42)*(1-(v[['low','mid','high'][i]]+12)/24);g.fillStyle='#02EBBA';g.fillRect(x,gy-1,bw,2);lab(g,n,x+bw/2-10,FH-12,col);num(g,'-'+s['og'+i].toFixed(0)+' dB',x+4,28,'#FFD100');});lab(g,'SQUEEZE PER BAND · 120 Hz · 2.5 kHz',14,12,'#FFA600',9);}
  else if(k==='reverb'){scopeBg(g,PW,FH);const T=Math.max(1,v.decay*1.2),X=t=>t/T*PW;g.fillStyle='#FFD10066';g.fillRect(X(v.pre/1000),10,2,FH-20);const a=Math.min(1,v.wet/60);g.beginPath();
    for(let x=X(v.pre/1000);x<PW;x+=3){const t=x/PW*T-v.pre/1000,e=Math.pow(10,-3*t/v.decay)*a,hh=e*(FM-12)*(.6+.4*Math.abs(Math.sin(x*12.9898)*43758.5453%1));g.moveTo(x,FM-hh);g.lineTo(x,FM+hh);}glow(g,col,1.2,6);
    g.fillStyle='#fff';const dh=(FM-14)*Math.min(1,v.dry/100);g.fillRect(2,FM-dh,3,dh*2);lab(g,v.decay.toFixed(2)+' s TAIL',10,13,'#FFA600');lab(g,Math.round(v.locut)+' Hz TO '+(v.hicut/1000).toFixed(1)+' kHz',10,25,'#CD92FE');lab(g,'TIME →',PW-36,FH-5,'#6CC9F5');}
  else if(k==='delay'){scopeBg(g,PW,FH);const T=Math.max(1.2,v.time/1000*5),X=t=>6+t/T*(PW-12),A=FM-14;g.fillStyle='#fff';g.fillRect(X(0),FM-A*v.dry/100,4,2*A*v.dry/100);let a=v.wet/100;g.shadowColor=col;g.shadowBlur=8;for(let n=1;n<24&&a>.01;n++){const x=X(n*v.time/1000);if(x>PW-4)break;g.fillStyle=col;g.globalAlpha=.35+.65*a;g.fillRect(x,FM-A*a,4,2*A*a);a*=v.fb/100;}g.globalAlpha=1;g.shadowBlur=0;lab(g,Math.round(v.time)+' ms REPEATS',10,13,'#FFA600');lab(g,'TIME →',PW-36,FH-5,'#6CC9F5');}
  else{scopeBg(g,PW,FH);const dr=(w,c,lw,bl)=>{g.beginPath();let st=0;for(let i=1;i<400;i++)if(w[i-1]<=0&&w[i]>0){st=i;break;}for(let x=0;x<PW;x++){const y=FM-clamp(w[st+x*2]||0,-1,1)*(FM-10);x?g.lineTo(x,y):g.moveTo(x,y);}glow(g,c,lw,bl);};dr(W1,'#4d6661',1,0);dr(W2,col,2,10);
    lab(g,'BEFORE',8,13,'#7d9a94');lab(g,'AFTER',48,13,D.c);num(g,'+1',3,24,'#6CC9F5');num(g,'-1',3,FH-6,'#6CC9F5');if(k==='clip'){const y=FM-db2lin(v.ceil)*(FM-10);g.strokeStyle='#FF1383';g.setLineDash([4,3]);g.beginPath();g.moveTo(0,y);g.lineTo(PW,y);g.moveTo(0,FH-y);g.lineTo(PW,FH-y);g.stroke();g.setLineDash([]);}
    if(k==='pitch'||k==='devil')lab(g,(v.semi>0?'+':'')+v.semi.toFixed(1)+' SEMITONES',PW-78,13,'#FFA600');}
  if(!on)lab(g,'OFF · CLICK ON',PW/2-34,FH-20,'#FF7BB1',11);
  g.fillStyle='#070d0c';g.fillRect(PW,0,36,FH);drawMeter(g,PW+3,6,FH-12,s.fi,-120);drawMeter(g,PW+11,6,FH-12,s.fo,-120);meterScale(g,PW+19,FH-12,[0,-12,-24,-48]);g.font='700 7px "Barlow Condensed", sans-serif';g.fillStyle='#6CC9F5';g.fillText('IN',PW+2,FH-3);g.fillStyle='#02EBBA';g.fillText('OUT',PW+11.5,FH-3);}
function eqApprox(v,fr){let d=0;d+=v.lg/(1+Math.pow(fr/v.lf,2));d+=v.tg/(1+Math.pow(v.tf/fr,2));for(const [a,b,q] of [['mf','mg','mq'],['hf','hg','hq']]){const o=Math.log2(fr/v[a])*v[q];d+=v[b]*Math.exp(-o*o);}return g2y(d);}

/* ---------- routing view ---------- */
function rtBuild(){const A=$('#rtIn'),B=$('#rtOut');if(!A)return;A.innerHTML='';B.innerHTML='';const cols='22px 96px 190px 118px 1fr';
  const hd=h('div','rr h',`<span>#</span><span>CHANNEL</span><span>COMES FROM</span><span>TEST SOUND</span><span>GOES TO THESE OUTPUTS (click to switch on or off)</span>`,A);hd.style.gridTemplateColumns=cols;
  INS.slice(0,nIn).forEach((s,i)=>{const r=h('div','rr',null,A);r.style.gridTemplateColumns=cols;h('span',null,String(i+1),r).style.color='var(--dim)';h('span','n',esc(s.name),r);
    const a=h('div','sel',null,r);a.dataset.tip='Where this channel gets its sound: a real input, one app, the whole computer (loopback), the pads, or OBS / Streamlabs.';selBox(a,()=>SRC,()=>s.src,v=>{s.src=v;info(s.name.toUpperCase(),'SOURCE',SRC[v]);});
    const t=h('div','sel',null,r);t.dataset.tip='A built in test sound, to set levels and effects without any gear. You can also drop a sound file on the channel in the mixer.';selBox(t,()=>s.fileBuf?[...TEST,'Dropped file']:TEST,()=>s.test===-1?TEST.length:s.test,v=>{ensureAudio();setTest(s,v===TEST.length?-1:v);});
    const sd=h('div','sd',null,r);OUTS.slice(0,nOut).forEach((o,j)=>{const b=h('b',s.sends[j]?'on':'',esc(o.name),sd);b.onclick=()=>{setSend(i,j,!s.sends[j]);b.classList.toggle('on',s.sends[j]);info(s.name.toUpperCase()+' → '+o.name.toUpperCase(),s.sends[j]?'ON':'OFF','');};});});
  const c2='22px 96px 250px 1fr 120px';const h2=h('div','rr h',`<span>#</span><span>OUTPUT</span><span>IS SENT TO</span><span>OTHER APPS SEE IT AS THIS INPUT (pick it in OBS, Streamlabs, Discord, a DAW)</span><span>GETS</span>`,B);h2.style.gridTemplateColumns=c2;
  OUTS.slice(0,nOut).forEach((o,j)=>{const r=h('div','rr',null,B);r.style.gridTemplateColumns=c2;h('span',null,String(j+1),r).style.color='var(--dim)';h('span','n',esc(o.name),r);
    const a=h('div','sel',null,r);a.dataset.tip='A real jack on the sound card, or a Streameowr virtual output that other apps can record.';selBox(a,()=>DEST,()=>o.dest,v=>{o.dest=v;rtBuild();});
    h('span','as',o.dest>=2&&o.dest<8?'🎙 '+DEST[o.dest].replace('Out','In')+'  ("'+esc(o.name)+'")':o.dest<2?'real output, heard on the jack':'-',r);
    h('span',null,INS.slice(0,nIn).filter(s=>s.sends[j]).length+' of '+nIn+' inputs',r).style.cssText='color:var(--blue);font-size:11px';});}
function setView(v){view=v;$('#tMix').classList.toggle('on',v==='mix');$('#tRt').classList.toggle('on',v==='rt');$('#rowIn').style.display=$('#rowOut').style.display=v==='mix'?'flex':'none';$('#rt').style.display=v==='rt'?'flex':'none';if(v==='rt')rtBuild();layout();}
$('#tMix').onclick=()=>setView('mix');$('#tRt').onclick=()=>setView('rt');

/* ---------- master ---------- */
function buildMaster(){const b=$('#mbt');const mk=(p,t,c,tip)=>{const e=h('div','hb '+c,t,b);toggle(p,e);e.dataset.tip=tip;};
  mk(mp.mute,'MUTE','mu','Mutes the master.');mk(mp.dim,'DIM','dm','Drops the master by 20 dB while you talk to someone in the room.');mk(mp.mono,'MONO','','Checks the mix in mono.');mk(mp.lim,'LIMIT','','Safety limiter on the master, so nothing clips your ears or the stream.');
  const z=$('#mz');fader(mp.fad,z,'Master level. Double click for 0 dB.');const c=h('canvas',null,null,z);M.cv=c;c.dataset.tip='Master level left and right in dB, with peak hold.';const rd=h('div',null,null,z);rd.id='mrd';rd.innerHTML='PEAK L<b id="pkL">-inf</b>PEAK R<b id="pkR">-inf</b>LEVEL<b id="mLv">0.0 dB</b>';
  selBox($('#mSrc'),()=>OUTS.slice(0,nOut).map(o=>o.name),()=>M.src,i=>{setMon(i);info('MASTER','LISTEN',OUTS[i].name);});selBox($('#mDev'),()=>DEST.slice(0,2),()=>M.dev,i=>{M.dev=i;});
  mp.fad.els.push({upd(){const e=$('#mLv');if(e)e.textContent=fadFmt(mp.fad.val);}});}

/* ---------- video side: sources, program picture, visual effects ---------- */
const VSRC=['Capture card (Xbox)','Game window','Whole screen','Webcam','Phone camera','Second camera','OBS / Streamlabs virtual camera','Off'];
const VT=[{name:'MAIN PICTURE',src:0,kind:'game'},{name:'SECOND PICTURE',src:3,kind:'cam'}];
const PROG={pip:{x:.68,y:.62,w:.29},text:'',tx:.5,ty:.9,fx:[]};
function fireVfx(kind,pd){const t=performance.now();if(kind==='confetti')for(let i=0;i<70;i++)PROG.fx.push({k:'c',t,x:Math.random(),y:-.05,vx:(Math.random()-.5)*.3,vy:.3+Math.random()*.5,c:PCOL[i%8],r:Math.random()*6});
  else if(kind==='hearts')for(let i=0;i<16;i++)PROG.fx.push({k:'h',t,x:.1+Math.random()*.8,y:1.05,vx:(Math.random()-.5)*.1,vy:-.25-Math.random()*.3,c:'#FF1383'});
  else PROG.fx.push({k:kind,t,txt:pd.name,c:pd.col});}
const BARS=['#c0c0c0','#c0c000','#00c0c0','#00c000','#c000c0','#c00000','#0000c0'];
function drawSrc(g,w,hh,t,v){if(v.src===7){g.fillStyle='#000';g.fillRect(0,0,w,hh);g.fillStyle='#5b5e69';g.font='800 '+hh*.07+'px "Barlow Condensed", sans-serif';g.textAlign='center';g.fillText('SOURCE OFF',w/2,hh/2);g.textAlign='left';return;}
  const cam=v.src>=3&&v.src<=5,bw=w/7;for(let i=0;i<7;i++){g.fillStyle=BARS[cam?6-i:i];g.fillRect(i*bw,0,bw+1,hh*.7);}const gr=g.createLinearGradient(0,0,w,0);gr.addColorStop(0,'#000');gr.addColorStop(1,'#fff');g.fillStyle=gr;g.fillRect(0,hh*.7,w,hh*.12);g.fillStyle='#101014';g.fillRect(0,hh*.82,w,hh*.18);
  g.fillStyle='#fff';g.fillRect(((t*.12)%(w+40))-40,hh*.86,40,hh*.1);g.fillStyle='#000c';g.fillRect(w*.2,hh*.26,w*.6,hh*.26);g.textAlign='center';g.fillStyle='#fff';g.font='800 '+hh*.085+'px "Barlow Condensed", sans-serif';g.fillText(VSRC[v.src].toUpperCase(),w/2,hh*.38);
  g.font='600 '+hh*.05+'px "JetBrains Mono", monospace';g.fillStyle='#FFD100';const d=new Date();g.fillText('TEST CARD  '+d.toTimeString().slice(0,8),w/2,hh*.47);g.textAlign='left';}
function drawProg(g,w,hh,t){let sx=0,sy=0;const live=PROG.fx.filter(f=>t-f.t<(f.k==='c'||f.k==='h'?2600:f.k==='text'?1400:500));PROG.fx=live;for(const f of live)if(f.k==='shake'){const a=1-(t-f.t)/500;sx=Math.sin(t*.09)*14*a;sy=Math.cos(t*.11)*10*a;}
  g.save();g.translate(sx,sy);drawSrc(g,w,hh,t,VT[0]);const p=PROG.pip,pw=p.w*w,ph=pw*9/16;if(VT[1]&&VT[1].src!==7){g.save();g.beginPath();g.roundRect(p.x*w,p.y*hh,pw,ph,10);g.clip();g.translate(p.x*w,p.y*hh);drawSrc(g,pw,ph,t,VT[1]);g.restore();g.strokeStyle='#02EBBA';g.lineWidth=3;g.beginPath();g.roundRect(p.x*w,p.y*hh,pw,ph,10);g.stroke();}
  if(PROG.text){g.font='900 34px "Barlow Condensed", sans-serif';g.textAlign='center';g.lineWidth=6;g.strokeStyle='#000';g.strokeText(PROG.text,PROG.tx*w,PROG.ty*hh);g.fillStyle='#fff';g.fillText(PROG.text,PROG.tx*w,PROG.ty*hh);g.textAlign='left';}g.restore();
  for(const f of live){const a=(t-f.t)/1000;if(f.k==='c'){g.fillStyle=f.c;g.save();g.translate((f.x+f.vx*a)*w,(f.y+f.vy*a+.25*a*a)*hh);g.rotate(f.r+a*5);g.fillRect(-5,-3,10,6);g.restore();}
   else if(f.k==='h'){g.fillStyle=f.c;g.globalAlpha=clamp(1.6-a*.7,0,1);g.font='40px sans-serif';g.fillText('♥',(f.x+f.vx*a+Math.sin(a*4)*.02)*w,(f.y+f.vy*a)*hh);g.globalAlpha=1;}
   else if(f.k==='flash'){g.fillStyle='#fff';g.globalAlpha=clamp(.85-a*1.8,0,1);g.fillRect(0,0,w,hh);g.globalAlpha=1;}
   else if(f.k==='text'){const sc=1+Math.max(0,.25-a)*2;g.save();g.translate(w/2,hh/2);g.scale(sc,sc);g.globalAlpha=clamp(1.4-a,0,1);g.font='900 72px "Barlow Condensed", sans-serif';g.textAlign='center';g.lineWidth=10;g.strokeStyle='#000';g.strokeText(f.txt.toUpperCase(),0,24);g.fillStyle=f.c;g.fillText(f.txt.toUpperCase(),0,24);g.restore();g.textAlign='left';g.globalAlpha=1;}}}
function buildVideo(){const V=$('#video');V.innerHTML='';{const vb=h('div','vbar','<span class="ttl">VIDEO</span>',V);const fb=h('div','hb','⛶ FULL SCREEN',vb);fb.dataset.tip='Shows the video side on the whole screen. Press Esc to come back.';fb.onclick=()=>goFull(V);const db=h('div','hb','⧉ DETACH',vb);db.id='vidDet';db.onclick=()=>FL.video?dock('video'):detach('video');floatDrag('video',vb);}const tiles=[];if(progOn)tiles.push({prog:1});VT.forEach(v=>tiles.push(v));
  tiles.forEach(v=>{const p=h('div','pan vid',null,V),hd=h('div','rowh',null,p);if(v.prog){h('span','ttl','PROGRAM · WHAT VIEWERS SEE',hd);const tb=h('div','hb','TEXT',hd);tb.style.cssText='margin-left:auto;padding:1px 8px;font-size:10px';tb.dataset.tip='Write something on screen. Drag the text and the webcam box on the picture to move them.';tb.onclick=()=>askText('On-screen text (empty to remove)',PROG.text,t=>{PROG.text=t;});}
    else{h('span','ttl',v.name,hd);const i=VT.indexOf(v);const mv=(t,d,tip)=>{const b=h('div','hb',t,hd);b.style.cssText='padding:1px 7px;font-size:10px'+(d<0?';margin-left:auto':'');b.dataset.tip=tip;b.onclick=()=>{if(d===9){VT.splice(i,1);}else{const j=i+d;if(j<0||j>=VT.length)return;[VT[i],VT[j]]=[VT[j],VT[i]];}buildVideo();};};if(i<2){const ab=h('div','hb','ADJUST...',hd);ab.style.cssText='margin-left:auto;padding:1px 8px;font-size:10px';ab.dataset.tip=i===0?'Main picture: crop, keying, camera size and frame rate, web page settings.':'Second picture: green screen or background removal, crop so only you stay, full size, camera size and frame rate.';ab.onclick=()=>toast('Keying, crop and camera modes work in the installed app');}if(VT.length>2&&i>=2)mv('✕',9,'Remove this picture.');
      const kv=h('div','kv','SOURCE ',p),s=h('div','sel',null,kv);s.style.width='230px';selBox(s,()=>VSRC,()=>v.src,x=>{v.src=x;});}
    const c=h('canvas',null,null,p);c.width=640;c.height=360;v.cv=c;v.g=c.getContext('2d');if(v.prog){PROG.cv=c;PROG.g=v.g;progDrag(c);}
    if(!v.prog&&VT.indexOf(v)===1){const vc=h('div','vctl',null,p),app='Recording, streaming and the camera output work in the installed app',row=(lb)=>{const r=h('div','vr',null,vc);if(lb)h('span',null,lb,r);return r;},B=(r,t,tip,fn,on)=>{const b=h('div','hb'+(on&&on()?' on':''),t,r);b.dataset.tip=tip;b.onclick=()=>{fn();buildVideo();};return b;};
      const cr=row('CORNER'),P=PROG.pip,cs=[['TOP LEFT',.03,.05],['TOP RIGHT',.97,.05],['LOW LEFT',.03,.95],['LOW RIGHT',.97,.95]];cs.forEach(q=>B(cr,q[0],'Where the second picture sits.',()=>{P.x=q[1]<.5?q[1]:q[1]-P.w;const ph=P.w*16/9;P.y=q[2]<.5?q[2]:q[2]-ph;},()=>Math.abs((q[1]<.5?q[1]:q[1]-P.w)-P.x)<.01&&Math.abs((q[2]<.5?q[2]:q[2]-P.w*16/9)-P.y)<.01));
      const sr=row('SIZE');[['SMALL',.2],['MEDIUM',.29],['LARGE',.42]].forEach(q=>B(sr,q[0],'How big the second picture is.',()=>{const r=P.x+P.w>.9,bt=P.y+P.w*16/9>.9;const ow=P.w;P.w=q[1];if(r)P.x+=ow-P.w;if(bt)P.y+=(ow-P.w)*16/9;},()=>Math.abs(P.w-q[1])<.01));
      const r3=row();B(r3,'TEXT ON SCREEN...','Writes a line of text on the picture.',()=>askText('Text shown on the picture (empty for none)',PROG.text,t=>{PROG.text=t;buildVideo();}),()=>!!PROG.text);B(r3,'SOUND TRACKS...','Which output mixes are recorded, each on its own sound track. The first one is also the sound of the stream.',()=>toast(app));B(r3,'CAMERA OUT','Virtual camera: other apps can pick a camera named Streameowr and get the program picture. Windows 11 only for now.',()=>toast(app));
      const r4=row();B(r4,'● RECORD','Records the program picture with the chosen sound tracks to your Videos folder, in a folder named Streameowr.',()=>toast(app));B(r4,'GO LIVE','Streams the program picture and the first sound track to every site switched on in STREAM SETUP, from one encode.',()=>toast(app));B(r4,'STREAM SETUP...','Your sites (Twitch, YouTube, Kick, Facebook or your own), their stream keys, the encoder and the quality. Keys are kept only in the settings file on this computer.',()=>toast(app));
      const r5=row();B(r5,'SCREENS...','Full pictures the app draws: Starting soon, Be right back, Break, Paused, Welcome, Thanks for watching. They cover the program picture without restarting it.',()=>toast(app));B(r5,'SCENES...','Picture scenes: save the whole picture layout (sources, corners, keying, text, Screen) under a name and switch between them.',()=>toast(app));B(r5,'REPLAY 30 S','Replay buffer: keeps the last seconds of the program picture on disk while the picture runs. Length in STREAM SETUP.',()=>toast(app));B(r5,'SAVE REPLAY','Writes the last seconds into one video file in your Videos folder, Streameowr. Works on a pad too (Picture action), so MIDI can fire it.',()=>toast(app));}});
  floatUI('video');}
function progDrag(c){let d=null;c.style.touchAction='none';c.style.cursor='move';c.addEventListener('pointerdown',e=>{const r=c.getBoundingClientRect(),x=(e.clientX-r.left)/r.width,y=(e.clientY-r.top)/r.height,p=PROG.pip,ph=p.w*16/9*9/16;
   if(PROG.text&&Math.abs(y-PROG.ty)<.09&&Math.abs(x-PROG.tx)<.3)d={k:'t',ox:x-PROG.tx,oy:y-PROG.ty};else if(x>p.x&&x<p.x+p.w&&y>p.y&&y<p.y+ph)d={k:'p',ox:x-p.x,oy:y-p.y};if(d)c.setPointerCapture(e.pointerId);});
  c.addEventListener('pointermove',e=>{if(!d)return;const r=c.getBoundingClientRect(),x=(e.clientX-r.left)/r.width,y=(e.clientY-r.top)/r.height;if(d.k==='t'){PROG.tx=clamp(x-d.ox,.1,.9);PROG.ty=clamp(y-d.oy,.1,.97);}else{PROG.pip.x=clamp(x-d.ox,0,1-PROG.pip.w);PROG.pip.y=clamp(y-d.oy,0,1-PROG.pip.w);}});
  c.addEventListener('wheel',e=>{e.preventDefault();PROG.pip.w=clamp(PROG.pip.w-Math.sign(e.deltaY)*.02,.15,.5);},{passive:false});const up=()=>{d=null;};c.addEventListener('pointerup',up);c.addEventListener('pointercancel',up);}
$('#bVid').onclick=()=>{if(videoOn&&FL.video)dock('video');videoOn=!videoOn;$('#bVid').classList.toggle('on',videoOn);$('#video').style.display=videoOn?'flex':'none';if(videoOn)buildVideo();layout();};

/* ---------- the display: what it shows when idle, and pictures or GIFs turned into two-tone pixel art ---------- */
const DMODES={clock:'Clock',scene:'Scene name',scope:'Big master scope',text:'My own text',pic:'Picture or GIF'};
let DPIC=null;const LW=137,LH=74,BAY=[0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5];
function pixelate(src,sw,sh,st){const c=document.createElement('canvas');c.width=LW;c.height=LH;const g=c.getContext('2d',{willReadFrequently:true});const sc=Math.max(LW/sw,LH/sh),dw=sw*sc,dh=sh*sc;g.imageSmoothingQuality='high';g.drawImage(src,(LW-dw)/2,(LH-dh)/2,dw,dh);
  const im=g.getImageData(0,0,LW,LH),d=im.data,n=LW*LH,L=new Float32Array(n);for(let i=0;i<n;i++)L[i]=(d[i*4]*.299+d[i*4+1]*.587+d[i*4+2]*.114)/255;
  if(!st.hi){const s=Array.from(L).sort((a,b)=>a-b);st.lo=s[Math.floor(n*.04)];st.hi=Math.max(st.lo+.08,s[Math.floor(n*.96)]);}
  for(let y=0;y<LH;y++)for(let x=0;x<LW;x++){const i=y*LW+x,v=(L[i]-st.lo)/(st.hi-st.lo),on=v>(BAY[(y&3)*4+(x&3)]+.5)/16;d[i*4]=on?120:5;d[i*4+1]=on?250:16;d[i*4+2]=on?214:14;d[i*4+3]=255;}g.putImageData(im,0,0);return c;}
async function loadDisp(file){if(!file||!/^image\//.test(file.type)){toast('That is not a picture');return;}const fr=[],st={};
  try{if('ImageDecoder' in window&&await ImageDecoder.isTypeSupported(file.type)){const dec=new ImageDecoder({data:await file.arrayBuffer(),type:file.type});await dec.tracks.ready;const n=Math.min(dec.tracks.selectedTrack.frameCount,120);
      for(let i=0;i<n;i++){const r=await dec.decode({frameIndex:i}),im=r.image;fr.push({c:pixelate(im,im.displayWidth,im.displayHeight,st),ms:Math.max(30,(im.duration||100000)/1000)});im.close();}}
    else{const bm=await createImageBitmap(file);fr.push({c:pixelate(bm,bm.width,bm.height,st),ms:1e9});}}catch(e){toast('Could not read that picture');return;}
  if(!fr.length)return;DPIC={fr,i:0,t:performance.now(),name:file.name};SET.disp='pic';saveSet();infoT=0;toast(fr.length>1?'Animation on the display: '+fr.length+' frames':'Picture on the display');}
function dispMenu(at){const it=Object.keys(DMODES).map(k=>[(SET.disp===k?'● ':'○ ')+DMODES[k]+(k==='pic'?'…':k==='text'?'…':''),()=>{if(k==='pic'){$('#dfile').click();return;}if(k==='text'){askText('Text for the display',SET.dtext||'',v=>{SET.dtext=v.slice(0,22);SET.disp='text';saveSet();infoT=0;});return;}SET.disp=k;saveSet();infoT=0;}]);
  if(DPIC)it.push('-',['Remove the picture',()=>{DPIC=null;if(SET.disp==='pic')SET.disp='clock';saveSet();}]);menu(it,at);}
$('#info').addEventListener('contextmenu',e=>{e.preventDefault();dispMenu(e);});$('#info').addEventListener('click',e=>{if(!learn)dispMenu(e);});
$('#info').addEventListener('dragover',e=>{e.preventDefault();});$('#info').addEventListener('drop',e=>{e.preventDefault();loadDisp(e.dataTransfer.files[0]);});
$('#dfile').addEventListener('change',e=>{const f=e.target.files[0];e.target.value='';loadDisp(f);});
function drawPic(g,t){const p=DPIC;while(t-p.t>p.fr[p.i].ms){p.t+=p.fr[p.i].ms;p.i=(p.i+1)%p.fr.length;if(t-p.t>5000)p.t=t;}const c=p.fr[p.i].c;g.imageSmoothingEnabled=false;g.drawImage(c,0,0,IW,IH);
  g.save();g.filter='blur(3px)';g.globalCompositeOperation='lighter';g.globalAlpha=.4;g.drawImage(c,0,0,IW,IH);g.restore();g.imageSmoothingEnabled=true;g.fillStyle='rgba(0,0,0,.16)';for(let y=1;y<IH;y+=2)g.fillRect(0,y,IW,.6);}

/* ---------- detachable panels: sound pads and video can float, go full screen, and snap back ---------- */
const FL={pads:null,video:null};
function floatEl(k){return k==='pads'?$('#pads'):$('#video');}
function detach(k){if(FL[k])return;const e=floatEl(k);FL[k]=k==='pads'?{x:60,y:420,w:1124,h:204}:{x:500,y:110,w:520,h:760};WIN.appendChild(e);e.classList.add('flt');floatPos(k);floatUI(k);layout();info(k==='pads'?'SOUND PADS':'VIDEO','DETACHED','drag it anywhere · DOCK or double click its title to put it back');}
function dock(k){if(!FL[k])return;const e=floatEl(k);FL[k]=null;e.classList.remove('flt');e.style.left=e.style.top=e.style.width=e.style.height='';(k==='pads'?$('#left'):$('#main')).appendChild(e);const r=e.querySelector('.flr');if(r)r.remove();floatUI(k);layout();}
function dockAll(){dock('pads');dock('video');toast('Everything is back in place');}
function floatPos(k){const f=FL[k],e=floatEl(k);f.x=clamp(f.x,30,W-90);f.y=clamp(f.y,0,H0-40);e.style.left=f.x+'px';e.style.top=f.y+'px';e.style.width=f.w+'px';e.style.height=f.h+'px';}
function floatUI(k){const e=floatEl(k),on=!!FL[k];const b=k==='pads'?$('#padDet'):e.querySelector('#vidDet');if(b){b.textContent=on?'▣ DOCK':'⧉ DETACH';b.dataset.tip=on?'Puts it back in its place in the main window.':'Lifts it out of the main window so it can go on another monitor.';}
  if(on&&!e.querySelector('.flr')){const r=h('div','flr',null,e);r.dataset.tip='Drag to resize.';let s=null;r.addEventListener('pointerdown',ev=>{ev.stopPropagation();r.setPointerCapture(ev.pointerId);s={x:ev.clientX,y:ev.clientY,w:FL[k].w,h:FL[k].h};});
    r.addEventListener('pointermove',ev=>{if(!s)return;FL[k].w=clamp(s.w+(ev.clientX-s.x)/zoom,k==='pads'?520:300,1420);FL[k].h=clamp(s.h+(ev.clientY-s.y)/zoom,k==='pads'?150:320,1100);floatPos(k);});const up=()=>{s=null;};r.addEventListener('pointerup',up);r.addEventListener('pointercancel',up);}}
function floatDrag(k,handle){let s=null;handle.addEventListener('pointerdown',ev=>{if(!FL[k]||ev.target.closest('.hb,.sel,canvas,.pad'))return;handle.setPointerCapture(ev.pointerId);s={x:ev.clientX,y:ev.clientY,fx:FL[k].x,fy:FL[k].y};});
  handle.addEventListener('pointermove',ev=>{if(!s||!FL[k])return;FL[k].x=s.fx+(ev.clientX-s.x)/zoom;FL[k].y=s.fy+(ev.clientY-s.y)/zoom;floatPos(k);const p=dpos(ev),home=k==='pads'?p.y>H0-46:p.x>W-60;floatEl(k).classList.toggle('home',home);s.home=home;});
  const up=()=>{if(s&&s.home&&FL[k]){floatEl(k).classList.remove('home');dock(k);}s=null;};handle.addEventListener('pointerup',up);handle.addEventListener('pointercancel',up);handle.addEventListener('dblclick',ev=>{if(FL[k]&&!ev.target.closest('.hb,.sel,canvas,.pad'))dock(k);});}
function goFull(e){try{(document.fullscreenElement?document.exitFullscreen():e.requestFullscreen()).catch(()=>toast('Full screen is not allowed here'));}catch(x){toast('Full screen is not allowed here');}}
/* ---------- window size: default size, resize from every side and corner, double click the wood ---------- */
let W=1500,H0=1160;
function layout(){const fx=view==='mix'&&[...INS,...OUTS].some(s=>s.fxOpen);W=1500+(fx?326:0)+(videoOn&&!FL.video?458:0);H0=1160-(FL.pads?212:0);WIN.style.width=W+'px';WIN.style.height=H0+'px';if(!FL.video){$('#video').style.width='450px';$('#video').style.order=SET.dock==='left'?-1:3;}$('#pads').style.maxWidth=FL.pads?'none':'1124px';for(const k in FL)if(FL[k])floatPos(k);place();refit();}
function fitZoom(){return Math.min(1,(innerWidth-16)/W,(innerHeight-16)/H0);}
let userZ=null;
function place(){zoom=userZ||fitZoom();WIN.style.transform=`scale(${zoom})`;const w=W*zoom,hh=H0*zoom;STAGE.style.width=w+'px';STAGE.style.height=hh+'px';STAGE.style.left=Math.max(0,(innerWidth-w)/2)+'px';STAGE.style.top=Math.max(0,(innerHeight-hh)/2)+'px';
  RZ.forEach(r=>{const s=r.style,t=10;s.left=(r.dx<0?-t/2:r.dx>0?w-t/2:t/2)+'px';s.top=(r.dy<0?-t/2:r.dy>0?hh-t/2:t/2)+'px';s.width=(r.dx?t:w-t)+'px';s.height=(r.dy?t:hh-t)+'px';});}
const RZ=[];[[-1,-1],[0,-1],[1,-1],[-1,0],[1,0],[-1,1],[0,1],[1,1]].forEach(([dx,dy])=>{const r=h('div','rz',null,STAGE);r.dx=dx;r.dy=dy;r.style.cursor=(dx&&dy)?(dx*dy>0?'nwse-resize':'nesw-resize'):dx?'ew-resize':'ns-resize';RZ.push(r);let s=null;
  r.addEventListener('pointerdown',e=>{r.setPointerCapture(e.pointerId);s={x:e.clientX,y:e.clientY,z:zoom};});
  r.addEventListener('pointermove',e=>{if(!s)return;const fx=dx?(e.clientX-s.x)*dx*2/W:0,fy=dy?(e.clientY-s.y)*dy*2/H0:0;userZ=clamp(s.z+(Math.abs(fx)>Math.abs(fy)?fx:fy),.45,2.2);place();info('WINDOW SIZE',Math.round(userZ/fitZoom()*100)+' %','double click the wood for 100 %');});
  const up=()=>{s=null;};r.addEventListener('pointerup',up);r.addEventListener('pointercancel',up);});
document.querySelectorAll('.cheek').forEach(c=>c.addEventListener('dblclick',()=>{userZ=null;place();info('WINDOW SIZE','100 %','default size');}));
addEventListener('resize',place);

/* ---------- MIDI: press MIDI, click a control, move something on the controller ---------- */
function setLearnMode(on){learn=on;learnTgt=null;WIN.classList.toggle('learn',on);$('#bMidi').classList.toggle('on',on);document.querySelectorAll('.tgt').forEach(e=>e.classList.remove('tgt'));
  if(on){info('MIDI LEARN','CLICK IT',midiOk?'then move a control on your MIDI device':'no MIDI device seen yet: plug one in');midiInit();}else info('MIDI LEARN','OFF','');}
function setLearn(p,el){document.querySelectorAll('.tgt').forEach(e=>e.classList.remove('tgt'));learnTgt=p;el.classList.add('tgt');const cur=Object.keys(SET.midi).find(k=>SET.midi[k]===p.id);info('MIDI LEARN · '+p.full().toUpperCase(),'MOVE IT',cur?'now on '+midiName(cur)+' · move another control to change':'move a knob, fader, key or pad on your controller');}
$('#bMidi').onclick=()=>setLearnMode(!learn);
let midiOk=false,midiTried=false;const midiName=k=>{const [t,c,n]=k.split(':');return (t==='c'?'CC ':'Note ')+n+' ch '+(+c+1);};
function midiInit(){if(midiTried)return;midiTried=true;if(!navigator.requestMIDIAccess){$('#eMidi').textContent='not offered by this browser';return;}
  navigator.requestMIDIAccess().then(a=>{const hook=()=>{let n=0;a.inputs.forEach(i=>{i.onmidimessage=onMidi;n++;});midiOk=n>0;$('#eMidi').textContent=n?n+' device'+(n>1?'s':'')+' ready':'no device yet';};hook();a.onstatechange=hook;},()=>{$('#eMidi').textContent='blocked by the browser';});}
function onMidi(m){const [st,d1,d2]=m.data,type=st&0xf0,ch=st&0xf;let key=null,val=0,note=false;if(type===0xb0){key='c:'+ch+':'+d1;val=d2/127;}else if(type===0x90||type===0x80){key='n:'+ch+':'+d1;val=type===0x90&&d2>0?1:0;note=true;}else return;
  if(learn&&learnTgt){if(note&&!val)return;for(const k in SET.midi)if(SET.midi[k]===learnTgt.id)delete SET.midi[k];SET.midi[key]=learnTgt.id;saveSet();markMapped();info('MIDI · '+learnTgt.full().toUpperCase(),'LINKED',midiName(key));learnTgt=null;document.querySelectorAll('.tgt').forEach(e=>e.classList.remove('tgt'));return;}
  const p=P[SET.midi[key]];if(!p)return;if(p.trig)p.set(val,false);else if(p.tog){if(note?val:val>=.5)p.set(p.val?0:1,true);}else p.setNorm(val,true);}
function markMapped(){const ids=new Set(Object.values(SET.midi));document.querySelectorAll('[data-pid]').forEach(e=>e.classList.toggle('mapped',ids.has(e.dataset.pid)));}

/* ---------- scenes ---------- */
function snap(){const o={v:1,nIn,nOut,mon:M.src,dev:M.dev,p:{},ins:INS.map(s=>({name:s.name,src:s.src,test:s.test===-1?0:s.test,sends:s.sends.slice(),ord:(s.ord||FXO).slice()})),outs:OUTS.map(s=>({name:s.name,dest:s.dest,ord:(s.ord||FXO).slice()})),pads:PADS.map(p=>({name:p.name,gen:p.gen,mode:p.mode,cut:p.cut,choke:p.choke,vfx:p.vfx,snd:p.snd,col:p.col,act:JSON.parse(JSON.stringify(p.act)),ord:(p.h.ord||FXO).slice()}))};
  for(const id in P){const p=P[id];if(!p.trig&&p.val!==p.def)o.p[id]=+p.val.toFixed(5);}return o;}
const ordOk=a=>{if(!Array.isArray(a))return null;const o=a.filter((k,i)=>FXD[k]&&a.indexOf(k)===i);for(const k of FXO)if(!o.includes(k))o.push(k);return o.join()===FXO.join()?null:o;};
function applySnap(o){if(!o||typeof o!=='object'||typeof o.p!=='object')return false;for(const id in P){const p=P[id];if(p.trig)continue;const v=o.p[id];p.set(typeof v==='number'&&isFinite(v)?v:p.def);}
  if(Number.isInteger(o.nIn))nIn=clamp(o.nIn,2,MAXCH);if(Number.isInteger(o.nOut))nOut=clamp(o.nOut,2,MAXCH);
  if(Array.isArray(o.ins))o.ins.forEach((d,i)=>{const s=INS[i];if(!s||!d)return;s.ord=ordOk(d.ord);if(typeof d.name==='string'){s.name=d.name.slice(0,14);if(s.nm)s.nm.textContent=s.name;}if(Number.isInteger(d.src)&&SRC[d.src])s.src=d.src;if(Array.isArray(d.sends))for(let j=0;j<MAXCH;j++)setSend(i,j,!!d.sends[j]);if(Number.isInteger(d.test)&&TEST[d.test]!=null)setTest(s,i<nIn?d.test:0);});
  if(Array.isArray(o.outs))o.outs.forEach((d,i)=>{const s=OUTS[i];if(!s||!d)return;s.ord=ordOk(d.ord);if(typeof d.name==='string'){s.name=d.name.slice(0,14);if(s.nm)s.nm.textContent=s.name;}if(Number.isInteger(d.dest)&&DEST[d.dest])s.dest=d.dest;});
  if(Array.isArray(o.pads))o.pads.forEach((d,i)=>{const p=PADS[i];if(!p||!d)return;padStop(p);p.h.ord=ordOk(d.ord);if(typeof d.name==='string')p.name=d.name.slice(0,18);if(d.name===''&&d.gen===''){p.buf=null;p.rbuf=null;p.pk=null;}if(typeof d.gen==='string'&&(d.gen===''||PGEN[d.gen])){if(d.gen!==p.gen){p.buf=null;p.rbuf=null;p.pk=null;}p.gen=d.gen;}const lm={retrig:'oneshot',overlap:'oneshot',hold:'gate'}[d.mode]||d.mode;if(MODES[lm])p.mode=lm;p.cut=d.mode==='overlap'?false:d.cut!==false;p.choke=d.choke===true;p.actOn=false;p.run=null;p.el&&p.el.classList.remove('act');if(d.act&&Array.isArray(d.act.ch)&&Array.isArray(d.act.steps)){const N=(v,a,b,df)=>typeof v==='number'&&isFinite(v)?clamp(v,a,b):df;p.act={ch:d.act.ch.filter(x=>Number.isInteger(x)&&x>=0&&x<MAXCH),outs:(Array.isArray(d.act.outs)?d.act.outs:[]).filter(x=>Number.isInteger(x)&&x>=0&&x<MAXCH),lasts:N(d.act.lasts,0,30,0),end:d.act.end==='fade'?'fade':'cut',self:d.act.self===true,fade:N(d.act.fade,.1,10,1.5),steps:d.act.steps.slice(0,4).filter(x=>x&&SK[x.kind]).map(x=>({kind:x.kind,at:N(x.at,0,30,0),stack:String(x.stack||'All off'),fin:N(x.fin,0,10,0),semi:N(x.semi,-12,12,-12),over:N(x.over,.1,20,1.5),curve:CURV[x.curve]?x.curve:'lin',fx:FXD[x.fx]?x.fx:'eq',prm:FXD[FXD[x.fx]?x.fx:'eq'].p.some(q=>q[0]===x.prm)?x.prm:FXD[FXD[x.fx]?x.fx:'eq'].p[0][0],from:N(x.from,-1e5,1e5,0),to:N(x.to,-1e5,1e5,0),pts:Array.isArray(x.pts)?x.pts.slice(0,12).filter(q=>Array.isArray(q)&&q.length===2).map(q=>[N(q[0],0,1,0),N(q[1],0,1,0)]):null})).map(x=>{if(x.curve==='pts'&&(!x.pts||x.pts.length<2))x.curve='lin';return x;})};}if(VFX[d.vfx])p.vfx=d.vfx;p.snd=d.snd!==false;if(/^#[0-9a-f]{6}$/i.test(d.col))p.col=d.col;if(p.el)padDraw(p);});
  setMon(Number.isInteger(o.mon)?clamp(o.mon,0,nOut-1):5);if(o.dev===0||o.dev===1)M.dev=o.dev;for(const s of [...INS,...OUTS,...PADS.map(p=>p.h)])rechain(s);buildRows();selUpd();return true;}
let SC=[],scI=0;
function initScenes(){INS.forEach(s=>setTest(s,0));const base=snap();const clean=JSON.parse(JSON.stringify(base));clean.p={};clean.ins.forEach(x=>x.test=0);clean.pads=clean.pads.map((x,i)=>({name:'',gen:'',mode:'oneshot',cut:true,choke:false,vfx:'none',snd:true,col:PCOL[i%8],act:{ch:[0],lasts:0,end:'cut',fade:1.5,steps:[]}}));const mk=(n,f)=>{applySnap(base);f();const s=snap();return{name:n,fac:1,d:s};};const q=(id,v)=>P[id].set(v);
  SC=[{name:'Clean Slate',fac:1,d:clean},{name:'Demo: Streamer',fac:1,d:base},
   mk('Just Chatting',()=>{q('in1.mute',1);q('in3.fader',.42);q('in0.reverb.on',1);q('in0.reverb.wet',12);}),
   mk('Late Night Quiet',()=>{q('m.fader',.55);q('in1.fader',.48);q('in0.comp.thr',-30);q('in6.fader',.5);}),
   mk('Villain Arc',()=>{q('in0.devil.on',1);q('in0.reverb.on',1);q('in0.reverb.decay',3.2);q('in0.reverb.wet',28);})];
  try{const u=JSON.parse(localStorage.getItem('streameowr.scenes')||'[]');if(Array.isArray(u))u.forEach(x=>{if(x&&typeof x.name==='string'&&x.d)SC.push({name:x.name.slice(0,30),d:x.d});});}catch(e){}
  applySnap(clean);scI=0;scShow();}
function scStore(){try{localStorage.setItem('streameowr.scenes',JSON.stringify(SC.filter(s=>!s.fac)));}catch(e){}}
function scShow(){$('#scName').textContent=SC[scI].name;}
function scLoad(i){scI=(i+SC.length)%SC.length;applySnap(SC[scI].d);scShow();info('SCENE',SC[scI].name.toUpperCase().slice(0,14),SC[scI].fac?'factory scene':'your scene');}
$('#scP').onclick=()=>scLoad(scI-1);$('#scN').onclick=()=>scLoad(scI+1);$('#scName').onclick=()=>menu(SC.map((s,i)=>[s.name+(s.fac?'  ·  factory':''),()=>scLoad(i),i===scI]),$('#scene'));
function scSaveNew(name){if(!name)return;SC.push({name:name.slice(0,30),d:snap()});scI=SC.length-1;scStore();scShow();toast('Saved scene: '+name);}
$('#scSave').onclick=()=>{const s=SC[scI];if(s.fac){askText('Factory scenes stay as they are. Name for your copy',s.name+' (mine)',scSaveNew);return;}
  const d=dlg(`<h2>SAVE SCENE</h2><p>Overwrite <b>${esc(s.name)}</b>, or save a new one?</p><div class="bar"><div class="hb go" id="s1">OVERWRITE</div><div class="hb" id="s2">SAVE AS NEW</div><div class="hb" id="s3">CANCEL</div></div>`);
  d.querySelector('#s1').onclick=()=>{s.d=snap();scStore();closeDlg();toast('Scene overwritten');};d.querySelector('#s2').onclick=()=>askText('Name for the new scene',s.name+' 2',scSaveNew);d.querySelector('#s3').onclick=closeDlg;};
function scenesDlg(){const d=dlg(`<h2>SCENES</h2><div class="lst">${SC.map((s,i)=>`<b data-i="${i}" class="${i===scI?'on':''}">${esc(s.name)}${s.fac?'<small>FACTORY</small>':''}</b>`).join('')}</div>
  <div class="bar"><div class="hb" id="c1">RENAME</div><div class="hb" id="c2">DELETE</div><div class="hb" id="c3">EXPORT</div><div class="hb" id="c4">IMPORT</div><div class="hb" id="c5">IMPORT A FILE…</div></div><textarea id="ct" rows="6" style="margin-top:8px" placeholder="Export puts the scene here as text. To import, paste a scene here and press IMPORT."></textarea>`);
  d.querySelectorAll('.lst b').forEach(b=>b.onclick=()=>{scLoad(+b.dataset.i);scenesDlg();});const cur=SC[scI];
  d.querySelector('#c1').onclick=()=>{if(cur.fac)return toast('Factory scenes cannot be renamed. Save a copy first.');askText('Rename scene',cur.name,v=>{if(v){cur.name=v.slice(0,30);scStore();scShow();}scenesDlg();});};
  d.querySelector('#c2').onclick=()=>{if(cur.fac)return toast('Factory scenes cannot be deleted.');SC.splice(scI,1);scI=0;scStore();scLoad(0);scenesDlg();};
  d.querySelector('#c3').onclick=()=>{const t=d.querySelector('#ct');t.value=JSON.stringify({streameowr:1,name:cur.name,d:snap()});t.select();try{navigator.clipboard.writeText(t.value).then(()=>toast('Scene copied'),()=>{});}catch(e){}};
  d.querySelector('#c5').dataset.tip='Scene files end in .streameowr. In the installed app, Export also writes such a file.';d.querySelector('#c5').onclick=()=>{$('#sfile').onchange=e=>{const f=e.target.files[0];e.target.value='';if(!f)return;const r=new FileReader();r.onload=()=>{d.querySelector('#ct').value=r.result;d.querySelector('#c4').click();};r.readAsText(f);};$('#sfile').click();};
  d.querySelector('#c4').onclick=()=>{try{const o=JSON.parse(d.querySelector('#ct').value);if(!o||o.streameowr!==1||typeof o.d!=='object'||typeof o.d.p!=='object')throw 0;SC.push({name:String(o.name||'Imported').slice(0,30),d:o.d});scStore();scLoad(SC.length-1);scenesDlg();toast('Scene imported');}catch(e){toast('That text is not a Streameowr scene');}};}
$('#bScn').onclick=scenesDlg;

/* ---------- settings, guide, about ---------- */
const THEMES=[['purr','PurrOne'],['navy','Neon Navy'],['soda','Purple Soda Pop'],['paw','Pawphet'],['retro','Retro'],['rose','Rose Gold']];
function setTheme(t,m){if(!THEMES.some(x=>x[0]===t))t='purr';SET.theme=t;if(m)SET.mode=m;WIN.dataset.theme=t;WIN.dataset.mode=SET.mode;saveSet();const n=THEMES.find(x=>x[0]===t)[1];$('#thN').textContent=n;$('#mdD').classList.toggle('on',SET.mode==='dark');$('#mdL').classList.toggle('on',SET.mode==='light');}
{const st=d=>{const i=THEMES.findIndex(x=>x[0]===SET.theme);const t=THEMES[(i+d+THEMES.length)%THEMES.length];setTheme(t[0]);info('COLOURS',t[1].toUpperCase(),SET.mode+' version');};$('#thP').onclick=()=>st(-1);$('#thX').onclick=()=>st(1);$('#thN').onclick=()=>menu(THEMES.map(t=>[t[1],()=>setTheme(t[0]),t[0]===SET.theme]),$('#thN'));$('#mdD').onclick=()=>setTheme(SET.theme,'dark');$('#mdL').onclick=()=>setTheme(SET.theme,'light');}
$('#bSet').onclick=function settings(){const maps=Object.keys(SET.midi);const d=dlg(`<h2>SETTINGS</h2>
  <div class="kv">COLOURS <div class="sel" id="st"></div></div><div class="kv">LIGHT OR DARK <div class="sel" id="sm"></div></div><div class="kv">INFO BUBBLES <div class="sel" id="sb"></div></div><div class="kv">DISPLAY SHOWS <div class="sel" id="sdp"></div></div><div class="kv">UPDATES <div class="sel" id="sup"></div></div><div class="kv">VERSION <b>${VER} · update checks run in the installed app</b></div>
  <div class="kv">AUDIO DEVICE <div class="sel" id="sd"></div></div><div class="kv">SAMPLE RATE <b>${(ctx.sampleRate/1000).toFixed(1)} kHz</b></div><div class="kv">BUFFER <div class="sel" id="sf"></div></div>
  <div class="kv">INPUT CHANNELS <b>${nIn} (use − and + on the row)</b></div><div class="kv">OUTPUT CHANNELS <b>${nOut} (use − and + on the row)</b></div>
  <h2 style="margin-top:14px;font-size:15px">MIDI LINKS (${maps.length})</h2><div class="lst" style="max-height:170px;overflow:hidden">${maps.slice(0,12).map(k=>`<b data-k="${k}">${esc(midiName(k))} → ${esc(P[SET.midi[k]]?P[SET.midi[k]].full():'?')} <small>✕</small></b>`).join('')||'<p>None yet. Press MIDI, click a control, move something on your controller.</p>'}</div>
  <div class="bar"><div class="hb" id="mc">CLEAR ALL MIDI LINKS</div><div class="hb" id="ba">BRING EVERYTHING BACK</div></div>`);
  selBox(d.querySelector('#st'),()=>THEMES.map(t=>t[1]),()=>THEMES.findIndex(t=>t[0]===SET.theme),i=>setTheme(THEMES[i][0]));selBox(d.querySelector('#sm'),()=>['Dark','Light'],()=>SET.mode==='light'?1:0,i=>setTheme(SET.theme,i?'light':'dark'));selBox(d.querySelector('#sb'),()=>['Off','On'],()=>SET.tips?1:0,i=>{SET.tips=!!i;saveSet();});
  let dev=0,buf=1;selBox(d.querySelector('#sd'),()=>['System default','Any sound card you plug in','Add or remove inputs and outputs freely'],()=>dev,i=>{dev=i;});selBox(d.querySelector('#sf'),()=>['64 samples','128 samples','256 samples','512 samples'],()=>buf,i=>{buf=i;});
  {const dk=Object.keys(DMODES);const e=d.querySelector('#sdp');e.dataset.tip='What the display shows when you are not touching anything. You can also click the display itself, or drop a picture or GIF on it.';selBox(e,()=>dk.map(k=>DMODES[k]),()=>dk.indexOf(SET.disp),i=>{const k=dk[i];if(k==='pic'&&!DPIC){$('#dfile').click();return;}SET.disp=k;saveSet();});const u=d.querySelector('#sup');u.dataset.tip='The installed app can ask GitHub whether a newer version exists. It sends nothing about you. A dot on SETTINGS shows when there is one.';selBox(u,()=>['Only when I ask','Check when the app starts'],()=>SET.upd?1:0,i=>{SET.upd=i;saveSet();});d.querySelector('#ba').dataset.tip='Docks the sound pads and the video side back into the main window.';d.querySelector('#ba').onclick=dockAll;}
  d.querySelectorAll('[data-k]').forEach(b=>b.onclick=()=>{delete SET.midi[b.dataset.k];saveSet();markMapped();settings();});d.querySelector('#mc').onclick=()=>{SET.midi={};saveSet();markMapped();settings();};};
$('#bGuide').onclick=()=>dlg(`<h2>GUIDE</h2><ul>
 <li><b>Top row</b> is what comes in. <b>Middle row</b> is the mixes going out. <b>Bottom</b> is the sound pads. <b>Right</b> is the display, the buttons and the master.</li>
 <li>Each channel: GAIN, HIGH, MID, LOW, name, fader, meter, M (mute), S (solo or listen), FX.</li>
 <li><b>FX</b> opens the effects right beside the channel. Click a name to see it, click it again to switch it on. The order runs left to right and the limiter is always last.</li>
 <li><b>ROUTING</b> shows in plain rows where each input comes from, which outputs it feeds, and under which name each output shows up in OBS, Streamlabs, Discord or a DAW.</li>
 <li><b>Pads</b> play like drum pads. Hold pads sound only while pressed, one shots play through, pressing again cuts and restarts (or layers, your choice). Drop a sound file on a pad. Right click or ⋯ opens the menu and the sound editor: trim, fades, level, pitch, reverse, normalize, replace, delete.</li>
 <li><b>Presets</b>: every effects view has presets for the one effect and STACK presets for the whole chain. The ⏻ button on a channel switches all its effects on or off.</li>
 <li><b>Actions</b> are quick, DAW-like automations on a pad: one press brings effects in or moves any control of any effect along a curve, on the channels you choose, for as long as you set, then cuts or fades back. Pick a preset (tape stop, drenched in echo, ensemble swell) or build steps and draw curves in the pad editor under ACTION.</li>
 <li><b>Detach</b> the sound pads or the video side with ⧉ to put them on another monitor. Drag them back to the edge, press DOCK, double click their title, or use BRING EVERYTHING BACK in Settings.</li>
 <li><b>The display</b>: click it to choose what it shows, or drop a picture or GIF on it.</li>
 <li><b>MIDI</b>: press MIDI, click any control, move something on your controller.</li>
 <li><b>VIDEO</b>: game and camera pictures, and the program picture with a movable webcam box, text and visual effects.</li>
 <li>Drag knobs up and down. Shift is fine. Double click resets. The mouse wheel works too.</li>
 <li>Keys: 1 to 8 and Q to I play the pads · Space stops all pads · M is MIDI learn · R is routing · V is video · Esc closes things.</li>
 <li>Drag any edge or corner to resize. Double click the wood to go back to the default size.</li></ul>`);
$('#bAbout').onclick=()=>dlg(`<h2>ABOUT &amp; SUPPORT</h2><p><b>Streameowr ${VER}</b> by Studio 87, part of the cat suite.</p><p>Free and open source (AGPL-3.0-or-later). It collects nothing and never goes online.</p>
 <p>Scenes are kept in the Studio 87 / Streameowr folder of your user account, and stay there if you uninstall unless you choose to delete them.</p>
 <p>Windows, macOS and Linux. Installers work offline and come with an uninstaller.</p><div class="bar"><a class="hb go" href="https://ko-fi.com/studio87" target="_blank" rel="noopener" style="text-decoration:none">♥ SUPPORT ON KO-FI</a><a class="hb" href="https://github.com/SpeakingColors/Streameowr" target="_blank" rel="noopener" style="text-decoration:none;color:var(--text)">SOURCE CODE</a></div>`);

/* ---------- keys ---------- */
document.addEventListener('keydown',e=>{if(e.target.tagName==='INPUT'||e.target.tagName==='TEXTAREA'||e.repeat||e.ctrlKey||e.metaKey)return;const k=e.key.toUpperCase();
  if(e.key==='Escape'){closeDlg();closeMenu();if(learn)setLearnMode(false);return;}if($('#ov').style.display==='flex')return;
  const i=KEYS.indexOf(k);if(i>=0){PADS[i].p.set(1);return;}if(e.key===' '){e.preventDefault();padStopAll();return;}if(k==='M')setLearnMode(!learn);if(k==='R')setView(view==='mix'?'rt':'mix');if(k==='V')$('#bVid').click();});
document.addEventListener('keyup',e=>{const i=KEYS.indexOf(e.key.toUpperCase());if(i>=0)PADS[i].p.set(0);});
document.addEventListener('contextmenu',e=>{if(!e.target.closest('input,textarea'))e.preventDefault();});

/* ---------- the frame loop: meters, gates, displays, pictures. Pauses when the window is hidden. ---------- */
let lastT=0,load=0;
function frame(t){requestAnimationFrame(frame);if(document.hidden)return;const t0=performance.now();const on=ctx.state==='running';
  const each=(s,vis)=>{const db=on&&vis?peakDb(s.an):-120;s.lvl=Math.max(db,s.lvl-1.3);if(db>=s.hold){s.hold=db;s.holdT=t;}else if(t-s.holdT>1400)s.hold-=1;
    const g=s.fx.gate;if(on&&g.node&&g.p.on.val)g.node.tick(peakDb(s.anPre));
    if(vis&&s.g&&view==='mix'){s.g.clearRect(0,0,27,s.H);drawMeter(s.g,0,8,s.H,s.lvl,s.hold);meterScale(s.g,9,s.H,[0,-12,-24,-48]);}if(vis&&s.fxOpen&&s.fg&&view==='mix')drawFx(s);};
  INS.forEach((s,i)=>each(s,i<nIn));OUTS.forEach((s,i)=>each(s,i<nOut));
  if(M.g){const H=M.H;[M.aL,M.aR].forEach((a,i)=>{const db=on?peakDb(a):-120;M.pk[i]=Math.max(db,M.pk[i]-1.1);if(db>M.hold[i])M.hold[i]=db;});M.g.clearRect(0,0,70,H);drawMeter(M.g,0,16,H,M.pk[0],M.hold[0]);drawMeter(M.g,19,16,H,M.pk[1],M.hold[1]);
    M.g.font='600 8px "JetBrains Mono", monospace';M.g.textBaseline='middle';for(const d of [6,0,-6,-12,-18,-24,-36,-48,-60]){const y=MY(d,H);M.g.fillStyle=d>=0?'#FF7BB1':d>=-12?'#CD92FE':'#6CC9F5';M.g.fillRect(37,y-.5,4,1);M.g.fillText((d>0?'+':'')+d,44,y);}
    if(t-lastT>120){lastT=t;const f=v=>v<-90?'-inf':v.toFixed(1)+' dB';const a=$('#pkL'),b=$('#pkR');a.textContent=f(M.hold[0]);b.textContent=f(M.hold[1]);[a,b].forEach((e,i)=>e.style.color=M.hold[i]>=0?'#FF1383':M.hold[i]>-12?'#A43DFF':'#6CC9F5');$('#cpu').firstChild.style.width=clamp(load*6,2,100)+'%';}}
  for(const pd of PADS){if(pd.el&&pd.voices.length){const u=pd.el.lastChild;if(u)u.style.width=(pd.mode==='loop'?100:clamp((t0-pd.t0)/1000/pd.dur,0,1)*100)+'%';}else if(pd.el&&pd.el.lastChild&&pd.el.lastChild.style.width!=='0px')pd.el.lastChild.style.width='0px';}
  if(videoOn){if(progOn&&PROG.g)drawProg(PROG.g,640,360,t);for(const v of VT)if(v.g)drawSrc(v.g,640,360,t,v);}
  const idle=t0-infoT>4000;if(idle){const d=new Date(),p=n=>String(n).padStart(2,'0'),m=SET.disp,st=nIn+' IN · '+nOut+' OUT · '+(on?'AUDIO RUNNING':'PRESS START AUDIO');INFO=m==='scene'?{a:'SCENE',b:SC[scI].name.toUpperCase(),c:st}:m==='text'?{a:'STREAMEOWR',b:SET.dtext||'HELLO',c:st}:{a:'STREAMEOWR · '+SC[scI].name.toUpperCase(),b:p(d.getHours())+':'+p(d.getMinutes())+':'+p(d.getSeconds()),c:st};}
  drawInfo(on,idle,t0);actTick(t);for(const pd of PADS){const gt=pd.h.fx.gate;if(on&&gt.node&&gt.p.on.val)gt.node.tick(peakDb(pd.h.anPre));}
  if(PEDIT&&$('#ov').style.display==='flex'){PEDIT.draw();if(PEDIT.pd.h.fg)drawFx(PEDIT.pd.h);}
  if(MENUM){const m=MENUM,d=on?peakDb(m.host.anPost):-120;m.l=Math.max(d,m.l-1.5);const g=m.g,X=v=>(clamp(v,-60,6)+60)/66*250;g.fillStyle='#000';g.fillRect(0,0,250,12);const x=X(m.l);g.fillStyle='#6CC9F5';g.fillRect(0,2,Math.min(x,X(-12)),8);if(x>X(-12)){g.fillStyle='#A43DFF';g.fillRect(X(-12),2,Math.min(x,X(0))-X(-12),8);}if(x>X(0)){g.fillStyle='#FF1383';g.fillRect(X(0),2,x-X(0),8);}for(const v of [-48,-24,-12,0]){num(g,v,X(v)+2,9,'#ffffffaa');}}
  load+= (performance.now()-t0-load)*.05;}
M.clickReset=()=>{M.hold=[-120,-120];};
let IG=null;const IW=274,IH=148;
function drawInfo(on,idle,t){if(!IG)IG=sizeCanvas($('#icv'),IW,IH);const g=IG;if(idle&&SET.disp==='pic'&&DPIC){drawPic(g,t);return;}const big=idle&&SET.disp==='scope';scopeBg(g,IW,IH,.45);const y0=big?IH/2:112,A=big?44:30;g.strokeStyle='rgba(46,104,92,.55)';g.beginPath();g.moveTo(0,y0+.5);g.lineTo(IW,y0+.5);g.stroke();
  if(on){M.aL.getFloatTimeDomainData(W1);let st=0;for(let i=1;i<400;i++)if(W1[i-1]<=0&&W1[i]>0){st=i;break;}g.beginPath();for(let x=0;x<IW;x+=2){const y=y0-clamp(W1[st+x*2]||0,-1,1)*A*1.6;x?g.lineTo(x,y):g.moveTo(x,y);}glow(g,'#5ff0d0',2,12);}
  else{g.beginPath();g.moveTo(0,y0);g.lineTo(IW,y0);glow(g,'#5ff0d0',1.5,8);}
  if(big){lab(g,'MASTER',IW-44,IH-6,'#FFD100',9);return;}
  g.fillStyle='#040908';g.globalAlpha=.55;g.fillRect(0,0,IW,74);g.globalAlpha=1;
  let a=INFO.a;g.font='800 12px "Barlow Condensed", sans-serif';while(a.length>4&&g.measureText(a).width>IW-22)a=a.slice(0,-2);g.fillStyle='#FFA600';g.fillText(a,11,19);
  let b=INFO.b,fs=32;g.font='700 '+fs+'px "JetBrains Mono", monospace';while(fs>14&&g.measureText(b).width>IW-22){fs-=2;g.font='700 '+fs+'px "JetBrains Mono", monospace';}g.fillStyle='#7ff7dc';g.shadowColor='#02EBBA';g.shadowBlur=14;g.fillText(b,11,54);g.shadowBlur=0;
  let c=INFO.c;g.font='700 10.5px "Barlow Condensed", sans-serif';while(c.length>4&&g.measureText(c).width>IW-22)c=c.slice(0,-2);g.fillStyle='#CD92FE';g.fillText(c.toUpperCase(),11,70);
  num(g,'+1',3,y0-A+2,'#6CC9F5');num(g,'-1',3,y0+A+2,'#6CC9F5');lab(g,'MASTER',IW-44,IH-6,'#FFD100',9);}

/* ---------- start ---------- */
setTheme(SET.theme);buildPads();buildMaster();buildRows();
{const z=$('#mz'),H=z.offsetHeight;M.H=H;M.g=sizeCanvas(M.cv,70,H);M.cv.addEventListener('click',M.clickReset);}
/* first scene: voice chain on the mic, limiter on the stream mix, no test sounds: channels are silent until something real, or a test sound picked in ROUTING, feeds them */
P['in0.eq.on'].set(1);P['in0.eq.lg'].set(-3);P['in0.eq.lf'].set(90);P['in0.eq.hg'].set(2.5);P['in0.comp.on'].set(1);P['in0.limit.on'].set(1);P['out0.limit.on'].set(1);P['in1.fader'].set(.6);P['in3.fader'].set(.5);P['in6.fader'].set(.7);
initScenes();setMon(5);layout();pwrUpd();markMapped();
if(document.fonts){['800 12px "Barlow Condensed"','700 12px "Barlow Condensed"','600 12px "JetBrains Mono"','700 12px "JetBrains Mono"'].forEach(f=>{try{document.fonts.load(f);}catch(e){}});document.fonts.ready.then(()=>{layout();});}
info('STREAMEOWR','CLEAN SLATE','pick the Demo scene with ► for ready-made pads and a voice chain');requestAnimationFrame(frame);
window.__S={P,INS,OUTS,PADS,SC,M,ctx};
