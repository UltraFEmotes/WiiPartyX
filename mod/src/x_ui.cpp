#include "types.h"
#include <vector>
#include <stdio.h>
#include "wp/mod/mod.h"
#include "wp/mod/log.h"
#include "wp/mod/hooks_mr001.h"
#include "wp/mod/ui.h"
#include "wp/FileLoader.hpp"
#include "x_ui.hpp"
#include "x_market.hpp"

namespace wpx {

static const char* const kArc = "/layout/mod/wpx/market.arc";
static Layout* sLayout;
static bool sValid;

Pane* pane(const char* name, int index) {
    char suffix[20];
    if (index >= 0) {
        sprintf(suffix, "%s%d", name, index);
        name = suffix;
    }
    Pane* p = sLayout->findPane(name);
    if (!p) {
        WP_LOG("market: missing pane %s", name);
        sValid = false;
    }
    return p;
}

void close() {
    if (sLayout)
        ui::hide(sLayout);
}

bool complete() {
    if (!sValid)
        close();
    return sValid;
}

bool open(XPanel mode) {
    if (!ui::alive(sLayout)) {
        sLayout = 0;
        // The stock layout loader stops the game on a missing archive.
        if (!FileLoader::exists(kArc)) {
            WP_LOG("market: missing %s, check the package's files patch", kArc);
            return false;
        }
        sLayout = ui::load(kArc, "market.brlyt", ui::PRIO_TOP);
        if (!sLayout)
            return false;
    }
    sValid = true;
    Pane* shade = pane("shade");
    Pane* menu = pane("Shop");
    Pane* reward = pane("Reward");
    Pane* bag = pane("Bag");
    Pane* depth = pane("Depth");
    if (!complete())
        return false;
    shade->SetVisible(mode == X_PANEL_SHOP || mode == X_PANEL_BAG);
    // The shared shade retains the last shop fade-out's alpha.
    if (mode == X_PANEL_BAG) alpha(shade,1);
    menu->SetVisible(mode == X_PANEL_SHOP);
    reward->SetVisible(mode == X_PANEL_REWARD);
    bag->SetVisible(mode == X_PANEL_BAG);
    depth->SetVisible(mode == X_PANEL_DEPTH);
    ui::show(sLayout);
    return true;
}

void region(Picture* p, f32 l, f32 t, f32 r, f32 b) {
    Point uv[4] = {Point(l,t), Point(r,t), Point(l,b), Point(r,b)};
    p->SetTexCoord(0, uv);
}

void Counter::bind(const char* name) {
    root = pane(name);
    for (int i = 0; i < 3; ++i)
        digits[i] = picture(name, i);
    last = -1;
}

void Counter::show(int value) {
    value = (int)clamp(value, 0, 999);
    if (value == last)
        return;
    last = value;
    int count = value >= 100 ? 3 : value >= 10 ? 2 : 1;
    for (int i = 2; i >= 0; --i) {
        digits[i]->SetVisible(i < count);
        if (i < count) {
            cell(digits[i], value % 10, 10);
            pos(digits[i], (2*i + 1 - count)*9.5f, 0);
            value /= 10;
        }
    }
}

} // namespace wpx

void xCavernDestroy();
void xBoardDetach();
WP_EXPORT void X_marketDestroy(Island*) {
    xBoardDetach();
    xCavernDestroy();
    // The scene may already have destroyed all non-resident layouts.
    ui::close(wpx::sLayout);
}
WP_CHECK(Island_destroy, X_marketDestroy);
