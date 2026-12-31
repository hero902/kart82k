"""Looks for one-pixel gaps between road pieces while driving a lap."""
from drive import *
t=int(sys.argv[1]); boot(SRC + "kart-packed.exe", open(SRC + "Kart82K.mcd", "rb").read()); start_quick(t,1,0)
while word("countdown")>=20: run(1)
hits=[]; n=0; first=None
while word("state")==7 and n<1500:
    run(1,pilot()); n+=1; im=np.asarray(shot().convert("RGB")).astype(int)[120:236]
    for x0,x1 in ((82,118),):
        e=(im[:,x0:x1,1]-(im[:,x0:x1,0]+im[:,x0:x1,2])/2).mean(1); j=e[1:-1]-np.maximum(e[:-2],e[2:]); 
        if j.max() > 74: hits.append((n,P("seg"),P("along"),int(j.argmax())+121,round(j.max()))); first=first or shot().save("line%d.png"%t) or 1
print("seams track", t, "ALL OK" if not hits else "FAIL", hits[:8])
