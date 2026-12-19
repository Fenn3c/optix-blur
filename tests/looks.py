"""Validate all embedded optical presets, CPU/CUDA agreement and anamorphic axes."""
import json
from native import root,render,np
catalog=json.loads((root/'presets'/'Looks.json').read_text(encoding='utf8'))
assert len(catalog['looks'])==36
y,x=np.indices((69,173),dtype='f')
image=np.random.default_rng(42).random((*y.shape,4),dtype='f')*.45
image[30:34,88:91,:3]=2.
image[:,:,3]=1
z=image.copy()
z[:,:,0]=np.where(x<47,1.65,14+.1*y)
src=[image,z]
opts=dict(depth=1,units=1,distance=1.65,cut=4,quality=1)
stats={}
for item in catalog['looks']:
    i=item['id']
    manual={**catalog['defaults'],**item['values']}
    a=render(src,look=i,**opts)
    b=render(src,**manual,**opts)
    assert np.isfinite(a).all() and np.array_equal(a,b),(item['name'],abs(a-b).max())
    c=render(src,mode=0,look=i,**opts)
    mae=float(abs(a-c).mean())
    stats[item['name']]=mae
    assert np.isfinite(c).all() and mae<.002,(i,mae)
print('CPU vs CUDA: worst mean abs error',max(stats.values()))
a=render(src,look=13,sizeTrim=.8,lightTrim=-2,**opts)
p={**catalog['defaults'],**catalog['looks'][12]['values']}
p['scale']*=.8
p['boost']-=2.
assert np.allclose(a,render(src,**opts,**p),atol=.0002)
y,x=np.indices((199,641),dtype='f')
x-=320;y-=99
lamp=np.zeros((199,641,4),'f')
lamp[:,:,3]=1
lamp[:,:,:3]=np.exp(-.5*(x*x+y*y))[:,:,None]*8
def aspect(img):
    w=img[:,:,:3].sum(2)
    return float(np.sqrt((w*y*y).sum()/(w*x*x).sum()))
measure={}
for axis in [0,90]:
    opts=dict(focus=3,scale=2.2,quality=5,glass=0,coverage=.2,engine=1,smooth=.6,squeeze=2,axis=axis)
    clean=render(lamp,**opts)
    streak=render(lamp,streak=2,streakLength=.18,**opts)-clean
    ratio=aspect(clean)
    line=aspect(np.maximum(streak,0))
    print(axis,ratio,line)
    measure[str(axis)]=dict(bokeh_height_width=ratio,streak_height_width=line)
    assert abs(ratio/(2 if axis==0 else .5)-1)<.05
    assert line<.15 if axis==0 else line>6.
metrics={'manual_equals_ofx':len(stats),'cpu_vs_cuda_mae':stats,'axis_measurements':measure}
(root/'build'/'looks.json').write_text(json.dumps(metrics,indent=2))
