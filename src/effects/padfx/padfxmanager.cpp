// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/padfx/padfxmanager.h"

#include <QMetaObject>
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

struct PadFxManager::Deck {
    QString group;
    ConfigKey routeKey;
    // Read by the host: 0 = none, 1 ECHO, 2 VINYL BRAKE, 3 BACKSPIN, and
    // the beat step of the length (0 to 8).
    std::unique_ptr<ControlObject> pRelease;
    std::unique_ptr<ControlObject> pReleaseBeat;
};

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
    // Direct: the push is handled in the thread that made it.
    QObject::connect(
            m_pHold.get(),
            &ControlObject::valueChanged,
            m_pHold.get(),
            [this](double value) { holdChanged(value); },
            Qt::DirectConnection);
}

PadFxManager::~PadFxManager() = default;

void PadFxManager::addDeck(const QString& deckGroup) {
    const int count = m_numDecks.load(std::memory_order_acquire);
    for (int i = 0; i < count; ++i) {
        if (m_decks[i]->group == deckGroup) {
            return;
        }
    }
    VERIFY_OR_DEBUG_ASSERT(count < kMaxDecks) {
        return;
    }
    auto pDeck = std::make_unique<Deck>();
    pDeck->group = deckGroup;
    pDeck->routeKey = ConfigKey(kBeatFxUnit, QStringLiteral("group_%1_enable").arg(deckGroup));
    const QString hostGroup = PadFxHostEffect::deckGroup(deckGroup);
    pDeck->pRelease = std::make_unique<ControlObject>(ConfigKey(hostGroup, QStringLiteral("release")));
    pDeck->pReleaseBeat = std::make_unique<ControlObject>(
            ConfigKey(hostGroup, QStringLiteral("release_beat")));
    pDeck->pReleaseBeat->set(beatfx::kDefaultBeatIndex);
    m_decks[count] = std::move(pDeck);
    m_numDecks.store(count + 1, std::memory_order_release);
    // A deck that comes while Release FX is held joins it.
    sourceChanged();
}

void PadFxManager::holdChanged(double value) {
    if (value > 0) {
        // Release FX cancels the Beat FX. A control may be set from any
        // thread, as a controller mapping does.
        ControlObject::set(ConfigKey(kBeatFxSlot, QStringLiteral("enabled")), 0.0);
        if (m_pApplyOnCfx->get() > 0 && m_cancelCfx) {
            QMetaObject::invokeMethod(m_pHold.get(), m_cancelCfx, Qt::QueuedConnection);
        }
    }
    sourceChanged();
}

void PadFxManager::sourceChanged() {
    m_generation.fetch_add(1);
    unsigned generation;
    do {
        generation = m_generation.load();
        const int count = m_numDecks.load(std::memory_order_acquire);
        for (int i = 0; i < count; ++i) {
            updateDeck(m_decks[i].get());
        }
        m_pActive->set(m_pHold->get() > 0 ? 1.0 : 0.0);
        // A source changed meanwhile: its own call may have written before
        // this one, so compute again.
    } while (generation != m_generation.load());
}

void PadFxManager::updateDeck(Deck* pDeck) {
    const bool hold = m_pHold->get() > 0;
    // The effect units are made after the first decks, so the control may
    // be missing here.
    const ControlObject* pRoute =
            ControlObject::getControl(pDeck->routeKey, ControlFlag::AllowMissingOrInvalid);
    const bool routed = pRoute && pRoute->get() > 0;
    const int type = std::clamp(static_cast<int>(std::lround(m_pType->get())),
            0,
            kNumReleaseTypes - 1);
    // The length first: the host reads it when the command changes.
    pDeck->pReleaseBeat->set(m_pBeat->get());
    pDeck->pRelease->set(hold && routed ? type + 1 : 0);
}
// End of AI-generated text.
