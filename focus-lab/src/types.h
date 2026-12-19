// Shared by the native host, CPU renderer and NVRTC.
#ifdef __CUDACC__
#define FN __device__ __forceinline__
#define SHORT_FN __device__ __noinline__
#else
#define FN inline
#define SHORT_FN inline
#endif
struct Params {
#define GROUP(...)
#define REAL(k,s,d,...) float k=d;
#define INT(k,s,d,...) int k=d;
#define CHOICE INT
#define BOOL INT
#include "params.def"
#undef GROUP
#undef REAL
#undef INT
#undef CHOICE
#undef BOOL
};
struct Surface { float radius, z, before, after, clear; };
struct Lens { int n, stop; float f, filmZ, A, B, aperture, circle; Surface s[13]; };
struct V { float x,y; };
struct F { float x,y,z,w; };
struct R3 { float x,y,z; };
struct Image { float* data; int w,h,pitch,x,y,channels; }; // pitch in float units
struct Texture { F* data; int w,h,stride; unsigned long long id; };
enum Slot { Source, Depth, Aperture, Front, A, B, C, DepthA, DepthB, DepthC, Matte, Slots };
struct Ray { F line, light; };
struct Peak { F color; float x,y,key,pad; };
struct Render {
    Params p;
    Lens lens;
    Image in[Slots], out;
    int x0,y0,x1,y1;
    int w,h,samples,down,nx,ny,steps;
    float sensor, pxmm, zoom, flat, stepBlur, chief;
    Texture full,small,depth,filled,layer[3],ghost;
    Texture front,mip[5],backMip[5],maskMip[5];
    Texture lowColor,lowZ,highColor,highZ;
    Texture guide,repair;
    int octaves;
    float reach;
    int level;
    float blend;
    Ray *atlas,*knots;
    Peak *peaks,*sources;
    V path[9][15];int halt[9];
    int tilesX, tilesY, ghostSamples;
    Texture streakRead,streakWrite,streakSum;
    V axis;
    float streakStep,streakWeight,axisZoom;
    float *probe;
    int validPick;
};
FN float sat(float x){return fminf(1.f,fmaxf(0.f,x));}
FN float clampf(float x,float a,float b){return fminf(b,fmaxf(a,x));}
FN int indexIn(int i,int n){return i<0?0:(i<n?i:n-1);}
FN V operator+(V a,V b){return {a.x+b.x,a.y+b.y};}
FN V operator-(V a,V b){return {a.x-b.x,a.y-b.y};}
FN V operator*(V a,float b){return {a.x*b,a.y*b};}
FN V operator/(V a,float b){return a*(1.f/b);}
FN float dot(V a,V b){return a.x*b.x+a.y*b.y;}
FN float len(V a){return sqrtf(dot(a,a));}
FN F operator+(F a,F b){return {a.x+b.x,a.y+b.y,a.z+b.z,a.w+b.w};}
FN F operator-(F a,F b){return {a.x-b.x,a.y-b.y,a.z-b.z,a.w-b.w};}
FN F operator*(F a,float b){return {a.x*b,a.y*b,a.z*b,a.w*b};}
FN F operator*(F a,F b){return {a.x*b.x,a.y*b.y,a.z*b.z,a.w*b.w};}
FN F mix(F a,F b,float t){return a+(b-a)*t;}
FN float peak(F a){return fmaxf(a.x,fmaxf(a.y,a.z));}
FN float mono(F a){return 0.2126f*a.x+0.7152f*a.y+0.0722f*a.z;}
FN float pick(F a,int c){return c==0?a.x:c==1?a.y:c==2?a.z:a.w;}
FN V rotate(V p,float r){float s=sinf(r),c=cosf(r);return {p.x*c-p.y*s,p.x*s+p.y*c};}
FN float square(float x){return x*x;}
constexpr float PI=3.14159265359f, RD=PI/180.f;
FN F read(const Image& im,int x,int y) {
    auto q=im.data+((long long)indexIn(y,im.h)*im.pitch+indexIn(x,im.w)*im.channels);
    if(im.channels==1)return {q[0],q[0],q[0],q[0]};
    return {q[0],q[1],q[2],im.channels==4?q[3]:1.f};
}
FN F aux(const Image& im,float u,float v) {
    float x=u*im.w-.5f,y=v*im.h-.5f;
    int i=(int)floorf(x),j=(int)floorf(y);
    return mix(mix(read(im,i,j),read(im,i+1,j),x-i),mix(read(im,i,j+1),read(im,i+1,j+1),x-i),y-j);
}
FN F& pixel(Texture t,int x,int y){return t.data[y*t.stride+x];}
FN F sample(Texture t,V pt) {
#ifdef __CUDACC__
    float4 f=tex2D<float4>(t.id,pt.x+.5f,pt.y+.5f);
    return {f.x,f.y,f.z,f.w};
#else
    int i=(int)floorf(pt.x),j=(int)floorf(pt.y);
    int l=indexIn(i,t.w),r=indexIn(i+1,t.w),b=indexIn(j,t.h),a=indexIn(j+1,t.h);
    return mix(mix(pixel(t,l,b),pixel(t,r,b),pt.x-i),mix(pixel(t,l,a),pixel(t,r,a),pt.x-i),pt.y-j);
#endif
}
FN float decode(float x,int mode) {
    switch(mode){
        case 1:return x<=.02740668f?x/10.44426855f:exp2f(x/.07329248f-7.f)-.0075f;
        case 2:return copysignf(powf(fabsf(x),2.4f),x);
        case 3:return x<=.04045f?x/12.92f:powf((x+.055f)/1.055f,2.4f);
        case 4:return copysignf(powf(fabsf(x),2.2f),x);
        case 5:return x>.149658f?(powf(10.f,(x-.385537f)/.24719f)-.052272f)/5.555556f:(x-.092809f)/5.367655f;
        case 6:return x*1023.f>=171.2103f?powf(10.f,(x*1023.f-420.f)/261.5f)*.19f-.01f:(x*1023.f-95.f)*.01125f/76.2103f;
        case 7:return x<.1338838f?(x-.09246575f)/8.28360593f:expf((x-.53001334f)/.08692876f)-.00549407f;
        case 8:return (powf(10.f,(1023.f*x-685.f)/300.f)-.01079775f)/.98920225f;
        default:return x;
    }
}
FN float encode(float x,int mode) {
    switch(mode){
        case 1:return x<=.00262409f?x*10.44426855f:(log2f(x+.0075f)+7.f)*.07329248f;
        case 2:return copysignf(powf(fabsf(x),1.f/2.4f),x);
        case 3:return x<=.0031308f?x*12.92f:1.055f*powf(x,1.f/2.4f)-.055f;
        case 4:return copysignf(powf(fabsf(x),1.f/2.2f),x);
        case 5:return x>.010591f?.24719f*log10f(5.555556f*x+.052272f)+.385537f:5.367655f*x+.092809f;
        case 6:return (x>=.01125f?420.f+261.5f*log10f((x+.01f)/.19f):x*76.2103f/.01125f+95.f)/1023.f;
        case 7:return x<.005f?8.28360593f*x+.09246575f:.08692876f*logf(x+.00549407f)+.53001334f;
        case 8:return (685.f+300.f*log10f(fmaxf(.98920225f*x+.01079775f,1.e-10f)))/1023.f;
        default:return x;
    }
}
FN F linear(F a,int m){return {decode(a.x,m),decode(a.y,m),decode(a.z,m),a.w};}
FN F encoded(F a,int m){return {encode(a.x,m),encode(a.y,m),encode(a.z,m),a.w};}
FN float plane(const Lens& l,float m){return l.f*l.f/fmaxf(1.f,m*1000.f-l.f);}
FN float defocus(const Render& r,float z) {
    const auto& p=r.p;
    float d=p.units?(plane(r.lens,p.distance)-(z<=0?plane(r.lens,p.distance):plane(r.lens,z))):p.focus-z;
    return clampf(d+p.film,-p.limit,p.limit);
}
