"""Render musical examples directly from the shared C DSP engine. No external samples or mastering."""
import ctypes as C, subprocess, pathlib, wave, tempfile
import numpy as np
p=pathlib.Path(__file__).resolve().parents[1]
SR=44100
with tempfile.TemporaryDirectory() as td:
 lib=pathlib.Path(td)/'morphogen.so';subprocess.run(['gcc','-O2','-shared','-fPIC',str(p/'app/core.c'),'-o',str(lib)],check=True)
 e=C.CDLL(str(lib));e.morph_render.argtypes=[C.POINTER(C.c_float),C.c_int]
 buf=(C.c_float*512)()
 def render(name,bpm,bars,setup,actions=(),tail=2.5):
  e.morph_init(SR);e.morph_set(4,bpm);setup();e.morph_set(7,1)
  barlen=SR*240/bpm;total=round(barlen*bars+SR*tail);events={round(barlen*b):func for b,func in actions};events[round(barlen*bars)]=lambda:e.morph_set(7,0)
  points=sorted(events);samples=[];n=0;chords=[];last=-1
  while n<total:
   if n in events:events[n]()
   stop=next((x for x in points if x>n),total);count=min(256,total-n,stop-n)
   e.morph_render(buf,count);samples.append(np.ctypeslib.as_array(buf)[:2*count].copy());n+=count
   chord=e.morph_get(25)
   if e.morph_get(7) and chord!=last:chords.append((round(n/SR,2),chord));last=chord
  a=np.concatenate(samples).reshape(-1,2)
  assert np.all(np.isfinite(a)) and abs(a).max()<1
  peak=float(abs(a).max());rms=float(np.sqrt(np.mean(a*a)));side=float(np.sqrt(np.mean(((a[:,0]-a[:,1])*.5)**2)));print(name,'seconds',len(a)/SR,'peak',round(peak,4),'RMS',round(rms,4),'side RMS',round(side,4),'chord timeline',chords)
  with wave.open(str(p.parent/(name+'.wav')),'wb') as f:f.setnchannels(2);f.setsampwidth(2);f.setframerate(SR);f.writeframes(np.int16(np.clip(a,-1,1)*32767).tobytes())
 def deep():
  e.morph_set(32,1);e.morph_set(11,86);e.morph_set(3,56);e.morph_set(1,24);e.morph_set(8,15)
 render('MORPHOGEN-0.3.0-deep-dub',124,16,deep,[(4,lambda:e.morph_layer_set(2,1,8)),(8,lambda:e.morph_layer_set(2,1,7)),(12,lambda:e.morph_set(2,66)),(14,lambda:e.morph_set(2,42))])
 def suspended():
  e.morph_set(32,2);e.morph_set(24,2);e.morph_set(5,9);e.morph_set(8,14);e.morph_set(0,39);e.morph_set(1,20);e.morph_set(3,76);e.morph_set(11,85);e.morph_layer_set(1,0,6);e.morph_layer_set(1,6,1);e.morph_layer_set(1,10,64);e.morph_layer_set(1,11,82);e.morph_layer_set(1,22,90);e.morph_layer_set(2,0,5);e.morph_layer_set(2,1,8);e.morph_layer_set(2,6,3);e.morph_layer_set(2,11,72);e.morph_layer_set(3,3,58)
 render('MORPHOGEN-0.3.0-suspended',90,12,suspended,[(4,lambda:e.morph_set(2,70)),(8,lambda:e.morph_set(2,35))],tail=4)
