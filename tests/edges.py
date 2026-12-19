"""Occlusion continuity under focus pulls. Uses the same compiled OFX renderer as both hosts."""
from native import root,np,render
import json
h,w=183,817
y,x=np.indices((h,w))
bar=np.abs(x-408)<14
z=np.repeat(np.where(bar,.1,1.3).astype('f')[:,:,None],4,axis=2)
src=np.ones_like(z)
src[:,:,0]=((y//33)%2)*.7+.05
src[:,:,1]=.16
src[:,:,2]=.02
src[bar,:3]=[.02,.16,.9]
params=dict(lens=0,quality=3,engine=1,scale=6,slicing=1,focus=1.3,depth=1,cut=.7,fill=78)
metrics={}
for t in [0.,1.,2.]:
    a=render([src,z],transition=t,**params)
    assert np.isfinite(a).all()
    # Blue represents foreground coverage, red the stripes visible behind it.
    mask=(a[:,:,2]-.02)/.88
    ref=(src[:,0:1,0]*(1-mask)+.02*mask)
    region=(np.abs(x-408)<11)&(y>15)&(y<h-15)
    error=float(abs(a[:,:,0]-ref)[region].mean())
    metrics['stripe error '+str(t)]=error
    print(t,'occluded stripe error',error)
    if t==0.:
        control=mask.copy()
        old=error
    else:
        delta=float(np.max(abs(control-mask)))
        print('coverage max delta',delta)
        assert delta<1.e-4
        if t==1.:
            assert error < .70*old, 'Loss of line continuity behind foreground'
            metrics['coverage max delta']=delta
            metrics['foreground outside mask']=float(np.max(mask[~bar]))
            assert float(np.max(mask[~bar]))>.1
            cpu=render([src,z],mode=0,transition=t,**params)
            metrics['CPU vs CUDA']=float(abs(a-cpu).mean())
            assert metrics['CPU vs CUDA']<.0005
for t in (0.,1.):
    sharp=render([src,z],transition=t,**dict(params,focus=.1))
    if t==0.:focus=sharp
    else:
        diff=float(np.max(abs(sharp-focus)))
        print('sharp edge max delta',diff)
        metrics['sharp edge max delta']=diff
        assert diff<1.e-5
(root/'build'/'edges.json').write_text(json.dumps(metrics,indent=2))
