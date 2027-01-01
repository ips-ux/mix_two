
#include "effects/backends/builtin/builtinbackend.h"

#include "effects/backends/builtin/balanceeffect.h"
#include "effects/backends/builtin/bessel4lvmixeqeffect.h"
#include "effects/backends/builtin/bessel8lvmixeqeffect.h"
#include "effects/backends/builtin/biquadfullkilleqeffect.h"
#include "effects/backends/builtin/djmeqeffect.h"
#include "effects/backends/builtin/bitcrushereffect.h"
#include "effects/backends/builtin/filtereffect.h"
#include "effects/backends/builtin/flangereffect.h"
#include "effects/backends/builtin/graphiceqeffect.h"
#include "effects/backends/builtin/linkwitzriley8eqeffect.h"
#include "effects/backends/builtin/moogladder4filtereffect.h"
#include "effects/backends/builtin/parametriceqeffect.h"
#include "effects/backends/builtin/threebandbiquadeqeffect.h"
#ifndef __MACAPPSTORE__
#include "effects/backends/builtin/reverbeffect.h"
#endif
#include "effects/backends/builtin/autogaincontroleffect.h"
#include "effects/backends/builtin/autopaneffect.h"
#include "effects/backends/builtin/compressoreffect.h"
#include "effects/backends/builtin/distortioneffect.h"
#include "effects/backends/builtin/echoeffect.h"
#include "effects/backends/builtin/glitcheffect.h"
#include "effects/backends/builtin/keycomparisoneffect.h"
#include "effects/backends/builtin/loudnesscontoureffect.h"
#include "effects/backends/builtin/metronomeeffect.h"
#include "effects/backends/builtin/phasereffect.h"
#ifdef __RUBBERBAND__
#include "effects/backends/builtin/pitchshifteffect.h"
#endif
#include "effects/backends/builtin/beatfxdelayeffect.h"
#include "effects/backends/builtin/beatfxechoeffect.h"
#include "effects/backends/builtin/colorfxdubechoeffect.h"
#include "effects/backends/builtin/colorfxfiltereffect.h"
#include "effects/backends/builtin/colorfxmoreeffects.h"
#include "effects/backends/builtin/colorfxsweepeffect.h"
#include "effects/backends/builtin/padfxhosteffect.h"
#include "effects/backends/builtin/beatfxenigmajeteffect.h"
#include "effects/backends/builtin/beatfxfilterechoeffect.h"
#include "effects/backends/builtin/beatfxfiltereffect.h"
#include "effects/backends/builtin/beatfxnoiseeffect.h"
#include "effects/backends/builtin/beatfxreverseeffect.h"
#include "effects/backends/builtin/beatfxstretcheffect.h"
#ifndef __MACAPPSTORE__
#include "effects/backends/builtin/beatfxshimmerreverbeffect.h"
#endif
#include "effects/backends/builtin/beatfxmobiuseffect.h"
#include "effects/backends/builtin/beatfxflangereffect.h"
#include "effects/backends/builtin/beatfxmtdelayeffect.h"
#ifdef __RUBBERBAND__
#include "effects/backends/builtin/beatfxpitcheffect.h"
#endif
#ifndef __MACAPPSTORE__
#include "effects/backends/builtin/beatfxreverbeffect.h"
#endif
#include "effects/backends/builtin/beatfxrolleffect.h"
#include "effects/backends/builtin/beatfxspiraleffect.h"
#include "effects/backends/builtin/beatfxtranseffect.h"
#include "effects/backends/builtin/beatfxvinylbrakeeffect.h"
#include "effects/backends/builtin/gaineffect.h"
#include "effects/backends/builtin/tremoloeffect.h"
#include "effects/backends/builtin/whitenoiseeffect.h"

BuiltInBackend::BuiltInBackend() {
    // Keep this list in a reasonable order
    // Mixing EQs
    registerEffect<Bessel4LVMixEQEffect>();
    registerEffect<Bessel8LVMixEQEffect>();
    registerEffect<LinkwitzRiley8EQEffect>();
    registerEffect<ThreeBandBiquadEQEffect>();
    registerEffect<BiquadFullKillEQEffect>();
    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: the DJM-900NXS2 EQ and ISOLATOR.
    // End of AI-generated text.
    registerEffect<DjmEqEffect>();
    registerEffect<DjmIsolatorEffect>();
    // Compensations EQs
    registerEffect<GraphicEQEffect>();
    registerEffect<ParametricEQEffect>();
    registerEffect<LoudnessContourEffect>();
    // Fading Effects
    registerEffect<FilterEffect>();
    registerEffect<MoogLadder4FilterEffect>();
    registerEffect<BitCrusherEffect>();
    registerEffect<WhiteNoiseEffect>();
    registerEffect<BalanceEffect>();
    // Fancy effects
    registerEffect<FlangerEffect>();
    registerEffect<EchoEffect>();
    registerEffect<AutoPanEffect>();
#ifndef __MACAPPSTORE__
    registerEffect<ReverbEffect>();
#endif
    registerEffect<PhaserEffect>();
    registerEffect<MetronomeEffect>();
    registerEffect<KeyComparisonEffect>();
    registerEffect<TremoloEffect>();
#ifdef __RUBBERBAND__
    registerEffect<PitchShiftEffect>();
#endif
    registerEffect<DistortionEffect>();
    registerEffect<GlitchEffect>();
    registerEffect<CompressorEffect>();
    // Mix Two: Pioneer-style SOUND COLOR FX (DDJ-800 button order)
    registerEffect<ColorFxDubEchoEffect>();
    registerEffect<ColorFxSweepEffect>();
    registerEffect<ColorFxNoise>();
    registerEffect<ColorFxFilter>();
    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: the other rekordbox SOUND COLOR FX (USER mode).
    registerEffect<ColorFxSpaceEffect>();
    registerEffect<ColorFxCrushEffect>();
    registerEffect<ColorFxPitchEffect>();
    registerEffect<ColorFxJetEffect>();
    registerEffect<ColorFxGateCompEffect>();
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: the per-deck host of the RELEASE FX and PAD FX. No effect
    // list shows it (VisibleEffectsList::isInternal()).
    registerEffect<PadFxHostEffect>();
    // End of AI-generated text.
    // Mix Two: Pioneer-style BEAT FX (DDJ-800 selector order)
    registerEffect<BeatFxLowCutEcho>();
    registerEffect<BeatFxEcho>();
    registerEffect<BeatFxMtDelayEffect>();
    registerEffect<BeatFxSpiralEffect>();
    registerEffect<BeatFxTransEffect>();
    registerEffect<BeatFxEnigmaJetEffect>();
    registerEffect<BeatFxFlanger>();
    registerEffect<BeatFxPhaser>();
#ifndef __MACAPPSTORE__
    registerEffect<BeatFxReverbEffect>();
#endif
#ifdef __RUBBERBAND__
    registerEffect<BeatFxPitchEffect>();
#endif
    registerEffect<BeatFxSlipRoll>();
    registerEffect<BeatFxRoll>();
    registerEffect<BeatFxMobiusSaw>();
    registerEffect<BeatFxMobiusTri>();
    // Mix Two: BEAT FX that the DDJ-800 selector does not have
    registerEffect<BeatFxDelayEffect>();
    registerEffect<BeatFxPingPongEffect>();
    registerEffect<BeatFxVinylBrakeEffect>();
    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: more BEAT FX of the rekordbox 6 selector.
    registerEffect<BeatFxFilterEffect>();
    registerEffect<BeatFxHelixEffect>();
    registerEffect<BeatFxHpfEcho>();
    registerEffect<BeatFxLpfEcho>();
    registerEffect<BeatFxBpfEcho>();
    registerEffect<BeatFxCrushEcho>();
    registerEffect<BeatFxUpEcho>();
    registerEffect<BeatFxDownEcho>();
    registerEffect<BeatFxSpiralUp>();
    registerEffect<BeatFxSpiralDown>();
    registerEffect<BeatFxNoiseEffect>();
    registerEffect<BeatFxRevRollEffect>();
    registerEffect<BeatFxRevDelayEffect>();
    registerEffect<BeatFxStretchEffect>();
#ifndef __MACAPPSTORE__
    registerEffect<BeatFxReverbUp>();
    registerEffect<BeatFxReverbDown>();
#endif
    // End of AI-generated text.
    registerEffect<AutoGainControlEffect>();
    registerEffect<GainEffect>();
}

std::unique_ptr<EffectProcessor> BuiltInBackend::createProcessor(
        const EffectManifestPointer pManifest) const {
    VERIFY_OR_DEBUG_ASSERT(m_registeredEffects.contains(pManifest->id())) {
        return nullptr;
    }
    return m_registeredEffects[pManifest->id()].instantiator();
}

BuiltInBackend::~BuiltInBackend() {
    m_registeredEffects.clear();
    m_effectIds.clear();
}

void BuiltInBackend::registerEffectInner(
        const QString& id,
        EffectManifestPointer pManifest,
        EffectProcessorInstantiator instantiator) {
    VERIFY_OR_DEBUG_ASSERT(!m_registeredEffects.contains(id)) {
        return;
    }

    pManifest->setBackendType(getType());

    m_registeredEffects[id] = RegisteredEffect{pManifest, instantiator};
    m_effectIds.append(id);
}

const QList<QString> BuiltInBackend::getEffectIds() const {
    return m_effectIds;
}

EffectManifestPointer BuiltInBackend::getManifest(const QString& effectId) const {
    return m_registeredEffects.value(effectId).pManifest;
}

const QList<EffectManifestPointer> BuiltInBackend::getManifests() const {
    QList<EffectManifestPointer> list;
    for (const auto& registeredEffect : m_registeredEffects) {
        list.append(registeredEffect.pManifest);
    }
    return list;
}

bool BuiltInBackend::canInstantiateEffect(const QString& effectId) const {
    return m_registeredEffects.contains(effectId);
}
