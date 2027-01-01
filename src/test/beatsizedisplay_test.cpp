// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the on-screen 1/64 beat size: the beat spin box goes down to
// 1/64 and shows it as a fraction, and the control picker names the 1/64
// beat loop controls.

#include <gtest/gtest.h>

#include <QAbstractSpinBox>
#include <memory>

#include "control/controlobject.h"
#include "controllers/controlpickermenu.h"
#include "effects/chains/standardeffectchain.h"
#include "effects/defs.h"
#include "test/mixxxtest.h"
#include "widget/wbeatspinbox.h"

namespace {

const ConfigKey kSizeKey(QStringLiteral("[Test]"), QStringLiteral("beat_size"));

class BeatSizeDisplayTest : public MixxxTest {
  protected:
    void SetUp() override {
        m_pSize = std::make_unique<ControlObject>(kSizeKey);
        m_pSize->set(4.0);
        // As beatloop_size: a set from a widget comes back confirmed.
        ControlObject* pSize = m_pSize.get();
        m_pSize->connectValueChangeRequest(
                &m_receiver,
                [pSize](double value) { pSize->setAndConfirm(value); },
                Qt::DirectConnection);
        m_pSpinBox = std::make_unique<WBeatSpinBox>(nullptr, kSizeKey);
    }

    void TearDown() override {
        m_pSpinBox.reset();
        m_pSize.reset();
    }

    QString textFor(double value) {
        m_pSize->set(value);
        QCoreApplication::processEvents();
        return m_pSpinBox->text();
    }

    QObject m_receiver;
    std::unique_ptr<ControlObject> m_pSize;
    std::unique_ptr<WBeatSpinBox> m_pSpinBox;
};

TEST_F(BeatSizeDisplayTest, MinimumIsSixtyFourth) {
    EXPECT_DOUBLE_EQ(1 / 64.0, m_pSpinBox->minimum());
}

TEST_F(BeatSizeDisplayTest, ShowsSixtyFourths) {
    EXPECT_EQ(QStringLiteral("1/64"), textFor(1 / 64.0));
    EXPECT_DOUBLE_EQ(1 / 64.0, m_pSpinBox->value());
    EXPECT_EQ(QStringLiteral("3/64"), textFor(3 / 64.0));
    EXPECT_EQ(QStringLiteral("1 63/64"), textFor(1 + 63 / 64.0));
}

TEST_F(BeatSizeDisplayTest, KeepsOtherFractions) {
    EXPECT_EQ(QStringLiteral("1/32"), textFor(1 / 32.0));
    EXPECT_EQ(QStringLiteral("1/2"), textFor(0.5));
    EXPECT_EQ(QStringLiteral("2 1/4"), textFor(2.25));
    EXPECT_EQ(QStringLiteral("1/3"), textFor(1 / 3.0));
    EXPECT_EQ(QStringLiteral("4"), textFor(4.0));
}

TEST_F(BeatSizeDisplayTest, StepDownReachesSixtyFourth) {
    textFor(1 / 32.0);
    static_cast<QAbstractSpinBox*>(m_pSpinBox.get())->stepBy(-1);
    QCoreApplication::processEvents();
    EXPECT_DOUBLE_EQ(1 / 64.0, m_pSize->get());
    EXPECT_EQ(QStringLiteral("1/64"), m_pSpinBox->text());
}

TEST_F(BeatSizeDisplayTest, ControlPickerNamesSixtyFourthLoop) {
    // The counts that the control picker reads: one deck, nothing else.
    std::vector<std::unique_ptr<ControlObject>> counts;
    const auto addCount = [&counts](const QString& group, const QString& item, double value) {
        counts.push_back(std::make_unique<ControlObject>(ConfigKey(group, item)));
        counts.back()->set(value);
    };
    addCount(QStringLiteral("[App]"), QStringLiteral("num_decks"), 1);
    for (const char* item :
            {"num_samplers", "num_preview_decks", "num_microphones", "num_auxiliaries"}) {
        addCount(QStringLiteral("[App]"), QString::fromLatin1(item), 0);
    }
    for (int unit = 0; unit < kNumStandardEffectUnits; ++unit) {
        addCount(StandardEffectChain::formatEffectChainGroup(unit),
                QStringLiteral("num_effectslots"),
                0);
    }
    ControlPickerMenu picker(nullptr);
    const QString title = picker.controlTitleForConfigKey(
            ConfigKey(QStringLiteral("[Channel1]"), QStringLiteral("beatloop_0.015625_toggle")));
    EXPECT_TRUE(title.contains(QStringLiteral("1/64"))) << title.toStdString();
}

} // namespace
// End of AI-generated text.
