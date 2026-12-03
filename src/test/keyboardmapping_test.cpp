// AI-generated (Claude Code). Start of AI-generated text.
// Tests of the keyboard mapping file model: it reads a mapping file with its
// layout, writes it back unchanged, sets, clears and resets keys, finds keys
// used twice, and finds the mapping file the app loads.

#include "controllers/keyboard/keyboardmappingfile.h"

#include <gtest/gtest.h>

#include <QAction>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QKeySequence>
#include <QLocale>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

#include "controllers/keyboard/keyboardeventfilter.h"
#include "preferences/configobject.h"
#include "test/mixxxtest.h"

namespace {

const ConfigKey kPlay1(QStringLiteral("[Channel1]"), QStringLiteral("play"));
const ConfigKey kCue1(QStringLiteral("[Channel1]"), QStringLiteral("cue_default"));
const ConfigKey kAddToQueued(QStringLiteral("[Library]"), QStringLiteral("AddToQueued"));
const ConfigKey kQuit(QStringLiteral("[KeyboardShortcuts]"), QStringLiteral("FileMenu_Quit"));

QByteArray readBytes(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return file.readAll();
}

bool writeBytes(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(bytes) == bytes.size();
}

class KeyboardMappingFileTest : public MixxxTest {
  protected:
    QDir shippedDir() const {
        return QDir(config()->getResourcePath() + QStringLiteral("keyboard"));
    }
    QString shippedEnUsPath() const {
        return shippedDir().filePath(QStringLiteral("en_US.kbd.cfg"));
    }
    QString shippedEnUsText() const {
        return QString::fromUtf8(readBytes(shippedEnUsPath()));
    }
    KeyboardMappingFile shippedEnUs() const {
        return KeyboardMappingFile::fromText(shippedEnUsText());
    }
    // The settings folder of the test config: the app looks for
    // Custom.kbd.cfg here.
    QString customPath() const {
        return getTestDataDir().filePath(QStringLiteral("Custom.kbd.cfg"));
    }
};

// The shipped en_US file reads into an ordered list: groups, entries, blank
// lines and the comment line, and the entries have the keys the app reads.
TEST_F(KeyboardMappingFileTest, ReadsTheShippedFileInOrder) {
    const QString text = shippedEnUsText();
    ASSERT_FALSE(text.isEmpty());
    const KeyboardMappingFile mapping = KeyboardMappingFile::fromText(text);

    const QStringList rawLines = text.split(QLatin1Char('\n'));
    // The file ends with a newline, so split() gives one empty string more.
    ASSERT_EQ(rawLines.size() - 1, mapping.lines().size());

    int entryCount = 0;
    for (int i = 0; i < mapping.lines().size(); ++i) {
        const KeyboardMappingFile::Line& line = mapping.lines().at(i);
        const QString raw = rawLines.at(i);
        EXPECT_QSTRING_EQ(raw, line.text);
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty()) {
            EXPECT_EQ(KeyboardMappingFile::Line::Kind::Blank, line.kind) << i;
        } else if (trimmed.startsWith(QLatin1String("//"))) {
            EXPECT_EQ(KeyboardMappingFile::Line::Kind::Comment, line.kind) << i;
        } else if (trimmed.startsWith(QLatin1Char('['))) {
            EXPECT_EQ(KeyboardMappingFile::Line::Kind::Group, line.kind) << i;
        } else {
            EXPECT_EQ(KeyboardMappingFile::Line::Kind::Entry, line.kind) << i;
            ++entryCount;
        }
    }

    const QList<ConfigKey> keys = mapping.keys();
    ASSERT_EQ(entryCount, keys.size());
    EXPECT_EQ(ConfigKey(QStringLiteral("[AutoDJ]"), QStringLiteral("shuffle_playlist")),
            keys.first());
    EXPECT_EQ(ConfigKey(QStringLiteral("[Library]"), QStringLiteral("GoBack")), keys.last());
    EXPECT_FALSE(keys.contains(
            ConfigKey(QStringLiteral("[KeyboardShortcuts]"), QStringLiteral("//"))));

    // Each entry has the key the app's reader gives it.
    const ConfigObject<ConfigValueKbd> appReader(shippedEnUsPath(), QString(), QString());
    for (const ConfigKey& key : keys) {
        EXPECT_QSTRING_EQ(QKeySequence(appReader.getValueString(key)).toString(),
                mapping.key(key).toString())
                << key.group.toStdString() << " " << key.item.toStdString();
    }
    EXPECT_QSTRING_EQ(QKeySequence(QStringLiteral("d")).toString(),
            mapping.key(kPlay1).toString());
    EXPECT_TRUE(mapping.hasEntry(kAddToQueued));
    EXPECT_TRUE(mapping.key(kAddToQueued).isEmpty());
}

// Every shipped file is written back byte for byte (layout, comments, blank
// lines, UTF-8 key names), both as text and through a file.
TEST_F(KeyboardMappingFileTest, EveryShippedFileWritesBackTheSame) {
    const QStringList files = shippedDir().entryList(
            {QStringLiteral("*.kbd.cfg")}, QDir::Files, QDir::Name);
    ASSERT_EQ(12, files.size());
    QTemporaryDir out;
    ASSERT_TRUE(out.isValid());
    for (const QString& name : files) {
        const QString path = shippedDir().filePath(name);
        const QByteArray bytes = readBytes(path);
        ASSERT_FALSE(bytes.isEmpty()) << name.toStdString();
        const KeyboardMappingFile fromText =
                KeyboardMappingFile::fromText(QString::fromUtf8(bytes));
        EXPECT_EQ(bytes, fromText.toText().toUtf8()) << name.toStdString();

        KeyboardMappingFile fromFile;
        ASSERT_TRUE(KeyboardMappingFile::read(path, &fromFile)) << name.toStdString();
        const QString outPath = out.filePath(name);
        ASSERT_TRUE(fromFile.write(outPath)) << name.toStdString();
        EXPECT_EQ(bytes, readBytes(outPath)) << name.toStdString();
    }
}

// A file with Windows line ends (a hand-edited Custom file) reads the same
// entries and keeps its line ends, also on a changed line.
TEST_F(KeyboardMappingFileTest, CrlfFileKeepsItsLineEnds) {
    const QString text = QStringLiteral(
            "[Channel1]\r\n"
            "play d\r\n"
            "\r\n"
            "[Library]\r\n"
            "AddToQueued\r\n");
    KeyboardMappingFile mapping = KeyboardMappingFile::fromText(text);
    EXPECT_QSTRING_EQ(text, mapping.toText());
    ASSERT_EQ(2, mapping.keys().size());
    EXPECT_QSTRING_EQ(QKeySequence(QStringLiteral("d")).toString(),
            mapping.key(kPlay1).toString());

    mapping.setKey(kPlay1, QKeySequence(QStringLiteral("Ctrl+P")));
    EXPECT_QSTRING_EQ(QStringLiteral("[Channel1]\r\n"
                                     "play Ctrl+P\r\n"
                                     "\r\n"
                                     "[Library]\r\n"
                                     "AddToQueued\r\n"),
            mapping.toText());
}

// Setting a key changes only the line of that entry.
TEST_F(KeyboardMappingFileTest, SetKeyChangesOnlyThatLine) {
    const QString shippedText = shippedEnUsText();
    KeyboardMappingFile mapping = KeyboardMappingFile::fromText(shippedText);
    mapping.setKey(kPlay1, QKeySequence(QStringLiteral("Ctrl+P")));
    EXPECT_QSTRING_EQ(QKeySequence(QStringLiteral("Ctrl+P")).toString(),
            mapping.key(kPlay1).toString());

    const QStringList before = shippedText.split(QLatin1Char('\n'));
    const QStringList after = mapping.toText().split(QLatin1Char('\n'));
    ASSERT_EQ(before.size(), after.size());
    QStringList changed;
    for (int i = 0; i < before.size(); ++i) {
        if (before.at(i) != after.at(i)) {
            changed << after.at(i);
        }
    }
    EXPECT_EQ(QStringList{QStringLiteral("play Ctrl+P")}, changed);
}

// Setting the key an entry already has keeps the text of the line
// ("play d" stays lowercase).
TEST_F(KeyboardMappingFileTest, SetTheSameKeyKeepsTheText) {
    const QString shippedText = shippedEnUsText();
    KeyboardMappingFile mapping = KeyboardMappingFile::fromText(shippedText);
    ASSERT_FALSE(mapping.key(kPlay1).isEmpty());
    mapping.setKey(kPlay1, QKeySequence(QStringLiteral("D")));
    EXPECT_QSTRING_EQ(shippedText, mapping.toText());
}

// A cleared entry stays in the file with no key, and the app's reader then
// has no key for it.
TEST_F(KeyboardMappingFileTest, ClearKeepsTheEntryWithNoKey) {
    KeyboardMappingFile mapping = shippedEnUs();
    const QKeySequence oldKey = mapping.key(kPlay1);
    ASSERT_FALSE(oldKey.isEmpty());
    mapping.clearKey(kPlay1);
    EXPECT_TRUE(mapping.hasEntry(kPlay1));
    EXPECT_TRUE(mapping.key(kPlay1).isEmpty());
    EXPECT_TRUE(mapping.toText().split(QLatin1Char('\n')).contains(QStringLiteral("play")));

    QTemporaryDir out;
    ASSERT_TRUE(out.isValid());
    const QString path = out.filePath(QStringLiteral("Custom.kbd.cfg"));
    ASSERT_TRUE(mapping.write(path));
    const ConfigObject<ConfigValueKbd> appReader(path, QString(), QString());
    const QMultiHash<ConfigValueKbd, ConfigKey> transposed = appReader.transpose();
    EXPECT_FALSE(transposed.values(ConfigValueKbd(oldKey)).contains(kPlay1));
    EXPECT_TRUE(transposed.values(ConfigValueKbd(QKeySequence())).contains(kPlay1));
}

// A new entry goes to the end of its group (before the blank line); a new
// group goes to the end of the file.
TEST_F(KeyboardMappingFileTest, NewEntryGoesToTheEndOfItsGroup) {
    KeyboardMappingFile mapping = KeyboardMappingFile::fromText(QStringLiteral(
            "[Master]\n"
            "crossfader_up h\n"
            "\n"
            "[Library]\n"
            "GoBack\n"));
    mapping.setKey(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("crossfader_down")),
            QKeySequence(QStringLiteral("G")));
    mapping.setKey(ConfigKey(QStringLiteral("[Sampler1]"), QStringLiteral("cue_gotoandplay")),
            QKeySequence(QStringLiteral("F5")));
    EXPECT_QSTRING_EQ(QStringLiteral("[Master]\n"
                                     "crossfader_up h\n"
                                     "crossfader_down G\n"
                                     "\n"
                                     "[Library]\n"
                                     "GoBack\n"
                                     "\n"
                                     "[Sampler1]\n"
                                     "cue_gotoandplay F5\n"),
            mapping.toText());
    EXPECT_EQ(4, mapping.keys().size());
}

// "Reset to default" per entry gives the shipped value back; after every
// changed entry is reset the text is the shipped text again. An entry the
// shipped file does not have is removed; removing a menu entry lets the menu
// use its own default.
TEST_F(KeyboardMappingFileTest, ResetKeyGivesTheShippedValue) {
    const QString shippedText = shippedEnUsText();
    const KeyboardMappingFile shipped = KeyboardMappingFile::fromText(shippedText);
    ASSERT_TRUE(shipped.hasEntry(kPlay1));
    KeyboardMappingFile mapping = shipped;
    const ConfigKey extra(QStringLiteral("[Sampler1]"), QStringLiteral("cue_gotoandplay"));
    mapping.setKey(kPlay1, QKeySequence(QStringLiteral("Ctrl+P")));
    mapping.clearKey(kQuit);
    mapping.setKey(kAddToQueued, QKeySequence(QStringLiteral("Shift+Q")));
    mapping.setKey(extra, QKeySequence(QStringLiteral("F5")));
    ASSERT_FALSE(shippedText == mapping.toText());

    mapping.resetKey(kPlay1, shipped);
    EXPECT_QSTRING_EQ(shipped.key(kPlay1).toString(), mapping.key(kPlay1).toString());
    mapping.resetKey(kQuit, shipped);
    mapping.resetKey(kAddToQueued, shipped);
    EXPECT_TRUE(mapping.hasEntry(kAddToQueued));
    EXPECT_TRUE(mapping.key(kAddToQueued).isEmpty());
    mapping.resetKey(extra, shipped);
    EXPECT_FALSE(mapping.hasEntry(extra));
    EXPECT_QSTRING_EQ(shippedText, mapping.toText());

    mapping.removeEntry(kQuit);
    EXPECT_FALSE(mapping.hasEntry(kQuit));
    EXPECT_FALSE(mapping.toText().contains(QStringLiteral("FileMenu_Quit")));
}

// Keys used by two or more entries are found; they compare as key sequences;
// entries with no key never clash.
TEST_F(KeyboardMappingFileTest, ClashesFindAKeyUsedTwice) {
    const KeyboardMappingFile mapping = KeyboardMappingFile::fromText(QStringLiteral(
            "[Channel1]\n"
            "play d\n"
            "cue_default Shift+d\n"
            "sync\n"
            "\n"
            "[Channel2]\n"
            "play Shift+D\n"
            "keylock\n"
            "cue_default f\n"));
    const QList<QList<ConfigKey>> expected{
            {kCue1, ConfigKey(QStringLiteral("[Channel2]"), QStringLiteral("play"))}};
    EXPECT_EQ(expected, mapping.clashes());
}

// The shipped en_US file has no clash; giving Deck 1 play the key of Deck 1
// cue makes one, with both entries.
TEST_F(KeyboardMappingFileTest, ClashAfterSettingTheKeyOfAnotherEntry) {
    KeyboardMappingFile mapping = shippedEnUs();
    ASSERT_FALSE(mapping.keys().isEmpty());
    EXPECT_TRUE(mapping.clashes().isEmpty());
    const QKeySequence cueKey = mapping.key(kCue1);
    ASSERT_FALSE(cueKey.isEmpty());
    mapping.setKey(kPlay1, cueKey);
    const QList<QList<ConfigKey>> expected{{kPlay1, kCue1}};
    EXPECT_EQ(expected, mapping.clashes());
}

// The path helpers: the shipped file of the locale, else en_US, else none;
// the DJ's Custom.kbd.cfg in the settings folder wins when it exists.
TEST_F(KeyboardMappingFileTest, PathHelpersChooseCustomWhenPresent) {
    QTemporaryDir resources;
    QTemporaryDir settings;
    ASSERT_TRUE(resources.isValid());
    ASSERT_TRUE(settings.isValid());
    const QString resourcePath = resources.path() + QStringLiteral("/");
    const QString settingsPath = settings.path() + QStringLiteral("/");
    const QLocale de(QStringLiteral("de_DE"));
    const QLocale fr(QStringLiteral("fr_FR"));
    const auto clean = [](const QString& path) {
        return QDir::cleanPath(path);
    };

    EXPECT_QSTRING_EQ(clean(QDir(settingsPath).filePath(QStringLiteral("Custom.kbd.cfg"))),
            clean(KeyboardMappingFile::userMappingPath(settingsPath)));
    EXPECT_QSTRING_EQ(clean(QDir(settings.path()).filePath(QStringLiteral("x.kbd.cfg"))),
            clean(KeyboardMappingFile::mappingFilePath(settings.path(), QStringLiteral("x"))));

    // No file at all: no mapping.
    EXPECT_TRUE(KeyboardMappingFile::shippedMappingPath(resourcePath, de).isEmpty());
    EXPECT_TRUE(KeyboardMappingFile::activeMappingPath(settingsPath, resourcePath, de)
                    .isEmpty());

    ASSERT_TRUE(QDir(resources.path()).mkpath(QStringLiteral("keyboard")));
    const QString enUs = resources.filePath(QStringLiteral("keyboard/en_US.kbd.cfg"));
    const QString deDe = resources.filePath(QStringLiteral("keyboard/de_DE.kbd.cfg"));
    ASSERT_TRUE(writeBytes(enUs, "[Channel1]\nplay d\n"));
    ASSERT_TRUE(writeBytes(deDe, "[Channel1]\nplay d\n"));

    EXPECT_QSTRING_EQ(clean(deDe),
            clean(KeyboardMappingFile::shippedMappingPath(resourcePath, de)));
    // No fr_FR file here: en_US.
    EXPECT_QSTRING_EQ(clean(enUs),
            clean(KeyboardMappingFile::shippedMappingPath(resourcePath, fr)));
    EXPECT_QSTRING_EQ(clean(deDe),
            clean(KeyboardMappingFile::activeMappingPath(settingsPath, resourcePath, de)));

    const QString custom = KeyboardMappingFile::userMappingPath(settingsPath);
    ASSERT_FALSE(custom.isEmpty());
    ASSERT_TRUE(writeBytes(custom, "[Channel1]\nplay Ctrl+P\n"));
    EXPECT_QSTRING_EQ(clean(custom),
            clean(KeyboardMappingFile::activeMappingPath(settingsPath, resourcePath, de)));
    // The shipped path does not change.
    EXPECT_QSTRING_EQ(clean(deDe),
            clean(KeyboardMappingFile::shippedMappingPath(resourcePath, de)));
}

// The app's keyboard filter loads the file that activeMappingPath() names:
// Custom.kbd.cfg written by the model in the settings folder.
TEST_F(KeyboardMappingFileTest, EventFilterLoadsTheWrittenCustomFile) {
    KeyboardMappingFile mapping = shippedEnUs();
    mapping.setKey(kAddToQueued, QKeySequence(QStringLiteral("Shift+Q")));
    ASSERT_TRUE(mapping.write(customPath()));
    EXPECT_QSTRING_EQ(QDir::cleanPath(customPath()),
            QDir::cleanPath(KeyboardMappingFile::activeMappingPath(
                    config()->getSettingsPath(),
                    config()->getResourcePath(),
                    QLocale(QStringLiteral("en_US")))));

    KeyboardEventFilter filter(config(), QLocale(QStringLiteral("en_US")));
    const QMultiHash<ConfigValueKbd, ConfigKey> transposed =
            filter.getKeyboardConfig()->transpose();
    EXPECT_TRUE(transposed.values(ConfigValueKbd(QKeySequence(QStringLiteral("Shift+Q"))))
                    .contains(kAddToQueued));
}

// Risk: a menu entry cleared in Custom.kbd.cfg ("FileMenu_Quit" with no key)
// must take the menu's shortcut away, not fall back to the menu's built-in
// default (Ctrl+Q). The file here is written by hand, so this test shows the
// app's behaviour without the model.
TEST_F(KeyboardMappingFileTest, ClearedMenuEntryStopsTheMenuDefault) {
    ASSERT_TRUE(writeBytes(customPath(),
            "[KeyboardShortcuts]\n"
            "FileMenu_Quit\n"
            "FileMenu_LoadDeck1 Ctrl+o\n"));
    const ConfigObject<ConfigValueKbd> appReader(customPath(), QString(), QString());
    EXPECT_TRUE(appReader.exists(kQuit));
    EXPECT_QSTRING_EQ(QString(), appReader.getValue(kQuit, QStringLiteral("Ctrl+q")));

    KeyboardEventFilter filter(config(), QLocale(QStringLiteral("en_US")));
    QAction quit;
    filter.registerMenuBarActionSetShortcut(&quit, kQuit, QStringLiteral("Ctrl+q"));
    EXPECT_TRUE(quit.shortcut().isEmpty()) << quit.shortcut().toString().toStdString();
    // After a reload too.
    filter.reloadKeyboardConfig();
    EXPECT_TRUE(quit.shortcut().isEmpty()) << quit.shortcut().toString().toStdString();
}

// A menu entry with no line in Custom.kbd.cfg keeps the menu's default (this
// is what "Reset to default" relies on for menu entries).
TEST_F(KeyboardMappingFileTest, MissingMenuEntryKeepsTheMenuDefault) {
    ASSERT_TRUE(writeBytes(customPath(),
            "[KeyboardShortcuts]\n"
            "FileMenu_LoadDeck1 Ctrl+o\n"));
    KeyboardEventFilter filter(config(), QLocale(QStringLiteral("en_US")));
    QAction quit;
    filter.registerMenuBarActionSetShortcut(&quit, kQuit, QStringLiteral("Ctrl+q"));
    EXPECT_QSTRING_EQ(QKeySequence(QStringLiteral("Ctrl+Q")).toString(),
            quit.shortcut().toString());
}

} // namespace

// End of AI-generated text.
