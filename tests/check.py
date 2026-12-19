"""Exercise physical pupil transfer, GPU/CPU parity and optional pre-rendered host frames."""
from native import *
import OpenEXR,json
from pattern import scene
meas={}
def check(k, ok, v):
    meas[k]=float(v)
    print(k,v)
    assert ok,k
def finite(x):
    assert np.isfinite(x).all()
def mae(a,b):return float(np.abs(a-b).mean())
a=scene(320,180)
rng=np.random.default_rng(413)
grain=rng.random(a.shape,dtype='f')
unit=np.ones_like(a)
for lens in range(6):
    t=render(unit,view=2,lens=lens,quality=2)
    assert 0.02<t[0,0,0] and t[90,160,0]>.7
    p=render(grain,lens=lens,quality=1,focus=2)
    s=render(grain,lens=lens,quality=1,focus=2,engine=1)
    d=render(grain,lens=lens,quality=1,focus=2,engine=2)
    finite(p);finite(s);finite(d)
    check(f'poly-vs-direct-{lens}',mae(p,d)<.02,mae(p,d))
    check(f'atlas-vs-direct-{lens}',mae(s,d)<.02,mae(s,d))
    test=render(grain,lens=lens,quality=1,focus=2,mode=0)
    check(f'cpu-gpu-{lens}',mae(p,test)<.002,mae(p,test))
    check(f'constant-{lens}',mae(render(unit,lens=lens),unit)<.00001,mae(render(unit,lens=lens),unit))
for mode in range(9):
    test=render(grain,encoding=mode,focus=0)
    check(f'encoding-roundtrip-{mode}',mae(test,grain)<.00002,mae(test,grain))
a=scene(960,540)
b=render(a,focus=3,quality=3)
ratio=b[:,:,:3].sum()/a[:,:,:3].sum()
check('energy',abs(ratio-1)<.02,ratio)
test=render(a,focus=3,quality=3,blades=5,coma=.2,astig=.12,swirl=.15)
check('creative-change',mae(b,test)>.001,mae(b,test))
flare=render(a,flare=15,view=3,coating=.15)
check('ghost-signal',flare[:,:,:3].max()>0,flare[:,:,:3].max())
b=render(grain)
for k in [1,2,3,4,5,6]:
    sources=[grain]+[None]*10
    sources[k]=grain
    if k==1:settings={'depth':1}
    elif k==2:settings={'mapAngle':45}
    elif k==3:settings={'hoodSize':.8}
    elif k==4:settings={'glitter':1,'glitterAmount':1.5}
    elif k==5:settings={'zB':1.2}
    else:settings={'distort':1,'warp':18}
    out=render(sources,**settings)
    finite(out)
    check(f'aux-{k}',mae(out,b)>.0001,mae(out,b))
for k in ('flat','z'):
    nuke=root/f'build/nuke-{k}.exr'
    resolve=root/f'build/final-{k}0000.exr'
    plugin=root/'dist/OptixBlur.ofx.bundle/Contents/Win64/OptixBlur.ofx'
    if nuke.exists() and resolve.exists() and min(nuke.stat().st_mtime,resolve.stat().st_mtime)>=plugin.stat().st_mtime:
        a,b=[OpenEXR.File(str(p)).channels()['RGBA'].pixels for p in (nuke,resolve)]
        check(f'host-max-{k}',np.array_equal(a,b),np.abs(a-b).max())
(root/'build/checks.json').write_text(json.dumps(meas,indent=2))
