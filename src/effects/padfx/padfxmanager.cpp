// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/padfx/padfxmanager.h"

#include <algorithm>
#include <cmath>

#include "control/controlobject.h"
#include "control/controlpushbutton.h"
#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/padfxhosteffect.h"

namespace {
const QString kGroup = QStringLiteral("[ReleaseFX]");
const QString kBeatFxUnit = QStringLiteral("[EffectRack1_EffectUnit1]");
const QString kBeatFxSlot = QStringLiteral("[EffectRack1_EffectUnit1_Effect1]");
} // namespace

PadFxManager::PadFxManager(std::function<void()> cancelCfx)
        : m_cancelCfx(std::move(cancelCfx)) {
    // Saved: the type (0 ECHO, 1 VINYL BRAKE, 2 BACKSPIN), the beat step
    // (0 to 8: 1/16 to 16 beats, default 1 beat) and the CFX option.
    m_pType = std::make_unique<ControlObject>(
            ConfigKey(kGroup, QStringLiteral("type")), true, false, true, 0.0);
    m_pBeat = std::make_unique<ControlObject>(ConfigKey(kGroup, QStringLiteral("beat")),
            true,
            false,
            true,
            static_cast<double>(beatfx::kDefaultBeatIndex));
    m_pApplyOnCfx = std::make_unique<ControlPushButton>(
            ConfigKey(kGroup, QStringLiteral("apply_on_cfx")), true, 0.0);
    m_pApplyOnCfx->setButtonMode(mixxx::control::ButtonMode::Toggle);
    m_pHold = std::make_unique<ControlPushButton>(ConfigKey(kGroup, QStringLiteral("hold")));
    m_pActive = std::make_unique<ControlObject>(ConfigKey(kGroup, QStringLiteral("active")));
    QObject::connect(m_pHold.get(),
            &ControlObject::valueChanged,
            m_pHold.get(),
            [this](double value) { holdChanged(value); });
}

PadFxManager::~PadFxManager() = default;

void PadFxManager::addDeck(const QString& deckGroup) {
    if (m_decks.contains(deckGroup)) {
        return;
    }
    m_decks.append(deckGroup);
    // 0 = none, 1 ECHO, 2 VINYL BRAKE, 3 BACKSPIN; read by the host.
    m_release.push_back(std::make_unique<ControlObject>(
            ConfigKey(PadFxHostEffect::deckGroup(deckGroup), QStringLiteral("release"))));
}

void PadFxManager::holdChanged(double value) {
    const bool hold = value > 0;
    int command = 0;
    if (hold) {
        const int type = static_cast<int>(std::lround(m_pType->get()));
        command = std::clamp(type, 0, kNumTypes - 1) + 1;
        // Release FX cancels the Beat FX.
        ControlObject::set(ConfigKey(kBeatFxSlot, QStringLiteral("enabled")), 0.0);
        if (m_pApplyOnCfx->get() > 0 && m_cancelCfx) {
            m_cancelCfx();
        }
    }
    for (int i = 0; i < m_decks.size(); ++i) {
        const bool routed = ControlObject::get(ConfigKey(kBeatFxUnit,
                                    QStringLiteral("group_%1_enable").arg(m_decks.at(i)))) >
                0;
        m_release[i]->set(hold && routed ? command : 0);
    }
    m_pActive->set(hold ? 1.0 : 0.0);
}
// End of AI-generated text.
