#include "types.h"
#include "wp/mod/mod.h"
#include "wp/mod/log.h"
#include "wp/GameData.hpp"
#include "wp/MessageTable.hpp"
#include "wp/NdKPad.hpp"
#include "wp/NdPadMan.hpp"
#include "wp/NdProcess.hpp"
#include "wp/Singleton.hpp"
#include "wp/mr001/IslandMessageWindow.hpp"
#include "x_host.hpp"

XHostMessage::XHostMessage(const char* label, int askPlayer)
    : mWindow(0), mPad(0), mLabel(label), mNextArg(0) {
    IslandMessageWindow* w = Singleton<IslandMessageWindow>::sInstance;
    if (w == 0 || MessageTable::getText(label) == 0) {
        WP_LOG("host: missing window or text for %s", label);
        return;
    }
    if (askPlayer != -1) {
        int channel = GameData::getPlayerPad(askPlayer);
        if (channel >= 0 && channel < 4)
            mPad = NdPadMan::getKPad(channel);
        if (mPad == 0) {
            WP_LOG("host: no remote for player %d, skipping %s", askPlayer, label);
            return;
        }
    }

    // All three argument setters immediately rebuild the page and read TextBox::mText.
    // Follow Island::playTurns: load the label before any setter can reach the window.
    WP_LOG("host: open %s", label);
    if (mPad != 0)
        w->showMessageNoWait(label);
    else
        w->showMessage(label, 0);
    mWindow = w;
}

XHostMessage& XHostMessage::number(int value) {
    if (mWindow != 0 && mNextArg < MAX_ARGS)
        mWindow->setNumberArg(value, mNextArg++);
    return *this;
}

XHostMessage& XHostMessage::player(int index) {
    if (mWindow != 0 && mNextArg < MAX_ARGS)
        mWindow->setPlayerNameArg(index, mNextArg++);
    return *this;
}

XHostMessage& XHostMessage::message(const char* label) {
    if (mWindow != 0 && mNextArg < MAX_ARGS)
        mWindow->setMessageArg(label, mNextArg++);
    return *this;
}

static void closeWindow(IslandMessageWindow* w) {
    if (!w->isOpen())
        return;
    w->setOpen(0, 0);
    while (w->isOpenAnimPlaying())
        NdProcess::sleepV();
}

bool XHostMessage::wait(bool* pressedB) {
    if (pressedB)
        *pressedB = false;
    IslandMessageWindow* w = mWindow;
    if (w == 0)
        return false;
    mWindow = 0;
    // GuideWindow already copied the message and its arguments to its subwindows.
    struct HostScope {
        IslandMessageWindow* window;
        int shown,always;
        HostScope(IslandMessageWindow* win) : window(win),shown(win->mShownWindow),
            always(win->mMiiAlwaysShown) {
            if(win->mMii || win->mSubWindow1) {
                win->mShownWindow=win->mMii ? GuideWindow::TYPE_LARGE : GuideWindow::TYPE_MII;
                win->setVisible(true);
            }
            win->setMiiAlwaysShown(1);
        }
        ~HostScope() {
            window->setMiiAlwaysShown(always);
            window->mShownWindow=shown;
        }
    } host(w);
    WP_LOG("host: ready %s (%d args)", mLabel, mNextArg);
    if (mPad == 0) {
        w->wait();
        return true;
    }
    for (;;) {
        NdProcess::sleepV();
        if (!mPad->isConnected()) {
            closeWindow(w);
            return false;
        }
        u32 trig = mPad->getTrig(-1);
        if (trig & WPAD_BUTTON_A) {
            closeWindow(w);
            return true;
        }
        if (trig & WPAD_BUTTON_B) {
            if (pressedB)
                *pressedB = true;
            closeWindow(w);
            return false;
        }
    }
}
