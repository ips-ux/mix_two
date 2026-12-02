// AI-generated (Claude Code). Start of AI-generated text.
#include "preferences/dialog/dlgprefdecksettings.h"

#include <QComboBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QMessageBox>
#include <QVBoxLayout>

#include "moc_dlgprefdecksettings.cpp"
#include "preferences/dialog/prefsnapshot.h"

using namespace mixxx::rekordbox;

DlgPrefDeckSettings::DlgPrefDeckSettings(QWidget* pParent, UserSettingsPointer pConfig)
        : DlgPreferencePage(pParent),
          m_pConfig(pConfig) {
    setupUi(this);
    // The inputs show the set of the entry in "Settings for": the preferences
    // window asks hasUnappliedChanges() instead of comparing them.
    setProperty(mixxx::preferences::kPrefSnapshotSkipProperty, true);

    // One group per file, in the order of the option table.
    auto* pOptionsLayout = new QVBoxLayout(optionsWidget);
    pOptionsLayout->setContentsMargins(0, 0, 0, 0);
    QHash<int, QFormLayout*> groups;
    for (const DeckSettingsOption& option : deckSettingsOptions()) {
        const int file = static_cast<int>(option.file);
        QFormLayout* pForm = groups.value(file);
        if (!pForm) {
            auto* pGroup = new QGroupBox(deckSettingsGroupName(option.file), optionsWidget);
            pForm = new QFormLayout(pGroup);
            pOptionsLayout->addWidget(pGroup);
            groups.insert(file, pForm);
        }
        auto* pCombo = new QComboBox(optionsWidget);
        for (const DeckSettingsOptionValue& value : option.values) {
            pCombo->addItem(deckSettingsValueTitle(option, value), static_cast<int>(value.code));
        }
        pForm->addRow(deckSettingsOptionTitle(option), pCombo);
        m_combos.insert(QString::fromLatin1(option.key), pCombo);
        connect(pCombo,
                QOverload<int>::of(&QComboBox::currentIndexChanged),
                this,
                [this, option, pCombo](int index) {
                    if (m_refreshing || !m_pModel || index < 0) {
                        return;
                    }
                    m_pModel->setShownOption(
                            option, static_cast<quint8>(pCombo->itemData(index).toInt()));
                });
    }

    connect(entryComboBox,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            &DlgPrefDeckSettings::slotEntryChanged);
    connect(adoptCheckBox, &QCheckBox::toggled, this, &DlgPrefDeckSettings::slotAdoptToggled);
    connect(importButton, &QPushButton::clicked, this, &DlgPrefDeckSettings::slotImport);
    connect(DeckSettingsSticks::instance(),
            &DeckSettingsSticks::sticksChanged,
            this,
            [this] {
                // Keep the changes that are not applied when the page shows.
                if (!m_pModel || !m_pModel->isDirty()) {
                    reload();
                }
            });

    reload();
}

DlgPrefDeckSettings::~DlgPrefDeckSettings() = default;

bool DlgPrefDeckSettings::hasUnappliedChanges() const {
    return m_pModel && m_pModel->isDirty();
}

void DlgPrefDeckSettings::reload() {
    const QString currentRoot = m_pModel ? m_pModel->entryRoot(m_pModel->current()) : QString();
    m_pModel = std::make_unique<DeckSettingsPageModel>(
            m_pConfig, DeckSettingsSticks::instance()->sticks());
    if (!currentRoot.isEmpty()) {
        m_pModel->setCurrent(m_pModel->entryOfStick(currentRoot));
    }
    m_refreshing = true;
    entryComboBox->clear();
    entryComboBox->addItem(tr("Global Settings"));
    for (int entry = 1; entry < m_pModel->entryCount(); ++entry) {
        entryComboBox->addItem(m_pModel->entryLabel(entry));
    }
    m_refreshing = false;
    refresh();
}

void DlgPrefDeckSettings::refresh() {
    m_refreshing = true;
    entryComboBox->setCurrentIndex(m_pModel->current());
    hintLabel->setVisible(m_pModel->showsInsertDeviceHint() && m_pModel->current() == 0);
    adoptCheckBox->setVisible(m_pModel->showsAdoptCheckBox());
    adoptCheckBox->setChecked(m_pModel->adoptsGlobal());
    adoptCheckBox->setEnabled(m_pModel->canChangeAdopt());
    const bool enabled = m_pModel->optionsEnabled();
    optionsWidget->setEnabled(enabled);
    importButton->setEnabled(enabled);
    const DeckSettings shown = m_pModel->shownSettings();
    for (const DeckSettingsOption& option : deckSettingsOptions()) {
        QComboBox* pCombo = m_combos.value(QString::fromLatin1(option.key));
        pCombo->setCurrentIndex(
                pCombo->findData(static_cast<int>(deckSettingsOptionCode(shown, option))));
    }
    m_refreshing = false;
}

void DlgPrefDeckSettings::showStick(const QString& root, bool ownSet) {
    reload();
    const int entry = m_pModel->entryOfStick(root);
    if (entry < 0) {
        return;
    }
    m_pModel->setCurrent(entry);
    if (ownSet) {
        m_pModel->setAdoptsGlobal(false);
    }
    refresh();
}

void DlgPrefDeckSettings::slotEntryChanged(int index) {
    if (m_refreshing || !m_pModel || index < 0) {
        return;
    }
    m_pModel->setCurrent(index);
    refresh();
}

void DlgPrefDeckSettings::slotAdoptToggled(bool adopts) {
    if (m_refreshing || !m_pModel) {
        return;
    }
    m_pModel->setAdoptsGlobal(adopts);
    refresh();
}

void DlgPrefDeckSettings::slotImport() {
    const QString folder = QFileDialog::getExistingDirectory(this,
            tr("Select the stick or the folder with the My Settings files"));
    if (folder.isEmpty() || !m_pModel) {
        return;
    }
    QString error;
    if (!m_pModel->importFromFolder(folder, &error)) {
        QMessageBox::warning(this,
                tr("Import from device"),
                tr("Mix Two cannot read the My Settings files in this folder.") +
                        QStringLiteral("\n") + error);
        return;
    }
    refresh();
}

void DlgPrefDeckSettings::slotUpdate() {
    reload();
}

void DlgPrefDeckSettings::slotApply() {
    if (!m_pModel) {
        return;
    }
    const auto result = m_pModel->apply();
    if (!result.errors.isEmpty()) {
        QMessageBox::warning(this,
                tr("Deck Settings"),
                tr("Mix Two cannot write the deck settings to these sticks:") +
                        QStringLiteral("\n") + result.errors.join(QStringLiteral("\n")));
    }
}

void DlgPrefDeckSettings::slotResetToDefaults() {
    if (!m_pModel) {
        return;
    }
    m_pModel->resetShownToDefaults();
    refresh();
}

// End of AI-generated text.
