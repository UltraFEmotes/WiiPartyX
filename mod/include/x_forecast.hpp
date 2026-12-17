// Board weather uses the viewer's horizontal heading. The origin is the
// camera, not the screen. Distant scenery and nearby drops share board depth.
struct ForecastMesh {
    typedef CavernMesh C;
    typedef C::Point P;
    float time,range,ground,reach,windX,windZ,worldX,worldZ;
    float strength;
    float anchorX,anchorY,anchorZ,headingX,headingZ,worldY;
    float ca,sa,shiftX,shiftZ,shiftY,focus;
    bool anchored;
    int mode;
    ForecastMesh():time(0),range(750),ground(-280),reach(4500),windX(1),windZ(0),
                   worldX(0),worldZ(0),strength(1),worldY(0),anchored(false),mode(0) {}
    // Set the weather's compass bearing once. Convert back to the rotating
    // draw object's local axes each frame, with translation for nearby clouds.
    void orient() {
        if(!anchored) {
            anchorX=worldX; anchorY=worldY; anchorZ=worldZ;
            headingX=windX; headingZ=windZ;
            anchored=true;
        }
        float flat2=range*range-ground*ground;
        focus=flat2>0 ? (float)sqrt(flat2) : 0;
        ca=headingX*windX+headingZ*windZ;
        sa=headingZ*windX-headingX*windZ;
        shiftX=(anchorX-worldX)*windX-(anchorZ-worldZ)*windZ;
        shiftZ=(anchorX-worldX)*windZ+(anchorZ-worldZ)*windX;
        shiftY=anchorY-worldY;
    }
    P distant(float x,float y,float z) const {
        return C::p(ca*x+sa*z,y,ca*z-sa*x);
    }
    // Closed, shaded lobes with a broad base and a rounded crown.
    void puff(float x,float y,float z,float w,float h,unsigned low,unsigned high) {
        static const float u[]={1,.7071f,0,-.7071f,-1,-.7071f,0,.7071f,1};
        static const float v[]={0,.7071f,1,.7071f,0,-.7071f,-1,-.7071f,0};
        static const float r[]={0,.92f,1,.72f,0},level[]={-.66f,-.42f,0,.69f,1};
        P prev[9],next[9];
        unsigned below=low;
        GXBegin(GX_QUADS,GX_VTXFMT0,128);
        for(int j=0;j<5;++j) {
            unsigned above=blend(low,high,(level[j]+.66f)*.6024f);
            for(int i=0;i<9;++i) {
                float a=u[i]*r[j]*w,b=v[i]*r[j]*w*.72f;
                next[i]=C::p(x+a*ca+b*sa,y+level[j]*h,z+b*ca-a*sa);
                if(j && i) C::strip(prev[i-1],prev[i],next[i],next[i-1],below,above);
            }
            for(int i=0;i<9;++i) prev[i]=next[i];
            below=above;
        }
    }
    static float wrap(float x) { return x-(int)x+(x<(int)x ? 1.f : 0.f); }
    float flash() const {
        float q=wrap((time+4.98f)/6.5f);
        return mode==STORM && q<.06f ? 1-q/.06f : 0;
    }
    unsigned horizon() const {
        static const unsigned colors[]={0x9cedff,0x91b5cf,0x454975,0xb4f9ee,0xffe7d5,0xfd8762,0xffecb9};
        return blend(colors[SUNNY],flash()>.4f ? 0xb3bfff : colors[mode],strength);
    }
    static unsigned blend(unsigned a,unsigned b,float f) {
        unsigned color=0;
        for(int i=0;i<=16;i+=8) {
            int x=(a>>i)&255,y=(b>>i)&255;
            color|=(int)(x+f*(y-x))<<i;
        }
        return color;
    }
    void alpha(unsigned a) const { weatherAlpha((unsigned)(a*strength)); }
    // A row of soft scalloped cumulus lobes. Each lobe has a shaded underside.
    void cloud(float x,float y,float z,float w,float h,unsigned low,unsigned high) {
        const float u[]={1,.866f,.5f,0,-.5f,-.866f,-1,-.866f,-.5f,0,.5f,.866f,1};
        const float v[]={0,.5f,.866f,1,.866f,.5f,0,-.5f,-.866f,-1,-.866f,-.5f,0};
        GXBegin(GX_QUADS,GX_VTXFMT0,48);
        for(int j=0;j<12;++j) {
            P p=C::p(x,y+h*.13f,z-h*.48f);
            C::emit(C::p(x+w*u[j],y+h*v[j],z),blend(low,high,.52f+.48f*v[j]));
            C::emit(C::p(x+w*u[j+1],y+h*v[j+1],z),blend(low,high,.52f+.48f*v[j+1]));
            C::emit(p,high);C::emit(p,high);
        }
    }
    void sky() {
        orient();
        bool wet=mode==STORM || mode==RAIN;
        static const unsigned skyTop[]={0x1974ed,0x324d76,0x161136,0x18afcc,0x7083b2,0x21103e,0x487de9};
        unsigned top=blend(skyTop[SUNNY],flash()>.4f ? 0x7779c5 : skyTop[mode],strength),edge=horizon();
        float d=reach;
        GXBegin(GX_QUADS,GX_VTXFMT0,16);
        C::strip(C::p(-2*d,-d,-.65f*d),C::p(2*d,-d,-.65f*d),C::p(2*d,-.67f*d,.65f*d),C::p(-2*d,-.67f*d,.65f*d),edge,edge);
        C::strip(C::p(-2*d,-.67f*d,.65f*d),C::p(2*d,-.67f*d,.65f*d),C::p(3*d,-.15f*d,d),C::p(-3*d,-.15f*d,d),edge,edge);
        C::strip(C::p(-3*d,-.15f*d,d),C::p(3*d,-.15f*d,d),C::p(3*d,.43f*d,d),C::p(-3*d,.43f*d,d),edge,top);
        C::strip(C::p(-3*d,.43f*d,d),C::p(3*d,.43f*d,d),C::p(3*d,.85f*d,.65f*d),C::p(-3*d,.85f*d,.65f*d),top,top);
        float z=d*.83f;
        float sun=mode==SUNNY || mode==RAINBOW || mode==TAILWIND ? 1 :
            mode==FOG ? 1-.18f*strength : 1-strength;
        if(sun>0) {
            P p=distant(.32f*z,(.12f-.18f*(1-sun))*z,z);
            if(p.z>.14f*d) for(int i=0;i<4;++i)
                cloud(p.x,p.y,p.z-i*.015f*d,(.095f-i*.014f)*z*sun,(.095f-i*.014f)*z*sun,
                      i<2 ? 0xffdf76 : 0xfffece,i<2 ? 0xffef94 : 0xffffea);
        }
        if(mode==METEORS) {
            GXBegin(GX_QUADS,GX_VTXFMT0,340);
            for(int i=0;i<85;++i) {
                float x=(wrap(i*.38197f)-.5f)*z*1.6f,y=(wrap(i*.1171f)-.47f)*z*.68f;
                float r=strength*z*(.0016f+.0012f*(float)sin(time*3+i));
                C::strip(distant(x-r,y,z),distant(x,y+2*r,z),distant(x+r,y,z),distant(x,y-2*r,z),0xffbda1,0xfffbea);
            }
        }
        if(mode==RAINBOW) {
            const unsigned hues[]={0xb080ff,0x70a5ff,0x64faff,0x69fe86,0xfff671,0xffbf45,0xff6d91};
            GXBegin(GX_QUADS,GX_VTXFMT0,7*32*4);
            float a=1,b=0;
            for(int i=0;i<32;++i) {
                float growth=strength*32-i;
                float angle=growth*.09817477f;
                float co=growth<=0 ? 1 : growth>=1 ? .99518473f : (float)cos(angle);
                float si=growth<=0 ? 0 : growth>=1 ? .09801714f : (float)sin(angle);
                float c=a*co-b*si,e=b*co+a*si;
                for(int j=0;j<7;++j) {
                    float r=.46f+j*.012f;
                    C::strip(distant(a*r*z,(b*r-.32f)*z,z),distant(c*r*z,(e*r-.32f)*z,z),
                             distant(c*(r+.012f)*z,(e*(r+.012f)-.32f)*z,z),
                             distant(a*(r+.012f)*z,(b*(r+.012f)-.32f)*z,z),hues[j],hues[j]);
                }
                a=c;b=e;
            }
        }
        float scale=mode==METEORS ? 1-strength : mode==FOG ? 1-.42f*strength : 1;
        // Two staggered banks drift at different distances around the island.
        if(scale>0) for(int i=0;i<24;++i) {
            float speed=mode==TAILWIND ? .19332878f : wet ? .09666439f : .04833219f;
            float angle=i*.2617994f-time*speed*(i%2 ? 1.f : .5f);
            float depth=d*(i%2 ? .36f : .65f);
            P p=distant(depth*(float)sin(angle),0,depth*(float)cos(angle));
            p.x+=shiftX; p.z+=shiftZ;
            if(p.z<.12f*d || p.z>.9f*d || p.x>p.z+.25f*depth || p.x<-p.z-.25f*depth) continue;
            float y=shiftY+(.09f+.045f*(i%4)-(wet ? .06f*strength : 0)
                            +(mode==RAINBOW ? (i%2 ? .18f : -.09f)*strength : 0))*depth;
            unsigned low=blend(0x91bdeb,0x34395d,wet ? strength : 0);
            unsigned high=blend(0xfffffa,0x788ab2,wet ? strength : 0);
            for(int j=-1;j<=1;++j) {
                float side=j*.092f*depth*scale;
                float width=(.084f+.009f*((i+3+j)%5))*depth*scale;
                float height=(j ? .041f+.009f*((i+3+j)%4) : .081f+.013f*(i%3));
                if(wet) height*=1+.36f*strength;
                puff(p.x+side*ca,y+(j ? 0 : .026f*depth),p.z-side*sa,
                     width,height*depth*scale,low,high);
            }
        }
    }
    // Anchor a repeating field around the look-at point. Camera zoom only
    // changes which cells are sampled, never the size or speed of the effect.
    P field(float u,float v,float extent) const {
        float cx=focus*windZ,cz=focus*windX;
        float x=(wrap(u-(worldX+cx)/extent)-.5f)*extent+cx;
        float z=(wrap(v-(worldZ+cz)/extent)-.5f)*extent+cz;
        return C::p(x*windX-z*windZ,ground,x*windZ+z*windX);
    }
    // Wisps lie on two crossing vertical planes in island coordinates.
    // A transparent edge lets the board show through between banks.
    void wisp(P p,float width,float height,float ax,float az,float opacity) {
        float dx=(ax*windX-az*windZ)*width,dz=(ax*windZ+az*windX)*width;
        GXBegin(GX_QUADS,GX_VTXFMT0,32);
        for(int i=0;i<8;++i) {
            float a=.78539816f*i,b=a+.78539816f;
            float u=(float)cos(a),v=(float)cos(b);
            alpha(0);
            C::emit(C::p(p.x+dx*u,p.y+height*(float)sin(a),p.z+dz*u),0xa2bad8);
            C::emit(C::p(p.x+dx*v,p.y+height*(float)sin(b),p.z+dz*v),0xa2bad8);
            alpha((unsigned)opacity);
            C::emit(p,0xfffcf5); C::emit(p,0xfffcf5);
        }
    }
    void draw() {
        sky();
        if(strength<=0) return;
        weatherBlend();
        alpha(255);
        bool wet=mode==RAIN || mode==STORM;
        if(mode==STORM && flash()>.05f) {
            float z=range*1.68f;
            GXBegin(GX_QUADS,GX_VTXFMT0,24);
            for(int j=0;j<6;++j) {
                float x=z*(.38f-.025f*j+.046f*(j%2)),y=z*(.16f-.10f*j);
                float b=x+z*(j%2 ? -.071f : .021f);
                C::strip(C::p(x-7,y,z),C::p(x+7,y,z),C::p(b+4,y-z*.1f,z),C::p(b-4,y-z*.1f,z),0xfaffff,0xc4caff);
            }
        }
        if(mode==FOG) {
            float sunZ=reach*.83f;
            P sun=distant(.32f*sunZ,(.12f-.0324f*strength)*sunZ,sunZ);
            if(sun.z>.14f*reach) {
                wisp(sun,.36f*sunZ,.36f*sunZ,windX,-windZ,108);
                wisp(sun,.18f*sunZ,.18f*sunZ,windX,-windZ,145);
            }
            for(int j=0;j<32;++j) {
                P p=field(j*.38197f-time*(j%2 ? .015384615f : .007692308f),j*.1723f,3600);
                if(p.z<.68f*range || p.z>range+1600) continue;
                float fade=(p.z/range-.68f)*2;
                if(fade>1) fade=1;
                p.y+=35+55*(j%7)+22*(float)sin(time*.7f+j);
                float width=485+85*(j%5);
                wisp(p,width,85+25*(j%3),1,0,fade*88);
                wisp(p,width*.65f,65+18*(j%4),0,1,fade*57);
            }
            return;
        }
        if(mode==TAILWIND) {
            for(int j=0;j<10;++j) {
                P p=field(.322f*j-time*.25384615f,.153f*j,2450);
                if(p.z<.55f*range || p.z>range+980) continue;
                float base=p.y+92+68*(j%4),phase=time*3+j;
                GXBegin(GX_QUADS,GX_VTXFMT0,18*4);
                for(int k=0;k<18;++k) {
                    float t=k/18.f,a=300*t-150,b=a+300/18.f;
                    float y=base+36*(float)sin(t*5+phase),end=base+36*(float)sin((t+1/18.f)*5+phase);
                    float x=p.x+a*windX,z=p.z+a*windZ;
                    float x2=p.x+b*windX,z2=p.z+b*windZ;
                    alpha((unsigned)(4*t*(1-t)*130));
                    C::strip(C::p(x,y,z),C::p(x,y+3,z),C::p(x2,end+3,z2),C::p(x2,end,z2),0xfaffff,0xc9ffff);
                }
            }
        }
        // Wrap a volume of weather in world coordinates. Panning the camera
        // past a drop moves it across the image, with parallax and occlusion.
        int count=wet ? 530 : mode==TAILWIND ? 150 : mode==METEORS ? 95 : 128;
        const float extent=2200.f;
        GXBegin(GX_QUADS,GX_VTXFMT0,count*(mode==METEORS ? 12 : 4));
        for(int i=0;i<count;++i) {
            float q=wrap(i*.618034f+time*(wet ? 1.1f : mode==METEORS ? .54f : .32f));
            float drift=mode==TAILWIND ? -time*.35f : wet ? -q*.08f : mode==METEORS ? -q*.43f : -time*.019f;
            P pos=field(i*.4273f+drift,i*.26183f,extent);
            float x=pos.x,z=pos.z;
            float y=pos.y+(1-q)*(wet ? 740.f : 1090.f);
            float visibility=z/range;
            if(visibility<.35f || visibility>1.65f || x*x>1.2f*z*z) {
                P p=C::p(0,0,range);
                C::strip(p,p,p,p,0,0);
                if(mode==METEORS) {
                    C::strip(p,p,p,p,0,0);
                    C::strip(p,p,p,p,0,0);
                }
                continue;
            }
            float fade=visibility<.70f ? (visibility-.35f)/.35f : 1;
            if(visibility>1.4f) fade=(1.65f-visibility)*4;
            float w=1.52f;
            if(wet) {
                alpha((unsigned)(fade*(mode==STORM ? 190 : 142)));
                if(q>.91f) {
                    float r=175*(q-.91f);
                    C::strip(C::p(x-r,ground+3,z),C::p(x,ground+3,z-r),C::p(x+r,ground+3,z),
                             C::p(x,ground+3,z+r),0x77c8ff,0xeaffff);
                } else {
                    float dx=(mode==STORM ? 24.f : 7.f)*windX,dy=28+7*(i%4);
                    C::strip(C::p(x-w,y,z),C::p(x+w,y,z),C::p(x+dx,y+dy,z),C::p(x+dx-w,y+dy,z),0xffffff,0x85c5ff);
                }
            } else if(mode==TAILWIND) {
                alpha((unsigned)(fade*230));
                y=ground+100+235*q+50*(float)sin(time*5+i);
                float h=w*7*(float)cos(time*7+i);
                C::strip(C::p(x-w*14,y-h,z),C::p(x,y+6*w,z-4*w),C::p(x+w*14,y+h,z),C::p(x,y-6*w,z),
                         i%3 ? 0x328142 : 0xf0811d,i%3 ? 0xcaff58 : 0xffef5c);
            } else if(mode==METEORS) {
                alpha((unsigned)(fade*240));
                float r=4.5f+1.1f*(i%4);
                P tip=C::p(x+10*r,y+12*r,z);
                C::strip(C::p(x-r,y+r,z),C::p(x+r,y-r,z),tip,tip,0xffee74,0xe34529);
                C::strip(C::p(x-r,y,z),C::p(x,y-r,z),C::p(x+r,y,z),C::p(x,y+r,z),0xff7638,0xfff393);
                C::strip(C::p(x-.64f*r,y,z),C::p(x,y-.64f*r,z),C::p(x+.64f*r,y,z),C::p(x+4*r,y+5*r,z),0xffffff,0xffd656);
            } else {
                alpha((unsigned)(fade*4*q*(1-q)*(mode==SUNNY ? 92 : 220)));
                float r=mode==SUNNY ? 2.f : 6.5f;
                y=ground+38+410*q;
                const unsigned colors[]={0xff7188,0xffd237,0x49ffae,0x59e8ff,0xcb86ff};
                C::strip(C::p(x-r,y,z),C::p(x,y+2*r,z),C::p(x+r,y,z),C::p(x,y-2*r,z),
                         mode==SUNNY ? 0xffef64 : colors[i%5],0xffffff);
            }
        }
    }
};
