'use strict';
/* Streameowr interface and browser sound engine. Studio 87. AGPL-3.0-or-later. No network, no data collection. */
const $=s=>document.querySelector(s), WIN=$('#win'), STAGE=$('#stage');
const h=(t,c,html,par)=>{const e=document.createElement(t);if(c)e.className=c;if(html!=null)e.innerHTML=html;if(par)par.appendChild(e);return e;};
const clamp=(v,a,b)=>v<a?a:v>b?b:v, db2lin=d=>Math.pow(10,d/20), lin2db=l=>l>1e-6?20*Math.log10(l):-120;
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const MAXCH=12, VER='0.1.0';
const SET={theme:'soda',tips:true,midi:{},dock:'right'};
try{Object.assign(SET,JSON.parse(localStorage.getItem('streameowr.settings')||'{}'));}catch(e){}
const saveSet=()=>{try{localStorage.setItem('streameowr.settings',JSON.stringify(SET));}catch(e){}};
let zoom=1,view='mix',learn=false,learnTgt=null,nIn=8,nOut=8,videoOn=false,progOn=true;

/* ---------- info display, history, toast ---------- */
let infoT=0;const HIST=[];
function info(a,b,c){$('#i1').textContent=a;$('#i2').textContent=b;$('#i3').textContent=c||'';infoT=performance.now();}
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
  k.upd=()=>{k.style.setProperty('--v',p.norm().toFixed(4));if(em)em.textContent=p.fmt(p.val);};p.els.push(k);k.upd();bindCtl(k,p);dragCtl(k,p,'y',()=>150);if(tip)w.dataset.tip=tip;return w;}
function fader(p,par,tip){const f=h('div','fd','<b></b>',par),b=f.firstChild;f.upd=()=>{const H=f.offsetHeight||100,ch=b.offsetHeight||20;b.style.top=((1-p.norm())*(H-ch))+'px';};
  p.els.push(f);bindCtl(f,p);dragCtl(f,p,'y',()=>(f.offsetHeight||100)-20);if(tip)f.dataset.tip=tip;return f;}
function hslider(p,par,label){const r=h('div','hs',null,par);h('span',null,label,r);const s=h('div','hsl','<b></b>',r),em=h('em',null,'',r);
  s.upd=()=>{s.firstChild.style.left=(p.norm()*100)+'%';em.textContent=p.fmt(p.val);};p.els.push(s);s.upd();bindCtl(s,p);dragCtl(s,p,'x',()=>s.offsetWidth||200);return r;}
function toggle(p,el){el.upd=()=>el.classList.toggle('on',!!p.val);p.els.push(el);el.upd();bindCtl(el,p);el.addEventListener('click',()=>{if(learn)return;ensureAudio();p.set(p.val?0:1,true);});return el;}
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
function pwrUpd(){const on=ctx.state==='running';$('#pwr').classList.toggle('on',on);$('#pwr').textContent=on?'■ AUDIO ON':'▶ START AUDIO';$('#eState').textContent=on?'running':'stopped';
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
const FXO=['gate','eq','deess','comp','pitch','robot','devil','chorus','delay','reverb','clip','limit'];
const FXD={
 gate:{n:'Noise Gate',c:'#6CC9F5',p:[['thr','THRESH',-80,0,-45,'dB'],['range','RANGE',0,80,40,'dB'],['rel','RELEASE',20,1000,180,'ms',1]],tip:'Closes the channel when you are not talking, so keyboard and room noise stay out.'},
 eq:{n:'Equalizer',c:'#02EBBA',p:[['lf','LOW',30,400,100,'Hz',1],['mf','LO MID',150,2000,500,'Hz',1],['hf','HI MID',1000,10000,3000,'Hz',1],['tf','HIGH',3000,16000,9000,'Hz',1],['mq','LO MID Q',.3,8,1,'',1],['lg','LOW',-15,15,0,'dB'],['mg','LO MID',-15,15,0,'dB'],['hg','HI MID',-15,15,0,'dB'],['tg','HIGH',-15,15,0,'dB'],['hq','HI MID Q',.3,8,1,'',1]],tip:'Four bands. Drag the dots on the curve or use the knobs.'},
 deess:{n:'De-Esser',c:'#FFD100',p:[['freq','FREQ',3000,10000,6000,'Hz',1],['thr','THRESH',-60,0,-32,'dB'],['amt','AMOUNT',2,12,6,':1']],tip:'Tames sharp S and T sounds without dulling the voice.'},
 comp:{n:'Compressor',c:'#A43DFF',p:[['thr','THRESH',-60,0,-22,'dB'],['ratio','RATIO',1,20,3.5,':1',1],['att','ATTACK',.1,100,8,'ms',1],['rel','RELEASE',20,1000,160,'ms',1],['knee','KNEE',0,30,12,'dB'],['makeup','MAKEUP',0,24,4,'dB'],['dry','DRY',0,100,0,'%'],['wet','WET',0,100,100,'%']],tip:'Evens out loud and quiet moments so the voice sits steady.'},
 pitch:{n:'Voice Pitch',c:'#FF7BB1',p:[['semi','PITCH',-12,12,4,'st'],['dry','DRY',0,100,0,'%'],['wet','WET',0,100,100,'%']],tip:'Moves the voice up or down, from deep to chipmunk.'},
 robot:{n:'Robot Voice',c:'#6CC9F5',p:[['freq','CARRIER',20,400,70,'Hz',1],['metal','METAL',0,90,55,'%'],['tone','TONE',800,12000,5000,'Hz',1],['dry','DRY',0,100,0,'%'],['wet','WET',0,100,100,'%']],tip:'A smooth, musical robot: ring tone plus a metal resonance.'},
 devil:{n:'Evil Devil Voice',c:'#FF1383',p:[['semi','PITCH',-12,-1,-6,'st'],['growl','GROWL',0,100,35,'%'],['dark','DARK',600,12000,3200,'Hz',1],['dry','DRY',0,100,15,'%'],['wet','WET',0,100,100,'%']],tip:'Deep, dark and growly. Keep a little Dry in for words to stay clear.'},
 chorus:{n:'Chorus',c:'#CD92FE',p:[['rate','RATE',.05,5,.6,'Hz',1],['depth','DEPTH',0,100,45,'%'],['dry','DRY',0,100,100,'%'],['wet','WET',0,100,50,'%']],tip:'Wide, silky doubling.'},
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
 delay(){const o=wetdry(),d=ctx.createDelay(1.5),fb=G(.35),lp=BQ('lowpass',4500,.7);o.in.connect(d);d.connect(lp);lp.connect(fb);fb.connect(d);lp.connect(o.wet);
  o.set=(k,v)=>{if(k==='time')sm(d.delayTime,v/1000,.05);if(k==='fb')sm(fb.gain,v/100);if(k==='tone')sm(lp.frequency,v);if(k==='dry')sm(o.dry.gain,v/100);if(k==='wet')sm(o.wet.gain,v/100);};return o;},
 reverb(){const o=wetdry(),pd=ctx.createDelay(.3),cv=ctx.createConvolver(),hp=BQ('highpass',180,.7),lp=BQ('lowpass',6500,.7);o.in.connect(pd);pd.connect(cv);cv.connect(hp);hp.connect(lp);lp.connect(o.wet);let t=0;
  o.set=(k,v)=>{if(k==='decay'){clearTimeout(t);t=setTimeout(()=>{cv.buffer=makeIR(v);},cv.buffer?70:0);}if(k==='pre')sm(pd.delayTime,v/1000);if(k==='locut')sm(hp.frequency,v);if(k==='hicut')sm(lp.frequency,v);if(k==='dry')sm(o.dry.gain,v/100);if(k==='wet')sm(o.wet.gain,v/100);};return o;},
 clip(){const o={in:G(),out:G()},pre=G(),ws=ctx.createWaveShaper(),post=G();ws.oversample='4x';ws.curve=clipCurve(.6);o.in.connect(pre);pre.connect(ws);ws.connect(post);post.connect(o.out);
  o.set=(k,v)=>{if(k==='drive')sm(pre.gain,db2lin(v)*.5);if(k==='ceil')sm(post.gain,db2lin(v));if(k==='soft')ws.curve=clipCurve(v/100);};return o;},
 limit(){const o={in:G(),out:G()},pre=G(),c=ctx.createDynamicsCompressor();c.knee.value=0;c.ratio.value=20;c.attack.value=.001;o.in.connect(pre);pre.connect(c);c.connect(o.out);o.c=c;
  o.set=(k,v)=>{if(k==='gain')sm(pre.gain,db2lin(v));if(k==='ceil')sm(c.threshold,v);if(k==='rel')sm(c.release,v/1000);};o.gr=()=>c.reduction;return o;}};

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
  s.input.connect(s.trim);s.trim.connect(s.lo);s.lo.connect(s.mid);s.mid.connect(s.hi);s.hi.connect(s.cin);s.cin.connect(s.cout);s.cout.connect(s.fad);s.fad.connect(s.mute);s.mute.connect(s.an);s.cin.connect(s.anPre);s.cout.connect(s.anPost);
  const o={own:own(s)};
  s.p={trim:param(sid+'.trim','GAIN',-24,24,0,'dB',o),hi:param(sid+'.hi','HIGH',-15,15,0,'dB',o),mid:param(sid+'.mid','MID',-15,15,0,'dB',o),lo:param(sid+'.lo','LOW',-15,15,0,'dB',o),
    fad:param(sid+'.fader','Fader',0,1,.75,'',{own:own(s),fmt:fadFmt}),mute:param(sid+'.mute','Mute',0,1,0,'',{tog:1,own:own(s)}),solo:param(sid+'.solo',kind==='in'?'Solo':'Listen',0,1,0,'',{tog:1,own:own(s)})};
  s.p.trim.cb.push(v=>sm(s.trim.gain,db2lin(v)));s.p.hi.cb.push(v=>sm(s.hi.gain,v));s.p.mid.cb.push(v=>sm(s.mid.gain,v));s.p.lo.cb.push(v=>sm(s.lo.gain,v));
  s.p.fad.cb.push(v=>sm(s.fad.gain,fad2lin(v)));s.p.mute.cb.push(updMutes);
  s.p.solo.cb.push(v=>{if(kind==='out'){if(v){OUTS.forEach(x=>{if(x!==s&&x.p.solo.val)x.p.solo.set(0);});setMon(i);}else if(M.src===i&&!OUTS.some(x=>x.p.solo.val)){}}updMutes();});
  for(const k of FXO){const D=FXD[k],f={k,node:null,p:{}};const fo={own:()=>s.name+' · '+D.n};
    f.p.on=param(sid+'.'+k+'.on','On',0,1,0,'',{tog:1,own:fo.own});f.p.out=param(sid+'.'+k+'.out','Output',-24,12,0,'dB',fo);
    for(const a of D.p){const pp=f.p[a[0]]=param(sid+'.'+k+'.'+a[0],a[1],a[2],a[3],a[4],a[5],{log:a[6],own:fo.own});pp.cb.push(v=>{if(f.node)f.node.set(a[0],v);});}
    f.p.out.cb.push(v=>{if(f.node)sm(f.node.out.gain,db2lin(v));});f.p.on.cb.push(()=>rechain(s));s.fx[k]=f;}
  if(kind==='in'){s.src=d[1];s.test=d[2];s.sends=[];s.sg=[];s.tsrc=null;s.fileBuf=null;}else{s.dest=d[1];s.mon=G(0);s.mute.connect(s.mon);s.mon.connect(M.in);}
  return s;}
function rechain(s){s.cin.disconnect();s.cin.connect(s.anPre);let prev=s.cin;
  for(const k of FXO){const f=s.fx[k];if(f.node)f.node.out.disconnect();if(!f.p.on.val)continue;
    if(!f.node){f.node=BUILD[k]();for(const a of FXD[k].p)f.node.set(a[0],f.p[a[0]].val);f.node.out.gain.value=db2lin(f.p.out.val);}
    prev.connect(f.node.in);prev=f.node.out;}
  prev.connect(s.cout);if(s.el){s.el.querySelector('.sb.f').classList.toggle('has',FXO.some(k=>s.fx[k].p.on.val));if(s.fxOpen)fxChips(s);}}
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

/* ---------- sound pads ---------- */
const PCOL=['#FF7BB1','#FFD100','#01FCDC','#CD92FE','#FF9000','#6CC9F5','#FF1383','#02EBBA'];
const KEYS=['1','2','3','4','5','6','7','8','Q','W','E','R','T','Y','U','I'];
const MODES={retrig:'Restart on every press',overlap:'Layer on every press',hold:'Play while held',loop:'Loop, press again to stop'};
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
 'Ta-Da':()=>gen(1.3,t=>{const x=t<.14?t:t-.14,c=t<.14?[392,493.9,587.3]:[523.3,659.3,784];let v=0;for(const f of c)v+=saw(t,f);return Math.tanh(v*.5)*.42*Math.exp(-x*(t<.14?6:2.4));})};
const PADS=[];const PDEF=[['Air Horn','retrig','none'],['Alarm','retrig','flash'],['Ba Dum Tss','retrig','none'],['Boing','retrig','shake'],['Laser','overlap','none'],['Bleep','hold','none'],['Sad Trombone','retrig','none'],['Bass Drop','retrig','shake'],['Ding','overlap','hearts'],['Clap','overlap','none'],['Riser','retrig','none'],['Ta-Da','retrig','confetti'],['','retrig','none'],['','retrig','none'],['','retrig','none'],['','retrig','none']];
const padBus=G(.6);padBus.connect(INS[6].input);
PDEF.forEach((d,i)=>{const pd={i,name:d[0],gen:d[0],mode:d[1],vfx:d[2],snd:true,col:PCOL[i%8],buf:null,voices:[],looping:false};pd.p=param('pad'+i,'Pad',0,1,0,'',{trig:1,tog:1,own:()=>pd.name||'Pad '+(i+1)});pd.p.cb.push(v=>{if(v)padDown(pd);else padUp(pd);});PADS.push(pd);});
function padBuf(pd){if(!pd.buf&&pd.gen&&PGEN[pd.gen])pd.buf=PGEN[pd.gen]();return pd.buf;}
function padStop(pd){const t=ctx.currentTime;for(const v of pd.voices){v.g.gain.cancelScheduledValues(t);v.g.gain.setTargetAtTime(0,t,.004);try{v.n.stop(t+.03);}catch(e){}}pd.voices=[];pd.looping=false;}
function padDown(pd){ensureAudio();const empty=!pd.name&&!pd.buf;if(empty){info('PAD '+(pd.i+1),'EMPTY','drop a sound here, or right click');return;}
  if(pd.vfx!=='none')fireVfx(pd.vfx,pd);if(pd.mode==='loop'&&pd.looping){padStop(pd);pd.el.classList.remove('hit');return;}
  const buf=pd.snd?padBuf(pd):null;pd.el.classList.add('hit');pd.t0=performance.now();pd.dur=buf?buf.duration:.3;
  info('SOUND PAD '+(pd.i+1),pd.name.toUpperCase(),MODES[pd.mode]+(pd.vfx!=='none'?' · '+VFX[pd.vfx]:''));
  if(!buf){setTimeout(()=>pd.el.classList.remove('hit'),200);return;}
  if(pd.mode!=='overlap')padStop(pd);const n=ctx.createBufferSource(),g=G(1);n.buffer=buf;n.loop=pd.mode==='loop';n.connect(g);g.connect(padBus);n.start();const v={n,g};pd.voices.push(v);pd.looping=n.loop;
  n.onended=()=>{pd.voices=pd.voices.filter(x=>x!==v);if(!pd.voices.length)pd.el.classList.remove('hit');};}
function padUp(pd){if(pd.mode==='hold'){padStop(pd);pd.el.classList.remove('hit');}}
function loadFile(file,cb){if(!file)return;if(!/^audio\//.test(file.type)&&!/\.(wav|mp3|ogg|flac|m4a|aac)$/i.test(file.name)){toast('That is not a sound file');return;}
  const r=new FileReader();r.onload=()=>ctx.decodeAudioData(r.result).then(b=>cb(b,file.name.replace(/\.[^.]+$/,'').slice(0,18)),()=>toast('Could not read that sound'));r.readAsArrayBuffer(file);}
function dropZone(el,cb){el.addEventListener('dragover',e=>{e.preventDefault();el.classList.add('drop');});el.addEventListener('dragleave',()=>el.classList.remove('drop'));
  el.addEventListener('drop',e=>{e.preventDefault();el.classList.remove('drop');ensureAudio();loadFile(e.dataTransfer.files[0],cb);});}
function padDraw(pd){const e=pd.el;e.className='pad'+(pd.name?'':' empty');e.style.setProperty('--pc',pd.col);
  e.innerHTML=`<kbd>${KEYS[pd.i]}</kbd><small>${pd.mode==='retrig'?'':pd.mode.toUpperCase()}${pd.vfx!=='none'?' ✦':''}${pd.snd?'':' ∅'}</small><span>${esc(pd.name||'drop a sound')}</span><u></u>`;}
function buildPads(){const g=$('#padg');PADS.forEach(pd=>{const e=pd.el=h('div','pad',null,g);e.dataset.tip='Click to play. Keep clicking to restart it. Drop a sound file on it. Right click: rename, load, mode, visual effect, colour, clear.';padDraw(pd);bindCtl(e,pd.p);
  e.addEventListener('pointerdown',ev=>{if(learn||ev.button)return;e.setPointerCapture(ev.pointerId);padDown(pd);});e.addEventListener('pointerup',()=>padUp(pd));e.addEventListener('pointercancel',()=>padUp(pd));
  e.addEventListener('contextmenu',ev=>{ev.preventDefault();padMenu(pd,ev);});dropZone(e,(b,n)=>{padStop(pd);pd.buf=b;pd.gen='';pd.name=n;padDraw(pd);toast('Loaded on pad '+(pd.i+1)+': '+n);});});}
function padMenu(pd,ev){const it=[['Rename',()=>askText('Pad name',pd.name,v=>{pd.name=v.slice(0,18);padDraw(pd);})],['Load a sound…',()=>{fileFor=(b,n)=>{padStop(pd);pd.buf=b;pd.gen='';pd.name=n;padDraw(pd);};$('#file').click();}],
   [(pd.snd?'✓ ':'')+'Plays sound',()=>{pd.snd=!pd.snd;padDraw(pd);}],'-',...Object.keys(MODES).map(m=>[(pd.mode===m?'● ':'○ ')+MODES[m],()=>{padStop(pd);pd.mode=m;padDraw(pd);}]),'-',
   ...Object.keys(VFX).map(v=>[(pd.vfx===v?'● ':'○ ')+VFX[v],()=>{pd.vfx=v;padDraw(pd);if(v!=='none'&&!videoOn)toast('Open VIDEO to see visual effects');}]),'-',{sw:PCOL,pick:c=>{pd.col=c;padDraw(pd);}},
   ['MIDI learn this pad',()=>{setLearnMode(true);setLearn(pd.p,pd.el);}],['Clear pad',()=>{padStop(pd);pd.buf=null;pd.gen='';pd.name='';pd.vfx='none';pd.mode='retrig';padDraw(pd);}]];menu(it,ev);}
let fileFor=null;$('#file').addEventListener('change',e=>{const f=e.target.files[0];e.target.value='';if(fileFor)loadFile(f,fileFor);});

/* ---------- menus, dropdowns, tips, dialogs ---------- */
function dpos(e){const r=WIN.getBoundingClientRect();return{x:(e.clientX-r.left)/zoom,y:(e.clientY-r.top)/zoom};}
function menu(items,at){const m=$('#menu');m.innerHTML='';items.forEach(it=>{if(it==='-'){h('hr',null,null,m);return;}if(it.sw){const d=h('div','sw',null,m);it.sw.forEach(c=>{const i=h('i',null,null,d);i.style.background=c;i.onclick=()=>{it.pick(c);closeMenu();};});return;}
   const b=h('b',it[2]?'on':null,esc(it[0]),m);b.onclick=()=>{closeMenu();it[1]();};});
  m.style.display='block';let x,y;if(at.clientX!=null){const p=dpos(at);x=p.x;y=p.y;}else{const r=at.getBoundingClientRect(),w=WIN.getBoundingClientRect();x=(r.left-w.left)/zoom;y=(r.bottom-w.top)/zoom+2;m.style.minWidth=Math.max(170,r.width/zoom)+'px';}
  const W=WIN.offsetWidth,H=WIN.offsetHeight;x=Math.min(x,W-m.offsetWidth-40);y=Math.min(y,H-m.offsetHeight-8);m.style.left=Math.max(34,x)+'px';m.style.top=Math.max(4,y)+'px';}
function closeMenu(){const m=$('#menu');m.style.display='none';m.style.minWidth='';}
document.addEventListener('pointerdown',e=>{if(!e.target.closest('#menu'))closeMenu();},true);
const SELS=[];function selBox(el,opts,get,pick){el.upd=()=>{const o=opts();el.textContent=o[get()]!=null?o[get()]:'';};el.addEventListener('click',()=>{if(learn)return;menu(opts().map((t,i)=>[t,()=>{pick(i);selUpd();},i===get()]),el);});SELS.push(el);el.upd();return el;}
function selUpd(){for(let i=SELS.length-1;i>=0;i--){if(SELS[i].isConnected)SELS[i].upd();else if(SELS.length>60)SELS.splice(i,1);}}
let tipT=0;document.addEventListener('pointerover',e=>{const t=e.target.closest('[data-tip]');clearTimeout(tipT);$('#tip').style.display='none';if(!t||!SET.tips||e.pointerType==='touch')return;
  tipT=setTimeout(()=>{const T=$('#tip');T.textContent=t.dataset.tip;T.style.display='block';const r=t.getBoundingClientRect(),w=WIN.getBoundingClientRect();let x=(r.left-w.left)/zoom,y=(r.bottom-w.top)/zoom+6;
   x=clamp(x,36,WIN.offsetWidth-T.offsetWidth-36);if(y+T.offsetHeight>WIN.offsetHeight-6)y=(r.top-w.top)/zoom-T.offsetHeight-6;T.style.left=x+'px';T.style.top=y+'px';},1000);});
document.addEventListener('pointerdown',()=>{clearTimeout(tipT);$('#tip').style.display='none';},true);
function dlg(html){$('#dlg').innerHTML='<span class="x">✕</span>'+html;$('#ov').style.display='flex';$('#dlg .x').onclick=closeDlg;return $('#dlg');}
function closeDlg(){$('#ov').style.display='none';}
$('#ov').addEventListener('pointerdown',e=>{if(e.target.id==='ov')closeDlg();});
function askText(title,val,ok){const d=dlg(`<h2>${esc(title)}</h2><input type="text" id="at" maxlength="40"><div class="bar"><div class="hb go" id="aok">OK</div><div class="hb" id="ano">CANCEL</div></div>`);const i=d.querySelector('#at');i.value=val||'';i.focus();i.select();
  const go=()=>{closeDlg();ok(i.value.trim());};d.querySelector('#aok').onclick=go;d.querySelector('#ano').onclick=closeDlg;i.onkeydown=e=>{if(e.key==='Enter')go();e.stopPropagation();};}

/* ---------- build the strips ---------- */
const KCOL={trim:'#FFD100',hi:'#6CC9F5',mid:'#A43DFF',lo:'#FF1383'};
function buildStrip(s,par){const e=s.el=h('div','strip',null,par);
  knob(s.p.trim,KCOL.trim,e,false,'Gain: sets how hot the signal comes in. Double click for 0 dB.');knob(s.p.hi,KCOL.hi,e,false,'High: air and sparkle.');knob(s.p.mid,KCOL.mid,e,false,'Mid: body and presence.');knob(s.p.lo,KCOL.lo,e,false,'Low: bass and weight.');
  const nm=h('div','nm',esc(s.name),e);nm.dataset.tip='Double click to rename.';nm.addEventListener('dblclick',()=>{const i=document.createElement('input');i.value=s.name;i.maxLength=14;nm.textContent='';nm.appendChild(i);i.focus();i.select();
    const done=()=>{s.name=i.value.trim()||s.name;nm.textContent=s.name;rtBuild();selUpd();};i.onblur=done;i.onkeydown=ev=>{ev.stopPropagation();if(ev.key==='Enter')i.blur();};});s.nm=nm;
  const fz=h('div','fz',null,e);fader(s.p.fad,fz,'Level. Double click for 0 dB. Hold Shift for fine moves.');const c=s.cv=h('canvas','mt',null,fz);c.dataset.tip='Level after the fader, in dB. Blue is safe, purple is hot, pink is clipping.';
  const bt=h('div','bt',null,fz);toggle(s.p.mute,h('div','sb m','M',bt)).dataset.tip='Mute';toggle(s.p.solo,h('div','sb s','S',bt)).dataset.tip=s.kind==='in'?'Solo: hear only this input.':'Listen: put this output on the master.';
  const fb=h('div','sb f','FX',bt);fb.dataset.tip='Opens the effects of this channel right beside it.';fb.addEventListener('click',()=>{if(learn)return;openFx(s,!s.fxOpen);});
  if(s.kind==='in')dropZone(e,(b,n)=>{s.fileBuf=b;setTest(s,-1);toast(s.name+' now plays '+n);rtBuild();});}
function sizeCanvas(c,w,hh){c.style.width=w+'px';c.style.height=hh+'px';c.width=w*2;c.height=hh*2;const g=c.getContext('2d');g.setTransform(2,0,0,2,0,0);return g;}
const MY=(db,H)=>4+(1-(clamp(db,-60,6)+60)/66)*(H-8);
function drawMeter(g,x,w,H,lvl,hold){g.fillStyle='#000';g.fillRect(x,2,w,H-4);const y=MY(lvl,H),y12=MY(-12,H),y0=MY(0,H),b=H-4;
  if(lvl>-60){g.fillStyle='#6CC9F5';g.fillRect(x,Math.max(y,y12),w,b-Math.max(y,y12));if(y<y12){g.fillStyle='#A43DFF';g.fillRect(x,Math.max(y,y0),w,y12-Math.max(y,y0));}if(y<y0){g.fillStyle='#FF1383';g.fillRect(x,y,w,y0-y);}}
  if(hold>-60){g.fillStyle=hold>=0?'#FF1383':hold>-12?'#A43DFF':'#6CC9F5';g.fillRect(x,MY(hold,H)-1,w,1.5);}}
function meterScale(g,x,H,list){g.font='600 7.5px JetBrains Mono, monospace';g.textBaseline='middle';for(const d of list){const y=MY(d,H);g.fillStyle=d>=0?'#FF7BB1':d>=-12?'#CD92FE':'#6CC9F5';g.fillText(d===0?'0':String(d),x+3,y);g.fillRect(x,y-.5,2,1);}}
function buildRows(){for(const [arr,par,n] of [[INS,$('#sIn'),nIn],[OUTS,$('#sOut'),nOut]]){par.innerHTML='';arr.forEach((s,i)=>{s.els=null;if(i<n){if(!s.el)buildStrip(s,par);else par.appendChild(s.el);if(s.fxOpen)par.appendChild(s.fxEl);}else if(s.fxOpen)openFx(s,false,true);});}
  $('#nIn').textContent=nIn;$('#nOut').textContent=nOut;layout();updMutes();INS.forEach((s,i)=>{if(i>=nIn&&s.tsrc)setTest(s,0);});rtBuild();}
function refit(){for(const s of [...INS,...OUTS]){if(!s.el||!s.el.isConnected)continue;const H=s.cv.parentNode.offsetHeight;if(H>0){s.g=sizeCanvas(s.cv,27,H);s.H=H;}for(const k in s.p)s.p[k].els.forEach(e=>e.upd());}mp.fad.els.forEach(e=>e.upd());}
document.addEventListener('click',e=>{const c=e.target.closest('[data-cnt]');if(!c)return;const k=c.dataset.cnt;if(k==='in+'&&nIn<MAXCH)nIn++;if(k==='in-'&&nIn>2)nIn--;if(k==='out+'&&nOut<MAXCH)nOut++;if(k==='out-'&&nOut>2)nOut--;
  if(M.src>=nOut)setMon(0);buildRows();info(k[0]==='i'?'INPUT CHANNELS':'OUTPUT CHANNELS',String(k[0]==='i'?nIn:nOut),'2 to '+MAXCH+' per row');});

/* ---------- the effects view that opens to the right of a channel ---------- */
function openFx(s,on,quiet){for(const x of [...INS,...OUTS])if(x!==s&&x.kind===s.kind&&x.fxOpen)openFx(x,false,true);
  s.fxOpen=on;s.el&&s.el.classList.toggle('open',on);s.el&&s.el.querySelector('.sb.f').classList.toggle('on',on);
  if(!on){if(s.fxEl){s.fxEl.remove();}if(!quiet)layout();return;}
  if(!s.fxEl){s.fxEl=h('div','fxp');}s.el.after(s.fxEl);fxBuild(s);layout();info(s.name.toUpperCase(),'EFFECTS',FXD[s.cur].n);}
function fxChips(s){const c=s.fxEl.querySelector('.chips');c.innerHTML='';FXO.forEach(k=>{const b=h('b',(s.fx[k].p.on.val?'on ':'')+(k===s.cur?'cur':''),FXD[k].n.replace('Evil Devil Voice','Devil').replace('Soft Clipper','Clipper').replace('Noise Gate','Gate').replace('Equalizer','EQ').replace('Compressor','Comp').replace('Voice Pitch','Pitch').replace('Robot Voice','Robot'),c);
   b.dataset.tip=FXD[k].n+': click to show it, click again to switch it on or off. Order runs left to right, limiter last.';b.onclick=()=>{if(s.cur===k)s.fx[k].p.on.set(s.fx[k].p.on.val?0:1,true);else{s.cur=k;fxBuild(s);}};});}
function fxBuild(s){const e=s.fxEl,k=s.cur,D=FXD[k],f=s.fx[k];e.innerHTML='';for(const kk of FXO)for(const pn in s.fx[kk].p)s.fx[kk].p[pn].els=s.fx[kk].p[pn].els.filter(x=>!e.contains(x)&&x.isConnected);
  const hd=h('div','fxh',null,e);const sel=h('div','sel',null,hd);sel.dataset.tip='Pick which effect to look at. A dot means it is switched on.';
  selBox(sel,()=>FXO.map(x=>(s.fx[x].p.on.val?'● ':'○ ')+FXD[x].n),()=>FXO.indexOf(s.cur),i=>{s.cur=FXO[i];fxBuild(s);});
  const onb=h('div','hb','ON',hd);onb.style.padding='2px 10px';toggle(f.p.on,onb);onb.dataset.tip='Switch this effect on or off.';const x=h('div','hb','✕',hd);x.style.padding='2px 8px';x.onclick=()=>openFx(s,false);
  h('div','chips',null,e);fxChips(s);
  const d=h('div','fxd',null,e);d.dataset.tip=D.tip;const cv=h('canvas',null,null,d);s.fg=sizeCanvas(cv,304,116);s.fcv=cv;
  const kg=h('div','fxk',null,e);for(const a of D.p)knob(f.p[a[0]],a[0]==='dry'?'#6CC9F5':a[0]==='wet'?'#02EBBA':D.c,kg,true);
  hslider(f.p.out,e,'OUTPUT');
  if(k==='eq')eqDrag(s,cv);}
const EQB=[['lf','lg'],['mf','mg'],['hf','hg'],['tf','tg']],FX0=22,FX1=20000,PW=268;
const fx2x=f=>Math.log(f/FX0)/Math.log(FX1/FX0)*PW, x2f=x=>FX0*Math.pow(FX1/FX0,clamp(x/PW,0,1)), g2y=g=>58-g/18*52;
function eqDrag(s,cv){let b=-1;const f=s.fx.eq;cv.style.cursor='grab';cv.style.touchAction='none';
  cv.addEventListener('pointerdown',e=>{const r=cv.getBoundingClientRect(),x=(e.clientX-r.left)/zoom,y=(e.clientY-r.top)/zoom;let best=1e9;EQB.forEach((q,i)=>{const d=Math.hypot(fx2x(f.p[q[0]].val)-x,g2y(f.p[q[1]].val)-y);if(d<best){best=d;b=i;}});if(best>26){b=-1;return;}cv.setPointerCapture(e.pointerId);if(!f.p.on.val)f.p.on.set(1);});
  cv.addEventListener('pointermove',e=>{if(b<0)return;const r=cv.getBoundingClientRect(),x=(e.clientX-r.left)/zoom,y=(e.clientY-r.top)/zoom;f.p[EQB[b][0]].set(x2f(x),true);f.p[EQB[b][1]].set((58-y)/52*18,true);});
  const up=()=>{b=-1;};cv.addEventListener('pointerup',up);cv.addEventListener('pointercancel',up);}
const FR=new Float32Array(134),MG=new Float32Array(134),PH=new Float32Array(134),TOT=new Float32Array(134);for(let i=0;i<134;i++)FR[i]=x2f(i*2);
const SP=new Uint8Array(512),W1=new Float32Array(1024),W2=new Float32Array(1024);
function gridFx(g,ys){g.fillStyle=getComputedStyle(WIN).getPropertyValue('--disp');g.fillRect(0,0,304,116);g.strokeStyle='#1f2a2a';g.lineWidth=1;g.beginPath();for(const y of ys){g.moveTo(0,y+.5);g.lineTo(PW,y+.5);}g.stroke();}
function lab(g,t,x,y,c){g.font='700 8.5px Barlow Condensed, sans-serif';g.fillStyle=c;g.fillText(t,x,y);}
function dynCurve(g,fn,inDb,col){gridFx(g,[]);const X=d=>(d+60)/60*PW*.74+18,Y=d=>106-(d+60)/60*96;g.strokeStyle='#1f2a2a';g.lineWidth=1;g.beginPath();for(const d of [-48,-36,-24,-12,0]){g.moveTo(X(d),Y(-60));g.lineTo(X(d),Y(0));g.moveTo(X(-60),Y(d));g.lineTo(X(0),Y(d));}g.stroke();
  g.font='600 7px JetBrains Mono, monospace';for(const d of [-48,-24,0]){g.fillStyle='#6CC9F5';g.fillText(d,X(d)-5,114);g.fillStyle='#CD92FE';g.fillText(d,2,Y(d)+3);}
  g.strokeStyle='#3a3f4a';g.setLineDash([3,3]);g.beginPath();g.moveTo(X(-60),Y(-60));g.lineTo(X(0),Y(0));g.stroke();g.setLineDash([]);
  g.strokeStyle=col;g.lineWidth=2;g.beginPath();for(let d=-60;d<=0;d+=.5){const y=Y(clamp(fn(d),-60,0));d===-60?g.moveTo(X(d),y):g.lineTo(X(d),y);}g.stroke();
  const id=clamp(inDb,-60,0);g.fillStyle='#FFD100';g.beginPath();g.arc(X(id),Y(clamp(fn(id),-60,0)),4,0,7);g.fill();lab(g,'IN dB →',X(-60)+4,12,'#6CC9F5');}
function drawFx(s){const g=s.fg,k=s.cur,f=s.fx[k],v={};for(const n in f.p)v[n]=f.p[n].val;const pre=peakDb(s.anPre);s.anPre.getFloatTimeDomainData(W1);const post=peakDb(s.anPost);s.anPost.getFloatTimeDomainData(W2);
  s.fi=Math.max(pre,(s.fi||-120)-1.2);s.fo=Math.max(post,(s.fo||-120)-1.2);const D=FXD[k];let gr=0;
  if(k==='eq'){gridFx(g,[6,32,58,84,110]);s.anPost.getByteFrequencyData(SP);g.fillStyle='#6CC9F522';g.beginPath();g.moveTo(0,116);const ny=ctx.sampleRate/2;for(let x=0;x<PW;x+=2){const bin=Math.min(511,Math.round(x2f(x)/ny*512));g.lineTo(x,116-SP[bin]/255*110);}g.lineTo(PW,116);g.fill();
    TOT.fill(1);if(f.node)for(const b of f.node.f){b.getFrequencyResponse(FR,MG,PH);for(let i=0;i<134;i++)TOT[i]*=MG[i];}
    g.strokeStyle=f.p.on.val?D.c:'#5b5e69';g.lineWidth=2;g.beginPath();for(let i=0;i<134;i++){const y=f.node?g2y(lin2db(TOT[i])):eqApprox(v,FR[i]);i?g.lineTo(i*2,y):g.moveTo(0,y);}g.stroke();
    EQB.forEach((q,i)=>{const x=fx2x(v[q[0]]),y=g2y(v[q[1]]);g.fillStyle=['#FF1383','#A43DFF','#6CC9F5','#FFD100'][i];g.beginPath();g.arc(x,y,5,0,7);g.fill();g.fillStyle='#0b0b0d';g.font='700 7px JetBrains Mono, monospace';g.fillText(i+1,x-2,y+2.5);});
    g.font='600 7px JetBrains Mono, monospace';for(const fr of [100,1000,10000]){g.fillStyle='#6CC9F5';g.fillText(fr>=1000?fr/1000+'k':fr,fx2x(fr)-6,114);}g.fillStyle='#CD92FE';g.fillText('+18',2,10);g.fillText('0 dB',2,56);g.fillText('-18',2,108);}
  else if(k==='comp'||k==='limit'||k==='deess'||k==='gate'){const fn=k==='gate'?d=>d>v.thr?d:d-v.range:k==='limit'?d=>Math.min(d+v.gain,v.ceil):k==='deess'?d=>d<v.thr?d:v.thr+(d-v.thr)/v.amt:d=>{const kn=v.knee,o=d-v.thr;return (o<=-kn/2?d:o>=kn/2?v.thr+o/v.ratio:d+(1/v.ratio-1)*Math.pow(o+kn/2,2)/(2*Math.max(kn,.01)))+v.makeup;};
    dynCurve(g,fn,s.fi,D.c);gr=f.node&&f.node.gr&&f.p.on.val?f.node.gr():0;s.gr=Math.min(gr,(s.gr||0)+.8);
    const gx=PW-36;g.fillStyle='#000';g.fillRect(gx,8,10,98);g.fillStyle='#FF9000';g.fillRect(gx,8,10,clamp(-s.gr/24,0,1)*98);lab(g,'GR',gx,116,'#FF9000');g.font='600 7px JetBrains Mono, monospace';g.fillStyle='#FFA600';g.fillText((s.gr).toFixed(1),gx+13,14);g.fillText('-12',gx+13,57);g.fillText('-24',gx+13,106);}
  else if(k==='reverb'){gridFx(g,[30,58,86]);const T=Math.max(1,v.decay*1.2),X=t=>t/T*PW;g.fillStyle='#FFD10055';g.fillRect(X(v.pre/1000),8,2,100);const a=Math.min(1,v.wet/60);g.strokeStyle=D.c;g.lineWidth=1;g.beginPath();
    for(let x=X(v.pre/1000);x<PW;x+=3){const t=x/PW*T-v.pre/1000,e=Math.pow(10,-3*t/v.decay)*a,hh=e*50*(.6+.4*Math.abs(Math.sin(x*12.9898)*43758.5453%1));g.moveTo(x,58-hh);g.lineTo(x,58+hh);}g.stroke();
    g.fillStyle='#fff';g.fillRect(2,58-48*Math.min(1,v.dry/100),3,96*Math.min(1,v.dry/100));lab(g,v.decay.toFixed(2)+' s tail · '+Math.round(v.locut)+' Hz to '+(v.hicut/1000).toFixed(1)+' kHz',10,12,'#FFD100');lab(g,'time →',PW-34,112,'#6CC9F5');}
  else if(k==='delay'){gridFx(g,[58]);const T=Math.max(1.2,v.time/1000*5),X=t=>6+t/T*(PW-12);g.fillStyle='#fff';g.fillRect(X(0),58-46*v.dry/100,4,92*v.dry/100);let a=v.wet/100;for(let n=1;n<24&&a>.01;n++){const x=X(n*v.time/1000);if(x>PW-4)break;g.fillStyle=D.c;g.globalAlpha=.35+.65*a;g.fillRect(x,58-46*a,4,92*a);a*=v.fb/100;}g.globalAlpha=1;lab(g,Math.round(v.time)+' ms repeats',10,12,'#FFD100');lab(g,'time →',PW-34,112,'#6CC9F5');}
  else{gridFx(g,[30,58,86]);const dr=(w,c,lw)=>{g.strokeStyle=c;g.lineWidth=lw;g.beginPath();let st=0;for(let i=1;i<400;i++)if(w[i-1]<=0&&w[i]>0){st=i;break;}for(let x=0;x<PW;x++){const y=58-clamp(w[st+x*2]||0,-1,1)*50;x?g.lineTo(x,y):g.moveTo(x,y);}g.stroke();};dr(W1,'#5b6470',1);dr(W2,f.p.on.val?D.c:'#5b5e69',1.8);
    lab(g,'grey: before · colour: after',6,12,'#FFD100');if(k==='clip'){const y=58-db2lin(v.ceil)*50;g.strokeStyle='#FF1383';g.setLineDash([4,3]);g.beginPath();g.moveTo(0,y);g.lineTo(PW,y);g.moveTo(0,116-y);g.lineTo(PW,116-y);g.stroke();g.setLineDash([]);}
    if(k==='pitch'||k==='devil')lab(g,(v.semi>0?'+':'')+v.semi.toFixed(1)+' semitones',PW-70,12,D.c);}
  g.fillStyle='#0d0f12';g.fillRect(PW,0,36,116);drawMeter(g,PW+3,6,104,s.fi,-120);drawMeter(g,PW+11,6,104,s.fo,-120);meterScale(g,PW+19,104,[0,-12,-24,-48]);g.font='700 7px Barlow Condensed, sans-serif';g.fillStyle='#6CC9F5';g.fillText('IN',PW+2,113);g.fillStyle='#02EBBA';g.fillText('OUT',PW+11.5,113);}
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
const VT=[{name:'GAME',src:0,kind:'game'},{name:'WEBCAM',src:3,kind:'cam'}];
const PROG={pip:{x:.68,y:.62,w:.29},text:'',tx:.5,ty:.9,fx:[]};
function fireVfx(kind,pd){const t=performance.now();if(kind==='confetti')for(let i=0;i<70;i++)PROG.fx.push({k:'c',t,x:Math.random(),y:-.05,vx:(Math.random()-.5)*.3,vy:.3+Math.random()*.5,c:PCOL[i%8],r:Math.random()*6});
  else if(kind==='hearts')for(let i=0;i<16;i++)PROG.fx.push({k:'h',t,x:.1+Math.random()*.8,y:1.05,vx:(Math.random()-.5)*.1,vy:-.25-Math.random()*.3,c:'#FF1383'});
  else PROG.fx.push({k:kind,t,txt:pd.name,c:pd.col});}
function drawGame(g,w,hh,t){const gr=g.createLinearGradient(0,0,0,hh);gr.addColorStop(0,'#1B0264');gr.addColorStop(.6,'#7900E3');gr.addColorStop(1,'#FF1383');g.fillStyle=gr;g.fillRect(0,0,w,hh);g.fillStyle='#FEE40088';g.beginPath();g.arc(w*.72,hh*.42,hh*.2,0,7);g.fill();
  for(let l=0;l<3;l++){g.fillStyle=['#3308AF','#1B0264','#0b0420'][l];g.beginPath();g.moveTo(0,hh);for(let x=0;x<=w;x+=w/40){const y=hh*(.62+l*.11)-Math.abs(Math.sin((x/w*6+l*1.7)+t*.0001*(l+1)*2))*hh*(.16-l*.03);g.lineTo(x,y);}g.lineTo(w,hh);g.fill();}
  const px=w*(.2+.12*Math.sin(t*.0012)),py=hh*.86-Math.abs(Math.sin(t*.005))*hh*.09;g.fillStyle='#02EBBA';g.fillRect(px,py-hh*.07,hh*.06,hh*.07);g.fillStyle='#FFD100';g.font=`800 ${hh*.07}px Barlow Condensed`;g.fillText('SCORE 0'+Math.floor(t/400)%1000,w*.03,hh*.1);}
function drawCam(g,w,hh,t){g.fillStyle='#15161a';g.fillRect(0,0,w,hh);g.fillStyle='#2b2d34';g.fillRect(0,hh*.7,w,hh*.3);const cx=w/2+Math.sin(t*.0011)*w*.012,s=hh;g.fillStyle='#A43DFF';g.beginPath();g.ellipse(cx,s*1.02,s*.36,s*.34,0,0,7);g.fill();g.fillStyle='#E1CBF4';g.beginPath();g.arc(cx,s*.42,s*.17,0,7);g.fill();
  g.fillStyle='#15161a';g.beginPath();g.arc(cx-s*.06,s*.4,s*.018,0,7);g.arc(cx+s*.06,s*.4,s*.018,0,7);g.fill();g.strokeStyle='#15161a';g.lineWidth=s*.012;g.beginPath();g.arc(cx,s*.46,s*.05,.2,2.9);g.stroke();
  g.strokeStyle='#02EBBA';g.lineWidth=s*.03;g.beginPath();g.arc(cx,s*.4,s*.2,3.5,5.9);g.stroke();g.fillStyle='#02EBBA';g.fillRect(cx-s*.235,s*.36,s*.06,s*.12);g.fillRect(cx+s*.175,s*.36,s*.06,s*.12);}
function drawSrc(g,w,hh,t,v){if(v.src===7){g.fillStyle='#000';g.fillRect(0,0,w,hh);g.fillStyle='#5b5e69';g.font='800 22px Barlow Condensed';g.fillText('SOURCE OFF',w/2-50,hh/2);return;}(v.src>=3&&v.src<=5?drawCam:drawGame)(g,w,hh,t+v.src*900);g.font='700 '+Math.max(9,hh*.045)+'px Barlow Condensed';g.fillStyle='#000a';g.fillRect(w-hh*.36,hh*.03,hh*.33,hh*.07);g.fillStyle='#FFD100';g.fillText('TEST PICTURE',w-hh*.335,hh*.082);}
function drawProg(g,w,hh,t){let sx=0,sy=0;const live=PROG.fx.filter(f=>t-f.t<(f.k==='c'||f.k==='h'?2600:f.k==='text'?1400:500));PROG.fx=live;for(const f of live)if(f.k==='shake'){const a=1-(t-f.t)/500;sx=Math.sin(t*.09)*14*a;sy=Math.cos(t*.11)*10*a;}
  g.save();g.translate(sx,sy);drawSrc(g,w,hh,t,VT[0]);const p=PROG.pip,pw=p.w*w,ph=pw*9/16;if(VT[1]&&VT[1].src!==7){g.save();g.beginPath();g.roundRect(p.x*w,p.y*hh,pw,ph,10);g.clip();g.translate(p.x*w,p.y*hh);drawSrc(g,pw,ph,t,VT[1]);g.restore();g.strokeStyle='#02EBBA';g.lineWidth=3;g.beginPath();g.roundRect(p.x*w,p.y*hh,pw,ph,10);g.stroke();}
  if(PROG.text){g.font='900 34px Barlow Condensed';g.textAlign='center';g.lineWidth=6;g.strokeStyle='#000';g.strokeText(PROG.text,PROG.tx*w,PROG.ty*hh);g.fillStyle='#fff';g.fillText(PROG.text,PROG.tx*w,PROG.ty*hh);g.textAlign='left';}g.restore();
  for(const f of live){const a=(t-f.t)/1000;if(f.k==='c'){g.fillStyle=f.c;g.save();g.translate((f.x+f.vx*a)*w,(f.y+f.vy*a+.25*a*a)*hh);g.rotate(f.r+a*5);g.fillRect(-5,-3,10,6);g.restore();}
   else if(f.k==='h'){g.fillStyle=f.c;g.globalAlpha=clamp(1.6-a*.7,0,1);g.font='40px sans-serif';g.fillText('♥',(f.x+f.vx*a+Math.sin(a*4)*.02)*w,(f.y+f.vy*a)*hh);g.globalAlpha=1;}
   else if(f.k==='flash'){g.fillStyle='#fff';g.globalAlpha=clamp(.85-a*1.8,0,1);g.fillRect(0,0,w,hh);g.globalAlpha=1;}
   else if(f.k==='text'){const sc=1+Math.max(0,.25-a)*2;g.save();g.translate(w/2,hh/2);g.scale(sc,sc);g.globalAlpha=clamp(1.4-a,0,1);g.font='900 72px Barlow Condensed';g.textAlign='center';g.lineWidth=10;g.strokeStyle='#000';g.strokeText(f.txt.toUpperCase(),0,24);g.fillStyle=f.c;g.fillText(f.txt.toUpperCase(),0,24);g.restore();g.textAlign='left';g.globalAlpha=1;}}}
function buildVideo(){const V=$('#video');V.innerHTML='';const tiles=[];if(progOn)tiles.push({prog:1});VT.forEach(v=>tiles.push(v));
  tiles.forEach(v=>{const p=h('div','pan vid',null,V),hd=h('div','rowh',null,p);if(v.prog){h('span','ttl','PROGRAM · WHAT VIEWERS SEE',hd);const tb=h('div','hb','TEXT',hd);tb.style.cssText='margin-left:auto;padding:1px 8px;font-size:10px';tb.dataset.tip='Write something on screen. Drag the text and the webcam box on the picture to move them.';tb.onclick=()=>askText('On-screen text (empty to remove)',PROG.text,t=>{PROG.text=t;});}
    else{h('span','ttl',v.name,hd);const i=VT.indexOf(v);const mv=(t,d,tip)=>{const b=h('div','hb',t,hd);b.style.cssText='padding:1px 7px;font-size:10px'+(d<0?';margin-left:auto':'');b.dataset.tip=tip;b.onclick=()=>{if(d===9){VT.splice(i,1);}else{const j=i+d;if(j<0||j>=VT.length)return;[VT[i],VT[j]]=[VT[j],VT[i]];}buildVideo();};};mv('▲',-1,'Move up. The top source is the big picture, the next one is the small box.');mv('▼',1,'Move down.');if(VT.length>1)mv('✕',9,'Remove this source.');
      const kv=h('div','kv','SOURCE ',p),s=h('div','sel',null,kv);s.style.width='230px';selBox(s,()=>VSRC,()=>v.src,x=>{v.src=x;});}
    const c=h('canvas',null,null,p);c.width=640;c.height=360;v.cv=c;v.g=c.getContext('2d');if(v.prog){PROG.cv=c;PROG.g=v.g;progDrag(c);}});
  const bar=h('div',null,null,V);bar.style.cssText='display:flex;gap:6px;flex:none';const mk=(t,tip,fn,on)=>{const b=h('div','hb'+(on?' on':''),t,bar);b.style.flex='1';b.dataset.tip=tip;b.onclick=fn;};
  mk('+ SOURCE','Add a camera, a phone, a window or a screen.',()=>{if(VT.length>=4){toast('Four sources is the most that fits');return;}VT.push({name:'SOURCE '+(VT.length+1),src:5});buildVideo();});
  mk('PROGRAM','Shows or hides the finished picture: game with the webcam box, text and visual effects.',()=>{progOn=!progOn;buildVideo();},progOn);
  mk(SET.dock==='right'?'◄ DOCK LEFT':'DOCK RIGHT ►','Moves the video side to the other side of the mixer.',()=>{SET.dock=SET.dock==='right'?'left':'right';saveSet();buildVideo();layout();});}
function progDrag(c){let d=null;c.style.touchAction='none';c.style.cursor='move';c.addEventListener('pointerdown',e=>{const r=c.getBoundingClientRect(),x=(e.clientX-r.left)/r.width,y=(e.clientY-r.top)/r.height,p=PROG.pip,ph=p.w*16/9*9/16;
   if(PROG.text&&Math.abs(y-PROG.ty)<.09&&Math.abs(x-PROG.tx)<.3)d={k:'t',ox:x-PROG.tx,oy:y-PROG.ty};else if(x>p.x&&x<p.x+p.w&&y>p.y&&y<p.y+ph)d={k:'p',ox:x-p.x,oy:y-p.y};if(d)c.setPointerCapture(e.pointerId);});
  c.addEventListener('pointermove',e=>{if(!d)return;const r=c.getBoundingClientRect(),x=(e.clientX-r.left)/r.width,y=(e.clientY-r.top)/r.height;if(d.k==='t'){PROG.tx=clamp(x-d.ox,.1,.9);PROG.ty=clamp(y-d.oy,.1,.97);}else{PROG.pip.x=clamp(x-d.ox,0,1-PROG.pip.w);PROG.pip.y=clamp(y-d.oy,0,1-PROG.pip.w);}});
  c.addEventListener('wheel',e=>{e.preventDefault();PROG.pip.w=clamp(PROG.pip.w-Math.sign(e.deltaY)*.02,.15,.5);},{passive:false});const up=()=>{d=null;};c.addEventListener('pointerup',up);c.addEventListener('pointercancel',up);}
$('#bVid').onclick=()=>{videoOn=!videoOn;$('#bVid').classList.toggle('on',videoOn);$('#video').style.display=videoOn?'flex':'none';if(videoOn)buildVideo();layout();};

/* ---------- window size: default size, resize from every side and corner, double click the wood ---------- */
let W=1500;const H0=950;
function layout(){const fx=view==='mix'&&[...INS,...OUTS].some(s=>s.fxOpen);W=1500+(fx?326:0)+(videoOn?458:0);WIN.style.width=W+'px';$('#video').style.width='450px';$('#video').style.order=SET.dock==='left'?-1:3;$('#pads').style.maxWidth='1124px';place();refit();}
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
function snap(){const o={v:1,nIn,nOut,mon:M.src,dev:M.dev,p:{},ins:INS.map(s=>({name:s.name,src:s.src,test:s.test===-1?0:s.test,sends:s.sends.slice()})),outs:OUTS.map(s=>({name:s.name,dest:s.dest})),pads:PADS.map(p=>({name:p.name,gen:p.gen,mode:p.mode,vfx:p.vfx,snd:p.snd,col:p.col}))};
  for(const id in P){const p=P[id];if(!p.trig&&p.val!==p.def)o.p[id]=+p.val.toFixed(5);}return o;}
function applySnap(o){if(!o||typeof o!=='object'||typeof o.p!=='object')return false;for(const id in P){const p=P[id];if(p.trig)continue;const v=o.p[id];p.set(typeof v==='number'&&isFinite(v)?v:p.def);}
  if(Number.isInteger(o.nIn))nIn=clamp(o.nIn,2,MAXCH);if(Number.isInteger(o.nOut))nOut=clamp(o.nOut,2,MAXCH);
  if(Array.isArray(o.ins))o.ins.forEach((d,i)=>{const s=INS[i];if(!s||!d)return;if(typeof d.name==='string'){s.name=d.name.slice(0,14);if(s.nm)s.nm.textContent=s.name;}if(Number.isInteger(d.src)&&SRC[d.src])s.src=d.src;if(Array.isArray(d.sends))for(let j=0;j<MAXCH;j++)setSend(i,j,!!d.sends[j]);if(Number.isInteger(d.test)&&TEST[d.test]!=null)setTest(s,i<nIn?d.test:0);});
  if(Array.isArray(o.outs))o.outs.forEach((d,i)=>{const s=OUTS[i];if(!s||!d)return;if(typeof d.name==='string'){s.name=d.name.slice(0,14);if(s.nm)s.nm.textContent=s.name;}if(Number.isInteger(d.dest)&&DEST[d.dest])s.dest=d.dest;});
  if(Array.isArray(o.pads))o.pads.forEach((d,i)=>{const p=PADS[i];if(!p||!d)return;padStop(p);if(typeof d.name==='string')p.name=d.name.slice(0,18);if(typeof d.gen==='string'&&(d.gen===''||PGEN[d.gen])){if(d.gen!==p.gen)p.buf=null;p.gen=d.gen;}if(MODES[d.mode])p.mode=d.mode;if(VFX[d.vfx])p.vfx=d.vfx;p.snd=d.snd!==false;if(/^#[0-9a-f]{6}$/i.test(d.col))p.col=d.col;if(p.el)padDraw(p);});
  setMon(Number.isInteger(o.mon)?clamp(o.mon,0,nOut-1):5);if(o.dev===0||o.dev===1)M.dev=o.dev;for(const s of [...INS,...OUTS])rechain(s);buildRows();selUpd();return true;}
let SC=[],scI=0;
function initScenes(){const base=snap();const mk=(n,f)=>{applySnap(base);f();const s=snap();return{name:n,fac:1,d:s};};const q=(id,v)=>P[id].set(v);
  SC=[{name:'Streamer Default',fac:1,d:base},
   mk('Just Chatting',()=>{q('in1.mute',1);q('in3.fader',.42);q('in0.reverb.on',1);q('in0.reverb.wet',12);}),
   mk('Late Night Quiet',()=>{q('m.fader',.55);q('in1.fader',.48);q('in0.comp.thr',-30);q('in6.fader',.5);}),
   mk('Villain Arc',()=>{q('in0.devil.on',1);q('in0.reverb.on',1);q('in0.reverb.decay',3.2);q('in0.reverb.wet',28);})];
  try{const u=JSON.parse(localStorage.getItem('streameowr.scenes')||'[]');if(Array.isArray(u))u.forEach(x=>{if(x&&typeof x.name==='string'&&x.d)SC.push({name:x.name.slice(0,30),d:x.d});});}catch(e){}
  applySnap(base);scI=0;scShow();}
function scStore(){try{localStorage.setItem('streameowr.scenes',JSON.stringify(SC.filter(s=>!s.fac)));}catch(e){}}
function scShow(){$('#scName').textContent=SC[scI].name;}
function scLoad(i){scI=(i+SC.length)%SC.length;applySnap(SC[scI].d);scShow();info('SCENE',SC[scI].name.toUpperCase().slice(0,14),SC[scI].fac?'factory scene':'your scene');}
$('#scP').onclick=()=>scLoad(scI-1);$('#scN').onclick=()=>scLoad(scI+1);$('#scName').onclick=()=>menu(SC.map((s,i)=>[s.name+(s.fac?'  ·  factory':''),()=>scLoad(i),i===scI]),$('#scene'));
function scSaveNew(name){if(!name)return;SC.push({name:name.slice(0,30),d:snap()});scI=SC.length-1;scStore();scShow();toast('Saved scene: '+name);}
$('#scSave').onclick=()=>{const s=SC[scI];if(s.fac){askText('Factory scenes stay as they are. Name for your copy',s.name+' (mine)',scSaveNew);return;}
  const d=dlg(`<h2>SAVE SCENE</h2><p>Overwrite <b>${esc(s.name)}</b>, or save a new one?</p><div class="bar"><div class="hb go" id="s1">OVERWRITE</div><div class="hb" id="s2">SAVE AS NEW</div><div class="hb" id="s3">CANCEL</div></div>`);
  d.querySelector('#s1').onclick=()=>{s.d=snap();scStore();closeDlg();toast('Scene overwritten');};d.querySelector('#s2').onclick=()=>askText('Name for the new scene',s.name+' 2',scSaveNew);d.querySelector('#s3').onclick=closeDlg;};
function scenesDlg(){const d=dlg(`<h2>SCENES</h2><div class="lst">${SC.map((s,i)=>`<b data-i="${i}" class="${i===scI?'on':''}">${esc(s.name)}${s.fac?'<small>FACTORY</small>':''}</b>`).join('')}</div>
  <div class="bar"><div class="hb" id="c1">RENAME</div><div class="hb" id="c2">DELETE</div><div class="hb" id="c3">EXPORT</div><div class="hb" id="c4">IMPORT</div></div><textarea id="ct" rows="6" style="margin-top:8px" placeholder="Export puts the scene here as text. To import, paste a scene here and press IMPORT."></textarea>`);
  d.querySelectorAll('.lst b').forEach(b=>b.onclick=()=>{scLoad(+b.dataset.i);scenesDlg();});const cur=SC[scI];
  d.querySelector('#c1').onclick=()=>{if(cur.fac)return toast('Factory scenes cannot be renamed. Save a copy first.');askText('Rename scene',cur.name,v=>{if(v){cur.name=v.slice(0,30);scStore();scShow();}scenesDlg();});};
  d.querySelector('#c2').onclick=()=>{if(cur.fac)return toast('Factory scenes cannot be deleted.');SC.splice(scI,1);scI=0;scStore();scLoad(0);scenesDlg();};
  d.querySelector('#c3').onclick=()=>{const t=d.querySelector('#ct');t.value=JSON.stringify({streameowr:1,name:cur.name,d:snap()});t.select();try{navigator.clipboard.writeText(t.value).then(()=>toast('Scene copied'),()=>{});}catch(e){}};
  d.querySelector('#c4').onclick=()=>{try{const o=JSON.parse(d.querySelector('#ct').value);if(!o||o.streameowr!==1||typeof o.d!=='object'||typeof o.d.p!=='object')throw 0;SC.push({name:String(o.name||'Imported').slice(0,30),d:o.d});scStore();scLoad(SC.length-1);scenesDlg();toast('Scene imported');}catch(e){toast('That text is not a Streameowr scene');}};}
$('#bScn').onclick=scenesDlg;

/* ---------- settings, guide, about ---------- */
const THEMES=[['soda','Purple Soda Pop'],['navy','Neon Navy'],['purr','PurrOne (dark, white text)']];
function setTheme(t){SET.theme=t;WIN.dataset.theme=t;saveSet();}
$('#bSet').onclick=function settings(){const maps=Object.keys(SET.midi);const d=dlg(`<h2>SETTINGS</h2>
  <div class="kv">COLOURS <div class="sel" id="st"></div></div><div class="kv">INFO BUBBLES <div class="sel" id="sb"></div></div>
  <div class="kv">AUDIO DEVICE <div class="sel" id="sd"></div></div><div class="kv">SAMPLE RATE <b>${(ctx.sampleRate/1000).toFixed(1)} kHz</b></div><div class="kv">BUFFER <div class="sel" id="sf"></div></div>
  <div class="kv">INPUT CHANNELS <b>${nIn} (use − and + on the row)</b></div><div class="kv">OUTPUT CHANNELS <b>${nOut} (use − and + on the row)</b></div>
  <h2 style="margin-top:14px;font-size:15px">MIDI LINKS (${maps.length})</h2><div class="lst" style="max-height:170px;overflow:hidden">${maps.slice(0,12).map(k=>`<b data-k="${k}">${esc(midiName(k))} → ${esc(P[SET.midi[k]]?P[SET.midi[k]].full():'?')} <small>✕</small></b>`).join('')||'<p>None yet. Press MIDI, click a control, move something on your controller.</p>'}</div>
  <div class="bar"><div class="hb" id="mc">CLEAR ALL MIDI LINKS</div></div>`);
  selBox(d.querySelector('#st'),()=>THEMES.map(t=>t[1]),()=>THEMES.findIndex(t=>t[0]===SET.theme),i=>setTheme(THEMES[i][0]));selBox(d.querySelector('#sb'),()=>['Off','On'],()=>SET.tips?1:0,i=>{SET.tips=!!i;saveSet();});
  let dev=0,buf=1;selBox(d.querySelector('#sd'),()=>['System default','Any sound card you plug in','Add or remove inputs and outputs freely'],()=>dev,i=>{dev=i;});selBox(d.querySelector('#sf'),()=>['64 samples','128 samples','256 samples','512 samples'],()=>buf,i=>{buf=i;});
  d.querySelectorAll('[data-k]').forEach(b=>b.onclick=()=>{delete SET.midi[b.dataset.k];saveSet();markMapped();settings();});d.querySelector('#mc').onclick=()=>{SET.midi={};saveSet();markMapped();settings();};};
$('#bGuide').onclick=()=>dlg(`<h2>GUIDE</h2><ul>
 <li><b>Top row</b> is what comes in. <b>Middle row</b> is the mixes going out. <b>Bottom</b> is the sound pads. <b>Right</b> is the display, the buttons and the master.</li>
 <li>Each channel: GAIN, HIGH, MID, LOW, name, fader, meter, M (mute), S (solo or listen), FX.</li>
 <li><b>FX</b> opens the effects right beside the channel. Click a name to see it, click it again to switch it on. The order runs left to right and the limiter is always last.</li>
 <li><b>ROUTING</b> shows in plain rows where each input comes from, which outputs it feeds, and under which name each output shows up in OBS, Streamlabs, Discord or a DAW.</li>
 <li><b>Pads</b>: click to play, keep clicking to restart, drop a sound file on a pad, right click for rename, mode, visual effect and colour.</li>
 <li><b>MIDI</b>: press MIDI, click any control, move something on your controller.</li>
 <li><b>VIDEO</b>: game and camera pictures, and the program picture with a movable webcam box, text and visual effects.</li>
 <li>Drag knobs up and down. Shift is fine. Double click resets. The mouse wheel works too.</li>
 <li>Keys: 1 to 8 and Q to I play the pads · M is MIDI learn · R is routing · V is video · Esc closes things.</li>
 <li>Drag any edge or corner to resize. Double click the wood to go back to the default size.</li></ul>`);
$('#bAbout').onclick=()=>dlg(`<h2>ABOUT &amp; SUPPORT</h2><p><b>Streameowr ${VER}</b> by Studio 87, part of the cat suite.</p><p>Free and open source (AGPL-3.0-or-later). It collects nothing and never goes online.</p>
 <p>Scenes are kept in the Studio 87 / Streameowr folder of your user account, and stay there if you uninstall unless you choose to delete them.</p>
 <p>Windows, macOS and Linux. Installers work offline and come with an uninstaller.</p><div class="bar"><a class="hb go" href="https://ko-fi.com/studio87" target="_blank" rel="noopener" style="text-decoration:none">♥ SUPPORT ON KO-FI</a><a class="hb" href="https://github.com/SpeakingColors/Streameowr" target="_blank" rel="noopener" style="text-decoration:none;color:var(--text)">SOURCE CODE</a></div>`);

/* ---------- keys ---------- */
document.addEventListener('keydown',e=>{if(e.target.tagName==='INPUT'||e.target.tagName==='TEXTAREA'||e.repeat||e.ctrlKey||e.metaKey)return;const k=e.key.toUpperCase();
  if(e.key==='Escape'){closeDlg();closeMenu();if(learn)setLearnMode(false);return;}if($('#ov').style.display==='flex')return;
  const i=KEYS.indexOf(k);if(i>=0){PADS[i].p.set(1);return;}if(k==='M')setLearnMode(!learn);if(k==='R')setView(view==='mix'?'rt':'mix');if(k==='V')$('#bVid').click();});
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
    M.g.font='600 8px JetBrains Mono, monospace';M.g.textBaseline='middle';for(const d of [6,0,-6,-12,-18,-24,-36,-48,-60]){const y=MY(d,H);M.g.fillStyle=d>=0?'#FF7BB1':d>=-12?'#CD92FE':'#6CC9F5';M.g.fillRect(37,y-.5,4,1);M.g.fillText((d>0?'+':'')+d,44,y);}
    if(t-lastT>120){lastT=t;const f=v=>v<-90?'-inf':v.toFixed(1)+' dB';const a=$('#pkL'),b=$('#pkR');a.textContent=f(M.hold[0]);b.textContent=f(M.hold[1]);[a,b].forEach((e,i)=>e.style.color=M.hold[i]>=0?'#FF1383':M.hold[i]>-12?'#A43DFF':'#6CC9F5');$('#cpu').firstChild.style.width=clamp(load*6,2,100)+'%';}}
  for(const pd of PADS){if(pd.el&&pd.voices.length){const u=pd.el.lastChild;if(u)u.style.width=(pd.mode==='loop'?100:clamp((t0-pd.t0)/1000/pd.dur,0,1)*100)+'%';}else if(pd.el&&pd.el.lastChild&&pd.el.lastChild.style.width!=='0px')pd.el.lastChild.style.width='0px';}
  if(videoOn){if(progOn&&PROG.g)drawProg(PROG.g,640,360,t);for(const v of VT)if(v.g)drawSrc(v.g,640,360,t,v);}
  if(t0-infoT>4000){const d=new Date(),p=n=>String(n).padStart(2,'0');$('#i1').textContent='STREAMEOWR · '+SC[scI].name.toUpperCase();$('#i2').textContent=p(d.getHours())+':'+p(d.getMinutes())+':'+p(d.getSeconds());$('#i3').textContent=nIn+' IN · '+nOut+' OUT · '+(on?'AUDIO RUNNING':'PRESS START AUDIO');}
  load+= (performance.now()-t0-load)*.05;}
M.clickReset=()=>{M.hold=[-120,-120];};

/* ---------- start ---------- */
setTheme(SET.theme);buildPads();buildMaster();buildRows();
{const z=$('#mz'),H=z.offsetHeight;M.H=H;M.g=sizeCanvas(M.cv,70,H);M.cv.addEventListener('click',M.clickReset);}
/* first scene: voice chain on the mic, limiter on the stream mix, three test sounds running */
P['in0.eq.on'].set(1);P['in0.eq.lg'].set(-3);P['in0.eq.lf'].set(90);P['in0.eq.hg'].set(2.5);P['in0.comp.on'].set(1);P['in0.limit.on'].set(1);P['out0.limit.on'].set(1);P['in1.fader'].set(.6);P['in3.fader'].set(.5);P['in6.fader'].set(.7);
initScenes();INS.forEach((s,i)=>setTest(s,i<nIn?s.test:0));setMon(5);layout();pwrUpd();markMapped();
document.fonts&&document.fonts.ready.then(()=>{layout();});
info('STREAMEOWR','HELLO','press START AUDIO, then play');requestAnimationFrame(frame);
window.__S={P,INS,OUTS,PADS,SC,M,ctx};
