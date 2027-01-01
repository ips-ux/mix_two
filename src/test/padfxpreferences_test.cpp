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

} // namespace
// End of AI-generated text.
