const u32 chrome=0xc3d7ed, rubber=0x34405c, rose=0xff3472, gold=0xffb52c;

struct Ring { f32 y,r; u32 color; };
static const Ring body[]={
    {0,0,rubber},{0,.38f,chrome},{.055f,.47f,rubber},{.12f,.47f,gold},
    {.17f,.49f,0xe62054},{.20f,.50f,rose},{.245f,.50f,0x622649},
    {.315f,.50f,rose},{.36f,.48f,0xff689a},{.43f,.42f,0xff96b9},{.48f,.32f,chrome},
    {.5f,.2f,rubber},{.61f,.2f,gold},{.65f,.18f,chrome},{.66f,.13f,chrome},
    {.72f,.14f,rubber},{.78f,.15f,0x75faff},{.84f,.15f,rubber},
    {1.12f,.15f,gold},{1.16f,.15f,rubber},{1.28f,.13f,rubber},{1.32f,.15f,rubber},{1.39f,.15f,chrome},{1.4f,.085f,chrome},
    {16,.085f,chrome}
};

class Crane : public Solid {
public:
    f32 grip, height;
    Crane():grip(0),height(0) {}
    void geometry() {
        const int sides=20, bands=sizeof(body)/sizeof(body[0])-1;
        f32 cx[sides+1],sz[sides+1],light[sides+1];
        for(int i=0;i<=sides;++i) {
            f32 a=6.2831853f*i/sides;
            cx[i]=(f32)cos(a); sz[i]=(f32)sin(a);
            light[i]=.76f-.14f*cx[i]+.075f*(f32)cos(4*a)+((i==4 || i==12) ? .075f : 0);
        }
        GXBegin(GX_QUADS,GX_VTXFMT0,4*sides*bands);
        for(int b=0;b<bands;++b)
            for(int j=0;j<sides;++j)
                for(int k=0;k<4;++k) {
                    int m=j+(k==1||k==2);
                    const Ring& v=body[b+(k>=2)];
                    vertex(v.r*cx[m],v.y,v.r*sz[m],body[b].y==.245f && j%2==0 ? 0x79ffff : body[b].color,
                           wpx::unit(light[m]+(k>=2?.035f:0)));
                }
        GXEnd();
        // Rotate each solid finger about its hinge, keeping its length fixed.
        f32 angle=.62f*(1-grip),c=(f32)cos(angle),s=(f32)sin(angle);
        const int count=sizeof(fingerMesh)/sizeof(fingerMesh[0]);
        for(int n=0;n<3;++n) {
            f32 a=n*2.0943951f-.94f, x=(f32)cos(a),z=(f32)sin(a);
            GXBegin(GX_QUADS,GX_VTXFMT0,count);
            for(int i=0;i<count;++i) {
                const BakedPoint& v=fingerMesh[i];
                f32 r=.29f+(c*v.x-s*v.y)/4096,side=v.z/4096.f;
                vertex(x*r-z*side,.08f+(s*v.x+c*v.y)/4096,z*r+x*side,v.color,1);
            }
            GXEnd();
        }
    }
};

// Unit sphere strips shared by the puddle, flying drops, shell and eyes.
// Vertex lighting keeps the highlights curved even on the smaller pieces.
class Slime : public Solid {
public:
    f32 time;
    Vec unit[9][13];
    f32 shade[9][13];
    Slime() : time(0) {
        for(int i=0;i<=8;i++) {
            f32 a=(i-4)*.39269908f;
            for(int j=0;j<=12;j++) {
                f32 b=j*.52359878f;
                Vec& v=unit[i][j];
                v.x=(f32)(cos(a)*cos(b));
                v.y=(f32)sin(a);
                v.z=(f32)(cos(a)*sin(b));
                f32 glint=.75f*v.z+.55f*v.y-.36f*v.x;
                shade[i][j]=.69f+.21f*v.y+.15f*v.z-.09f*v.x;
                if(glint>.93f) shade[i][j]=1;
            }
        }
    }
    void ball(f32 x,f32 y,f32 z,f32 w,f32 h,f32 d,u32 color) {
        if(w<=0 || h<=0) return;
        // Highlights and little flying drops share the coarse sphere grid.
        int step=w<.12f && d<.13f ? 2 : 1;
        GXBegin(GX_QUADS,GX_VTXFMT0,step==2 ? 96 : 384);
        for(int i=0;i<8;i+=step) for(int j=0;j<12;j+=step) for(int k=0;k<4;k++) {
            int r=i+step*(k>=2), c=j+step*(k==1 || k==2);
            const Vec& v=unit[r][c];
            vertex(x+w*v.x,y+h*v.y,z+d*v.z,shade[r][c]==1 ? 0xfffee4 : color,shade[r][c]);
        }
        GXEnd();
    }
    void geometry() {
        const u32 lime=0xa2ff3b, mint=0xdfff74;
        if(time<1.92f) {
            // A single harmless-looking drop, then a pause.
            f32 u=wpx::unit((time-.23f)/.48f);
            if(time<.71f)
                ball(.1f,3.2f*(1-u*u)+.08f,0,.105f,.16f,.105f,lime);
            else {
                f32 k=wpx::unit(1-(time-.71f)*2.5f);
                ball(.1f,0,0,.25f*k,.075f*k,.25f*k,lime);
            }
            if(time>1.46f) {
                f32 v=(time-1.46f)/.46f;
                ball(0,4.4f*(1-v*v)+.25f,0,.9f-.18f*v,.73f+.26f*v,.84f,lime);
            }
            return;
        }
        f32 t=time-1.92f, k=wpx::unit(1-t*1.85f);
        f32 wobble=k*k*(f32)cos(t*24);
        ball(0,-.10f,0,.76f+.47f*wobble,.31f-.18f*wobble,.73f+.36f*wobble,lime);
        for(int i=0;i<8;++i) {
            f32 angle=i*.78539816f;
            f32 x=(f32)cos(angle), z=(f32)sin(angle);
            f32 drip=wpx::ease(wpx::unit(t*2-i*.035f))*(i%2?.19f:.08f);
            drip*=.85f+.15f*(float)sin(8*t+i);
            ball(.56f*x,-.13f-drip*.55f,.56f*z,.193f,.121f+drip,.193f,lime);
            f32 u=wpx::unit(t*(1.45f+.12f*(i%3)));
            if(u<1) {
                f32 r=.44f+u*1.56f, size=(1-u)*.16f;
                ball(x*r,u*(3.1f+.45f*(i%3)-5*u),z*r,size,size*1.3f,size,mint);
            }
        }
        if(t<.33f) return;
        // A tiny stowaway emerges, bobs, then blinks at the camera.
        f32 up=wpx::pop(wpx::unit((t-.33f)*3));
        f32 y=.15f+.035f*(f32)sin(t*11);
        ball(-.14f,y+.29f*up,0,.35f*up,.35f*up,.32f*up,0xb67aff);
        const int count=sizeof(snailMesh)/sizeof(snailMesh[0]);
        GXBegin(GX_QUADS,GX_VTXFMT0,count);
        for(int i=0;i<count;++i) {
            const BakedPoint& v=snailMesh[i];
            vertex(v.x/4096.f,y+v.y*up/4096,v.z*up/4096,v.color,1);
        }
        GXEnd();
        ball(.09f,y,.19f,.47f*up,.14f*up,.24f*up,mint);
        ball(.31f,y+.21f*up,.2f,.23f*up,.24f*up,.22f*up,mint);
        f32 blink=(t>1.00f && t<1.11f)?.12f:1;
        f32 glance=.034f*(2*wpx::ease(wpx::unit((t-1.08f)*5))-1);
        for(int i=-1;i<=1;i+=2) {
            f32 x=.31f+i*.113f;
            ball(x,y+.47f*up,.22f,.034f*up,.17f*up,.034f*up,mint);
            ball(x,y+.61f*up,.22f,.112f*up,.122f*up*blink,.11f*up,0xffffff);
            ball(x+glance,y+.61f*up,.31f,.058f*up,.077f*up*blink,.04f*up,0x272343);
            ball(x+glance-.017f,y+(.61f+.032f*blink)*up,.347f,.019f*up,.02f*up*blink,.014f*up,0xffffff);
            ball(.31f+.132f*i,y+.215f*up,.379f,.044f*up,.021f*up,.015f*up,0xff849e);
        }
    }
};
