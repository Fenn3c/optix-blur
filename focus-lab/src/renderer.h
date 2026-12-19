#pragma once
#include <windows.h>
#include <cuda.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <vector>
#include <string>
#include <thread>
#include <mutex>
#include <stdexcept>
#include <memory>
#include <atomic>
using std::isfinite;
#include "types.h"
#include "optics.h"
#include "image.h"
#include "flare.h"
#include "embedded.h"
#include "looks.h"
static const Lens designs[]={
#include "glass.inc"
};
static_assert(sizeof(Render)<4096 && sizeof(F)==16 && sizeof(void*)==8);
static void setup(Render& r){
    auto &p=r.p;
    applyLook(p);
    r.axis=rotate({1.f,0.f},p.axis*RD);
    r.w=r.in[0].w;r.h=r.in[0].h;
    r.lens=designs[indexIn(p.lens,6)];
    float widths[]={36,24.89f,23.6f,17.3f,44,54.12f,p.sensor};
    int rays[]={16,48,128,320,768,1792};
    r.samples=rays[indexIn(p.quality,6)];
    r.sensor=widths[indexIn(p.format,7)];
    r.pxmm=p.scale*r.w/r.sensor;
    r.flat=defocus(r,p.units?p.subject:0);
    r.zoom=fmaxf(.25f,1.f+p.breath*(p.units?plane(r.lens,p.distance):p.focus));
    r.axisZoom=fmaxf(.25f,1.f+p.scopeBreath*(p.units?plane(r.lens,p.distance):p.focus));
    if(p.depth==1&&!r.in[Depth].data)p.depth=0;
    r.nx=33;r.ny=25;r.steps=2;
    r.stepBlur=p.smooth*1.42f*r.pxmm*r.lens.aperture*p.iris/(r.lens.f*r.lens.A*sqrtf(float(r.samples)));
    // A shaped pupil discards part of the sunflower sequence. Estimate the
    // remaining sample density when choosing the reconstruction footprint.
    if(p.cutout){
        float fraction[]={1.f,1.f-square(p.obstruction),.34f,.52f,.36f,.59f};
        r.stepBlur/=sqrtf(fmaxf(.16f,fraction[indexIn(p.cutout,6)]));
    }
    float blur=(p.depth?p.limit:fabsf(r.flat))*r.stepBlur;
    float lod=clampf(log2f(fmaxf(1,blur)),0,5);
    r.level=int(ceilf(lod));
    r.blend=lod-(r.level-1);
    r.down=1;
    r.tilesX=(r.w+15)/16;r.tilesY=(r.h+15)/16;
    r.ghostSamples=1024<<std::min(p.quality,4);
    Path q{};V temp{};
    aim(r.lens,{},{},q,temp);
    r.chief=fmaxf(.1f,q.energy);
    if(p.view==6)diagramPaths(r);
}
static bool simplePlate(const Render& r){
    return !r.p.depth&&!r.p.ca&&!r.p.gm&&!r.in[A].data&&!r.in[B].data&&!r.in[C].data;
}
template<class Body> static void parallel(int rows,Body f){
    int n=std::min({(int)std::thread::hardware_concurrency(),16,rows});
    std::atomic<int> next{0};
    auto work=[&](){for(;;){int y=next++;if(y>=rows)break;f(y);}};
    std::vector<std::thread> threads;
    try{for(int j=1;j<n;j++)threads.emplace_back(work);}catch(...){}
    work();
    for(auto& t:threads)t.join();
}
static int knotCount(const Render& r){return ((r.nx-1)/r.steps+1)*((r.ny-1)/r.steps+1);}
// Hardware and CPU share the pass order and the same half-pixel pyramid.
// The final fractional octave is blended, so animating Fill is continuous.
constexpr int maxOctaves=8;
enum class Stage {Reduce, Support, Expand};
template<class Create,class Run>
static void rebuild(Render& r,Create create,Run run){
    Texture colors[maxOctaves]{},weights[maxOctaves]{};
    float reach=clampf(log2f(r.p.fill),1.f,float(maxOctaves));
    int count=int(ceilf(reach));
    for(int i=0;i<count;i++){
        r.down=i;
        int div=2<<i;
        int w=(r.w+div-1)/div,h=(r.h+div-1)/div;
        r.highColor=i?colors[i-1]:r.full;
        r.highZ=i?weights[i-1]:r.depth;
        create(colors[i],weights[i],i,w,h);
        r.lowColor=colors[i];r.lowZ=weights[i];
        run(Stage::Reduce,w,h);
    }
    // These descriptor slots are unused until the render mips are built.
    // Read the original, unextended coverage before the push phase.
    r.octaves=std::min(count-1,5);
    for(int j=0;j<r.octaves;j++){
        r.maskMip[j]=weights[j+1];
        r.backMip[j]=colors[j+1];
    }
    if(r.p.transition>0.f && r.octaves>0)run(Stage::Support,r.guide.w,r.guide.h);
    for(int i=count-2;i>=0;i--){
        r.lowColor=colors[i];r.lowZ=weights[i];
        r.highColor=colors[i+1];r.highZ=weights[i+1];
        r.reach=std::min(1.f,reach-(i+1));
        run(Stage::Expand,colors[i].w,colors[i].h);
    }
}
// Dyadic line convolution after highlight extraction. All levels are accumulated
// with fractional final scale to keep animated length continuous.
template<class Run>
static void spread(Render& r,Texture a,Texture b,Run run){
    r.streakWrite=a;r.streakStep=0;
    run();
    float stop=clampf(log2f(fmaxf(2.f,r.p.streakLength*r.w*.25f)),1.f,13.f);
    for(int i=0;i<int(ceilf(stop));i++){
        r.streakRead=a;r.streakWrite=b;
        r.streakStep=float(1<<i);
        r.streakWeight=std::min(1.f,stop-i)*(i<2?.13f:.55f);
        run();
        std::swap(a,b);
    }
}
static void applyPoint(Render& r,float value,float* sampled){
    if(sampled)*sampled=value;
    if(value==noPick)return;
    auto& p=r.p;
    if(p.units)p.distance=value;else p.focus=value;
    r.validPick=1;
    float mm=p.units?plane(r.lens,value):value;
    r.zoom=fmaxf(.25f,1.f+p.breath*mm);
    r.axisZoom=fmaxf(.25f,1.f+p.scopeBreath*mm);
    r.flat=defocus(r,p.units?p.subject:0);
}
static void cpu(Render r,float* sampled=nullptr){
    applyPoint(r,focusAtPoint(r),sampled);
    if(r.p.focusPlane){
        parallel(r.y1-r.y0,[&](int row){
            for(int x=r.x0;x<r.x1;x++)previewPlane(r,x,row+r.y0);
        });
        return;
    }
    std::vector<std::vector<F>> storage;
    auto create=[&](Texture& t,int w,int h){
        storage.emplace_back(size_t(w)*h);
        t={storage.back().data(),w,h,w,0};
    };
    create(r.full,r.w,r.h);
    if(r.p.streak>0.f&&(r.p.view==0||r.p.view==3)){
        Texture a{},b{};
        int w=(r.w+1)/2,h=(r.h+1)/2;
        create(a,w,h);create(b,w,h);create(r.streakSum,w,h);
        spread(r,a,b,[&](){parallel(h,[&](int y){for(int x=0;x<w;x++)streakPass(r,x,y);});});
    }
    if(r.p.depth){
        create(r.depth,r.w,r.h);
        if(r.p.slicing)create(r.filled,r.w,r.h);
    }
    for(int k=0;k<3;k++)if(r.in[A+k].data)create(r.layer[k],r.w,r.h);
    parallel(r.h,[&](int y){for(int x=0;x<r.w;x++)prepare(r,x,y);});
    if(r.filled.data){
        create(r.front,r.w,r.h);
        create(r.guide,(r.w+3)/4,(r.h+3)/4);
        create(r.repair,r.guide.w,r.guide.h);
        parallel(r.h,[&](int y){for(int x=0;x<r.w;x++)guardX(r,x,y);});
        parallel(r.h,[&](int y){for(int x=0;x<r.w;x++)guardY(r,x,y);});
        rebuild(r,[&](Texture& a,Texture& b,int i,int w,int h){
            create(a,w,h);create(b,w,h);
        },[&](Stage stage,int w,int h){
            parallel(h,[&](int y){for(int x=0;x<w;x++){
                if(stage==Stage::Support)guide(r,x,y);
                else if(stage==Stage::Expand)push(r,x,y);
                else pull(r,x,y);
            }});
        });
        parallel(r.h,[&](int y){for(int x=0;x<r.w;x++)separate(r,x,y);});
        parallel(r.h,[&](int y){for(int x=0;x<r.w;x++)depthX(r,x,y);});
        parallel(r.h,[&](int y){for(int x=0;x<r.w;x++)depthY(r,x,y);});
        parallel(r.h,[&](int y){for(int x=0;x<r.w;x++)matte(r,x,y);});
    }
    for(int i=1;i<=r.level;i++){
        r.down=i;
        int d=1<<i;
        create(r.small,(r.w+d-1)/d,(r.h+d-1)/d);
        r.mip[i-1]=r.small;
        if(r.filled.data){
            create(r.backMip[i-1],r.small.w,r.small.h);
            create(r.maskMip[i-1],r.small.w,r.small.h);
        }
        parallel(r.small.h,[&](int y){for(int x=0;x<r.small.w;x++)shrink(r,x,y);});
    }
    std::vector<Ray> table,coarse;
    if(r.p.engine!=2){
        table.resize(r.nx*r.ny*r.samples);r.atlas=table.data();
        if(!r.p.engine){coarse.resize(knotCount(r)*r.samples);r.knots=coarse.data();}
        parallel(r.p.engine?r.nx*r.ny:knotCount(r),[&](int y){for(int i=0;i<r.samples;i++)bake(r,i,y);});
        if(!r.p.engine)parallel(r.nx*r.ny,[&](int y){for(int i=0;i<r.samples;i++)polynomial(r,i,y);});
    }
    std::vector<Peak> lights;
    if(r.p.flare>0){
        create(r.ghost,std::max(2,r.w/3),std::max(2,r.h/3));
        lights.resize(r.tilesX*r.tilesY+8);
        r.peaks=lights.data();r.sources=r.peaks+r.tilesX*r.tilesY;
        parallel(r.tilesY,[&](int y){for(int x=0;x<r.tilesX;x++)identify(r,x,y);});
        choose(r);
        for(int k=0;k<r.p.lights*r.lens.n*r.lens.n;k++)
            for(int i=0;i<r.ghostSamples;i++)reflectPair(r,i,k);
    }
    bool simple=simplePlate(r);
    parallel(r.y1-r.y0,[&](int row){
        int y=row+r.y0;
        for(int x=r.x0;x<r.x1;x++){
            if(r.p.engine==2)renderPixel<false,true>(r,x,y);
            else if(simple)renderPixel<true,false>(r,x,y);
            else renderPixel<false,false>(r,x,y);
        }
    });
}
// Load the NVIDIA driver on demand. No runtime, SDK or NVRTC required on the host.
#define API_FUNCTIONS(X) \
 X(cuInit) X(cuDeviceGet) X(cuDevicePrimaryCtxRetain) X(cuDevicePrimaryCtxRelease_v2) \
 X(cuCtxPushCurrent_v2) X(cuCtxPopCurrent_v2) X(cuCtxGetCurrent) X(cuGetErrorName) \
 X(cuModuleLoadData) X(cuModuleGetFunction) X(cuLaunchKernel) X(cuModuleUnload) \
 X(cuMemAlloc_v2) X(cuMemFree_v2) X(cuMemcpy2DAsync_v2) X(cuMemsetD8Async) \
 X(cuTexObjectCreate) X(cuTexObjectDestroy) X(cuStreamSynchronize) X(cuMemcpyDtoHAsync_v2)
struct Driver{
#define DECL(name) decltype(&name) f_##name=nullptr;
    API_FUNCTIONS(DECL)
#undef DECL
    HMODULE dll=nullptr;
    CUcontext primary=nullptr;
    CUdevice device{};
    bool initialized=false;
    void check(CUresult e,const char* call){
        if(!e)return;
        const char* text=nullptr;f_cuGetErrorName(e,&text);
        throw std::runtime_error(std::string(call)+" "+(text?text:"CUDA failure"));
    }
#define GPU(call,...) driver.check(driver.f_##call(__VA_ARGS__),#call)
    void load(){
        if(initialized)return;
        if(!dll)dll=LoadLibraryExW(L"nvcuda.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!dll)throw std::runtime_error("NVIDIA driver not available");
#define GET(name) f_##name=reinterpret_cast<decltype(f_##name)>(GetProcAddress(dll,#name)); if(!f_##name)throw std::runtime_error(#name);
        API_FUNCTIONS(GET)
#undef GET
        check(f_cuInit(0),"cuInit");
        initialized=true;
    }
};
static Driver driver;
struct ScopedContext{
    bool pushed=false;
    CUcontext ctx=nullptr;
    ScopedContext(bool external){
        driver.load();
        if(external){
            GPU(cuCtxGetCurrent,&ctx);
            if(!ctx)throw std::runtime_error("Host did not bind a CUDA context");
        }else{
            if(!driver.primary){
                GPU(cuDeviceGet,&driver.device,0);
                GPU(cuDevicePrimaryCtxRetain,&driver.primary,driver.device);
            }
            ctx=driver.primary;
            GPU(cuCtxPushCurrent_v2,ctx);
            pushed=true;
        }
    }
    ~ScopedContext(){if(pushed){CUcontext old;driver.f_cuCtxPopCurrent_v2(&old);}}
};
struct Allocation{
    CUdeviceptr ptr=0;
    size_t bytes=0;
    int w=0,h=0;
    CUtexObject id=0;
    void clear(){
        if(id)driver.f_cuTexObjectDestroy(id);
        if(ptr)driver.f_cuMemFree_v2(ptr);
        *this={};
    }
    template<class T> T* allocate(size_t n){
        if(n*sizeof(T)>bytes){
            clear();GPU(cuMemAlloc_v2,&ptr,n*sizeof(T));bytes=n*sizeof(T);
        }
        return reinterpret_cast<T*>(ptr);
    }
    Texture texture(int width,int height){
        int stride=(width+31)&~31;
        F* data=allocate<F>(size_t(stride)*height);
        if(!id||w!=width||h!=height){
            if(id){driver.f_cuTexObjectDestroy(id);id=0;}
            CUDA_RESOURCE_DESC res{};
            res.resType=CU_RESOURCE_TYPE_PITCH2D;
            res.res.pitch2D={ptr,CU_AD_FORMAT_FLOAT,4,size_t(width),size_t(height),size_t(stride)*sizeof(F)};
            CUDA_TEXTURE_DESC tex{};
            tex.filterMode=CU_TR_FILTER_MODE_LINEAR;
            tex.addressMode[0]=tex.addressMode[1]=CU_TR_ADDRESS_MODE_CLAMP;
            GPU(cuTexObjectCreate,&id,&res,&tex,nullptr);
            w=width;h=height;
        }
        return {data,w,h,stride,id};
    }
};
enum Kernel {Prep,GuardX,GuardY,Pull,Guide,Push,Separate,DepthX,DepthY,MattePass,Shrink,Bake,Poly,Identify,Choose,Ghost,Fast,ImagePass,Direct,Streak,PickPoint,PlanePreview,NumKernels};
struct GPUCache{
    CUcontext ctx=nullptr;CUmodule mod=nullptr;CUfunction fn[NumKernels]{};
    Allocation input[Slots],output,full,depth,filled,small[5],layer[3],atlas,knots,ghost,peaks;
    Allocation lines[3],probe;
    Allocation front,guide,repair,colors[maxOctaves],weights[maxOctaves];
    std::string key;
    void release(){
        if(!ctx)return;
        CUcontext old;
        if(driver.f_cuCtxPushCurrent_v2(ctx)==CUDA_SUCCESS){
            for(auto& a:input)a.clear();
            for(auto& a:layer)a.clear();
            for(auto& a:small)a.clear();
            for(auto& a:lines)a.clear();
            front.clear();guide.clear();repair.clear();probe.clear();
            for(auto& a:colors)a.clear();
            for(auto& a:weights)a.clear();
            for(auto* a:{&output,&full,&depth,&filled,&atlas,&knots,&ghost,&peaks})a->clear();
            if(mod)driver.f_cuModuleUnload(mod);
            driver.f_cuCtxPopCurrent_v2(&old);
        }
        *this={};
    }
    void bind(CUcontext c){
        if(c==ctx&&mod)return;
        release();
        ctx=c;
        const char* names[]={"prepareK","guardXK","guardYK","pullK","guideK","pushK","separateK","depthXK","depthYK","matteK","shrinkK","bakeK","polyK","identifyK","chooseK","ghostK","fastK","imageK","directK","streakK","pickK","planeK"};
        GPU(cuModuleLoadData,&mod,program);
        try{for(int i=0;i<NumKernels;i++){GPU(cuModuleGetFunction,&fn[i],mod,names[i]);}}
        catch(...){release();throw;}
    }
};
static std::mutex guard;
static GPUCache cache;
static void shutdownGPU(){
    std::lock_guard<std::mutex> lock(guard);
    cache.release();
    if(driver.primary){driver.f_cuDevicePrimaryCtxRelease_v2(driver.device);driver.primary=nullptr;}
    if(driver.dll){FreeLibrary(driver.dll);driver={};}
}
static void transfer(const Image& host,Image& dev,bool upload,CUstream stream,int x,int y,int w,int h){
    CUDA_MEMCPY2D tr{};
    tr.srcMemoryType=upload?CU_MEMORYTYPE_HOST:CU_MEMORYTYPE_DEVICE;
    tr.dstMemoryType=upload?CU_MEMORYTYPE_DEVICE:CU_MEMORYTYPE_HOST;
    auto* a=host.data+(long long)y*host.pitch+x*host.channels;
    auto* b=dev.data+(long long)y*dev.pitch+x*dev.channels;
    tr.WidthInBytes=size_t(w)*host.channels*4;
    tr.Height=host.pitch<0?1:h;
    tr.srcPitch=4*size_t(upload?abs(host.pitch):dev.pitch);
    tr.dstPitch=4*size_t(upload?dev.pitch:abs(host.pitch));
    for(int i=0;i<h;i+=int(tr.Height)){
        if(upload){tr.srcHost=a;tr.dstDevice=CUdeviceptr(b);}
        else {tr.srcDevice=CUdeviceptr(b);tr.dstHost=a;}
        GPU(cuMemcpy2DAsync_v2,&tr,stream);
        a+=host.pitch;b+=dev.pitch;
    }
}
static void gpu(Render r,bool external,CUstream stream,float* sampled=nullptr){
    std::lock_guard<std::mutex> lock(guard);
    ScopedContext context(external);
    auto& c=cache;
    c.bind(context.ctx);
    try{
        Image host=r.out;
        if(!external){
            for(int k=0;k<Slots;k++)if(r.in[k].data){
                Image src=r.in[k];auto& dest=r.in[k];
                dest.pitch=dest.w*dest.channels;
                dest.data=c.input[k].allocate<float>(size_t(dest.pitch)*dest.h);
                transfer(src,dest,true,stream,0,0,src.w,src.h);
            }
            r.out.pitch=host.w*host.channels;
            r.out.data=c.output.allocate<float>(size_t(r.out.pitch)*host.h);
        }
        auto run=[&](Kernel id,int x,int y){
            void* args[]={&r};
            GPU(cuLaunchKernel,c.fn[id],(x+15)/16,(y+7)/8,1,16,8,1,0,stream,args,nullptr);
        };
        if(r.p.picker&&r.p.depth){
            r.probe=c.probe.allocate<float>(1);
            run(PickPoint,1,1);
            float value=noPick;
            GPU(cuMemcpyDtoHAsync_v2,&value,c.probe.ptr,sizeof value,stream);
            GPU(cuStreamSynchronize,stream);
            applyPoint(r,value,sampled);
        }
        if(r.p.focusPlane){
            run(PlanePreview,r.x1-r.x0,r.y1-r.y0);
            if(!external)transfer(host,r.out,false,stream,r.x0-host.x,r.y0-host.y,r.x1-r.x0,r.y1-r.y0);
            GPU(cuStreamSynchronize,stream);
            return;
        }
        r.full=c.full.texture(r.w,r.h);
        if(r.p.streak>0.f&&(r.p.view==0||r.p.view==3)){
            int w=(r.w+1)/2,h=(r.h+1)/2;
            r.streakSum=c.lines[2].texture(w,h);
            spread(r,c.lines[0].texture(w,h),c.lines[1].texture(w,h),[&](){run(Streak,w,h);});
        }
        if(r.p.depth){
            r.depth=c.depth.texture(r.w,r.h);
            if(r.p.slicing)r.filled=c.filled.texture(r.w,r.h);
        }
        for(int k=0;k<3;k++)if(r.in[A+k].data)r.layer[k]=c.layer[k].texture(r.w,r.h);
        run(Prep,r.w,r.h);
        if(r.filled.data){
            r.front=c.front.texture(r.w,r.h);
            r.guide=c.guide.texture((r.w+3)/4,(r.h+3)/4);
            r.repair=c.repair.texture(r.guide.w,r.guide.h);
            run(GuardX,r.w,r.h);
            run(GuardY,r.w,r.h);
            rebuild(r,[&](Texture& a,Texture& b,int i,int w,int h){
                a=c.colors[i].texture(w,h);b=c.weights[i].texture(w,h);
            },[&](Stage stage,int w,int h){
                run(stage==Stage::Support?Guide:stage==Stage::Expand?Push:Pull,w,h);
            });
            run(Separate,r.w,r.h);
            run(DepthX,r.w,r.h);
            run(DepthY,r.w,r.h);
            run(MattePass,r.w,r.h);
        }
        for(int i=1;i<=r.level;i++){
            int d=1<<i;r.down=i;
            r.small=c.small[i-1].texture((r.w+d-1)/d,(r.h+d-1)/d);
            r.mip[i-1]=r.small;
            if(r.filled.data){
                // The reconstruction pyramid is dead after Separate. Reuse its buffers.
                r.backMip[i-1]=c.colors[i-1].texture(r.small.w,r.small.h);
                r.maskMip[i-1]=c.weights[i-1].texture(r.small.w,r.small.h);
            }
            run(Shrink,r.small.w,r.small.h);
        }
        if(r.p.engine!=2){
            r.atlas=c.atlas.allocate<Ray>(r.nx*r.ny*r.samples);
            auto copy=r.p;
            copy.picker=copy.focusPlane=copy.pickSize=0;
            copy.pickX=copy.pickY=copy.tolerance=0;
            copy.streak=copy.streakLength=copy.streakGate=copy.scopeBreath=copy.isolate=copy.sizeTrim=copy.lightTrim=0;
            copy.streakColor=copy.look=0;
            copy.transition=copy.focus=copy.distance=copy.film=copy.subject=copy.scale=copy.mix=copy.boost=copy.threshold=copy.vig=copy.curve=copy.ca=copy.gm=copy.breath=0;
            copy.view=copy.encoding=copy.depth=copy.units=0;
            std::string key((const char*)&copy,sizeof copy);
            key+=std::to_string(r.w)+"/"+std::to_string(r.h);
            bool animated=r.in[Aperture].data||r.in[Front].data;
            if(animated||key!=c.key){
                c.key.clear();
                if(!r.p.engine)r.knots=c.knots.allocate<Ray>(r.samples*knotCount(r));
                run(Bake,r.samples,r.p.engine?r.nx*r.ny:knotCount(r));
                if(!r.p.engine)run(Poly,r.samples,r.nx*r.ny);
                if(!animated)c.key=key;
            }
        }
        if(r.p.flare>0){
            r.ghost=c.ghost.texture(std::max(2,r.w/3),std::max(2,r.h/3));
            GPU(cuMemsetD8Async,c.ghost.ptr,0,c.ghost.bytes,stream);
            r.peaks=c.peaks.allocate<Peak>(r.tilesX*r.tilesY+8);
            r.sources=r.peaks+r.tilesX*r.tilesY;
            run(Identify,r.tilesX,r.tilesY);run(Choose,1,1);
            run(Ghost,r.ghostSamples,r.p.lights*r.lens.n*r.lens.n);
        }
        auto kernel=r.p.engine==2?Direct:simplePlate(r)?Fast:ImagePass;
        int y1=r.y1;
        // Bound each direct reference launch so long renders can coexist with the Windows display driver.
        int rows=kernel==Direct?std::max(1,1600000/(r.samples*(r.x1-r.x0))):std::max(8,160000000/(r.samples*(r.x1-r.x0)));
        for(int y=r.y0;y<y1;y+=rows){
            Render saved=r;
            r.y0=y;r.y1=std::min(y1,y+rows);
            run(kernel,r.x1-r.x0,r.y1-r.y0);
            r=saved;
        }
        if(!external)transfer(host,r.out,false,stream,r.x0-host.x,r.y0-host.y,r.x1-r.x0,r.y1-r.y0);
        GPU(cuStreamSynchronize,stream);
    }catch(...){driver.f_cuStreamSynchronize(stream);c.release();throw;}
}
