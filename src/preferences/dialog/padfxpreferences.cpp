// AI-generated (Claude Code). Start of AI-generated text.
#include "preferences/dialog/padfxpreferences.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QTabWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "control/controlobject.h"
#include "effects/backends/builtin/beatfxcommon.h"
#include "effects/padfx/padfxtable.h"
#include "moc_padfxpreferences.cpp"

namespace {
const QString kReleaseFx = QStringLiteral("[ReleaseFX]");
const QString kPadFx = QStringLiteral("[PadFX]");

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

namespace {
// The names of the PAD FX types, in the order of padfx::Type.
const QStringList& typeNames() {
    static const QStringList kNames = {QStringLiteral("NONE"),
            QStringLiteral("ROLL"),
            QStringLiteral("SLIP ROLL"),
            QStringLiteral("ECHO"),
            QStringLiteral("PING PONG"),
            QStringLiteral("SPIRAL"),
            QStringLiteral("REVERB"),
            QStringLiteral("TRANS"),
            QStringLiteral("FLANGER"),
            QStringLiteral("PHASER"),
            QStringLiteral("HPF"),
            QStringLiteral("LPF"),
            QStringLiteral("NOISE"),
            QStringLiteral("RELEASE FX ECHO"),
            QStringLiteral("RELEASE FX VINYL BRAKE"),
            QStringLiteral("RELEASE FX BACKSPIN")};
    return kNames;
}

// The number of beat steps of a type: 11 (1/16 to 64) for FLANGER and
// PHASER, none for the types without a beat, else 9 (1/16 to 16).
int beatSteps(int type) {
    if (type == padfx::kFlanger || type == padfx::kPhaser) {
        return static_cast<int>(beatfx::kWideBeatFractions.size());
    }
    if (type == padfx::kNone || type == padfx::kHpf || type == padfx::kLpf ||
            type == padfx::kNoise) {
        return 0;
    }
    return static_cast<int>(beatfx::kBeatFractions.size());
}

double tableValue(int preset, const QString& what) {
    return ControlObject::get(ConfigKey(kPadFx, padfx::tableItem(preset, what)));
}
void setTableValue(int preset, const QString& what, double value) {
    ControlObject::set(ConfigKey(kPadFx, padfx::tableItem(preset, what)), value);
}
} // namespace

PadFxTableEditor::PadFxTableEditor(QWidget* pParent)
        : QGroupBox(tr("Pad FX"), pParent) {
    setObjectName(QStringLiteral("padFxGroup"));
    auto* pBanks = new QTabWidget(this);
    pBanks->setObjectName(QStringLiteral("padFxBanks"));
    for (int bank = 1; bank <= padfx::kNumBanks; ++bank) {
        auto* pPage = new QWidget(pBanks);
        auto* pGrid = new QGridLayout(pPage);
        const QStringList headers = {
                tr("Pad"), tr("Effect"), tr("Beat"), tr("Level"), tr("Hold")};
        for (int column = 0; column < headers.size(); ++column) {
            pGrid->addWidget(new QLabel(headers[column], pPage), 0, column);
        }
        for (int pad = 1; pad <= padfx::kPresetsPerBank; ++pad) {
            const int preset = (bank - 1) * padfx::kPresetsPerBank + (pad - 1);
            const auto name = [bank, pad](const char* what) {
                return QStringLiteral("padFx_b%1_p%2_%3")
                        .arg(QString::number(bank), QString::number(pad), QLatin1String(what));
            };
            Row row;
            row.pType = new QComboBox(pPage);
            row.pType->setObjectName(name("type"));
            row.pType->addItems(typeNames());
            row.pBeat = new QComboBox(pPage);
            row.pBeat->setObjectName(name("beat"));
            // All 11 steps always: a type with fewer steps disables the
            // others, so the size does not change.
            for (const double beats : beatfx::kWideBeatFractions) {
                row.pBeat->addItem(beatText(beats));
            }
            row.pLevel = new QSpinBox(pPage);
            row.pLevel->setObjectName(name("level"));
            row.pLevel->setRange(0, 100);
            row.pLevel->setSuffix(QStringLiteral(" %"));
            row.pHold = new QCheckBox(pPage);
            row.pHold->setObjectName(name("hold"));
            pGrid->addWidget(new QLabel(QString::number(pad), pPage), pad, 0);
            pGrid->addWidget(row.pType, pad, 1);
            pGrid->addWidget(row.pBeat, pad, 2);
            pGrid->addWidget(row.pLevel, pad, 3);
            pGrid->addWidget(row.pHold, pad, 4);
            m_rows.append(row);
            connect(row.pType,
                    QOverload<int>::of(&QComboBox::currentIndexChanged),
                    this,
                    [this, preset]() { typeChanged(preset); });
        }
        pGrid->setColumnStretch(1, 1);
        pBanks->addTab(pPage, tr("Bank %1").arg(bank));
    }
    auto* pLayout = new QVBoxLayout(this);
    pLayout->addWidget(pBanks);
    for (int preset = 0; preset < m_rows.size(); ++preset) {
        typeChanged(preset);
    }
}

void PadFxTableEditor::typeChanged(int preset) {
    const Row& row = m_rows[preset];
    const int type = row.pType->currentIndex();
    const int steps = beatSteps(type);
    auto* pModel = qobject_cast<QStandardItemModel*>(row.pBeat->model());
    for (int i = 0; i < row.pBeat->count(); ++i) {
        // A type without a beat keeps the 9 steps enabled, so they show
        // again when the type gets a beat.
        const bool enabled = i < std::max(steps, static_cast<int>(beatfx::kBeatFractions.size()));
        if (pModel && pModel->item(i)) {
            pModel->item(i)->setEnabled(enabled);
        }
    }
    const int lastStep = std::max(steps, static_cast<int>(beatfx::kBeatFractions.size())) - 1;
    if (row.pBeat->currentIndex() > lastStep) {
        row.pBeat->setCurrentIndex(lastStep);
    }
    row.pBeat->setEnabled(steps > 0);
    // A Release FX has no level.
    row.pLevel->setEnabled(padfx::isEffectType(type));
    row.pHold->setEnabled(padfx::isReleaseType(type));
}

void PadFxTableEditor::update() {
    for (int preset = 0; preset < m_rows.size(); ++preset) {
        const Row& row = m_rows[preset];
        row.pType->setCurrentIndex(std::clamp(
                static_cast<int>(std::lround(tableValue(preset, QStringLiteral("type")))),
                0,
                padfx::kNumTypes - 1));
        row.pBeat->setCurrentIndex(std::clamp(
                static_cast<int>(std::lround(tableValue(preset, QStringLiteral("beat")))),
                0,
                row.pBeat->count() - 1));
        row.pLevel->setValue(static_cast<int>(
                std::lround(100.0 * tableValue(preset, QStringLiteral("level")))));
        row.pHold->setChecked(tableValue(preset, QStringLiteral("hold")) > 0);
        typeChanged(preset);
    }
}

void PadFxTableEditor::apply() {
    for (int preset = 0; preset < m_rows.size(); ++preset) {
        const Row& row = m_rows[preset];
        const int type = row.pType->currentIndex();
        setTableValue(preset, QStringLiteral("type"), type);
        setTableValue(preset, QStringLiteral("beat"), row.pBeat->currentIndex());
        setTableValue(preset, QStringLiteral("level"), row.pLevel->value() / 100.0);
        setTableValue(preset,
                QStringLiteral("hold"),
                padfx::isReleaseType(type) && row.pHold->isChecked() ? 1.0 : 0.0);
    }
}

void PadFxTableEditor::resetToDefaults() {
    const auto& defaults = padfx::defaultTable();
    for (int preset = 0; preset < m_rows.size(); ++preset) {
        const Row& row = m_rows[preset];
        row.pType->setCurrentIndex(defaults[preset].type);
        row.pBeat->setCurrentIndex(defaults[preset].beat);
        row.pLevel->setValue(static_cast<int>(std::lround(100.0 * defaults[preset].level)));
        row.pHold->setChecked(false);
        typeChanged(preset);
    }
}
// End of AI-generated text.
