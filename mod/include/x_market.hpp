#ifndef WPX_MARKET_HPP
#define WPX_MARKET_HPP

#include "types.h"
#include <nw4r/math.h>
#include "x_state.hpp"

class Island;
class Player;
class Space;
class SpaceManager;

enum XSpaceKind { X_BLANK, X_TOKEN, X_SHOP, X_BACK, X_METEOR };
enum XWeather { SUNNY, RAIN, STORM, TAILWIND, FOG, METEORS, RAINBOW, WEATHER_COUNT };
void xWeatherSpaces(bool meteors);
void xWeatherStart(Island*,Player*,int);
void xWeatherResume(Island*,Player*,int);
void xWeatherReturn(Island*);
void xWeatherCave(bool inside);
void xWeatherAnimate(Island*);
XSpaceKind xSpaceKind(const Space* space, bool allShops);
XSpaceKind xLandingKind(const Space* space, bool allShops);
void xRefreshSpaces(SpaceManager* spaces, const XDebug& debug);

// Called only by the board process. These animations may yield to the game.
void xVisitShop(int index, XPlayer& player, bool cpu);
void xShowTokens(Island* island, Player* player, int index, int credited, int balance, bool minigame, bool cpu);

// The item bag before rolling: the slot used, or -1.
int xVisitBag(int player, XPlayer& xp);

// The player's on-screen position through the board camera; false when it is off screen.
namespace wpx { bool xPlayerScreen(Island* island, Player* player, nw4r::math::VEC2& out); }

#endif
