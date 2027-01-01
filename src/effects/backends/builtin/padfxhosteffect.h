#pragma once

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the per-deck host of the hold-to-apply effects. It sits in its
// own chain on each deck (PadFxChain) and plays the RELEASE FX that the
// main thread asks for in [PadFX_<deck>],release (0 = none, 1 = ECHO,
// 2 = VINYL BRAKE, 3 = BACKSPIN) with the beat step
// [PadFX_<deck>],release_beat. It reads both controls at the start of each
// buffer (lock-free), so a push acts in the next buffer. With nothing
// asked and nothing ringing, the output is the input, sample for sample.
//
// ECHO (choice, rekordbox's behaviour is not known): the deck's sound is
// cut within 5 ms and its last beat (the beat length, at most 2 s) repeats,
// each pass at 0.6 of the one before. At the release the sound comes back
// within 5 ms and the repeats ring out. A new ECHO push while repeats ring
// fades the old repeats out and the new ones in, both in 5 ms.
// VINYL BRAKE is the BEAT FX VINYL BRAKE at full depth. BACKSPIN (choice):
// the sound runs backwards through what was just heard, at 3 times normal
// speed slowing to 0 in the beat length, and fades out in the last 20 % of
// it. At the release of VINYL BRAKE or BACKSPIN the sound comes back within
// 5 ms.
//
// PAD FX: the host also holds one effect of each PAD FX type (the BEAT FX
// and SOUND COLOR FX classes, by identity). [PadFX_<deck>],held_mask says
// which presets of the [PadFX] table play, beat_offset changes their beat.
// Each effect fades in and out in 5 ms; an effect that adds to the dry
// sound (ECHO, SPIRAL, ...) keeps ringing after the release until its tail
// is silent or 16 beats have passed. To fit the memory limit, the delay
// memory of ROLL, SLIP ROLL, ECHO, PING PONG and SPIRAL is sized down
// (choice): ECHO, PING PONG and SPIRAL hold 2 s at 48 kHz, ROLL and SLIP
// ROLL 6 s (8 beats at 80 BPM). A longer
// beat is halved until it fits.

#include <QList>
#include <QString>
#include <array>
#include <memory>
#include <vector>

#include "control/pollingcontrolproxy.h"
#include "effects/backends/builtin/beatfxvinylbrakeeffect.h"
#include "effects/backends/builtin/releasefxcommon.h"
#include "effects/backends/effectprocessor.h"
#include "effects/padfx/padfxtable.h"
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

    // ECHO: two voices, so a new push can fade in while the old repeats
    // fade out.
    struct EchoVoice {
        mixxx::SampleBuffer buffer;
        int frames = 0;
        int pos = 0;
        CSAMPLE gain = 0;        // the level of this pass
        CSAMPLE level = 0;       // the 5 ms fade of the voice
        CSAMPLE levelTarget = 0;
        bool running = false;
    };
    std::array<EchoVoice, 2> echo;
    int echoCurrent = 0;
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

    // PAD FX: the held presets (one bit each) and the beat change, from the
    // deck's PadFxManager controls.
    std::unique_ptr<PollingControlProxy> pMask;
    std::unique_ptr<PollingControlProxy> pBeatOffset;
    // One voice for each effect type: its 5 ms fade and its tail.
    struct Voice {
        CSAMPLE gain = 0;
        bool running = false;
        bool first = true;
        int quietBuffers = 0;
        double tailFrames = 0;
        // The preset that plays, and how often its beat is halved to fit
        // the delay memory.
        int preset = -1;
        int beatOffset = 0;
        int beatHalvings = 0;
    };
    std::array<Voice, padfx::kNumTypes> voices;
    // The table values (type, beat, level) of each preset, taken when its
    // bit in the mask turns on (a press), so a change of the table applies
    // at the next press.
    std::array<std::array<double, 3>, padfx::kNumPresets> latched{};
    unsigned long long prevMask = 0;
    mixxx::SampleBuffer padOut;
    mixxx::SampleBuffer padFx;
    mixxx::SampleBuffer padSend;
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
    // One effect of each PAD FX type, shared by the states of this deck
    // (each effect keeps its own state for each output).
    struct Inner {
        std::unique_ptr<EffectProcessor> pEffect;
        QMap<QString, EngineEffectParameterPointer> parameters;
        EngineEffectParameterPointer pBeat;
        EngineEffectParameterPointer pLevel; // depth
        EngineEffectParameterPointer pColor; // the SOUND COLOR FX knob
        double beatMax = 0;
        bool wet = false; // the chain adds the dry sound to its output
    };
    void createInner(const QSet<ChannelHandleAndGroup>& activeInputChannels,
            const QSet<ChannelHandleAndGroup>& registeredOutputChannels);
    const CSAMPLE* padStage(PadFxHostState* pState,
            const ChannelHandle& inputHandle,
            const ChannelHandle& outputHandle,
            const CSAMPLE* pInput,
            const mixxx::EngineParameters& engineParameters,
            const GroupFeatureState& groupFeatures);
    void addStates(ChannelHandle input, const QString& group);
    void startEcho(PadFxHostState* pState, double lengthFrames, double sampleRate);
    void processState(PadFxHostState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const GroupFeatureState& groupFeatures);

    std::array<Inner, padfx::kNumTypes> m_inner;
    // [preset][type, beat, level] of the [PadFX] table.
    std::array<std::array<std::unique_ptr<PollingControlProxy>, 3>, padfx::kNumPresets> m_table;
    QList<ChannelHandle> m_outputs;
    // [input handle][output handle]
    std::vector<std::vector<std::unique_ptr<PadFxHostState>>> m_states;
};
// End of AI-generated text.
