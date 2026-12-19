"""Numerical tests for the DLL, using bottom-up OpenFX coordinates."""
from native import np, render, root
from time import perf_counter
import json

rng=np.random.default_rng(42)
src=rng.random((63,107,4),dtype='f')
src[...,3]=1
z=np.ones_like(src)
z[:32,:54]=.23
z[32:,:54]=.56
z[:32,54:]=.78
z[32:,54:]=.93
checks={}
def compare(name,a,b,tol=2e-6):
    err=float(np.abs(a-b).max())
    assert err<tol,(name,err)
    checks[name]=err

for mode in (0,1):
    for i,(x,y) in enumerate(((0,0),(.25,.75),(.7,.1),(1,1))):
        opts=dict(depth=1,quality=0,mode=mode,pickX=x,pickY=y,scale=3,gain=2,bias=-.1)
        reference=float(z[min(62,int(y*63)),min(106,int(x*107)),0]*np.float32(2)-np.float32(.1))
        compare('quadrant %d %d'%(mode,i),render([src,z],**opts),render([src,z],picker=0,focus=reference,**opts))
    for units in (0,1):
        opts=dict(mode=mode,quality=0,units=units,pickX=.24,pickY=.78,look=13,cut=.7)
        for depth in (1,2,3,4,5):
            source=src.copy()
            if depth!=1:source[...,(depth-3)%4]=z[...,0]
            opts.update(depth=depth)
            compare('channel %d %d %d'%(mode,units,depth),render([source,z],**opts),
                render([source,z],**opts,picker=0,distance=.56,focus=.56))
    opts=dict(mode=mode,quality=0,pickX=.24,pickY=.78,depth=1,focusPlane=1)
    bad=z.copy();bad[49,25,:]=.99
    median=render([src,bad],**opts)
    single=render([src,bad],pickSize=0,**opts)
    assert median[40,10,1]>single[40,10,1]+.2
    bad[:]=np.nan
    invalid=render([src,bad],**opts)
    assert np.isfinite(invalid).all()
    compare('no depth %d'%mode,render(src,depth=1,mode=mode),render(src,depth=0,mode=mode,picker=0))
    compare('invalid %d'%mode,render([src,bad],depth=1,mode=mode),render([src,bad],depth=1,picker=0,mode=mode))
    empty=np.zeros_like(z)
    compare('metric invalid %d'%mode,render([src,empty],depth=1,units=1,mode=mode),
            render([src,empty],depth=1,units=1,picker=0,mode=mode))
    compare('preview independent %d'%mode,render([src,z],**opts),
        render([src,z],**dict(opts,quality=5,engine=2,mix=0,flare=22,streak=4)))
    a=render([src,z],**opts)
    assert a[40,10,1]>.55 and a[15,10,1]<.55
    compare('film offset %d'%mode,render([src,z],mode=mode,pickX=.25,pickY=.75,film=.15),
            render([src,z],mode=mode,picker=0,focus=.41,film=.15),1e-5)
compare('CUDA plane vs CPU',render([src,z],mode=0,focusPlane=1),render([src,z],mode=1,focusPlane=1),.0001)
big=rng.random((1080,1920,4),dtype='f')
for mode in (0,1):
    times=[]
    for i in range(8):
        start=perf_counter()
        render(big,mode=mode,picker=1,depth=2,focusPlane=1,pickX=.2+.03*i)
        times.append((perf_counter()-start)*1000)
    checks['1080p median ms '+('CPU' if not mode else 'CUDA with transfers')]=round(float(np.median(times[2:])),2)
print(json.dumps(checks,indent=2))
(root/'build'/'focus-checks.json').write_text(json.dumps(checks,indent=2))
