struct Path { V xy; float z; V d; float dz; float energy; };
FN Path incident(V start,V slope){
    float z=1.f/sqrtf(1.f+dot(slope,slope));
    return {start,0.f,slope*z,z,1.f};
}
// Intersect the physical cap, including surfaces with negative curvature.
// Direction is normalized. Choose the root by the vertex side and travel direction.
FN bool through(Path& ray,const Surface& s,bool mirror,bool clip,float coat=0.f){
    if(fabsf(ray.dz)<.00001f)return false;
    if(s.radius==0.f){
        ray.xy=ray.xy+ray.d*((s.z-ray.z)/ray.dz);
        ray.z=s.z;
        if(clip && dot(ray.xy,ray.xy)>square(s.clear))ray.energy=0;
        if(s.before!=s.after){
            float eta=ray.dz>0?s.before/s.after:s.after/s.before;
            float refl=square((s.after-s.before)/(s.after+s.before))*(1.f-coat);
            if(mirror){ray.dz=-ray.dz;ray.energy*=refl;}
            else {
                ray.d=ray.d*eta;
                if(dot(ray.d,ray.d)>=1.f)return false;
                ray.dz=copysignf(sqrtf(1.f-dot(ray.d,ray.d)),ray.dz);
                ray.energy*=1.f-refl;
            }
        }
        return true;
    }
    float z=ray.z-s.z;
    float b=dot(ray.xy,ray.d)+(z-s.radius)*ray.dz;
    float c=dot(ray.xy,ray.xy)+z*(z-2.f*s.radius);
    float disc=b*b-c;
    if(disc<=0.f)return false;
    float t=c/(-b+copysignf(sqrtf(disc),s.radius*ray.dz));
    if(!isfinite(t))return false;
    ray.xy=ray.xy+ray.d*t;
    ray.z+=t*ray.dz;
    if(clip && dot(ray.xy,ray.xy)>square(s.clear))ray.energy=0;
    float sign=ray.dz>0?1.f:-1.f;
    V n=ray.xy*(sign/s.radius);
    float nz=sign*((ray.z-s.z)/s.radius-1.f);
    float ci=-(dot(n,ray.d)+nz*ray.dz);
    if(ci<=0.f)return false;
    float eta=sign>0?s.before/s.after:s.after/s.before;
    float k=1.f-eta*eta*(1.f-ci*ci);
    if(k<=0.f && !mirror)return false;
    float ct=sqrtf(fmaxf(k,0.f));
    float refl=.5f*(square((eta*ci-ct)/(eta*ci+ct))+square((ci-eta*ct)/(ci+eta*ct)));
    refl*=1.f-coat;
    ray.energy*=mirror?refl:1.f-refl;
    float m=mirror?2.f*ci:eta*ci-ct;
    float e=mirror?1.f:eta;
    ray.d=ray.d*e+n*m;
    ray.dz=ray.dz*e+nz*m;
    return mirror?ray.dz*sign<0:ray.dz*sign>0;
}
FN V sunflower(int i,int n) {
    float a=2.39996323f*i+.31f;
    float s=sqrtf((i+.5f)/n);
    return {cosf(a)*s,sinf(a)*s};
}
FN float irisWeight(const Params& p,V u) {
    float limit=1.f;
    if(p.blades>=3){
        float halfA=PI/p.blades;
        float a=atan2f(u.y,u.x)-p.angle*RD;
        a-=floorf(a/(2.f*halfA)+.5f)*2.f*halfA;
        limit=p.roundness+(1.f-p.roundness)*cosf(halfA)/cosf(a);
    }
    float radius=len(u);
    float t=sat((limit-radius)/fmaxf(p.soft,.00001f));
    if(p.cutout){
        // The image of the far pupil is inverted behind the focal plane.
        V a=rotate(u*(-1.f),-p.angle*RD);
        float edge=1.f;
        if(p.cutout==1)edge=radius-p.obstruction;
        if(p.cutout==2){
            float phi=atan2f(a.x,a.y);
            float theta=fabsf(phi-2.f*PI/5.f*floorf(phi*5.f/(2.f*PI)+.5f));
            edge=.96f-radius*(cosf(theta)+1.93f*sinf(theta));
        }
        if(p.cutout==3){
            float x=a.x*1.27f,y=a.y*1.35f+.16f;
            float b=x*x+y*y-.76f;
            edge=-(b*b*b-x*x*y*y*y)*5.f;
        }
        if(p.cutout==4)edge=.285f-fabsf(a.x);
        if(p.cutout==5)edge=.97f-fabsf(a.x)-fabsf(a.y);
        t=fminf(t,sat(edge/fmaxf(p.soft,.00001f)));
    }
    return t*t*(3.f-2.f*t);
}
// Aim at a physical iris point using the paraxial ABCD solution, then correct
// the miss of the non-paraxial front group by fixed-Jacobian iterations.
FN bool aim(const Lens& l,V slope,V target,Path& ray,V& front) {
    V a=(target-slope*l.B)/l.A;
    for(int k=0;k<4;k++){
        ray=incident(a,slope);
        for(int j=0;j<=l.stop;j++){
            if(!through(ray,l.s[j],false,true))return false;
            if(!j)front=ray.xy;
        }
        V err=target-ray.xy;
        if(dot(err,err)<.000002f)break;
        a=a+err*(.9f/l.A);
    }
    for(int j=l.stop+1;j<l.n;j++)if(!through(ray,l.s[j],false,true))return false;
    return ray.dz>.01f;
}
FN F maskAt(const Image& im,V v){
    if(fabsf(v.x)>1.f||fabsf(v.y)>1.f)return {};
    F a=aux(im,.5f+.5f*v.x,.5f+.5f*v.y);
    return {fmaxf(0.f,a.x),fmaxf(0.f,a.y),fmaxf(0.f,a.z),sat(mono(a))};
}
FN V fieldSlope(const Render& r,V field) {
    V h=field*(r.p.coverage*r.sensor*.5f);
    // Keep chief rays within the usable image circle of the lens.
    float limit=r.lens.circle;
    return h*(fminf(1.f,limit/fmaxf(.001f,len(h)))/r.lens.f);
}
SHORT_FN Ray trace(const Render& r,V field,int i) {
    const Lens& l=r.lens;
    const Params& p=r.p;
    V u=sunflower(i,r.samples);
    V slope=fieldSlope(r,field);
    V front{},unused{};
    Path main{},ray{};
    V pupil=u*(l.aperture*p.iris);
    float weight=irisWeight(p,u);
    V base=u*(-l.aperture*p.iris/(l.f*l.A));
    V dir=base, error{};
    if(aim(l,slope,{},main,unused)&&aim(l,slope,pupil,ray,front)){
        V chief=main.d/main.dz, exit=ray.d/ray.dz;
        dir=exit-chief;
        V e=(ray.xy+exit*(l.filmZ-ray.z))-(main.xy+chief*(l.filmZ-main.z));
        if(len(e)<3.f && len(dir)<1.5f)error=e;
        else {dir=base;weight=0.f;}
        weight*=ray.energy;
    }else weight=0.f;
    float radius=len(u);
    float shape=1.f+p.impression*(1.f-powf(radius,p.power));
    if(p.ripple)shape+=p.ripple*sinf(2.f*PI*p.rings*radius);
    if(p.lobes)shape+=p.lobes*cosf(p.lobeCount*(atan2f(u.y,u.x)-p.lobeAngle*RD))*radius;
    float f2=dot(field,field);
    dir=dir*(shape-p.astig*f2)+field*((2.f*p.astig-p.swirl)*dot(field,dir));
    dir=dir+field*(p.coma*(radius*radius-.5f)*l.aperture*p.iris/(l.A*l.f));
    if(!p.axis&&!p.edgeSqueeze){
        dir.x/=p.squeeze;
        error.x/=p.squeeze;
    }else{
        float stretch=p.squeeze*(1.f+p.edgeSqueeze*square(dot(field,r.axis)));
        float delta=1.f/fmaxf(.15f,stretch)-1.f;
        dir=dir+r.axis*(dot(dir,r.axis)*delta);
        error=error+r.axis*(dot(error,r.axis)*delta);
    }
    V f=(front/l.s[0].clear+field*p.hoodShift)/p.hoodSize;
    if(p.hood){
        float d=p.hood==1?len(f):fmaxf(fabsf(f.x),fabsf(f.y)*(p.hood==3?1.8f:1.f));
        weight*=sat((1.f-d)*50.f);
    }
    F light={weight,weight,weight,weight};
    if(r.in[Aperture].data)light=light*maskAt(r.in[Aperture],rotate(u,-p.mapAngle*RD)/p.opening);
    if(r.in[Front].data)light=light*maskAt(r.in[Front],f);
    return {{dir.x,dir.y,error.x*p.glass,error.y*p.glass},light};
}
FN Ray blendRay(Ray a,Ray b,float t){return {mix(a.line,b.line,t),mix(a.light,b.light,t)};}
FN void bake(const Render& r,int s,int k) {
    int w=r.p.engine?r.nx:(r.nx-1)/r.steps+1;
    int h=r.p.engine?r.ny:(r.ny-1)/r.steps+1;
    V f={2.f*(k%w)/(w-1)-1.f,(2.f*(k/w)/(h-1)-1.f)*r.h/r.w};
    (r.p.engine?r.atlas:r.knots)[k*r.samples+s]=trace(r,f,s);
}
// Local tensor polynomial in field x,y, with linear propagation in sensor z.
// Use bilinear weights for discontinuous visibility to prevent negative light.
FN F quad(F a,F b,F c,float t){return b+(c-a)*(.5f*t)+(c+a-b*2.f)*(.5f*t*t);}
FN void polynomial(const Render& r,int s,int k) {
    int w=(r.nx-1)/r.steps+1,h=(r.ny-1)/r.steps+1;
    float x=(k%r.nx)/(float)r.steps,y=(k/r.nx)/(float)r.steps;
    int i=indexIn((int)(x+.5f)-1,w-2)+1,j=indexIn((int)(y+.5f)-1,h-2)+1;
    x-=i;y-=j;
    const Ray* a=r.knots+((j-1)*w+i-1)*r.samples+s;
    F row[3],wt[3];
    for(int n=0;n<3;n++,a+=w*r.samples) {
        row[n]=quad(a[0].line,a[r.samples].line,a[2*r.samples].line,x);
        wt[n]=mix(a[r.samples].light,a[x<0?0:2*r.samples].light,fabsf(x));
    }
    r.atlas[k*r.samples+s]={quad(row[0],row[1],row[2],y),mix(wt[1],wt[y<0?0:2],fabsf(y))};
}
FN Ray lookup(const Render& r,int i,float x,float y) {
    x=(x+.5f)*(r.nx-1)/r.w;y=(y+.5f)*(r.ny-1)/r.h;
    int ix=(int)x,iy=(int)y;
    const Ray* a=r.atlas+(iy*r.nx+ix)*r.samples+i;
    auto b=a+r.nx*r.samples;
    return blendRay(blendRay(a[0],a[r.samples],x-ix),blendRay(b[0],b[r.samples],x-ix),y-iy);
}


#ifndef __CUDACC__
static void diagramPaths(Render& r){
    const auto& l=r.lens;
    V slope=fieldSlope(r,{r.p.field,0});
    for(int k=0;k<9;k++){
        Path q{};
        V v{};
        aim(l,slope,{(k-4)*.247f*l.aperture*r.p.iris,0},q,v);
        V start=v-slope*(l.s[0].radius-sqrtf(square(l.s[0].radius)-dot(v,v)));
        q=incident(start,slope);
        r.path[k][0]={-l.filmZ*.12f,start.x-slope.x*l.filmZ*.12f};
        r.halt[k]=l.n+1;
        for(int j=0;j<l.n;j++){
            if(!through(q,l.s[j],false,true)||q.energy<.00001f){
                r.halt[k]=j;
                r.path[k][j+1]={l.s[j].z,q.xy.x};
                break;
            }
            r.path[k][j+1]={q.z,q.xy.x};
        }
        float z=l.filmZ+r.flat;
        r.path[k][l.n+1]={z,q.xy.x+q.d.x*(z-q.z)/q.dz};
    }
}
#endif
FN float sag(const Surface& a,float y){
    if(!a.radius)return a.z;
    return a.z+a.radius-copysignf(sqrtf(fmaxf(0.f,a.radius*a.radius-y*y)),a.radius);
}
FN float segment(V p,V a,V b,float size){
    V d=b-a;
    float t=sat(dot(p-a,d)/fmaxf(.00001f,dot(d,d)));
    return sat(1.15f-len(p-(a+d*t))/size);
}
FN F diagram(const Render& r,int x,int y){
    auto& l=r.lens;
    float zoom=fminf(r.w/(1.31f*l.filmZ+10.f),r.h/(2.8f*fmaxf(l.s[0].clear,l.circle)));
    V a={(x-r.w*.5f)/zoom+.46f*l.filmZ,(y-r.h*.5f)/zoom};
    float py=fabsf(a.y),unit=1.f/zoom;
    F c={.011f,.02f,.034f,1};
    if(py<unit*.6f)c={.08f,.1f,.12f,1};
    for(int j=0;j<l.n;j++){
        const auto& s=l.s[j];
        float z=sag(s,a.y);
        if(s.after>1.f&&j+1<l.n&&py<fminf(s.clear,l.s[j+1].clear)&&a.x>z&&a.x<sag(l.s[j+1],a.y))
            c={.03f,.118f,.181f,1};
        if(j==l.stop){
            if(fabsf(a.x-z)<2.1f*unit&&py>l.aperture*r.p.iris&&py<l.aperture*1.65f)c={.96f,.63f,.19f,1};
        }else if(py<s.clear)c=mix(c,{.34f,.78f,.94f,1},sat(1.25f-fabsf(a.x-z)*zoom));
    }
    if(fabsf(a.x-l.filmZ-r.flat)<unit*1.8f&&py<l.circle)c={.4f,1.f,.72f,1};
    for(int k=0;k<9;k++)for(int j=0;j<=l.n&&j<=r.halt[k];j++){
        V lo=r.path[k][j],hi=r.path[k][j+1];
        if(a.x>=lo.x-unit&&a.x<=hi.x+unit)
            c=mix(c,r.halt[k]<=l.n?F{1.f,.1f,.08f,1}:F{1.f,.65f,.28f,1},segment(a,lo,hi,unit));
    }
    return c;
}
