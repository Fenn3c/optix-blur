#include "renderer.h"
#include <ofxImageEffect.h>
#include <ofxGPURender.h>
#include <ofxMessage.h>
#include <ofxInteract.h>
#include <ofxDrawSuite.h>
#include <GL/gl.h>
#include <sstream>
#include <cstring>
// Minimal C interface for host-independent numerical regression tests.
extern "C" __declspec(dllexport) int OptixTest(float** input,float* output,int w,int h,const char* args,int mode,char* error){
    try{
        Render r{};std::stringstream opts(args);
        std::string name;float v;
        while(opts>>name>>v){
#define GROUP(...)
#define REAL(k,...) if(name==#k){r.p.k=v;continue;}
#define INT REAL
#define CHOICE REAL
#define BOOL REAL
#include "params.def"
#undef GROUP
#undef REAL
#undef INT
#undef CHOICE
#undef BOOL
            throw std::runtime_error("unknown option "+name);
        }
        for(int i=0;i<Slots;i++)if(input[i])r.in[i]={input[i],w,h,w*4,0,0,4};
        r.out={output,w,h,w*4,0,0,4};r.x1=w;r.y1=h;
        setup(r);
        if(mode==0)cpu(r);else gpu(r,mode==2,nullptr);
        return 0;
    }catch(const std::exception& e){snprintf(error,512,"%s",e.what());return 1;}
}
extern "C" __declspec(dllexport) void OptixRelease(){shutdownGPU();}

namespace ofx {
using Prop=OfxPropertySetHandle;
using Effect=OfxImageEffectHandle;
using Clip=OfxImageClipHandle;
static OfxHost* host;
static const OfxPropertySuiteV1* prop;
static const OfxImageEffectSuiteV1* fx;
static const OfxParameterSuiteV1* param;
static const OfxMessageSuiteV1* messages;
static const OfxInteractSuiteV1* interact;
static const OfxDrawSuiteV1* draw;
static OfxStatus overlay(const char*,const void*,Prop,Prop);
static const char* names[]={"Source","Depth","Aperture","FrontFilter","LayerA","LayerB","LayerC","DepthA","DepthB","DepthC","GlitterMatte","Output"};
static void setHost(OfxHost* h){host=h;}
static bool eq(const char* x,const char* y){return x&&y&&!std::strcmp(x,y);}
static int integer(Prop h,const char* key,int ix=0){int i=0;if(h)prop->propGetInt(h,key,ix,&i);return i;}
static char* string(Prop h,const char* key){char* v=nullptr;if(h)prop->propGetString(h,key,0,&v);return v;}
static void* pointer(Prop h,const char* key){void* v=nullptr;if(h)prop->propGetPointer(h,key,0,&v);return v;}
static double timeAt(Prop h){double v=0;prop->propGetDouble(h,kOfxPropTime,0,&v);return v;}
static void label(Prop h,const char* name){
    for(auto key:{kOfxPropLabel,kOfxPropShortLabel,kOfxPropLongLabel})prop->propSetString(h,key,0,name);
}
static OfxStatus describe(Effect h){
    Prop d=nullptr;fx->getPropertySet(h,&d);
    label(d,"Optix Blur Focus Lab");
    if(interact){
        prop->propSetPointer(d,kOfxImageEffectPluginPropOverlayInteractV1,0,(void*)overlay);
        if(draw)prop->propSetPointer(d,kOfxImageEffectPluginPropOverlayInteractV2,0,(void*)overlay);
    }
    prop->propSetString(d,kOfxImageEffectPluginPropGrouping,0,"Optix");
    prop->propSetString(d,kOfxImageEffectPropSupportedContexts,0,kOfxImageEffectContextGeneral);
    prop->propSetString(d,kOfxImageEffectPropSupportedPixelDepths,0,kOfxBitDepthFloat);
    prop->propSetString(d,kOfxImageEffectPluginRenderThreadSafety,0,kOfxImageEffectRenderInstanceSafe);
    prop->propSetInt(d,kOfxImageEffectPluginPropHostFrameThreading,0,0);
    prop->propSetInt(d,kOfxImageEffectPropSupportsTiles,0,0);
    prop->propSetInt(d,kOfxImageEffectPropSupportsMultiResolution,0,0);
    prop->propSetInt(d,kOfxImageEffectPropTemporalClipAccess,0,0);
    prop->propSetString(d,kOfxImageEffectPropCudaRenderSupported,0,"true");
    prop->propSetString(d,kOfxImageEffectPropCudaStreamSupported,0,"true");
    return kOfxStatOK;
}
static OfxStatus context(Effect h,Prop in){
    bool general=eq(string(in,kOfxImageEffectPropContext),kOfxImageEffectContextGeneral);
    for(int i=0;i<=Slots;i++){
        bool optional=i!=0&&i!=Slots;
        if(!general&&optional)continue;
        Prop clip=nullptr;
        if(fx->clipDefine(h,names[i],&clip))return kOfxStatFailed;
        prop->propSetString(clip,kOfxImageEffectPropSupportedComponents,0,kOfxImageComponentRGBA);
        prop->propSetInt(clip,kOfxImageClipPropOptional,0,optional);
        prop->propSetInt(clip,kOfxImageClipPropIsMask,0,0);
        prop->propSetInt(clip,kOfxImageEffectPropSupportsTiles,0,0);
        label(clip,names[i]);
    }
    OfxParamSetHandle ps=nullptr;fx->getParamSet(h,&ps);
    const char* parent=nullptr;
    auto add=[&](const char* type,const char* key,const char* title,const char* hint){
        Prop a=nullptr;
        if(param->paramDefine(ps,type,key,&a)||!a)throw std::runtime_error(std::string("Cannot define ")+key);
        label(a,title);
        if(hint)prop->propSetString(a,kOfxParamPropHint,0,hint);
        if(parent)prop->propSetString(a,kOfxParamPropParent,0,parent);
        if(eq(key,"look")||eq(key,"sizeTrim")||eq(key,"lightTrim")||eq(key,"picker")||eq(key,"focusPlane"))
            prop->propSetInt(a,kOfxParamPropAnimates,0,0);
        return a;
    };
#define GROUP(k,s,d) {parent=nullptr;auto a=add(kOfxParamTypeGroup,#k,s,nullptr);prop->propSetInt(a,kOfxParamPropGroupOpen,0,d);parent=#k;}
#define REAL(k,s,d,lo,hi,hint) {auto a=add(kOfxParamTypeDouble,#k,s,hint); \
    prop->propSetDouble(a,kOfxParamPropDefault,0,d);prop->propSetDouble(a,kOfxParamPropMin,0,lo); \
    prop->propSetDouble(a,kOfxParamPropMax,0,hi);prop->propSetDouble(a,kOfxParamPropDisplayMin,0,lo); \
    prop->propSetDouble(a,kOfxParamPropDisplayMax,0,hi);prop->propSetInt(a,kOfxParamPropDigits,0,3); \
    prop->propSetDouble(a,kOfxParamPropIncrement,0,.001);}
#define INT(k,s,d,lo,hi,hint) {auto a=add(kOfxParamTypeInteger,#k,s,hint); \
    prop->propSetInt(a,kOfxParamPropDefault,0,d);prop->propSetInt(a,kOfxParamPropMin,0,lo); \
    prop->propSetInt(a,kOfxParamPropMax,0,hi);prop->propSetInt(a,kOfxParamPropDisplayMin,0,lo); \
    prop->propSetInt(a,kOfxParamPropDisplayMax,0,hi);}
#define BOOL(k,s,d,hint) {auto a=add(kOfxParamTypeBoolean,#k,s,hint);prop->propSetInt(a,kOfxParamPropDefault,0,d);}
#define CHOICE(k,s,d,list,hint) {auto a=add(kOfxParamTypeChoice,#k,s,hint);std::stringstream items(list);std::string value;int i=0; \
    while(std::getline(items,value,'|')){prop->propSetString(a,kOfxParamPropChoiceOption,i++,value.c_str());} \
    prop->propSetInt(a,kOfxParamPropDefault,0,d);}
#include "params.def"
#undef GROUP
#undef REAL
#undef INT
#undef CHOICE
#undef BOOL
    parent="pickerGroup";
    add(kOfxParamTypePushButton,"holdFocus","Lock Focus",
        "Freeze the current sample into Focus or Focus Distance and switch to manual. Requires a valid depth sample.");
    parent="library";
    add(kOfxParamTypePushButton,"unpack","Copy Look to Controls",
        "Replace the manual optical controls with this look and return to Manual. Animated optical controls are protected.");
    return kOfxStatOK;
}
static Params values(Effect h,double t){
    OfxParamSetHandle ps=nullptr;fx->getParamSet(h,&ps);
    Params p;
    auto value=[&](const char* name,auto fallback){
        OfxParamHandle paramHandle=nullptr;
        auto v=fallback;
        if(!param->paramGetHandle(ps,name,&paramHandle,nullptr))param->paramGetValueAtTime(paramHandle,t,&v);
        return v;
    };
#define GROUP(...)
#define REAL(k,s,d,lo,hi,hint) p.k=clampf(float(value(#k,double(p.k))),lo,hi);
#define INT(k,s,d,lo,hi,hint) p.k=std::clamp(value(#k,p.k),lo,hi);
#define CHOICE(k,...) p.k=value(#k,p.k);
#define BOOL CHOICE
#include "params.def"
#undef GROUP
#undef REAL
#undef INT
#undef CHOICE
#undef BOOL
    return p;
}
#include "interact.h"
static OfxStatus unpack(Effect h,double t){
    Params p=values(h,t);
    if(!p.look)return kOfxStatOK;
    applyLook(p);
    OfxParamSetHandle ps=nullptr;fx->getParamSet(h,&ps);
    struct Change{OfxParamHandle handle;double value,old;bool integral;};
    std::vector<Change> changes;
    auto collect=[&](const char* name,double value,bool integral){
        OfxParamHandle ph=nullptr;
        if(param->paramGetHandle(ps,name,&ph,nullptr))throw std::runtime_error(name);
        unsigned int keys=0;
        if(param->paramGetNumKeys && param->paramGetNumKeys(ph,&keys)==kOfxStatOK && keys)
            throw std::runtime_error(std::string("Animated control: ")+name);
        double prev=0;int integerValue=0;
        auto rc=integral?param->paramGetValue(ph,&integerValue):param->paramGetValue(ph,&prev);
        if(rc)throw std::runtime_error(name);
        changes.push_back({ph,value,integral?double(integerValue):prev,integral});
    };
#define OPTICAL(k,n) collect(#k,p.k,n);
#include "look_keys.inc"
#undef OPTICAL
    collect("sizeTrim",1,false);collect("lightTrim",0,false);collect("look",0,true);
    auto set=[](Change& c,double value){return c.integral?param->paramSetValue(c.handle,int(value)):param->paramSetValue(c.handle,value);};
    bool editing=param->paramEditBegin&&param->paramEditEnd&&param->paramEditBegin(ps,"Copy Optix look")==kOfxStatOK;
    size_t i=0;
    for(;i<changes.size();i++)if(set(changes[i],changes[i].value))break;
    bool ok=i==changes.size();
    if(!ok)while(i){--i;set(changes[i],changes[i].old);}
    if(editing)param->paramEditEnd(ps);
    return ok?kOfxStatOK:kOfxStatFailed;
}
struct Frames{
    Prop img[Slots+1]{};
    ~Frames(){for(auto a:img)if(a)fx->clipReleaseImage(a);}
    bool get(Effect h,int index,double t,Image& image){
        Clip clip=nullptr;Prop cp=nullptr;
        if(fx->clipGetHandle(h,names[index],&clip,&cp)||!clip)return false;
        if(index>0&&index<Slots&&!integer(cp,kOfxImageClipPropConnected))return false;
        if(fx->clipGetImage(clip,t,nullptr,&img[index]))return false;
        auto a=img[index];
        if(!a||!eq(string(a,kOfxImageEffectPropPixelDepth),kOfxBitDepthFloat))return false;
        image.data=static_cast<float*>(pointer(a,kOfxImagePropData));
        const auto* comp=string(a,kOfxImageEffectPropComponents);
        image.channels=eq(comp,kOfxImageComponentRGBA)?4:eq(comp,kOfxImageComponentRGB)?3:eq(comp,kOfxImageComponentAlpha)?1:0;
        image.pitch=integer(a,kOfxImagePropRowBytes)/4;
        image.x=integer(a,kOfxImagePropBounds);image.y=integer(a,kOfxImagePropBounds,1);
        image.w=integer(a,kOfxImagePropBounds,2)-image.x;image.h=integer(a,kOfxImagePropBounds,3)-image.y;
        return image.data&&image.channels>0&&image.w>0&&image.h>0&&abs(image.pitch)>=image.w*image.channels;
    }
};
static OfxStatus render(Effect h,Prop in){
    Frames frame;Render r{};
    double t=timeAt(in);
    r.p=values(h,t);
    if(!frame.get(h,0,t,r.in[0])||!frame.get(h,Slots,t,r.out)||r.out.channels<3)return kOfxStatFailed;
    Prop props=nullptr;fx->getPropertySet(h,&props);
    if(eq(string(props,kOfxImageEffectPropContext),kOfxImageEffectContextGeneral)){
        for(int i=1;i<Slots;i++){
            if(i==Depth&&r.p.depth!=1)continue;
            if(!frame.get(h,i,t,r.in[i]))r.in[i]={};
        }
    }
    int w[4];if(prop->propGetIntN(in,kOfxImageEffectPropRenderWindow,4,w))return kOfxStatFailed;
    r.x0=std::max(w[0],r.out.x);r.x1=std::min(w[2],r.out.x+r.out.w);
    r.y0=std::max(w[1],r.out.y);r.y1=std::min(w[3],r.out.y+r.out.h);
    if(r.x0>=r.x1||r.y0>=r.y1)return kOfxStatOK;
    setup(r);
    bool device=integer(in,kOfxImageEffectPropCudaEnabled)!=0;
    CUstream stream=device?static_cast<CUstream>(pointer(in,kOfxImageEffectPropCudaStream)):nullptr;
    float value=noPick;
    try{gpu(r,device,stream,&value);}
    catch(const std::exception& e){
        if(device)throw;
        OutputDebugStringA(e.what());cpu(r,&value);
    }
    if(auto* state=sampleState(h))state->remember(t,r.p,value);
    return kOfxStatOK;
}
static OfxStatus entry(const char* act,const void* handle,Prop in,Prop out){
    Effect h=(Effect)handle;
    try{
        if(eq(act,kOfxActionLoad)){
            prop=(const OfxPropertySuiteV1*)host->fetchSuite(host->host,kOfxPropertySuite,1);
            fx=(const OfxImageEffectSuiteV1*)host->fetchSuite(host->host,kOfxImageEffectSuite,1);
            param=(const OfxParameterSuiteV1*)host->fetchSuite(host->host,kOfxParameterSuite,1);
            messages=(const OfxMessageSuiteV1*)host->fetchSuite(host->host,kOfxMessageSuite,1);
            interact=(const OfxInteractSuiteV1*)host->fetchSuite(host->host,kOfxInteractSuite,1);
            draw=(const OfxDrawSuiteV1*)host->fetchSuite(host->host,kOfxDrawSuite,1);
            return prop&&fx&&param?kOfxStatOK:kOfxStatErrMissingHostFeature;
        }
        if(eq(act,kOfxActionUnload)){shutdownGPU();return kOfxStatOK;}
        if(eq(act,kOfxActionDescribe))return describe(h);
        if(eq(act,kOfxImageEffectActionDescribeInContext))return context(h,in);
        if(eq(act,kOfxActionInstanceChanged)&&eq(string(in,kOfxPropChangeReason),kOfxChangeUserEdited)){
            if(eq(string(in,kOfxPropName),"unpack"))return unpack(h,timeAt(in));
            if(eq(string(in,kOfxPropName),"holdFocus"))return lockFocus(h,timeAt(in));
        }
        if(eq(act,kOfxActionCreateInstance)){
            Prop d=nullptr;fx->getPropertySet(h,&d);
            auto state=std::make_unique<FocusSamples>();
            if(!prop->propSetPointer(d,kOfxPropInstanceData,0,state.get()))state.release();
            return kOfxStatOK;
        }
        if(eq(act,kOfxActionDestroyInstance)){delete sampleState(h);return kOfxStatOK;}
        if(eq(act,kOfxImageEffectActionGetRegionOfDefinition)){
            Clip src=nullptr;OfxRectD box{};
            if(!fx->clipGetHandle(h,"Source",&src,nullptr)&&!fx->clipGetRegionOfDefinition(src,timeAt(in),&box)){
                double b[]={box.x1,box.y1,box.x2,box.y2};
                return prop->propSetDoubleN(out,kOfxImageEffectPropRegionOfDefinition,4,b);
            }
        }
        if(eq(act,kOfxImageEffectActionIsIdentity)){
            auto p=values(h,timeAt(in));
            if(p.mix==0&&!p.focusPlane){
                prop->propSetString(out,kOfxPropName,0,"Source");
                prop->propSetDouble(out,kOfxPropTime,0,timeAt(in));
                return kOfxStatOK;
            }
        }
        if(eq(act,kOfxImageEffectActionRender))return render(h,in);
    }catch(const std::exception& e){
        if(messages)messages->message(h,kOfxMessageError,"optix.render","Optix Blur - %s",e.what());
        return kOfxStatFailed;
    }catch(...){return kOfxStatFailed;}
    return kOfxStatReplyDefault;
}
static OfxPlugin plugin={kOfxImageEffectPluginApi,1,"org.optixblur.FocusLab",1,0,setHost,entry};
}
extern "C" __declspec(dllexport) int OfxGetNumberOfPlugins(){return 1;}
extern "C" __declspec(dllexport) OfxPlugin* OfxGetPlugin(int i){return i?nullptr:&ofx::plugin;}
