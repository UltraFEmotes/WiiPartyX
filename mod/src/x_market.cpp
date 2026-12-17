// Island Shop. The board process sleeps between frames, leaving the island,
// controller manager, audio and NW4R renderer running.
#include "types.h"
#include <math.h>
#include "wp/mod/mod.h"
#include "wp/mod/log.h"
#include "wp/GameData.hpp"
#include "wp/NdKPad.hpp"
#include "wp/NdPadMan.hpp"
#include "wp/frand.h"
#include "x_market.hpp"
#include "x_ui.hpp"

namespace wpx {

enum { GOODS = ITEM_NUM - 1 };
enum Status { ADDED, SHORT, FULL, READY };

static int freeSlot(const XPlayer& xp) {
    for (int i = 0; i < WPX_SLOTS; ++i)
        if (xp.mItems[i] == ITEM_NONE)
            return i;
    return -1;
}

static int cpuChoice(const XPlayer& xp) {
    int options[GOODS], count = 0;
    for (int i = 0; i < GOODS; ++i)
        if (xp.mTokens >= xItemPrice(i+1))
            options[count++] = i;
    return count ? options[frandmod(count)] : 0;
}

static f32 cardX(int i) { return i * 130.0f - 195.0f; }

struct Shop {
    Pane *panel, *shade, *cursor, *keys, *automatic;
    Pane *card[GOODS], *hint[GOODS], *unavailable[GOODS], *status[4];
    Picture *who, *bag[WPX_SLOTS], *fly, *paid;
    Pane* pointer;
    Counter money;

    bool bind(int player, bool cpu) {
        if (!open(X_PANEL_SHOP))
            return false;
        panel = pane("Shop");
        shade = pane("shade");
        cursor = pane("cursor");
        keys = pane("keys");
        automatic = pane("auto");
        who = picture("shopP");
        fly = picture("fly");
        paid = picture("paid");
        pointer = pane("pointer");
        money.bind("money");
        status[ADDED] = pane("owned");
        status[SHORT] = pane("short");
        status[FULL] = pane("full");
        status[READY] = pane("limit");
        for (int i = 0; i < WPX_SLOTS; ++i)
            bag[i] = picture("slot", i);
        for (int i = 0; i < GOODS; ++i) {
            card[i] = pane("card", i);
            hint[i] = pane("effect", i);
            unavailable[i] = pane("no", i);
        }
        if (!complete())
            return false;
        cell(who, player, WPX_PLAYERS);
        keys->SetVisible(!cpu);
        automatic->SetVisible(cpu);
        fly->SetVisible(false);
        pointer->SetVisible(false);
        paid->SetVisible(false);
        return true;
    }

    void refresh(const XPlayer& xp, int choice, bool bought) {
        bool full = freeSlot(xp) < 0;
        int state = bought ? ADDED : full ? FULL : xp.mTokens < xItemPrice(choice+1) ? SHORT : READY;
        for (int i = 0; i < 4; ++i)
            status[i]->SetVisible(i == state);
        for (int i = 0; i < GOODS; ++i) {
            bool blocked = full || xp.mTokens < xItemPrice(i+1);
            hint[i]->SetVisible(choice == i);
            unavailable[i]->SetVisible(!bought && blocked);
            alpha(card[i], !bought && blocked && i != choice ? 0.68f : 1.0f);
        }
        for (int i = 0; i < WPX_SLOTS; ++i) {
            int id = xp.mItems[i];
            bool filled = id > ITEM_NONE && id < ITEM_NUM;
            bag[i]->SetVisible(filled);
            if (filled)
                cell(bag[i], id-1, GOODS);
            scale(bag[i], 1);
        }
        money.show(xp.mTokens);
    }

    void point(int choice, f32 time, f32 shake) {
        f32 bounce = 3.0f + 1.4f * (f32)sin(time*5.0f);
        for (int i = 0; i < GOODS; ++i)
            pos(card[i], cardX(i) + (choice == i ? shake : 0), 38 + (choice == i ? bounce : 0));
        pos(cursor, cardX(choice) + shake, 47 + bounce);
    }

    void reveal(f32 t) {
        f32 s = 0.78f + 0.22f * pop(t);
        size(panel, s * aspect(), s);
        pos(panel, 0, -25.0f * (1.0f - t));
        alpha(panel, t*2);
        alpha(shade, t);
    }

    void confirm(const XPlayer& xp, int choice, int slot, int before, bool cpu) {
        keys->SetVisible(false);
        automatic->SetVisible(false);
        pointer->SetVisible(false);
        cell(paid, choice, GOODS);
        paid->SetVisible(true);
        refresh(xp, choice, true);
        cell(fly, choice, GOODS);
        int price = before - xp.mTokens;
        const f32 duration = cpu ? 0.55f : 0.86f;
        for (f32 time = 0; time < duration; time += tick()) {
            f32 t = unit(time / (duration * 0.56f));
            f32 u = ease(t);
            fly->SetVisible(t < 1);
            bag[slot]->SetVisible(t >= 1);
            pos(fly, mix(cardX(choice), -147 + 45*slot, u), mix(68, -117, u) + 56*4*t*(1-t));
            scale(fly, 1.18f - 0.62f*u);
            angle(fly, (f32)sin(t*3.141593f)*-18);
            scale(bag[slot], 1 + 0.28f * (f32)sin(unit((time/duration - 0.56f)*3)*3.141593f));
            money.show(before - (int)(price*u + 0.5f));
            NdProcess::sleepV();
        }
        fly->SetVisible(false);
        refresh(xp, choice, true);
    }
};

static NdKPad* shopPad(int player) {
    int pad = GameData::getPlayerPad(player);
    return (u32)pad < WPX_PLAYERS ? NdPadMan::getKPad(pad) : 0;
}

// The item bag: the three slots, a cursor and the chosen item's effect.
struct Bag {
    Pane *panel, *cursor, *title, *keys;
    Picture* slot[WPX_SLOTS];
    Pane* hint[GOODS];

    bool bind() {
        if (!open(X_PANEL_BAG))
            return false;
        panel = pane("Bag");
        cursor = pane("bagRingP");
        title = pane("bagTitleP");
        keys = pane("bagKeysP");
        for (int i = 0; i < WPX_SLOTS; ++i)
            slot[i] = picture("bagSlot", i);
        for (int i = 0; i < GOODS; ++i)
            hint[i] = pane("bagHint", i);
        return complete();
    }

    void refresh(const XPlayer& xp, int choice) {
        for (int i = 0; i < WPX_SLOTS; ++i) {
            int id = xp.mItems[i];
            bool filled = id > ITEM_NONE && id < ITEM_NUM;
            slot[i]->SetVisible(filled);
            if (filled)
                cell(slot[i], id-1, GOODS);
            alpha(slot[i], i == choice ? 1.0f : 0.78f);
        }
        int id = choice >= 0 ? xp.mItems[choice] : ITEM_NONE;
        for (int i = 0; i < GOODS; ++i)
            hint[i]->SetVisible(id > ITEM_NONE && id < ITEM_NUM && i == id-1);
        if (choice >= 0)
            pos(cursor, 130*choice - 130, 26);
    }
};

// The board normally switches off infrared input. Enable it for this visit
// only. A D-pad press takes priority until the player deliberately aims again.
struct ShopPointer {
    bool sampled, pointing;
    f32 lastX, lastY;

    ShopPointer() : sampled(false), pointing(false), lastX(0), lastY(0) {}

    int hover(NdKPad* pad, Pane* arrow, int dir) {
        const KPADStatus& status = pad->mStatus[0];
        arrow->SetVisible(false);
        if (status.dpd_valid_fg <= 0) {
            sampled = pointing = false;
            return -1;
        }
        f32 x = status.pos.x * 320.0f / aspect();
        f32 y = -status.pos.y * 240.0f;
        bool first=!sampled;
        if (dir || first) {
            lastX = x;
            lastY = y;
            sampled = true;
            pointing = false;
        }
        f32 dx = x - lastX, dy = y - lastY;
        if (dx*dx + dy*dy > 15*15)
            pointing = true;
        int card=-1;
        if (y > -40 && y < 119) {
            for (int i = 0; i < GOODS; ++i)
                if (x >= cardX(i)-61 && x <= cardX(i)+61)
                    card=i;
        }
        // A stationary first sample over a card is an aim. A centred or
        // off-card first sample still permits buttons-only operation.
        if(first && !dir && card>=0) pointing=true;
        if(!pointing) return -1;
        pos(arrow, x+6, y-23);
        arrow->SetVisible(true);
        return card;
    }
};

} // namespace wpx

void xVisitShop(int player, XPlayer& xp, bool cpu) {
    using namespace wpx;
    NdKPad* pad = cpu ? 0 : shopPad(player);
    if (!cpu && !pad) {
        WP_LOG("shop: no remote for player %d", player);
        return;
    }
    Shop shop;
    if (!shop.bind(player, cpu))
        return;
    ShopPointer pointer;
    const bool enableIR = pad && !pad->isDpdEnabled();
    if (enableIR)
        pad->setDpdEnabled(true);
    int choice = cpu ? cpuChoice(xp) : 0;
    WP_LOG("shop: player %d, %d tokens, cpu %d", player, xp.mTokens, (int)cpu);
    shop.refresh(xp, choice, false);
    shop.point(choice, 0, 0);
    for (f32 t = 0; t < 1; t += tick() * 5) {
        shop.reveal(t);
        NdProcess::sleepV();
    }
    shop.reveal(1);

    f32 shake = 0, disconnected = 0;
    for (f32 time = 0; ; time += tick()) {
        // Only new button presses after the opening animation count. The bag
        // and funds can also change here through the desktop debug menu.
        NdProcess::sleepV();
        if (pad && !pad->isConnected()) {
            pointer.sampled=pointer.pointing=false;
            shop.pointer->SetVisible(false);
            disconnected += tick();
            if (disconnected > 2.0f)
                break;
            continue;
        }
        disconnected = 0;
        u32 keys = pad ? pad->getTrig(-1) : 0;
        if (keys & WPAD_BUTTON_B)
            break;
        int dir = (keys & (WPAD_BUTTON_RIGHT | WPAD_BUTTON_DOWN)) ? 1 :
                  (keys & (WPAD_BUTTON_LEFT | WPAD_BUTTON_UP)) ? -1 : 0;
        int hover = pad ? pointer.hover(pad, shop.pointer, dir) : -1;
        if (dir || (hover >= 0 && hover != choice)) {
            choice = dir ? (choice + dir + GOODS) % GOODS : hover;
            shake = 0;
        }
        shop.refresh(xp, choice, false);
        shop.point(choice, time, (f32)sin(90*shake)*shake*26);
        shake = clamp(shake - tick(), 0, 0.22f);
        bool buy = !dir && (!pointer.pointing || hover >= 0) && (keys & WPAD_BUTTON_A);
        if ((cpu && time >= 0.45f) || buy) {
            const int id = choice+1, price = xItemPrice(id);
            const int slot = freeSlot(xp), before = xp.mTokens;
            // No yield between rechecking the price, granting the item and charging.
            if (slot >= 0 && before >= price && xGiveItem(&xp, id)) {
                xAddTokens(&xp, -price);
                WP_LOG("player %d bought item %d for %d, %d left", player, id, price, xp.mTokens);
                shop.confirm(xp, choice, slot, before, cpu);
                break;
            }
            if (cpu)
                break;
            shake = 0.22f;
        }
    }
    if (enableIR)
        pad->setDpdEnabled(false);
    shop.pointer->SetVisible(false);
    for (f32 t = 1; t > 0; t -= tick() * 7.5f) {
        shop.reveal(t);
        NdProcess::sleepV();
    }
    wpx::close();
}

// Lets the player pick one item before rolling (B or 2 leaves). Returns the
// slot used, or -1. CPU players skip the bag (the board picks for them).
int xVisitBag(int player, XPlayer& xp) {
    using namespace wpx;
    int slots[WPX_SLOTS], count = 0;
    u8 shown[WPX_SLOTS];
    for (int i = 0; i < WPX_SLOTS; ++i) {
        shown[i]=xp.mItems[i];
        if (xp.mItems[i] > ITEM_NONE && xp.mItems[i] < ITEM_NUM)
            slots[count++] = i;
    }
    if (count == 0)
        return -1;
    NdKPad* pad = shopPad(player);
    if (!pad) {
        WP_LOG("bag: no remote for player %d", player);
        return -1;
    }
    Bag bag;
    if (!bag.bind())
        return -1;
    int pick = 0, chosen = -1;
    bag.refresh(xp, slots[pick]);
    for (f32 t = 0; t < 0.24f; t += tick()) {
        f32 k = 0.9f + 0.1f * pop(unit(t / 0.24f));
        size(bag.panel, aspect()*k, k);
        NdProcess::sleepV();
    }
    size(bag.panel, aspect(), 1);
    f32 disconnected = 0;
    for (;;) {
        NdProcess::sleepV();
        if (!pad->isConnected()) {
            disconnected += tick();
            if (disconnected > 2.0f)
                break;
            continue;
        }
        disconnected = 0;
        u32 keys = pad->getTrig(-1);
        if (keys & (WPAD_BUTTON_B | WPAD_BUTTON_2))
            break;
        bool changed=false;
        for(int i=0;i<WPX_SLOTS;++i)
            if(shown[i]!=xp.mItems[i]) changed=true;
        if(changed) {
            // END can edit an open bag. Never consume an unseen replacement.
            int current=slots[pick];
            bool replaced=shown[current]!=xp.mItems[current];
            count=pick=0;
            for(int i=0;i<WPX_SLOTS;++i) {
                shown[i]=xp.mItems[i];
                if(!shown[i] || shown[i]>=ITEM_NUM) continue;
                if(i==current) pick=count;
                slots[count++]=i;
            }
            if(!count) break;
            bag.refresh(xp,slots[pick]);
            if(replaced) keys &= ~WPAD_BUTTON_A;
        }
        int dir = (keys & (WPAD_BUTTON_RIGHT | WPAD_BUTTON_DOWN)) ? 1 :
                  (keys & (WPAD_BUTTON_LEFT | WPAD_BUTTON_UP)) ? -1 : 0;
        if (dir) {
            pick = (pick + dir + count) % count;
            bag.refresh(xp, slots[pick]);
        }
        if (!dir && (keys & WPAD_BUTTON_A)) {
            chosen = slots[pick];
            WP_LOG("bag: player %d picks slot %d (item %d)", player, chosen, xp.mItems[chosen]);
            break;
        }
    }
    close();
    return chosen;
}
