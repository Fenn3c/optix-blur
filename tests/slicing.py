"""Regression for stair-stepped background copies, edge contamination and depth coverage."""
from native import render, np,root
import json
h,w=213,481
y,x=np.indices((h,w))
d=np.minimum(np.hypot(x-146,y-89)-48,abs(x-233-.35*y)-6)
mask=d<0
z=np.repeat(np.where(mask,.15,.85).astype('f')[:,:,None],4,axis=2)
clean=np.ones_like(z)
clean[mask,:3]=[.03,.12,.19]
source=clean.copy()
# An RGB fringe on the background side of the depth discontinuity.
source[(d>=0)&(d<2),:3]=[.35,.53,.62]
params=dict(quality=3,engine=1,scale=6,slicing=1,focus=.85,depth=1,cut=.5,fill=64)
result={}
def measure(name,a,b,tol):
    err=abs(a-b)
    result[name]={'mae':float(err.mean()),'max':float(err.max())}
    print(name,result[name],flush=True)
    assert np.isfinite(a).all() and np.isfinite(b).all() and err.mean()<tol,name
test=render([source,z],**params)
expected=render(clean,quality=3,engine=1,scale=6,focus=.7)
measure('blurred silhouette vs isolated foreground',test,expected,.0001)
measure('eroded fringe vs clean',test,render([clean,z],**params),.0001)
measure('opacity',test[:,:,3],np.ones((h,w)),.00001)
measure('CPU vs CUDA',test,render([source,z],mode=0,**params),.0002)
measure('fill variation',test,render([source,z],**dict(params,fill=96)),.0002)
measure('determinism',test,render([source,z],**params),1e-8)
measure('zero scale',source,render([source,z],**dict(params,scale=0)),1e-5)
# At an intermediate blur radius the RGB edge is intentionally suppressed
# only partially. Compare with the same fringe without any suppression.
small=[np.ascontiguousarray(m[:,:381]) for m in (source,z)]
target=render(np.ascontiguousarray(clean[:,:381]),quality=3,engine=1,scale=6,focus=.7)
medium=render(small,**params)
raw=render(small[0],quality=3,engine=1,scale=6,focus=.7)
fraction=float(abs(medium-target).mean()/abs(raw-target).mean())
result['intermediate fringe fraction']=fraction
print('intermediate fringe fraction',fraction)
assert 0<fraction<.35
for depth in [0.,1.]:
    a=render([source,np.full_like(z,depth)],**params)
    b=render(source,scale=6,focus=.85-depth,quality=3,engine=1)
    measure('single plane '+str(depth),a,b,.00003)
for i in [0,1,2]:
    tiny=[np.ascontiguousarray(m[28:67,105:180,:]) for m in (source,z)]
    options=dict(params,quality=0,engine=i,ca=.04,gm=.015,fill=2.25)
    measure('odd extent, engine '+str(i),render(tiny,mode=0,**options),render(tiny,**options),.001)
(root/'build'/'slicing.json').write_text(json.dumps(result,indent=2))
