// AI-generated (Claude Code). Start of AI-generated text.
// Tests of the Mix Two BEAT FX roster: the 34 effects of the rekordbox 6
// selector in its order, the DDJ-800 positions, the rekordbox names, the
// identity load of `beatfx_select` (also for a hidden effect, and nothing for
// an effect that is not built), and the step labels.
#include <gtest/gtest.h>

#include <QDomDocument>
#include <QSet>
#include <QStringList>

#include "effects/backends/builtin/beatfxroster.h"
#include "effects/backends/effectmanifest.h"
#include "effects/backends/effectsbackend.h"
#include "effects/backends/effectsbackendmanager.h"
#include "effects/presets/effectxmlelements.h"
#include "effects/visibleeffectslist.h"
#include "mixxxtest.h"

namespace {

class BeatFxRosterTest : public MixxxTest {
  protected:
    BeatFxRosterTest()
            : m_pBackendManager(new EffectsBackendManager()) {
    }
    EffectsBackendManagerPointer m_pBackendManager;
};

TEST_F(BeatFxRosterTest, RosterHas34UniqueIdsInRekordboxOrder) {
    ASSERT_EQ(34u, beatfx::kRoster.size());
    QSet<QString> ids;
    for (int number = 1; number <= 34; ++number) {
        const QString id = beatfx::rosterId(number);
        EXPECT_TRUE(id.startsWith(QStringLiteral("org.mixtwo.beatfx."))) << number;
        ids.insert(id);
        EXPECT_EQ(number, beatfx::rosterNumber(id));
    }
    EXPECT_EQ(34, ids.size());
    EXPECT_EQ(QStringLiteral("org.mixtwo.beatfx.delay"), beatfx::rosterId(1));
    EXPECT_EQ(QStringLiteral("org.mixtwo.beatfx.stretch"), beatfx::rosterId(34));
    EXPECT_TRUE(beatfx::rosterId(0).isEmpty());
    EXPECT_TRUE(beatfx::rosterId(35).isEmpty());
    EXPECT_EQ(0, beatfx::rosterNumber(QStringLiteral("org.mixxx.effects.echo")));
}

TEST_F(BeatFxRosterTest, Ddj800PositionsMapToTheFourteen) {
    // DDJ-800 BEAT FX SELECT positions 1-14 in printed order, as roster
    // numbers (written out on purpose).
    const int expected[14] = {24, 2, 15, 4, 5, 6, 21, 8, 9, 10, 11, 12, 22, 23};
    for (int position = 1; position <= 14; ++position) {
        EXPECT_EQ(expected[position - 1], beatfx::ddj800RosterNumber(position)) << position;
    }
    EXPECT_EQ(0, beatfx::ddj800RosterNumber(0));
    EXPECT_EQ(0, beatfx::ddj800RosterNumber(15));
}

// Every built Mix Two BEAT FX is in the roster, and its name is the
// rekordbox name.
TEST_F(BeatFxRosterTest, EveryBuiltBeatFxIsInTheRosterWithTheRekordboxName) {
    int built = 0;
    for (const auto& pManifest :
            m_pBackendManager->getManifestsForBackend(EffectBackendType::BuiltIn)) {
        if (!pManifest->id().startsWith(QStringLiteral("org.mixtwo.beatfx."))) {
            continue;
        }
        ++built;
        EXPECT_NE(0, beatfx::rosterNumber(pManifest->id())) << pManifest->id().toStdString();
        EXPECT_EQ(beatfx::rosterName(pManifest->id()).toStdString(),
                pManifest->name().toStdString());
    }
    EXPECT_GE(built, 15);
}

TEST_F(BeatFxRosterTest, SelectLoadsByIdentityAndLeavesTheVisibleListAlone) {
    // The DJ has hidden ECHO: the saved visible list holds only TRANS.
    QDomDocument doc;
    QDomElement root = doc.createElement(EffectXml::kRoot);
    doc.appendChild(root);
    QDomElement visibleElement = doc.createElement(EffectXml::kVisibleEffects);
    root.appendChild(visibleElement);
    QDomElement effectElement = doc.createElement(EffectXml::kEffect);
    visibleElement.appendChild(effectElement);
    QDomElement idElement = doc.createElement(EffectXml::kEffectId);
    idElement.appendChild(doc.createTextNode(QStringLiteral("org.mixtwo.beatfx.trans")));
    effectElement.appendChild(idElement);
    QDomElement backendElement = doc.createElement(EffectXml::kEffectBackendType);
    backendElement.appendChild(doc.createTextNode(
            EffectsBackend::backendTypeToString(EffectBackendType::BuiltIn)));
    effectElement.appendChild(backendElement);
    QDomElement hiddenElement = doc.createElement(EffectXml::kHiddenEffects);
    root.appendChild(hiddenElement);
    for (const auto& pManifest : m_pBackendManager->getManifests()) {
        if (pManifest->id() == QStringLiteral("org.mixtwo.beatfx.trans")) {
            continue;
        }
        QDomElement hidden = doc.createElement(EffectXml::kEffect);
        hiddenElement.appendChild(hidden);
        QDomElement hiddenId = doc.createElement(EffectXml::kEffectId);
        hiddenId.appendChild(doc.createTextNode(pManifest->id()));
        hidden.appendChild(hiddenId);
        QDomElement hiddenBackend = doc.createElement(EffectXml::kEffectBackendType);
        hiddenBackend.appendChild(doc.createTextNode(
                EffectsBackend::backendTypeToString(pManifest->backendType())));
        hidden.appendChild(hiddenBackend);
    }
    VisibleEffectsList visible;
    visible.readEffectsXml(doc, m_pBackendManager);
    const int visibleCount = visible.getList().size();
    ASSERT_EQ(1, visibleCount);

    // DDJ-800 position 2 is ECHO, roster number 2: it loads by its id.
    const auto pEcho = beatfx::beatFxSelectManifest(
            beatfx::ddj800RosterNumber(2), m_pBackendManager);
    ASSERT_TRUE(pEcho);
    EXPECT_EQ(QStringLiteral("org.mixtwo.beatfx.echo"), pEcho->id());
    // The selection does not show the hidden effect or change the order.
    EXPECT_EQ(visibleCount, visible.getList().size());
    EXPECT_EQ(-1, visible.indexOf(pEcho));
}

TEST_F(BeatFxRosterTest, SelectOfAMissingEffectGivesNothing) {
    // ROBOT (19) waits for the owner's recording, so it is not built.
    EXPECT_FALSE(beatfx::beatFxSelectManifest(19, m_pBackendManager));
    EXPECT_FALSE(beatfx::beatFxSelectManifest(0, m_pBackendManager));
    EXPECT_FALSE(beatfx::beatFxSelectManifest(35, m_pBackendManager));
    EXPECT_FALSE(beatfx::beatFxSelectManifest(-3, m_pBackendManager));
    EXPECT_TRUE(beatfx::beatFxSelectManifest(24, m_pBackendManager));
}

TEST(BeatFxStepLabelTest, ReverbAndPitchLabelsArePercent) {
    const QString reverb = QStringLiteral("org.mixtwo.beatfx.reverb");
    EXPECT_EQ(QStringLiteral("1 %"), beatfx::stepLabel(reverb, 0));
    EXPECT_EQ(QStringLiteral("50 %"), beatfx::stepLabel(reverb, 4));
    EXPECT_EQ(QStringLiteral("100 %"), beatfx::stepLabel(reverb, 8));
    EXPECT_TRUE(beatfx::stepLabel(reverb, 9).isEmpty());
    const QString pitch = QStringLiteral("org.mixtwo.beatfx.pitch");
    EXPECT_EQ(QStringLiteral("-50 %"), beatfx::stepLabel(pitch, 0));
    EXPECT_EQ(QStringLiteral("-12.5 %"), beatfx::stepLabel(pitch, 3));
    EXPECT_EQ(QStringLiteral("0 %"), beatfx::stepLabel(pitch, 4));
    EXPECT_EQ(QStringLiteral("+100 %"), beatfx::stepLabel(pitch, 8));
}

TEST(BeatFxStepLabelTest, OtherEffectsShowBeats) {
    EXPECT_EQ(QStringLiteral("1/16"),
            beatfx::stepLabel(QStringLiteral("org.mixtwo.beatfx.echo"), 0));
    EXPECT_EQ(QStringLiteral("16"),
            beatfx::stepLabel(QStringLiteral("org.mixtwo.beatfx.echo"), 8));
    EXPECT_EQ(QStringLiteral("64"),
            beatfx::stepLabel(QStringLiteral("org.mixtwo.beatfx.flanger"), 10));
    EXPECT_EQ(QStringLiteral("-64"),
            beatfx::stepLabel(QStringLiteral("org.mixtwo.beatfx.mobiussaw"), 0));
    EXPECT_TRUE(beatfx::stepLabel(QStringLiteral("org.mixtwo.beatfx.echo"), 9).isEmpty());
}

} // namespace
// End of AI-generated text.
