// AI-generated (Claude Code). Start of AI-generated text.
// Tests of the control beatfx_select of an effect slot, with the real
// effects manager and the built-in effects: a request loads the BEAT FX of
// that roster number by its id and reads it back; a number without a built
// effect changes nothing; a hidden effect loads and the DJ's visible list
// stays as it is.
#include <gtest/gtest.h>

#include <memory>

#include "control/controlproxy.h"
#include "effects/backends/builtin/beatfxroster.h"
#include "effects/effectchain.h"
#include "effects/effectslot.h"
#include "effects/effectsmanager.h"
#include "effects/presets/effectchainpreset.h"
#include "effects/visibleeffectslist.h"
#include "engine/channelhandle.h"
#include "test/mixxxtest.h"

namespace {

const QString kGroup = QStringLiteral("[EffectRack1_EffectUnit1_Effect1]");
const QString kEcho = QStringLiteral("org.mixtwo.beatfx.echo");

class BeatFxSelectSlotTest : public MixxxTest {
  protected:
    void SetUp() override {
        auto pChannelHandleFactory = std::make_shared<ChannelHandleFactory>();
        m_pEffectsManager = std::make_shared<EffectsManager>(config(), pChannelHandleFactory);
        const QString mainOutputGroup = QStringLiteral("[MasterOutput]");
        m_pEffectsManager->registerInputChannel(ChannelHandleAndGroup(
                pChannelHandleFactory->getOrCreateHandle(mainOutputGroup), mainOutputGroup));
        m_pEffectsManager->setup();
        m_pSlot = m_pEffectsManager->getStandardEffectChain(0)->getEffectSlot(0);
        m_pSelect = std::make_unique<ControlProxy>(kGroup, QStringLiteral("beatfx_select"));
        m_pLoaded = std::make_unique<ControlProxy>(kGroup, QStringLiteral("loaded_effect"));
    }

    void TearDown() override {
        m_pSelect.reset();
        m_pLoaded.reset();
        m_pSlot.reset();
        for (int unitIndex = 0; unitIndex < kNumStandardEffectUnits; ++unitIndex) {
            const auto pChain = m_pEffectsManager->getStandardEffectChain(unitIndex);
            auto pEmptyPreset = EffectChainPresetPointer::create();
            pEmptyPreset->setName(QString());
            pChain->loadChainPreset(pEmptyPreset);
        }
        m_pEffectsManager.reset();
    }

    QString loadedId() const {
        return m_pSlot->isLoaded() ? m_pSlot->getManifest()->id() : QString();
    }

    std::shared_ptr<EffectsManager> m_pEffectsManager;
    EffectSlotPointer m_pSlot;
    std::unique_ptr<ControlProxy> m_pSelect;
    std::unique_ptr<ControlProxy> m_pLoaded;
};

TEST_F(BeatFxSelectSlotTest, RequestLoadsByIdentityAndReadsBack) {
    ASSERT_TRUE(m_pSlot);
    m_pSelect->set(2);
    EXPECT_EQ(kEcho, loadedId());
    EXPECT_EQ(2.0, m_pSelect->get());
    // The visible list shows ECHO, so loaded_effect gives its place there.
    const auto pVisible = m_pEffectsManager->getVisibleEffectsList();
    EXPECT_EQ(pVisible->indexOf(m_pSlot->getManifest()) + 1, m_pLoaded->get());

    m_pSelect->set(24);
    EXPECT_EQ(QStringLiteral("org.mixtwo.beatfx.lowcutecho"), loadedId());
    EXPECT_EQ(24.0, m_pSelect->get());
}

TEST_F(BeatFxSelectSlotTest, NumberWithoutAnEffectChangesNothing) {
    m_pSelect->set(2);
    ASSERT_EQ(kEcho, loadedId());
    // ROBOT (19) is not built; 0, 35 and -3 are not roster numbers.
    for (const double value : {19.0, 0.0, 35.0, -3.0}) {
        m_pSelect->set(value);
        EXPECT_EQ(kEcho, loadedId()) << value;
        EXPECT_EQ(2.0, m_pSelect->get()) << value;
    }
    // 2.6 rounds to 3, PING PONG.
    m_pSelect->set(2.6);
    EXPECT_EQ(QStringLiteral("org.mixtwo.beatfx.pingpong"), loadedId());
    EXPECT_EQ(3.0, m_pSelect->get());
}

TEST_F(BeatFxSelectSlotTest, AnEffectThatIsNotABeatFxReadsBackZero) {
    m_pSelect->set(2);
    const auto pVisible = m_pEffectsManager->getVisibleEffectsList();
    int other = -1;
    for (int i = 0; i < pVisible->getList().size(); ++i) {
        if (beatfx::rosterNumber(pVisible->at(i)->id()) == 0) {
            other = i;
            break;
        }
    }
    ASSERT_GE(other, 0);
    m_pLoaded->set(other + 1);
    EXPECT_EQ(pVisible->at(other)->id(), loadedId());
    EXPECT_EQ(0.0, m_pSelect->get());
}

TEST_F(BeatFxSelectSlotTest, HiddenEffectLoadsAndTheVisibleListStays) {
    const auto pVisible = m_pEffectsManager->getVisibleEffectsList();
    QList<EffectManifestPointer> withoutEcho;
    for (const auto& pManifest : pVisible->getList()) {
        if (pManifest->id() != kEcho) {
            withoutEcho.append(pManifest);
        }
    }
    pVisible->setList(withoutEcho);
    const QList<EffectManifestPointer> before = pVisible->getList();

    m_pSelect->set(2);
    EXPECT_EQ(kEcho, loadedId());
    EXPECT_EQ(2.0, m_pSelect->get());
    // ECHO is hidden: it has no place in the visible list.
    EXPECT_EQ(0.0, m_pLoaded->get());
    EXPECT_EQ(before, pVisible->getList());
}

} // namespace
// End of AI-generated text.
