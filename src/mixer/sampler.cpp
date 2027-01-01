#include "mixer/sampler.h"

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "control/controlpushbutton.h"
#include "moc_sampler.cpp"

// AI-generated (Claude Code). Start of AI-generated text.
namespace {

// Slots per sampler bank, as rekordbox has (4 banks of 16 slots).
constexpr int kSlotsPerBank = 16;

QString samplerGroup(int slot) {
    return QStringLiteral("[Sampler%1]").arg(slot);
}

int slotFromGroup(const QString& group) {
    const QString prefix = QStringLiteral("[Sampler");
    if (!group.startsWith(prefix) || !group.endsWith(QChar(']'))) {
        return 0;
    }
    bool ok = false;
    const int slot = group.mid(prefix.size(), group.size() - prefix.size() - 1).toInt(&ok);
    return ok ? slot : 0;
}

void push(ControlProxy* pControl) {
    pControl->set(1.0);
    pControl->set(0.0);
}

} // namespace
// End of AI-generated text.

Sampler::Sampler(PlayerManager* pParent,
        UserSettingsPointer pConfig,
        EngineMixer* pMixingEngine,
        EffectsManager* pEffectsManager,
        EngineChannel::ChannelOrientation defaultOrientation,
        const ChannelHandleAndGroup& handleGroup)
        : BaseTrackPlayerImpl(pParent,
                  pConfig,
                  pMixingEngine,
                  pEffectsManager,
                  defaultOrientation,
                  handleGroup,
                  /*defaultMainMix*/ true,
                  /*defaultHeadphones*/ false,
                  /*primaryDeck*/ false),
          // AI-generated (Claude Code). Start of AI-generated text.
          m_pGate(std::make_unique<ControlPushButton>(
                  ConfigKey(handleGroup.name(), QStringLiteral("sampler_gate")), true, 0.0)),
          m_pPad(std::make_unique<ControlPushButton>(
                  ConfigKey(handleGroup.name(), QStringLiteral("sampler_pad")))),
          m_pPlay(make_parented<ControlProxy>(handleGroup.name(), QStringLiteral("play"), this)),
          m_pTrackLoaded(make_parented<ControlProxy>(
                  handleGroup.name(), QStringLiteral("track_loaded"), this)),
          m_pCueGotoAndPlay(make_parented<ControlProxy>(
                  handleGroup.name(), QStringLiteral("cue_gotoandplay"), this)),
          m_pCueGotoAndStop(make_parented<ControlProxy>(
                  handleGroup.name(), QStringLiteral("cue_gotoandstop"), this)),
          m_slot(slotFromGroup(handleGroup.name())),
          m_playing(false) {
    m_pGate->setButtonMode(mixxx::control::ButtonMode::Toggle);
    // A pad press acts at once in the thread of the press (screen or
    // controller): a busy screen must not delay a sample. slotPad() only reads
    // and sets controls. The play changes also come from the engine thread;
    // they run in the main thread.
    connect(m_pPad.get(),
            &ControlObject::valueChanged,
            this,
            &Sampler::slotPad,
            Qt::DirectConnection);
    m_pPlay->connectValueChanged(this, &Sampler::slotPlayChanged);
    // End of AI-generated text.
}

Sampler::~Sampler() = default;

// AI-generated (Claude Code). Start of AI-generated text.
void Sampler::slotPad(double value) {
    if (value > 0) {
        if (m_pTrackLoaded->toBool()) {
            // From the start point, also when the slot plays already.
            push(m_pCueGotoAndPlay.get());
        }
        return;
    }
    if (m_pGate->toBool() && m_pPlay->toBool()) {
        // Gate mode: the release stops the slot at its start point.
        push(m_pCueGotoAndStop.get());
    }
}

void Sampler::slotPlayChanged(double value) {
    const bool playing = value > 0;
    const bool started = playing && !m_playing;
    m_playing = playing;
    if (!started || m_slot <= 0) {
        return;
    }
    // As in rekordbox: a slot that starts stops the slot at the same pad
    // position in the other banks.
    const int position = (m_slot - 1) % kSlotsPerBank;
    for (int slot = position + 1;; slot += kSlotsPerBank) {
        if (slot == m_slot) {
            continue;
        }
        const ConfigKey playKey(samplerGroup(slot), QStringLiteral("play"));
        ControlObject* pPlay = ControlObject::getControl(playKey, ControlFlag::NoWarnIfMissing);
        if (!pPlay) {
            // Sampler slots are numbered without gaps.
            break;
        }
        if (pPlay->toBool()) {
            ControlObject::set(playKey, 0.0);
        }
    }
}
// End of AI-generated text.
