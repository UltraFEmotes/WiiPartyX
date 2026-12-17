// Desktop check of the actual GX mesh. Writes uncompressed 24-bit BMP.
#include <cmath>
#include <cstdio>
#include <cassert>
#include <cstdlib>
#include <algorithm>
#include <cstring>
using namespace std;
#ifdef CAVERN_TEST
const int W=160,H=90;
#else
const int W=960,H=540;
#endif
struct V { float x,y,z,r,g,b,alpha; };
V q[4];
int left, total;
float depth[H][W];
unsigned char pixels[H][W][3];
float eyeX,eyeY,eyeZ,az,tilt;
int centers;
float modelX,modelY,modelScale;
bool translucent=false;
float opacity=1;
void weatherBlend() { translucent=true; }
void weatherAlpha(unsigned a) {assert(a<=255); opacity=a/255.f;}
void tri(V a,V b,V c) {
    if(min({a.z,b.z,c.z})<5) return;
    float den=(b.y-c.y)*(a.x-c.x)+(c.x-b.x)*(a.y-c.y);
    if(fabs(den)<.001) return;
    int x1=max(0,(int)min({a.x,b.x,c.x})),x2=min(W-1,(int)max({a.x,b.x,c.x}));
    int y1=max(0,(int)min({a.y,b.y,c.y})),y2=min(H-1,(int)max({a.y,b.y,c.y}));
    for(int y=y1;y<=y2;++y) for(int x=x1;x<=x2;++x) {
        float u=((b.y-c.y)*(x-c.x)+(c.x-b.x)*(y-c.y))/den;
        float v=((c.y-a.y)*(x-c.x)+(a.x-c.x)*(y-c.y))/den,w=1-u-v;
        if(min({u,v,w})<-.00001) continue;
        u/=a.z; v/=b.z; w/=c.z;
        float z=u+v+w;
        if(z<=depth[y][x]) continue;
        if(!translucent) depth[y][x]=z;
        float opacity=(a.alpha*u+b.alpha*v+c.alpha*w)/z;
        auto p=pixels[y][x];
        p[2]=p[2]*(1-opacity)+opacity*(a.r*u+b.r*v+c.r*w)/z;
        p[1]=p[1]*(1-opacity)+opacity*(a.g*u+b.g*v+c.g*w)/z;
        p[0]=p[0]*(1-opacity)+opacity*(a.b*u+b.b*v+c.b*w)/z;
    }
}
enum {GX_QUADS,GX_VTXFMT0};
void GXBegin(int,int,int n) { assert(!left && n%4==0); left=n; }
void vertex(float x,float y,float z,unsigned rgb,float k) {
    assert(left>0 && isfinite(x+y+z+k));
    assert(k>=0 && k<=1);
    if(x==0 && y==0 && z==0) ++centers;
    if(modelScale) {
        x=modelX-x*modelScale;
        y=modelY+y*modelScale;
        z=-z*modelScale;
    }
    x-=eyeX; y-=eyeY; z-=eyeZ;
    float along=x*sin(az)+z*cos(az),d=along*cos(tilt)-y*sin(tilt);
    float zoom=(W*.75f)/max(1.f,d);
    q[total++%4]={W*.5f+(z*sin(az)-x*cos(az))*zoom,
        H*.5f-(y*cos(tilt)+along*sin(tilt))*zoom,d,
        (rgb>>16)*k,((rgb>>8)&255)*k,(rgb&255)*k,opacity};
    if(--left%4==0){tri(q[0],q[1],q[2]);tri(q[0],q[2],q[3]);}
}
#include "../../mod/include/x_cavern.hpp"
enum XWeather { SUNNY, RAIN, STORM, TAILWIND, FOG, METEORS, RAINBOW };
#include "../../mod/include/x_forecast.hpp"
void weather(int mode,float time,float strength=1,float yaw=.18783f) {
    ForecastMesh mesh;
    mesh.strength=strength;
    mesh.mode=mode;mesh.time=time;
    eyeX=eyeY=eyeZ=az=0;
    mesh.orient();
    mesh.windX=cos(yaw); mesh.windZ=sin(yaw);
    mesh.worldX=-215; mesh.worldY=54;
    mesh.orient();
    auto sun=mesh.distant(.32f,.12f,1);
    assert(fabs(sun.x*mesh.windX+sun.z*mesh.windZ-.32f)<.0001f);
    assert(fabs(sun.z*mesh.windX-sun.x*mesh.windZ-1)<.0001f);
    assert(fabs(mesh.shiftX*mesh.windX+mesh.shiftZ*mesh.windZ-215)<.001f);
    // Identical weather sample after a pan and zoom, modulo the tile.
    for(float scale : {400.f,750.f,1800.f}) {
        mesh.range=scale;
        mesh.orient();
        auto sample=mesh.field(.12f,.14f,2200);
        float wx=sample.x*mesh.windX+sample.z*mesh.windZ+mesh.worldX;
        float wz=sample.z*mesh.windX-sample.x*mesh.windZ+mesh.worldZ;
        assert(fabs(remainder(wx-2200*(.12f-.5f),2200.f))<.002f);
        assert(fabs(remainder(wz-2200*(.14f-.5f),2200.f))<.002f);
    }
    mesh.range=750;
    tilt=-.105f;
    memset(depth,0,sizeof(depth));
    total=0;
    mesh.draw();
    translucent=false;opacity=1;
    assert(!left && total>500 && total<8500);
    eyeX=eyeY=eyeZ=tilt=az=0;
}
typedef float f32;
typedef unsigned u32;
struct Vec { float x,y,z; };
struct Solid {};
namespace wpx {
    float unit(float n) { return clamp(n,0.f,1.f); }
    float ease(float t) {return t*t*(3-2*t);}
    float pop(float t) {float d=t-1;return 1+d*d*(2.5f*d+1.5f);}
}
void GXEnd() {assert(!left);}
#include "../../mod/include/x_figures.hpp"
void figures(float grip,float time,float yaw=0) {
    memset(depth,0,sizeof(depth));
    total=0;
    for(int i=0;i<H;++i) for(auto& p:pixels[i]) {
        p[0]=248; p[1]=213+38*i/H; p[2]=154+80*i/H;
    }
    eyeZ=-940*cos(yaw); eyeX=-940*sin(yaw); az=yaw;
    modelX=-300;
    modelScale=228;
    modelY=-20;
    Crane claw;
    claw.grip=grip;
    claw.geometry();
    modelX=310;
    modelY=-58;
    modelScale=275;
    Slime slime;
    slime.time=time;
    slime.geometry();
    assert(!left && total>1000 && total<18000);
}
void render(CavernMesh& mesh,float distance,float pitch) {
    total=centers=0;
    tilt=pitch;
    eyeY=80+distance*tan(tilt);
    eyeZ=-distance;
    memset(depth,0,sizeof(depth));
    mesh.draw();
    assert(!left && total>0 && total<12000);
    assert(depth[H/2][W/2]<cos(tilt)/distance);
}
int main(int argc,char** argv) {
    assert(argc>1);
    CavernMesh mesh;
    mesh.time=1.3f;
    if(!strcmp(argv[1],"--check")){
        int peak=0;
        for(int i=0;i<=200;++i) for(int j=0;j<3;++j) {
            mesh.progress=i*.5f;
            render(mesh,510+j*210,.24f+j*.21f);
            if(i%2==0) assert(centers==4);
            peak=max(peak,total);
        }
        for(int i=0;i<7;++i) for(int j=0;j<6;++j) {
            weather(i,.38f*j,j/5.f);
            weather(i,.38f*j);
            weather(i,.38f*j,1,j*1.0472f);
        }
        for(int i=0;i<=24;++i) for(int j=-1;j<=1;++j)
            figures(i/24.f,i*.14f,j*.44f);
        printf("75 figure views, 126 sky samples, 603 climb views, peak cave %d vertices\n",peak);
        return 0;
    }
    mesh.progress=argc>2 ? atof(argv[2]) : 0;
    if(argc>2 && !strcmp(argv[2],"figures"))
        figures(argc>3 ? atof(argv[3]) : .5f,argc>4 ? atof(argv[4]) : 2.76f,argc>5 ? atof(argv[5]) : 0);
    else if(argc>3 && !strcmp(argv[2],"sky"))
        weather(atoi(argv[3]),argc>4 ? atof(argv[4]) : 1.14f,argc>5 ? atof(argv[5]) : 1);
    else render(mesh,argc>3 ? atof(argv[3]) : 720,argc>4 ? atof(argv[4]) : .39f);
    FILE* f=nullptr;
#ifdef _WIN32
    fopen_s(&f,argv[1],"wb");
#else
    f=fopen(argv[1],"wb");
#endif
    assert(f);
    int header[]={54+sizeof(pixels),0,54,40,W,-H,24*65536+1,0,0,0,0,0,0};
    fwrite("BM",1,2,f);
    fwrite(header,1,sizeof(header),f);
    fwrite(pixels,1,sizeof(pixels),f);
    fclose(f);
    printf("%d vertices\n",total);
}
