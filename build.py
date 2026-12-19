"""Build the standalone Windows OpenFX bundle. Uses NVIDIA NVRTC only at build time."""
from pathlib import Path
import ctypes as C, subprocess as sp, os, re, sys, shutil
root = Path(__file__).resolve().parent
os.chdir(root)
lab = '--focus-lab' in sys.argv
build = root / 'build' / ('focus-lab' if lab else '')
build.mkdir(parents=True,exist_ok=True)
nv = Path(sys.prefix) / 'Lib/site-packages/nvidia'
cuda = nv / 'cuda_runtime/include'
ofx = Path(os.getenv('OFX_HEADERS',r'C:\ProgramData\Blackmagic Design\DaVinci Resolve\Support\Developer\OpenFX\OpenFX-1.4\include'))
toolchain = root / 'build/mingw64/bin/g++.exe'
compiler = str(toolchain) if toolchain.exists() else 'g++'
module = 'OptixFocusLab' if lab else 'OptixBlur'
src = root / ('focus-lab/src' if lab else 'src')
target = root / 'dist' / (module+'.ofx.bundle') / 'Contents/Win64' / (module+'.ofx')
target.parent.mkdir(parents=True,exist_ok=True)
def source(name):
    path = src / name
    if not path.exists():
        path = root / 'src' / name
    s=path.read_text(encoding="utf-8-sig")
    return re.sub(r'#include "([^"]+)"',lambda m:source(m[1]),s)
def compile_gpu():
    lib=nv/'cuda_nvrtc/bin'
    os.environ['PATH']=str(lib)+os.pathsep+os.environ['PATH']
    with os.add_dll_directory(str(lib)):
        builtins=C.WinDLL(str(lib/'nvrtc-builtins64_128.dll'))
        n=C.WinDLL(str(lib/'nvrtc64_120_0.dll'))
        prog=C.c_void_p()
        s=source('kernels.cu').encode()
        assert not n.nvrtcCreateProgram(C.byref(prog),s,b'compute.cu',0,None,None)
        opts=[b'--std=c++17',b'--gpu-architecture=compute_75',b'--use_fast_math',b'--extra-device-vectorization']
        rc=n.nvrtcCompileProgram(prog,len(opts),(C.c_char_p*len(opts))(*opts))
        def get(suffix):
            size=C.c_size_t()
            assert not getattr(n,'nvrtcGet'+suffix+'Size')(prog,C.byref(size))
            data=C.create_string_buffer(size.value)
            assert not getattr(n,'nvrtcGet'+suffix)(prog,data)
            return data.value.decode()
        print(get('ProgramLog'))
        if rc:sys.exit(rc)
        data=get('PTX')
        n.nvrtcDestroyProgram(C.byref(prog))
        (build/'embedded.h').write_text('static const char program[] = R"ptx('+data+')ptx";')
        print('PTX',len(data))
if '--host' not in sys.argv:compile_gpu()
if '--gpu' in sys.argv:sys.exit()
extra = ['-lopengl32'] if lab else []
sp.run([compiler,'-std=c++17','-O3','-Wall','-Wno-cast-function-type','-Wextra','-Wno-unused-parameter','-static','-shared','-s','-DNOMINMAX','-DWIN32','-I'+str(build),'-Isrc','-I'+str(ofx),'-I'+str(cuda),str(src/'host.cpp'),*extra,'-o',str(target)],check=True)
print(target, target.stat().st_size)
