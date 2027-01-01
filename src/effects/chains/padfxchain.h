#pragma once

// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the chain of one deck that holds the hold-to-apply host
// (PadFxHostEffect). It is always on and is not saved in effects.xml.

#include "effects/chains/pergroupeffectchain.h"

class PadFxChain : public PerGroupEffectChain {
  public:
    PadFxChain(const ChannelHandleAndGroup& handleAndGroup,
            EffectsManager* pEffectsManager,
            EffectsMessengerPointer pEffectsMessenger,
            EffectManifestPointer pHostManifest);

    /// [PadFxRack1_[Channel1]]
    static QString formatEffectChainGroup(const QString& group);
    /// [PadFxRack1_[Channel1]_Effect1]
    static QString formatEffectSlotGroup(const QString& group);
};

typedef QSharedPointer<PadFxChain> PadFxChainPointer;
// End of AI-generated text.
