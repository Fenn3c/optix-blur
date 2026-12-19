// Render threads publish only a numeric reading. OFX parameter edits are made
// from UI actions, never from a render callback. Each node has its own cache.
struct FocusSamples{
    struct Reading{double t=0;Params p{};float z=noPick;};
    Reading readings[8]{};
    int next=0;
    std::mutex mutex;
    void remember(double t,const Params& p,float z){
        std::lock_guard<std::mutex> l(mutex);
        readings[next]={t,p,z};
        next=(next+1)%8;
    }
    float recall(double t,Params p){
        applyLook(p);
        std::lock_guard<std::mutex> l(mutex);
        for(int k=0;k<8;k++){
            const auto& a=readings[(next+7-k)%8];const auto& q=a.p;
            if(fabs(a.t-t)<1.e-5 && q.picker && p.picker && p.depth==q.depth &&
               p.units==q.units && p.pickX==q.pickX && p.pickY==q.pickY &&
               p.channel==q.channel && p.pickSize==q.pickSize && p.gain==q.gain &&
               p.bias==q.bias && p.film==q.film && p.lens==q.lens && p.curve==q.curve &&
               p.breath==q.breath && p.scopeBreath==q.scopeBreath && p.axis==q.axis)
                return a.z;
        }
        return noPick;
    }
};
static FocusSamples* sampleState(Effect h){
    Prop d=nullptr;fx->getPropertySet(h,&d);
    return static_cast<FocusSamples*>(pointer(d,kOfxPropInstanceData));
}
struct UndoGroup{
    OfxParamSetHandle ps;
    bool editing;
    UndoGroup(OfxParamSetHandle a,const char* name):ps(a),editing(param->paramEditBegin&&param->paramEditEnd&&!param->paramEditBegin(ps,name)){}
    ~UndoGroup(){if(editing)param->paramEditEnd(ps);}
};
static OfxStatus lockFocus(Effect h,double t){
    Params p=values(h,t);
    if(!p.picker)return kOfxStatOK;
    auto* s=sampleState(h);
    float z=s?s->recall(t,p):noPick;
    if(z==noPick){
        if(messages)messages->message(h,kOfxMessageMessage,"optix.pick",
            "No valid depth at this point. Connect depth, check the units and wait for the frame to render.");
        return kOfxStatOK;
    }
    OfxParamSetHandle ps=nullptr;fx->getParamSet(h,&ps);
    OfxParamHandle target=nullptr,toggle=nullptr;
    if(param->paramGetHandle(ps,p.units?"distance":"focus",&target,nullptr)||
       param->paramGetHandle(ps,"picker",&toggle,nullptr))return kOfxStatFailed;
    UndoGroup group(ps,"Lock focus distance");
    if(param->paramSetValue(target,double(z)))return kOfxStatFailed;
    if(param->paramSetValue(toggle,0)){
        param->paramSetValue(target,double(p.units?p.distance:p.focus));
        return kOfxStatFailed;
    }
    return kOfxStatOK;
}
static bool canonicalBounds(Effect h,double t,OfxRectD& box){
    Clip source=nullptr;
    if(!fx->clipGetHandle(h,"Source",&source,nullptr)&&source&&
       !fx->clipGetRegionOfDefinition(source,t,&box)&&box.x2>box.x1&&box.y2>box.y1)return true;
    Prop d=nullptr;fx->getPropertySet(h,&d);
    double size[2]{},pos[2]{};
    if(prop->propGetDoubleN(d,kOfxImageEffectPropProjectSize,2,size)||size[0]<=0||size[1]<=0)return false;
    prop->propGetDoubleN(d,kOfxImageEffectPropProjectOffset,2,pos);
    box={pos[0],pos[1],pos[0]+size[0],pos[1]+size[1]};
    return true;
}
static void crosshair(Prop in,const OfxRectD& b,const Params& p,float z){
    double centerX=b.x1+p.pickX*(b.x2-b.x1),centerY=b.y1+p.pickY*(b.y2-b.y1);
    double scale[2]={1,1};
    prop->propGetDoubleN(in,kOfxInteractPropPixelScale,2,scale);
    auto pt=[&](double x,double y){return OfxPointD{centerX+x*scale[0],centerY+y*scale[1]};};
    OfxPointD marks[]={pt(-19,0),pt(-6,0),pt(6,0),pt(19,0),pt(0,-19),pt(0,-6),pt(0,6),pt(0,19)};
    OfxPointD circle[48];
    for(int k=0;k<48;k++)circle[k]=pt(11*cos(k*PI/24),11*sin(k*PI/24));
    auto ctx=static_cast<OfxDrawContextHandle>(pointer(in,kOfxInteractPropDrawContext));
    bool useGL=!(ctx&&draw);
    if(useGL){
        if(!wglGetCurrentContext())return;
        glPushAttrib(GL_CURRENT_BIT|GL_LINE_BIT|GL_ENABLE_BIT);
        glDisable(GL_TEXTURE_2D);glDisable(GL_DEPTH_TEST);
    }
    for(int pass=0;pass<2;pass++){
        OfxRGBAColourF col=!pass?OfxRGBAColourF{0,0,0,1}:
           z==noPick?OfxRGBAColourF{1,.42f,.02f,1}:OfxRGBAColourF{.15f,1.f,.55f,1};
        float width=pass?1.5f:3.5f;
        if(useGL){
            glColor4f(col.r,col.g,col.b,col.a);glLineWidth(width);
            glBegin(GL_LINES);for(auto pt:marks)glVertex2d(pt.x,pt.y);glEnd();
            glBegin(GL_LINE_LOOP);for(auto pt:circle)glVertex2d(pt.x,pt.y);glEnd();
        }else{
            draw->setColour(ctx,&col);draw->setLineWidth(ctx,width);
            draw->draw(ctx,kOfxDrawPrimitiveLines,marks,8);
            draw->draw(ctx,kOfxDrawPrimitiveLineLoop,circle,48);
        }
    }
    if(useGL)glPopAttrib();
    else if(z!=noPick&&draw->drawText){
        char txt[48];snprintf(txt,sizeof txt,p.units?"%.3f m":"%.4f",double(z));
        auto where=pt(22,9);draw->drawText(ctx,txt,&where,0);
    }
}
static OfxStatus overlay(const char* act,const void* handle,Prop in,Prop){
    try{
        if(eq(act,kOfxActionDescribe)||eq(act,kOfxActionDestroyInstance))return kOfxStatOK;
        auto it=(OfxInteractHandle)handle;
        Prop props=nullptr;
        if(!interact||interact->interactGetPropertySet(it,&props))return kOfxStatReplyDefault;
        if(eq(act,kOfxActionCreateInstance)){
            int n=0;
            for(auto name:{"picker","pickX","pickY","focusPlane","depth","units","gain","bias","pickSize"})
                prop->propSetString(props,kOfxInteractPropSlaveToParam,n++,name);
            return kOfxStatOK;
        }
        bool down=eq(act,kOfxInteractActionPenDown);
        if(!down&&!eq(act,kOfxInteractActionDraw))return kOfxStatReplyDefault;
        auto h=static_cast<Effect>(pointer(props,kOfxPropEffectInstance));
        if(!h)h=static_cast<Effect>(pointer(in,kOfxPropEffectInstance));
        if(!h||!in)return kOfxStatReplyDefault;
        double t=timeAt(in);
        auto p=values(h,t);
        OfxRectD box{};
        if(!p.picker||!canonicalBounds(h,t,box))return kOfxStatReplyDefault;
        if(!down){
            auto s=sampleState(h);
            crosshair(in,box,p,s?s->recall(t,p):noPick);
            return kOfxStatOK;
        }
        double pos[2]{};
        if(prop->propGetDoubleN(in,kOfxInteractPropPenPosition,2,pos))return kOfxStatReplyDefault;
        double u=(pos[0]-box.x1)/(box.x2-box.x1),v=(pos[1]-box.y1)/(box.y2-box.y1);
        if(!(u>=0&&u<=1&&v>=0&&v<=1))return kOfxStatReplyDefault;
        OfxParamSetHandle ps=nullptr;fx->getParamSet(h,&ps);
        OfxParamHandle x=nullptr,y=nullptr;
        if(param->paramGetHandle(ps,"pickX",&x,nullptr)||param->paramGetHandle(ps,"pickY",&y,nullptr))
            return kOfxStatReplyDefault;
        {
            UndoGroup group(ps,"Pick focus point");
            if(param->paramSetValue(x,u))return kOfxStatFailed;
            if(param->paramSetValue(y,v)){
                param->paramSetValue(x,double(p.pickX));return kOfxStatFailed;
            }
        }
        if(interact->interactRedraw)interact->interactRedraw(it);
        return kOfxStatOK;
    }catch(...){return kOfxStatFailed;}
}
