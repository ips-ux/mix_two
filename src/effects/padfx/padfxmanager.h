#pragma once

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the rules of the RELEASE FX and the PAD FX.
//
// RELEASE FX (rekordbox 6 manual p.163, DDJ-800 manual p.28: SHIFT + BEAT
// FX ON/OFF): while [ReleaseFX],hold is 1, the Beat FX of unit 1 is off and
// every deck that unit 1 is assigned to plays the Release FX
// ([ReleaseFX],type, length [ReleaseFX],beat) through its PadFxHostEffect.
// With [ReleaseFX],apply_on_cfx the SOUND COLOR FX also go off.
//
// PAD FX (rekordbox 6 manual p.166-168, DDJ-800 manual p.48-50): 2 banks
// of 16 presets ([PadFX],bankB_padP_type / _beat / _level / _hold, saved).
// [PadFX_<deck>],bank and page choose which 8 presets the pads pad1..pad8
// play. A held pad plays its preset; several pads play together; of two
// pads with the same effect only the last pressed plays. A Release FX
// preset turns the other pads off until they are pressed again. beat_up
// and beat_down change the beat while a pad is held. The result goes to
// the host in held_mask (one bit per preset), beat_offset, release and
// release_beat; padN_active shows which pads play.
//
// Threads: a push can come from any thread (a controller, the screen). The
// push is handled in that thread, so the host's commands are set before
// the next audio buffer, even while the main thread is busy. The commands
// are computed again from the source controls (the buttons) until no
// source changed during the computation, so a push and a release on two
// threads always end with the commands of the last state. Only the CFX
// cancel goes to the main thread (it uses a timer).

#include <QString>
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

#include "effects/padfx/padfxtable.h"
#include "preferences/configobject.h"

class ControlObject;
class ControlPushButton;

class PadFxManager {
  public:
    static constexpr int kMaxDecks = 16;
    static constexpr int kNumReleaseTypes = 3; // ECHO, VINYL BRAKE, BACKSPIN
    static constexpr int kMaxBeatOffset = 8;

    /// `cancelCfx` switches all SOUND COLOR FX off; it runs on the main
    /// thread.
    explicit PadFxManager(std::function<void()> cancelCfx);
    ~PadFxManager();

    /// Main thread. Makes the controls of a deck; call before its
    /// PadFxChain is made. A deck may be added at any time.
    void addDeck(const QString& deckGroup);

    /// Tests only: called in a press after its press number and preset are
    /// known and before they are written, so a test can hold one press.
    static std::atomic<void (*)(unsigned order)> s_pressHookForTest;

  private:
    struct Deck;
    // Any thread.
    void holdChanged(double value);
    void padChanged(Deck* pDeck, int pad, double value);
    void beatStep(Deck* pDeck, int delta);
    void sourceChanged();
    void updateDeck(Deck* pDeck);
    int tableValue(int preset, int item) const;

    std::function<void()> m_cancelCfx;
    std::unique_ptr<ControlObject> m_pType;
    std::unique_ptr<ControlObject> m_pBeat;
    std::unique_ptr<ControlPushButton> m_pApplyOnCfx;
    std::unique_ptr<ControlPushButton> m_pHold;
    std::unique_ptr<ControlObject> m_pActive;
    // [preset][0 type, 1 beat, 2 level, 3 hold]
    std::vector<std::array<std::unique_ptr<ControlObject>, 4>> m_table;
    // Filled in order on the main thread; m_numDecks is stored after a
    // deck is complete, so other threads read only complete decks.
    std::array<std::unique_ptr<Deck>, kMaxDecks> m_decks;
    std::atomic<int> m_numDecks{0};
    std::atomic<unsigned> m_generation{0};
    std::atomic<unsigned> m_pressCount{0};
};
// End of AI-generated text.
