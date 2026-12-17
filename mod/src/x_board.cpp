// Wii Party X, board module (mr001): X Tokens, Token and Shop spaces, items, the debug mailbox.
//
// Flow of a round on Board Game Island: the round's minigame, then each player's turn.
// - Board_roundResults: the minigame's placings pay out tokens (announced at the next turn start).
// - Island_turnStart (may sleep): the player's payout animation, then the turn player may use one item.
// - Player_moveDice / Player_moveThirdDie: the used item (or a snail curse) changes the dice.
// - Island_turnEnd: only spaces assigned a token or shop icon give the corresponding event.
// - Island_calc: the debug mailbox (XDebug) is refreshed every frame for tools/wpx_debug.py.
#include "types.h"
#include <math.h>
#include <vector>
#include <nw4r/ut/ut_Color.h>
#include "wp/mod/mod.h"
#include "wp/mod/log.h"
#include "wp/mod/save.h"
#include "wp/mod/hooks_mr001.h"
#include "wp/NdFade.hpp"
#include "wp/Camera.hpp"
#include "wp/common/ConfettiManager.hpp"
#include "wp/common/Screen.hpp"
#include "wp/GameData.hpp"
#include "wp/mr001/DiceRoller.hpp"
#include "wp/mr001/Island.hpp"
#include "wp/mr001/IslandMap.hpp"
#include "wp/mr001/IslandProc.hpp"
#include "wp/mr001/PlayerManager.hpp"
#include "wp/mr001/SpaceManager.hpp"
#include "wp/NdKPad.hpp"
#include "wp/NdPadMan.hpp"
#include "wp/frand.h"
#include "x_host.hpp"
#include "x_market.hpp"
#include "x_state.hpp"
#include "x_ui.hpp"

// ---------------------------------------------------------------------------
// Tuning (launcher settings later)

static const int kStartTokens = 5;
static const int kPayout[WPX_PLAYERS] = {10, 6, 3, 1}; // by minigame placing
static const int kTokenSpace = 3;

// ---------------------------------------------------------------------------
// State

// Board_start's `saved`: the board came back from the round's minigame (Board_roundResults is also
// called while a new game's board loads, before any minigame: no payout then).
static bool sBackFromMinigame;
static Island* sTurnIsland;
void xCavernShow(Island*, Player*, int depth);
void xCavernTick(Island*);
void xCavernProgress(f32 progress, bool running);
void xAdvanceClimb();
static Player* sClimber;
static int sClimbRoll;
static f32 sStepPhase;
static Player* sBanner;
static int sGate;
static f32 sSweep,sTarget,sPause;
void xGateHud(int state,float cursor,float target);
void xCavernHide();
void xCavernCloseMeter();
void xCavernMeter(int depth);

WP_EXPORT void X_caveView(IslandMap*, int mode, int) {
    xWeatherCave(mode!=0);
    if (!mode) {
        sBanner=0;
        xCavernHide();
    }
}
WP_CHECK(IslandMap_setCaveView, X_caveView);
static const u8 kCleared = 255;

// This board load's game block (the module is reloaded after each minigame: Board_start sets it).
static XGame* sGame;
// The board module is reloaded each round. Pick once when real results arrive.
static int sWeather, sStrike=-1, sWeatherPlayer=-1, sBoost;
static bool sResumeWeather, sForecast, sSlippery, sFogHidden;
static s8 sLuckyFor = -1;
static int sTestRoll = -1, sPayoutPlayer = -1;
static bool sTestFace;
static s8 sThirdDie[WPX_PLAYERS] = {DIE_NONE, DIE_NONE, DIE_NONE, DIE_NONE};
enum PairCheck { CHECK_OFF, CHECK_PAIR, CHECK_BONUS };
static PairCheck sPairCheck;
static bool sBonusRoll;

// On cancellation the normal movement callback may never run. Release only
// the display suppression we applied, without opening another number panel.
static void restoreFogNumber(PlayerManager* pm) {
    DiceRoller* r=pm ? pm->mDiceRoller : 0;
    if(!sFogHidden || !r || r->mPlayer!=sWeatherPlayer) return;
    if(r->mState==DiceRoller::STATE_DONE_HIDDEN)
        r->mState=DiceRoller::STATE_DONE;
    r->mShowResult=1;
    sFogHidden=false;
}

static void resetRoll() {
    sWeatherPlayer=sLuckyFor=sTestRoll=-1;
    sBoost=0;
    sFogHidden=sTestFace=sBonusRoll=false;
    sPairCheck=CHECK_OFF;
    for(int i=0;i<WPX_PLAYERS;++i) sThirdDie[i]=DIE_NONE;
}
static const char* const forecast[]={
    "m001_930","m001_931","m001_932","m001_933","m001_934","m001_935","m001_936"
};

XGame* xGame() {
    return (XGame*)wpBoardSave("weirdmm.wii-party-x/game", sizeof(XGame));
}

void xAddTokens(XPlayer* p, int amount) {
    int t = (int)p->mTokens + amount;
    if (t < 0)
        t = 0;
    if (t > WPX_TOKEN_MAX)
        t = WPX_TOKEN_MAX;
    p->mTokens = (u16)t;
}

bool xGiveItem(XPlayer* p, int item) {
    for (int i = 0; i < WPX_SLOTS; i++) {
        if (p->mItems[i] == ITEM_NONE) {
            p->mItems[i] = (u8)item;
            return true;
        }
    }
    return false;
}

const char* xItemName(int item) {
    switch (item) {
#define X_ITEM(id, label, price, name, effect) case id: return label;
#include "x_catalog.inc"
#undef X_ITEM
    }
    return "m001_950";
}

int xItemPrice(int item) {
    switch (item) {
#define X_ITEM(id, label, price, name, effect) case id: return price;
#include "x_catalog.inc"
#undef X_ITEM
    }
    return 99;
}

static bool isCpu(int player) {
    return GameData::isPlayerCpu(player) != 0;
}

// ---------------------------------------------------------------------------
// Game start

WP_EXPORT void X_boardStart(IslandProc* proc, bool newGame, bool saved) {
    // Never dereference a previous module's save, even during space repaint.
    sGame=xGame();
    sWeather=SUNNY;
    sForecast=sSlippery=false;
    sStrike=sPayoutPlayer=-1;
    resetRoll();
    xWeatherSpaces(false);
    sTurnIsland = 0;
    sClimber = 0;
    sClimbRoll = 0;
    sGate = 0;
    sBanner = 0;
    sResumeWeather=false;
    const bool versus=saved && proc && proc->mSave.mIsMinigameSpace;
    sBackFromMinigame = saved && !versus;
    XGame* g = sGame;
    if (g == 0) {
        WP_LOG("no room for the game block");
        return;
    }
    if (!g->mStarted) {
        for (int i = 0; i < WPX_PLAYERS; i++)
            g->mPlayers[i].mTokens = kStartTokens;
        g->mDebug.mTintShops = 0;
        g->mStarted = 1;
    }
    // The raw mailbox is only valid in the module that accepted it. Keep
    // deliberate cross-round choices (forecast, prepared volcano flags).
    g->mCommand=X_CMD_NONE;
    g->mCheckDoubles=0;
    if(versus && g->mWeatherPlusOne && g->mWeatherPlusOne<=WEATHER_COUNT) {
        sWeather=g->mWeatherPlusOne-1;
        sStrike=(int)g->mStrikePlusOne-1;
        sResumeWeather=true;
        xWeatherSpaces(sWeather==METEORS);
    }
    g->mDebug.mMagic = WPX_MAGIC;
    g->mDebug.mMagicInv = ~(u32)WPX_MAGIC;
    g->mDebug.mVersion = WPX_DEBUG_VERSION;
    WP_LOG("%s game, block at %p, tokens %d %d %d %d", newGame ? "new" : "resumed", g, g->mPlayers[0].mTokens,
           g->mPlayers[1].mTokens, g->mPlayers[2].mTokens, g->mPlayers[3].mTokens);
}
WP_CHECK(Board_start, X_boardStart);

static void retireDebug() {
    if(!sGame) return;
    sGame->mDebug.mMagic=0;
    sGame->mCommand=X_CMD_NONE;
    sGame->mCheckDoubles=0;
}

WP_EXPORT void X_boardStore(IslandProc*) {
    // Board_store runs with a valid in-progress save. Do not wait for
    // Island_destroy, where the game may already have freed that block.
    retireDebug();
}
WP_CHECK(Board_store, X_boardStore);

void xBoardDetach() {
    sGame=0;
    sTurnIsland=0;
    sClimber=sBanner=0;
    sClimbRoll=sGate=0;
    sPayoutPlayer=-1;
    resetRoll();
}

WP_EXPORT void X_introWelcome(Island* island) {
    WP_LOG("welcome: start");
    int p = 0;
    while (p < WPX_PLAYERS && isCpu(p))
        ++p;
    if (p == WPX_PLAYERS)
        return;
    bool test = false;
    XHostMessage("m001_910", p).number(kStartTokens).wait(&test);
    if (test && sGame) {
        sGame->mDebug.mSoloTest = 1;
        sGame->mCaveFlags |= (u8)(0x10 << p);
        WP_LOG("volcano test queued at welcome for player %d", p);
        XHostMessage("m001_916").player(p).wait();
    }
    WP_LOG("welcome: said");
}
WP_CHECK(Island_introWelcome, X_introWelcome);

// ---------------------------------------------------------------------------
// Debug mailbox

// Puts a player on a space: save index, model and camera together.
static void xPlacePlayer(Island* island, Player* player, int p, Space* space, bool follow=true) {
    player->setSpace(space);
    island->setPlayerSpaceIdx(p, space->getIdx());
    PlayerManager* pm = PlayerManager::getInstance();
    if (pm)
        pm->placeAllPlayers();
    player->syncBody();
    if(follow) island->moveCameraToSpace(space, 1);
}

// One-shot commands written by the END menu (tools/wpx_debug.py).
void xDebugCommand(Island* island) {
    XGame* g = xGame();
    if (!g || !island || g->mCommand == X_CMD_NONE)
        return;
    int cmd = g->mCommand, p = g->mCommandPlayer;
    g->mCommand = X_CMD_NONE;
    if ((u32)p >= WPX_PLAYERS)
        return;
    PlayerManager* pm = PlayerManager::getInstance();
    SpaceManager* sm = SpaceManager::getInstance();
    Player* pl = pm ? pm->getPlayer(p) : 0;
    WP_LOG("debug command %d: player %d, space %d", cmd, p, g->mCommandSpace);
    if (cmd == X_CMD_WARP && pl && sm) {
        if((u32)g->mCommandSpace>255 || sClimber) return;
        Space* s=0;
        for(u32 i=0;i<sm->mSpaces.size();++i) {
            Space* node=sm->mSpaces[i];
            if(node && node->mIdx==g->mCommandSpace) { s=node; break; }
        }
        if (s && s->mType!=SPACE_PATH) {
            pl->mStatus.mStepsLeft=0;
            pl->mStatus.mMovingAgain=pl->mStatus.mBackward=0;
            g->mPlayers[p].mDepth=0;
            g->mTestCollapse&=~(1<<p);
            g->mCaveFlags&=~(0x10<<p);
            xPlacePlayer(island, pl, p, s, pm->getTurnPlayer()==pl);
        }
        else
            WP_LOG("debug command: no space %d", g->mCommandSpace);
    } else if (cmd == X_CMD_VOLCANO) {
        // Queue for this player's next pre-roll hook, never warp during calc.
        g->mCaveFlags |= (u8)(0x10 << p);
        WP_LOG("volcano test queued for player %d", p);
    } else if (cmd == X_CMD_TURN && pm && !g->mDebug.mSoloTest) {
        // Never repeat an already played slot or wrap the last slot to P1.
        if((u32)island->mTurnIdx>=WPX_PLAYERS-1 || pm->mTurnIdx!=island->mTurnIdx) return;
        unsigned seen=0;
        for(int i=0;i<WPX_PLAYERS;++i) {
            int id=pm->mTurnOrder[i];
            if((u32)id>=WPX_PLAYERS || (seen & (1u<<id))) return;
            seen|=1u<<id;
        }
        u32 next=island->mTurnIdx+1;
        for (u32 i = next; i < WPX_PLAYERS; i++) {
            if (pm->mTurnOrder[i] != p)
                continue;
            s32 keep = pm->mTurnOrder[next];
            pm->mTurnOrder[next] = p;
            pm->mTurnOrder[i] = keep;
            WP_LOG("debug command: player %d plays next (slot %d)", p, next);
            break;
        }
    }
}

// Poll the remote only during a human payout, after the board is ready.
static bool volcanoButton(int p);
void xMultiplyRoll(DiceRoller* roller) {
    if (sLuckyFor < 0 || !roller || roller->mPlayer != sLuckyFor || roller->mDieNum != 2)
        return;
    roller->mDoublesAllowed = 0;
    // COUNT adds the two settled values and immediately notifies the board.
    // Seed the accumulator so even that first notification sees the product.
    if (roller->mState == DiceRoller::STATE_COUNT && roller->mDice.size() == 2) {
        if(!roller->mDice[0].mDice || !roller->mDice[1].mDice) return;
        int a = roller->mDice[0].mDice->mValue;
        int b = roller->mDice[1].mDice->mValue;
        roller->mRollTotal = a * b - a - b;
    } else if (roller->mState >= DiceRoller::STATE_RESULT) {
        // DiceNumber adds the displayed fields internally. Use its single
        // number animation, which supports two digits in the first slot.
        if (roller->mDieValues[1] > 0) {
            int a = roller->mDieValues[0], b = roller->mDieValues[1];
            roller->mRollTotal = a * b;
            roller->mDieValues[0] = (s8)roller->mRollTotal;
            roller->mDieValues[1] = 0;
            WP_LOG("lucky: %d x %d = %d", a, b, roller->mRollTotal);
        }
    }
}

// Run after Lucky Die has resolved its product. Doubles finish before RESULT.
void xWeatherRoll(DiceRoller* roller) {
    if(sWeatherPlayer<0 || !roller || roller->mPlayer!=sWeatherPlayer) return;
    int state=roller->mState;
    const bool doubles=roller->mIsDoubles || sBonusRoll;
    if(doubles) {
        // DiceNumber2 owns the pair and its closing animation. PAL must
        // reach SHOW_DICE to append the bonus face and retire this panel.
        // Never send a doubles roll to DONE_HIDDEN or show a second number.
        DiceNumber2* pair=roller->mNumber2;
        if(state==DiceRoller::STATE_RESULT && pair &&
           pair->mState==DiceNumber2::STATE_WAIT_THIRD && roller->mDieNum==1) {
            int face=roller->mDieValues[0], subtotal=pair->mTotal;
            if(subtotal>=2 && subtotal<=12 && !(subtotal&1) &&
               face>=1 && face<=6 && roller->mRollTotal==face)
                roller->mRollTotal=subtotal+face;
        }
    } else if(sWeather==FOG && state>=DiceRoller::STATE_COUNT) {
        for(u32 i=0;i<roller->mDice.size();++i) {
            Dice* d=roller->mDice[i].mDice;
            if(d) d->setVisible(false);
        }
        // The mystery cubes stay visible through the throw and bounce.
        // Only ordinary rolls defer the number until movement.
        if(state==DiceRoller::STATE_RESULT && roller->mShowResult) {
            roller->mShowResult=0;
            sFogHidden=true;
        }
    }
    if(sBoost && state>=DiceRoller::STATE_RESULT && roller->mRollTotal>0) {
        roller->mRollTotal+=sBoost;
        if(doubles && roller->mNumber2) {
            // DiceNumber2 already holds the first pair. PAL adds the actual
            // third face at RESULT, so only adjust the accumulated subtotal.
            roller->mNumber2->mTotal=roller->mRollTotal-
                (state==DiceRoller::STATE_RESULT ? roller->mDieValues[0] : 0);
        } else {
            roller->mDieValues[0]=(s8)roller->mRollTotal;
            roller->mDieValues[1]=roller->mDieValues[2]=0;
        }
        sBoost=0;
    }
}

WP_EXPORT void X_calc(Island* island) {
    XGame* g = sGame;
    if (!g || !island)
        return;
    if(island->mFinalRankingShown || island->mGameOver) {
        restoreFogNumber(island->mPlayerManager);
        xCavernHide();
        xWeatherCave(true);
        retireDebug();
        xBoardDetach();
        return;
    }
    XDebug* d = &g->mDebug;
    if(d->mMagic!=WPX_MAGIC) return;
    PlayerManager* pm = island->mPlayerManager;
    if (pm == 0 || pm->mPlayers.size() != WPX_PLAYERS)
        return;
    d->mHeartbeat++;
    d->mRound = island->mRound;
    if (sClimber)
        xAdvanceClimb();
    xCavernTick(island);
    // Dice_rollThrown is a human input hook. CPUs skip it. Disable the
    // two-die bonus before COUNT on a three-die movement roll for both.
    DiceRoller* roller=pm->mDiceRoller;
    if(roller && (u32)sWeatherPlayer<WPX_PLAYERS && roller->mPlayer==sWeatherPlayer &&
       sThirdDie[sWeatherPlayer]!=DIE_NONE && roller->mDieNum==3 &&
       roller->mState>=DiceRoller::STATE_START && roller->mState<=DiceRoller::STATE_COUNT)
        roller->mDoublesAllowed=0;
    if (sLuckyFor >= 0)
        xMultiplyRoll(pm->mDiceRoller);
    xWeatherRoll(pm->mDiceRoller);
    xWeatherAnimate(island);
    if (sPayoutPlayer >= 0 && volcanoButton(sPayoutPlayer)) {
        g->mCaveFlags |= (u8)(0x10 << sPayoutPlayer);
        sPayoutPlayer = -1;
    }
    static bool sReadyLogged;
    if (!sReadyLogged) {
        sReadyLogged = true;
        WP_LOG("calc: players ready (frame %d)", d->mHeartbeat);
    }
    u32 turn = (u32)island->mTurnIdx;
    d->mTurnPlayer = turn < WPX_PLAYERS ? (u8)pm->mTurnOrder[turn] : 0xFF;
    for (int i = 0; i < WPX_PLAYERS; i++) {
        Player* pl = pm->mPlayers[i];
        Space* s = pl != 0 ? pl->mStatus.mSpace : 0;
        d->mSpaceIdx[i] = s != 0 ? (s16)s->mIdx : -1;
    }
    xRefreshSpaces(island->mSpaceManager, *d);
    // Warping repositions all four bodies. Wait for turn preparation.
    if(g->mCommand && g->mCommand!=X_CMD_WARP) xDebugCommand(island);
}
WP_CHECK(Island_calc, X_calc);

WP_EXPORT bool X_minigamePick(const std::vector<int>* list, int* pick) {
    XGame* g = sGame;
    if (!list || !pick || g == 0 || g->mDebug.mForceMinigame == 0)
        return false;
    int want = g->mDebug.mForceMinigame;
    for (u32 i = 0; i < list->size(); i++) {
        if ((*list)[i] == want) {
            *pick = want;
            WP_LOG("debug: forced minigame %d", want);
            return true;
        }
    }
    WP_LOG("debug: minigame %d not in this draw (%d minigames)", want, (int)list->size());
    return false;
}
WP_CHECK(Minigame_pick, X_minigamePick);

// The first draw returns through the normal board setup. Subsequent
// turns stay on the board, so the draw never repeats.
WP_EXPORT bool X_skipMinigame(int mode) {
    if (!sGame || !sGame->mDebug.mSoloTest)
        return false;
    for (int i = 0; i < WPX_PLAYERS; ++i)
        GameData::setPlayerResult(i, i);
    WP_LOG("solo: bypass minigame mode %d", mode);
    return true;
}
WP_CHECK(Minigame_skip, X_skipMinigame);

// The player's banner is already visible by the time turnStart runs.
WP_EXPORT void X_volcanoBanner(Player* player) {
    if(!sGame || !sTurnIsland || !player || sBanner==player) return;
    if(sBanner) {
        xCavernHide();
        sBanner=0;
    }
    int p=player->getIdx();
    if((u32)p>=WPX_PLAYERS) return;
    int depth=sGame->mPlayers[p].mDepth;
    Space* here=player->mStatus.mSpace;
    if(depth && here && here->hasFlag(SPACE_FLAG_CAVE)) {
        xCavernShow(sTurnIsland,player,depth);
        sBanner=player;
    }
}
WP_CHECK(Island_turnTelop,X_volcanoBanner);

WP_EXPORT void X_soloPrepared(Island* island) {
    if (!sGame || !island || !island->mPlayerManager)
        return;
    PlayerManager* pm=island->mPlayerManager;
    restoreFogNumber(pm);
    resetRoll();
    if(sGame->mDebug.mSoloTest) {
        island->mTurnIdx=0;
        pm->mTurnIdx=0;
    }
    sTurnIsland=island;
    sBanner=0;
    xCavernHide();
    if(pm->mPlayers.size()==WPX_PLAYERS && sGame->mCommand==X_CMD_WARP)
        xDebugCommand(island);
    if(pm->mPlayers.size()==WPX_PLAYERS)
        X_volcanoBanner(pm->getTurnPlayer());
}
WP_CHECK(Island_turnPrepared, X_soloPrepared);

// ---------------------------------------------------------------------------
// Minigame payout

WP_EXPORT void X_roundResults(IslandProc* proc) {
    if(!proc) return;
    if (sGame && sGame->mDebug.mSoloTest) {
        sBackFromMinigame = false;
        sGame->mPayoutPending = 0;
        proc->mSave.mTurnIdx = 0;
        // Skip round one's placement and rank-die tutorials.
        if (proc->mSave.mRound == 1)
            proc->mSave.mRound = 2;
        for (int i = 0; i < WPX_PLAYERS; ++i)
            proc->mSave.mPlayers[i].mTurnOrder = i;
        return;
    }
    if (!sBackFromMinigame) {
        WP_LOG("round results without a minigame: no payout");
        return;
    }
    XGame* g = xGame();
    if (g == 0)
        return;
    sWeather=g->mNextWeather && g->mNextWeather<=WEATHER_COUNT ?
        g->mNextWeather-1 : frandmod(WEATHER_COUNT);
    g->mNextWeather=0;
    g->mMeteorCount=0;
    g->mWeatherPlusOne=sWeather+1;
    sForecast=true;
    sStrike=sWeather==STORM ? frandmod(WPX_PLAYERS) : -1;
    xWeatherSpaces(sWeather==METEORS);
    g->mStrikePlusOne=sStrike+1;
    WP_LOG("forecast: %d strike %d",sWeather,sStrike);
    g->mPayoutPending = 0;
    for (int i = 0; i < WPX_PLAYERS; i++) {
        int place = proc->mSave.mPlayers[i].mTurnOrder;
        if (place < 0 || place >= WPX_PLAYERS)
            continue;
        XPlayer& xp = g->mPlayers[i];
        int before = xp.mTokens;
        xAddTokens(&xp, kPayout[place]*(sWeather==RAINBOW ? 2 : 1));
        g->mPayout[i] = (u8)(xp.mTokens - before);
        g->mPayoutPending |= 1 << i;
        WP_LOG("payout: player %d place %d +%d = %d", i, place, g->mPayout[i], xp.mTokens);
    }
    sBackFromMinigame = false;
}
WP_CHECK(Board_roundResults, X_roundResults);

// ---------------------------------------------------------------------------
// Items

// The player furthest ahead (fewest spaces left), other than `self`.
static int leaderExcept(Island* island, int self) {
    int best = -1, bestLeft = 0x7FFFFFFF;
    for (int i = 0; i < WPX_PLAYERS; i++) {
        if (i == self)
            continue;
        int left = island->getPlayerSpacesLeft(i);
        if (left < bestLeft) {
            bestLeft = left;
            best = i;
        }
    }
    return best;
}

// The snail's target: the user rolls a die with the other players' faces
// (like the tornado's). -1 when the roll cannot be made: the caller falls back
// to the leading rival.
static int xRollSnailTarget(Player* player, int p) {
    PlayerManager* pm = PlayerManager::getInstance();
    DiceRoller* roller = pm ? pm->mDiceRoller : 0;
    if (!roller)
        return -1;
    if ((u32)p>=WPX_PLAYERS) return -1;
    int others[WPX_PLAYERS - 1], count = 0;
    for (int i = 0; i < WPX_PLAYERS; i++)
        if (i != p)
            others[count++] = i;
    // PlayerManager already registered all four textures at board creation.
    // Like the UFO event, bind them to the live die, two sides per rival.
    if (roller->mFaceTextures.size() < WPX_PLAYERS)
        return -1;
    player->startEventRoll(DIE_PLAYER, DIE_NONE, -1);
    roller->setFaceDiePlayers(p, others[0], others[1], others[2]);
    f32 t = 0;
    while(roller->isDone()) {
        if(t>=1.f) return -1; // No new roll. A stale result can contain a valid face.
        t+=wpx::tick();
        NdProcess::sleepV();
    }
    t=0;
    while (!roller->isDone()) {
        // A human may leave the throw prompt up indefinitely.
        if (roller->mState != DiceRoller::STATE_WAIT_HIT || isCpu(p))
            t += wpx::tick();
        if (t >= 15.0f) {
            roller->cancelRoll();
            return -1;
        }
        NdProcess::sleepV();
    }
    int face = roller->getDieValue(0);
    if ((u32)face >= 6)
        return -1;
    WP_LOG("snail die: face %d targets player %d", face, others[face / 2]);
    // Hold the landed face so the rival can be read before the cutscene.
    for (f32 h = 0; h < 0.8f; h += wpx::tick())
        NdProcess::sleepV();
    return others[face / 2];
}

void xSlimeGag(Player*, Camera*);

void xSlimeCutscene(Island* island, Player* user, int victim) {
    PlayerManager* pm = PlayerManager::getInstance();
    if(!island || !user || (u32)victim>=WPX_PLAYERS) return;
    Player* v = pm ? pm->getPlayer(victim) : 0;
    Space* dest = v ? v->getSpace() : 0;
    Space* home = user->getSpace();
    if (!dest || !home || !island->mCameras.size() || !island->boardCamera())
        return;
    const int owner=user->getIdx();
    const bool homeCave=home->hasFlag(SPACE_FLAG_CAVE) || home->hasFlag(SPACE_FLAG_CAVE_START);
    const bool awayCave=dest->hasFlag(SPACE_FLAG_CAVE) || dest->hasFlag(SPACE_FLAG_CAVE_START);
    const int homeDepth=sGame && homeCave && (u32)owner<WPX_PLAYERS ? sGame->mPlayers[owner].mDepth : 0;
    const int awayDepth=sGame && awayCave ? sGame->mPlayers[victim].mDepth : 0;
    Camera* cam = island->boardCamera();
    Player* follow = island->mCameraPlayer;
    Space* previous = island->mCameraSpace;
    cam->pushPose();
    NdFade::fadeOutBlack(true, .15f);
    // Island::calc otherwise retargets the thrower every frame.
    island->mCameraPlayer = 0;
    // A deep turn conceals every rival each frame. Suspend it while away.
    if(homeDepth) xCavernHide();
    if(homeCave!=awayCave) island->setCaveView(awayCave,1);
    island->mCameraSpace = dest;
    island->moveCameraToSpace(dest, 1);
    if(awayDepth) xCavernShow(island,v,awayDepth);
    if (!awayCave && island->mIslandMap) {
        island->mIslandMap->showSpaceAreas(dest, 1);
        island->mIslandMap->showSpaceBg(dest, 1);
    }
    NdProcess::sleepV();
    WP_LOG("slime camera: player %d space %d", victim, dest->getIdx());
    NdFade::fadeInBlack(false, .15f);
    xSlimeGag(v, cam);
    NdFade::fadeOutBlack(true, .15f);
    if(awayDepth) xCavernHide();
    if(homeCave!=awayCave) island->setCaveView(homeCave,1);
    island->moveCameraToSpace(home, 1);
    if(homeDepth) xCavernShow(island,user,homeDepth);
    if (!homeCave && island->mIslandMap) {
        island->mIslandMap->showSpaceAreas(home, 1);
        island->mIslandMap->showSpaceBg(home, 1);
    }
    cam->popPose(0);
    cam->snapToGoal();
    island->mCameraPlayer = follow;
    island->mCameraSpace = previous;
    NdProcess::sleepV();
    NdFade::fadeInBlack(true, .15f);
}

static void useItem(Island* island, Player* player, XGame* g, int p, int item) {
    XPlayer* xp = &g->mPlayers[p];
    XHostMessage("m001_907").player(p).message(xItemName(item)).wait();
    if (item == ITEM_SNAIL) {
        int target = xRollSnailTarget(player, p);
        if (target < 0)
            target = leaderExcept(island, p);
        if((u32)target>=WPX_PLAYERS || target==p) return;
        g->mPlayers[target].mCursed = 1;
        xSlimeCutscene(island, player, target);
        XHostMessage("m001_908").player(p).player(target).wait();
        WP_LOG("player %d slimed player %d", p, target);
        return;
    }
    xp->mActive = (u8)item;
    WP_LOG("player %d uses item %d", p, item);
}

// Offers the player's items through the bag (B or 2 leaves); at most one is
// used per turn. CPU players take their first item without the bag.
static void offerItems(Island* island, Player* player, XGame* g, int p) {
    XPlayer* xp = &g->mPlayers[p];
    if (xp->mActive != ITEM_NONE)
        return; // an item chosen mid-roll is still waiting for its roll
    int slot = -1;
    if (isCpu(p)) {
        for (int i = 0; i < WPX_SLOTS && slot < 0; i++)
            if (xp->mItems[i] > ITEM_NONE && xp->mItems[i] < ITEM_NUM)
                slot = i;
    } else {
        slot = xVisitBag(p, *xp);
    }
    if ((u32)slot >= WPX_SLOTS || !xp->mItems[slot] || xp->mItems[slot]>=ITEM_NUM)
        return;
    int item = xp->mItems[slot];
    xp->mItems[slot] = ITEM_NONE;
    useItem(island, player, g, p, item);
}

static bool volcanoButton(int p) {
    if (isCpu(p))
        return false;
    int channel = GameData::getPlayerPad(p);
    NdKPad* pad = (u32)channel < WPX_PLAYERS ? NdPadMan::getKPad(channel) : 0;
    return pad && pad->getHold(WPAD_BUTTON_1);
}

// PAL can list the same edge twice (18 -> 19). Only distinct targets
// constitute a fork. Path nodes aren't playable starting spaces.
static Space* directSkull(Space* from) {
    if (!from || from->mType == SPACE_PATH || !from->mNext.size() ||
        from->hasFlag(SPACE_FLAG_CAVE) || from->hasFlag(SPACE_FLAG_CAVE_START))
        return 0;
    Space* dest = from->mNext[0];
    if (!dest || dest->mType != SPACE_SKULL)
        return 0;
    for (u32 i = 1; i < from->mNext.size(); ++i)
        if (from->mNext[i] != dest)
            return 0;
    return dest;
}

static bool startVolcanoTest(Island* island, Player* player, int p) {
    SpaceManager* sm = SpaceManager::getInstance();
    Space* before = sm ? sm->getSpaceByIdx(18) : 0;
    Space* skull = directSkull(before);
    if (sm && !skull) {
        // Resolve a direct path on the loaded board if its IDs differ.
        for (u32 i = 0; i < sm->mSpaces.size(); ++i) {
            Space* s = sm->mSpaces[i];
            Space* next = directSkull(s);
            if (next) {
                before = s;
                skull = next;
                break;
            }
        }
    }
    if (!skull || !island->mIslandMap) {
        WP_LOG("volcano test: route found %d, map present %d", skull != 0, island->mIslandMap != 0);
        XHostMessage("m001_915").wait();
        return false;
    }
    XHostMessage("m001_914").wait();
    NdFade::fadeOutBlack(true, .2f);
    player->mStatus.mStepsLeft = 0;
    xPlacePlayer(island, player, p, before);
    island->mIslandMap->showSpaceAreas(before, 1);
    island->mIslandMap->showSpaceBg(before, 1);
    NdProcess::sleepV();
    NdFade::fadeInBlack(true, .2f);
    sTestRoll = p;
    WP_LOG("volcano test: player %d ready on %d before skull %d", p, before->mIdx, skull->mIdx);
    return true;
}

static void weatherLoss(XPlayer& xp,int p,int amount,const char* message) {
    int before=xp.mTokens;
    xAddTokens(&xp,-amount);
    XHostMessage(message).player(p).number(before-xp.mTokens).wait();
}

WP_EXPORT void X_turnStart(Island* island, Player* player) {
    XGame* g = xGame();
    if (!g || !player || !island)
        return;
    int p = player->getIdx();
    if ((u32)p >= WPX_PLAYERS)
        return;
    restoreFogNumber(island->mPlayerManager);
    sTurnIsland = island;
    sClimber = 0;
    sClimbRoll = 0;
    sGate = 0;
    sBanner = 0;
    xCavernHide();
    XPlayer& turn = g->mPlayers[p];
    if (turn.mDepth) {
        Space* here = player->getSpace();
        if (!here || !here->hasFlag(SPACE_FLAG_CAVE))
            turn.mDepth = 0; // special escape or debug warp
        else {
            // Use a neutral, non-event anchor even for a pre-update save.
            if (here->mIdx != 123) {
                SpaceManager* sm = SpaceManager::getInstance();
                Space* anchor = sm ? sm->getSpaceByIdx(123) : 0;
                if (anchor && anchor->mType == SPACE_BLANK && anchor->hasFlag(SPACE_FLAG_CAVE)) {
                    player->mStatus.mStepsLeft = 0;
                    xPlacePlayer(island, player, p, anchor);
                } else {
                    turn.mDepth = 0;
                }
            }
            if (turn.mDepth)
                xCavernShow(island, player, turn.mDepth);
        }
    }
    resetRoll();
    bool requested = volcanoButton(p);
    sSlippery=false;
    if(sResumeWeather) {
        sResumeWeather=false;
        xWeatherResume(island,player,sWeather);
    }
    if(sForecast) {
        sForecast=false;
        xWeatherStart(island,player,sWeather);
        XHostMessage(forecast[sWeather]).wait();
        xWeatherReturn(island);
    }
    if(sWeather==RAIN) {
        Space* tile=player->mStatus.mSpace;
        sSlippery=tile && tile->mType==SPACE_BLANK && tile->mFlags.size()==0 &&
            xSpaceKind(tile,g->mDebug.mAllShops!=0)==X_BLANK;
    }
    WP_LOG("turn start: player %d, payout pending %d", p, g->mPayoutPending);
    // Pay all four immediately, then present each award when the camera reaches
    // that player. Clear the bit before yielding so a repeated turn cannot replay it.
    if (g->mPayoutPending & (1 << p)) {
        g->mPayoutPending &= ~(1 << p);
        sPayoutPlayer = isCpu(p) ? -1 : p;
        xShowTokens(island, player, p, g->mPayout[p], g->mPlayers[p].mTokens, true, isCpu(p));
        sPayoutPlayer = -1;
    }
    const u8 testBit = (u8)(0x10 << p);
    const u8 collapseBit = (u8)(1 << p);
    if(sStrike==p) {
        sStrike=-1;
        g->mStrikePlusOne=0;
        weatherLoss(turn,p,3,"m001_937");
    }
    bool queueTest = requested || volcanoButton(p) || (g->mCaveFlags & testBit);
    if (queueTest || (g->mTestCollapse & collapseBit)) {
        g->mCaveFlags &= ~testBit;
        Space* current = player->getSpace();
        bool inside = current && (current->hasFlag(SPACE_FLAG_CAVE) || current->hasFlag(SPACE_FLAG_CAVE_START));
        if (inside && !turn.mDepth) {
            // Skip the alternate escape at 119. PAL 123 leads directly to
            // the regular cave goal, which runs the real collapse hook.
            g->mTestCollapse |= collapseBit;
            SpaceManager* sm = SpaceManager::getInstance();
            Space* last = sm ? sm->getSpaceByIdx(123) : 0;
            if (last && last->hasFlag(SPACE_FLAG_CAVE) && last->mNext.size() &&
                last->mNext[0] && last->mNext[0]->hasFlag(SPACE_FLAG_CAVE_GOAL)) {
                XHostMessage("m001_921").wait();
                NdFade::fadeOutBlack(true, .2f);
                player->mStatus.mStepsLeft = 0;
                xPlacePlayer(island, player, p, last);
                NdProcess::sleepV();
                NdFade::fadeInBlack(true, .2f);
                sTestRoll = p;
                return;
            }
        } else if (!inside) {
            g->mTestCollapse &= ~collapseBit;
            if (current && queueTest && startVolcanoTest(island, player, p)) {
                g->mTestCollapse |= collapseBit;
                return;
            }
        }
    }
    if (g->mPlayers[p].mCursed) {
        XHostMessage("m001_909").player(p).wait();
    } else
        offerItems(island, player, g, p);
    if (turn.mDepth)
        xCavernMeter(turn.mDepth);
}
WP_CHECK(Island_turnStart, X_turnStart);

WP_EXPORT void X_moveDice(int player, int* first, int* extra) {
    if ((u32)player>=WPX_PLAYERS || !first || !extra) return;
    if(sFogHidden) restoreFogNumber(PlayerManager::getInstance());
    sFogHidden=sTestFace=false;
    sLuckyFor = -1;
    sPairCheck=CHECK_OFF;
    sBonusRoll=false;
    XGame* g = xGame();
    if (g == 0)
        return;
    XPlayer* xp = &g->mPlayers[player];
    bool checkPair=g->mCheckDoubles==player+1;
    if(checkPair) g->mCheckDoubles=0;
    sThirdDie[player] = DIE_NONE;
    sWeatherPlayer=-1;
    sBoost=0;
    if (sTestRoll == player) {
        *first = DIE_NORMAL;
        *extra = DIE_NONE;
        sTestFace = true;
        return;
    }
    sWeatherPlayer=player;
    sBoost=sWeather==TAILWIND ? 2 : sSlippery ? 1 : 0;
    if (xp->mCursed) {
        *first = DIE_BRONZE;
        *extra = DIE_NONE;
        xp->mCursed = 0;
        WP_LOG("player %d snail roll", player);
        return;
    }
    switch (xp->mActive) {
    case ITEM_EXTRA_DIE:
        // Exactly two dice, all normal 1-6: the rank die is upgraded, not added to.
        *first = *extra = DIE_NORMAL;
        if(checkPair) sPairCheck=CHECK_PAIR;
        sThirdDie[player] = DIE_NONE;
        break;
    case ITEM_TRIPLE:
        // Exactly three dice, all normal 1-6.
        *first = *extra = DIE_NORMAL;
        sThirdDie[player] = DIE_NORMAL;
        break;
    case ITEM_LUCKY_DIE:
        *first = *extra = DIE_NORMAL;
        sLuckyFor = (s8)player;
        break;
    }
    WP_LOG("player %d dice %d %d third %d (item %d)", player, *first, *extra, sThirdDie[player], xp->mActive);
}
WP_CHECK(Player_moveDice, X_moveDice);

WP_EXPORT void X_moveThirdDie(int player, int* kind) {
    if ((u32)player>=WPX_PLAYERS || !kind) return;
    if (sLuckyFor == player || sTestRoll==player ||
        (sGame && sGame->mPlayers[player].mActive==ITEM_EXTRA_DIE))
        *kind = DIE_NONE;
    else if (sThirdDie[player] != DIE_NONE)
        *kind = sThirdDie[player];
}
WP_CHECK(Player_moveThirdDie, X_moveThirdDie);

Dice* xMultiplierDie(int idx);
Dice* xMistDie(int idx,int kind);
WP_EXPORT void X_diceCreate(int player, int i, int kind, int idx, Dice** dice) {
    if(!dice || *dice) return;
    if(sWeather==FOG && player>=0 && player==sWeatherPlayer &&
       kind>=DIE_NORMAL && kind<=DIE_BRONZE) {
        *dice=xMistDie(idx,kind);
        if(*dice) return;
    }
    if (sLuckyFor >= 0 && player == sLuckyFor && i == 0 && kind == DIE_NORMAL)
        *dice = xMultiplierDie(idx);
}
WP_CHECK(Dice_create, X_diceCreate);

WP_EXPORT void X_doublesKind(int player, int*) {
    if(player<0 || player!=sWeatherPlayer) return;
    sBonusRoll=true;
    if(sPairCheck==CHECK_PAIR) sPairCheck=CHECK_BONUS;
}
WP_CHECK(Dice_doublesKind, X_doublesKind);

WP_EXPORT void X_diceFace(int idx, int* face) {
    if(!face) return;
    // Force physical faces only in an explicitly armed, two-normal-die
    // movement test. Let PAL detect the pair and start its own bonus roll.
    if(sPairCheck!=CHECK_OFF && sWeatherPlayer>=0) {
        *face=sPairCheck==CHECK_PAIR ? 4 : 3;
        WP_LOG("QA double P%d die %d value %d",sWeatherPlayer+1,idx,*face==4 ? 1 : 4);
        return;
    }
    if (sTestFace && idx == 0) {
        *face = 4; // Normal die face indices 0..5 show 2,5,3,4,1,6.
        sTestFace = false;
        return;
    }
}
WP_CHECK(Dice_face, X_diceFace);

// The game's doubles bonus only knows the two-dice roll: with the mod's third
// die it detects a pair and drops that die from the count. No doubles then.
WP_EXPORT void X_diceThrown(DiceRoller* roller) {
    if (!roller)
        return;
    int p = roller->mPlayer;
    if(p!=sWeatherPlayer) return;
    if (p == sLuckyFor)
        roller->mDoublesAllowed = 0;
    if ((u32)p < WPX_PLAYERS && sThirdDie[p] != DIE_NONE) {
        roller->mDoublesAllowed = 0;
        WP_LOG("dice thrown: player %d, no doubles with the third die", p);
    }
}
WP_CHECK(Dice_rollThrown, X_diceThrown);

WP_EXPORT void X_moveRolled(int player) {
    if ((u32)player>=WPX_PLAYERS) return;
    if(sWeatherPlayer>=0 && sWeatherPlayer!=player) return;
    XGame* g = xGame();
    if (g == 0)
        return;
    if(sWeather==FOG && player==sWeatherPlayer) {
        PlayerManager* pm=PlayerManager::getInstance();
        DiceRoller* r=pm ? pm->mDiceRoller : 0;
        if(r && r->mPlayer==player)
            WP_LOG("fog P%d doubles %d total %d state %d",player+1,r->mIsDoubles || sBonusRoll,r->mRollTotal,r->mState);
    }
    if(sFogHidden) {
        PlayerManager* pm=PlayerManager::getInstance();
        DiceRoller* roller=pm ? pm->mDiceRoller : 0;
        if(roller && roller->mPlayer==player && sWeatherPlayer==player) {
            restoreFogNumber(pm);
            if(roller->mNumber) roller->showNumber(roller->mRollTotal,1,0,0);
        }
        sFogHidden=false;
    }
    resetRoll();
    g->mPlayers[player].mActive = ITEM_NONE;
    // Only completed steps change depth. Never apply the whole roll up front.
    if (g->mPlayers[player].mDepth && g->mPlayers[player].mDepth != kCleared) {
        PlayerManager* pm = PlayerManager::getInstance();
        DiceRoller* roller = pm ? pm->mDiceRoller : 0;
        sClimbRoll = roller ? roller->getRollTotal() : 0;
    }
}
WP_CHECK(Player_moveRolled, X_moveRolled);

// ---------------------------------------------------------------------------
// Deeper Volcano

// The normal path from 123 leads straight to the cave goal. Hold that
// prepared path until the last pad. PAL's reserved state leaves the model
// animating but doesn't run updateWalk or dispatch a space event.
WP_EXPORT void X_climbStep(Player* player) {
    if (!sGame || !sTurnIsland || !player || !player->mStatus.mSpace ||
        player->mStatus.mSpace->mIdx != 123)
        return;
    int p = player->getIdx();
    if ((u32)p >= WPX_PLAYERS)
        return;
    int depth = sGame->mPlayers[p].mDepth;
    if (!depth || depth == kCleared || sClimber)
        return;
    if (sClimbRoll <= 0) {
        // A leftover step from the original collapse cannot move the player.
        player->mStatus.mStepsLeft = 0;
        player->mStatus.mState = Player::STATE_STOP;
        return;
    }
    if (sClimbRoll > depth)
        sClimbRoll = depth;
    sClimber = player;
    // The stock minimap and turn order describe the ordinary volcano.
    sTurnIsland->setTurnHudVisible(false,1);
    sStepPhase = 0;
    player->mStatus.mState = Player::STATE_RESERVED;
    player->mStatus.mStepsLeft = sClimbRoll;
}
WP_CHECK(Player_step, X_climbStep);

// The active roll stays suspended, including a roll ending on the gate.
static bool gateCleared(int p) {
    float dt=wpx::tick();
    if(sGate==1) {
        float cursor=-174+348*(sSweep<=1 ? sSweep : 2-sSweep);
        bool inside=cursor>=sTarget-38 && cursor<=sTarget+38;
        bool press=false;
        if(isCpu(p)) {
            press=inside && cursor>=sTarget;
        } else {
            int channel=GameData::getPlayerPad(p);
            NdKPad* pad=(u32)channel<WPX_PLAYERS ? NdPadMan::getKPad(channel) : 0;
            press=pad && (pad->getTrig(-1)&WPAD_BUTTON_A);
        }
        if(press) {
            sGate=inside ? 3 : 2;
            sPause=.65f;
        }
        sSweep+=dt*.75f;
        if(sSweep>=2) sSweep-=2;
        // Judge the position visible when A was pressed. Freeze it on feedback.
        if(!press) cursor=-174+348*(sSweep<=1 ? sSweep : 2-sSweep);
        xGateHud(sGate,cursor,sTarget);
        return false;
    }
    sPause-=dt;
    if(sPause>0) return false;
    if(sGate==2) {
        sGate=1;
        sSweep=0;
        xGateHud(1,-174,sTarget);
        return false;
    }
    sGate=0;
    xGateHud(0,0,0);
    return true;
}

static void finishClimbRoll(Player* player,bool exit) {
    sClimber=0;
    if(sTurnIsland) sTurnIsland->setTurnHudVisible(true,1);
    if(exit) {
        player->mStatus.mStepsLeft=1;
        player->mStatus.mState=Player::STATE_WALK;
    } else {
        player->setIdle(1);
        player->mStatus.mState=Player::STATE_STOP;
    }
}

void xAdvanceClimb() {
    Player* player = sClimber;
    if (!player || !sGame)
        return;
    int p = player->getIdx();
    if ((u32)p >= WPX_PLAYERS || player->mStatus.mState != Player::STATE_RESERVED) {
        sClimber = 0;
        sGate=0;
        xGateHud(0,0,0);
        if(sTurnIsland) sTurnIsland->setTurnHudVisible(true,1);
        return;
    }
    int depth = sGame->mPlayers[p].mDepth;
    if(sGate) {
        if(!gateCleared(p)) return;
        if(sClimbRoll || depth==kCleared)
            player->model().changeMotion(Player::MOTION_RUN,0,.1f,true,false);
        if(!sClimbRoll) finishClimbRoll(player,depth==kCleared);
        return;
    }
    sStepPhase += wpx::tick() * 4.0f;
    if (sStepPhase < 1) {
        xCavernProgress(100-depth+sStepPhase, true);
        return;
    }
    sStepPhase -= 1;
    u8 remaining = depth == 1 ? kCleared : (u8)(depth - 1);
    sGame->mPlayers[p].mDepth = remaining;
    xCavernMeter(remaining);
    int left = --sClimbRoll;
    player->mStatus.mStepsLeft = left;
    xCavernProgress(101-depth, left > 0);
    PlayerManager* pm = sTurnIsland->mPlayerManager;
    DiceRoller* roller = pm ? pm->mDiceRoller : 0;
    if (roller && roller->mNumber) {
        if (left > 0)
            roller->showNumber(left, 1, 0, 1);
        else
            roller->hideNumber();
    }
    int progress=101-depth;
    if(progress%10==0) {
        sGate=1;
        sSweep=0;
        sTarget=((progress/10*3)%5-2)*42.0f;
        // setIdle also writes STATE_IDLE on PAL, cancelling the next climb tick.
        player->model().changeMotion(Player::MOTION_IDLE,0,.1f,true,false);
        xGateHud(1,-174,sTarget);
        return;
    }
    if(!left) finishClimbRoll(player,false);
}

WP_EXPORT bool X_climbStopped(Player* player, Space* space) {
    if (!sGame || !player || !space || space->mIdx != 123)
        return false;
    int p = player->getIdx();
    if ((u32)p < WPX_PLAYERS && sGame->mPlayers[p].mDepth && sGame->mPlayers[p].mDepth != kCleared)
        return true;
    return false;
}
WP_CHECK(Player_stopped, X_climbStopped);

WP_EXPORT bool X_caveGoal(Player* player, Space* space) {
    XGame* g = xGame();
    Island* island = sTurnIsland;
    if (!g || !player || !island || !space || !space->hasFlag(SPACE_FLAG_CAVE_GOAL))
        return false;
    int p = player->getIdx();
    if ((u32)p >= WPX_PLAYERS)
        return false;
    u8& depth = g->mPlayers[p].mDepth;
    if (depth == kCleared) {
        depth = 0;
        xCavernCloseMeter();
        XHostMessage("m001_920").wait();
        NdFade::fadeOutBlack(true,.20f);
        xCavernHide();
        NdProcess::sleepV();
        NdFade::fadeInBlack(true,.20f);
        return false;
    }
    bool first = depth == 0;
    const u8 collapseBit = (u8)(1 << p);
    if (first && !(g->mTestCollapse & collapseBit) && !(g->mCaveFlags & 1) && frandmod(4) != 0)
        return false;
    SpaceManager* sm = SpaceManager::getInstance();
    Space* landing = sm ? sm->getSpaceByIdx(123) : 0;
    if (!landing || !landing->hasFlag(SPACE_FLAG_CAVE) || landing->mType != SPACE_BLANK) {
        depth = 0;
        return false;
    }
    if (first) {
        g->mTestCollapse &= ~collapseBit;
        g->mCaveFlags &= ~1;
        depth = 100;
    }
    WP_LOG("volcano: player %d drop, depth %d", p, depth);
    island->setTurnHudVisible(false, 1);
    // The movement number belongs to DiceRoller, outside the turn HUD.
    PlayerManager* pm = PlayerManager::getInstance();
    DiceRoller* roller = pm ? pm->mDiceRoller : 0;
    if (roller && roller->mNumber)
        roller->hideNumber();
    player->mStatus.mStepsLeft = 0;
    player->mStatus.mMovingAgain = 0;
    player->mStatus.mBackward = 0;
    cs::Model& model = player->model();
    model.changeMotion(Player::MOTION_SURPRISED, 0, .1f, false, false);
    if (first)
        XHostMessage("m001_917").wait();
    model.changeMotion(Player::MOTION_TUMBLE, 0, .08f, false, false);
    NdFade::fadeOutBlack(true, .32f);
    xPlacePlayer(island, player, p, landing);
    xCavernShow(island, player, depth);
    NdProcess::sleepV();
    model.changeMotion(Player::MOTION_CRASH, 0, .05f, false, false);
    NdFade::fadeInBlack(true, .25f);
    model.changeMotion(Player::MOTION_DIZZY, 0, .1f, false, false);
    if (first)
        XHostMessage("m001_918").wait();
    else
        XHostMessage("m001_919").number(depth).wait();
    return true;
}
WP_CHECK(CaveGoal_enter, X_caveGoal);
WP_EXPORT bool X_caveJumpGoal(Player* player, Space* space) {
    return X_caveGoal(player, space);
}
WP_CHECK(SpacePlusMinus_goal, X_caveJumpGoal);

// ---------------------------------------------------------------------------
// Token, Shop and Back to Start spaces

void* xCraneStart(Player*);
void xCranePose(void*, Player*, f32 lift, f32 grip, f32 yaw);
void xCraneEnd(void*);
void xCraneCarry(void*, Player*, bool);
void xEscape(void*, Island*, Player*);

// Sends the player back to the board's start space, with a short cutscene:
// surprised, grabbed by a claw, dragged back to the start, then dizzy.
static void xReturnToStart(Island* island, Player* player, int p) {
    SpaceManager* sm = SpaceManager::getInstance();
    Space* start = sm ? sm->getStartSpace() : 0;
    Space* from = gWpLandedSpace;
    if (!start) {
        WP_LOG("back to start: no start space");
        return;
    }
    WP_LOG("back to start: player %d from space %d", p, from ? from->getIdx() : -1);
    cs::Model& model = player->model();
    island->setTurnHudVisible(false, 1);
    XHostMessage("m001_911").player(p).wait();
    void* claw = xCraneStart(player);
    xEscape(claw, island, player);
    // A second board walk can trigger a challenge after the turn is over.
    // Carry the model only. setSpace starts walking if any steps remain.
    xCraneCarry(claw, player, true);
    NdFade::waitFade();
    player->mStatus.mStepsLeft = 0;
    player->mStatus.mMovingAgain = 0;
    player->mStatus.mBackward = 0;
    xPlacePlayer(island, player, p, start);
    // A camera snap skips the normal walking transition. Refresh both
    // scenery layers as prepareTurn does before revealing the new space.
    if (island->mIslandMap) {
        island->mIslandMap->showSpaceAreas(start, 1);
        island->mIslandMap->showSpaceBg(start, 1);
        NdProcess::sleepV();
    }
    PlayerManager* pm = PlayerManager::getInstance();
    if (pm)
        pm->updateRanks(0);
    WP_LOG("back to start: placed on %d, steps %d", player->mStatus.mSpaceIdx, player->mStatus.mStepsLeft);
    NdFade::fadeInBlack(false, 0.20f);
    xCraneCarry(claw, player, false);
    model.changeMotion(Player::MOTION_LAND, 0, 0.06f, false, false);
    for (f32 t = 0; t < 0.55f; t += wpx::tick()) {
        f32 lift = wpx::unit((t-0.15f)/0.4f);
        xCranePose(claw, player, 6*lift*lift, 1-wpx::ease(wpx::unit(t/0.2f)), 0);
        NdProcess::sleepV();
    }
    xCraneEnd(claw);
    model.changeMotion(Player::MOTION_DIZZY, 0, 0.15f, false, false);
    XHostMessage("m001_912").player(p).wait();
    // Same disappointed crowd as a failed cliff challenge.
    ConfettiManager::addCrowd(0, 64, 36, 12, 1.0f);
    model.changeMotion(Player::MOTION_DISAPPOINTED, 0, 0.2f, false, false);
    for (f32 t = 0; t < 3.0f && (t < 0.85f || ConfettiManager::isBusy()); t += wpx::tick())
        NdProcess::sleepV();
    WP_LOG("back to start: player %d now on %d", p, player->mStatus.mSpaceIdx);
}

WP_EXPORT void X_turnEnd(Island* island, Player* player) {
    // Keep the course until the map switches views under the fade.
    xCavernCloseMeter();
    XGame* g = xGame();
    if (!g || !player || !island)
        return;
    int p = player->getIdx();
    if ((u32)p >= WPX_PLAYERS)
        return;
    restoreFogNumber(island->mPlayerManager);
    resetRoll();
    g->mPlayers[p].mActive=ITEM_NONE;
    Space* s = gWpLandedSpace;
    if (g->mDebug.mSoloTest && island->mPlayerManager) {
        // PAL advances the island counter first, then calls nextTurn(),
        // which wraps the manager's final slot to P1. Keep all four
        // player IDs unique for camera, placement, and ranking code.
        island->mTurnIdx = 0;
        island->mPlayerManager->mTurnIdx = WPX_PLAYERS - 1;
        island->mMinigameSpacePending = 0;
        // The native versus check compares the current tile to this
        // pointer immediately after the hook. Keep our landing locally.
        if (s && s->mType == SPACE_VERSUS)
            gWpLandedSpace = 0;
    }
    if (g->mPlayers[p].mDepth)
        return;
    int force = g->mDebug.mForceLanding;
    // A forced jump can already be fading to the next turn here. There is
    // no interactive landing, so don't open a shop behind the black screen.
    if (!s) {
        if (force != FORCE_NONE)
            WP_LOG("debug: waiting for a landing after player %d's event", p);
        return;
    }
    g->mDebug.mForceLanding = FORCE_NONE;
    WP_LOG("turn end: player %d on space %d, forced %d", p, s->getIdx(), force);
    XSpaceKind kind = force == FORCE_SHOP ? X_SHOP : force == FORCE_TOKEN ? X_TOKEN :
                      force == FORCE_BACK ? X_BACK : xLandingKind(s, g->mDebug.mAllShops != 0);
    if (kind == X_METEOR) {
        weatherLoss(g->mPlayers[p],p,4,"m001_938");
        return;
    }
    if (kind == X_BACK) {
        xReturnToStart(island, player, p);
        return;
    }
    if (kind == X_SHOP) {
        xVisitShop(p, g->mPlayers[p], isCpu(p));
        return;
    }
    if (kind == X_TOKEN) {
        XPlayer& xp = g->mPlayers[p];
        int before = xp.mTokens;
        xAddTokens(&xp, kTokenSpace*(sWeather==RAINBOW ? 2 : 1));
        xShowTokens(island, player, p, xp.mTokens - before, xp.mTokens, false, isCpu(p));
    }
}
WP_CHECK(Island_turnEnd, X_turnEnd);
