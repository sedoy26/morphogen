"""Render exact engine audio and pitch telemetry for two eight-bar phrases."""
import ctypes as C, subprocess, tempfile, pathlib, wave
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
root=pathlib.Path(__file__).resolve().parents[1]
out=pathlib.Path('/mnt/data')
with tempfile.TemporaryDirectory() as d:
    lib=pathlib.Path(d)/'core.so'
    subprocess.run(['cc','-O2','-shared','-fPIC',str(root/'app/core.c'),'-lm','-o',str(lib)],check=True)
    e=C.CDLL(str(lib)); e.morph_render.argtypes=[C.POINTER(C.c_float),C.c_int]
    rate=44100; e.morph_init(rate);e.morph_convergence_preset();e.morph_set(4,100);e.morph_set(11,85);e.morph_set(7,1)
    frames=round(2*8*4*60/100*rate); audio=np.empty((frames+rate*3,2),np.float32);b=(C.c_float*512)();data=[];off=0;changed=False
    while off<len(audio):
        if not changed and off>=frames//2-2048:
            e.morph_set(25,3);changed=True
        if off>=frames and e.morph_get(7):e.morph_set(7,0)
        n=min(256,len(audio)-off);e.morph_render(b,n);audio[off:off+n]=np.ctypeslib.as_array(b)[:n*2].reshape(-1,2)
        if off//256%8==0:data.append([off/rate,e.morph_get(35)/1000,*[e.morph_get(i)/100 for i in range(38,50)]])
        off+=n
    assert np.isfinite(audio).all();assert abs(audio).max()<1
    with wave.open(str(out/'MORPHOGEN-0.5.0-convergence.wav'),'wb') as w:
        w.setnchannels(2);w.setsampwidth(2);w.setframerate(rate);w.writeframes((audio*32767).astype('<i2').tobytes())
    arr=np.array(data); np.savetxt(root/'tests/convergence-telemetry.csv',arr,delimiter=',',header='seconds,coherence,'+','.join('pitch'+str(i) for i in range(6))+','+','.join('target'+str(i) for i in range(6)),comments='')
    fig,ax=plt.subplots(figsize=(11,4.8),dpi=150);fig.patch.set_facecolor('#101512');ax.set_facecolor('#101512');colors=['#e8c477','#65d6ba','#ec897a','#b29ae8','#80b9e4','#d4a0c0']
    for i,c in enumerate(colors):
        ax.plot(arr[:,0],arr[:,i+2],color=c,lw=1.5,label=f'Voice {i+1}');ax.plot(arr[:,0],arr[:,i+8],color=c,lw=.6,ls=':',alpha=.55)
    ax.fill_between(arr[:,0],32,90,where=arr[:,1]>.95,color='#65d6ba',alpha=.09,step='mid');ax.set_ylim(36,90);ax.set_xlim(0,frames/rate);ax.set_xlabel('Time / seconds',color='#b4c6bc');ax.set_ylabel('Continuous pitch / MIDI semitones',color='#b4c6bc');ax.set_title('CONVERGENCE / six independent pitch trajectories',loc='left',color='#e5eadf',weight='bold');ax.tick_params(colors='#b4c6bc');ax.grid(alpha=.12);[sp.set_color('#37453d') for sp in ax.spines.values()];ax.legend(ncol=6,loc='upper center',facecolor='#101512',edgecolor='#37453d',labelcolor='#e5eadf',fontsize=8);fig.tight_layout();fig.savefig(out/'MORPHOGEN-0.5.0-pitches.png',facecolor=fig.get_facecolor());plt.close(fig)
    print(f'Demo: {len(audio)/rate:.2f}s, peak {abs(audio).max():.4f}, RMS {np.sqrt(np.mean(audio**2)):.4f}, stereo correlation {np.corrcoef(audio.T)[0,1]:.3f}')
