// AI-generated (Claude Code). Start of AI-generated text.
// Real-widget tests of Preferences > Keyboard: the table shows the rows, a key
// is set by a key press in the capture box, rows are cleared and reset, clashes
// are shown, and Apply writes Custom.kbd.cfg and makes the keyboard event
// filter read it again.

#include "preferences/dialog/dlgprefkeyboard.h"

#include <gtest/gtest.h>

#include <QAction>
#include <QDir>
#include <QElapsedTimer>
#include <QCheckBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableView>
#include <QLocale>
#include <QSignalSpy>
#include <QTest>
#include <QWidget>
#include <functional>
#include <memory>
#include <vector>

#include "control/controlobject.h"
#include "controllers/controlpickermenu.h"
#include "controllers/keyboard/keyboardeventfilter.h"
#include "controllers/keyboard/keyboardmappingfile.h"
#include "effects/chains/standardeffectchain.h"
#include "effects/defs.h"
#include "library/autodj/queuedlist.h"
#include "preferences/dialog/keyboardpagemodel.h"
#include "preferences/dialog/keycaptureedit.h"
#include "test/mixxxtest.h"

namespace {

const ConfigKey kPlay1(QStringLiteral("[Channel1]"), QStringLiteral("play"));
const ConfigKey kCue1(QStringLiteral("[Channel1]"), QStringLiteral("cue_default"));
const ConfigKey kAddToQueued(QStringLiteral("[Library]"), QStringLiteral("AddToQueued"));
const ConfigKey kEnabled(QStringLiteral("[Keyboard]"), QStringLiteral("Enabled"));

class DlgPrefKeyboardTest : public MixxxTest {
  protected:
    void SetUp() override {
        // The counts that the control picker reads: two decks, nothing else.
        addControl(QStringLiteral("[App]"), QStringLiteral("num_decks"), 2);
        for (const char* item : {"num_samplers",
                     "num_preview_decks",
                     "num_microphones",
                     "num_auxiliaries"}) {
            addControl(QStringLiteral("[App]"), QString::fromLatin1(item), 0);
        }
        for (int unit = 0; unit < kNumStandardEffectUnits; ++unit) {
            addControl(StandardEffectChain::formatEffectChainGroup(unit),
                    QStringLiteral("num_effectslots"),
                    0);
        }
        QFile::remove(customPath());
        m_pFilter = std::make_shared<KeyboardEventFilter>(
                config(), QLocale(QStringLiteral("en_US")));
        m_pPage = new DlgPrefKeyboard(&m_parent, config(), m_pFilter);
        m_pPage->slotUpdate();
    }
    void TearDown() override {
        delete m_pPage;
        m_pPage = nullptr;
        m_pFilter.reset();
        QFile::remove(customPath());
    }

    QString customPath() const {
        return KeyboardMappingFile::userMappingPath(config()->getSettingsPath());
    }
    KeyboardMappingFile shippedEnUs() const {
        KeyboardMappingFile shipped;
        KeyboardMappingFile::read(QDir(config()->getResourcePath())
                                          .filePath(QStringLiteral("keyboard/en_US.kbd.cfg")),
                &shipped);
        return shipped;
    }
    QTableView* tableKeys() const {
        return child<QTableView>("tableKeys");
    }
    QCheckBox* checkBoxEnabled() const {
        return child<QCheckBox>("checkBoxEnabled");
    }
    QLabel* labelMappingFile() const {
        return child<QLabel>("labelMappingFile");
    }
    QLabel* labelClashes() const {
        return child<QLabel>("labelClashes");
    }
    QPushButton* button(const char* name) const {
        return child<QPushButton>(name);
    }
    // A widget of the page by its object name in the .ui file.
    template<typename T>
    T* child(const char* name) const {
        T* pWidget = m_pPage->findChild<T*>(QString::fromLatin1(name));
        EXPECT_NE(nullptr, pWidget) << name;
        return pWidget;
    }
    KeyboardPageModel* model() const {
        return m_pPage->model();
    }
    int rowOf(const ConfigKey& key) const {
        return model()->rowOf(key);
    }
    // Selects the row in the table, as a click on it does.
    void selectRow(int row) {
        tableKeys()->selectRow(row);
    }
    // Selects the row, clicks "Set key" and presses the key in the capture box.
    void setKeyByKeyPress(int row, Qt::Key key, Qt::KeyboardModifiers modifiers) {
        selectRow(row);
        QTest::mouseClick(button("pushButtonSetKey"), Qt::LeftButton);
        QTest::keyClick(m_pPage->keyCapture(), key, modifiers);
    }
    // Runs the event loop until `done` gives true or the time is up. (The
    // QTRY_ macros of QtTest do not fail a gtest test.)
    static bool waitUntil(const std::function<bool()>& done, int timeoutMs = 5000) {
        QElapsedTimer timer;
        timer.start();
        while (!done()) {
            if (timer.elapsed() > timeoutMs) {
                return false;
            }
            QTest::qWait(20);
        }
        return true;
    }
    QKeySequence playKeys() const {
        return model()->row(rowOf(kPlay1)).keys;
    }
    QString keyText(int row) const {
        return model()
                ->data(model()->index(row, KeyboardPageModel::kKeyColumn))
                .toString();
    }

    void addControl(const QString& group, const QString& item, double value) {
        auto pControl = std::make_unique<ControlObject>(ConfigKey(group, item));
        pControl->set(value);
        m_controls.push_back(std::move(pControl));
    }

    std::vector<std::unique_ptr<ControlObject>> m_controls;
    QWidget m_parent;
    std::shared_ptr<KeyboardEventFilter> m_pFilter;
    DlgPrefKeyboard* m_pPage = nullptr;
};

TEST_F(DlgPrefKeyboardTest, TableShowsTheRowsWithReadableNames) {
    ASSERT_EQ(model(), tableKeys()->model());
    ASSERT_GT(model()->rowCount(), 100);

    // The action name from the control picker.
    const int play = rowOf(kPlay1);
    ASSERT_GE(play, 0);
    ControlPickerMenu picker(nullptr);
    const QString pickerTitle = picker.controlTitleForConfigKey(kPlay1);
    ASSERT_FALSE(pickerTitle.isEmpty());
    EXPECT_QSTRING_EQ(pickerTitle, model()->row(play).actionName);
    EXPECT_QSTRING_EQ(QStringLiteral("Deck 1"), model()->row(play).groupName);
    EXPECT_EQ(QKeySequence(QStringLiteral("d")), model()->row(play).keys);

    // An action the picker does not name: the text of the track menu item.
    const int queued = rowOf(kAddToQueued);
    ASSERT_GE(queued, 0);
    EXPECT_QSTRING_EQ(QueuedList::addToMenuText(QueuedList::Name::Queued),
            model()->row(queued).actionName);
    EXPECT_TRUE(keyText(queued).isEmpty());

    EXPECT_FALSE(model()->fixedRows().isEmpty());
    EXPECT_TRUE(labelMappingFile()->text().contains(QStringLiteral("en_US.kbd.cfg")));
    EXPECT_EQ(m_pFilter->isEnabled(), checkBoxEnabled()->isChecked());
    EXPECT_FALSE(m_pPage->hasUnappliedChanges());
}

TEST_F(DlgPrefKeyboardTest, QueuedRowFollowsTheListName) {
    QueuedList::setName(config(), QueuedList::Name::Requests);
    m_pPage->slotUpdate();
    EXPECT_QSTRING_EQ(QueuedList::addToMenuText(QueuedList::Name::Requests),
            model()->row(rowOf(kAddToQueued)).actionName);
}

TEST_F(DlgPrefKeyboardTest, SetKeyByKeyPressThenApplyWritesCustomAndReloads) {
    const int queued = rowOf(kAddToQueued);
    ASSERT_GE(queued, 0);
    setKeyByKeyPress(queued, Qt::Key_Q, Qt::ShiftModifier);
    EXPECT_EQ(QKeySequence(QStringLiteral("Shift+Q")), model()->row(queued).keys);
    EXPECT_TRUE(m_pPage->hasUnappliedChanges());
    EXPECT_FALSE(QFile::exists(customPath()));

    QSignalSpy reloaded(m_pFilter.get(), &KeyboardEventFilter::keyboardConfigReloaded);
    m_pPage->slotApply();
    EXPECT_GE(reloaded.count(), 1);
    ASSERT_TRUE(QFile::exists(customPath()));

    // The full mapping: the changed row and the shipped rows.
    KeyboardMappingFile written;
    ASSERT_TRUE(KeyboardMappingFile::read(customPath(), &written));
    EXPECT_EQ(QKeySequence(QStringLiteral("Shift+Q")), written.key(kAddToQueued));
    EXPECT_EQ(QKeySequence(QStringLiteral("d")), written.key(kPlay1));
    EXPECT_EQ(shippedEnUs().keys(), written.keys());

    // The filter uses the new key.
    EXPECT_TRUE(m_pFilter->getKeyboardConfig()
                        ->transpose()
                        .values(ConfigValueKbd(QKeySequence(QStringLiteral("Shift+Q"))))
                        .contains(kAddToQueued));
    EXPECT_FALSE(m_pPage->hasUnappliedChanges());
    EXPECT_TRUE(labelMappingFile()->text().contains(QStringLiteral("Custom.kbd.cfg")));
}

TEST_F(DlgPrefKeyboardTest, ClearAndResetRowButtons) {
    const int play = rowOf(kPlay1);
    selectRow(play);
    QTest::mouseClick(button("pushButtonClearKey"), Qt::LeftButton);
    EXPECT_TRUE(model()->row(play).keys.isEmpty());
    EXPECT_TRUE(m_pPage->hasUnappliedChanges());
    QTest::mouseClick(button("pushButtonResetKey"), Qt::LeftButton);
    EXPECT_EQ(QKeySequence(QStringLiteral("d")), model()->row(play).keys);
}

TEST_F(DlgPrefKeyboardTest, ClashIsShownNotMoved) {
    const int play = rowOf(kPlay1);
    const int cue = rowOf(kCue1);
    EXPECT_TRUE(labelClashes()->text().isEmpty());
    setKeyByKeyPress(play, Qt::Key_F, Qt::NoModifier);
    EXPECT_TRUE(model()->row(play).clash);
    EXPECT_TRUE(model()->row(cue).clash);
    EXPECT_EQ(QKeySequence(QStringLiteral("f")), model()->row(cue).keys);
    EXPECT_TRUE(labelClashes()->text().contains(QStringLiteral("1")));
    // The tooltip of the key names the other row.
    EXPECT_FALSE(model()->data(model()->index(play, KeyboardPageModel::kKeyColumn),
                                Qt::ToolTipRole)
                         .toString()
                         .isEmpty());
}

TEST_F(DlgPrefKeyboardTest, FixedRowCannotBeChanged) {
    const QList<int> fixed = model()->fixedRows();
    ASSERT_FALSE(fixed.isEmpty());
    const int row = fixed.first();
    const QKeySequence before = model()->row(row).keys;
    selectRow(row);
    EXPECT_FALSE(button("pushButtonSetKey")->isEnabled());
    EXPECT_FALSE(button("pushButtonClearKey")->isEnabled());
    EXPECT_FALSE(button("pushButtonResetKey")->isEnabled());
    QTest::keyClick(m_pPage->keyCapture(), Qt::Key_X);
    EXPECT_EQ(before, model()->row(row).keys);
    EXPECT_FALSE(m_pPage->hasUnappliedChanges());

    // A normal row enables the buttons again.
    selectRow(rowOf(kPlay1));
    EXPECT_TRUE(button("pushButtonSetKey")->isEnabled());
}

TEST_F(DlgPrefKeyboardTest, ResetAllThenApplyRemovesCustom) {
    setKeyByKeyPress(rowOf(kAddToQueued), Qt::Key_Q, Qt::ShiftModifier);
    m_pPage->slotApply();
    ASSERT_TRUE(QFile::exists(customPath()));

    QTest::mouseClick(button("pushButtonResetAll"), Qt::LeftButton);
    EXPECT_TRUE(model()->isShipped());
    EXPECT_TRUE(m_pPage->hasUnappliedChanges());
    QSignalSpy reloaded(m_pFilter.get(), &KeyboardEventFilter::keyboardConfigReloaded);
    m_pPage->slotApply();
    EXPECT_FALSE(QFile::exists(customPath()));
    EXPECT_GE(reloaded.count(), 1);
    EXPECT_FALSE(m_pFilter->getKeyboardConfig()
                         ->transpose()
                         .values(ConfigValueKbd(QKeySequence(QStringLiteral("Shift+Q"))))
                         .contains(kAddToQueued));
    EXPECT_TRUE(labelMappingFile()->text().contains(QStringLiteral("en_US.kbd.cfg")));
}

TEST_F(DlgPrefKeyboardTest, RestoreDefaultsResetsEveryRowAndTheSwitch) {
    checkBoxEnabled()->setChecked(false);
    selectRow(rowOf(kPlay1));
    QTest::mouseClick(button("pushButtonClearKey"), Qt::LeftButton);
    m_pPage->slotResetToDefaults();
    EXPECT_TRUE(model()->isShipped());
    EXPECT_TRUE(checkBoxEnabled()->isChecked());
}

TEST_F(DlgPrefKeyboardTest, EnabledSwitchSetsTheFilterOnApply) {
    ASSERT_TRUE(m_pFilter->isEnabled());
    checkBoxEnabled()->setChecked(false);
    EXPECT_TRUE(m_pPage->hasUnappliedChanges());
    m_pPage->slotApply();
    EXPECT_FALSE(m_pFilter->isEnabled());
    EXPECT_FALSE(config()->getValue(kEnabled, true));
    // Only the switch changed: no mapping file is written.
    EXPECT_FALSE(QFile::exists(customPath()));
}

TEST_F(DlgPrefKeyboardTest, CancelDropsTheChanges) {
    const int play = rowOf(kPlay1);
    setKeyByKeyPress(play, Qt::Key_P, Qt::ControlModifier);
    ASSERT_TRUE(m_pPage->hasUnappliedChanges());
    m_pPage->slotCancel();
    EXPECT_FALSE(m_pPage->hasUnappliedChanges());
    EXPECT_EQ(QKeySequence(QStringLiteral("d")), model()->row(rowOf(kPlay1)).keys);
    EXPECT_FALSE(QFile::exists(customPath()));
}

TEST_F(DlgPrefKeyboardTest, HelpAndControllerNoteAreShown) {
    QLabel* pHelp = child<QLabel>("labelHelp");
    ASSERT_NE(nullptr, pHelp);
    EXPECT_TRUE(pHelp->text().contains(QStringLiteral("Set key")));
    EXPECT_TRUE(pHelp->text().contains(QStringLiteral("Esc")));
    EXPECT_TRUE(pHelp->text().contains(QStringLiteral("Clear")));
    EXPECT_TRUE(pHelp->text().contains(QStringLiteral("Reset to default")));
    QLabel* pControllers = child<QLabel>("labelControllers");
    ASSERT_NE(nullptr, pControllers);
    EXPECT_TRUE(pControllers->text().contains(QStringLiteral("Preferences > Controllers")));
    QLineEdit* pFilter = child<QLineEdit>("lineEditFilter");
    ASSERT_NE(nullptr, pFilter);
    EXPECT_FALSE(pFilter->placeholderText().isEmpty());
}

TEST_F(DlgPrefKeyboardTest, ClashShowsTheHintUnderTheTable) {
    EXPECT_TRUE(labelClashes()->text().isEmpty());
    // Play of deck 1 gets "f", the key of cue.
    setKeyByKeyPress(rowOf(kPlay1), Qt::Key_F, Qt::NoModifier);
    const QString hint = labelClashes()->text();
    EXPECT_TRUE(hint.contains(QStringLiteral("1 key"))) << hint.toStdString();
    EXPECT_TRUE(hint.contains(QStringLiteral("all its actions"))) << hint.toStdString();
    EXPECT_TRUE(hint.contains(QStringLiteral("menu"))) << hint.toStdString();
    EXPECT_TRUE(hint.contains(QStringLiteral("Two menu items with the same key do nothing.")))
            << hint.toStdString();
    // Both rows are tinted in the table.
    for (const ConfigKey& key : {kPlay1, kCue1}) {
        EXPECT_TRUE(model()->data(model()->index(rowOf(key), KeyboardPageModel::kKeyColumn),
                                   Qt::BackgroundRole)
                            .isValid());
    }
}

// The truth behind the hint: Qt finds two menu actions with the same key
// ambiguous and starts neither. One action alone does start (the control).
TEST_F(DlgPrefKeyboardTest, TwoMenuActionsWithTheSameKeyStartNeither) {
    QWidget window;
    QAction first(QStringLiteral("First"), &window);
    QAction second(QStringLiteral("Second"), &window);
    for (QAction* pAction : {&first, &second}) {
        pAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
        pAction->setShortcutContext(Qt::ApplicationShortcut);
    }
    QSignalSpy firstTriggered(&first, &QAction::triggered);
    QSignalSpy secondTriggered(&second, &QAction::triggered);
    window.addAction(&first);
    window.show();
    window.activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&window));
    QTest::keyClick(&window, Qt::Key_K, Qt::ControlModifier);
    ASSERT_EQ(1, firstTriggered.count()) << "one action alone must start";

    window.addAction(&second);
    QTest::keyClick(&window, Qt::Key_K, Qt::ControlModifier);
    EXPECT_EQ(1, firstTriggered.count());
    EXPECT_EQ(0, secondTriggered.count());
}

TEST_F(DlgPrefKeyboardTest, SearchBoxHidesTheRowsThatDoNotMatch) {
    QLineEdit* pFilter = child<QLineEdit>("lineEditFilter");
    ASSERT_NE(nullptr, pFilter);
    const int queued = rowOf(kAddToQueued);
    const int play = rowOf(kPlay1);
    const QString queuedName = model()->row(queued).actionName;
    QTest::keyClicks(pFilter, queuedName);
    EXPECT_FALSE(tableKeys()->isRowHidden(queued));
    EXPECT_TRUE(tableKeys()->isRowHidden(play));
    // The filter stays when the page reads the mapping again.
    m_pPage->slotUpdate();
    EXPECT_QSTRING_EQ(queuedName, pFilter->text());
    EXPECT_FALSE(tableKeys()->isRowHidden(queued));
    EXPECT_TRUE(tableKeys()->isRowHidden(play));
    // A key text finds the row with that key.
    pFilter->setText(QStringLiteral("D"));
    EXPECT_FALSE(tableKeys()->isRowHidden(play));
    // An empty box shows every row.
    pFilter->clear();
    for (int row = 0; row < model()->rowCount(); ++row) {
        EXPECT_FALSE(tableKeys()->isRowHidden(row)) << row;
    }
}

TEST_F(DlgPrefKeyboardTest, ApplyKeepsTheSelectedRowSelected) {
    setKeyByKeyPress(rowOf(kAddToQueued), Qt::Key_Q, Qt::ControlModifier | Qt::ShiftModifier);
    m_pPage->slotApply();
    ASSERT_TRUE(QFile::exists(customPath()));
    // The rows may move (the table keeps its order), but the same action is
    // still the selected row, so the buttons act on it.
    const QModelIndexList selected = tableKeys()->selectionModel()->selectedRows();
    ASSERT_EQ(1, selected.size());
    EXPECT_EQ(rowOf(kAddToQueued), selected.first().row());
    EXPECT_EQ(rowOf(kAddToQueued), tableKeys()->currentIndex().row());
    EXPECT_TRUE(button("pushButtonClearKey")->isEnabled());
}

TEST_F(DlgPrefKeyboardTest, SearchRunsAgainAfterAKeyChange) {
    QLineEdit* pFilter = child<QLineEdit>("lineEditFilter");
    ASSERT_NE(nullptr, pFilter);
    const int queued = rowOf(kAddToQueued);
    const int play = rowOf(kPlay1);
    // Search for a key that no row has yet.
    pFilter->setText(QStringLiteral("Ctrl+Shift+F12"));
    ASSERT_TRUE(tableKeys()->isRowHidden(queued));
    ASSERT_TRUE(tableKeys()->isRowHidden(play));
    // The row gets the key: the search shows it.
    ASSERT_TRUE(model()->setKey(queued, QKeySequence(QStringLiteral("Ctrl+Shift+F12"))));
    EXPECT_FALSE(tableKeys()->isRowHidden(queued));
    // Clear: the row no longer matches.
    ASSERT_TRUE(model()->clearKey(queued));
    EXPECT_TRUE(tableKeys()->isRowHidden(queued));
    // Reset of a row and of every row run the search too.
    pFilter->setText(QStringLiteral("Ctrl+Shift+F12"));
    ASSERT_TRUE(model()->setKey(play, QKeySequence(QStringLiteral("Ctrl+Shift+F12"))));
    ASSERT_FALSE(tableKeys()->isRowHidden(play));
    ASSERT_TRUE(model()->resetKey(play));
    EXPECT_TRUE(tableKeys()->isRowHidden(play));
    ASSERT_TRUE(model()->setKey(play, QKeySequence(QStringLiteral("Ctrl+Shift+F12"))));
    ASSERT_FALSE(tableKeys()->isRowHidden(play));
    model()->resetAll();
    EXPECT_TRUE(tableKeys()->isRowHidden(play));
}

TEST_F(DlgPrefKeyboardTest, ReadsTheMappingFileAgainWhenItChangesOnDisk) {
    const int play = rowOf(kPlay1);
    ASSERT_EQ(QKeySequence(QStringLiteral("d")), model()->row(play).keys);
    // An editor writes Custom.kbd.cfg while the page is open.
    KeyboardMappingFile custom = shippedEnUs();
    custom.setKey(kPlay1, QKeySequence(QStringLiteral("p")));
    ASSERT_TRUE(custom.write(customPath()));
    EXPECT_TRUE(waitUntil([this]() {
        return playKeys() == QKeySequence(QStringLiteral("p"));
    }));
    EXPECT_TRUE(labelMappingFile()->text().contains(QStringLiteral("Custom.kbd.cfg")));
    EXPECT_FALSE(m_pPage->hasUnappliedChanges());

    // The file changes again: the page follows the new text too.
    custom.setKey(kPlay1, QKeySequence(QStringLiteral("o")));
    ASSERT_TRUE(custom.write(customPath()));
    EXPECT_TRUE(waitUntil([this]() {
        return playKeys() == QKeySequence(QStringLiteral("o"));
    }));

    // The file is removed: the page shows the shipped mapping.
    ASSERT_TRUE(QFile::remove(customPath()));
    EXPECT_TRUE(waitUntil([this]() {
        return playKeys() == QKeySequence(QStringLiteral("d"));
    }));
}

TEST_F(DlgPrefKeyboardTest, ChangeOnDiskKeepsTheUnappliedEdits) {
    setKeyByKeyPress(rowOf(kCue1), Qt::Key_C, Qt::ControlModifier);
    ASSERT_TRUE(m_pPage->hasUnappliedChanges());
    KeyboardMappingFile custom = shippedEnUs();
    custom.setKey(kPlay1, QKeySequence(QStringLiteral("p")));
    ASSERT_TRUE(custom.write(customPath()));
    // The page tells the DJ and keeps the edit.
    EXPECT_TRUE(waitUntil([this]() {
        return labelMappingFile()->text().contains(QStringLiteral("changed"));
    }));
    EXPECT_EQ(QKeySequence(QStringLiteral("Ctrl+C")), model()->row(rowOf(kCue1)).keys);
    EXPECT_TRUE(m_pPage->hasUnappliedChanges());
}

} // namespace

// End of AI-generated text.
