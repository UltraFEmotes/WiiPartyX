// Wii Party X: the board host's messages and yes/no prompts.
#ifndef WPX_HOST_HPP
#define WPX_HOST_HPP

class IslandMessageWindow;
class NdKPad;

// Construct, supply arguments in placeholder order (\[0\] through \[9\]), then wait.
// Stay in the same board process and do not yield between construction and wait().
class XHostMessage {
public:
    // With a player index, ask that player's remote for A/B. Otherwise use the normal host input.
    explicit XHostMessage(const char* label, int askPlayer = -1);
    XHostMessage& number(int value);
    XHostMessage& player(int index);
    XHostMessage& message(const char* label);
    bool wait(bool* pressedB = 0); // distinguish an explicit B from a missing remote

private:
    enum { MAX_ARGS = 10 };
    IslandMessageWindow* mWindow;
    NdKPad* mPad;
    const char* mLabel;
    int mNextArg;
};

#endif
