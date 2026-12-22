import ctypes as C, subprocess, pathlib, tempfile, time
from PIL import Image,ImageDraw,ImageFont
import numpy as np
p=pathlib.Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as td:
 lib=pathlib.Path(td)/'morphogen.so';subprocess.run(['gcc','-O2','-shared','-fPIC',str(p/'app/core.c'),'-o',str(lib)],check=True)
 e=C.CDLL(str(lib));e.morph_row.restype=C.POINTER(C.c_uint16);e.morph_init(44100)
 worlds=['TUNNEL','TERRAIN','STRUCTURE','PLOTTER','MATTER','SIGNAL','PLASMA','RECURSION','JULIA','MANDELBROT','IFS','BRANCH'];im=Image.new('RGB',(1016,866),'#101513');d=ImageDraw.Draw(im);font=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf',14);large=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf',20);d.text((12,8),'MORPHOGEN / 0.4.0     NATIVE 240 x 240 RGB565',font=large,fill='#dce6d5')
 for w,name in enumerate(worlds):
  start=time.perf_counter();q=np.array([np.ctypeslib.as_array(e.morph_row(y,w,123,65,58,8 if w==5 else -1,0),shape=(240,)).copy() for y in range(240)],dtype=np.uint16);print(name,round((time.perf_counter()-start)*1000,2),'ms native x86 with Python overhead')
  rgb=np.stack([((q>>11)&31)*255//31,((q>>5)&63)*255//63,(q&31)*255//31],axis=-1).astype('uint8');x=10+(w%4)*252;y=40+(w//4)*274;im.paste(Image.fromarray(rgb),(x,y));d.text((x,y+243),f'{w+1:02} / {name}',font=font,fill='#dce6d5')
 im.save(p.parent/'MORPHOGEN-0.4.0-worlds.png')
