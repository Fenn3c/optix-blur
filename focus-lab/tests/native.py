import numpy as np
from pathlib import Path
import ctypes as C,time,atexit
root=Path(__file__).resolve().parents[2]
lib=C.CDLL(str(root/'dist/OptixFocusLab.ofx.bundle/Contents/Win64/OptixFocusLab.ofx'))
lib.OptixTest.argtypes=[C.POINTER(C.c_void_p),C.c_void_p,C.c_int,C.c_int,C.c_char_p,C.c_int,C.c_char_p]
atexit.register(lib.OptixRelease)
def render(src,mode=1,**settings):
    inputs=src if isinstance(src,list) else [src]
    h,w,_=inputs[0].shape
    ptrs=(C.c_void_p*11)()
    for i,im in enumerate(inputs):
        if im is not None:
            assert im.flags.c_contiguous and im.dtype==np.float32 and im.shape==(h,w,4)
            ptrs[i]=im.ctypes.data
    dst=np.empty_like(inputs[0])
    err=C.create_string_buffer(512)
    opts=" ".join('%s %s'%(k,v) for k,v in settings.items()).encode()
    if lib.OptixTest(ptrs,dst.ctypes.data,w,h,opts,mode,err):raise RuntimeError(err.value)
    return dst
if __name__=='__main__':
    img=np.random.default_rng(42).random((180,320,4),dtype='f')
    for s in ({},{'view':2},{'engine':1},{'engine':2,'quality':0},{'depth':2},{'flare':5,'flareThreshold':.8,'view':3}):
        a,b=[render(img,mode=i,**s) for i in [1,0]]
        print(s,'mean',a.mean(),'min',a.min(),'max',a.max(),'CPU diff',abs(a-b).mean(),abs(a-b).max(),flush=True)
    for w in [1920,3840]:
        im=np.ones((w*9//16,w,4),dtype='f')
        for q in range(3):
            times=[]
            for j in range(5):
                t=time.perf_counter();out=render(im,quality=q);times.append(round((time.perf_counter()-t)*1000,1))
            print(w,q,times,out.mean(),flush=True)
