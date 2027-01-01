#pragma once

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the per-deck host of the hold-to-apply effects. It sits in its
// own chain on each deck (PadFxChain) and plays the RELEASE FX that the
// main thread asks for in [PadFX_<deck>],release (0 = none, 1 = ECHO,
// 2 = VINYL BRAKE, 3 = BACKSPIN) with the length [ReleaseFX],beat. It reads
// both controls at the start of each buffer (lock-free), so a push acts in
// the next buffer. With nothing asked and nothing ringing, the output is
// the input, sample for sample.
//
// ECHO (choice, rekordbox's behaviour is not known): the deck's sound is
// cut within 5 ms and its last beat (the beat length) repeats, each pass at
// 0.6 of the one before. At the release the sound comes back within 5 ms and
// the repeats ring out. VINYL BRAKE is the BEAT FX VINYL BRAKE at full depth.
// BACKSPIN (choice): the sound runs backwards through what was just heard,
// at 3 times normal speed slowing to 0 in the beat length, and fades out in
// the last 20 % of it. At the release of VINYL BRAKE or BACKSPIN the sound
// comes back within 5 ms.

#include <QString>
#include <memory>
#include <vector>

#include "control/pollingcontrolproxy.h"
#include "effects/backends/builtin/beatfxvinylbrakeeffect.h"
#include "effects/backends/builtin/releasefxcommon.h"
#include "effects/backends/effectprocessor.h"
#include "util/samplebuffer.h"

class PadFxHostState {
  public:
    /// `deckGroup` is the deck's group, such as [Channel1]; empty gives a
    /// state that only passes the sound through.
    explicit PadFxHostState(const QString& deckGroup);

    /// The memory that the state holds, in bytes.
    std::size_t bytes() const;

    std::unique_ptr<PollingControlProxy> pRelease;
    std::unique_ptr<PollingControlProxy> pBeat;
    releasefx::History history;

    // ECHO
    mixxx::SampleBuffer echo;
    int echoFrames = 0;
    int echoPos = 0;
    CSAMPLE echoGain = 0;
    bool echoRunning = false;
    CSAMPLE dryGain = 1;
    CSAMPLE dryTarget = 1;

    // VINYL BRAKE, by identity
    BeatFxVinylBrakeEffect brake;
    BeatFxVinylBrakeState brakeState;
    EngineEffectParameterPointer pBrakeBeat;
    EngineEffectParameterPointer pBrakeDepth;
    bool brakeFirst = true;
    mixxx::SampleBuffer brakeOut;

    // BACKSPIN
    double spinTime = 0;
    double spinLength = 1;
    double spinOffset = 0;

    // The effect that replaces the sound: 0, 2 or 3; `fade` is its share.
    int type = 0;
    CSAMPLE fade = 0;
    CSAMPLE fadeTarget = 0;
    int lastCommand = 0;
};

class PadFxHostEffect : public EffectProcessor {
  public:
    PadFxHostEffect() = default;
    ~PadFxHostEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();
    /// The group of the controls of one deck: [PadFX_[Channel1]].
    static QString deckGroup(const QString& deck);

    void initialize(const QSet<ChannelHandleAndGroup>& activeInputChannels,
            const QSet<ChannelHandleAndGroup>& registeredOutputChannels,
            const mixxx::EngineParameters& engineParameters) override;
    void initializeInputChannel(ChannelHandle inputChannel,
            const mixxx::EngineParameters& engineParameters) override;
    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    bool hasStatesForInputChannel(ChannelHandle inputChannel) const override;
    void process(const ChannelHandle& inputHandle,
            const ChannelHandle& outputHandle,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;
    SINT getGroupDelayFrames() override {
        return 0;
    }

    /// The state of an input and output pair, or nullptr (for tests).
    PadFxHostState* state(const ChannelHandle& input, const ChannelHandle& output) const;

  private:
    void addStates(ChannelHandle input, const QString& group);
    void processState(PadFxHostState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const GroupFeatureState& groupFeatures);

    QList<ChannelHandle> m_outputs;
    // [input handle][output handle]
    std::vector<std::vector<std::unique_ptr<PadFxHostState>>> m_states;
};
// End of AI-generated text.
