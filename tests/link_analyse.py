import numpy as np, sys
aud=[];sc=[];ang=[]
cur=None
for line in open(sys.argv[1]):
    if line.startswith('AUD'): cur=float(line.split()[1])
    elif line.startswith('LINK') and cur is not None:
        _,z,a,c=line.split(); aud.append(cur); sc.append(float(z)); ang.append(float(a))
aud=np.array(aud[200:]); sc=np.array(sc[200:]); ang=np.array(ang[200:])
def hp(x,n=40): return x-np.convolve(x,np.ones(n)/n,'same')
A=hp(aud); Z=hp(sc)
print("  ".join("lag %dms %.2f"%(lag*23, np.corrcoef(A[:len(A)-lag],Z[lag:])[0,1]) for lag in [0,1,2,4,8]))
print("zoom pulse %.2f..%.2fx, angle std %.0f deg"%(sc.min(),sc.max(),np.degrees(ang.std())))
