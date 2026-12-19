// Coordinates in the OpenFX viewer are canonical and start at the bottom left.
// The point is stored normalized, independent of proxy resolution and clip bounds.
constexpr float noPick=-1.e20f;
FN bool usableZ(float z,int meters){return isfinite(z)&&(!meters||z>0.f);}
FN V sourceUV(const Render& r,V field,float zoom,float axisZoom){
    V d=field*(.5f/zoom);
    if(r.p.scopeBreath)d=d+r.axis*(dot(d,r.axis)*(1.f/axisZoom-1.f));
    return {.5f+d.x,.5f+d.y*r.w/r.h};
}
FN float medianZ(const Render& r,V uv){
    int cx=indexIn(int(uv.x*r.w),r.w),cy=indexIn(int(uv.y*r.h),r.h);
    int rad=indexIn(r.p.pickSize,3),n=0;
    float a[25];
    for(int j=-rad;j<=rad;j++)for(int i=-rad;i<=rad;i++){
        int x=indexIn(cx+i,r.w),y=indexIn(cy+j,r.h);
        F v=read(r.in[Source],x,y);
        float z=sourceZ(r,v,(x+.5f)/r.w,(y+.5f)/r.h);
        if(!usableZ(z,r.p.units))continue;
        int k=n++;
        while(k&&a[k-1]>z){a[k]=a[k-1];--k;}
        a[k]=z;
    }
    // Never average foreground and background across a discontinuity.
    return n?a[n/2]:noPick;
}
FN float focusAtPoint(const Render& r){
    const Params& p=r.p;
    if(!p.depth||!p.picker)return noPick;
    V field={2.f*p.pickX-1.f,(2.f*p.pickY-1.f)*r.h/r.w};
    float shift=p.film+p.curve*dot(field,field);
    float zoom=1.f,axisZoom=1.f,result=noPick;
    // Breathing moves the pixel under the reticle. Reproject the point using
    // the focus just found. A normal lens needs exactly one depth lookup.
    for(int i=0;i<4;i++){
        float z=medianZ(r,sourceUV(r,field,zoom,axisZoom));
        if(z==noPick)return noPick;
        float mm=(p.units?plane(r.lens,z):z)-shift;
        if(p.units){
            if(mm<=0.f)return noPick;
            result=(r.lens.f+square(r.lens.f)/mm)*.001f;
            if(shift==0.f)result=z;
            if(result<.26f||result>100.f)return noPick;
        }else{
            result=mm;
            if(result< -6.f||result>6.f)return noPick;
        }
        float next=fmaxf(.25f,1.f+p.breath*mm),axis=fmaxf(.25f,1.f+p.scopeBreath*mm);
        if(next==zoom&&axis==axisZoom)break;
        zoom=next;axisZoom=axis;
    }
    return result;
}
