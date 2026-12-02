// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/decksettingspage.h"

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

using namespace mixxx::rekordbox;

namespace {

UserSettingsPointer emptyConfig() {
    return UserSettingsPointer(new UserSettings(QString()));
}

DeckSettings changedSet() {
    DeckSettings settings;
    settings.mySetting.tempoRange = MySettingTempoRange::Wide;
    settings.djmMySetting.midiChannel = 12;
    return settings;
}

const DeckSettingsOption& option(const char* key) {
    for (const DeckSettingsOption& option : deckSettingsOptions()) {
        if (QLatin1String(option.key) == QLatin1String(key)) {
            return option;
        }
    }
    ADD_FAILURE() << "no option " << key;
    return deckSettingsOptions().first();
}

class DeckSettingsPageTest : public testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(m_dir.isValid());
        m_pConfig = emptyConfig();
    }

    /// A scratch stick. With `settings`, its PIONEER folder has the files.
    DeckSettingsStick makeStick(const QString& name,
            const std::optional<DeckSettings>& settings = std::nullopt) {
        const QString root = m_dir.filePath(name);
        EXPECT_TRUE(QDir().mkpath(root + QStringLiteral("/PIONEER")));
        if (settings) {
            EXPECT_TRUE(writeDeckSettingsFiles(root + QStringLiteral("/PIONEER"), *settings));
        }
        return DeckSettingsStick{root, name, {QStringLiteral("VOL ") + name, name}};
    }

    std::optional<DeckSettings> filesOn(const DeckSettingsStick& stick) {
        return readDeckSettingsFiles(stick.root + QStringLiteral("/PIONEER"));
    }

    QTemporaryDir m_dir;
    UserSettingsPointer m_pConfig;
};

} // namespace

TEST_F(DeckSettingsPageTest, WithoutSticksOnlyGlobalSettingsAndTheHintShow) {
    DeckSettingsPageModel model(m_pConfig, {});
    EXPECT_EQ(1, model.entryCount());
    EXPECT_EQ(0, model.current());
    EXPECT_TRUE(model.showsInsertDeviceHint());
    EXPECT_FALSE(model.showsAdoptCheckBox());
    EXPECT_TRUE(model.optionsEnabled());
}

TEST_F(DeckSettingsPageTest, EachConnectedStickIsAnEntry) {
    const auto a = makeStick(QStringLiteral("ALPHA"));
    const auto b = makeStick(QStringLiteral("BRAVO"));
    DeckSettingsPageModel model(m_pConfig, {a, b});
    EXPECT_EQ(3, model.entryCount());
    EXPECT_EQ(QStringLiteral("ALPHA"), model.entryLabel(1));
    EXPECT_EQ(QStringLiteral("BRAVO"), model.entryLabel(2));
    EXPECT_EQ(2, model.entryOfStick(b.root));
    EXPECT_EQ(-1, model.entryOfStick(m_dir.filePath(QStringLiteral("OTHER"))));
    EXPECT_FALSE(model.showsInsertDeviceHint());
    model.setCurrent(1);
    EXPECT_TRUE(model.showsAdoptCheckBox());
}

TEST_F(DeckSettingsPageTest, AStickWithoutASetAdoptsAndIsGrey) {
    const auto stick = makeStick(QStringLiteral("EMPTY"));
    DeckSettingsPageModel model(m_pConfig, {stick});
    model.setCurrent(1);
    EXPECT_TRUE(model.adoptsGlobal());
    EXPECT_TRUE(model.canChangeAdopt());
    EXPECT_FALSE(model.optionsEnabled());
    EXPECT_FALSE(model.setShownOption(option("tempoRange"), 0x83));
    EXPECT_FALSE(model.isDirty());
}

TEST_F(DeckSettingsPageTest, AStickWhoseFilesEqualTheGlobalSetAdopts) {
    DeckSettingsStore(m_pConfig).applyGlobalSettings(changedSet());
    const auto stick = makeStick(QStringLiteral("SAME"), changedSet());
    DeckSettingsPageModel model(m_pConfig, {stick});
    model.setCurrent(1);
    EXPECT_TRUE(model.adoptsGlobal());
    EXPECT_FALSE(model.optionsEnabled());
}

TEST_F(DeckSettingsPageTest, AStickWhoseFilesDifferDoesNotAdopt) {
    const auto stick = makeStick(QStringLiteral("OWN"), changedSet());
    DeckSettingsPageModel model(m_pConfig, {stick});
    model.setCurrent(1);
    EXPECT_FALSE(model.adoptsGlobal());
    EXPECT_TRUE(model.optionsEnabled());
    EXPECT_EQ(changedSet(), model.shownSettings());
    model.setCurrent(0);
    EXPECT_EQ(DeckSettings{}, model.shownSettings());
}

TEST_F(DeckSettingsPageTest, ApplyWithoutAChangeWritesNothing) {
    const auto stick = makeStick(QStringLiteral("EMPTY"));
    DeckSettingsPageModel model(m_pConfig, {stick});
    const auto result = model.apply();
    EXPECT_TRUE(result.writtenRoots.isEmpty());
    EXPECT_FALSE(DeckSettingsStore(m_pConfig).globalApplied());
    EXPECT_FALSE(filesOn(stick).has_value());
}

TEST_F(DeckSettingsPageTest, ApplyStoresTheGlobalSetAndWritesTheAdoptingSticks) {
    const auto empty = makeStick(QStringLiteral("EMPTY"));
    const auto own = makeStick(QStringLiteral("OWN"), changedSet());
    DeckSettingsPageModel model(m_pConfig, {empty, own});
    ASSERT_TRUE(model.setShownOption(option("tempoRange"), 0x80)); // 6
    EXPECT_TRUE(model.isDirty());
    const auto result = model.apply();
    EXPECT_TRUE(result.errors.isEmpty()) << result.errors.join(QStringLiteral("; ")).toStdString();
    EXPECT_EQ(QStringList{empty.root}, result.writtenRoots);

    DeckSettings expected;
    expected.mySetting.tempoRange = MySettingTempoRange::SixPercent;
    DeckSettingsStore store(m_pConfig);
    EXPECT_TRUE(store.globalApplied());
    EXPECT_EQ(expected, store.globalSettings());
    EXPECT_EQ(expected, filesOn(empty));
    // The stick with its own set keeps it.
    EXPECT_EQ(changedSet(), filesOn(own));
    EXPECT_FALSE(store.adoptsGlobal(own.key));
}

TEST_F(DeckSettingsPageTest, ApplyStoresAndWritesTheOwnSetOfAStick) {
    const auto stick = makeStick(QStringLiteral("EMPTY"));
    DeckSettingsPageModel model(m_pConfig, {stick});
    model.setCurrent(1);
    model.setAdoptsGlobal(false);
    EXPECT_TRUE(model.optionsEnabled());
    ASSERT_TRUE(model.setShownOption(option("midiChannel"), 0x80 + 11)); // channel 12
    model.apply();

    DeckSettings expected;
    expected.djmMySetting.midiChannel = 12;
    DeckSettingsStore store(m_pConfig);
    EXPECT_FALSE(store.adoptsGlobal(stick.key));
    EXPECT_EQ(expected, store.stickSettings(stick.key));
    EXPECT_EQ(DeckSettings{}, store.globalSettings());
    EXPECT_EQ(expected, filesOn(stick));
}

TEST_F(DeckSettingsPageTest, TickingAdoptWritesTheGlobalSet) {
    const auto stick = makeStick(QStringLiteral("OWN"), changedSet());
    DeckSettingsPageModel model(m_pConfig, {stick});
    model.setCurrent(1);
    model.setAdoptsGlobal(true);
    EXPECT_FALSE(model.optionsEnabled());
    EXPECT_EQ(DeckSettings{}, model.shownSettings());
    const auto result = model.apply();
    EXPECT_EQ(QStringList{stick.root}, result.writtenRoots);
    EXPECT_TRUE(DeckSettingsStore(m_pConfig).adoptsGlobal(stick.key));
    EXPECT_EQ(DeckSettings{}, filesOn(stick));
}

TEST_F(DeckSettingsPageTest, ImportReadsAPlayerFolderIntoTheShownSet) {
    const auto saved = makeStick(QStringLiteral("SAVED"), changedSet());
    DeckSettingsPageModel model(m_pConfig, {});
    // The root of a stick: the files are in its PIONEER folder.
    ASSERT_TRUE(model.importFromFolder(saved.root));
    EXPECT_EQ(changedSet(), model.shownSettings());
    EXPECT_TRUE(model.isDirty());

    DeckSettingsPageModel other(m_pConfig, {});
    QString error;
    EXPECT_FALSE(other.importFromFolder(m_dir.filePath(QStringLiteral("NONE")), &error));
    EXPECT_FALSE(error.isEmpty());
    EXPECT_EQ(DeckSettings{}, other.shownSettings());
}

TEST_F(DeckSettingsPageTest, ImportIntoAGreyStickIsRefused) {
    const auto saved = makeStick(QStringLiteral("SAVED"), changedSet());
    const auto stick = makeStick(QStringLiteral("EMPTY"));
    DeckSettingsPageModel model(m_pConfig, {stick});
    model.setCurrent(1);
    EXPECT_FALSE(model.importFromFolder(saved.root + QStringLiteral("/PIONEER")));
}

TEST_F(DeckSettingsPageTest, AStickWithoutVolumeIdentityAlwaysAdopts) {
    auto stick = makeStick(QStringLiteral("NOID"));
    stick.key.volume.clear();
    DeckSettingsPageModel model(m_pConfig, {stick});
    model.setCurrent(1);
    EXPECT_TRUE(model.adoptsGlobal());
    EXPECT_FALSE(model.canChangeAdopt());
    model.setAdoptsGlobal(false);
    EXPECT_TRUE(model.adoptsGlobal());
}

TEST_F(DeckSettingsPageTest, TheOfferIsForANewStickOncePerConnection) {
    const auto stick = makeStick(QStringLiteral("NEW"));
    DeckSettingsStore store(m_pConfig);
    EXPECT_TRUE(shouldOfferDeckSettings(store, stick.key, false));
    EXPECT_FALSE(shouldOfferDeckSettings(store, stick.key, true));
    DeckSettingsStickKey noId = stick.key;
    noId.volume.clear();
    EXPECT_FALSE(shouldOfferDeckSettings(store, noId, false));
    // A stick with files has a set after the first contact.
    const auto own = makeStick(QStringLiteral("OWN"), changedSet());
    store.meetStick(own.key, own.root);
    EXPECT_FALSE(shouldOfferDeckSettings(store, own.key, false));
}

TEST_F(DeckSettingsPageTest, AssignGlobalStoresAdoptAndWritesTheFiles) {
    DeckSettingsStore(m_pConfig).applyGlobalSettings(changedSet());
    const auto stick = makeStick(QStringLiteral("NEW"));
    ASSERT_TRUE(assignGlobalDeckSettings(m_pConfig, stick));
    DeckSettingsStore store(m_pConfig);
    EXPECT_TRUE(store.hasStickSettings(stick.key));
    EXPECT_TRUE(store.adoptsGlobal(stick.key));
    EXPECT_EQ(changedSet(), filesOn(stick));
    EXPECT_FALSE(shouldOfferDeckSettings(store, stick.key, false));
}

TEST_F(DeckSettingsPageTest, EveryOptionHasATitleAndValueTitles) {
    EXPECT_EQ(46, deckSettingsOptions().size());
    for (const DeckSettingsOption& option : deckSettingsOptions()) {
        EXPECT_FALSE(deckSettingsOptionTitle(option).isEmpty()) << option.key;
        for (const DeckSettingsOptionValue& value : option.values) {
            EXPECT_FALSE(deckSettingsValueTitle(option, value).isEmpty()) << option.key;
        }
    }
    EXPECT_EQ(QStringLiteral("Eject/Load Lock"), deckSettingsOptionTitle(option("ejectLoadLock")));
    EXPECT_EQ(QStringLiteral("Mixer"), deckSettingsGroupName(DeckSettingsFile::DjmMySetting));
}

// End of AI-generated text.
