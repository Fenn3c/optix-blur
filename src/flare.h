// Brightest local source per tile, followed by nonmaximum suppression.
FN void identify(const Render& r,int x,int y){
    Peak best{};
    F total{};
    for(int j=y*16;j<(y+1)*16 && j<r.h;j++)
        for(int i=x*16;i<(x+1)*16 && i<r.w;i++){
            F c=pixel(r.full,i,j);
            float e=peak(c)-r.p.flareThreshold;
            if(e>0.f){
                total=total+c*(e/fmaxf(peak(c),.00001f));
                if(e>best.key)best={c,float(i),float(j),e,0};
            }
        }
    best.color=total;
    r.peaks[y*r.tilesX+x]=best;
}
FN void choose(const Render& r){
    for(int k=0;k<r.p.lights;k++){
        Peak best{};
        for(int i=0;i<r.tilesX*r.tilesY;i++){
            Peak a=r.peaks[i];
            if(a.key<=best.key)continue;
            bool valid=true;
            for(int j=0;j<k;j++){
                Peak b=r.sources[j];
                if(square(a.x-b.x)+square(a.y-b.y)<square(.05f*r.w))valid=false;
            }
            if(valid)best=a;
        }
        r.sources[k]=best;
    }
}
FN void accumulate(float* p,float v){
#ifdef __CUDACC__
    atomicAdd(p,v);
#else
    *p+=v;
#endif
}
FN void reflectPair(const Render& r,int n,int k){
    const Lens& l=r.lens;
    int a=k%l.n,b=(k/l.n)%l.n;
    if(a<=b||a==l.stop||b==l.stop)return;
    const Peak& light=r.sources[k/(l.n*l.n)];
    if(light.key<=0.f)return;
    V field={(2.f*light.x+1.f-r.w)/r.w,(2.f*light.y+1.f-r.h)/r.w};
    Path q=incident(sunflower(n,r.ghostSamples)*l.s[0].clear,fieldSlope(r,field));
    // Forward to a, back to b and finally forward to the sensor.
    int phase=0;
    for(int j=0;j<l.n;){
        bool mirror=(phase==0&&j==a)||(phase==1&&j==b);
        if(!through(q,l.s[j],mirror,true,r.p.coating))return;
        if(j==l.stop){
            V iris=q.xy/(l.aperture*r.p.iris);
            q.energy*=irisWeight(r.p,iris);
            if(r.in[Aperture].data)q.energy*=maskAt(r.in[Aperture],rotate(iris,-r.p.mapAngle*RD)/r.p.opening).w;
        }
        if(q.energy<=1.e-12f)return;
        if(mirror)phase++;
        j+=phase==1?-1:1;
    }
    V hit=q.xy+q.d*((l.filmZ+r.p.film-q.z)/q.dz);
    float x=(.5f+hit.x/r.sensor)*r.ghost.w-.5f;
    float y=(.5f+hit.y/r.sensor*r.w/r.h)*r.ghost.h-.5f;
    if(!(x>=0.f && y>=0.f && x<r.ghost.w-1 && y<r.ghost.h-1))return;
    int i=(int)x,j=(int)y;
    F energy=light.color*(q.energy/r.ghostSamples*r.ghost.w*r.ghost.h/(r.w*r.h));
    for(int yy=0;yy<2;yy++)for(int xx=0;xx<2;xx++){
        F& dst=pixel(r.ghost,i+xx,j+yy);
        float w=(xx?x-i:1.f-x+i)*(yy?y-j:1.f-y+j);
        accumulate(&dst.x,energy.x*w);
        accumulate(&dst.y,energy.y*w);
        accumulate(&dst.z,energy.z*w);
    }
}

// Directional scattering is a separate optical approximation. Its input is
// the unboosted plate, so focus pulls do not make a static source flicker.
FN F streakSeed(const Render& r,int x,int y){
    F c=linear(read(r.in[Source],x,y),r.p.encoding);
    float v=peak(c),luma=.85f*mono(c)+.15f*v;
    float m=fmaxf(luma-r.p.streakGate,0.f)*3.2f;
    if(m<=0.f)return {};
    F a={c.x/fmaxf(v,.00001f),c.y/fmaxf(v,.00001f),c.z/fmaxf(v,.00001f),0};
    switch(r.p.streakColor){
        case 1:a={.055f,.265f,1.f,0};break;
        case 2:a={.25f,.76f,1.f,0};break;
        case 3:a={1.f,.43f,.095f,0};break;
        case 4:a={1.f,.065f,.035f,0};break;
        case 5:a={.58f,.17f,1.f,0};break;
    }
    return a*m;
}
FN void streakPass(const Render& r,int x,int y){
    F& sum=pixel(r.streakSum,x,y);
    F& dst=pixel(r.streakWrite,x,y);
    if(!r.streakStep){
        dst=(streakSeed(r,x*2,y*2)+streakSeed(r,x*2+1,y*2)+
             streakSeed(r,x*2,y*2+1)+streakSeed(r,x*2+1,y*2+1))*.25f;
        sum={};return;
    }
    F c{};
    for(int i=-2;i<=2;i++){
        V q=V{float(x),float(y)}+r.axis*(i*r.streakStep);
        float w=i==0?6.f:(i==-1||i==1?4.f:1.f);
        if(q.x>=0&&q.x<=r.streakRead.w-1&&q.y>=0&&q.y<=r.streakRead.h-1)
            c=c+sample(r.streakRead,q)*(w/16.f);
    }
    dst=c;
    sum=sum+c*r.streakWeight;
}
