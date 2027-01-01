// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/chains/padfxchain.h"

#include "effects/effectslot.h"

PadFxChain::PadFxChain(const ChannelHandleAndGroup& handleAndGroup,
        EffectsManager* pEffectsManager,
        EffectsMessengerPointer pEffectsMessenger,
        EffectManifestPointer pHostManifest)
        : PerGroupEffectChain(handleAndGroup,
                  formatEffectChainGroup(handleAndGroup.name()),
                  SignalProcessingStage::Postfader,
                  pEffectsManager,
                  pEffectsMessenger) {
    addEffectSlot(formatEffectSlotGroup(handleAndGroup.name()));
    m_effectSlots.at(0)->setEnabled(true);
    enableForInputChannel(handleAndGroup);
    if (pHostManifest) {
        m_effectSlots.at(0)->loadEffectWithDefaults(pHostManifest);
    }
}

// static
QString PadFxChain::formatEffectChainGroup(const QString& group) {
    return QStringLiteral("[PadFxRack1_%1]").arg(group);
}

// static
QString PadFxChain::formatEffectSlotGroup(const QString& group) {
    return QStringLiteral("[PadFxRack1_%1_Effect1]").arg(group);
}
// End of AI-generated text.
