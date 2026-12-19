#include "types.h"
#include "optics.h"
#include "image.h"
#include "flare.h"
#define KERNEL(name) extern "C" __global__ void name(const __grid_constant__ Render r)
#define XY(w,h) int x=blockDim.x*blockIdx.x+threadIdx.x,y=blockDim.y*blockIdx.y+threadIdx.y; if(x>=(w)||y>=(h))return;
KERNEL(pickK){if(!threadIdx.x&&!threadIdx.y)*r.probe=focusAtPoint(r);}
KERNEL(planeK){XY(r.x1-r.x0,r.y1-r.y0) previewPlane(r,x+r.x0,y+r.y0);}
KERNEL(streakK){XY(r.streakWrite.w,r.streakWrite.h) streakPass(r,x,y);}
KERNEL(prepareK){XY(r.w,r.h) prepare(r,x,y);}
KERNEL(guardXK){XY(r.w,r.h) guardX(r,x,y);}
KERNEL(guardYK){XY(r.w,r.h) guardY(r,x,y);}
KERNEL(pullK){XY(r.lowColor.w,r.lowColor.h) pull(r,x,y);}
KERNEL(guideK){XY(r.guide.w,r.guide.h) guide(r,x,y);}
KERNEL(pushK){XY(r.lowColor.w,r.lowColor.h) push(r,x,y);}
KERNEL(separateK){XY(r.w,r.h) separate(r,x,y);}
KERNEL(depthXK){XY(r.w,r.h) depthX(r,x,y);}
KERNEL(depthYK){XY(r.w,r.h) depthY(r,x,y);}
KERNEL(matteK){XY(r.w,r.h) matte(r,x,y);}
KERNEL(shrinkK){XY(r.small.w,r.small.h) shrink(r,x,y);}
KERNEL(bakeK){XY(r.samples,(r.p.engine?r.nx*r.ny:((r.nx-1)/r.steps+1)*((r.ny-1)/r.steps+1))) bake(r,x,y);}
KERNEL(polyK){XY(r.samples,r.nx*r.ny) polynomial(r,x,y);}
KERNEL(identifyK){XY(r.tilesX,r.tilesY) identify(r,x,y);}
KERNEL(chooseK){
    __shared__ float score[128];
    __shared__ int winner[128];
    const int tid=threadIdx.y*16+threadIdx.x;
    for(int k=0;k<r.p.lights;k++){
        float best=0;int idx=0;
        for(int i=tid;i<r.tilesX*r.tilesY;i+=128){
            Peak a=r.peaks[i];
            if(a.key<=best)continue;
            bool valid=true;
            for(int j=0;j<k;j++){
                Peak b=r.sources[j];
                if(square(a.x-b.x)+square(a.y-b.y)<square(.05f*r.w))valid=false;
            }
            if(valid){best=a.key;idx=i;}
        }
        winner[tid]=idx;score[tid]=best;
        __syncthreads();
        for(int stride=64;stride>0;stride/=2){
            if(tid<stride){
                const int b=tid+stride;
                if(score[tid]<score[b] || (score[tid]==score[b]&&winner[tid]>winner[b])){
                    score[tid]=score[b];winner[tid]=winner[b];
                }
            }
            __syncthreads();
        }
        if(!tid)r.sources[k]=score[0]>0?r.peaks[winner[0]]:Peak{};
        __syncthreads();
    }
}
KERNEL(ghostK){XY(r.ghostSamples,r.p.lights*r.lens.n*r.lens.n) reflectPair(r,x,y);}
KERNEL(fastK){XY(r.x1-r.x0,r.y1-r.y0) renderPixel<true,false>(r,x+r.x0,y+r.y0);}
KERNEL(imageK){XY(r.x1-r.x0,r.y1-r.y0) renderPixel<false,false>(r,x+r.x0,y+r.y0);}
KERNEL(directK){XY(r.x1-r.x0,r.y1-r.y0) renderPixel<false,true>(r,x+r.x0,y+r.y0);}
