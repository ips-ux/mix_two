// AI-generated (Claude Code). Start of AI-generated text.
#include "preferences/dialog/padfxpreferences.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <cmath>

#include "control/controlobject.h"
#include "effects/backends/builtin/beatfxcommon.h"
#include "moc_padfxpreferences.cpp"

namespace {
const QString kReleaseFx = QStringLiteral("[ReleaseFX]");

int getInt(const QString& group, const QString& item) {
    return static_cast<int>(std::lround(ControlObject::get(ConfigKey(group, item))));
}
void setValue(const QString& group, const QString& item, double value) {
    ControlObject::set(ConfigKey(group, item), value);
}

// The text of a beat value: 1/16 ... 1 ... 64.
QString beatText(double beats) {
    if (beats >= 1) {
        return QString::number(static_cast<int>(std::lround(beats)));
    }
    return QStringLiteral("1/%1").arg(static_cast<int>(std::lround(1.0 / beats)));
}
} // namespace

ReleaseFxPrefGroup::ReleaseFxPrefGroup(QWidget* pParent)
        : QGroupBox(tr("Release FX"), pParent),
          m_pType(new QComboBox(this)),
          m_pBeat(new QComboBox(this)),
          m_pApplyOnCfx(new QCheckBox(tr("Apply RELEASE FX on CFX"), this)) {
    setObjectName(QStringLiteral("releaseFxGroup"));
    m_pType->setObjectName(QStringLiteral("releaseFxType"));
    m_pBeat->setObjectName(QStringLiteral("releaseFxBeat"));
    m_pApplyOnCfx->setObjectName(QStringLiteral("releaseFxApplyOnCfx"));
    // The order of the saved type: 0 ECHO, 1 VINYL BRAKE, 2 BACKSPIN.
    m_pType->addItems({QStringLiteral("ECHO"),
            QStringLiteral("VINYL BRAKE"),
            QStringLiteral("BACKSPIN")});
    for (const double beats : beatfx::kBeatFractions) {
        m_pBeat->addItem(beatText(beats));
    }
    auto* pLayout = new QFormLayout(this);
    pLayout->addRow(tr("Type"), m_pType);
    pLayout->addRow(tr("Beat"), m_pBeat);
    pLayout->addRow(QString(), m_pApplyOnCfx);
}

void ReleaseFxPrefGroup::update() {
    m_pType->setCurrentIndex(std::clamp(getInt(kReleaseFx, QStringLiteral("type")), 0, 2));
    m_pBeat->setCurrentIndex(std::clamp(getInt(kReleaseFx, QStringLiteral("beat")),
            0,
            static_cast<int>(beatfx::kBeatFractions.size()) - 1));
    m_pApplyOnCfx->setChecked(getInt(kReleaseFx, QStringLiteral("apply_on_cfx")) > 0);
}

void ReleaseFxPrefGroup::apply() {
    setValue(kReleaseFx, QStringLiteral("type"), m_pType->currentIndex());
    setValue(kReleaseFx, QStringLiteral("beat"), m_pBeat->currentIndex());
    setValue(kReleaseFx, QStringLiteral("apply_on_cfx"), m_pApplyOnCfx->isChecked() ? 1 : 0);
}

void ReleaseFxPrefGroup::resetToDefaults() {
    m_pType->setCurrentIndex(0);
    m_pBeat->setCurrentIndex(beatfx::kDefaultBeatIndex);
    m_pApplyOnCfx->setChecked(false);
}
// End of AI-generated text.
