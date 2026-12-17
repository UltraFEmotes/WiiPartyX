// Give selected spaces new art and leave the others completely untouched.
#include "types.h"
#include <vector>
#include "wp/mod/mod.h"
#include "wp/mod/log.h"
#include "wp/mod/hooks_mr001.h"
#include "wp/G3dMatUtil.hpp"
#include "wp/TextureLoader.hpp"
#include "wp/frand.h"
#include "wp/mr001/SpaceManager.hpp"
#include "wp/mr001/DiceRoller.hpp"
#include "x_market.hpp"

// Save the original texture object only when the debug override covers a blank.
static GXTexObj sOriginal[256];
static bool sCovered[256];
static u8 sPainted[256];
static SpaceManager* sOwner;
static TextureInfo* sArt[4];
static bool sMeteors[256];
static bool sShower;
static TextureInfo* sFaces[6];

static TextureInfo* sMist;

static Dice* facedDie(int idx,int kind,TextureInfo** faces) {
    // The face cube has six independent materials. Match its physical
    // orientations to DIE_NORMAL's rotation table (2,5,3,4,1,6).
    static const char* mats[] = {"mr001m220b5", "mr001m220b4", "mr001m220b1",
                                 "mr001m220b2", "mr001m220b3", "mr001m220b6"};
    Dice* die = new Dice(idx, "mr001/option/op001_dice20.brres", kind);
    if (!die)
        return 0;
    for (int i = 0; i < 6; ++i) {
        if (!die->getScnMdl() || !setMatTexture(die->getScnMdl(), mats[i], 0, faces[i])) {
            WP_LOG("die: missing material %s", mats[i]);
            delete die;
            return 0;
        }
    }
    return die;
}

Dice* xMistDie(int idx,int kind) {
    // Preserve each rank's native odds and roll animation. All six
    // materials share one texture, released with the board's other art.
    if(!sMist) sMist=TextureLoader::load("/mr001/pictures/wpx_mist.brtex",0);
    if(!sMist || !sMist->mImage) return 0;
    TextureInfo* faces[6]={sMist,sMist,sMist,sMist,sMist,sMist};
    return facedDie(idx,kind,faces);
}

Dice* xMultiplierDie(int idx) {
    static const char* paths[] = {
        "/mr001/pictures/wpx_times1.brtex",
        "/mr001/pictures/wpx_times2.brtex",
        "/mr001/pictures/wpx_times3.brtex",
        "/mr001/pictures/wpx_times4.brtex",
        "/mr001/pictures/wpx_times5.brtex",
        "/mr001/pictures/wpx_times6.brtex",
    };
    for (int i = 0; i < 6; ++i) {
        if (!sFaces[i])
            sFaces[i] = TextureLoader::load(paths[i], 0);
        if (!sFaces[i] || !sFaces[i]->mImage)
            return 0;
    }
    return facedDie(idx,DIE_NORMAL,sFaces);
}
static bool sAllShops;
static bool sTint;

static bool isPlain(const Space* s) {
    return s && s->mType == SPACE_BLANK && s->mFlags.size() == 0;
}

XSpaceKind xSpaceKind(const Space* s, bool allShops) {
    if (!isPlain(s))
        return X_BLANK;
    if (allShops)
        return X_SHOP;
    if (sMeteors[(u8)s->mIdx]) return X_METEOR;
    // PAL map IDs are in model order. The first five plain tiles along the
    // path are 11, 22, 33, 44, 55. Keep the second and fifth ones empty.
    switch (s->mIdx) {
    case 9: case 64:
        return X_BACK;
    case 11: case 33: case 66: case 1: case 8:
    case 16: case 23: case 54: case 61: case 65:
        return X_TOKEN;
    case 44: case 4: case 10: case 28: case 58: case 67:
        return X_SHOP;
    default:
        return X_BLANK;
    }
}

static const char* kindName(XSpaceKind kind) {
    switch (kind) {
    case X_TOKEN: return "token";
    case X_SHOP: return "shop";
    case X_BACK: return "back";
    default: return "blank";
    }
}

// A tile with a missing model, material or texture must not spring an
// invisible shop or penalty. Keep design queries separate from live events.
XSpaceKind xLandingKind(const Space* space, bool allShops) {
    XSpaceKind kind=xSpaceKind(space,allShops);
    if(!space || !sOwner) return kind;
    return sPainted[space->mIdx]==kind ? kind : X_BLANK;
}

static void paint(SpaceManager* sm, bool allShops) {
    int tokens = 0, shops = 0, backs = 0, blanks = 0;
    for (u32 i = 0; i < sm->mSpaces.size(); i++) {
        Space* s = sm->mSpaces[i];
        if (!isPlain(s))
            continue;
        int id = s->mIdx;
        sPainted[id]=X_BLANK;
        if(!s->mModel || !s->mMatName) continue;
        XSpaceKind kind = xSpaceKind(s, allShops);
        if (kind == X_BLANK) {
            if (sCovered[id] && setMatTexObj(s->mModel, s->mMatName, 0, &sOriginal[id]))
                sCovered[id] = false;
            if (!sCovered[id])
                blanks++;
            continue;
        }
        if ((kind == X_METEOR || (allShops && (sMeteors[id] || xSpaceKind(s,false)==X_BLANK))) && !sCovered[id]) {
            if (!getMatTexObj(s->mModel, s->mMatName, 0, &sOriginal[id])) {
                sMeteors[id]=false;
                continue;
            }
            sCovered[id] = true;
        }
        TextureInfo* tex = sArt[kind == X_METEOR ? 3 : kind == X_SHOP ? 1 : kind == X_BACK ? 2 : 0];
        if (tex && tex->mImage && setMatTexture(s->mModel, s->mMatName, 0, tex)) {
            sPainted[id]=(u8)kind;
            if (kind == X_SHOP)
                shops++;
            else if (kind == X_BACK)
                backs++;
            else if (kind == X_TOKEN)
                tokens++;
        } else if(kind==X_METEOR) {
            // Don't penalize a landing when its warning tile didn't render.
            sMeteors[id]=false;
        }
    }
    sAllShops = allShops;
    WP_LOG("space textures: %d token, %d shop, %d back, %d blank", tokens, shops, backs, blanks);
}

// Sample without replacement from the remaining unassigned board tiles.
void xWeatherSpaces(bool meteors) {
    sShower=meteors;
    for(int i=0;i<256;++i) sMeteors[i]=false;
    if(!sOwner) return;
    if(meteors && sArt[3] && sArt[3]->mImage) {
        u8 ids[256];
        int count=0;
        for(u32 i=0;i<sOwner->mSpaces.size() && count<256;++i) {
            Space* s=sOwner->mSpaces[i];
            if(isPlain(s) && s->mModel && s->mMatName && xSpaceKind(s,false)==X_BLANK)
                ids[count++]=s->mIdx;
        }
        XGame* game=xGame();
        int saved=game && game->mMeteorCount<=3 ? game->mMeteorCount : 0;
        if(game) game->mMeteorCount=0;
        for(int n=0;n<3 && count;++n) {
            int j=0;
            if(n<saved) while(j<count && ids[j]!=game->mMeteorIds[n]) ++j;
            if(n>=saved || j==count) j=frandmod(count);
            if(game) game->mMeteorIds[game->mMeteorCount++]=ids[j];
            sMeteors[ids[j]]=true;
            ids[j]=ids[--count];
        }
    }
    paint(sOwner,sAllShops);
}

WP_EXPORT void X_spacesBuilt(SpaceManager* spaces) {
    if (!spaces)
        return;
    int plain = 0;
    for (int i = 0; i < 256; i++) {
        sCovered[i] = false;
        sPainted[i]=X_BLANK;
    }
    for (u32 i = 0; i < spaces->mSpaces.size(); i++) {
        Space* s = spaces->mSpaces[i];
        if (!isPlain(s))
            continue;
        XSpaceKind kind = xSpaceKind(s, false);
        WP_LOG("%s space: %d", kindName(kind), s->mIdx);
        plain++;
    }
    WP_LOG("%d spaces: %d eligible", (int)spaces->mSpaces.size(), plain);
    if (!sArt[0])
        sArt[0] = TextureLoader::load("/mr001/pictures/wpx_token.brtex", 0);
    if (!sArt[1])
        sArt[1] = TextureLoader::load("/mr001/pictures/wpx_shop.brtex", 0);
    if (!sArt[2])
        sArt[2] = TextureLoader::load("/mr001/pictures/wpx_back.brtex", 0);
    if (!sArt[0] || !sArt[1] || !sArt[2])
        WP_LOG("missing a space texture, check the package's files patch");
    if (!sArt[3])
        sArt[3] = TextureLoader::load("/mr001/pictures/wpx_meteor.brtex", 0);
    sOwner = spaces;
    sTint = false;
    XGame* game = xGame();
    sAllShops=game && game->mDebug.mAllShops;
    xWeatherSpaces(sShower);
}
WP_CHECK(SpaceManager_built, X_spacesBuilt);

WP_EXPORT void X_spacesDestroyed(SpaceManager* spaces) {
    if (sOwner != spaces)
        return;
    sOwner = 0;
    xWeatherSpaces(false);
    if(sMist) TextureLoader::release(sMist);
    sMist=0;
    for (int i = 0; i < 6; ++i) {
        if (sFaces[i])
            TextureLoader::release(sFaces[i]);
        sFaces[i] = 0;
    }
    for (int i = 0; i < 4; ++i) {
        if (sArt[i])
            TextureLoader::release(sArt[i]);
        sArt[i] = 0;
    }
}
WP_CHECK(SpaceManager_destroy, X_spacesDestroyed);

void xRefreshSpaces(SpaceManager* sm, const XDebug& debug) {
    if (!sm || sm != sOwner)
        return;
    if (sAllShops != (debug.mAllShops != 0))
        paint(sm, debug.mAllShops != 0);
    // Optional debug highlight, independent of the icons. Never touch a
    // destination while the game is animating it or hiding an erupted space.
    if (!debug.mTintShops && !sTint)
        return;
    static const GXColor tint = {190, 70, 255, 95};
    sTint = debug.mTintShops != 0;
    for (u32 i = 0; i < sm->mSpaces.size(); i++) {
        Space* s = sm->mSpaces[i];
        if (!isPlain(s))
            continue;
        GXColor& c = s->mHighlightColor;
        if(s->mFadeMode!=Space::FADE_NONE) {
            if(!debug.mTintShops && c.r==tint.r && c.g==tint.g && c.b==tint.b && c.a==tint.a)
                sTint=true; // Retry removal after the board owns this fade.
            continue;
        }
        bool shop = xLandingKind(s, debug.mAllShops != 0) == X_SHOP;
        if (debug.mTintShops && shop && c.a == 0)
            c = tint;
        else if ((!debug.mTintShops || !shop) && c.r == tint.r && c.g == tint.g &&
                 c.b == tint.b && c.a == tint.a)
            c.a = 0;
    }
}
