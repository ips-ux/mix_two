// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/decksettingsstore.h"

#include <gtest/gtest.h>

#include <QDir>
#include <QTemporaryDir>

using namespace mixxx::rekordbox;

namespace {

UserSettingsPointer emptyConfig() {
    return UserSettingsPointer(new UserSettings(QString()));
}

const DeckSettingsStickKey kStick{
        QStringLiteral("1234-ABCD FAT32 MYSTICK"), QStringLiteral("MYSTICK")};

DeckSettings changedSet() {
    DeckSettings settings;
    settings.mySetting.tempoRange = MySettingTempoRange::Wide;
    settings.mySetting.language = MySettingLanguage::Japanese;
    settings.mySetting2.beatJumpBeatValue = MySettingBeatJumpBeatValue::HalfBeat;
    settings.devSetting.waveformColor = DevSettingWaveformColor::Rgb;
    settings.djmMySetting.midiChannel = 12;
    settings.djmMySetting.talkOverLevel = DjmTalkOverLevel::Minus6dB;
    return settings;
}

} // namespace

TEST(DeckSettingsStoreTest, NewSettingsGiveTheRekordboxDefaults) {
    DeckSettingsStore store(emptyConfig());
    EXPECT_EQ(DeckSettings{}, store.globalSettings());
    EXPECT_TRUE(store.adoptsGlobal(kStick));
    EXPECT_EQ(DeckSettings{}, store.effectiveSettingsFor(kStick));
}

TEST(DeckSettingsStoreTest, GlobalSetIsStoredByOptionName) {
    auto pConfig = emptyConfig();
    DeckSettingsStore store(pConfig);
    store.setGlobalSettings(changedSet());
    EXPECT_EQ(QStringLiteral("wide"),
            pConfig->getValueString(ConfigKey(QStringLiteral("[DeckSettings]"),
                    QStringLiteral("tempoRange"))));
    EXPECT_EQ(QStringLiteral("japanese"),
            pConfig->getValueString(
                    ConfigKey(QStringLiteral("[DeckSettings]"), QStringLiteral("language"))));
    EXPECT_EQ(QStringLiteral("12"),
            pConfig->getValueString(ConfigKey(QStringLiteral("[DeckSettings]"),
                    QStringLiteral("midiChannel"))));
    EXPECT_EQ(QStringLiteral("rgb"),
            pConfig->getValueString(ConfigKey(QStringLiteral("[DeckSettings]"),
                    QStringLiteral("waveformColor"))));
    EXPECT_EQ(changedSet(), DeckSettingsStore(pConfig).globalSettings());
}

TEST(DeckSettingsStoreTest, UnknownOrMissingNameGivesTheDefault) {
    auto pConfig = emptyConfig();
    pConfig->setValue(ConfigKey(QStringLiteral("[DeckSettings]"), QStringLiteral("tempoRange")),
            QStringLiteral("superWide"));
    pConfig->setValue(ConfigKey(QStringLiteral("[DeckSettings]"), QStringLiteral("jogMode")),
            QStringLiteral("cdj"));
    DeckSettings expected;
    expected.mySetting.jogMode = MySettingJogMode::Cdj;
    EXPECT_EQ(expected, DeckSettingsStore(pConfig).globalSettings());
}

TEST(DeckSettingsStoreTest, StickAdoptsTheGlobalSetByDefault) {
    DeckSettingsStore store(emptyConfig());
    store.setGlobalSettings(changedSet());
    EXPECT_TRUE(store.adoptsGlobal(kStick));
    EXPECT_EQ(changedSet(), store.effectiveSettingsFor(kStick));
}

TEST(DeckSettingsStoreTest, StickWithItsOwnSetGetsItsSet) {
    DeckSettingsStore store(emptyConfig());
    DeckSettings global;
    global.mySetting.jogMode = MySettingJogMode::Cdj;
    store.setGlobalSettings(global);
    store.setStickSettings(kStick, changedSet());

    // Stored but still adopting: the global set.
    EXPECT_EQ(global, store.effectiveSettingsFor(kStick));

    store.setAdoptsGlobal(kStick, false);
    EXPECT_FALSE(store.adoptsGlobal(kStick));
    EXPECT_EQ(changedSet(), store.effectiveSettingsFor(kStick));

    // Another stick, and the same volume with another device name, adopt
    // the global set.
    EXPECT_EQ(global,
            store.effectiveSettingsFor({QStringLiteral("9999-0000"), kStick.deviceName}));
    EXPECT_EQ(global, store.effectiveSettingsFor({kStick.volume, QStringLiteral("OTHER")}));

    store.setAdoptsGlobal(kStick, true);
    EXPECT_EQ(global, store.effectiveSettingsFor(kStick));
}

TEST(DeckSettingsStoreTest, OwnSetTakesMissingOptionsFromTheGlobalSet) {
    auto pConfig = emptyConfig();
    DeckSettingsStore store(pConfig);
    DeckSettings global;
    global.mySetting.jogMode = MySettingJogMode::Cdj;
    store.setGlobalSettings(global);
    pConfig->setValue(ConfigKey(DeckSettingsStore::stickGroup(kStick), QStringLiteral("sync")),
            QStringLiteral("on"));
    store.setAdoptsGlobal(kStick, false);
    DeckSettings expected = global;
    expected.mySetting.sync = MySettingOnOff::On;
    EXPECT_EQ(expected, store.effectiveSettingsFor(kStick));
}

TEST(DeckSettingsStoreTest, StickWithoutVolumeIdentityGetsTheGlobalSet) {
    DeckSettingsStore store(emptyConfig());
    const DeckSettingsStickKey noIdentity{QString(), QStringLiteral("MYSTICK")};
    store.setStickSettings(noIdentity, changedSet());
    store.setAdoptsGlobal(noIdentity, false);
    EXPECT_EQ(DeckSettings{}, store.effectiveSettingsFor(noIdentity));
}

TEST(DeckSettingsStoreTest, StickGroupSurvivesTheSettingsFile) {
    // Spaces, brackets and ':' in the key must not break the settings file.
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = QDir(dir.path()).filePath(QStringLiteral("mixxx.cfg"));
    const DeckSettingsStickKey oddKey{
            QStringLiteral("5678-EF01 exFAT [DJ] stick:1"), QStringLiteral("My [Stick] : B")};
    {
        auto pConfig = UserSettingsPointer(new UserSettings(path));
        DeckSettingsStore store(pConfig);
        store.setStickSettings(oddKey, changedSet());
        store.setAdoptsGlobal(oddKey, false);
        pConfig->save();
    }
    const QString group = DeckSettingsStore::stickGroup(oddKey);
    EXPECT_TRUE(group.startsWith(QStringLiteral("[DeckSettings:")));
    EXPECT_FALSE(group.mid(1, group.size() - 2).contains(QLatin1Char(' ')));
    EXPECT_EQ(2, group.count(QLatin1Char(':')));
    auto pReloaded = UserSettingsPointer(new UserSettings(path));
    DeckSettingsStore store(pReloaded);
    EXPECT_FALSE(store.adoptsGlobal(oddKey));
    EXPECT_EQ(changedSet(), store.effectiveSettingsFor(oddKey));
}

// End of AI-generated text.
