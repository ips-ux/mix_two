// AI-generated (Claude Code). Start of AI-generated text.
// Real-widget tests of Preferences > Keyboard: the table shows the rows, a key
// is set by a key press in the capture box, rows are cleared and reset, clashes
// are shown, and Apply writes Custom.kbd.cfg and makes the keyboard event
// filter read it again.

#include "preferences/dialog/dlgprefkeyboard.h"

#include <gtest/gtest.h>

#include <QDir>
#include <QCheckBox>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QTableView>
#include <QLocale>
#include <QSignalSpy>
#include <QTest>
#include <QWidget>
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

} // namespace

// End of AI-generated text.
