// Wii Party X: the game-in-progress state shared by every source of the board module (mr001).
// The layout is fixed (explicit padding, offsets noted): tools/wpx_debug.py reads and writes it in
// Dolphin's memory. Change both together.
#ifndef WPX_STATE_HPP
#define WPX_STATE_HPP

#include "types.h"

enum { WPX_PLAYERS = 4, WPX_SLOTS = 3, WPX_TOKEN_MAX = 999 };

enum XItem {
    ITEM_NONE,
    ITEM_EXTRA_DIE, // +1 normal die this turn
    ITEM_TRIPLE,    // three dice this turn
    ITEM_LUCKY_DIE, // first die multiplies the second
    ITEM_SNAIL,     // the selected rival's next roll is a single 1-2 die
    ITEM_NUM
};

// The debug tool's mailbox: the tool finds the block by its two magic words.
enum { WPX_MAGIC = 0x57505844, WPX_DEBUG_VERSION = 2 }; // 'WPXD'

enum XForceLanding { FORCE_NONE, FORCE_TOKEN, FORCE_SHOP, FORCE_BACK };

// One-shot debug commands (XGame::mCommand), cleared by the mod when run.
enum XCommand { X_CMD_NONE, X_CMD_WARP, X_CMD_TURN, X_CMD_VOLCANO };

struct XDebug {
    u32 mMagic;         // 0x00 WPX_MAGIC
    u32 mMagicInv;      // 0x04 ~WPX_MAGIC
    u32 mVersion;       // 0x08 WPX_DEBUG_VERSION
    u32 mHeartbeat;     // 0x0C board frames (Island_calc)
    s32 mForceLanding;  // 0x10 XForceLanding: the next turn's end acts on any space, then back to none
    s32 mForceMinigame; // 0x14 minigame id picked whenever it is in a draw, 0: off
    u8 mAllShops;       // 0x18 every plain space is a shop
    u8 mTintShops;      // 0x19 shop spaces glow purple
    u8 mTurnPlayer;     // 0x1A written by the mod
    u8 mSoloTest;       // 0x1B welcome-screen Volcano Test only, persists across board reloads
    s16 mSpaceIdx[4];   // 0x1C written by the mod: each player's space, -1 unknown
    s32 mRound;         // 0x24 written by the mod
};                      // 0x28

struct XPlayer {
    u16 mTokens;          // 0x0
    u8 mItems[WPX_SLOTS]; // 0x2 XItem, ITEM_NONE = empty slot
    u8 mActive;           // 0x5 XItem used this turn, applied at the movement roll
    u8 mCursed;           // 0x6 next movement roll is a snail roll
    u8 mDepth;            // 0x7 ordinary 0, deep 1..100, cleared 255 until exit
};                        // 0x8

// wpBoardSave block: zeroed for each new game, kept across the round's minigame.
struct XGame {
    XDebug mDebug;                 // 0x00
    u8 mStarted;                   // 0x28 starting tokens given
    u8 mPayoutPending;             // 0x29 one bit per player still due an animation
    u8 mPayout[WPX_PLAYERS];       // 0x2A amount actually credited, including the wallet cap
    u8 mTestCollapse;              // 0x2E one bit per player awaiting a guaranteed cave collapse
    u8 mCaveFlags;                 // 0x2F bit 0 forces next fall, high bits queue skull tests
    XPlayer mPlayers[WPX_PLAYERS]; // 0x30
    u8 mCommand;                   // 0x50 XCommand, the debug tool writes it, the mod clears it
    u8 mCommandPlayer;             // 0x51
    s16 mCommandSpace;             // 0x52 space index for X_CMD_WARP
    // Extension after the PC mailbox. Survives a versus-space module reload.
    u8 mWeatherPlusOne, mStrikePlusOne, mMeteorCount, mMeteorIds[3];
    u8 mNextWeather; // 0 random, 1..7 single debug override
    u8 mCheckDoubles; // 0x5b debug only, player+1 for the next Double Dice roll
};                                 // 0x5c

// The block of this game (0 only when the save has no room left: every caller checks).
XGame* xGame();

// Gives tokens, clamped to [0, WPX_TOKEN_MAX].
void xAddTokens(XPlayer* p, int amount);

// Puts an item in the first free slot; false when the inventory is full.
bool xGiveItem(XPlayer* p, int item);

// The message key of an item's name.
const char* xItemName(int item);

// The token price of an item in the shop.
int xItemPrice(int item);

#endif
