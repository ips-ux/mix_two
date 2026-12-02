// AI-generated (Claude Code). Start of AI-generated text.
#include "effects/presets/effectchainpresetmanager.h"

#include <gtest/gtest.h>

#include <QDir>
#include <QDomDocument>
#include <QFile>
#include <QStringList>
#include <QTemporaryDir>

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
    EXPECT_NE(0, lowerPath.compare(upperPath, Qt::CaseInsensitive));
    for (const QString& name : {lower, upper}) {
        QFile file(pFirst->presetFilePath(name));
        ASSERT_TRUE(file.open(QIODevice::ReadOnly)) << name.toStdString();
        QDomDocument presetXml;
        ASSERT_TRUE(presetXml.setContent(&file));
        EXPECT_EQ(name, EffectChainPreset(presetXml.documentElement()).name());
    }
}

} // namespace
// End of AI-generated text.
