// All plate operations are performed in scene linear. Coordinates are pixel centers.
FN float sourceZ(const Render& r,F a,float u,float v) {
    auto& p=r.p;
    float z;
    if(p.depth==1){
        const auto& d=r.in[Depth];
        z=pick(d.w==r.w && d.h==r.h ? read(d,int(u*d.w),int(v*d.h)):aux(d,u,v),p.channel);
    }else z=pick(a,p.depth==2?3:p.depth-3);
    return z*p.gain+p.bias;
}
FN float depthValue(const Render& r,F a,float u,float v) {
    float z=sourceZ(r,a,u,v);
    return isfinite(z)?z:r.p.cut;
}
#include "picker.h"
FN void prepare(const Render& r,int x,int y) {
    const Params& p=r.p;
    F raw=read(r.in[Source],x,y);
    float u=(x+.5f)/r.w,v=(y+.5f)/r.h;
    if(r.depth.data){
        float z=depthValue(r,raw,u,v);
        pixel(r.depth,x,y)={defocus(r,z),z<p.cut?1.f:0.f,z,0};
    }
    F c=linear(raw,p.encoding);
    if(p.depth==2)c.w=1.f;
    float t=sat((peak(c)-p.threshold)/fmaxf(.05f,peak(c)));
    float gain=t;
    if(p.boost && p.isolate && t>0.f){
        float d=r.depth.data?pixel(r.depth,x,y).x:r.flat;
        float rad=fabsf(d)*r.pxmm*r.lens.aperture*p.iris/(r.lens.f*r.lens.A);
        float inBlur=sat((rad-.8f)/6.f);
        inBlur=inBlur*inBlur*(3.f-2.f*inBlur);
        int step=indexIn(int(r.w*.0025f),13)+1;
        float local=0.f;
        for(int v=-1;v<=1;v++)for(int u=-1;u<=1;u++)if(u||v)
            local+=fmaxf(0.f,peak(linear(read(r.in[Source],x+u*step,y+v*step),p.encoding)));
        float contrast=sat(1.f-local/(8.f*fmaxf(peak(c),.05f)));
        gain*=1.f+p.isolate*(inBlur*contrast*contrast-1.f);
    }
    float mult=1.f+(exp2f(p.boost)-1.f)*gain;
    mult*=p.view==4?t:p.view==5?1.f-t:1.f;
    pixel(r.full,x,y)={c.x*mult,c.y*mult,c.z*mult,c.w};
    for(int k=0;k<3;k++)if(r.layer[k].data){
        F l=aux(r.in[A+k],u,v);
        pixel(r.layer[k],x,y)=k==2&&p.distort?l:linear(l,p.encoding);
    }
}
// A photographed edge has a wider footprint than a binary depth matte.
// Keep mixed edge pixels out of the background estimate when the foreground
// is visibly defocused. The original sharp foreground coverage is untouched.
FN float edgeWeight(int i){
    float t=sat((8.f-fabsf(float(i)))*.25f);
    return t*t*(3.f-2.f*t);
}
FN float radiusFactor(const Render& r){
    return r.pxmm*r.lens.aperture*r.p.iris/(r.lens.f*r.lens.A);
}
FN void guardX(const Render& r,int x,int y){
    float m=0.f;
    float scale=radiusFactor(r);
    for(int i=-7;i<=7;i++){
        F d=pixel(r.depth,indexIn(x+i,r.w),y);
        float t=sat((fabsf(d.x)*scale-1.f)*.08f);
        m=fmaxf(m,d.y*edgeWeight(i)*t*t*(3.f-2.f*t));
    }
    pixel(r.front,x,y)={m,0,0,0};
}
FN void guardY(const Render& r,int x,int y){
    float m=0.f;
    for(int j=-7;j<=7;j++)
        m=fmaxf(m,pixel(r.front,x,indexIn(y+j,r.h)).x*edgeWeight(j));
    F& z=pixel(r.depth,x,y);
    z.w=(1.f-z.y)*(1.f-m);
}
// Two disjoint planes. The pyramid carries premultiplied distant RGBA,
// plus near and far defocus sums and their independent coverage weights.
// No colour or depth is selected from a discrete search direction.
FN V parentUV(int x,int y){return {x*.5f-.25f,y*.5f-.25f};}
FN void pull(const Render& r,int x,int y){
    F c{},z{};
    for(int j=-1;j<3;j++)for(int i=-1;i<3;i++){
        float w=(i==-1||i==2?1.f:3.f)*(j==-1||j==2?1.f:3.f)*(1.f/64.f);
        int u=indexIn(2*x+i,r.highZ.w),v=indexIn(2*y+j,r.highZ.h);
        F d=pixel(r.highZ,u,v),a=pixel(r.highColor,u,v);
        if(!r.down){
            float n=d.y,b=d.w;
            z=z+F{d.x*n,n,d.x*b,b}*w;
            c=c+a*(b*w);
        }else{
            z=z+d*w;
            c=c+a*w;
        }
    }
    pixel(r.lowColor,x,y)=c;
    pixel(r.lowZ,x,y)=z;
}
FN float ramp(float a,float b,float value){
    float t=sat((value-a)/(b-a));
    return t*t*(3.f-2.f*t);
}
// Evaluate a family of candidate straight continuations in the *known*
// plate at quarter resolution. A candidate must see both sides of the gap
// and have little variation along the line. Never repeat a single texel.
FN V bearing(int k){
    const V dirs[]={{1,0},{.99756f,-.06976f},{.99756f,.06976f},
        {0,1},{.06976f,.99756f},{-.06976f,.99756f},
        {.70711f,.70711f},{.70711f,-.70711f},{.92388f,.38268f},
        {.92388f,-.38268f},{.38268f,.92388f},{.38268f,-.92388f}};
    return dirs[k];
}
FN float energy3(F c){return c.x*c.x+c.y*c.y+c.z*c.z;}
FN F continuation(const Render& r,V pos,float& certainty){
    float sum=0.f;
    F blend{};
    Texture rgb=r.backMip[0],z=r.maskMip[0];
    float range=fminf(r.p.fill*.25f,22.f);
    for(int k=0;k<12;k++){
        V dir=bearing(k);
        float norm=0.f,side=0.f,sq=0.f;
        F average{};
        for(int i=1;i<=9;i++){
            float distance=i*(1.15f+.125f*i);
            float gain=ramp(0.f,range,range-distance*.85f);
            for(int j=-1;j<=1;j+=2){
                V q=pos+dir*(j*distance);
                if(q.x<0||q.y<0||q.x>rgb.w-1||q.y>rgb.h-1)continue;
                float coverage=sample(z,q).w;
                float weight=gain*coverage;
                F a=sample(rgb,q)*(1.f/fmaxf(coverage,1.e-6f));
                norm+=weight;
                side+=j*weight;
                average=average+a*weight;
                sq+=energy3(a)*weight;
            }
        }
        float inv=1.f/fmaxf(norm,1.e-5f);
        average=average*inv;
        float variance=fmaxf(0.f,sq*inv-energy3(average));
        float match=1.f/(1.f+variance/(.0009f+.024f*energy3(average)));
        float weight=match*match*ramp(.25f,3.8f,norm-fabsf(side));
        sum+=weight;
        blend=blend+average*weight;
    }
    certainty=sum/(sum+.26f);
    return blend*(1.f/fmaxf(1.e-7f,sum));
}
// Estimate the partial occlusion footprint from the unfilled foreground
// at multiple scales. The depth cut itself must never switch texture detail.
FN void guide(const Render& r,int x,int y){
    float support=0.f;
    F broad{};
    float scale=radiusFactor(r);
    V p={4.f*x+2.f,4.f*y+2.f};
    float field=square((2.f*p.x-r.w)/r.w)+square((2.f*p.y-r.h)/r.w);
    float maxLod=clampf(log2f(r.p.fill)-2.f,0.f,r.octaves-1.f);
    float pitch=clampf(log2f(fmaxf(scale*.405f,1.f)),0.f,maxLod);
    for(int i=0;i<r.octaves;i++){
        float width=float(4<<i);
        F z=sample(r.maskMip[i],p/width-V{.5f,.5f});
        float radius=fabsf(z.x/fmaxf(1.e-6f,z.y)+field*r.p.curve)*scale;
        // Preserve the slope of a tilted surface while limiting abrupt
        // changes of CoC inside one slice (e.g. between spokes and floor).
        broad=broad+z*sat(1.f-fabsf(float(i)-pitch));
        float reach=ramp(.36f,1.04f,radius/width)*ramp(.5f,1.f,r.p.fill/width);
        float edge=ramp(.002f,.65f,z.y);
        support=fmaxf(support,fminf(92.f,radius)*reach*edge);
    }
    float certainty=0.f;
    F patch{};
    if(support>.01f && r.octaves>0 && r.p.fill>6.f && broad.w>.00001f)
        patch=continuation(r,V{float(x),float(y)},certainty);
    certainty*=.72f*ramp(.00001f,.025f,broad.w)*ramp(.01f,.5f,support);
    pixel(r.guide,x,y)={support*r.p.transition*.72f,certainty,broad.x,broad.y};
    pixel(r.repair,x,y)=patch*certainty;
}
FN void push(const Render& r,int x,int y){
    V uv=parentUV(x,y);
    F& c=pixel(r.lowColor,x,y);
    F& d=pixel(r.lowZ,x,y);
    F h=sample(r.highZ,uv);
    float n=(1.f-d.y)*r.reach,b=(1.f-d.w)*r.reach;
    d=d+h*F{n,n,b,b};
    c=c+sample(r.highColor,uv)*b;
}
FN float confidence(float w){
    float k=sat(w*16.f);
    return k*k*(3.f-2.f*k);
}
FN void separate(const Render& r,int x,int y){
    V uv=parentUV(x,y);
    F d=sample(r.lowZ,uv);
    F& z=pixel(r.depth,x,y);
    F orig=pixel(r.full,x,y);
    float n=1.f/fmaxf(1.e-10f,d.y),b=1.f/fmaxf(1.e-10f,d.w);
    bool nearPoint=z.y>.5f;
    float extend=(1.f-z.w)*confidence(d.w);
    z.z=nearPoint?z.x:z.x+(d.x*n-z.x)*confidence(d.y);
    z.w=z.x+(d.z*b-z.x)*extend;

    F bg=mix(orig,sample(r.lowColor,uv)*b,extend);
    if(r.p.transition>0.f && r.octaves>0){
        V p={x+.5f,y+.5f};
        V uv4=p*.25f-V{.5f,.5f};
        F detail=sample(r.guide,uv4);
        float plane=detail.z/fmaxf(1.e-6f,detail.w);
        float influence=ramp(2.f,4.f,r.p.fill)*ramp(.02f,.35f,detail.w)*ramp(5.f,27.f,fabsf(plane)*radiusFactor(r));
        z.z+=(plane-z.z)*(influence*sat(r.p.transition)*.96f);
        float band=detail.x;
        if(band>.05f){
            float lev=clampf(log2f(fmaxf(2.f,fminf(band,r.p.fill)))-2.f,0.f,r.octaves-1.f);
            int i=int(lev),j=i+1<r.octaves?i+1:i;
            V a=p/float(4<<i)-V{.5f,.5f};
            V v=p/float(4<<j)-V{.5f,.5f};
            float wa=sample(r.maskMip[i],a).w,wb=sample(r.maskMip[j],v).w;
            F ca=sample(r.backMip[i],a),cb=sample(r.backMip[j],v);
            float w=wa+(wb-wa)*(lev-i);
            F soft=mix(ca,cb,lev-i)*(1.f/fmaxf(w,1.e-9f));
            float valid=confidence(w);
            F patch=sample(r.repair,uv4);
            soft=soft*(1.f-detail.y)+patch;
            bg=mix(bg,soft,ramp(.05f,16.f,band)*valid);
        }
    }
    pixel(r.filled,x,y)=bg;
}
// There can be several physical objects on the same side of Depth Cut.
// Regularize the ray origin within each plane. A smooth, depth-biased
// kernel lets nearer geometry govern occlusion at internal silhouettes.
FN float depthRadius(const Render& r){
    return clampf(radiusFactor(r)*.95f,1.f,24.f);
}
FN float planeWeight(float t){
    float u=sat(1.f-t*t);
    return u*u*u;
}
FN void depthX(const Render& r,int x,int y){
    float radius=depthRadius(r);
    int end=(int)radius;
    float k=(r.p.units?-1.f:1.f)*fminf(6.f,.25f*radiusFactor(r));
    F total{};
    for(int i=-end;i<=end;i++){
        F d=pixel(r.depth,indexIn(x+i,r.w),y);
        float w=planeWeight(i/radius);
        float a=w*exp2f(clampf(k*d.z,-14.f,14.f));
        float b=w*exp2f(clampf(k*d.w,-14.f,14.f));
        total=total+F{a*d.z,a,b*d.w,b};
    }
    pixel(r.front,x,y)=total;
}
FN void depthY(const Render& r,int x,int y){
    float radius=depthRadius(r);
    int end=(int)radius;
    F total{};
    for(int i=-end;i<=end;i++)
        total=total+pixel(r.front,x,indexIn(y+i,r.h))*planeWeight(i/radius);
    F& z=pixel(r.depth,x,y);
    z.z=total.x/total.y;
    z.w=total.z/total.w;
}
FN void matte(const Render& r,int x,int y){
    pixel(r.front,x,y)=pixel(r.full,x,y)*pixel(r.depth,x,y).y;
}
FN void shrink(const Render& r,int x,int y){
    F c{},bg{},mask{};
    Texture input=r.down==1?(r.filled.data?r.front:r.full):r.mip[r.down-2];
    Texture back=r.down==1?r.filled:r.backMip[r.down-2];
    Texture matte=r.down==1?r.depth:r.maskMip[r.down-2];
    for(int j=-1;j<3;j++)for(int i=-1;i<3;i++){
        float w=(i==-1||i==2?1.f:3.f)*(j==-1||j==2?1.f:3.f)*(1.f/64.f);
        int u=indexIn(x*2+i,input.w),v=indexIn(y*2+j,input.h);
        c=c+pixel(input,u,v)*w;
        if(r.filled.data){
            bg=bg+pixel(back,u,v)*w;
            mask=mask+pixel(matte,u,v)*w;
        }
    }
    pixel(r.small,x,y)=c;
    if(r.filled.data){
        pixel(r.backMip[r.down-1],x,y)=bg;
        pixel(r.maskMip[r.down-1],x,y)=mask;
    }
}
FN V offset(F line,float d) {
    // Smooth suppression of native intercept residual at the selected focal plane.
    float s=sat(fabsf(d)*3.f);
    return {line.x*d+line.z*s,line.y*d+line.w*s};
}
FN F colorSample(Texture tex,V pt,V shift,const Params& p){
    F c=sample(tex,pt);
    if(p.ca){
        c.x=sample(tex,pt-shift*p.ca).x;
        c.z=sample(tex,pt+shift*p.ca).z;
    }
    if(p.gm)c.y=sample(tex,pt-shift*p.gm).y;
    return c;
}
FN F mipRead(const Render& r,Texture src,V pt,V shift,int n){
    if(n<=0)return colorSample(src,pt,shift,r.p);
    float v=1.f/(1<<n);
    return colorSample(r.mip[n-1],(pt+V{.5f,.5f})*v-V{.5f,.5f},shift*v,r.p);
}
FN F plate(const Render& r,V pt,F line,float d){
    Texture tex=r.full;
    V shift=V{line.x,line.y}*sat(fabsf(d)*3.f);
    if(!r.level)return colorSample(tex,pt,shift,r.p);
    float level=clampf(log2f(fmaxf(1.f,fabsf(d)*r.stepBlur)),0.f,float(r.level));
    int n=(int)ceilf(level);
    F a=mipRead(r,tex,pt,shift,n);
    if(!n || level==float(n))return a;
    return mix(a,mipRead(r,tex,pt,shift,n-1),n-level);
}
FN F simpleSample(const Render& r,V pt){
    if(!r.level)return sample(r.full,pt);
    float v=1.f/(1<<r.level);
    V a=(pt+V{.5f,.5f})*v;
    F hi=sample(r.small,a-V{.5f,.5f});
    if(r.blend>=.9999f)return hi;
    F lo=sample(r.level==1?r.full:r.mip[r.level-2],a*2.f-V{.5f,.5f});
    return mix(lo,hi,r.blend);
}
FN F over(F a,F b){return a+b*(1.f-sat(a.w));}
FN F layerSample(const Render& r,V pt,F line,int k,float curve) {
    float z=k==0?r.p.zA:k==1?r.p.zB:r.p.zC;
    const auto& map=r.in[DepthA+k];
    if(map.data)z=pick(aux(map,(pt.x+.5f)/r.w,(pt.y+.5f)/r.h),r.p.channel)*r.p.gain+r.p.bias;
    return sample(r.layer[k],pt-offset(line,defocus(r,z)+curve));
}
// Composite per aperture position. Colour and coverage use identical
// subpixel locations and filter footprints, including on the two mip levels.
FN F filtered(Texture base,const Texture* levels,V pt,float lod){
    if(lod<=0.f)return sample(base,pt);
    int i=(int)ceilf(lod);
    V uv=(pt+V{.5f,.5f})*(1.f/(1<<i));
    return mix(sample(levels[i-1],uv-V{.5f,.5f}),
               sample(i>1?levels[i-2]:base,uv*2.f-V{.5f,.5f}),i-lod);
}
FN float footprint(const Render& r,float d){
    return clampf(log2f(fmaxf(1.f,fabsf(d)*r.stepBlur)),0.f,float(r.level));
}
FN float refine(float delta){
    // Gently follow sloping surfaces without jumping onto another object.
    return delta/(1.f+square(delta*2.5f));
}
FN F sliceRay(const Render& r,V pt,F line,F z,float curve,float nearLod,float farLod,float ca){
    float df=z.z+curve,db=z.w+curve;
    V a=pt-offset(line,df);
    df+=refine(sample(r.depth,a).z-z.z);
    a=pt-offset(line,df)-V{line.x,line.y}*(ca*sat(fabsf(df)*3.f));
    float mask=sat(filtered(r.depth,r.maskMip,a,nearLod).y);
    F c{};
    if(mask>0.f)c=filtered(r.front,r.mip,a,nearLod);
    if(mask<1.f){
        V b=pt-offset(line,db);
        db+=refine(sample(r.depth,b).w-z.w);
        b=pt-offset(line,db)-V{line.x,line.y}*(ca*sat(fabsf(db)*3.f));
        c=c+filtered(r.filled,r.backMip,b,farLod)*(1.f-mask);
    }
    return c;
}
SHORT_FN F composite(const Render& r,V pt,F line,F z,float curve) {
    const auto& p=r.p;
    F l[3]={};
    for(int k=2;k>=0;k--)if(r.layer[k].data){
        l[k]=layerSample(r,pt,line,k,curve);
        if(k==2 && p.distort)
            pt=pt+V{l[k].x-.5f,l[k].y-.5f}*(2.f*p.warp*sat(l[k].w));
    }
    F c;
    if(r.filled.data){
        float fn=footprint(r,z.z+curve),fb=footprint(r,z.w+curve);
        c=sliceRay(r,pt,line,z,curve,fn,fb,p.gm);
        if(p.ca||p.gm){
            c.x=sliceRay(r,pt,line,z,curve,fn,fb,p.ca).x;
            c.z=sliceRay(r,pt,line,z,curve,fn,fb,-p.ca).z;
        }
    }else{
        float d=z.x+curve;
        V q=pt-offset(line,d);
        if(r.depth.data){
            float next=sample(r.depth,q).x+curve;
            if(fabsf(next-d)<.8f){d=next;q=pt-offset(line,d);}
        }
        c=plate(r,q,line,d);
    }
    if(r.layer[0].data){
        if(p.glitter){
            float mask=r.in[Matte].data?sat(mono(aux(r.in[Matte],(pt.x+.5f)/r.w,(pt.y+.5f)/r.h))):1.f;
            c=c*F{1.f+p.glitterAmount*l[0].x*mask,1.f+p.glitterAmount*l[0].y*mask,1.f+p.glitterAmount*l[0].z*mask,1.f};
        }else c=over(l[0],c);
    }
    if(r.layer[1].data)c=over(l[1],c);
    if(r.layer[2].data&&!p.distort)c=over(l[2],c);
    return c;
}
FN void put(const Render& r,int x,int y,F c){
    auto& o=r.out;
    float* a=o.data+(long long)(y-o.y)*o.pitch+(x-o.x)*o.channels;
    a[0]=c.x;a[1]=c.y;a[2]=c.z;
    if(o.channels==4)a[3]=c.w;
}
// A single pass, independent of atlas resolution, bokeh samples and flares.
FN void previewPlane(const Render& r,int x,int y){
    const Params& p=r.p;
    int i=x-r.in[0].x,j=y-r.in[0].y;
    V field={(2.f*i+1-r.w)/r.w,(2.f*j+1-r.h)/r.w};
    V uv=sourceUV(r,field,r.zoom,r.axisZoom);
    int sx=indexIn(int(uv.x*r.w),r.w),sy=indexIn(int(uv.y*r.h),r.h);
    F c=read(r.in[Source],sx,sy);
    float z=p.depth?sourceZ(r,c,(sx+.5f)/r.w,(sy+.5f)/r.h):0.f;
    bool valid=p.depth&&usableZ(z,p.units);
    float d=valid?defocus(r,z)+dot(field,field)*p.curve:0.f;
    float rad=fabsf(d)*radiusFactor(r)*1920.f/r.w;
    float band=valid?sat((1.2f-rad/p.tolerance)*2.5f):0.f;
    band=band*band*(3.f-2.f*band);
    float y0=mono(c);
    F dim=mix(c,F{y0,y0,y0,c.w},.65f)*.60f;
    F result=mix(dim,F{.05f+.18f*y0,.74f+.22f*y0,.30f+.14f*y0,1.f},.8f*band);
    result.w=p.depth==2?1.f:c.w;
    if(p.picker){
        float s=fmaxf(.6f,r.w/1920.f);
        float dx=fabsf(i+.5f-p.pickX*r.w)/s,dy=fabsf(j+.5f-p.pickY*r.h)/s;
        float ring=fabsf(sqrtf(dx*dx+dy*dy)-12.f);
        float line=fminf(dx,dy),reach=fmaxf(dx,dy);
        float dist=fminf(ring,(reach>6.f&&reach<21.f)?line:30.f);
        if(dist<2.8f)result=mix(result,F{.015f,.015f,.015f,result.w},sat(2.8f-dist));
        if(dist<1.6f)result=mix(result,r.validPick?F{1,1,1,result.w}:F{1,.39f,.04f,result.w},sat(1.6f-dist));
    }
    put(r,x,y,result);
}
template<bool simple,bool direct>
FN void renderPixel(const Render& r,int x,int y){
    const auto& p=r.p;
    int i=x-r.in[0].x,j=y-r.in[0].y;
    if(p.view==6){put(r,x,y,diagram(r,i,j));return;}
    F orig=read(r.in[0],i,j);
    V mid={(r.w-1)*.5f,(r.h-1)*.5f};
    V field=(V{float(i),float(j)}-mid)*(2.f/r.w);
    V pt=mid+field*(.5f*r.w/r.zoom);
    if(p.scopeBreath)pt=pt+r.axis*(dot(pt-mid,r.axis)*(1.f/r.axisZoom-1.f));
    float f2=dot(field,field);
    float curve=f2*p.curve;
    F z=r.depth.data?sample(r.depth,pt):F{r.flat,0,0,0};
    if(p.view==1){
        float d=(z.x+curve)*.5f;
        put(r,x,y,{sat(d),sat(1.f-fabsf(d)),sat(-d),1});return;
    }
    F sum{},w{};
    // A region on one side of the cut only needs one depth estimate per ray.
    bool single=r.depth.data && !r.p.ca && !r.p.gm
                && !r.layer[0].data && !r.layer[1].data && !r.layer[2].data;
    float localLod=clampf(log2f(fmaxf(1.f,fabsf(z.x+curve)*r.stepBlur)),0.f,float(r.level));
    float nearLod=footprint(r,z.z+curve),farLod=footprint(r,z.w+curve);
    int localLevel=(int)ceilf(localLod);
    Texture coarser=localLevel>0?r.mip[localLevel-1]:r.full;
    Texture finer=localLevel>1?r.mip[localLevel-2]:r.full;
    float localScale=1.f/(1<<localLevel);
    if(p.view!=3){
        for(int k=0;k<r.samples;k++){
            Ray ray=direct?trace(r,field,k):lookup(r,k,float(i),float(j));
            F line=ray.line*r.pxmm;
            F c;
            if(simple){
                V q=pt-offset(line,r.flat+curve);
                c=simpleSample(r,q);
            }else if(single && r.filled.data){
                c=sliceRay(r,pt,line,z,curve,nearLod,farLod,0.f);
            }else if(single){
                float d=z.x+curve;
                V q=pt-offset(line,d);
                float next=sample(r.depth,q).x+curve;
                if(fabsf(next-d)<.8f)q=pt-offset(line,next);
                if(localLevel==0)c=sample(r.full,q);
                else {
                    V uv=(q+V{.5f,.5f})*localScale;
                    c=mix(sample(coarser,uv-V{.5f,.5f}),sample(finer,uv*2.f-V{.5f,.5f}),localLevel-localLod);
                }
            }else c=composite(r,pt,line,z,curve);
            sum=sum+ray.light*c;
            w=w+ray.light;
        }
    }
    F base=sample(r.full,pt),result{};
    float cos4=1.f/square(1.f+dot(fieldSlope(r,field),fieldSlope(r,field)));
    float trans=sat(w.w/r.samples*cos4/r.chief);
    if(p.view==2){put(r,x,y,{trans,trans,trans,1});return;}
    if(p.view!=3){
        float v=1.f-p.vig*(1.f-trans);
        result={v*(w.x>1.e-6f?sum.x/w.x:w.w>1.e-6f?0.f:base.x),
                v*(w.y>1.e-6f?sum.y/w.y:w.w>1.e-6f?0.f:base.y),
                v*(w.z>1.e-6f?sum.z/w.z:w.w>1.e-6f?0.f:base.z),
                w.w>1.e-6f?sum.w/w.w:base.w};
    }else result.w=1;
    if(r.ghost.data && (p.view==0||p.view==3)){
        V q={(i+.5f)*r.ghost.w/r.w-.5f,(j+.5f)*r.ghost.h/r.h-.5f};
        F g=sample(r.ghost,q)*.4f;
        for(int n=0;n<6;n++)g=g+sample(r.ghost,q+rotate({1.15f,0},n*PI/3.f))*.1f;
        result=result+g*p.flare;
    }
    if(r.streakSum.data && (p.view==0||p.view==3)){
        F s=sample(r.streakSum,(pt+V{.5f,.5f})*.5f-V{.5f,.5f});
        result=result+s*p.streak;
    }
    F out=encoded(result,p.encoding);
    put(r,x,y,p.mix==1.f?out:mix(orig,out,p.mix));
}
