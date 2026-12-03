// AI-generated (Claude Code). Start of AI-generated text.
// Tests of the rows of Preferences > Keyboard (KeyboardPageModel) and of the
// box that reads a key combination (KeyCaptureEdit).

#include "preferences/dialog/keyboardpagemodel.h"

#include <gtest/gtest.h>

#include <QBrush>
#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QKeySequence>
#include <QSignalSpy>
#include <QTest>
#include <QWidget>

#include "controllers/keyboard/keyboardeventfilter.h"
#include "controllers/keyboard/keyboardmappingfile.h"
#include "preferences/dialog/keycaptureedit.h"
#include "test/mixxxtest.h"

namespace {

const ConfigKey kPlay1(QStringLiteral("[Channel1]"), QStringLiteral("play"));
const ConfigKey kCue1(QStringLiteral("[Channel1]"), QStringLiteral("cue_default"));
const ConfigKey kSync1(QStringLiteral("[Channel1]"), QStringLiteral("sync_enabled"));
const ConfigKey kKeylock1(QStringLiteral("[Channel1]"), QStringLiteral("keylock"));
const ConfigKey kAddToQueued(QStringLiteral("[Library]"), QStringLiteral("AddToQueued"));
const ConfigKey kGoBack(QStringLiteral("[Library]"), QStringLiteral("GoBack"));
const ConfigKey kComment(QStringLiteral("[Library]"), QStringLiteral("//"));
const ConfigKey kQuit(QStringLiteral("[KeyboardShortcuts]"), QStringLiteral("FileMenu_Quit"));
const ConfigKey kLoad1(QStringLiteral("[KeyboardShortcuts]"), QStringLiteral("FileMenu_LoadDeck1"));

// The DJ's mapping: it has keylock (not shipped) and no sync_enabled, and no
// FileMenu_Quit line.
const QString kUserText = QStringLiteral(
        "[Channel1]\n"
        "play d\n"
        "cue_default f\n"
        "keylock k\n"
        "\n"
        "[KeyboardShortcuts]\n"
        "FileMenu_LoadDeck1 Ctrl+o\n"
        "\n"
        "[Library]\n"
        "AddToQueued\n"
        "GoBack\n");

const QString kShippedText = QStringLiteral(
        "[Channel1]\n"
        "play d\n"
        "cue_default f\n"
        "sync_enabled 1\n"
        "\n"
        "[KeyboardShortcuts]\n"
        "FileMenu_LoadDeck1 Ctrl+o\n"
        "FileMenu_Quit Ctrl+q\n"
        "\n"
        "[Library]\n"
        "AddToQueued\n"
        "GoBack\n"
        "// DEVELOPER MENU\n");

QString testName(const ConfigKey& key) {
    if (key == kPlay1) {
        return QStringLiteral("Play");
    }
    if (key == kCue1) {
        return QStringLiteral("Cue");
    }
    return QString();
}

class KeyboardPageModelTest : public MixxxTest {
  protected:
    void loadTestMappings() {
        m_model.load(KeyboardMappingFile::fromText(kUserText),
                KeyboardMappingFile::fromText(kShippedText),
                testName);
    }
    int rowOf(const ConfigKey& key) const {
        return m_model.rowOf(key);
    }
    int fixedRowOf(const QKeySequence& keys) const {
        for (int row : m_model.fixedRows()) {
            if (m_model.row(row).keys == keys) {
                return row;
            }
        }
        return -1;
    }

    KeyboardPageModel m_model;
};

TEST_F(KeyboardPageModelTest, RowsComeFromTheMappingThenTheShippedFile) {
    loadTestMappings();
    // The DJ's entries in file order, then the shipped entries that the DJ's
    // mapping does not have, then the fixed keys.
    ASSERT_EQ(0, rowOf(kPlay1));
    EXPECT_EQ(1, rowOf(kCue1));
    EXPECT_EQ(2, rowOf(kKeylock1));
    EXPECT_EQ(3, rowOf(kLoad1));
    EXPECT_EQ(4, rowOf(kAddToQueued));
    EXPECT_EQ(5, rowOf(kGoBack));
    EXPECT_GT(rowOf(kSync1), rowOf(kGoBack));
    EXPECT_GT(rowOf(kQuit), rowOf(kGoBack));
    // A comment line is no row.
    EXPECT_EQ(-1, rowOf(kComment));
    const QList<int> fixed = m_model.fixedRows();
    ASSERT_FALSE(fixed.isEmpty());
    EXPECT_GT(fixed.first(), rowOf(kQuit));
    EXPECT_GT(fixed.first(), rowOf(kSync1));
    EXPECT_EQ(m_model.rowCount(), fixed.last() + 1);
    EXPECT_EQ(8 + fixed.size(), m_model.rowCount());
}

TEST_F(KeyboardPageModelTest, RowHoldsNamesKeysAndDefaults) {
    loadTestMappings();
    const KeyboardPageModel::Row& play = m_model.row(rowOf(kPlay1));
    EXPECT_EQ(kPlay1, play.key);
    EXPECT_QSTRING_EQ(QStringLiteral("Deck 1"), play.groupName);
    // The name from the name function (the control picker on the page).
    EXPECT_QSTRING_EQ(QStringLiteral("Play"), play.actionName);
    EXPECT_EQ(QKeySequence(QStringLiteral("d")), play.keys);
    EXPECT_EQ(QKeySequence(QStringLiteral("d")), play.defaultKeys);
    EXPECT_FALSE(play.fixed);
    EXPECT_FALSE(play.clash);

    // No name from the name function: the item name.
    const KeyboardPageModel::Row& keylock = m_model.row(rowOf(kKeylock1));
    EXPECT_QSTRING_EQ(QStringLiteral("keylock"), keylock.actionName);
    EXPECT_EQ(QKeySequence(QStringLiteral("k")), keylock.keys);
    // Not shipped: no default.
    EXPECT_TRUE(keylock.defaultKeys.isEmpty());

    // An entry with no key.
    const KeyboardPageModel::Row& queued = m_model.row(rowOf(kAddToQueued));
    EXPECT_QSTRING_EQ(QStringLiteral("Library"), queued.groupName);
    EXPECT_TRUE(queued.keys.isEmpty());

    // A shipped control entry that the DJ's mapping does not have: the app
    // reads only the DJ's mapping, so the row has no key.
    const KeyboardPageModel::Row& sync = m_model.row(rowOf(kSync1));
    EXPECT_TRUE(sync.keys.isEmpty());
    EXPECT_EQ(QKeySequence(QStringLiteral("1")), sync.defaultKeys);
}

// A menu entry with no line uses the menu's default (slice 1), which is the
// shipped key: the row shows it.
TEST_F(KeyboardPageModelTest, MenuRowWithNoLineShowsTheDefault) {
    loadTestMappings();
    const KeyboardPageModel::Row& quit = m_model.row(rowOf(kQuit));
    EXPECT_QSTRING_EQ(QStringLiteral("Menu"), quit.groupName);
    EXPECT_EQ(QKeySequence(QStringLiteral("Ctrl+Q")), quit.keys);
    EXPECT_EQ(QKeySequence(QStringLiteral("Ctrl+Q")), quit.defaultKeys);
}

TEST_F(KeyboardPageModelTest, GroupDisplayNames) {
    EXPECT_QSTRING_EQ(QStringLiteral("Deck 1"),
            KeyboardPageModel::groupDisplayName(QStringLiteral("[Channel1]")));
    EXPECT_QSTRING_EQ(QStringLiteral("Deck 2"),
            KeyboardPageModel::groupDisplayName(QStringLiteral("[Channel2]")));
    EXPECT_QSTRING_EQ(QStringLiteral("Preview Deck 1"),
            KeyboardPageModel::groupDisplayName(QStringLiteral("[PreviewDeck1]")));
    EXPECT_QSTRING_EQ(QStringLiteral("Sampler 3"),
            KeyboardPageModel::groupDisplayName(QStringLiteral("[Sampler3]")));
    EXPECT_QSTRING_EQ(QStringLiteral("Menu"),
            KeyboardPageModel::groupDisplayName(QStringLiteral("[KeyboardShortcuts]")));
    EXPECT_QSTRING_EQ(QStringLiteral("Library"),
            KeyboardPageModel::groupDisplayName(QStringLiteral("[Library]")));
    EXPECT_QSTRING_EQ(QStringLiteral("Auto DJ"),
            KeyboardPageModel::groupDisplayName(QStringLiteral("[AutoDJ]")));
    EXPECT_QSTRING_EQ(QStringLiteral("Mixer"),
            KeyboardPageModel::groupDisplayName(QStringLiteral("[Master]")));
    EXPECT_QSTRING_EQ(QStringLiteral("Quick Effect Deck 2"),
            KeyboardPageModel::groupDisplayName(QStringLiteral("[QuickEffectRack1_[Channel2]]")));
    EXPECT_QSTRING_EQ(QStringLiteral("Equalizer Deck 1"),
            KeyboardPageModel::groupDisplayName(
                    QStringLiteral("[EqualizerRack1_[Channel1]_Effect1]")));
    EXPECT_QSTRING_EQ(QStringLiteral("SomethingNew"),
            KeyboardPageModel::groupDisplayName(QStringLiteral("[SomethingNew]")));
}

TEST_F(KeyboardPageModelTest, DataShowsTheColumnsAndRoles) {
    loadTestMappings();
    const int play = rowOf(kPlay1);
    ASSERT_GE(play, 0);
    EXPECT_EQ(static_cast<int>(KeyboardPageModel::kColumnCount), m_model.columnCount());
    EXPECT_QSTRING_EQ(QStringLiteral("Deck 1"),
            m_model.data(m_model.index(play, KeyboardPageModel::kGroupColumn)).toString());
    EXPECT_QSTRING_EQ(QStringLiteral("Play"),
            m_model.data(m_model.index(play, KeyboardPageModel::kActionColumn)).toString());
    EXPECT_QSTRING_EQ(QKeySequence(QStringLiteral("d")).toString(QKeySequence::NativeText),
            m_model.data(m_model.index(play, KeyboardPageModel::kKeyColumn)).toString());
    EXPECT_QSTRING_EQ(QKeySequence(QStringLiteral("d")).toString(QKeySequence::NativeText),
            m_model.data(m_model.index(play, KeyboardPageModel::kDefaultColumn)).toString());
    const QModelIndex keyIndex = m_model.index(play, KeyboardPageModel::kKeyColumn);
    EXPECT_EQ(kPlay1,
            m_model.data(keyIndex, KeyboardPageModel::ConfigKeyRole).value<ConfigKey>());
    EXPECT_FALSE(m_model.data(keyIndex, KeyboardPageModel::FixedRole).toBool());
    EXPECT_FALSE(m_model.data(keyIndex, KeyboardPageModel::ClashRole).toBool());
    // The tooltip of the action names the raw entry.
    EXPECT_TRUE(m_model.data(m_model.index(play, KeyboardPageModel::kActionColumn),
                               Qt::ToolTipRole)
                        .toString()
                        .contains(QStringLiteral("[Channel1] play")));
    EXPECT_FALSE(m_model.headerData(KeyboardPageModel::kKeyColumn, Qt::Horizontal)
                         .toString()
                         .isEmpty());
}

TEST_F(KeyboardPageModelTest, FixedKeysAreReadOnlyRows) {
    loadTestMappings();
    const int returnRow = fixedRowOf(QKeySequence(Qt::Key_Return));
    ASSERT_GE(returnRow, 0);
    EXPECT_GE(fixedRowOf(QKeySequence(Qt::Key_Escape)), 0);
    EXPECT_GE(fixedRowOf(QKeySequence(Qt::Key_Up)), 0);
    EXPECT_GE(fixedRowOf(QKeySequence(Qt::Key_Down)), 0);
    EXPECT_GE(fixedRowOf(QKeySequence(Qt::Key_Tab)), 0);
    const KeyboardPageModel::Row& fixed = m_model.row(returnRow);
    EXPECT_TRUE(fixed.fixed);
    EXPECT_FALSE(fixed.actionName.isEmpty());
    EXPECT_TRUE(m_model.data(m_model.index(returnRow, KeyboardPageModel::kKeyColumn),
                               KeyboardPageModel::FixedRole)
                        .toBool());

    const QString before = m_model.mapping().toText();
    EXPECT_FALSE(m_model.setKey(returnRow, QKeySequence(QStringLiteral("x"))));
    EXPECT_FALSE(m_model.clearKey(returnRow));
    EXPECT_FALSE(m_model.resetKey(returnRow));
    EXPECT_EQ(QKeySequence(Qt::Key_Return), m_model.row(returnRow).keys);
    EXPECT_QSTRING_EQ(before, m_model.mapping().toText());
    EXPECT_FALSE(m_model.isChanged());
}

TEST_F(KeyboardPageModelTest, SetKeyChangesTheRowAndTheMapping) {
    loadTestMappings();
    const int play = rowOf(kPlay1);
    QSignalSpy changed(&m_model, &QAbstractItemModel::dataChanged);
    ASSERT_TRUE(m_model.setKey(play, QKeySequence(QStringLiteral("Ctrl+P"))));
    EXPECT_GE(changed.count(), 1);
    EXPECT_EQ(QKeySequence(QStringLiteral("Ctrl+P")), m_model.row(play).keys);
    EXPECT_EQ(QKeySequence(QStringLiteral("Ctrl+P")), m_model.mapping().key(kPlay1));
    EXPECT_TRUE(m_model.isChanged());
    // Back to the old key: no change (keys compare as key sequences).
    ASSERT_TRUE(m_model.setKey(play, QKeySequence(QStringLiteral("d"))));
    EXPECT_FALSE(m_model.isChanged());
}

TEST_F(KeyboardPageModelTest, SetKeyOfAShippedOnlyRowAddsTheEntry) {
    loadTestMappings();
    const int sync = rowOf(kSync1);
    ASSERT_TRUE(m_model.setKey(sync, QKeySequence(QStringLiteral("2"))));
    EXPECT_TRUE(m_model.mapping().hasEntry(kSync1));
    EXPECT_EQ(QKeySequence(QStringLiteral("2")), m_model.mapping().key(kSync1));
}

TEST_F(KeyboardPageModelTest, ClearKeepsTheRowWithNoKey) {
    loadTestMappings();
    const int play = rowOf(kPlay1);
    const int rows = m_model.rowCount();
    ASSERT_TRUE(m_model.clearKey(play));
    EXPECT_EQ(rows, m_model.rowCount());
    EXPECT_TRUE(m_model.row(play).keys.isEmpty());
    EXPECT_TRUE(m_model.mapping().hasEntry(kPlay1));
    EXPECT_TRUE(m_model.mapping().key(kPlay1).isEmpty());
    EXPECT_TRUE(m_model.isChanged());

    // A cleared menu row gets an empty line, so the menu default stops.
    const int quit = rowOf(kQuit);
    ASSERT_TRUE(m_model.clearKey(quit));
    EXPECT_TRUE(m_model.row(quit).keys.isEmpty());
    EXPECT_TRUE(m_model.mapping().hasEntry(kQuit));
}

TEST_F(KeyboardPageModelTest, ResetRowGivesTheShippedValue) {
    loadTestMappings();
    const int play = rowOf(kPlay1);
    ASSERT_TRUE(m_model.setKey(play, QKeySequence(QStringLiteral("Ctrl+P"))));
    ASSERT_TRUE(m_model.resetKey(play));
    EXPECT_EQ(QKeySequence(QStringLiteral("d")), m_model.row(play).keys);
    EXPECT_EQ(QKeySequence(QStringLiteral("d")), m_model.mapping().key(kPlay1));

    // A row that the shipped file does not have: the entry goes, the row
    // stays with no key.
    const int keylock = rowOf(kKeylock1);
    ASSERT_TRUE(m_model.resetKey(keylock));
    EXPECT_FALSE(m_model.mapping().hasEntry(kKeylock1));
    EXPECT_TRUE(m_model.row(keylock).keys.isEmpty());

    // A cleared menu row: reset gives the menu default back.
    const int quit = rowOf(kQuit);
    ASSERT_TRUE(m_model.clearKey(quit));
    ASSERT_TRUE(m_model.resetKey(quit));
    EXPECT_EQ(QKeySequence(QStringLiteral("Ctrl+Q")), m_model.row(quit).keys);
}

TEST_F(KeyboardPageModelTest, ResetAllGivesTheShippedMapping) {
    loadTestMappings();
    EXPECT_FALSE(m_model.isShipped());
    ASSERT_TRUE(m_model.setKey(rowOf(kPlay1), QKeySequence(QStringLiteral("Ctrl+P"))));
    ASSERT_TRUE(m_model.clearKey(rowOf(kCue1)));
    m_model.resetAll();
    EXPECT_TRUE(m_model.isShipped());
    EXPECT_QSTRING_EQ(kShippedText, m_model.mapping().toText());
    for (int row = 0; row < m_model.rowCount(); ++row) {
        const KeyboardPageModel::Row& r = m_model.row(row);
        if (r.fixed) {
            continue;
        }
        EXPECT_EQ(r.defaultKeys, r.keys) << r.key.item.toStdString();
    }
    EXPECT_TRUE(m_model.isChanged());
}

TEST_F(KeyboardPageModelTest, ClashesAreFlaggedNotMoved) {
    loadTestMappings();
    EXPECT_EQ(0, m_model.clashCount());
    const int play = rowOf(kPlay1);
    const int cue = rowOf(kCue1);
    // "F" and "f" are the same key.
    ASSERT_TRUE(m_model.setKey(play, QKeySequence(QStringLiteral("F"))));
    EXPECT_TRUE(m_model.row(play).clash);
    EXPECT_TRUE(m_model.row(cue).clash);
    // Not moved: the other row keeps its key.
    EXPECT_EQ(QKeySequence(QStringLiteral("f")), m_model.row(cue).keys);
    EXPECT_EQ(1, m_model.clashCount());
    EXPECT_TRUE(m_model.data(m_model.index(cue, KeyboardPageModel::kKeyColumn),
                               KeyboardPageModel::ClashRole)
                        .toBool());
    EXPECT_TRUE(m_model.clashPartners(play).contains(QStringLiteral("Deck 1 > Cue")));
    EXPECT_TRUE(m_model.clashPartners(cue).contains(QStringLiteral("Deck 1 > Play")));
    EXPECT_TRUE(m_model.clashPartners(rowOf(kKeylock1)).isEmpty());

    // Clearing one of them ends the clash.
    ASSERT_TRUE(m_model.clearKey(play));
    EXPECT_FALSE(m_model.row(play).clash);
    EXPECT_FALSE(m_model.row(cue).clash);
    EXPECT_EQ(0, m_model.clashCount());
}

TEST_F(KeyboardPageModelTest, KeyOfAFixedRowClashes) {
    loadTestMappings();
    const int play = rowOf(kPlay1);
    const int returnRow = fixedRowOf(QKeySequence(Qt::Key_Return));
    ASSERT_GE(returnRow, 0);
    ASSERT_TRUE(m_model.setKey(play, QKeySequence(Qt::Key_Return)));
    EXPECT_TRUE(m_model.row(play).clash);
    EXPECT_TRUE(m_model.row(returnRow).clash);
    EXPECT_EQ(1, m_model.clashCount());
}

TEST_F(KeyboardPageModelTest, EmptyKeysNeverClash) {
    loadTestMappings();
    // AddToQueued and GoBack both have no key.
    EXPECT_FALSE(m_model.row(rowOf(kAddToQueued)).clash);
    EXPECT_FALSE(m_model.row(rowOf(kGoBack)).clash);
    EXPECT_EQ(0, m_model.clashCount());
}

TEST_F(KeyboardPageModelTest, FilterMatchesNameGroupOrKeyText) {
    loadTestMappings();
    const int play = rowOf(kPlay1);
    const int keylock = rowOf(kKeylock1);
    const int load = rowOf(kLoad1);
    const int queued = rowOf(kAddToQueued);
    // An empty filter (or only spaces) shows every row.
    for (int row = 0; row < m_model.rowCount(); ++row) {
        EXPECT_TRUE(m_model.matchesFilter(row, QString())) << row;
        EXPECT_TRUE(m_model.matchesFilter(row, QStringLiteral("  "))) << row;
    }
    // The action name, in any case.
    EXPECT_TRUE(m_model.matchesFilter(play, QStringLiteral("pLAy")));
    EXPECT_FALSE(m_model.matchesFilter(load, QStringLiteral("play")));
    // The item name of a row with no shown name, and the raw group text.
    EXPECT_TRUE(m_model.matchesFilter(keylock, QStringLiteral("keylock")));
    EXPECT_TRUE(m_model.matchesFilter(keylock, QStringLiteral("Channel1")));
    // The shown group name.
    EXPECT_TRUE(m_model.matchesFilter(play, QStringLiteral("deck 1")));
    EXPECT_TRUE(m_model.matchesFilter(load, QStringLiteral("Menu")));
    EXPECT_FALSE(m_model.matchesFilter(queued, QStringLiteral("deck 1")));
    // The key text.
    EXPECT_TRUE(m_model.matchesFilter(load, QStringLiteral("ctrl+o")));
    EXPECT_FALSE(m_model.matchesFilter(play, QStringLiteral("ctrl+o")));
    // No row has this text.
    for (int row = 0; row < m_model.rowCount(); ++row) {
        EXPECT_FALSE(m_model.matchesFilter(row, QStringLiteral("xyzzy"))) << row;
    }
    // A bad row never matches.
    EXPECT_FALSE(m_model.matchesFilter(-1, QString()));
    EXPECT_FALSE(m_model.matchesFilter(m_model.rowCount(), QString()));
}

TEST_F(KeyboardPageModelTest, ClashRowsHaveAWarningTint) {
    loadTestMappings();
    const int play = rowOf(kPlay1);
    const int cue = rowOf(kCue1);
    const int keylock = rowOf(kKeylock1);
    auto background = [this](int row, int column) {
        return m_model.data(m_model.index(row, column), Qt::BackgroundRole);
    };
    for (int column = 0; column < KeyboardPageModel::kColumnCount; ++column) {
        EXPECT_FALSE(background(play, column).isValid()) << column;
    }
    ASSERT_TRUE(m_model.setKey(play, QKeySequence(QStringLiteral("f"))));
    // Both rows of the clash, every column, the same tint.
    for (int column = 0; column < KeyboardPageModel::kColumnCount; ++column) {
        const QVariant playTint = background(play, column);
        const QVariant cueTint = background(cue, column);
        ASSERT_TRUE(playTint.canConvert<QBrush>()) << column;
        ASSERT_TRUE(cueTint.canConvert<QBrush>()) << column;
        EXPECT_NE(Qt::NoBrush, playTint.value<QBrush>().style()) << column;
        EXPECT_EQ(KeyboardPageModel::clashColor(), playTint.value<QBrush>().color());
        EXPECT_EQ(KeyboardPageModel::clashColor(), cueTint.value<QBrush>().color());
        EXPECT_FALSE(background(keylock, column).isValid()) << column;
    }
    // Readable: a light tint that lets the text colour show.
    EXPECT_LT(KeyboardPageModel::clashColor().alpha(), 128);
    // The clash goes away: the tint goes too.
    ASSERT_TRUE(m_model.resetKey(play));
    EXPECT_FALSE(background(play, KeyboardPageModel::kKeyColumn).isValid());
    EXPECT_FALSE(background(cue, KeyboardPageModel::kKeyColumn).isValid());
}

TEST_F(KeyboardPageModelTest, ShippedEnUsGivesARowPerEntryAndNoClash) {
    KeyboardMappingFile shipped;
    ASSERT_TRUE(KeyboardMappingFile::read(
            QDir(config()->getResourcePath()).filePath(QStringLiteral("keyboard/en_US.kbd.cfg")),
            &shipped));
    m_model.load(shipped, shipped);
    int entries = 0;
    for (const ConfigKey& key : shipped.keys()) {
        if (key.item != QStringLiteral("//")) {
            ++entries;
            EXPECT_GE(m_model.rowOf(key), 0) << key.item.toStdString();
        }
    }
    EXPECT_EQ(entries + m_model.fixedRows().size(), m_model.rowCount());
    EXPECT_EQ(0, m_model.clashCount());
    EXPECT_FALSE(m_model.isChanged());
    EXPECT_TRUE(m_model.isShipped());
    EXPECT_TRUE(m_model.row(m_model.rowOf(kAddToQueued)).keys.isEmpty());
}

// The box that reads a key combination.

// Counts the key presses that reach it.
class KeyCountingWidget : public QWidget {
  public:
    int keyPresses = 0;

  protected:
    void keyPressEvent(QKeyEvent* pEvent) override {
        ++keyPresses;
        QWidget::keyPressEvent(pEvent);
    }
};

class KeyboardPageCaptureTest : public MixxxTest {
  protected:
    void SetUp() override {
        m_pEdit = new KeyCaptureEdit(&m_parent);
    }
    // The key the event filter builds for the same key press.
    static QKeySequence filterKeys(Qt::Key key, Qt::KeyboardModifiers modifiers) {
        QKeyEvent event(QEvent::KeyPress, key, modifiers);
        return KeyboardEventFilter::getKeySeq(&event);
    }

    KeyCountingWidget m_parent;
    KeyCaptureEdit* m_pEdit = nullptr;
};

TEST_F(KeyboardPageCaptureTest, ShiftAndALetter) {
    QSignalSpy captured(m_pEdit, &KeyCaptureEdit::keyCaptured);
    QTest::keyClick(m_pEdit, Qt::Key_D, Qt::ShiftModifier);
    ASSERT_EQ(1, captured.count());
    EXPECT_EQ(QKeySequence(QStringLiteral("Shift+D")), m_pEdit->keySequence());
    EXPECT_EQ(QKeySequence(QStringLiteral("Shift+D")),
            captured.at(0).at(0).value<QKeySequence>());
    EXPECT_FALSE(m_pEdit->text().isEmpty());
}

TEST_F(KeyboardPageCaptureTest, SameKeyAsTheEventFilter) {
    const QList<QPair<Qt::Key, Qt::KeyboardModifiers>> presses = {
            {Qt::Key_R, Qt::ControlModifier | Qt::ShiftModifier},
            {Qt::Key_F1, Qt::NoModifier},
            {Qt::Key_Space, Qt::AltModifier},
            {Qt::Key_1, Qt::NoModifier},
            {Qt::Key_Left, Qt::KeypadModifier},
    };
    for (const auto& press : presses) {
        QTest::keyClick(m_pEdit, press.first, press.second);
        const QKeySequence expected = filterKeys(press.first, press.second);
        EXPECT_FALSE(expected.isEmpty());
        EXPECT_EQ(expected, m_pEdit->keySequence()) << expected.toString().toStdString();
    }
    EXPECT_EQ(QKeySequence(QStringLiteral("Ctrl+Shift+R")),
            filterKeys(Qt::Key_R, Qt::ControlModifier | Qt::ShiftModifier));
}

TEST_F(KeyboardPageCaptureTest, ModifierAloneGivesNothing) {
    QSignalSpy captured(m_pEdit, &KeyCaptureEdit::keyCaptured);
    QTest::keyClick(m_pEdit, Qt::Key_Shift, Qt::ShiftModifier);
    QTest::keyClick(m_pEdit, Qt::Key_Control, Qt::ControlModifier);
    EXPECT_EQ(0, captured.count());
    EXPECT_TRUE(m_pEdit->keySequence().isEmpty());
}

TEST_F(KeyboardPageCaptureTest, EscCancelsAndKeepsTheLastKey) {
    QSignalSpy captured(m_pEdit, &KeyCaptureEdit::keyCaptured);
    QSignalSpy cancelled(m_pEdit, &KeyCaptureEdit::captureCancelled);
    QTest::keyClick(m_pEdit, Qt::Key_D);
    QTest::keyClick(m_pEdit, Qt::Key_Escape);
    EXPECT_EQ(1, captured.count());
    EXPECT_EQ(1, cancelled.count());
    EXPECT_EQ(QKeySequence(QStringLiteral("d")), m_pEdit->keySequence());
}

TEST_F(KeyboardPageCaptureTest, TabIsCaptured) {
    QSignalSpy captured(m_pEdit, &KeyCaptureEdit::keyCaptured);
    QTest::keyClick(m_pEdit, Qt::Key_Tab);
    ASSERT_EQ(1, captured.count());
    EXPECT_EQ(QKeySequence(Qt::Key_Tab), m_pEdit->keySequence());
}

TEST_F(KeyboardPageCaptureTest, KeyPressDoesNotReachTheParent) {
    QTest::keyClick(m_pEdit, Qt::Key_Return);
    QTest::keyClick(m_pEdit, Qt::Key_Escape);
    QTest::keyClick(m_pEdit, Qt::Key_D, Qt::ShiftModifier);
    QTest::keyClick(m_pEdit, Qt::Key_Shift, Qt::ShiftModifier);
    EXPECT_EQ(0, m_parent.keyPresses);
    EXPECT_EQ(QKeySequence(QStringLiteral("Shift+D")), m_pEdit->keySequence());
}

} // namespace

// End of AI-generated text.
