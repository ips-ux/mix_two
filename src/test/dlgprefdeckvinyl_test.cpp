// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>

#include "control/controlobject.h"
#include "preferences/dialog/dlgprefdeck.h"
#include "test/mockedenginebackendtest.h"

namespace {

/// Mix Two: Preferences > Decks, Vinyl Speed Adjust. One Touch/Brake and
/// one Release/Start time (0 to 5 s) that write all decks
/// ([ChannelN],vinyl_brake_time and vinyl_start_time).
class DlgPrefDeckVinylTest : public MockedEngineBackendTest {
  protected:
    static double get(const QString& group, const char* item) {
        return ControlObject::get(ConfigKey(group, QString::fromLatin1(item)));
    }
    void setAll(const char* item, double value) {
        for (const QString& group : {m_sGroup1, m_sGroup2, m_sGroup3}) {
            ControlObject::set(ConfigKey(group, QString::fromLatin1(item)), value);
        }
    }
};

TEST_F(DlgPrefDeckVinylTest, TheRowsShowTheSavedTimes) {
    setAll("vinyl_brake_time", 1.5);
    setAll("vinyl_start_time", 0.4);
    DlgPrefDeck dlg(nullptr, config());
    dlg.slotUpdate();
    EXPECT_DOUBLE_EQ(1.5, dlg.spinBoxVinylBrakeTime->value());
    EXPECT_DOUBLE_EQ(0.4, dlg.spinBoxVinylStartTime->value());
}

TEST_F(DlgPrefDeckVinylTest, TheRangeIsZeroToFiveSecondsWithLabelsOnly) {
    DlgPrefDeck dlg(nullptr, config());
    for (const QDoubleSpinBox* pBox : {dlg.spinBoxVinylBrakeTime, dlg.spinBoxVinylStartTime}) {
        EXPECT_DOUBLE_EQ(0.0, pBox->minimum());
        EXPECT_DOUBLE_EQ(5.0, pBox->maximum());
        EXPECT_TRUE(pBox->toolTip().isEmpty());
        EXPECT_TRUE(pBox->whatsThis().isEmpty());
        EXPECT_TRUE(pBox->statusTip().isEmpty());
    }
    EXPECT_EQ(QStringLiteral("Touch/Brake"), dlg.labelVinylBrakeTime->text());
    EXPECT_EQ(QStringLiteral("Release/Start"), dlg.labelVinylStartTime->text());
    EXPECT_TRUE(dlg.labelVinylBrakeTime->toolTip().isEmpty());
    EXPECT_TRUE(dlg.labelVinylStartTime->toolTip().isEmpty());
}

TEST_F(DlgPrefDeckVinylTest, ApplyWritesAllDecks) {
    DlgPrefDeck dlg(nullptr, config());
    dlg.slotUpdate();
    dlg.spinBoxVinylBrakeTime->setValue(2.0);
    dlg.spinBoxVinylStartTime->setValue(0.5);
    dlg.slotApply();
    for (const QString& group : {m_sGroup1, m_sGroup2, m_sGroup3}) {
        EXPECT_DOUBLE_EQ(2.0, get(group, "vinyl_brake_time")) << group.toStdString();
        EXPECT_DOUBLE_EQ(0.5, get(group, "vinyl_start_time")) << group.toStdString();
    }
}

TEST_F(DlgPrefDeckVinylTest, ResetToDefaultsIsZero) {
    setAll("vinyl_brake_time", 1.5);
    setAll("vinyl_start_time", 1.5);
    DlgPrefDeck dlg(nullptr, config());
    dlg.slotUpdate();
    dlg.slotResetToDefaults();
    EXPECT_DOUBLE_EQ(0.0, dlg.spinBoxVinylBrakeTime->value());
    EXPECT_DOUBLE_EQ(0.0, dlg.spinBoxVinylStartTime->value());
    // Nothing changes before Apply.
    EXPECT_DOUBLE_EQ(1.5, get(m_sGroup2, "vinyl_brake_time"));
    dlg.slotApply();
    EXPECT_DOUBLE_EQ(0.0, get(m_sGroup2, "vinyl_brake_time"));
    EXPECT_DOUBLE_EQ(0.0, get(m_sGroup3, "vinyl_start_time"));
}

TEST_F(DlgPrefDeckVinylTest, ApplyWithoutAChangeKeepsTheOtherDecks) {
    // Saved per deck (for example by a mapping): Apply of another setting
    // must not overwrite them.
    ControlObject::set(ConfigKey(m_sGroup1, "vinyl_brake_time"), 1.0);
    ControlObject::set(ConfigKey(m_sGroup2, "vinyl_brake_time"), 3.0);
    DlgPrefDeck dlg(nullptr, config());
    dlg.slotUpdate();
    dlg.slotApply();
    EXPECT_DOUBLE_EQ(3.0, get(m_sGroup2, "vinyl_brake_time"));
}

TEST_F(DlgPrefDeckVinylTest, CancelKeepsTheSavedTimes) {
    setAll("vinyl_brake_time", 1.0);
    DlgPrefDeck dlg(nullptr, config());
    dlg.slotUpdate();
    dlg.spinBoxVinylBrakeTime->setValue(4.0);
    dlg.slotUpdate(); // what the dialog does on Cancel
    EXPECT_DOUBLE_EQ(1.0, dlg.spinBoxVinylBrakeTime->value());
    EXPECT_DOUBLE_EQ(1.0, get(m_sGroup1, "vinyl_brake_time"));
}

} // namespace
// End of AI-generated text.
