// A small view of the panes in market.arc. No per-frame file access, string
// lookups, allocations or text box rebuilds.
#ifndef WPX_UI_HPP
#define WPX_UI_HPP

#include "types.h"
#include "wp/LayoutBase.hpp"
#include "wp/NdTime.hpp"
#include "wp/NdVideo.hpp"
#include "wp/NdProcess.hpp"

namespace wpx {
typedef nw4r::lyt::Pane Pane;
typedef nw4r::lyt::Picture Picture;
typedef nw4r::math::VEC2 Point;

// Which panel of the shared layout is shown.
enum XPanel { X_PANEL_SHOP, X_PANEL_REWARD, X_PANEL_BAG, X_PANEL_DEPTH };

bool open(XPanel panel);
void close();
Pane* pane(const char* name, int index = -1);
bool complete();

inline Picture* picture(const char* name, int index = -1) {
    return static_cast<Picture*>(pane(name, index));
}

inline f32 tick() {
    const f32 t = NdTime::sFrameSpeed;
    return t > 0.0f && t < 0.1f ? t : 1.0f / 60.0f;
}
inline f32 clamp(f32 n, f32 min, f32 max) {
    return n < min ? min : (n > max ? max : n);
}
inline f32 unit(f32 n) { return clamp(n, 0.0f, 1.0f); }
inline f32 mix(f32 a, f32 b, f32 t) { return a + (b - a) * t; }
inline f32 ease(f32 t) { return t * t * (3.0f - 2.0f * t); }
inline f32 pop(f32 t) {
    f32 d = t - 1.0f;
    return 1.0f + d * d * (2.5f * d + 1.5f);
}

// BRLYT has a centred origin. Positive y in the game points up.
inline void pos(Pane* p, f32 x, f32 y) { p->SetTranslate(Point(x, y)); }
inline void size(Pane* p, f32 x, f32 y) { p->SetScale(Point(x, y)); }
inline void scale(Pane* p, f32 n) { size(p,n,n); }
inline void alpha(Pane* p, f32 n) { p->SetAlpha((u8)(unit(n)*255.0f + 0.5f)); }
inline void angle(Pane* p, f32 n) { p->SetRotate(nw4r::math::VEC3(0,0,n)); }
inline f32 aspect() { return NdVideo::sIsWideScreen ? 0.75f : 1.0f; }

void region(Picture* p, f32 l, f32 t, f32 r, f32 b);
inline void cell(Picture* p, int i, int count) {
    region(p, (f32)i / count, 0, (f32)(i+1) / count, 1);
}

struct Counter {
    Pane* root;
    Picture* digits[3];
    int last;
    void bind(const char* name);
    void show(int value);
};
} // namespace wpx

#endif
