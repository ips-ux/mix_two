#pragma once

#include <memory>

#include "mixer/basetrackplayer.h"
#include "util/parented_ptr.h"

class ControlProxy;
class ControlPushButton;

class Sampler : public BaseTrackPlayerImpl {
    Q_OBJECT
  public:
    Sampler(PlayerManager* pParent,
            UserSettingsPointer pConfig,
            EngineMixer* pMixingEngine,
            EffectsManager* pEffectsManager,
            EngineChannel::ChannelOrientation defaultOrientation,
            const ChannelHandleAndGroup& handleGroup);
    ~Sampler() override;

    // AI-generated (Claude Code). Start of AI-generated text.
  private slots:
    void slotPad(double value);
    void slotPlayChanged(double value);

  private:
    // Mix Two: the rekordbox sampler pad. [SamplerN],sampler_pad plays the
    // slot from its start; with [SamplerN],sampler_gate on (saved per slot)
    // the release stops it and goes back to the start (Gate mode).
    std::unique_ptr<ControlPushButton> m_pGate;
    std::unique_ptr<ControlPushButton> m_pPad;
    parented_ptr<ControlProxy> m_pPlay;
    parented_ptr<ControlProxy> m_pTrackLoaded;
    parented_ptr<ControlProxy> m_pCueGotoAndPlay;
    parented_ptr<ControlProxy> m_pCueGotoAndStop;
    // The slot number N of [SamplerN], or 0.
    int m_slot;
    bool m_playing;
    // End of AI-generated text.
};
