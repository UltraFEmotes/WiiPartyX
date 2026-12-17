// Token pickups use the current board camera every frame. All effects are
// children of Reward, whose origin tracks the player's animated torso.
#include "types.h"
#include <math.h>
#include <vector>
#include "wp/mod/mod.h"
#include "wp/mod/log.h"
#include "wp/mod/sound.h"
#include "wp/SoundId.hpp"
#include "wp/Camera.hpp"
#include "wp/MathUtil.hpp"
#include "wp/mr001/Island.hpp"
#include "wp/mr001/PlayerManager.hpp"
#include "x_market.hpp"
#include "x_ui.hpp"

namespace wpx {

static const f32 kPi = 3.14159265f;

bool xPlayerScreen(Island* island, Player* player, Point& out) {
    if (!island || !player || !island->mCameras.size() || !island->boardCamera())
        return false;
    cs::Model& model = player->model();
    if (!model.getScnMdl() || !model.isVisible())
        return false;
    Vec feet, head, screen;
    model.getPos(&feet);
    // The head joint is at the base of the head, not a fixed height above a
    // space. It follows the cheer, different Mii sizes and shared-space slots.
    bool joint = player->mHeadJoint > 0 && model.getJointPos(player->mHeadJoint, &head);
    if (joint) {
        feet.x = mix(feet.x, head.x, 0.78f);
        feet.y = mix(feet.y, head.y, 0.78f);
        feet.z = mix(feet.z, head.z, 0.78f);
    }
    worldToScreen(&screen, &feet, island->boardCamera()->getViewIndex());
    if (!(screen.x >= -1 && screen.x <= 1 && screen.y >= -1 && screen.y <= 1))
        return false;
    out.x = screen.x * 320;
    out.y = screen.y * 240 + (joint ? 0 : 22);
    return true;
}

struct Pickup {
    Pane *root, *halo, *star[10], *gain, *max, *receipt;
    Picture *who, *from, *number[3], *spin;
    Counter total;

    bool bind(int player, int credit, bool minigame) {
        if (!open(X_PANEL_REWARD))
            return false;
        root = pane("Reward");
        spin = picture("spin");
        halo = pane("halo");
        for (int i = 0; i < 10; ++i)
            star[i] = pane("star", i);
        receipt = pane("receipt");
        who = picture("earnP");
        from = picture("from");
        total.bind("totalN");
        gain = pane("gain");
        max = pane("max");
        for (int i = 0; i < 3; ++i)
            number[i] = picture("add", i);
        if (!complete())
            return false;

        size(root, aspect(), 1);
        cell(who, player, WPX_PLAYERS);
        region(from, 0, minigame ? 0.5f : 0, 1, minigame ? 1 : 0.5f);
        max->SetVisible(credit == 0);
        int count = credit == 0 ? 0 : (credit >= 10 ? 3 : 2);
        for (int i = 0; i < 3; ++i) {
            number[i]->SetVisible(i < count);
            if (i < count) {
                int glyph = i == 0 ? 10 : i == count-1 ? credit % 10 : credit / 10;
                cell(number[i], glyph, 11);
                pos(number[i], (2*i + 1 - count)*17.0f, 0);
            }
        }
        return true;
    }

    // The start and end are in player-local coordinates. A parabolic arc
    // reaches the player exactly at t=1, even if the camera is still moving.
    Point arc(f32 t, f32 dir, f32 height) {
        return Point(dir * (100*(1-t) + 35*4*t*(1-t)), 4*height*t*(1-t) - 20*(1-t));
    }

    void flight(f32 t, f32 dir, f32 height) {
        Point a = arc(t,dir,height);
        // Sixteen lit views of the actual two-sided model. Keep the stamped
        // face readable on takeoff, then accelerate into the catch.
        int frame = ((int)(32 * (0.55f*t + 0.45f*t*t) + 0.5f)) % 16;
        if (dir < 0)
            frame = (16 - frame) % 16;
        f32 l = (frame % 4) * 0.25f, top = (frame / 4) * 0.25f;
        region(spin, l, top, l + 0.25f, top + 0.25f);
        f32 k = pop(unit(t*5)) * (1.0f - 0.85f*ease(unit((t-0.74f)/0.26f)));
        pos(spin, a.x, a.y);
        angle(spin, dir*(25 - 42*t));
        scale(spin, k);
        for (int i = 0; i < 10; ++i) {
            f32 tail = t - (i+1)*0.02f;
            Pane* p = star[i];
            p->SetVisible(tail > 0);
            Point previous = arc(unit(tail),dir,height);
            pos(p, previous.x + (i%2 ? 9 : -9), previous.y + 8*(f32)sin(i*2.41f));
            alpha(p, 1 - i*0.08f);
            scale(p, 0.69f - i*0.05f);
            angle(p, t*200 + 40*i);
        }
    }

    void impact(f32 t) {
        f32 burst = unit(t*1.9f);
        scale(halo, mix(0.23f, 1.46f, ease(burst)));
        alpha(halo, 1 - burst);
        for (int i = 0; i < 10; ++i) {
            Pane* p = star[i];
            p->SetVisible(true);
            f32 a = i * kPi * 0.2f + 0.24f;
            f32 r = mix(8, i%2 ? 97 : 70, 1-(1-t)*(1-t)*(1-t));
            pos(p, (f32)cos(a)*r, (f32)sin(a)*r + 20*t - 42*t*t);
            angle(p, 15*i + 120*t);
            scale(p, (1-t)*(i%2 ? 1.12f : 0.82f));
            alpha(p, 1 - unit((t-0.38f)*2));
        }
    }
};

} // namespace wpx

void xShowTokens(Island* island, Player* player, int index, int credited, int balance, bool minigame, bool cpu) {
    using namespace wpx;
    if(!island || !player || (u32)index>=WPX_PLAYERS) return;
    Pickup pickup;
    if (!pickup.bind(index, credited, minigame))
        return;
    const f32 duration = cpu ? 1.05f : 1.55f;
    const f32 hit = credited ? 0.45f : 0;
    const f32 sx = aspect();
    Point target(0,0);
    bool tracked = false, hitOnce = false, cheering = false;
    cs::Model& model = player->model();
    int startMotion = -1;
    f32 dir = 1, walletY=-166, amountOffset=104;
    for (f32 time = 0; time < duration; time += tick()) {
        f32 t = time / duration;
        if (xPlayerScreen(island, player, target) && !tracked) {
            dir = target.x < 0 ? 1 : -1;
            // Do not flip the receipt across the board when the joint moves
            // across a threshold during the cheer.
            walletY = target.y < -92 ? 151.0f : -166.0f;
            amountOffset = target.y > 76 ? -85 : target.y < -92 ?
                clamp(45-target.y,85,155) : 104;
            tracked = true;
        }
        pos(pickup.root, target.x, target.y);
        alpha(pickup.root, unit((1-t)/0.16f));
        // Keep the wallet on screen and the central area clear for the Mii.
        // Keep the receipt opposite the amount and both inside the safe area.
        pos(pickup.receipt, -target.x/sx, walletY - target.y - 15*(1-pop(unit(t*6))));
        alpha(pickup.receipt, t*8);

        bool collecting = t < hit;
        pickup.spin->SetVisible(collecting);
        pickup.halo->SetVisible(!collecting && credited > 0);
        pickup.gain->SetVisible(!collecting);
        if (collecting) {
            pickup.total.show(balance - credited);
            pickup.flight(t/hit, dir, clamp(159-target.y, -52, 127));
        } else {
            if (!hitOnce) {
                hitOnce = true;
                WP_LOG("tokens: player %d +%d = %d, minigame %d, tracked %d", index, credited, balance,
                       (int)minigame, (int)tracked);
                if (credited > 0) {
                    snd::pitch(snd::play((u32)WSD_SEBD000_02, 0.75f), 1.45f);
                    // Leave scripted landings, falls and event poses alone.
                    if (tracked && model.getScnMdl()) {
                        startMotion = model.getMotion();
                        if (startMotion >= Player::MOTION_IDLE && startMotion <= Player::MOTION_IDLE3) {
                            model.changeMotion(Player::MOTION_JOY, 0, 0.12f, false, false);
                            cheering = true;
                        }
                    }
                }
            }
            f32 u = (t - hit) / (1 - hit);
            if (credited)
                pickup.impact(u);
            else
                for (int i = 0; i < 10; ++i)
                    pickup.star[i]->SetVisible(false);
            f32 rise = ease(unit(u * 2.8f));
            // Leave room for the head and animation even on the close camera.
            f32 amountY=clamp(target.y+amountOffset*(0.59f + 0.41f*rise),
                              walletY<0 ? -85.0f : -156.0f,walletY>0 ? 70.0f : 158.0f);
            pos(pickup.gain, (clamp(target.x,-213,213)-target.x)/sx, amountY-target.y);
            scale(pickup.gain, pop(unit(u*4.4f)));
            pickup.total.show(balance - credited + (int)(credited*ease(unit(u*2.6f))+0.5f));
        }
        NdProcess::sleepV();
    }
    if (cheering && model.getScnMdl() && model.getMotion() == Player::MOTION_JOY)
        model.changeMotion(startMotion, 0, 0.18f, true, false);
    wpx::close();
}
