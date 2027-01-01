// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/padfx/padfxmanager.h"

#include <QMetaObject>
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "control/controlobject.h"
#include "control/controlpushbutton.h"
#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/backends/builtin/padfxhosteffect.h"

namespace {
const QString kGroup = QStringLiteral("[ReleaseFX]");
const QString kTableGroup = QStringLiteral("[PadFX]");
const QString kBeatFxUnit = QStringLiteral("[EffectRack1_EffectUnit1]");
const QString kBeatFxSlot = QStringLiteral("[EffectRack1_EffectUnit1_Effect1]");
constexpr int kTableType = 0;
constexpr int kTableBeat = 1;
constexpr int kTableLevel = 2;
constexpr int kTableHold = 3;

// The state of one pad in one word: the press number (bits 0 to 31), the
// preset (32 to 39), HOLD ON toggled (40), cancelled by a Release FX (41)
// and the type of the preset at the press (42 to 47), so a change of the
// table applies at the next press.
struct Press {
    unsigned order = 0;
    int preset = 0;
    bool toggled = false;
    bool cancelled = false;
    int type = 0;

    std::uint64_t pack() const {
        return static_cast<std::uint64_t>(order) |
                (static_cast<std::uint64_t>(preset & 0xff) << 32) |
                (static_cast<std::uint64_t>(toggled ? 1 : 0) << 40) |
                (static_cast<std::uint64_t>(cancelled ? 1 : 0) << 41) |
                (static_cast<std::uint64_t>(type & 0x3f) << 42);
    }
    static Press unpack(std::uint64_t word) {
        Press state;
        state.order = static_cast<unsigned>(word & 0xffffffffu);
        state.preset = static_cast<int>((word >> 32) & 0xff);
        state.toggled = ((word >> 40) & 1) != 0;
        state.cancelled = ((word >> 41) & 1) != 0;
        state.type = static_cast<int>((word >> 42) & 0x3f);
        return state;
    }
};

// Writes `change(state)` into a pad's word unless a later press (a higher
// press number than `order`) wrote it first. Returns true if it wrote.
template<typename Change>
bool writeIfNotLater(std::atomic<std::uint64_t>* pWord, unsigned order, Change change) {
    std::uint64_t old = pWord->load();
    for (;;) {
        const Press state = Press::unpack(old);
        if (state.order > order) {
            return false;
        }
        const Press next = change(state);
        if (pWord->compare_exchange_weak(old, next.pack())) {
            return true;
        }
    }
}
} // namespace

std::atomic<void (*)(unsigned)> PadFxManager::s_pressHookForTest{nullptr};

struct PadFxManager::Deck {
    QString group;
    ConfigKey routeKey;
    // Read by the host: 0 = none, 1 ECHO, 2 VINYL BRAKE, 3 BACKSPIN, and
    // the beat step of the length (0 to 8).
    std::unique_ptr<ControlObject> pRelease;
    std::unique_ptr<ControlObject> pReleaseBeat;
    std::unique_ptr<ControlObject> pMask;
    std::unique_ptr<ControlObject> pBeatOffset;
    // Written by the controller and the screen.
    std::unique_ptr<ControlObject> pBank;
    std::unique_ptr<ControlObject> pPage;
    std::array<std::unique_ptr<ControlPushButton>, padfx::kPadsPerPage> pads;
    std::array<std::unique_ptr<ControlObject>, padfx::kPadsPerPage> padActive;
    std::unique_ptr<ControlPushButton> pBeatUp;
    std::unique_ptr<ControlPushButton> pBeatDown;
    // The state of each pad, written by its press in any thread. One word,
    // so a press writes it at once; a press with a lower press number than
    // the one in the word does not write (see Press).
    std::array<std::atomic<std::uint64_t>, padfx::kPadsPerPage> press;
    std::atomic<int> beatOffset{0};

    bool held(int pad) const {
        const Press state = Press::unpack(press[pad].load());
        return (pads[pad]->get() > 0 || state.toggled) && !state.cancelled;
    }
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

    // The PAD FX table, saved; the default applies only when nothing is
    // saved.
    const auto& defaults = padfx::defaultTable();
    m_table.resize(padfx::kNumPresets);
    for (int p = 0; p < padfx::kNumPresets; ++p) {
        const double values[4] = {static_cast<double>(defaults[p].type),
                static_cast<double>(defaults[p].beat),
                defaults[p].level,
                0.0};
        const QString items[4] = {QStringLiteral("type"),
                QStringLiteral("beat"),
                QStringLiteral("level"),
                QStringLiteral("hold")};
        for (int i = 0; i < 4; ++i) {
            m_table[p][i] = std::make_unique<ControlObject>(
                    ConfigKey(kTableGroup, padfx::tableItem(p, items[i])),
                    true,
                    false,
                    true,
                    values[i]);
        }
    }
}

PadFxManager::~PadFxManager() = default;

int PadFxManager::tableValue(int preset, int item) const {
    return static_cast<int>(std::lround(m_table[preset][item]->get()));
}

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
    Deck* pRaw = pDeck.get();
    pDeck->group = deckGroup;
    pDeck->routeKey = ConfigKey(kBeatFxUnit, QStringLiteral("group_%1_enable").arg(deckGroup));
    const QString group = PadFxHostEffect::deckGroup(deckGroup);
    const auto make = [&group](const QString& item, double value = 0.0) {
        auto pControl = std::make_unique<ControlObject>(ConfigKey(group, item));
        pControl->set(value);
        return pControl;
    };
    pDeck->pRelease = make(QStringLiteral("release"));
    pDeck->pReleaseBeat = make(QStringLiteral("release_beat"), beatfx::kDefaultBeatIndex);
    pDeck->pMask = make(QStringLiteral("held_mask"));
    pDeck->pBeatOffset = make(QStringLiteral("beat_offset"));
    pDeck->pBank = make(QStringLiteral("bank"), 1);
    pDeck->pPage = make(QStringLiteral("page"), 1);
    for (int k = 0; k < padfx::kPadsPerPage; ++k) {
        pDeck->press[k].store(Press().pack());
        pDeck->padActive[k] = make(QStringLiteral("pad%1_active").arg(k + 1));
        pDeck->pads[k] = std::make_unique<ControlPushButton>(
                ConfigKey(group, QStringLiteral("pad%1").arg(k + 1)));
        QObject::connect(
                pDeck->pads[k].get(),
                &ControlObject::valueChanged,
                pDeck->pads[k].get(),
                [this, pRaw, k](double value) { padChanged(pRaw, k, value); },
                Qt::DirectConnection);
    }
    pDeck->pBeatUp = std::make_unique<ControlPushButton>(ConfigKey(group, QStringLiteral("beat_up")));
    pDeck->pBeatDown =
            std::make_unique<ControlPushButton>(ConfigKey(group, QStringLiteral("beat_down")));
    QObject::connect(
            pDeck->pBeatUp.get(),
            &ControlObject::valueChanged,
            pDeck->pBeatUp.get(),
            [this, pRaw](double value) {
                if (value > 0) {
                    beatStep(pRaw, 1);
                }
            },
            Qt::DirectConnection);
    QObject::connect(
            pDeck->pBeatDown.get(),
            &ControlObject::valueChanged,
            pDeck->pBeatDown.get(),
            [this, pRaw](double value) {
                if (value > 0) {
                    beatStep(pRaw, -1);
                }
            },
            Qt::DirectConnection);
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

void PadFxManager::padChanged(Deck* pDeck, int pad, double value) {
    if (value > 0) {
        // The press number comes first: of presses on several threads, the
        // one with the highest number is the last and decides.
        const unsigned order = m_pressCount.fetch_add(1) + 1;
        const int bank = std::clamp(static_cast<int>(std::lround(pDeck->pBank->get())),
                1,
                padfx::kNumBanks);
        const int page = std::clamp(static_cast<int>(std::lround(pDeck->pPage->get())),
                1,
                padfx::kNumPages);
        const int preset = padfx::presetIndex(bank, page, pad + 1);
        const int type = tableValue(preset, kTableType);
        const bool holdOn = padfx::isReleaseType(type) && tableValue(preset, kTableHold) > 0;
        if (auto* pHook = s_pressHookForTest.load()) {
            pHook(order);
        }
        bool turnedOn = false;
        writeIfNotLater(&pDeck->press[pad], order, [&](const Press& state) {
            Press next;
            next.order = order;
            next.preset = preset;
            next.type = type;
            if (holdOn && state.toggled && state.preset == preset) {
                // HOLD ON: the second press turns it off.
                next.toggled = false;
                next.cancelled = true;
                turnedOn = false;
            } else {
                next.toggled = holdOn;
                next.cancelled = false;
                turnedOn = true;
            }
            return next;
        });
        if (turnedOn && padfx::isReleaseType(type)) {
            // A Release FX turns the other pads off until they are pressed
            // again (a later press of them stays on).
            for (int k = 0; k < padfx::kPadsPerPage; ++k) {
                if (k != pad) {
                    writeIfNotLater(&pDeck->press[k], order, [](Press state) {
                        state.cancelled = true;
                        state.toggled = false;
                        return state;
                    });
                }
            }
        }
    }
    sourceChanged();
}

void PadFxManager::beatStep(Deck* pDeck, int delta) {
    bool anyHeld = false;
    for (int k = 0; k < padfx::kPadsPerPage; ++k) {
        anyHeld = anyHeld || pDeck->held(k);
    }
    if (anyHeld) {
        const int offset = std::clamp(pDeck->beatOffset.load() + delta,
                -kMaxBeatOffset,
                kMaxBeatOffset);
        pDeck->beatOffset.store(offset);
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
    // The pads: for each effect the last pressed held pad; a held Release
    // FX pad (the last pressed) wins over all of them.
    std::array<int, padfx::kNumTypes> bestPreset;
    std::array<unsigned, padfx::kNumTypes> bestOrder;
    bestPreset.fill(-1);
    bestOrder.fill(0);
    std::array<int, padfx::kPadsPerPage> presetOf;
    std::array<bool, padfx::kPadsPerPage> isHeld;
    int releasePreset = -1;
    unsigned releaseOrder = 0;
    bool anyHeld = false;
    for (int k = 0; k < padfx::kPadsPerPage; ++k) {
        isHeld[k] = pDeck->held(k);
        const Press state = Press::unpack(pDeck->press[k].load());
        presetOf[k] = std::clamp(state.preset, 0, padfx::kNumPresets - 1);
        if (!isHeld[k]) {
            continue;
        }
        anyHeld = true;
        const int type = state.type;
        const unsigned order = state.order;
        if (padfx::isReleaseType(type)) {
            if (releasePreset < 0 || order > releaseOrder) {
                releasePreset = presetOf[k];
                releaseOrder = order;
            }
        } else if (padfx::isEffectType(type)) {
            if (bestPreset[type] < 0 || order > bestOrder[type]) {
                bestPreset[type] = presetOf[k];
                bestOrder[type] = order;
            }
        }
    }
    double mask = 0;
    if (releasePreset < 0) {
        for (int type = padfx::kFirstEffectType; type <= padfx::kLastEffectType; ++type) {
            if (bestPreset[type] >= 0) {
                mask += static_cast<double>(1u << bestPreset[type]);
            }
        }
    }
    if (!anyHeld) {
        pDeck->beatOffset.store(0);
    }

    // The Release FX: a pad first, else the Release FX button.
    int release = 0;
    double releaseBeat = m_pBeat->get();
    if (releasePreset >= 0) {
        release = padfx::releaseCommand(tableValue(releasePreset, kTableType));
        releaseBeat = tableValue(releasePreset, kTableBeat);
    } else if (m_pHold->get() > 0) {
        // The effect units are made after the first decks, so the control
        // may be missing here.
        // With the Beat FX on MASTER, every deck plays the Release FX.
        const ControlObject* pRoute =
                ControlObject::getControl(pDeck->routeKey, ControlFlag::AllowMissingOrInvalid);
        const ControlObject* pMainRoute = ControlObject::getControl(
                ConfigKey(kBeatFxUnit, QStringLiteral("group_[Master]_enable")),
                ControlFlag::AllowMissingOrInvalid);
        if ((pRoute && pRoute->get() > 0) || (pMainRoute && pMainRoute->get() > 0)) {
            const int type = std::clamp(static_cast<int>(std::lround(m_pType->get())),
                    0,
                    kNumReleaseTypes - 1);
            release = type + 1;
        }
    }
    // The length first: the host reads it when the command changes.
    pDeck->pReleaseBeat->set(releaseBeat);
    pDeck->pRelease->set(release);
    pDeck->pBeatOffset->set(pDeck->beatOffset.load());
    pDeck->pMask->set(mask);
    for (int k = 0; k < padfx::kPadsPerPage; ++k) {
        bool playing = false;
        if (isHeld[k]) {
            if (releasePreset >= 0) {
                playing = presetOf[k] == releasePreset;
            } else {
                const int type = tableValue(presetOf[k], kTableType);
                playing = padfx::isEffectType(type) && bestPreset[type] == presetOf[k];
            }
        }
        pDeck->padActive[k]->set(playing ? 1.0 : 0.0);
    }
}
// End of AI-generated text.
