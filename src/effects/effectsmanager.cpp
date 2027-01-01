#include "effects/effectsmanager.h"

#include <QDir>
#include <QMetaType>
#include <QTimer>

#include "effects/chains/equalizereffectchain.h"
#include "effects/chains/outputeffectchain.h"
#include "effects/chains/quickeffectchain.h"
#include "effects/backends/builtin/padfxhosteffect.h"
#include "effects/chains/padfxchain.h"
#include "effects/padfx/padfxmanager.h"
#include "effects/presets/effectpreset.h"
#include "effects/chains/standardeffectchain.h"
#include "effects/effectslot.h"
#include "effects/effectsmessenger.h"
#include "effects/presets/effectchainpreset.h"
#include "effects/presets/effectpreset.h"
#include "effects/presets/effectpresetmanager.h"
#include "effects/presets/effectxmlelements.h"
#include "effects/visibleeffectslist.h"
#include "engine/effects/engineeffectsmanager.h"
#include "util/assert.h"

namespace {
const unsigned int kEffectMessagePipeFifoSize = 2048;
const QString kEffectsXmlFile = QStringLiteral("effects.xml");
const QString kSoundColorFxGroup = QStringLiteral("[SoundColorFX]");
// AI-generated (Claude Code). Start of AI-generated text.
// The name of the QuickEffect chain preset that holds the four CFX.
const QString kSoundColorFxSetName = QStringLiteral("CFX SET");
// End of AI-generated text.
} // anonymous namespace

EffectsManager::EffectsManager(
        UserSettingsPointer pConfig,
        std::shared_ptr<ChannelHandleFactory> pChannelHandleFactory)
        : m_pConfig(pConfig),
          m_pChannelHandleFactory(pChannelHandleFactory),
          m_loEqFreq(ConfigKey(kMixerProfile, kLowEqFrequency), 0., 22040),
          m_hiEqFreq(ConfigKey(kMixerProfile, kHighEqFrequency), 0., 22040),
          m_initializedFromEffectsXml(false) {
    qRegisterMetaType<EffectChainMixMode>("EffectChainMixMode");

    m_pBackendManager = EffectsBackendManagerPointer(new EffectsBackendManager());

    auto [requestPipe, responsePipe] = makeTwoWayMessagePipe<EffectsRequest*,
            EffectsResponse>(kEffectMessagePipeFifoSize,
            kEffectMessagePipeFifoSize);

    m_pMessenger = EffectsMessengerPointer::create(std::move(requestPipe));
    m_pEngineEffectsManager = std::make_unique<EngineEffectsManager>(std::move(responsePipe));

    m_pEffectPresetManager = EffectPresetManagerPointer(
            new EffectPresetManager(pConfig, m_pBackendManager));

    m_pChainPresetManager = EffectChainPresetManagerPointer(
            new EffectChainPresetManager(pConfig, m_pBackendManager));

    m_pVisibleEffectsList = VisibleEffectsListPointer(new VisibleEffectsList());

    // Mix Two: the Sound Color FX buttons, as on Pioneer mixers.
    // cfxN (toggle) is each button's state; the selected effects run in
    // every deck's QuickEffect chain, which is on while any button is on.
    // cfxN_press / cfxN_press_shift apply the press rules (see
    // pressSoundColorFx()).
    for (int i = 0; i < kNumSoundColorFx; ++i) {
        auto pButton = std::make_unique<ControlPushButton>(
                ConfigKey(kSoundColorFxGroup, QStringLiteral("cfx%1").arg(i + 1)));
        pButton->setButtonMode(mixxx::control::ButtonMode::Toggle);
        ControlPushButton* pRawButton = pButton.get();
        QObject::connect(pRawButton,
                &ControlObject::valueChanged,
                pRawButton,
                [this](double) { soundColorFxChanged(); });
        m_soundColorFxButtons[i] = std::move(pButton);

        for (const bool shift : {false, true}) {
            auto pPress = std::make_unique<ControlPushButton>(ConfigKey(kSoundColorFxGroup,
                    QStringLiteral("cfx%1_press%2")
                            .arg(i + 1)
                            .arg(shift ? QStringLiteral("_shift") : QString())));
            ControlPushButton* pRawPress = pPress.get();
            QObject::connect(pRawPress,
                    &ControlObject::valueChanged,
                    pRawPress,
                    [this, i, shift](double value) {
                        if (value > 0) {
                            pressSoundColorFx(i, shift);
                        }
                    });
            if (shift) {
                m_soundColorFxPressShift[i] = std::move(pPress);
            } else {
                m_soundColorFxPress[i] = std::move(pPress);
            }
        }
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: the RELEASE FX controls. "Apply RELEASE FX on CFX" switches
    // the CFX buttons off.
    m_pPadFxManager = std::make_unique<PadFxManager>([this]() {
        for (int i = 0; i < kNumSoundColorFx; ++i) {
            m_soundColorFxButtons[i]->set(0.0);
        }
        soundColorFxChanged();
    });
    // End of AI-generated text.
}

// static
QString EffectsManager::soundColorFxName(int index) {
    static const std::array<QString, kNumSoundColorFx> kNames = {
            QStringLiteral("DUB ECHO"),
            QStringLiteral("SWEEP"),
            QStringLiteral("NOISE"),
            QStringLiteral("FILTER")};
    return index >= 0 && index < kNumSoundColorFx ? kNames[index] : QString();
}

QString EffectsManager::soundColorFxPreset(int index) const {
    // The DDJ-800's own set (shipped chains over org.mixtwo.colorfx.*).
    static const std::array<QString, kNumSoundColorFx> kDefaults = {
            QStringLiteral("DUB ECHO"),
            QStringLiteral("SWEEP"),
            QStringLiteral("NOISE"),
            QStringLiteral("FILTER")};
    if (index < 0 || index >= kNumSoundColorFx) {
        return QString();
    }
    const QString saved = m_pConfig->getValue(
            ConfigKey(kSoundColorFxGroup, QStringLiteral("cfx%1_preset").arg(index + 1)),
            QString());
    // The Mixxx stand-ins used before the Pioneer set existed: a profile
    // that still names one moves to the Pioneer effect of that button.
    static const QStringList kStandIns = {
            QStringLiteral("Filter Echo"),
            QStringLiteral("Dub Echo"),
            QStringLiteral("Moog Filter"),
            QStringLiteral("Pitch Shift"),
            QStringLiteral("White Noise"),
            QStringLiteral("Noise"),
            QStringLiteral("Filter")};
    if (saved.isEmpty() || kStandIns.contains(saved)) {
        return kDefaults[index];
    }
    return saved;
}

void EffectsManager::setSoundColorFxPreset(int index, const QString& presetName) {
    if (index < 0 || index >= kNumSoundColorFx) {
        return;
    }
    m_pConfig->setValue(
            ConfigKey(kSoundColorFxGroup, QStringLiteral("cfx%1_preset").arg(index + 1)),
            presetName);
    if (m_soundColorFxButtons[index]->get() > 0) {
        soundColorFxChanged();
    }
}

void EffectsManager::pressSoundColorFx(int index, bool shift) {
    if (index < 0 || index >= kNumSoundColorFx) {
        return;
    }
    const bool wasOn = m_soundColorFxButtons[index]->get() > 0;
    if (shift) {
        m_soundColorFxButtons[index]->set(wasOn ? 0.0 : 1.0);
    } else {
        for (int i = 0; i < kNumSoundColorFx; ++i) {
            m_soundColorFxButtons[i]->set(!wasOn && i == index ? 1.0 : 0.0);
        }
    }
    // Set by their owner, so the buttons do not call soundColorFxChanged().
    soundColorFxChanged();
}

void EffectsManager::soundColorFxChanged() {
    // One apply for several button changes in a row.
    if (m_soundColorFxApplyPending) {
        return;
    }
    m_soundColorFxApplyPending = true;
    QTimer::singleShot(0, m_soundColorFxButtons[0].get(), [this]() {
        m_soundColorFxApplyPending = false;
        applySoundColorFx();
    });
}

void EffectsManager::applySoundColorFx() {
    // AI-generated (Claude Code). Start of AI-generated text.
    // Every deck's QuickEffect chain holds the four button effects in its
    // four slots (soundColorFxSet()). A push switches the slots on and off;
    // the chain is loaded again only when a button's preset changes. So a
    // change of effect does not replace a running effect (no click), and
    // the engine fades each slot in and out. A chain with a quick effect
    // that the DJ chose keeps it until the first CFX push.
    bool on = false;
    for (int i = 0; i < kNumSoundColorFx; ++i) {
        on = on || m_soundColorFxButtons[i]->get() > 0;
    }
    const bool setChanged = soundColorFxSetNames() != m_soundColorFxSetNames;
    for (auto it = m_quickEffectChains.constBegin(); it != m_quickEffectChains.constEnd(); ++it) {
        const QuickEffectChainPointer& pChain = it.value();
        const bool holdsSet = pChain->presetName() == kSoundColorFxSetName;
        if ((on && !holdsSet) || (holdsSet && setChanged)) {
            loadSoundColorFxSet(pChain);
        }
        if (pChain->presetName() == kSoundColorFxSetName) {
            for (int i = 0; i < kNumSoundColorFx; ++i) {
                ControlObject::set(
                        ConfigKey(QuickEffectChain::formatEffectSlotGroup(it.key(), i),
                                QStringLiteral("enabled")),
                        m_soundColorFxButtons[i]->get() > 0 ? 1.0 : 0.0);
            }
        }
        ControlObject::set(ConfigKey(pChain->group(), QStringLiteral("enabled")),
                on ? 1.0 : 0.0);
    }
    m_soundColorFxSetNames = soundColorFxSetNames();
    // End of AI-generated text.
}

// AI-generated (Claude Code). Start of AI-generated text.
QStringList EffectsManager::soundColorFxSetNames() const {
    QStringList names;
    for (int i = 0; i < kNumSoundColorFx; ++i) {
        names.append(soundColorFxPreset(i));
    }
    return names;
}

EffectChainPresetPointer EffectsManager::soundColorFxSet() const {
    // Slot i holds the first effect of button i's preset, or nothing.
    QList<EffectPresetPointer> effects;
    EffectChainMixMode::Type mixMode = EffectChainMixMode::DrySlashWet;
    for (int i = 0; i < kNumSoundColorFx; ++i) {
        const EffectChainPresetPointer pChainPreset =
                m_pChainPresetManager->getPreset(soundColorFxPreset(i));
        EffectPresetPointer pEffect;
        if (pChainPreset) {
            if (i == 0) {
                mixMode = pChainPreset->mixMode();
            }
            for (const auto& pPreset : pChainPreset->effectPresets()) {
                if (pPreset && !pPreset->isEmpty()) {
                    pEffect = pPreset;
                    break;
                }
            }
        }
        effects.append(pEffect ? pEffect : EffectPresetPointer(new EffectPreset()));
    }
    return EffectChainPresetPointer::create(kSoundColorFxSetName, mixMode, 0.5, effects);
}

void EffectsManager::loadSoundColorFxSet(const QuickEffectChainPointer& pChain) {
    // Keep the COLOR knob where it is: the knob on the deck does not move
    // when the effect changes.
    const double superValue = pChain->getSuperParameter();
    pChain->loadChainPreset(soundColorFxSet());
    pChain->setSuperParameter(superValue, true);
}

bool EffectsManager::soundColorFxOwnsChain(const QuickEffectChainPointer& pChain) const {
    // Empty, the shipped default, the set, or only CFX effects (one of the
    // CFX chains or a mix of them): the buttons may load the set at start.
    const QString name = pChain->presetName();
    if (name.isEmpty() || name == kSoundColorFxSetName) {
        return true;
    }
    const EffectChainPresetPointer pDefault = m_pChainPresetManager->getDefaultQuickEffectPreset();
    if (pDefault && name == pDefault->name()) {
        return true;
    }
    for (const auto& pSlot : pChain->getEffectSlots()) {
        if (!pSlot || !pSlot->isLoaded()) {
            continue;
        }
        const EffectManifestPointer pManifest = pSlot->getManifest();
        if (!pManifest || !pManifest->id().startsWith(QStringLiteral("org.mixtwo.colorfx."))) {
            return false;
        }
    }
    return true;
}

void EffectsManager::adoptSoundColorFxChains() {
    for (const auto& pChain : std::as_const(m_quickEffectChains)) {
        if (soundColorFxOwnsChain(pChain)) {
            loadSoundColorFxSet(pChain);
        }
    }
    m_soundColorFxSetNames = soundColorFxSetNames();
}
// End of AI-generated text.

EffectsManager::~EffectsManager() {
    m_pMessenger->initiateShutdown();

    saveEffectsXml();

    // The EffectChains must be deleted before the EffectsBackends in case
    // there is an LV2 effect currently loaded.
    // ~LV2GroupState calls lilv_instance_free, which will segfault if called
    // after ~LV2Backend calls lilv_world_free.
    m_equalizerEffectChains.clear();
    m_quickStemEffectChains.clear();
    m_quickEffectChains.clear();
    // AI-generated (Claude Code). Start of AI-generated text.
    m_padFxChains.clear();
    // End of AI-generated text.
    m_standardEffectChains.clear();
    m_outputEffectChain.clear();
    m_effectChainSlotsByGroup.clear();

    m_pMessenger->processEffectsResponses();
}

void EffectsManager::setup() {
    // Add postfader effect chain slots
    addStandardEffectChains();
    addOutputEffectChain();
    // EQ and QuickEffect chain slots are initialized when PlayerManager creates decks.
    // Now read effects.xml to load defaults or restore previous states of standard
    // effect chains and QuickEffect chain, though only for decks that have been
    // created by now. For decks added later on see addDeck().
    // Note: flip this bool now so any deck potentially being added while
    // readEffectsXml() is running is also initialized.
    m_initializedFromEffectsXml = true;
    readEffectsXml();
    // Mix Two: the Sound Color FX buttons own the QuickEffect chains. Put
    // the chains in the buttons' state now (all off at start), so a chain
    // restored from effects.xml does not stay on with a stale effect.
    // AI-generated (Claude Code). Start of AI-generated text.
    // A chain gets the CFX set now only if it has no quick effect that the
    // DJ chose (see soundColorFxOwnsChain()).
    adoptSoundColorFxChains();
    // End of AI-generated text.
    applySoundColorFx();
}

void EffectsManager::registerInputChannel(const ChannelHandleAndGroup& handle_group) {
    VERIFY_OR_DEBUG_ASSERT(!m_registeredInputChannels.contains(handle_group)) {
        return;
    }
    m_registeredInputChannels.insert(handle_group);

    // EqualizerEffectChains, QuickEffectChains, and OutputEffectChains
    // only process one input channel, so they do not need to have new input
    // channels registered.
    for (EffectChainPointer pChainSlot : std::as_const(m_standardEffectChains)) {
        pChainSlot->registerInputChannel(handle_group);
    }
}

void EffectsManager::registerOutputChannel(const ChannelHandleAndGroup& handle_group) {
    VERIFY_OR_DEBUG_ASSERT(!m_registeredOutputChannels.contains(handle_group)) {
        return;
    }
    m_registeredOutputChannels.insert(handle_group);
}

void EffectsManager::addStandardEffectChains() {
    for (int i = 0; i < kNumStandardEffectUnits; ++i) {
        VERIFY_OR_DEBUG_ASSERT(!m_effectChainSlotsByGroup.contains(
                StandardEffectChain::formatEffectChainGroup(i))) {
            continue;
        }

        auto pChainSlot = StandardEffectChainPointer(
                new StandardEffectChain(i, this, m_pMessenger));

        m_standardEffectChains.append(pChainSlot);
        m_effectChainSlotsByGroup.insert(pChainSlot->group(), pChainSlot);
    }
}

void EffectsManager::addOutputEffectChain() {
    m_outputEffectChain = OutputEffectChainPointer(
            new OutputEffectChain(this, m_pMessenger));
    m_effectChainSlotsByGroup.insert(m_outputEffectChain->group(), m_outputEffectChain);
}

EffectChainPointer EffectsManager::getOutputEffectChain() const {
    return m_outputEffectChain;
}

EffectChainPointer EffectsManager::getStandardEffectChain(int unitNumber) const {
    VERIFY_OR_DEBUG_ASSERT(0 <= unitNumber && unitNumber < m_standardEffectChains.size()) {
        return EffectChainPointer();
    }
    return m_standardEffectChains.at(unitNumber);
}

void EffectsManager::addDeck(const ChannelHandleAndGroup& deckHandleGroup) {
    addEqualizerEffectChain(deckHandleGroup);
    addQuickEffectChain(deckHandleGroup);
    // AI-generated (Claude Code). Start of AI-generated text.
    addPadFxChain(deckHandleGroup);
    // End of AI-generated text.
    // If a deck is added after setup() was run we need to read effects.xml
    // again to initialize its QuickEffect chain, either with defaults or the
    // previous state.
    if (m_initializedFromEffectsXml) {
        readEffectsXmlSingleDeck(deckHandleGroup.m_name);
        // AI-generated (Claude Code). Start of AI-generated text.
        // Mix Two: a deck added later gets the CFX set by the same rule.
        const auto pChain = m_quickEffectChains.value(deckHandleGroup.m_name);
        if (pChain && soundColorFxOwnsChain(pChain)) {
            loadSoundColorFxSet(pChain);
        }
        applySoundColorFx();
        // End of AI-generated text.
    }
}

void EffectsManager::addStem(const ChannelHandleAndGroup& stemHandleGroup) {
    VERIFY_OR_DEBUG_ASSERT(!m_quickStemEffectChains.contains(
            QuickEffectChain::formatEffectChainGroup(stemHandleGroup.name()))) {
        return;
    }
    auto pChainSlot = QuickEffectChainPointer(
            new QuickEffectChain(stemHandleGroup, this, m_pMessenger));
    m_quickStemEffectChains.insert(stemHandleGroup.name(), pChainSlot);
    m_effectChainSlotsByGroup.insert(pChainSlot->group(), pChainSlot);

    // If a stem is added after setup() was run we need to read effects.xml
    // again to initialize its QuickEffect chain, either with defaults or the
    // previous state.
    if (m_initializedFromEffectsXml) {
        readEffectsXmlSingleDeckStem(stemHandleGroup.m_name);
    }
}

void EffectsManager::resetStemQuickFxKnob(const ChannelHandleAndGroup& stemHandleGroup) {
    VERIFY_OR_DEBUG_ASSERT(m_quickStemEffectChains.contains(stemHandleGroup.name())) {
        return;
    }
    auto pChainSlot = m_quickStemEffectChains[stemHandleGroup.name()];

    VERIFY_OR_DEBUG_ASSERT(pChainSlot) {
        return;
    }

    pChainSlot->resetToDefault();
}

void EffectsManager::addEqualizerEffectChain(const ChannelHandleAndGroup& deckHandleGroup) {
    VERIFY_OR_DEBUG_ASSERT(!m_equalizerEffectChains.contains(
            EqualizerEffectChain::formatEffectChainGroup(deckHandleGroup.name()))) {
        return;
    }

    auto pChainSlot = EqualizerEffectChainPointer(
            new EqualizerEffectChain(deckHandleGroup, this, m_pMessenger));

    m_equalizerEffectChains.insert(deckHandleGroup.name(), pChainSlot);
    m_effectChainSlotsByGroup.insert(pChainSlot->group(), pChainSlot);
}

void EffectsManager::addQuickEffectChain(const ChannelHandleAndGroup& deckHandleGroup) {
    VERIFY_OR_DEBUG_ASSERT(!m_quickEffectChains.contains(
            QuickEffectChain::formatEffectChainGroup(deckHandleGroup.name()))) {
        return;
    }

    auto pChainSlot = QuickEffectChainPointer(
            new QuickEffectChain(deckHandleGroup, this, m_pMessenger));

    m_quickEffectChains.insert(deckHandleGroup.name(), pChainSlot);
    m_effectChainSlotsByGroup.insert(pChainSlot->group(), pChainSlot);
}

// AI-generated (Claude Code). Start of AI-generated text.
void EffectsManager::addPadFxChain(const ChannelHandleAndGroup& deckHandleGroup) {
    if (m_padFxChains.contains(deckHandleGroup.name())) {
        return;
    }
    // The host reads the deck's controls, so they come first.
    m_pPadFxManager->addDeck(deckHandleGroup.name());
    auto pChain = PadFxChainPointer(new PadFxChain(deckHandleGroup,
            this,
            m_pMessenger,
            m_pBackendManager->getManifest(
                    PadFxHostEffect::getId(), EffectBackendType::BuiltIn)));
    m_padFxChains.insert(deckHandleGroup.name(), pChain);
}
// End of AI-generated text.

void EffectsManager::loadDefaultEqsAndQuickEffects() {
    auto pDefaultEqEffect = m_pChainPresetManager->getDefaultEqEffect();
    for (const auto& pEqChainSlot : std::as_const(m_equalizerEffectChains)) {
        const auto pEqEffectSlot = pEqChainSlot->getEffectSlot(0);
        VERIFY_OR_DEBUG_ASSERT(pEqEffectSlot) {
            return;
        }
        pEqEffectSlot->loadEffectWithDefaults(pDefaultEqEffect);
    }

    const auto pDefaultQuickEffectPreset =
            m_pChainPresetManager->getDefaultQuickEffectPreset();
    for (const auto& pChainSlot : std::as_const(m_quickEffectChains)) {
        pChainSlot->loadChainPreset(pDefaultQuickEffectPreset);
    }
}

EffectChainPointer EffectsManager::getEffectChain(
        const QString& group) const {
    return m_effectChainSlotsByGroup.value(group);
}

bool EffectsManager::isAdoptMetaknobSettingEnabled() const {
    return m_pConfig->getValue(ConfigKey("[Effects]", "AdoptMetaknobValue"), true);
}

void EffectsManager::readEffectsXml() {
    QDir settingsPath(m_pConfig->getSettingsPath());
    QFile file(settingsPath.absoluteFilePath(kEffectsXmlFile));
    QDomDocument doc;

    if (file.open(QIODevice::ReadOnly)) {
        doc.setContent(&file);
    }
    file.close();

    // Note: QuickEffect and EQ chains are created only for existing main decks,
    // thus only for those the configured presets are requested
    const QStringList deckStrings = m_quickEffectChains.keys();
    EffectsXmlData data = m_pChainPresetManager->readEffectsXml(doc, deckStrings);

    for (int i = 0; i < data.standardEffectChainPresets.size(); i++) {
        m_standardEffectChains.value(i)->loadChainPreset(data.standardEffectChainPresets.at(i));
    }

    if (!data.outputChainPreset.isNull()) {
        m_outputEffectChain->loadChainPreset(data.outputChainPreset);
    }

    QHashIterator<QString, EffectManifestPointer> eqIt(data.eqEffectManifests);
    while (eqIt.hasNext()) {
        eqIt.next();
        auto pChainSlot = m_equalizerEffectChains.value(eqIt.key());
        if (pChainSlot) {
            const auto pEffectSlot = pChainSlot->getEffectSlot(0);
            VERIFY_OR_DEBUG_ASSERT(pEffectSlot) {
                return;
            }
            pEffectSlot->loadEffectWithDefaults(eqIt.value());
        }
    }

    QHashIterator<QString, EffectChainPresetPointer> qeDataIt(data.quickEffectChainPresets);
    while (qeDataIt.hasNext()) {
        qeDataIt.next();
        auto pChainSlot = m_quickEffectChains.value(qeDataIt.key());
        if (pChainSlot) {
            pChainSlot->loadChainPreset(qeDataIt.value());
        }
    }

    QHashIterator<QString, EffectChainPresetPointer> qseDataIt(data.quickStemEffectChainPresets);
    while (qseDataIt.hasNext()) {
        qseDataIt.next();
        auto pChainSlot = m_quickStemEffectChains.value(qseDataIt.key());
        if (pChainSlot) {
            pChainSlot->loadChainPreset(qseDataIt.value());
        }
    }

    m_pVisibleEffectsList->readEffectsXml(doc, m_pBackendManager);
}

void EffectsManager::readEffectsXmlSingleDeck(const QString& deckGroup) {
    QDir settingsPath(m_pConfig->getSettingsPath());
    QFile file(settingsPath.absoluteFilePath(kEffectsXmlFile));
    QDomDocument doc;

    if (file.open(QIODevice::ReadOnly)) {
        doc.setContent(&file);
    }
    file.close();

    EffectXmlDataSingleDeck data =
            m_pChainPresetManager->readEffectsXmlSingleDeck(doc, deckGroup);

    // Load EQ effect
    auto pEqChainSlot = m_equalizerEffectChains.value(deckGroup);
    if (pEqChainSlot) {
        const auto pEffectSlot = pEqChainSlot->getEffectSlot(0);
        VERIFY_OR_DEBUG_ASSERT(pEffectSlot) {
            return;
        }
        pEffectSlot->loadEffectWithDefaults(data.eqEffectManifest);
    }

    // Load Quick Effect
    auto pQuickEffectChainSlot = m_quickEffectChains.value(deckGroup);
    if (pQuickEffectChainSlot) {
        pQuickEffectChainSlot->loadChainPreset(data.quickEffectChainPreset);
    }
}

void EffectsManager::readEffectsXmlSingleDeckStem(const QString& deckStemGroup) {
    QDir settingsPath(m_pConfig->getSettingsPath());
    QFile file(settingsPath.absoluteFilePath(kEffectsXmlFile));
    QDomDocument doc;

    if (file.open(QIODevice::ReadOnly)) {
        doc.setContent(&file);
    }
    file.close();

    EffectChainPresetPointer pPreset =
            m_pChainPresetManager->readEffectsXmlSingleDeckStem(doc, deckStemGroup);

    auto pQuickEffectChainSlot = m_quickStemEffectChains.value(deckStemGroup);
    if (pQuickEffectChainSlot) {
        pQuickEffectChainSlot->loadChainPreset(pPreset);
    }
}

void EffectsManager::saveEffectsXml() {
    QDomDocument doc(EffectXml::kRoot);
    doc.setContent(EffectXml::kFileHeader);
    QDomElement rootElement = doc.createElement(EffectXml::kRoot);
    rootElement.setAttribute(
            "schemaVersion", QString::number(EffectXml::kXmlSchemaVersion));
    doc.appendChild(rootElement);

    QHash<QString, EffectManifestPointer> eqEffectManifests;
    eqEffectManifests.reserve(m_equalizerEffectChains.size());
    QHashIterator<QString, EqualizerEffectChainPointer> eqIt(m_equalizerEffectChains);
    while (eqIt.hasNext()) {
        eqIt.next();
        const auto pEffectSlot = eqIt.value()->getEffectSlot(0);
        VERIFY_OR_DEBUG_ASSERT(pEffectSlot) {
            return;
        }
        auto pManifest = pEffectSlot->getManifest();
        eqEffectManifests.insert(eqIt.key(), pManifest);
    }

    QHash<QString, EffectChainPresetPointer> quickEffectChainPresets;
    quickEffectChainPresets.reserve(m_quickEffectChains.size());
    QHashIterator<QString, QuickEffectChainPointer> qeIt(m_quickEffectChains);
    while (qeIt.hasNext()) {
        qeIt.next();
        auto* pQuickEffectChain = qeIt.value().data();
        auto pPreset = EffectChainPresetPointer::create(pQuickEffectChain);
        quickEffectChainPresets.insert(qeIt.key(), pPreset);
    }

    QHash<QString, EffectChainPresetPointer> quickStemEffectChainPresets;
    quickStemEffectChainPresets.reserve(m_quickStemEffectChains.size());
    QHashIterator<QString, QuickEffectChainPointer> qseIt(m_quickStemEffectChains);
    while (qseIt.hasNext()) {
        qseIt.next();
        auto* pQuickEffectChain = qseIt.value().data();
        auto pPreset = EffectChainPresetPointer::create(pQuickEffectChain);
        quickStemEffectChainPresets.insert(qseIt.key(), pPreset);
    }

    QList<EffectChainPresetPointer> standardEffectChainPresets;
    standardEffectChainPresets.reserve(m_standardEffectChains.size());
    for (const auto& pChainSlot : std::as_const(m_standardEffectChains)) {
        auto* pChain = pChainSlot.data();
        auto pPreset = EffectChainPresetPointer::create(pChain);
        standardEffectChainPresets.append(pPreset);
    }

    const auto outputChainPreset = m_outputEffectChain.isNull()
            // required for tests when no output effect chain exists
            ? EffectChainPresetPointer::create()
            // no ownership concerns apply because we're just calling
            // EffectChainPreset::EffectChainPreset(const EffectChain* chain)
            : EffectChainPresetPointer::create(m_outputEffectChain.data());

    m_pChainPresetManager->saveEffectsXml(&doc,
            EffectsXmlData{
                    eqEffectManifests,
                    quickEffectChainPresets,
                    quickStemEffectChainPresets,
                    standardEffectChainPresets,
                    outputChainPreset});

    m_pVisibleEffectsList->saveEffectsXml(&doc, m_pBackendManager);

    QDir settingsPath(m_pConfig->getSettingsPath());
    if (!settingsPath.exists()) {
        return;
    }
    QFile file(settingsPath.absoluteFilePath(kEffectsXmlFile));
    if (!file.open(QIODevice::Truncate | QIODevice::WriteOnly)) {
        qWarning() << "EffectsManager: could not save effects.xml file";
        return;
    }
    file.write(doc.toString().toUtf8());
    file.close();
}
