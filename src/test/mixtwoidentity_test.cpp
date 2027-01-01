// AI-generated (Claude Code). Start of AI-generated text.
// Mix Two: the names that the app shows and the names that must not change
// (the settings folder, the saved broadcast passwords).
#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDir>
#include <QStringList>
#include <optional>

#include "config.h"
#include "preferences/broadcastprofile.h"
#include "util/cmdlineargs.h"
#include "util/versionstore.h"

namespace {

TEST(MixTwoIdentityTest, TheDisplayNameIsMixTwo) {
    EXPECT_EQ(QStringLiteral("Mix Two"), VersionStore::displayName());
}

TEST(MixTwoIdentityTest, TheQtApplicationNameStaysMixxx) {
    // The Qt application name selects the settings folder. It stays
    // "Mixxx" until the owner decides where Mix Two keeps its settings.
    EXPECT_EQ(QStringLiteral("Mixxx"), VersionStore::applicationName());
}

TEST(MixTwoIdentityTest, TheDefaultSettingsFolderIsUnchanged) {
    // Only the path text is computed; the folder is not opened.
    const QString oldName = QCoreApplication::applicationName();
    QCoreApplication::setApplicationName(VersionStore::applicationName());
    const CmdlineArgs args;
    QCoreApplication::setApplicationName(oldName);
    const QString path = QDir::fromNativeSeparators(args.getSettingsPath());
#if defined(MIXXX_SETTINGS_PATH)
    EXPECT_EQ(QStringLiteral(".mixxx/"), QStringLiteral(MIXXX_SETTINGS_PATH));
    EXPECT_EQ(QDir::homePath() + QStringLiteral("/.mixxx/"), path);
#elif defined(Q_OS_WIN)
    const QString localAppData =
            QDir::fromNativeSeparators(qEnvironmentVariable("LOCALAPPDATA"));
    ASSERT_FALSE(localAppData.isEmpty());
    EXPECT_EQ(localAppData + QStringLiteral("/Mixxx/"), path);
#else
    GTEST_SKIP() << "macOS, iOS and Android are not Mix Two targets";
#endif
}

TEST(MixTwoIdentityTest, LinuxNamesDoNotCollideWithMixxx) {
    // The Linux data folder (/usr/share/mix-two) and the desktop app id.
    // Mixxx uses /usr/share/mixxx and org.mixxx.Mixxx.
    EXPECT_STREQ("mix-two", MIXTWO_DATA_DIR_NAME);
    EXPECT_STREQ("io.github.ips_ux.MixTwo", MIXTWO_APP_ID);
}

TEST(MixTwoIdentityTest, KeychainServiceNames) {
    EXPECT_EQ(QStringLiteral("Mix Two - Live"),
            BroadcastProfile::keychainServiceName(QStringLiteral("Live")));
    EXPECT_EQ(QStringLiteral("Mixxx - Live"),
            BroadcastProfile::legacyKeychainServiceName(QStringLiteral("Live")));
}

TEST(MixTwoIdentityTest, KeychainReadsTheNewNameThenTheOldName) {
    QStringList asked;
    const auto read = [&asked](const QString& service) -> std::optional<QString> {
        asked << service;
        if (service == QStringLiteral("Mixxx - Live")) {
            return QStringLiteral("old secret");
        }
        return std::nullopt;
    };
    EXPECT_EQ(std::optional<QString>(QStringLiteral("old secret")),
            BroadcastProfile::readKeychainPassword(QStringLiteral("Live"), read));
    EXPECT_EQ(QStringList({QStringLiteral("Mix Two - Live"), QStringLiteral("Mixxx - Live")}),
            asked);
}

TEST(MixTwoIdentityTest, KeychainPrefersTheNewName) {
    QStringList asked;
    const auto read = [&asked](const QString& service) -> std::optional<QString> {
        asked << service;
        return service.startsWith(QStringLiteral("Mix Two"))
                ? std::optional<QString>(QStringLiteral("new secret"))
                : std::optional<QString>(QStringLiteral("old secret"));
    };
    EXPECT_EQ(std::optional<QString>(QStringLiteral("new secret")),
            BroadcastProfile::readKeychainPassword(QStringLiteral("Live"), read));
    EXPECT_EQ(QStringList({QStringLiteral("Mix Two - Live")}), asked);
}

TEST(MixTwoIdentityTest, KeychainWithNoEntryGivesNothing) {
    const auto read = [](const QString&) -> std::optional<QString> {
        return std::nullopt;
    };
    EXPECT_FALSE(BroadcastProfile::readKeychainPassword(QStringLiteral("Live"), read)
                         .has_value());
}

} // namespace
// End of AI-generated text.
