#pragma once

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the main-thread owner of the RELEASE FX rules (rekordbox 6
// manual p.163, DDJ-800 manual p.28: SHIFT + BEAT FX ON/OFF). While
// [ReleaseFX],hold is 1, the Beat FX of unit 1 is off and every deck that
// unit 1 is assigned to plays the Release FX ([ReleaseFX],type, length
// [ReleaseFX],beat) through its PadFxHostEffect. With
// [ReleaseFX],apply_on_cfx the SOUND COLOR FX also go off.
//
// Threads: a push can come from any thread (a controller, the screen). The
// push is handled in that thread, so the deck's command controls are set
// before the next audio buffer, even while the main thread is busy. The
// commands are computed again from the source controls (the state of the
// buttons) until no source changed during the computation, so a push and
// a release on two threads always end with the commands of the last
// state. Only the CFX cancel goes to the main thread (it uses a timer).

#include <QString>
#include <array>
#include <atomic>
#include <functional>
#include <memory>

#include "preferences/configobject.h"

class ControlObject;
class ControlPushButton;

class PadFxManager {
  public:
    static constexpr int kMaxDecks = 16;
    static constexpr int kNumReleaseTypes = 3; // ECHO, VINYL BRAKE, BACKSPIN

    /// `cancelCfx` switches all SOUND COLOR FX off; it runs on the main
    /// thread.
    explicit PadFxManager(std::function<void()> cancelCfx);
    ~PadFxManager();

    /// Main thread. Makes the controls of a deck; call before its
    /// PadFxChain is made. A deck may be added at any time.
    void addDeck(const QString& deckGroup);

  private:
    struct Deck;
    // Any thread.
    void holdChanged(double value);
    void sourceChanged();
    void updateDeck(Deck* pDeck);

    std::function<void()> m_cancelCfx;
    std::unique_ptr<ControlObject> m_pType;
    std::unique_ptr<ControlObject> m_pBeat;
    std::unique_ptr<ControlPushButton> m_pApplyOnCfx;
    std::unique_ptr<ControlPushButton> m_pHold;
    std::unique_ptr<ControlObject> m_pActive;
    // Filled in order on the main thread; m_numDecks is stored after a
    // deck is complete, so other threads read only complete decks.
    std::array<std::unique_ptr<Deck>, kMaxDecks> m_decks;
    std::atomic<int> m_numDecks{0};
    std::atomic<unsigned> m_generation{0};
};
// End of AI-generated text.
