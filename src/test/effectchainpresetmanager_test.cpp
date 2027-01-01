// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/presets/effectchainpresetmanager.h"

#include <gtest/gtest.h>

#include <QDir>
#include <QDomDocument>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QStringList>
#include <QTemporaryDir>

#include "effects/backends/effectmanifest.h"
#include "effects/backends/effectsbackendmanager.h"
#include "effects/presets/effectchainpreset.h"
#include "effects/presets/effectxmlelements.h"
#include "test/mixxxtest.h"

namespace {

const QStringList kDecks = {QStringLiteral("[Channel1]")};

QStringList namesOf(const QList<EffectChainPresetPointer>& presets) {
    QStringList names;
    for (const auto& pPreset : presets) {
        names.append(pPreset->name());
    }
    return names;
}

/// A profile folder of its own, with the shipped resources of the program.
/// Each manager is one start of the program with this profile. No test saves
/// effects.xml, as when the first start was stopped before its end.
class EffectChainPresetManagerTest : public MixxxTest {
  protected:
    void SetUp() override {
        ASSERT_TRUE(m_profile.isValid());
        ASSERT_TRUE(QDir(config()->getResourcePath() + QStringLiteral("/effects/chains"))
                        .exists());
        m_pProfileConfig = UserSettingsPointer(new UserSettings(
                m_profile.filePath(QStringLiteral("mixxx.cfg")),
                config()->getResourcePath(),
                m_profile.path()));
    }

    std::unique_ptr<EffectChainPresetManager> start(const QDomDocument& effectsXml) {
        auto pManager = std::make_unique<EffectChainPresetManager>(
                m_pProfileConfig, m_pBackendManager);
        pManager->readEffectsXml(effectsXml, kDecks);
        return pManager;
    }

    QTemporaryDir m_profile;
    UserSettingsPointer m_pProfileConfig;
    EffectsBackendManagerPointer m_pBackendManager{new EffectsBackendManager()};
};

TEST_F(EffectChainPresetManagerTest, SecondStartWithoutEffectsXmlKeepsTheShippedPresets) {
    const auto pFirst = start(QDomDocument());
    const QStringList firstNames = namesOf(pFirst->getPresetsSorted());
    const QStringList firstQuickNames = namesOf(pFirst->getQuickEffectPresetsSorted());
    // The empty preset and the shipped presets.
    ASSERT_GT(firstNames.size(), 1);
    ASSERT_GT(firstQuickNames.size(), firstNames.size());

    // The profile now has the copied presets, but no effects.xml.
    const auto pSecond = start(QDomDocument());
    EXPECT_EQ(firstNames, namesOf(pSecond->getPresetsSorted()));
    EXPECT_EQ(firstQuickNames, namesOf(pSecond->getQuickEffectPresetsSorted()));
}

TEST_F(EffectChainPresetManagerTest, ResetToDefaultsKeepsTheShippedPresets) {
    const QStringList firstNames = namesOf(start(QDomDocument())->getPresetsSorted());

    const auto pSecond = start(QDomDocument());
    pSecond->resetToDefaults();
    EXPECT_EQ(firstNames, namesOf(pSecond->getPresetsSorted()));
}

TEST_F(EffectChainPresetManagerTest, PresetThatEffectsXmlLeftOutStaysOut) {
    const auto pFirst = start(QDomDocument());
    const QStringList firstNames = namesOf(pFirst->getPresetsSorted());
    const QStringList firstQuickNames = namesOf(pFirst->getQuickEffectPresetsSorted());
    // The empty preset "---" and at least two shipped presets.
    ASSERT_GE(firstNames.size(), 3);
    const QString kept = firstNames.at(1);

    // The user kept one preset in the list of the effect units.
    QDomDocument doc;
    QDomElement root = doc.createElement(EffectXml::kRoot);
    doc.appendChild(root);
    QDomElement chainList = doc.createElement(EffectXml::kChainPresetList);
    root.appendChild(chainList);
    QDomElement keptName = doc.createElement(EffectXml::kChainPresetName);
    keptName.appendChild(doc.createTextNode(kept));
    chainList.appendChild(keptName);
    // All presets stay in the QuickEffect list.
    QDomElement quickList = doc.createElement(EffectXml::kQuickEffectList);
    root.appendChild(quickList);
    for (const QString& name : firstQuickNames.mid(1)) {
        QDomElement nameElement = doc.createElement(EffectXml::kChainPresetName);
        nameElement.appendChild(doc.createTextNode(name));
        quickList.appendChild(nameElement);
    }

    const auto pSecond = start(doc);
    EXPECT_EQ(QStringList({firstNames.at(0), kept}), namesOf(pSecond->getPresetsSorted()));
}

/// The first start makes a QuickEffect preset for each effect. Two effects
/// can have names that differ only in case ("Echo" and "ECHO"). On a file
/// system that ignores case (Windows), their files must not be one file, or
/// the second start does not find one of the two presets.
TEST_F(EffectChainPresetManagerTest, SecondStartFindsEachQuickEffectPresetOfTheFirstStart) {
    const auto pFirst = start(QDomDocument());
    const QStringList firstQuickNames = namesOf(pFirst->getQuickEffectPresetsSorted());
    ASSERT_GE(firstQuickNames.size(), 2);

    // The effects.xml that the first start saves at its end.
    QDomDocument doc;
    QDomElement root = doc.createElement(EffectXml::kRoot);
    doc.appendChild(root);
    QDomElement quickList = doc.createElement(EffectXml::kQuickEffectList);
    root.appendChild(quickList);
    for (const QString& name : firstQuickNames.mid(1)) {
        QDomElement nameElement = doc.createElement(EffectXml::kChainPresetName);
        nameElement.appendChild(doc.createTextNode(name));
        quickList.appendChild(nameElement);
    }

    const auto pSecond = start(doc);
    for (const QString& name : firstQuickNames) {
        const auto pPreset = pSecond->getPreset(name);
        ASSERT_TRUE(pPreset) << name.toStdString();
        EXPECT_EQ(name, pPreset->name());
    }
    EXPECT_EQ(firstQuickNames, namesOf(pSecond->getQuickEffectPresetsSorted()));
}

/// A shipped preset and an effect can have the same name ("DUB ECHO"). The
/// QuickEffect list shows the name once, with the shipped preset.
TEST_F(EffectChainPresetManagerTest, QuickEffectListShowsEachNameOnce) {
    const auto pFirst = start(QDomDocument());
    const QStringList quickNames = namesOf(pFirst->getQuickEffectPresetsSorted());
    EXPECT_EQ(quickNames.size(), QSet<QString>(quickNames.cbegin(), quickNames.cend()).size())
            << quickNames.join(QStringLiteral(", ")).toStdString();
    const QString dubEcho = QStringLiteral("DUB ECHO");
    EffectChainPresetPointer pShipped;
    for (const auto& pPreset : pFirst->getPresetsSorted()) {
        if (pPreset->name() == dubEcho) {
            pShipped = pPreset;
        }
    }
    if (!pShipped) {
        GTEST_SKIP() << "No shipped preset DUB ECHO";
    }
    EXPECT_EQ(1, quickNames.count(dubEcho));
    EXPECT_EQ(pShipped, pFirst->getPreset(dubEcho));
    EXPECT_TRUE(pFirst->getQuickEffectPresetsSorted().contains(pShipped));
}

/// A profile of an earlier version has a second file with the name of a
/// shipped preset, and its effects.xml lists the name twice. The next start
/// shows the name once, with the shipped preset.
TEST_F(EffectChainPresetManagerTest, AnEarlierDuplicateOfAShippedPresetIsDropped) {
    const QString dubEcho = QStringLiteral("DUB ECHO");
    const QString shippedPath = config()->getResourcePath() +
            QStringLiteral("/effects/chains/CFX DUB ECHO.xml");
    if (!QFileInfo::exists(shippedPath)) {
        GTEST_SKIP() << "No shipped preset DUB ECHO";
    }
    const auto pFirst = start(QDomDocument());
    const QStringList firstQuickNames = namesOf(pFirst->getQuickEffectPresetsSorted());

    // The file that an earlier version made for the effect, with another
    // super knob value so that the test can tell the two apart.
    QFile shipped(shippedPath);
    ASSERT_TRUE(shipped.open(QIODevice::ReadOnly));
    QByteArray bytes = shipped.readAll();
    ASSERT_TRUE(bytes.contains("<SuperParameterValue>0.5</SuperParameterValue>"));
    bytes.replace("<SuperParameterValue>0.5</SuperParameterValue>",
            "<SuperParameterValue>0.25</SuperParameterValue>");
    QFile generated(m_profile.filePath(QStringLiteral("effects/chains/DUB ECHO.xml")));
    ASSERT_TRUE(generated.open(QIODevice::WriteOnly));
    ASSERT_EQ(bytes.size(), generated.write(bytes));
    generated.close();

    QDomDocument doc;
    QDomElement root = doc.createElement(EffectXml::kRoot);
    doc.appendChild(root);
    QDomElement quickList = doc.createElement(EffectXml::kQuickEffectList);
    root.appendChild(quickList);
    for (const QString& name : firstQuickNames.mid(1) + QStringList{dubEcho}) {
        QDomElement nameElement = doc.createElement(EffectXml::kChainPresetName);
        nameElement.appendChild(doc.createTextNode(name));
        quickList.appendChild(nameElement);
    }

    const auto pSecond = start(doc);
    const QStringList quickNames = namesOf(pSecond->getQuickEffectPresetsSorted());
    EXPECT_EQ(1, quickNames.count(dubEcho)) << quickNames.join(QStringLiteral(", ")).toStdString();
    const auto pPreset = pSecond->getPreset(dubEcho);
    ASSERT_TRUE(pPreset);
    EXPECT_DOUBLE_EQ(0.5, pPreset->superKnob());
}

/// Rename and delete find the file of a preset with presetFilePath().
TEST_F(EffectChainPresetManagerTest, EachPresetHasItsOwnFile) {
    const auto pFirst = start(QDomDocument());
    const QStringList names = namesOf(pFirst->getQuickEffectPresetsSorted());
    // Names that differ only in case.
    QString lower;
    QString upper;
    for (const QString& name : names) {
        if (name != name.toUpper() && names.contains(name.toUpper())) {
            lower = name;
            upper = name.toUpper();
            break;
        }
    }
    if (lower.isEmpty()) {
        GTEST_SKIP() << "No two effects with names that differ only in case";
    }
    const QString lowerPath = pFirst->presetFilePath(lower);
    const QString upperPath = pFirst->presetFilePath(upper);
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    EXPECT_NE(0, lowerPath.compare(upperPath, Qt::CaseInsensitive));
#else
    EXPECT_NE(lowerPath, upperPath);
#endif
    for (const QString& name : {lower, upper}) {
        QFile file(pFirst->presetFilePath(name));
        ASSERT_TRUE(file.open(QIODevice::ReadOnly)) << name.toStdString();
        QDomDocument presetXml;
        ASSERT_TRUE(presetXml.setContent(&file));
        EXPECT_EQ(name, EffectChainPreset(presetXml.documentElement()).name());
    }
}

// A new profile (nothing saved) gets the DJM-900NXS2 EQ.
TEST_F(EffectChainPresetManagerTest, NewProfileGetsTheDjmEq) {
    EffectChainPresetManager manager(m_pProfileConfig, m_pBackendManager);
    const EffectsXmlData data = manager.readEffectsXml(QDomDocument(), kDecks);
    const auto pEq = data.eqEffectManifests.value(kDecks.first());
    ASSERT_FALSE(pEq.isNull());
    EXPECT_EQ(QStringLiteral("org.mixtwo.eq.djm900nxs2"), pEq->id());
}

// An EQ that the DJ chose stays, also "no EQ".
TEST_F(EffectChainPresetManagerTest, SavedEqStays) {
    const auto pSaved = m_pBackendManager->getManifest(
            QStringLiteral("org.mixxx.effects.bessel8lvmixeq"), EffectBackendType::BuiltIn);
    ASSERT_FALSE(pSaved.isNull());
    const QStringList decks = {QStringLiteral("[Channel1]"), QStringLiteral("[Channel2]")};
    QDomDocument doc;
    QDomElement root = doc.createElement(QStringLiteral("MixxxEffects"));
    doc.appendChild(root);
    QDomElement eqs = doc.createElement(EffectXml::kEqualizerEffects);
    root.appendChild(eqs);
    QDomElement first = doc.createElement(EffectXml::kEffectId);
    first.setAttribute(QStringLiteral("group"), decks.at(0));
    first.appendChild(doc.createTextNode(pSaved->uniqueId()));
    eqs.appendChild(first);
    QDomElement second = doc.createElement(EffectXml::kEffectId);
    second.setAttribute(QStringLiteral("group"), decks.at(1));
    second.appendChild(doc.createTextNode(QStringLiteral("---")));
    eqs.appendChild(second);

    EffectChainPresetManager manager(m_pProfileConfig, m_pBackendManager);
    const EffectsXmlData data = manager.readEffectsXml(doc, decks);
    const auto pFirst = data.eqEffectManifests.value(decks.at(0));
    ASSERT_FALSE(pFirst.isNull());
    EXPECT_EQ(pSaved->id(), pFirst->id());
    ASSERT_TRUE(data.eqEffectManifests.contains(decks.at(1)));
    EXPECT_TRUE(data.eqEffectManifests.value(decks.at(1)).isNull());
}

} // namespace
// End of AI-generated text.
