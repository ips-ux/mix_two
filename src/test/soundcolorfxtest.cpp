// Mix Two: the Sound Color FX press rules and the combined QuickEffect chain
// (EffectsManager::pressSoundColorFx()).
#include <gtest/gtest.h>

#include <QCoreApplication>

#include "control/controlobject.h"
#include "effects/backends/builtin/flangereffect.h"
#include "effects/backends/effectsbackendmanager.h"
#include "effects/chains/quickeffectchain.h"
#include "effects/effectsmanager.h"
#include "effects/effectslot.h"
#include "effects/presets/effectchainpreset.h"
#include "engine/channelhandle.h"
#include "test/mixxxtest.h"

namespace {

const QString kGroup = QStringLiteral("[SoundColorFX]");
const QString kDeck = QStringLiteral("[Channel1]");

class SoundColorFxTest : public MixxxTest {
  protected:
    void SetUp() override {
        makeManager();
    }

    void TearDown() override {
        m_pEffectsManager.reset();
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    // A new EffectsManager, as at a start of Mix Two. The one before it
    // saves effects.xml when it goes.
    void makeManager() {
        m_pEffectsManager.reset();
        auto pChannelHandleFactory = std::make_shared<ChannelHandleFactory>();
        m_pEffectsManager = std::make_shared<EffectsManager>(config(), pChannelHandleFactory);
        const QString mainGroup = QStringLiteral("[MasterOutput]");
        m_pEffectsManager->registerInputChannel(ChannelHandleAndGroup(
                pChannelHandleFactory->getOrCreateHandle(mainGroup), mainGroup));
        const QString mainOut = QStringLiteral("[Master]");
        m_pEffectsManager->registerOutputChannel(ChannelHandleAndGroup(
                pChannelHandleFactory->getOrCreateHandle(mainOut), mainOut));
        const ChannelHandleAndGroup deck(pChannelHandleFactory->getOrCreateHandle(kDeck), kDeck);
        m_pEffectsManager->registerInputChannel(deck);
        m_pEffectsManager->addDeck(deck);
        m_pEffectsManager->setup();
        QCoreApplication::processEvents();
    }

    // The slots of the deck's QuickEffect chain that are on, "1" or "0"
    // each, in slot order.
    QString slotsOn() const {
        QString result;
        for (int i = 0; i < EffectsManager::kNumSoundColorFx; ++i) {
            result += ControlObject::get(ConfigKey(
                              QuickEffectChain::formatEffectSlotGroup(kDeck, i),
                              QStringLiteral("enabled"))) > 0
                    ? QChar('1')
                    : QChar('0');
        }
        return result;
    }

    QString presetName() const {
        const auto pChain = m_pEffectsManager->getQuickEffectChain(kDeck);
        return pChain ? pChain->presetName() : QString();
    }
    // End of AI-generated text.

    QString state() const {
        QString result;
        for (int i = 1; i <= EffectsManager::kNumSoundColorFx; ++i) {
            result += ControlObject::get(ConfigKey(kGroup, QStringLiteral("cfx%1").arg(i))) > 0
                    ? QChar('1')
                    : QChar('0');
        }
        return result;
    }

    void press(int index, bool shift) {
        m_pEffectsManager->pressSoundColorFx(index, shift);
        QCoreApplication::processEvents();
    }

    double quickEffectEnabled() const {
        return ControlObject::get(ConfigKey(
                QuickEffectChain::formatEffectChainGroup(kDeck), QStringLiteral("enabled")));
    }

    std::shared_ptr<EffectsManager> m_pEffectsManager;
};

TEST_F(SoundColorFxTest, PressRules) {
    press(0, false); // DUB ECHO
    EXPECT_EQ(QStringLiteral("1000"), state());
    press(1, true); // SHIFT + SWEEP: both
    EXPECT_EQ(QStringLiteral("1100"), state());
    press(0, true); // SHIFT + DUB ECHO: off, SWEEP stays
    EXPECT_EQ(QStringLiteral("0100"), state());
    press(2, false); // NOISE: only NOISE
    EXPECT_EQ(QStringLiteral("0010"), state());
    press(3, true); // SHIFT + FILTER: NOISE and FILTER
    EXPECT_EQ(QStringLiteral("0011"), state());
    press(2, false); // NOISE again (on), no SHIFT: all off
    EXPECT_EQ(QStringLiteral("0000"), state());
    EXPECT_EQ(0.0, quickEffectEnabled());
}

// Mix Two: the chain holds the four button effects all the time (the preset
// "CFX SET"); a push switches slots on and off, so the chain is not loaded
// again. This test asserted the old combined preset names before.
TEST_F(SoundColorFxTest, SeveralEffectsShareTheChain) {
    m_pEffectsManager->setSoundColorFxPreset(2, QStringLiteral("NOISE"));
    m_pEffectsManager->setSoundColorFxPreset(3, QStringLiteral("FILTER"));
    press(2, false);
    press(3, true);
    EXPECT_EQ(1.0, quickEffectEnabled());
    EXPECT_EQ(QStringLiteral("CFX SET"), presetName());
    EXPECT_EQ(QStringLiteral("0011"), slotsOn());
    press(3, true); // SHIFT + FILTER off: NOISE alone
    EXPECT_EQ(QStringLiteral("CFX SET"), presetName());
    EXPECT_EQ(QStringLiteral("0010"), slotsOn());
    EXPECT_EQ(1.0, quickEffectEnabled());
}

// AI-generated (Claude Code). Start of AI-generated text.
// The five other rekordbox SOUND COLOR FX can be chosen for a button in the
// USER mode; the chosen one plays from the button's slot.
TEST_F(SoundColorFxTest, TheOtherFiveCanBeChosenForAButton) {
    const QStringList names = {QStringLiteral("SPACE"),
            QStringLiteral("CRUSH"),
            QStringLiteral("PITCH"),
            QStringLiteral("JET"),
            QStringLiteral("GATE COMP")};
    for (const QString& name : names) {
        ASSERT_TRUE(m_pEffectsManager->getChainPresetManager()->getPreset(name))
                << name.toStdString();
    }
    m_pEffectsManager->setSoundColorFxPreset(1, QStringLiteral("SPACE"));
    press(1, false);
    QCoreApplication::processEvents();
    const auto pSlot = m_pEffectsManager->getQuickEffectChain(kDeck)->getEffectSlot(1);
    ASSERT_TRUE(pSlot && pSlot->getManifest());
    EXPECT_EQ(QStringLiteral("org.mixtwo.colorfx.space"), pSlot->getManifest()->id());
    EXPECT_EQ(QStringLiteral("0100"), slotsOn());
}

TEST_F(SoundColorFxTest, SelectChangesSlotsNotThePreset) {
    const auto pChain = m_pEffectsManager->getQuickEffectChain(kDeck);
    ASSERT_TRUE(pChain);
    press(0, false); // DUB ECHO
    EXPECT_EQ(QStringLiteral("1000"), slotsOn());
    const auto pSlot = pChain->getEffectSlot(0);
    ASSERT_TRUE(pSlot);
    const auto pLoaded = pSlot->getManifest();
    press(1, false); // SWEEP: DUB ECHO goes off
    EXPECT_EQ(QStringLiteral("0100"), slotsOn());
    EXPECT_EQ(QStringLiteral("CFX SET"), presetName());
    // The DUB ECHO slot keeps its effect: nothing was loaded again.
    EXPECT_EQ(pLoaded, pSlot->getManifest());
    ASSERT_TRUE(pLoaded);
    EXPECT_EQ(QStringLiteral("org.mixtwo.colorfx.dubecho"), pLoaded->id());
    press(1, false); // SWEEP again: all off
    EXPECT_EQ(0.0, quickEffectEnabled());
}

TEST_F(SoundColorFxTest, SelectKeepsTheColorKnob) {
    const QString chainGroup = QuickEffectChain::formatEffectChainGroup(kDeck);
    ControlObject::set(ConfigKey(chainGroup, QStringLiteral("super1")), 0.8);
    press(0, false);
    press(1, false);
    EXPECT_DOUBLE_EQ(0.8, ControlObject::get(ConfigKey(chainGroup, QStringLiteral("super1"))));
}

// At the start the set goes into a deck that has the shipped default quick
// effect (here: nothing saved yet).
TEST_F(SoundColorFxTest, StartLoadsTheSetOverTheDefault) {
    EXPECT_EQ(QStringLiteral("CFX SET"), presetName());
    EXPECT_EQ(QStringLiteral("0000"), slotsOn());
    EXPECT_EQ(0.0, quickEffectEnabled());
}

// A quick effect that the DJ chose stays at the start; the first CFX push
// loads the set, as before.
TEST_F(SoundColorFxTest, StartKeepsAChosenQuickEffect) {
    const auto pManifest = m_pEffectsManager->getBackendManager()->getManifest(
            FlangerEffect::getId(), EffectBackendType::BuiltIn);
    ASSERT_TRUE(pManifest);
    const auto pChosen = EffectChainPresetPointer(new EffectChainPreset(pManifest));
    m_pEffectsManager->getQuickEffectChain(kDeck)->loadChainPreset(pChosen);
    const QString chosenName = presetName();
    ASSERT_NE(QStringLiteral("CFX SET"), chosenName);

    makeManager(); // the next start reads the saved quick effect
    EXPECT_EQ(chosenName, presetName());
    press(2, false); // NOISE
    EXPECT_EQ(QStringLiteral("CFX SET"), presetName());
    EXPECT_EQ(QStringLiteral("0010"), slotsOn());
}
// End of AI-generated text.

} // namespace
