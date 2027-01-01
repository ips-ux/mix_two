// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>

#include <QCheckBox>
#include <QComboBox>
#include <QSpinBox>
#include <QWidget>
#include <memory>

#include "control/controlobject.h"
#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/padfx/padfxmanager.h"
#include "effects/padfx/padfxtable.h"
#include "preferences/dialog/padfxpreferences.h"
#include "test/mixxxtest.h"

namespace {

const QString kReleaseFx = QStringLiteral("[ReleaseFX]");

double get(const QString& group, const QString& item) {
    return ControlObject::get(ConfigKey(group, item));
}
void set(const QString& group, const QString& item, double value) {
    ControlObject::set(ConfigKey(group, item), value);
}

template<class T>
T* child(QWidget* pParent, const QString& name) {
    T* pChild = pParent->findChild<T*>(name);
    EXPECT_TRUE(pChild) << name.toStdString();
    return pChild;
}

// Labels only: no widget has a tool tip, a status tip or a help text.
void expectLabelsOnly(QWidget* pParent) {
    for (QWidget* pWidget : pParent->findChildren<QWidget*>()) {
        EXPECT_TRUE(pWidget->toolTip().isEmpty()) << pWidget->objectName().toStdString();
        EXPECT_TRUE(pWidget->statusTip().isEmpty()) << pWidget->objectName().toStdString();
        EXPECT_TRUE(pWidget->whatsThis().isEmpty()) << pWidget->objectName().toStdString();
    }
}

class PadFxPreferencesTest : public MixxxTest {
  protected:
    void SetUp() override {
        m_pManager = std::make_unique<PadFxManager>([]() {});
        m_pParent = std::make_unique<QWidget>();
    }
    void TearDown() override {
        m_pParent.reset();
        m_pManager.reset();
    }
    std::unique_ptr<PadFxManager> m_pManager;
    std::unique_ptr<QWidget> m_pParent;
};

TEST_F(PadFxPreferencesTest, ReleaseFxShowsTheSavedValues) {
    set(kReleaseFx, QStringLiteral("type"), 2);
    set(kReleaseFx, QStringLiteral("beat"), 6);
    set(kReleaseFx, QStringLiteral("apply_on_cfx"), 1);
    auto* pGroup = new ReleaseFxPrefGroup(m_pParent.get());
    pGroup->update();
    EXPECT_EQ(QStringLiteral("BACKSPIN"),
            child<QComboBox>(pGroup, QStringLiteral("releaseFxType"))->currentText());
    EXPECT_EQ(QStringLiteral("4"),
            child<QComboBox>(pGroup, QStringLiteral("releaseFxBeat"))->currentText());
    EXPECT_TRUE(child<QCheckBox>(pGroup, QStringLiteral("releaseFxApplyOnCfx"))->isChecked());
    expectLabelsOnly(pGroup);
}

TEST_F(PadFxPreferencesTest, ReleaseFxApplySavesAndCancelRestores) {
    auto* pGroup = new ReleaseFxPrefGroup(m_pParent.get());
    pGroup->update();
    child<QComboBox>(pGroup, QStringLiteral("releaseFxType"))->setCurrentIndex(1);
    child<QComboBox>(pGroup, QStringLiteral("releaseFxBeat"))->setCurrentIndex(0);
    child<QCheckBox>(pGroup, QStringLiteral("releaseFxApplyOnCfx"))->setChecked(true);
    // Nothing is saved before apply().
    EXPECT_EQ(0.0, get(kReleaseFx, QStringLiteral("type")));
    pGroup->update(); // Cancel
    EXPECT_EQ(0, child<QComboBox>(pGroup, QStringLiteral("releaseFxType"))->currentIndex());
    child<QComboBox>(pGroup, QStringLiteral("releaseFxType"))->setCurrentIndex(1);
    child<QComboBox>(pGroup, QStringLiteral("releaseFxBeat"))->setCurrentIndex(0);
    child<QCheckBox>(pGroup, QStringLiteral("releaseFxApplyOnCfx"))->setChecked(true);
    pGroup->apply();
    EXPECT_EQ(1.0, get(kReleaseFx, QStringLiteral("type")));
    EXPECT_EQ(0.0, get(kReleaseFx, QStringLiteral("beat")));
    EXPECT_EQ(1.0, get(kReleaseFx, QStringLiteral("apply_on_cfx")));
}

TEST_F(PadFxPreferencesTest, ReleaseFxResetToDefaults) {
    set(kReleaseFx, QStringLiteral("type"), 1);
    set(kReleaseFx, QStringLiteral("beat"), 0);
    set(kReleaseFx, QStringLiteral("apply_on_cfx"), 1);
    auto* pGroup = new ReleaseFxPrefGroup(m_pParent.get());
    pGroup->update();
    pGroup->resetToDefaults();
    pGroup->apply();
    EXPECT_EQ(0.0, get(kReleaseFx, QStringLiteral("type")));
    EXPECT_EQ(static_cast<double>(beatfx::kDefaultBeatIndex),
            get(kReleaseFx, QStringLiteral("beat")));
    EXPECT_EQ(0.0, get(kReleaseFx, QStringLiteral("apply_on_cfx")));
}

// AI-generated (Claude Code). Start of AI-generated text.
namespace {
const QString kPadFx = QStringLiteral("[PadFX]");

QString itemName(int bank, int pad, const QString& what) {
    return QStringLiteral("padFx_b%1_p%2_%3").arg(bank).arg(pad).arg(what);
}
} // namespace

class PadFxTableEditorTest : public PadFxPreferencesTest {
  protected:
    PadFxTableEditor* makeEditor() {
        auto* pEditor = new PadFxTableEditor(m_pParent.get());
        pEditor->update();
        return pEditor;
    }
    template<class T>
    T* item(PadFxTableEditor* pEditor, int bank, int pad, const QString& what) {
        return child<T>(pEditor, itemName(bank, pad, what));
    }
};

TEST_F(PadFxTableEditorTest, ShowsTheSavedTable) {
    set(kPadFx, QStringLiteral("bank2_pad3_type"), padfx::kFlanger);
    set(kPadFx, QStringLiteral("bank2_pad3_beat"), 10);
    set(kPadFx, QStringLiteral("bank2_pad3_level"), 0.5);
    auto* pEditor = makeEditor();
    EXPECT_EQ(QStringLiteral("FLANGER"),
            item<QComboBox>(pEditor, 2, 3, QStringLiteral("type"))->currentText());
    EXPECT_EQ(QStringLiteral("64"),
            item<QComboBox>(pEditor, 2, 3, QStringLiteral("beat"))->currentText());
    EXPECT_EQ(50, item<QSpinBox>(pEditor, 2, 3, QStringLiteral("level"))->value());
    // The default table: bank 1, pad 8 is ROLL 8 beats.
    EXPECT_EQ(QStringLiteral("ROLL"),
            item<QComboBox>(pEditor, 1, 8, QStringLiteral("type"))->currentText());
    EXPECT_EQ(QStringLiteral("8"),
            item<QComboBox>(pEditor, 1, 8, QStringLiteral("beat"))->currentText());
    expectLabelsOnly(pEditor);
}

// A type change disables what the type does not use; nothing is hidden
// and no size changes, so the layout does not shift.
TEST_F(PadFxTableEditorTest, ATypeChangeDisablesAndDoesNotShift) {
    auto* pEditor = makeEditor();
    auto* pType = item<QComboBox>(pEditor, 1, 1, QStringLiteral("type"));
    auto* pBeat = item<QComboBox>(pEditor, 1, 1, QStringLiteral("beat"));
    auto* pLevel = item<QSpinBox>(pEditor, 1, 1, QStringLiteral("level"));
    auto* pHold = item<QCheckBox>(pEditor, 1, 1, QStringLiteral("hold"));
    const QSize beatSize = pBeat->sizeHint();
    const QSize typeSize = pType->sizeHint();
    const auto model = [pBeat](int row) {
        return pBeat->model()->flags(pBeat->model()->index(row, 0)) & Qt::ItemIsEnabled;
    };
    struct Case {
        int type;
        bool beat;
        bool wide;
        bool level;
        bool hold;
    };
    const Case cases[] = {
            {padfx::kRoll, true, false, true, false},
            {padfx::kFlanger, true, true, true, false},
            {padfx::kHpf, false, false, true, false},
            {padfx::kReleaseBackspin, true, false, false, true},
            {padfx::kNone, false, false, false, false},
    };
    for (const Case& c : cases) {
        SCOPED_TRACE(c.type);
        pType->setCurrentIndex(c.type);
        EXPECT_EQ(c.beat, pBeat->isEnabled());
        EXPECT_EQ(c.wide, static_cast<bool>(model(10)));
        EXPECT_TRUE(model(8));
        EXPECT_EQ(c.level, pLevel->isEnabled());
        EXPECT_EQ(c.hold, pHold->isEnabled());
        for (QWidget* pWidget : {static_cast<QWidget*>(pType), static_cast<QWidget*>(pBeat),
                     static_cast<QWidget*>(pLevel), static_cast<QWidget*>(pHold)}) {
            EXPECT_FALSE(pWidget->isHidden());
        }
        EXPECT_EQ(beatSize, pBeat->sizeHint());
        EXPECT_EQ(typeSize, pType->sizeHint());
    }
    // A wide beat does not stay on a type without it.
    pType->setCurrentIndex(padfx::kFlanger);
    pBeat->setCurrentIndex(10);
    pType->setCurrentIndex(padfx::kEcho);
    EXPECT_EQ(8, pBeat->currentIndex());
}

TEST_F(PadFxTableEditorTest, ApplySavesCancelRestoresResetShowsDefaults) {
    auto* pEditor = makeEditor();
    item<QComboBox>(pEditor, 2, 16, QStringLiteral("type"))
            ->setCurrentIndex(padfx::kReleaseVinylBrake);
    item<QComboBox>(pEditor, 2, 16, QStringLiteral("beat"))->setCurrentIndex(6);
    item<QSpinBox>(pEditor, 2, 16, QStringLiteral("level"))->setValue(30);
    item<QCheckBox>(pEditor, 2, 16, QStringLiteral("hold"))->setChecked(true);
    EXPECT_EQ(static_cast<double>(padfx::kReleaseEcho),
            get(kPadFx, QStringLiteral("bank2_pad16_type"))); // not saved yet
    pEditor->update(); // Cancel
    EXPECT_EQ(padfx::kReleaseEcho,
            item<QComboBox>(pEditor, 2, 16, QStringLiteral("type"))->currentIndex());
    item<QComboBox>(pEditor, 2, 16, QStringLiteral("type"))
            ->setCurrentIndex(padfx::kReleaseVinylBrake);
    item<QComboBox>(pEditor, 2, 16, QStringLiteral("beat"))->setCurrentIndex(6);
    item<QSpinBox>(pEditor, 2, 16, QStringLiteral("level"))->setValue(30);
    item<QCheckBox>(pEditor, 2, 16, QStringLiteral("hold"))->setChecked(true);
    pEditor->apply();
    EXPECT_EQ(static_cast<double>(padfx::kReleaseVinylBrake),
            get(kPadFx, QStringLiteral("bank2_pad16_type")));
    EXPECT_EQ(6.0, get(kPadFx, QStringLiteral("bank2_pad16_beat")));
    EXPECT_NEAR(0.3, get(kPadFx, QStringLiteral("bank2_pad16_level")), 1e-9);
    EXPECT_EQ(1.0, get(kPadFx, QStringLiteral("bank2_pad16_hold")));
    pEditor->resetToDefaults();
    pEditor->apply();
    const auto& defaults = padfx::defaultTable();
    for (int p = 0; p < padfx::kNumPresets; ++p) {
        const auto value = [p](const char* what) {
            return get(kPadFx, padfx::tableItem(p, QString::fromLatin1(what)));
        };
        EXPECT_EQ(static_cast<double>(defaults[p].type), value("type"));
        EXPECT_EQ(static_cast<double>(defaults[p].beat), value("beat"));
        EXPECT_NEAR(defaults[p].level, value("level"), 1e-9);
        EXPECT_EQ(0.0, value("hold"));
    }
}

} // namespace
// End of AI-generated text.
