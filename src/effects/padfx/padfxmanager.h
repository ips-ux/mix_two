#pragma once

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the main-thread rules of the RELEASE FX (rekordbox 6 manual
// p.163, DDJ-800 manual p.28: SHIFT + BEAT FX ON/OFF). While
// [ReleaseFX],hold is 1, the Beat FX of unit 1 is off and every deck that
// unit 1 is assigned to plays the Release FX ([ReleaseFX],type, length
// [ReleaseFX],beat) through its PadFxHostEffect. With
// [ReleaseFX],apply_on_cfx the SOUND COLOR FX also go off.

#include <QList>
#include <QString>
#include <functional>
#include <memory>
#include <vector>

class ControlObject;
class ControlPushButton;

class PadFxManager {
  public:
    /// `cancelCfx` switches all SOUND COLOR FX off.
    explicit PadFxManager(std::function<void()> cancelCfx);
    ~PadFxManager();

    /// Makes the controls of a deck; call before its PadFxChain is made.
    void addDeck(const QString& deckGroup);

    static constexpr int kNumTypes = 3; // ECHO, VINYL BRAKE, BACKSPIN

  private:
    void holdChanged(double value);

    std::function<void()> m_cancelCfx;
    std::unique_ptr<ControlObject> m_pType;
    std::unique_ptr<ControlObject> m_pBeat;
    std::unique_ptr<ControlPushButton> m_pApplyOnCfx;
    std::unique_ptr<ControlPushButton> m_pHold;
    std::unique_ptr<ControlObject> m_pActive;
    QList<QString> m_decks;
    std::vector<std::unique_ptr<ControlObject>> m_release;
};
// End of AI-generated text.
