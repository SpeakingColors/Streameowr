#!/usr/bin/env python3
"""Builds the factory pad sounds in assets/pads from the source recordings (kept outside the repo).
usage: python3 tools/make_pad_sounds.py <folder with the source wav files>"""
import sys, glob, numpy as np, soundfile as sf
from scipy.signal import butter, sosfiltfilt, hilbert, resample_poly
SRC=sys.argv[1]; OUT='assets/pads'; SR=44100
def load(key):
    f=[x for x in glob.glob(SRC+'/*.*') if key in x and x[-4:] in ('.wav','.mp3')][0]; d,sr=sf.read(f,always_2d=True)
    if sr!=SR: d=resample_poly(d,SR,sr,axis=0)
    return d
def hp(d,f=28): return sosfiltfilt(butter(2,f,btype='high',fs=SR,output='sos'),d,axis=0)
def fades(d,fin=.002,fout=.03):
    a,b=int(fin*SR),int(fout*SR); d=d.copy(); d[:a]*=np.linspace(0,1,a)[:,None]; d[-b:]*=np.linspace(1,0,b)[:,None]; return d
def norm(d,pk=.89): return d*(pk/np.abs(d).max())
def trim(d,start=None,end=None,thr=.004):
    m=np.abs(d).max(1); nz=np.where(m>thr*m.max())[0]; a=int(start*SR) if start is not None else max(0,nz[0]-int(.003*SR)); b=int(end*SR) if end is not None else min(len(d),nz[-1]+int(.05*SR)); return d[a:b]
def save(name,d): sf.write('%s/%s.wav'%(OUT,name),np.clip(d,-1,1),SR,subtype='PCM_16'); print(name,'%.2f s'%(len(d)/SR),d.shape[1],'ch peak %.2f'%np.abs(d).max())
save('air_horn',norm(fades(trim(hp(load('airhorn'))))))
save('alarm',norm(fades(trim(hp(load('alarm'))),.002,.02),.8))
save('ba_dum_tss',norm(fades(trim(hp(load('badumtss'))))))
# ding: starts at 0.038 s as marked, tail kept until it has rung out
save('ding',norm(fades(trim(hp(load('ding'),60),start=.038,end=1.75),.001,.25)))
# bass drop: the recording plus harmonics locked to its own falling pitch, so it reads on small speakers
b=hp(load('bass_drop'),12); m=b.mean(1); lo=sosfiltfilt(butter(4,[14,110],btype='band',fs=SR,output='sos'),m); an=hilbert(lo); ph=np.unwrap(np.angle(an)); env=sosfiltfilt(butter(2,12,fs=SR,output='sos'),np.abs(an))
f=np.gradient(ph)*SR/(2*np.pi); f=sosfiltfilt(butter(2,8,fs=SR,output='sos'),f); keep=np.clip((f-16)/8,0,1)   # fade the layer out below about 20 Hz, where the track is no longer steady
lay=(.50*np.sin(2*ph)+.34*np.sin(3*ph+.4)+.22*np.sin(4*ph)+.10*np.sin(6*ph))*env*keep; lay=sosfiltfilt(butter(2,1800,fs=SR,output='sos'),np.tanh(lay*1.4))
print('bass drop pitch: %.1f Hz at 0.3 s, %.1f Hz at 2 s'%(f[int(.3*SR)],f[int(2*SR)]))
save('bass_drop',norm(fades(b+.6*lay[:,None],.002,.05)))
# ta-da: the recording, cleaned, plus the synth fanfare in the same key (C), chords landing at the same moments
t=hp(load('tada'),40); t=fades(t,.004,.06); n=len(t); x=np.arange(n)/SR; split=.12
saw=lambda fr: 2*((x*fr)%1)-1
ta=sum(saw(q) for q in (392.0,493.88,587.33)); da=sum(saw(q) for q in (523.25,659.26,783.99))
syn=np.where(x<split,np.tanh(ta*.7)*np.exp(-x*6),np.tanh(da*.7)*np.exp(-(x-split)*2.4)); syn=sosfiltfilt(butter(2,7000,fs=SR,output='sos'),syn)
for edge in (0,split):
    a=int(edge*SR); k=int(.003*SR); syn[a:a+k]*=np.linspace(0,1,k)
    if a>k: syn[a-k:a]*=np.linspace(1,0,k)
t=t/np.abs(t).max(); save('ta_da',norm(fades(t+.38*syn[:,None],.003,.08)))
# second batch: drums, sparkle and the fart set. Gentle only: no tone changes except a soft top roll-off on the fart recording.
from scipy.signal import sosfilt
def shelf_down(d,f=8000,db=-3):
    lo=sosfiltfilt(butter(1,f,fs=SR,output='sos'),d,axis=0); return lo+(d-lo)*10**(db/20)
save('gabber_kick',norm(fades(hp(load('gabberkick'),16),.0005,.01)))
save('sparkle',norm(fades(trim(hp(load('sparkle'),60)),.002,.08)))
save('snare',norm(fades(hp(load('snare.wav'),30),.0005,.02)))
save('snare_roll',norm(fades(trim(hp(load('snareroll'),30)),.001,.03)))
ft=shelf_down(hp(load('fart'),25))
for i,(a,b) in enumerate([(0.64,1.31),(1.46,1.84),(2.06,2.30),(2.56,3.04),(3.28,7.60)]):
    save('fart_%d'%(i+1),norm(fades(ft[int((a-.012)*SR):int((b+.06)*SR)],.004,.05)))
save('fart_medley',norm(fades(ft[int(.628*SR):int(7.66*SR)],.004,.06)))
for k,nm in (('laser1','laser_1'),('laser2','laser_2'),('spacelaser','space_laser')):
    save(nm,norm(fades(trim(hp(load(k),40)),.001,.04)))
save('wow',norm(fades(trim(hp(load('WOW'),40)),.002,.04)))
save('boom',norm(fades(trim(hp(load('boomft'),18)),.001,.06)))
save('sad_trombone',norm(fades(trim(hp(load('sadtrombone.wav'),40)),.002,.05)))
save('sad_trombone_2',norm(fades(trim(hp(load('sadtrombone2'),40)),.002,.05)))
