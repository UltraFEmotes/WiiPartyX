// Board-space crane. Geometry is local to the hub and uses the board's depth buffer.
#include "types.h"
#include <math.h>
#include <vector>
#include <rvl/GX.h>
#include <nw4r/g3d/g3d_scnobj.h>
#include <nw4r/g3d/g3d_state.h>
#include <nw4r/g3d/g3d_scnroot.h>
#include "wp/RenderManager.hpp"
#include "wp/DrawObject.hpp"
#include "wp/Camera.hpp"
#include "wp/NdFade.hpp"
#include "wp/mr001/Island.hpp"
#include "wp/mr001/IslandMap.hpp"
#include "wp/mr001/SpaceManager.hpp"
#include "wp/mod/ui.h"
#include "x_ui.hpp"
#include "x_market.hpp"
#include "wp/mr001/PlayerManager.hpp"

namespace {
static u8 opacity=255;
void weatherAlpha(unsigned alpha) { opacity=(u8)alpha; }
void weatherBlend() {
    GXSetZMode(GX_TRUE,GX_LEQUAL,GX_FALSE);
    GXSetBlendMode(GX_BM_BLEND,GX_BL_SRCALPHA,GX_BL_INVSRCALPHA,GX_LO_COPY);
}
void vertex(f32 x,f32 y,f32 z,u32 rgb,f32 light) {
    GXPosition3f32(x,y,z);
    GXColor4u8((u8)(((rgb>>16)&255)*light),(u8)(((rgb>>8)&255)*light),(u8)((rgb&255)*light),opacity);
}

class Solid : public DrawObject {
public:
    virtual void geometry() = 0;
    Solid(bool transparent=false):DrawObject(DrawObjectArg(),!transparent,transparent) {
        setVisible(false);
        setCulling(false);
    }
    void draw(DrawObjectArg, int) {
        nw4r::math::MTX34 view;
        if (!getProcMtx(&view,nw4r::g3d::ScnObj::MTX_VIEW)) return;
        resetTevState();
        GXLoadPosMtxImm((const f32 (*)[4])&view,GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS,GX_DIRECT);
        GXSetVtxDesc(GX_VA_CLR0,GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0,GX_VA_POS,GX_POS_XYZ,GX_F32,0);
        GXSetVtxAttrFmt(GX_VTXFMT0,GX_VA_CLR0,GX_CLR_RGBA,GX_RGBA8,0);
        GXSetNumChans(1);
        GXSetChanCtrl(GX_COLOR0A0,GX_FALSE,GX_SRC_REG,GX_SRC_VTX,GX_LIGHT_NULL,GX_DF_NONE,GX_AF_NONE);
        GXSetNumTexGens(0);
        GXSetNumTevStages(1);
        GXSetTevOrder(GX_TEVSTAGE0,GX_TEXCOORD_NULL,GX_TEXMAP_NULL,GX_COLOR0A0);
        GXSetTevOp(GX_TEVSTAGE0,GX_PASSCLR);
        GXSetCullMode(GX_CULL_NONE);
        GXSetZMode(GX_TRUE,GX_LEQUAL,GX_TRUE);
        GXSetBlendMode(GX_BM_NONE,GX_BL_ONE,GX_BL_ZERO,GX_LO_COPY);
        GXSetAlphaCompare(GX_ALWAYS,0,GX_AOP_AND,GX_ALWAYS,0);
        GXSetColorUpdate(GX_TRUE);
        geometry();
        opacity=255;
        nw4r::g3d::G3DState::Invalidate();
    }
};
#include "x_cavern.hpp"
#include "x_forecast.hpp"
class Forecast : public Solid {
public:
    ForecastMesh scene;
    float reveal;
    Forecast():Solid(true),reveal(1) {}
    void geometry() {
        if(reveal<1) {
            weatherBlend();
            weatherAlpha((unsigned)(255*reveal));
        }
        scene.draw();
    }
};
static Forecast* forecast;
static Camera* forecastCamera;
static float panorama;
static Player* savedFollow;
static Space* savedSpace;
static bool indoors;
static cs::Model* skyModel;
static nw4r::g3d::ScnRoot* sceneRoot;
static nw4r::g3d::FogData originalFog;
static bool fogSaved;
static nw4r::g3d::AmbLightObj originalLight[4];
static int lightCount;
static void restoreBoard() {
    if(forecast) forecast->setVisible(false);
    if(skyModel) skyModel->setVisible(true);
    skyModel=0;
    if(sceneRoot && RenderManager::getScnRoot()==sceneRoot) {
        nw4r::g3d::Fog fog=sceneRoot->GetFog(0);
        if(fogSaved && fog.IsValid()) fog.ref()=originalFog;
        nw4r::g3d::LightSetting& lights=sceneRoot->GetLightSetting();
        nw4r::g3d::AmbLightObj* amb=lights.GetAmbLightObjArray();
        if(amb) for(int i=0;i<lightCount && i<(int)lights.GetNumLightObj();++i)
            amb[i]=originalLight[i];
    }
    sceneRoot=0;
    fogSaved=false;
    lightCount=0;
}
static void atmosphere(const ForecastMesh& m,float nearZ,float farZ) {
    nw4r::g3d::ScnRoot* root=RenderManager::getScnRoot();
    if(!root) return;
    nw4r::g3d::Fog fog=root->GetFog(0);
    nw4r::g3d::LightSetting& lights=root->GetLightSetting();
    nw4r::g3d::AmbLightObj* amb=lights.GetAmbLightObjArray();
    if(root!=sceneRoot) {
        sceneRoot=root;
        fogSaved=fog.IsValid();
        if(fogSaved) originalFog=fog.ref();
        lightCount=amb ? (int)lights.GetNumLightObj() : 0;
        if(lightCount>4) lightCount=4;
        for(int i=0;i<lightCount;++i) originalLight[i]=amb[i];
    }
    const float exposure[]={1.05f,.78f,.54f,1,.95f,.68f,1.06f};
    float k=wpx::mix(1,exposure[m.mode]+.58f*m.flash(),m.strength);
    if(amb) for(int i=0;i<lightCount && i<(int)lights.GetNumLightObj();++i) {
        const nw4r::g3d::AmbLightObj& base=originalLight[i];
        amb[i].r=(u8)wpx::clamp(base.r*k*(m.mode==METEORS ? 1+.32f*m.strength : 1),0,255);
        amb[i].g=(u8)wpx::clamp(base.g*k,0,255);
        amb[i].b=(u8)wpx::clamp(base.b*k*(m.mode==STORM || m.mode==RAIN ? 1+.25f*m.strength : 1),0,255);
    }
    // Slot 0 is shared with the independent dice camera. A distance ramp
    // fitted to the board turns those cubes into solid horizon colour.
    // Keep the stock settings in play. Fog uses world mist even during
    // the establishing shot so the far mountain keeps its silhouette.
    if(fogSaved && fog.IsValid() && (m.mode==FOG || panorama<=0)) {
        fog.ref()=originalFog;
    } else if(fogSaved && fog.IsValid() && nearZ>0 && farZ>nearZ) {
        const float distance[]={12,5.1f,4.5f,10,3.55f,6.5f,10};
        unsigned c=m.horizon();
        GXColor color={(u8)(c>>16),(u8)(c>>8),(u8)c,255};
        fog.SetFogType(GX_FOG_PERSP_LIN);
        fog.SetNearFar(nearZ,farZ);
        // Preserve the players and nearby tiles. The establishing shot sees
        // much further across the island than a regular movement camera.
        float view=m.range*(1+1.1f*panorama);
        fog.SetZ(view*1.08f,view*wpx::mix(12,distance[m.mode],m.strength));
        fog.SetFogColor(color);
    }
}
class DeepCave : public Solid {
public:
    CavernMesh mesh;
    void geometry() { mesh.draw(); }
};
static DeepCave* cave;
static bool inDeep;
static Player* climber;
static cs::Model* hidden[7];
static float heading;
void conceal(int index,cs::Model* model) {
    if(model && model->isVisible()) {
        hidden[index]=model;
        model->setVisible(false);
    }
}
static bool meter;
static wpx::Counter remaining;
static wpx::Pane *gate,*pin,*safe,*hint,*retry,*win,*depthBg;

#include "x_figures.hpp"

}

void xWeatherCave(bool inside) {
    indoors=inside;
    if(inside) restoreBoard();
}

void xWeatherAnimate(Island* island) {
    if(!forecast || forecast->reveal<=0) return;
    if(indoors || inDeep || !island->mCameras.size() || !island->boardCamera()) {
        restoreBoard();
        return;
    }
    Camera* cam=island->boardCamera();
    Vec eye,at;
    cam->getPos(&eye);
    cam->getLookAt(&at);
    float x=at.x-eye.x,z=at.z-eye.z,h=at.y-eye.y;
    float flat=(float)sqrt(x*x+z*z);
    ForecastMesh& m=forecast->scene;
    m.time+=wpx::tick();
    if(m.time>260) m.time-=260;
    m.range=wpx::clamp((float)sqrt(flat*flat+h*h),350,2600);
    m.ground=h;
    m.worldX=eye.x;
    m.worldY=eye.y;
    m.worldZ=eye.z;
    float nearZ=0,farZ=0;
    cam->getNearFar(&nearZ,&farZ);
    m.reach=farZ>500 ? farZ*.91f : 4300;
    if(flat>1) {
        m.windX=z/flat;
        m.windZ=x/flat;
        forecast->setRotY((float)atan2(x,z)*57.29578f);
    }
    forecast->setPos(eye.x,eye.y,eye.z);
    IslandMap* map=island->mIslandMap;
    if(map && map->mModels.size()>IslandMap::MODEL_ERUPTION_SKY) {
        cs::Model* eruption=map->mModels[IslandMap::MODEL_ERUPTION_SKY];
        if(eruption && eruption->isVisible()) {
            restoreBoard();
            return;
        }
        cs::Model* stock=map->mModels[IslandMap::MODEL_SKY];
        if(forecast->reveal>=1 && stock && stock->isVisible()) {
            skyModel=stock;
            stock->setVisible(false);
        }
    }
    atmosphere(m,nearZ,farZ);
    forecast->setVisible(true);
}

// Only called from the yielding turn-start hook. Keep the normal sky for
// the tilt up, then let the new conditions develop in the same shot.
static void skyPause(float seconds) {
    for(float t=0;t<seconds;t+=wpx::tick()) NdProcess::sleepV();
}

void xWeatherResume(Island* island,Player* player,int mode) {
    if(forecast) restoreBoard();
    if(!forecast) forecast=new Forecast;
    if(!forecast) return;
    forecast->reveal=1;
    ForecastMesh& m=forecast->scene;
    m.mode=mode;
    m.anchored=false;
    m.time=0;
    m.strength=1;
    forecast->setLayerMask(player->model().getLayerMask());
    forecast->setScale(1.f);
}
void xWeatherStart(Island* island,Player* player,int mode) {
    xWeatherResume(island,player,mode);
    if(!forecast) return;
    ForecastMesh& m=forecast->scene;
    IslandMap* map=island->mIslandMap;
    if(indoors || inDeep || !island->mCameras.size() || !island->boardCamera()) return;
    if(map && map->mModels.size()>IslandMap::MODEL_ERUPTION_SKY) {
        cs::Model* eruption=map->mModels[IslandMap::MODEL_ERUPTION_SKY];
        if(eruption && eruption->isVisible()) return;
    }
    Camera* cam=island->boardCamera();
    Vec eye,at,up={0,1,0};
    cam->getPos(&eye);
    cam->getLookAt(&at);
    float dx=at.x-eye.x,dz=at.z-eye.z;
    float span=(float)sqrt(dx*dx+dz*dz);
    if(span<1) {
        xWeatherAnimate(island);
        return;
    }
    panorama=1;
    forecastCamera=cam;
    savedFollow=island->mCameraPlayer;
    savedSpace=island->mCameraSpace;
    island->mCameraPlayer=0;
    island->mCameraSpace=0;
    // The turn counter is not initialized until the roll. Leave it alone.
    cam->pushPose();
    eye.y+=span*.28f;
    at.y=eye.y+span*.035f;
    cam->moveLookAt(&eye,&at,&up,.85f);
    // Suppress the weather tick while the stock sky is still on screen.
    forecast->reveal=0;
    m.strength=0;
    skyPause(1.15f);
    // Truck to the side while turning across the approaching weather.
    m.anchorX=eye.x; m.anchorY=eye.y; m.anchorZ=eye.z;
    m.headingX=dz/span; m.headingZ=dx/span;
    m.anchored=true;
    eye.x-=dz*.29f; eye.z+=dx*.29f;
    at.x-=dz*.10f; at.z+=dx*.10f;
    at.y+=span*.072f;
    cam->moveLookAt(&eye,&at,&up,2.22f);
    for(float t=0;t<.32f;t+=wpx::tick()) {
        forecast->reveal=wpx::ease(t/.32f);
        NdProcess::sleepV();
    }
    forecast->reveal=1;
    m.time=0;
    for(float t=0;t<1.9f;t+=wpx::tick()) {
        m.strength=wpx::ease(t/1.9f);
        NdProcess::sleepV();
    }
    m.strength=1;
    xWeatherAnimate(island);
}

void xWeatherReturn(Island* island) {
    if(!forecastCamera) return;
    forecastCamera->popPose(.76f);
    for(float t=0;t<.78f;t+=wpx::tick()) {
        panorama=1-wpx::ease(t/.78f);
        NdProcess::sleepV();
    }
    panorama=0;
    forecastCamera->snapToGoal();
    island->mCameraPlayer=savedFollow;
    island->mCameraSpace=savedSpace;
    forecastCamera=0;
}

void xCavernCloseMeter() {
    if (meter) wpx::close();
    meter=false;
}
void xCavernHide() {
    if (inDeep && cave) cave->setVisible(false);
    for(int i=0;i<7;++i) {
        if(hidden[i]) hidden[i]->setVisible(true);
        hidden[i]=0;
    }
    climber=0;
    inDeep=false;
    xCavernCloseMeter();
}
void xCavernDestroy() {
    forecastCamera=0;
    panorama=0;
    // The map's models may already have been freed at island teardown.
    skyModel=0;
    restoreBoard();
    indoors=false;
    delete forecast;
    forecast=0;
    for(int i=0;i<7;++i) hidden[i]=0;
    climber=0;
    inDeep=meter=false;
    delete cave;
    cave=0;
}
void xCavernTick(Island* island) {
    if (!inDeep || !cave) return;
    if (!island->mCameras.size() || !island->boardCamera()) {
        cave->setVisible(false);
        return;
    }
    Vec eye,at;
    island->boardCamera()->getPos(&eye);
    // The SceneObject override getLookAtPos reports the eye on PAL.
    island->boardCamera()->getLookAt(&at);
    Vec feet;
    climber->model().getPos(&feet);
    cave->setPos(feet.x,feet.y,feet.z);
    if(at.x!=eye.x || at.z!=eye.z)
        heading=(float)atan2(at.x-eye.x,at.z-eye.z)*57.29578f;
    cave->setRotY(heading);
    IslandMap* map=island->mIslandMap;
    if(map && map->mModels.size()>IslandMap::MODEL_ESCAPE_LIGHT) {
        conceal(0,map->mModels[IslandMap::MODEL_CAVE]);
        conceal(1,map->mModels[IslandMap::MODEL_ESCAPE_LIGHT]);
    }
    if(island->mSpaceManager) conceal(2,island->mSpaceManager->mCaveSpaceModel);
    PlayerManager* pm=island->mPlayerManager;
    if(pm && pm->mPlayers.size()==4) {
        for(int i=0;i<4;++i) {
            Player* other=pm->mPlayers[i];
            if(other && other!=climber) conceal(3+i,&other->model());
        }
    }
    cave->mesh.time+=wpx::tick();
    cave->setVisible(true);
}
void xCavernProgress(f32 progress,bool running) {
    if(!inDeep || !cave) return;
    cave->mesh.progress=progress;
    if(running) {
        float dx=CavernMesh::bend(progress+.5f)-CavernMesh::bend(progress-.5f);
        climber->model().setRotY(heading+(float)atan2(dx,260)*57.29578f);
    }
}
void xCavernShow(Island* island, Player* player, int depth) {
    if (!cave) cave=new DeepCave;
    if (!cave) return;
    climber=player;
    cave->mesh.fallback=0;
    cave->mesh.progress=depth==255 ? 100 : 100-depth;
    cave->setLayerMask(player->model().getLayerMask());
    cave->setScale(1.0f);
    inDeep=true;
    xCavernTick(island);
}
void xGateHud(int state,float cursor,float target) {
    if(cave) {
        cave->mesh.fallback=meter ? 0 : state;
        cave->mesh.cursor=cursor;
        cave->mesh.target=target;
    }
    if(!meter) return;
    gate->SetVisible(state!=0);
    depthBg->SetVisible(!state);
    remaining.root->SetVisible(!state);
    if(!state) return;
    hint->SetVisible(state==1);
    retry->SetVisible(state==2);
    win->SetVisible(state==3);
    wpx::pos(pin,cursor,-12);
    wpx::pos(safe,target,-19);
}
void xCavernMeter(int depth) {
    if (!inDeep) return;
    if (!meter) {
        if (!wpx::open(wpx::X_PANEL_DEPTH)) return;
        wpx::Pane* panel=wpx::pane("Depth");
        remaining.bind("climb");
        gate=wpx::pane("Gate");
        pin=wpx::pane("gateHand");
        safe=wpx::pane("gateSafe");
        hint=wpx::pane("gateGo");
        retry=wpx::pane("gateMiss");
        win=wpx::pane("gateOK");
        depthBg=wpx::pane("depthBg");
        if (!wpx::complete()) return;
        wpx::size(panel,wpx::aspect(),1);
        wpx::pos(gate,186/wpx::aspect(),-29);
        meter=true;
        xGateHud(0,0,0);
    }
    remaining.show(depth==255 ? 0 : depth);
}

void* xCraneStart(Player* player) {
    Crane* crane=new Crane;
    if(crane) crane->setLayerMask(player->model().getLayerMask());
    return crane;
}
void xCranePose(void* handle, Player* player, f32 lift, f32 grip, f32 yaw) {
    Crane* crane=(Crane*)handle;
    if(!crane) return;
    cs::Model& m=player->model();
    Vec head,feet;
    m.getPos(&feet);
    if(!m.isVisible() || !m.getScnMdl() || player->mHeadJoint<=0 || !m.getJointPos(player->mHeadJoint,&head)) {
        crane->setVisible(false);
        return;
    }
    f32 h=head.y-feet.y;
    if(crane->height>0) h=crane->height;
    if(h<=0) {crane->setVisible(false);return;}
    crane->height=h;
    crane->grip=grip;
    crane->setScale(h*.92f);
    crane->setPos(head.x,head.y+h*(1.05f+lift),head.z);
    crane->setRotY(yaw);
    crane->setVisible(true);
}
void xCraneEnd(void* handle) { delete (Crane*)handle; }

// The dodge is a temporary body animation. The board position never changes
// until the fade covers the move to Start.
void xEscape(void* handle, Island* island, Player* player) {
    Crane* claw=(Crane*)handle;
    cs::Model& model=player->model();
    Vec origin,rotation;
    model.getPos(&origin);
    model.getRot(&rotation);
    xCranePose(handle,player,6,0,0);
    if(!claw || !claw->height || !island->mCameras.size() || !island->boardCamera()) return;
    const f32 h=claw->height;
    Vec eye,at;
    island->boardCamera()->getPos(&eye);
    island->boardCamera()->getLookAt(&at);
    f32 dx=eye.z-at.z, dz=at.x-eye.x;
    f32 len=(f32)sqrt(dx*dx+dz*dz);
    if(len<.001f) {dx=1; dz=0;}
    else {dx/=len; dz/=len;}
    f32 heading=(f32)atan2(dx,dz)*57.29578f;
    model.changeMotion(Player::MOTION_SURPRISED,0,.08f,false,false);
    int beat=0;
    for(f32 t=0;t<3.25f;t+=wpx::tick()) {
        if(beat==0 && t>=.55f) {
            model.changeMotion(Player::MOTION_FLEE,0,.06f,true,false);
            model.setMotionRate(1.65f);
            ++beat;
        } else if(beat==1 && t>=1.33f) {
            model.setMotionRate(1);
            model.changeMotion(Player::MOTION_CHEER,0,.09f,false,false);
            ++beat;
        } else if(beat==2 && t>=2.02f) {
            model.changeMotion(Player::MOTION_SURPRISED,0,.04f,false,false);
            ++beat;
        } else if(beat==3 && t>=2.28f) {
            model.changeMotion(Player::MOTION_STRUGGLE,0,.04f,true,false);
            ++beat;
        }
        f32 dash=wpx::ease(wpx::unit((t-.58f)/.61f));
        f32 pull=wpx::ease(wpx::unit((t-2.45f)/.66f));
        // Overshoot, skid to a stop, then spring back as the claw tugs.
        f32 skid=wpx::unit((t-1.04f)/.34f);
        f32 offset=h*(1.85f*(dash-pull)+.19f*(float)sin(skid*3.14159f));
        f32 hop=t>2.45f && t<3.11f ? .42f*h*(f32)sin(4.76f*(t-2.45f)) : 0;
        model.setPos(origin.x+dx*offset,origin.y+hop,origin.z+dz*offset);
        model.setRotY(beat==1 ? heading : rotation.y);
        if(t<2.02f) {
            // Miss by a whole body length. Pause closed, then sneak over.
            f32 drop=wpx::ease(wpx::unit((t-.14f)/.86f));
            f32 rise=wpx::ease(wpx::unit((t-1.31f)/.42f));
            f32 chase=wpx::ease(wpx::unit((t-1.49f)/.53f));
            f32 reach=1.85f*h*chase;
            claw->setPos(origin.x+dx*reach,origin.y+h*(2.05f+5*(1-drop)+1.36f*rise),origin.z+dz*reach);
            claw->grip=wpx::unit((t-.99f)/.11f)*(1-rise);
            claw->setRotY(25*(1-drop)-20*rise);
        } else {
            f32 lift=1.36f*(1-wpx::ease(wpx::unit((t-2.02f)/.20f)));
            xCranePose(handle,player,lift,wpx::ease(wpx::unit((t-2.19f)/.13f)),
                       -20*wpx::unit(1-(t-2.02f)*4)+(f32)sin(t*19)*5);
        }
        NdProcess::sleepV();
    }
    model.setPos(origin);
    model.setRot(rotation);
    model.setMotionRate(1);
}

// Translation is visual only. Always restore the body before board placement.
void xCraneCarry(void* handle, Player* player, bool departing) {
    Crane* crane = (Crane*)handle;
    cs::Model& model = player->model();
    Vec base;
    model.getPos(&base);
    const f32 height = crane ? crane->height : 0;
    if (!departing) {
        model.setPos(base.x, base.y + height*2.1f, base.z);
        xCranePose(handle, player, 0, 1, 0);
        NdProcess::sleepV();
    }
    bool fading = false;
    const f32 duration = departing ? 0.52f : 0.46f;
    for (f32 t = 0; t < duration; t += wpx::tick()) {
        if (departing && !fading && t >= 0.26f) {
            NdFade::fadeOutBlack(false, 0.19f);
            fading = true;
        }
        f32 u = t / duration;
        f32 lift = 2.1f * (departing ? u*u : 1-u*u);
        model.setPos(base.x, base.y + height*lift, base.z);
        xCranePose(handle, player, 0, 1, 6*(f32)sin(u*6.28f));
        NdProcess::sleepV();
    }
    if (departing && !fading) NdFade::fadeOutBlack(true, 0.1f);
    model.setPos(base);
}
void xSlimeGag(Player* victim, Camera* cam) {
    cs::Model& model=victim->model();
    Vec base,head,eye,rot;
    model.getPos(&base);
    model.getRot(&rot);
    cam->getPos(&eye);
    f32 h=0;
    if(model.getScnMdl() && victim->mHeadJoint>0 && model.getJointPos(victim->mHeadJoint,&head))
        h=head.y-base.y;
    if(h<=0) return;
    f32 yaw=(f32)atan2(eye.x-base.x,eye.z-base.z)*57.29578f;
    model.setRotY(yaw);
    // Aim at the victim even when several bodies share one board space.
    Vec up={0,1,0};
    float dx=eye.x-base.x,dz=eye.z-base.z;
    float flat=(float)sqrt(dx*dx+dz*dz);
    if(flat<1) { dx=0; dz=1; } else { dx/=flat; dz/=flat; }
    Slime* goo=new Slime;
    if(goo) {
        goo->setLayerMask(model.getLayerMask());
        goo->setRotY(yaw);
    }
    int beat=0;
    for(f32 t=0;t<4.05f;t+=wpx::tick()) {
        if(!beat) {
            model.changeMotion(Player::MOTION_NERVOUS,0,.12f,true,false);
            beat++;
        } else if(beat==1 && t>=.71f) {
            model.changeMotion(Player::MOTION_SURPRISED,0,.04f,false,false);
            beat++;
        } else if(beat==2 && t>=1.21f) {
            model.changeMotion(Player::MOTION_JOY,0,.08f,false,false);
            beat++;
        } else if(beat==3 && t>=1.92f) {
            model.changeMotion(Player::MOTION_COWER,0,.04f,false,false);
            beat++;
        } else if(beat==4 && t>=2.4f) {
            model.changeMotion(Player::MOTION_DIZZY,0,.14f,true,false);
            beat++;
        }
        f32 punch=wpx::ease(wpx::unit((t-1.78f)/.30f));
        f32 recoil=wpx::unit(1-(t-1.92f)/.32f);
        f32 jolt=t<1.92f ? 0 : .12f*recoil*(f32)sin((t-1.92f)*35);
        f32 range=h*(6.35f-.87f*punch);
        Vec shot={base.x+dx*range,base.y+h*(3.22f+jolt),base.z+dz*range};
        Vec aim={base.x,base.y+h*(1.41f+.14f*punch),base.z};
        cam->setLookAtPose(&shot,&aim,&up);
        cam->snapToGoal();
        if(goo && model.getJointPos(victim->mHeadJoint,&head)) {
            goo->time=t;
            goo->setPos(head.x,head.y+.95f*h,head.z);
            goo->setScale(h*(1-wpx::ease(wpx::unit((t-3.68f)/.4f))));
            goo->setVisible(true);
        }
        NdProcess::sleepV();
    }
    delete goo;
    model.setRot(rot);
    model.changeMotion(Player::MOTION_IDLE,0,.18f,true,false);
}

