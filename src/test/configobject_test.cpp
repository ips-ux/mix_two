#include "preferences/configobject.h"

#include <QFile>
#include <QKeySequence>
#include <QDir>
#include <QString>
#include <QTemporaryDir>

#include "test/mixxxtest.h"
#include "util/cmdlineargs.h"

namespace {

class ConfigObjectTest : public MixxxTest {};

TEST_F(ConfigObjectTest, SetValue_Overwrite) {
    auto ck = ConfigKey("[Test]", "test");
    config()->setValue(ck, QString("asdf"));
    config()->setValue(ck, QString("zxcv"));
    EXPECT_QSTRING_EQ("zxcv", config()->getValue<QString>(ck));
}

TEST_F(ConfigObjectTest, SetValue_QString) {
    auto ck = ConfigKey("[Test]", "test");
    config()->setValue(ck, QString("asdf"));
    EXPECT_QSTRING_EQ("asdf", config()->getValue<QString>(ck));
}

TEST_F(ConfigObjectTest, SetValue_QString_NullVsEmpty) {
    auto ck = ConfigKey("[Test]", "test");
    EXPECT_TRUE(config()->getValue<QString>(ck).isNull());

    // Setting it to an empty string returns an empty, not null string. Empty
    // strings are counted as present by the default value logic.
    config()->setValue(ck, QString(""));
    EXPECT_TRUE(config()->getValue<QString>(ck, QString("asdf")).isEmpty());
    EXPECT_FALSE(config()->getValue<QString>(ck, QString("asdf")).isNull());

    // And it persists across restarts.
    saveAndReloadConfig();
    EXPECT_TRUE(config()->getValue<QString>(ck).isEmpty());
    EXPECT_FALSE(config()->getValue<QString>(ck).isNull());
}

TEST_F(ConfigObjectTest, GetValue_QString) {
    auto ck = ConfigKey("[Test]", "test");
    EXPECT_QSTRING_EQ("zxcv", config()->getValue<QString>(ck, "zxcv"));
    config()->setValue(ck, QString("asdf"));
    EXPECT_QSTRING_EQ("asdf", config()->getValue<QString>(ck, "zxcv"));
}

TEST_F(ConfigObjectTest, SetValue_Integer) {
    auto ck = ConfigKey("[Test]", "test");
    config()->setValue(ck, 5);
    EXPECT_QSTRING_EQ("5", config()->getValue<QString>(ck));
}

TEST_F(ConfigObjectTest, GetValue_Integer) {
    auto ck = ConfigKey("[Test]", "test");

    // Not present.
    EXPECT_EQ(5, config()->getValue(ck, 5));

    // Empty
    config()->setValue(ck, QString(""));
    EXPECT_EQ(5, config()->getValue(ck, 5));

    // Malformatted.
    config()->setValue(ck, QString("asdf"));
    EXPECT_EQ(5, config()->getValue(ck, 5));

    // Overflow 32-bit int.
    config()->setValue(ck, QString("2147483648"));
    EXPECT_EQ(5, config()->getValue(ck, 5));
    config()->setValue(ck, QString("-2147483649"));
    EXPECT_EQ(5, config()->getValue(ck, 5));

    // Ok.
    config()->setValue(ck, QString("4"));
    EXPECT_EQ(4, config()->getValue(ck, 5));
    config()->setValue(ck, QString("-4"));
    EXPECT_EQ(-4, config()->getValue(ck, 5));
}

TEST_F(ConfigObjectTest, SetValue_Bool) {
    auto ck = ConfigKey("[Test]", "test");
    config()->setValue(ck, true);
    EXPECT_QSTRING_EQ("1", config()->getValue<QString>(ck));
    config()->setValue(ck, false);
    EXPECT_QSTRING_EQ("0", config()->getValue<QString>(ck));
}

TEST_F(ConfigObjectTest, GetValue_Bool) {
    auto ck = ConfigKey("[Test]", "test");

    // Not present.
    EXPECT_TRUE(config()->getValue(ck, true));

    // Empty
    config()->setValue(ck, QString(""));
    EXPECT_TRUE(config()->getValue(ck, true));

    // Malformatted.
    config()->setValue(ck, QString("asdf"));
    EXPECT_TRUE(config()->getValue(ck, true));

    // Ok.
    config()->setValue(ck, QString("0"));
    EXPECT_FALSE(config()->getValue(ck, true));

    // Not just 0 and 1.
    config()->setValue(ck, QString("5"));
    EXPECT_TRUE(config()->getValue(ck, false));
}

TEST_F(ConfigObjectTest, SetValue_UnsignedInteger) {
    auto ck = ConfigKey("[Test]", "test");
    config()->setValue(ck, 5u);
    EXPECT_QSTRING_EQ("5", config()->getValue<QString>(ck));
}

TEST_F(ConfigObjectTest, GetValue_UnsignedInteger) {
    auto ck = ConfigKey("[Test]", "test");

    // Not present.
    EXPECT_EQ(5u, config()->getValue(ck, 5u));

    // Empty
    config()->setValue(ck, QString(""));
    EXPECT_EQ(5u, config()->getValue(ck, 5u));

    // Malformatted.
    config()->setValue(ck, QString("asdf"));
    EXPECT_EQ(5u, config()->getValue(ck, 5u));

    // Negative string (should fallback to default)
    config()->setValue(ck, QString("-1"));
    EXPECT_EQ(5u, config()->getValue(ck, 5u));

    // Ok.
    config()->setValue(ck, QString("4"));
    EXPECT_EQ(4u, config()->getValue(ck, 5u));
}

TEST_F(ConfigObjectTest, Exists) {
    auto ck = ConfigKey("[Test]", "test");
    EXPECT_FALSE(config()->exists(ck));
    config()->setValue(ck, 5);
    EXPECT_TRUE(config()->exists(ck));
}

TEST_F(ConfigObjectTest, GetValueString) {
    auto ck = ConfigKey("[Test]", "foo");
    auto ck2 = ConfigKey("[Test]", "bar");
    config()->setValue(ck, 5);
    EXPECT_QSTRING_EQ("5", config()->getValueString(ck));
    EXPECT_QSTRING_EQ("6", config()->getValue(ck2, "6"));
}

TEST_F(ConfigObjectTest, Save) {
    for (int i = 0; i < 10; ++i) {
        config()->setValue(ConfigKey(QString("[Test%1]").arg(i),
                                   QString("control%1").arg(i)),
                i);
    }

    m_pConfig->save();
    m_pConfig = UserSettingsPointer(
            new UserSettings(getTestDataDir().filePath("test.cfg")));

    for (int i = 0; i < 10; ++i) {
        EXPECT_EQ(i,
                config()->getValue<int>(ConfigKey(QString("[Test%1]").arg(i),
                                                QString("control%1").arg(i)),
                        -1));
    }
}

// AI-generated (Claude Code). Start of AI-generated text.
// A key text that QKeySequence cannot read (for example the comment line
// "// DEVELOPER MENU" in the default keyboard mappings) must give the same
// value as an entry with no key: the key sequence and the text agree.
TEST_F(ConfigObjectTest, KbdValueFromUnreadableTextEqualsEmptyValue) {
    const ConfigValueKbd unreadable(QKeySequence(QStringLiteral("DEVELOPER MENU")));
    const ConfigValueKbd empty{QKeySequence()};
    EXPECT_QSTRING_EQ(empty.value, unreadable.value);
    EXPECT_TRUE(unreadable == empty);
}

// A keyboard mapping with an entry that has no key and an entry that has an
// unreadable key loads, and the real shortcuts still map to their controls.
TEST_F(ConfigObjectTest, KbdMappingWithEmptyAndUnreadableEntriesLoads) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("test.kbd.cfg"));
    {
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Text));
        file.write(
                "[KeyboardShortcuts]\n"
                "// DEVELOPER MENU\n"
                "OptionsMenu_EnableShortcuts Ctrl+`\n"
                "\n"
                "[Library]\n"
                "EditItem r\n"
                "AddToQueued\n");
    }
    ConfigObject<ConfigValueKbd> kbdConfig(path, QString(), QString());
    const QMultiHash<ConfigValueKbd, ConfigKey> transposed = kbdConfig.transpose();
    const QList<ConfigKey> rKeys =
            transposed.values(ConfigValueKbd(QKeySequence(QStringLiteral("r"))));
    ASSERT_EQ(1, rKeys.size());
    EXPECT_EQ(ConfigKey(QStringLiteral("[Library]"), QStringLiteral("EditItem")),
            rKeys.first());
    EXPECT_EQ(2, transposed.values(ConfigValueKbd(QKeySequence())).size());
}
// End of AI-generated text.


// AI-generated (Claude Code). Start of AI-generated text.
// A relative --resource-path resolves against the start folder, so the
// default effect chain presets, skins and keyboard mappings are read from an
// absolute folder that exists.
TEST_F(ConfigObjectTest, RelativeResourcePathFromCommandLineIsAbsolute) {
    const CmdlineArgs previousArgs = CmdlineArgs::Instance();
    CmdlineArgs::Instance().setResourcePath(QStringLiteral("."));

    const ConfigObject<ConfigValue> userConfig{QString()};
    const QString resourcePath = userConfig.getResourcePath();
    CmdlineArgs::Instance() = previousArgs;

    EXPECT_QSTRING_EQ(QDir::currentPath() + QStringLiteral("/"), resourcePath);
    EXPECT_TRUE(QDir(resourcePath + QStringLiteral("..")).exists());
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// Every default keyboard mapping lists [Library],GoBack with no key, so the
// DJ can set one in the keyboard file (as AddToQueued). It has no default
// key: Backspace, Esc and Left go up inside the drill-in sidebar already,
// and a global Backspace would fire while the DJ types in the search box.
class LibraryKeyboardMappingTest : public MixxxTest {};

TEST_F(LibraryKeyboardMappingTest, EveryDefaultMappingHasGoBackWithNoKey) {
    const QDir dir(config()->getResourcePath() + QStringLiteral("keyboard"));
    const QStringList files =
            dir.entryList({QStringLiteral("*.kbd.cfg")}, QDir::Files, QDir::Name);
    ASSERT_EQ(12, files.size()) << files.join(' ').toStdString();
    const ConfigKey goBack(QStringLiteral("[Library]"), QStringLiteral("GoBack"));
    for (const QString& name : files) {
        const QString path = dir.filePath(name);
        // The raw line: "GoBack" alone in the [Library] section.
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::ReadOnly | QIODevice::Text)) << path.toStdString();
        QString group;
        bool found = false;
        while (!file.atEnd()) {
            const QString line = QString::fromUtf8(file.readLine()).trimmed();
            if (line.startsWith(QLatin1Char('['))) {
                group = line;
            } else if (group == goBack.group && line == goBack.item) {
                found = true;
            }
        }
        EXPECT_TRUE(found) << name.toStdString() << ": no unbound GoBack line in [Library]";
        // The loaded mapping has the entry with an empty key.
        ConfigObject<ConfigValueKbd> kbdConfig(path, QString(), QString());
        const QMultiHash<ConfigValueKbd, ConfigKey> transposed = kbdConfig.transpose();
        EXPECT_TRUE(transposed.values(ConfigValueKbd(QKeySequence())).contains(goBack))
                << name.toStdString();
    }
}
// End of AI-generated text.

} // namespace
