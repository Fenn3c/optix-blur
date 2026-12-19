"""Median, steady-state timings of the actual plugin. Host transfer time is measured separately."""
from native import *
import json
cu=C.WinDLL("nvcuda.dll")
def checked(code):
    if code: raise RuntimeError("CUDA error "+str(code))
checked(cu.cuInit(0))
ctx=C.c_void_p()
checked(cu.cuDevicePrimaryCtxRetain(C.byref(ctx),0))
checked(cu.cuCtxPushCurrent_v2(ctx))
results=[]
def stats(f,n):
    for _ in range(2): f()
    values=[]
    for _ in range(n):
        start=time.perf_counter()
        f()
        values.append(1000*(time.perf_counter()-start))
    return round(float(np.median(values)),2)
for w in (1920,3840):
    h=w*9//16
    img=np.random.default_rng(42).random((h,w,4),dtype='f')
    img[50:54,80:84,:3]=80
    img[:,:,3]=np.linspace(0,1,w,dtype='f')
    src,dst=C.c_void_p(),C.c_void_p()
    for ptr in (src,dst): checked(cu.cuMemAlloc_v2(C.byref(ptr),C.c_size_t(img.nbytes)))
    checked(cu.cuMemcpyHtoD_v2(src,C.c_void_p(img.ctypes.data),C.c_size_t(img.nbytes)))
    inputs=(C.c_void_p*11)()
    inputs[0]=src
    err=C.create_string_buffer(512)
    host_in=(C.c_void_p*11)()
    host_in[0]=img.ctypes.data
    out=np.empty_like(img)
    for name,q,opts in [('Draft',0,''),('Fast',1,''),('Medium',2,''),('High',3,''),('Fast + Z',1,'depth 2 gain 2 cut 1'),('Fast + ghosts',1,'flare 3'),('Midnight Blue + Z',1,'look 13 depth 2 gain 2 cut 1')]:
        flags=f'focus 1 quality {q} {opts}'.encode()
        def execute(device):
            code=lib.OptixTest(inputs if device else host_in,dst if device else out.ctypes.data,w,h,flags,2 if device else 1,err)
            if code:raise RuntimeError(err.value)
        a=stats(lambda:execute(True),9)
        b=stats(lambda:execute(False),7)
        assert np.isfinite(out).all()
        row={'width':w,'height':h,'mode':name,'gpu_ms':a,'with_transfers_ms':b}
        results.append(row)
        print(row,flush=True)
    for ptr in (src,dst): checked(cu.cuMemFree_v2(ptr))
lib.OptixRelease()
checked(cu.cuCtxPopCurrent_v2(C.byref(ctx)))
checked(cu.cuDevicePrimaryCtxRelease_v2(0))
(root/'build/timings.json').write_text(json.dumps(results,indent=2))
