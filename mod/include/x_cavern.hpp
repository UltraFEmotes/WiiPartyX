// Local coordinates relative to the climber, shared with the desktop preview.
#ifndef WPX_CAVERN_HPP
#define WPX_CAVERN_HPP
#include "x_solids.inc"
struct CavernMesh {
    struct Point { float x,y,z; };
    struct Sector { float x,z,h; };
    float time,progress;
    int fallback;
    float cursor,target;
    CavernMesh() : time(0),progress(0),fallback(0),cursor(0),target(0) {}
    void signal(float left,float right,float bottom,float top,float z,unsigned low,unsigned high) {
        strip(p(left,bottom,z),p(right,bottom,z),p(right,top,z),p(left,top,z),low,high);
    }
    static float bend(float n) {
        return 211*(float)sin(n*.36f)+109*(float)sin(n*.67f)+72*(float)sin(n*.17f);
    }
    static float elevation(float n) {
        return n*35-72*(float)sin(n*.29f);
    }
    static float lavaLevel(float n) {
        // Each terrace rises farther from the lava before the summit.
        return -202-.024f*n*n;
    }
    static unsigned tint(unsigned a,unsigned b,float t) {
        unsigned rgb=0;
        for(int j=0;j<24;j+=8) {
            int v=(a>>j)&255;
            rgb|=(int)(v+t*((int)((b>>j)&255)-v))<<j;
        }
        return rgb;
    }
    static Point pt(const Sector& s,float r,float y,float side=0) {
        Point p={s.x*r-s.z*side,y,s.z*r+s.x*side};
        return p;
    }
    static void emit(const Point& p,unsigned color,float light=1) {
        vertex(p.x,p.y,p.z,color,light);
    }
    static void strip(Point a,Point b,Point c,Point d,unsigned low,unsigned high,float light=1) {
        emit(a,low,light); emit(b,low,light); emit(c,high,light); emit(d,high,light);
    }
    // Six facets, a hot seam and a bevel. Negative height makes a stalactite.
    void basalt(const Sector& s,float r,float side,float y,float w,float height,bool crystal,bool distant=false) {
        static const float x[]={1,.5f,-.5f,-1,-.5f,.5f,1};
        static const float z[]={0,.866f,.866f,0,-.866f,-.866f,0};
        static const float light[]={.78f,.93f,.63f,.84f,1,.68f};
        Point prev[7],next[7];
        const float width[]={.92f,1,.96f,.95f,crystal ? 0.0f : .74f};
        const float rise[]={0,crystal ? .28f : .64f,crystal ? .33f : .654f,crystal ? .62f : .93f,1};
        const unsigned rock[]={0x9f3f49,0xff9834,0x523457,0x905572};
        const unsigned gem[]={0x41309b,0xde68ff,0x9660fe,0xffd6ff};
        float region=progress+s.x*side/260;
        GXBegin(GX_QUADS,GX_VTXFMT0,distant ? 36 : 108);
        for(int j=0;j<5;++j) {
            if(distant && j>0 && j<4) continue;
            for(int k=0;k<=6;++k)
                next[k]=pt(s,r+x[k]*w*width[j],y+height*rise[j],side+z[k]*w*width[j]);
            if(j) for(int k=0;k<6;++k) {
                unsigned top=crystal ? gem[j-1] : rock[j-1];
                if(crystal && region>=30 && region<65)
                    top=j==4 ? 0xc7fff6 : j==2 ? 0x6cffff : 0x13beda;
                if(crystal && region>=65)
                    top=j==4 ? 0xfff8d9 : j==2 ? 0xffc842 : 0xff615f;
                unsigned bottom=crystal ? (j==4 ? 0x9349ed : 0x5723b2) : j==1 ? 0x351e45 :
                                j==2 ? 0xff6025 : j==3 ? 0x36233f : top;
                if(!crystal && region>=30) {
                    if(j==1) top=region<65 ? 0x37345e : 0x5a456d;
                    if(j==2) top=region<65 ? 0x42e5dc : 0xffbb60;
                    if(j==3) top=region<65 ? 0x243a61 : 0x603d64;
                    if(j==4) top=region<65 ? 0x5278a6 : 0xba8188;
                }
                if(distant) {
                    bottom=crystal ? 0x5a28aa : 0x602346;
                    top=crystal ? top : 0x38203f;
                }
                strip(prev[k],prev[k+1],next[k+1],next[k],bottom,top,light[k]);
            }
            for(int k=0;k<=6;++k) prev[k]=next[k];
        }
        // Three quads give the cap three shades of reflected lava light.
        Point centre=pt(s,r,y+height,side);
        for(int k=0;k<6;k+=2)
            strip(centre,prev[k],prev[k+1],prev[k+2],0x885476,0x885476,light[k]);
    }
    void waterfall(const Sector& s,float r,float y,float h,float phase,float z) {
        const float widths[]={-55,-39,-14,18,42,55};
        const unsigned lava[]={0xea3720,0xff7920,0xffdf59,0xff9215,0xfe4112};
        GXBegin(GX_QUADS,GX_VTXFMT0,5*4*4);
        for(int i=0;i<5;++i) {
            float a=widths[i],b=widths[i+1];
            strip(pt(s,r,y,z+a*1.3f),pt(s,r,y,z+b*1.3f),pt(s,r,y+h,z+b),pt(s,r,y+h,z+a),
                  0xff5211,lava[i]);
            for(int j=0;j<3;++j) {
                float f=phase*.66f+.27f*i+j/3.0f;
                f-=(int)f;
                float v=(1-f)*h;
                float end=v+.13f*h*f;
                float width=(b-a)*.26f;
                float x=z+(a+b)*.5f*(1+.3f*f);
                strip(pt(s,r-2,y+v,x-width),pt(s,r-2,y+v,x+width),
                      pt(s,r-2,y+end,x+width*.6f),pt(s,r-2,y+end,x-width*.6f),
                      0xffed73,lava[i]);
            }
        }
    }
    static Point p(float x,float y,float z) {
        Point a={x,y,z}; return a;
    }
    void pad(int i,float x,float y,float z,float nextX) {
        static const float u[]={1,.707f,0,-.707f,-1,-.707f,0,.707f,1};
        static const float v[]={0,.707f,1,.707f,0,-.707f,-1,-.707f,0};
        bool marker=i%10==0;
        float radius=marker ? 139 : 112;
        unsigned trim=!i ? 0x2fffea : marker ? 0xffd443 : 0x86dfff;
        unsigned tile=!i ? 0x11afbf : marker ? 0xff9226 :
            i<32 ? 0x4777bc : i<68 ? 0x158f99 : 0x6657be;
        float rise=elevation(i+1)-elevation(i),lava=lavaLevel(progress);
        if((i-progress>4 || i-progress< -1.1f) && !marker) {
            // A distant pad retains its cap, silhouette and bright edge.
            GXBegin(GX_QUADS,GX_VTXFMT0,8*3*4);
            for(int k=0;k<8;++k) {
                Point a=p(x+u[k]*radius,y,z+v[k]*radius),b=p(x+u[k+1]*radius,y,z+v[k+1]*radius);
                Point c=p(a.x,y-24,a.z),d=p(b.x,y-24,b.z);
                strip(p(a.x,lava-20,a.z),p(b.x,lava-20,b.z),d,c,0xef4b21,0x312242);
                strip(c,d,b,a,0x39455e,trim);
                strip(a,b,p(x,y,z),p(x,y,z),trim,tile);
            }
            return;
        }
        // A pool of reflected light hugs each column at the lava surface.
        if(i-progress<5 && i-progress>-2) {
            GXBegin(GX_QUADS,GX_VTXFMT0,32);
            float a=radius*.82f,b=a+32+9*(float)sin(4*time+i);
            for(int k=0;k<8;++k)
                strip(p(x+u[k]*a,lava+21,z+v[k]*a),p(x+u[k+1]*a,lava+21,z+v[k+1]*a),
                      p(x+u[k+1]*b,lava+20,z+v[k+1]*b),p(x+u[k]*b,lava+20,z+v[k]*b),
                      0xfff598,0xff6714);
        }
        if(i<100) {
            GXBegin(GX_QUADS,GX_VTXFMT0,4);
            strip(p(x-46,y-14,z),p(x+46,y-14,z),p(nextX+46,y-14+rise,z+260),
                  p(nextX-46,y-14+rise,z+260),0x3a2541,0x6d3542);
            // Copper stair treads follow the angle of the next platform.
            if(i-progress<5 && i-progress>-2) {
                GXBegin(GX_QUADS,GX_VTXFMT0,16);
                for(int j=0;j<4;++j) {
                    float t=.335f+.09f*j,mid=x+(nextX-x)*t,d=z+t*260,h=y-11+t*rise;
                    float shift=(nextX-x)*.078f;
                    strip(p(mid-51,h,d),p(mid+51,h,d),p(mid+51+shift,h+2,d+20),
                          p(mid-51+shift,h+2,d+20),0xab5536,0xffbe66);
                }
            }
        }
        const float widths[]={.78f,.93f,1,1,.91f,.77f};
        const float heights[]={lava-y-34,-65,-45,-17,-4,0};
        const unsigned low[]={0xed4621,0x432440,0x302543,0xafffff,0xffffff};
        const unsigned high[]={0x4b2644,0x884862,0x41396b,trim,trim};
        GXBegin(GX_QUADS,GX_VTXFMT0,(5*8+4+2)*4);
        Point prev[9],row[9];
        for(int j=0;j<6;++j) {
            for(int k=0;k<=8;++k)
                row[k]=p(x+radius*widths[j]*u[k],y+heights[j],z+radius*widths[j]*v[k]);
            if(j) for(int k=0;k<8;++k)
                strip(prev[k],prev[k+1],row[k+1],row[k],low[j-1],high[j-1],j>=4 ? 1 : .79f+.2f*u[k]);
            for(int k=0;k<=8;++k) prev[k]=row[k];
        }
        for(int k=0;k<8;k+=2)
            strip(p(x,y,z),row[k],row[k+1],row[k+2],tile,tile);
        if(marker && i) {
            strip(p(x-12,y+2,z-15),p(x+12,y+2,z-15),p(x+19,y+2,z+61),
                  p(x-19,y+2,z+61),0xfffae4,0xffffff);
            strip(p(x-13,y+2,z-56),p(x+13,y+2,z-56),p(x+13,y+2,z-29),
                  p(x-13,y+2,z-29),0xfffae4,0xffffff);
        } else for(int a=-1;a<=1;a+=2)
            strip(p(x,y+2,z-8),p(x+48*a,y+2,z-39),p(x+48*a,y+2,z-6),
                  p(x,y+2,z+32),0xeaffff,0xffffff);
    }
    void guardian(float x,float y,float z,int side) {
        const int count=sizeof(guardianMesh)/sizeof(guardianMesh[0]);
        GXBegin(GX_QUADS,GX_VTXFMT0,count);
        for(int i=0;i<count;++i) {
            const BakedPoint& v=guardianMesh[i];
            vertex(x+(v.x*.94f+v.z*.34f*side)*.024f,y+v.y*.024f,
                   z+(v.z*.94f-v.x*.34f*side)*.024f,v.color,1);
        }
        // Three nested flame tongues sway above the stone brazier.
        GXBegin(GX_QUADS,GX_VTXFMT0,12);
        for(int i=-1;i<=1;++i) {
            float u=x+i*22,base=y+171,h=i ? 53 : 95;
            float flicker=(float)sin(time*7+i+side);
            strip(p(u-19,base,z-15),p(u+19,base,z-15),p(u+12,base+h*.5f,z-12),
                  p(u+flicker*12,base+h+flicker*16,z-12),0xfff493,0xff5522);
        }
    }
    void draw() {
        // A physical backup gauge keeps timing playable if layout loading fails.
        if(fallback) {
            GXBegin(GX_QUADS,GX_VTXFMT0,16);
            signal(-191,191,200,250,-20,0x202237,0x483450);
            signal(-174,174,208,242,-24,0xdd3f25,0xff9552);
            signal(target-38,target+38,208,242,-28,0x10c064,0xb7ff78);
            signal(cursor-5,cursor+5,191,257,-32,0xffc621,0xffffff);
        }
        int step=(int)progress;
        float origin=bend(progress),lava=lavaLevel(progress);
        float dawn=progress<66 ? 0 : (progress-66)/34;
        float cool=progress<22 ? 0 : progress<40 ? (progress-22)/18 : 1;
        unsigned rim=tint(0xff532d,0x974784,cool);
        unsigned vault=tint(tint(0x241338,0x122b55,cool),0x90e0ff,dawn);
        const Sector axis={1,0,0};
        // Enclose the whole scene, including the upper edge of low camera shots.
        GXBegin(GX_QUADS,GX_VTXFMT0,16);
        for(int a=-1;a<=1;a+=2) {
            float x=a*1450.f;
            strip(p(x,lava-200,-1700),p(x,lava-200,3000),p(x,1800,3000),p(x,1800,-1700),rim,vault);
        }
        strip(p(-1450,lava-200,3000),p(1450,lava-200,3000),p(1450,1800,3000),p(-1450,1800,3000),
              tint(rim,0xffed82,dawn),vault);
        strip(p(-1450,1800,-1700),p(1450,1800,-1700),p(1450,1800,3000),p(-1450,1800,3000),vault,vault);
        GXBegin(GX_QUADS,GX_VTXFMT0,17*16*4);
        Point prev[17],row[17];
        for(int j=-5;j<=12;++j) {
            float z=(j+step-progress)*260;
            for(int k=0;k<=16;++k)
                row[k]=p((k-8)*190,lava+16*(float)sin(time*2+(j+step)*1.2f+k*1.5f),
                         z+(k%3-1)*67);
            if(j>-5) for(int k=0;k<16;++k)
            {
                for(int t=0;t<4;++t) {
                    Point a=t<2 ? prev[k+t] : row[k+3-t];
                    int heat=(int)((a.y-lava+16)*4);
                    unsigned glow=heat<32 ? tint(0x95253a,0xed3915,heat/32.f) :
                        heat<100 ? tint(0xed3915,0xff9e16,(heat-32)/68.f) :
                        tint(0xff9e16,0xfff38c,(heat-100)/28.f);
                    emit(a,glow);
                }
            }
            for(int k=0;k<=16;++k) prev[k]=row[k];
        }
        // Molten bubbles rise and burst in staggered rings beside the path.
        GXBegin(GX_QUADS,GX_VTXFMT0,8*6*2*4);
        for(int j=0;j<8;++j) {
            float f=time*.86f+j*.37f;
            f-=(int)f;
            float z=(j/2+step-progress)*260-90;
            float x=bend(j/2+step)-origin+((j%2) ? 1 : -1)*(245+j%3*42);
            float r=(25+j%4*6)*(1-f*f),h=lava-9+4*f*(1-f)*(r+8);
            for(int k=0;k<6;++k) {
                static const float dx[]={1,.5f,-.5f,-1,-.5f,.5f,1};
                static const float dz[]={0,.866f,.866f,0,-.866f,-.866f,0};
                float u=dx[k]*r,v=dz[k]*r,a=dx[k+1]*r,b=dz[k+1]*r;
                Point rim=p(x+.72f*u,h-.23f*r,z+.72f*v);
                Point next=p(x+.72f*a,h-.23f*r,z+.72f*b);
                strip(p(x+u,h-r,z+v),p(x+a,h-r,z+b),next,rim,0xff4111,0xffac23);
                strip(rim,next,p(x,h,z),p(x,h,z),0xffac23,0xfffa98);
            }
        }
        for(int i=step-2;i<=step+11;++i) {
            float n=i-progress,z=n*260,y=elevation(i)-elevation(progress),x=bend(i)-origin;
            if(i>=0 && i<=100) pad(i,x,y,z,bend(i+1)-origin);
            if(i>=0 && i<=100 && i%10==0 && z>-230 && z<1950) {
                guardian(x-245,y,z+42,-1);
                guardian(x+245,y,z+42,1);
            }
            if(i==100) {
                for(int a=-1;a<=1;a+=2) {
                    basalt(axis,x+295*a,z+210,-260,62,y+580,false);
                    basalt(axis,x+295*a,z+210,y+318,48,157,true);
                }
                // The summit doorway has a recessed sunlit opening and segmented stone arch.
                GXBegin(GX_QUADS,GX_VTXFMT0,(3+12*3)*4);
                strip(p(x-156,y-30,z+188),p(x+156,y-30,z+188),p(x+156,y+126,z+188),
                      p(x-156,y+126,z+188),0xffa930,0xfffee0);
                for(int a=-1;a<=1;a+=2)
                    strip(p(x+156*a,y-40,z+146),p(x+210*a,y-40,z+146),p(x+210*a,y+126,z+146),
                          p(x+156*a,y+126,z+146),0x8e4640,0xffc044);
                for(int k=0;k<12;++k) {
                    float t=k*.2617994f;
                    float u=(float)cos(t),v=(float)sin(t);
                    float a=u*.965926f-v*.258819f,b=v*.965926f+u*.258819f;
                    float h=y+126,r=k==5||k==6 ? 234 : 210;
                    Point m=p(x+156*u,h+156*v,z+146),n=p(x+156*a,h+156*b,z+146);
                    Point c=p(x+156*u,h+156*v,z+188),d=p(x+156*a,h+156*b,z+188);
                    strip(p(x,h,z+188),p(x,h,z+188),d,c,0xfffee0,0xffdf63);
                    strip(c,d,n,m,0xffcd5e,0xb85d28);
                    strip(m,n,p(x+r*a,h+r*b,z+146),p(x+r*u,h+r*v,z+146),
                          0xfff19b,k%2 ? 0xad573e : 0xf89027);
                }
            }
            for(int a=-1;a<=1;a+=2) {
                if(z < -310) continue;
                int seed=(i*17+a*7+111)%37;
                float terrace=(float)sin(i*.18f);
                float r=895+seed*7-a*origin+146*terrace,top=375+seed*24+155*terrace;
                Sector side={(float)a,0,0};
                bool far=z>825;
                basalt(side,r,a*z,lava-100,212+seed*1.12f,top-lava+100,false,far);
                if(seed%5==0) {
                    waterfall(side,r-254,lava-26,top-lava-12,time+seed,a*z);
                } else if(!far && seed%3==0) {
                    basalt(side,r,a*z,1800,166,-(360+seed*9),false);
                }
                if(seed%2 && z>-260 && z<1950) {
                    float ledge=seed*6-50,rx=465+a*x;
                    basalt(side,rx,a*z,lava-45,106,ledge-lava+45,false,far);
                    basalt(side,rx,a*z,ledge-10,49,155+seed,true,far);
                    if(!far && z<475) basalt(side,rx-42,a*z+29,ledge-14,26,87,true);
                }
                if(far) continue;
                GXBegin(GX_QUADS,GX_VTXFMT0,16);
                for(int j=0;j<4;++j) {
                    float t=time*.48f+seed*.36f+j*.23f;
                    t-=(int)t;
                    float h=lava+7+(245-lava)*t,b=x+a*(230+seed*5+50*t),d=z+j*57,w=4+j;
                    strip(p(b,h-2*w,d),p(b+w,h,d),p(b,h+2*w,d),p(b-w,h,d),0xff5c17,0xfffca5);
                }
            }
        }
    }
};
#endif
