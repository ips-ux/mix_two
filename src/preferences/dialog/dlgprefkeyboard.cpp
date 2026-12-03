// AI-generated (Claude Code). Start of AI-generated text.
#include "preferences/dialog/dlgprefkeyboard.h"

#include <QDir>
#include <QFile>
#include <QHeaderView>
#include <QItemSelectionModel>

#include "controllers/controlpickermenu.h"
#include "controllers/keyboard/keyboardeventfilter.h"
#include "library/autodj/queuedlist.h"
#include "moc_dlgprefkeyboard.cpp"
#include "preferences/dialog/keyboardpagemodel.h"
#include "preferences/dialog/keycaptureedit.h"
#include "preferences/dialog/prefsnapshot.h"
#include "preferences/dialog/ui_dlgprefkeyboarddlg.h"

namespace {

const ConfigKey kEnabledKey(QStringLiteral("[Keyboard]"), QStringLiteral("Enabled"));
const QString kLibraryGroup = QStringLiteral("[Library]");
const QString kMenuGroup = QStringLiteral("[KeyboardShortcuts]");

} // namespace

DlgPrefKeyboard::DlgPrefKeyboard(QWidget* pParent,
        UserSettingsPointer pConfig,
        std::shared_ptr<KeyboardEventFilter> pKeyboardEventFilter)
        : DlgPreferencePage(pParent),
          m_pUi(std::make_unique<Ui::DlgPrefKeyboardDlg>()),
          m_pConfig(pConfig),
          m_pKeyboardEventFilter(pKeyboardEventFilter),
          m_pModel(new KeyboardPageModel(this)),
          m_pKeyCapture(new KeyCaptureEdit(this)),
          m_pControlPicker(nullptr) {
    m_pUi->setupUi(this);
    m_pKeyCapture->setObjectName(QStringLiteral("keyCapture"));
    m_pUi->layoutCapture->addWidget(m_pKeyCapture);
    m_pUi->tableKeys->setModel(m_pModel);
    m_pUi->tableKeys->verticalHeader()->hide();
    m_pUi->tableKeys->horizontalHeader()->setSectionResizeMode(
            KeyboardPageModel::kActionColumn, QHeaderView::Stretch);

    // The page says itself whether the table and the capture box changed.
    m_pUi->tableKeys->setProperty(mixxx::preferences::kPrefSnapshotSkipProperty, true);
    m_pKeyCapture->setProperty(mixxx::preferences::kPrefSnapshotSkipProperty, true);

    connect(m_pUi->tableKeys->selectionModel(),
            &QItemSelectionModel::selectionChanged,
            this,
            &DlgPrefKeyboard::updateButtons);
    connect(m_pModel,
            &QAbstractItemModel::modelReset,
            this,
            &DlgPrefKeyboard::updateButtons);
    connect(m_pModel,
            &QAbstractItemModel::dataChanged,
            this,
            &DlgPrefKeyboard::updateClashLabel);
    connect(m_pModel,
            &QAbstractItemModel::modelReset,
            this,
            &DlgPrefKeyboard::updateClashLabel);
    connect(m_pUi->pushButtonSetKey,
            &QPushButton::clicked,
            this,
            &DlgPrefKeyboard::slotSetKey);
    connect(m_pUi->pushButtonClearKey,
            &QPushButton::clicked,
            this,
            &DlgPrefKeyboard::slotClearKey);
    connect(m_pUi->pushButtonResetKey,
            &QPushButton::clicked,
            this,
            &DlgPrefKeyboard::slotResetKey);
    connect(m_pUi->pushButtonResetAll,
            &QPushButton::clicked,
            this,
            &DlgPrefKeyboard::slotResetAll);
    connect(m_pKeyCapture,
            &KeyCaptureEdit::keyCaptured,
            this,
            &DlgPrefKeyboard::slotKeyCaptured);
    connect(m_pKeyCapture,
            &KeyCaptureEdit::captureCancelled,
            this,
            [this]() {
                m_pUi->tableKeys->setFocus();
            });

    updateButtons();
}

DlgPrefKeyboard::~DlgPrefKeyboard() = default;

bool DlgPrefKeyboard::hasUnappliedChanges() const {
    if (m_pModel->isChanged()) {
        return true;
    }
    return m_pUi->checkBoxEnabled->isChecked() != m_pConfig->getValue(kEnabledKey, true);
}

void DlgPrefKeyboard::slotUpdate() {
    if (!m_pControlPicker) {
        // Never shown; it names the controls.
        m_pControlPicker = new ControlPickerMenu(this);
    }
    const QString settingsPath = m_pConfig->getSettingsPath();
    const QString resourcePath = m_pConfig->getResourcePath();
    const QLocale locale = m_pKeyboardEventFilter ? m_pKeyboardEventFilter->locale()
                                                  : QLocale();
    const QString activePath = KeyboardMappingFile::activeMappingPath(
            settingsPath, resourcePath, locale);
    const QString shippedPath = KeyboardMappingFile::shippedMappingPath(resourcePath, locale);

    KeyboardMappingFile active;
    if (!activePath.isEmpty()) {
        KeyboardMappingFile::read(activePath, &active);
    }
    KeyboardMappingFile shipped;
    if (!shippedPath.isEmpty()) {
        KeyboardMappingFile::read(shippedPath, &shipped);
    }
    m_pModel->load(active, shipped, [this](const ConfigKey& key) {
        return nameFor(key);
    });

    if (activePath.isEmpty()) {
        m_pUi->labelMappingFile->setText(tr("Mapping file: none"));
    } else if (activePath == shippedPath) {
        m_pUi->labelMappingFile->setText(tr("Mapping file: %1 (default)")
                        .arg(QDir::toNativeSeparators(activePath)));
    } else {
        m_pUi->labelMappingFile->setText(
                tr("Mapping file: %1").arg(QDir::toNativeSeparators(activePath)));
    }
    m_pUi->checkBoxEnabled->setChecked(m_pConfig->getValue(kEnabledKey, true));
    m_pKeyCapture->clear();
    updateClashLabel();
    updateButtons();
}

void DlgPrefKeyboard::slotApply() {
    const bool enabled = m_pUi->checkBoxEnabled->isChecked();
    if (m_pKeyboardEventFilter && enabled != m_pKeyboardEventFilter->isEnabled()) {
        m_pKeyboardEventFilter->setEnabled(enabled);
    }
    if (!m_pModel->isChanged()) {
        return;
    }
    const QString userPath = KeyboardMappingFile::userMappingPath(m_pConfig->getSettingsPath());
    bool written;
    if (m_pModel->isShipped()) {
        // Back to the shipped mapping: no file of the DJ is needed.
        written = !QFile::exists(userPath) || QFile::remove(userPath);
    } else {
        written = m_pModel->mapping().write(userPath);
    }
    if (!written) {
        m_pUi->labelClashes->setText(
                tr("Could not save %1.").arg(QDir::toNativeSeparators(userPath)));
        return;
    }
    // The filter watches only the file it loaded, so tell it.
    if (m_pKeyboardEventFilter) {
        m_pKeyboardEventFilter->reloadKeyboardConfig();
    }
    slotUpdate();
}

void DlgPrefKeyboard::slotResetToDefaults() {
    m_pModel->resetAll();
    m_pUi->checkBoxEnabled->setChecked(true);
}

void DlgPrefKeyboard::slotSetKey() {
    if (!isEditableRow(selectedRow())) {
        return;
    }
    m_pKeyCapture->setFocus();
    m_pKeyCapture->selectAll();
}

void DlgPrefKeyboard::slotClearKey() {
    m_pModel->clearKey(selectedRow());
}

void DlgPrefKeyboard::slotResetKey() {
    m_pModel->resetKey(selectedRow());
}

void DlgPrefKeyboard::slotResetAll() {
    m_pModel->resetAll();
}

void DlgPrefKeyboard::slotKeyCaptured(const QKeySequence& keys) {
    // Does nothing for a fixed row or no row.
    m_pModel->setKey(selectedRow(), keys);
}

void DlgPrefKeyboard::updateButtons() {
    const bool editable = isEditableRow(selectedRow());
    m_pUi->pushButtonSetKey->setEnabled(editable);
    m_pUi->pushButtonClearKey->setEnabled(editable);
    m_pUi->pushButtonResetKey->setEnabled(editable);
    m_pKeyCapture->setEnabled(editable);
}

void DlgPrefKeyboard::updateClashLabel() {
    const int clashes = m_pModel->clashCount();
    if (clashes == 0) {
        m_pUi->labelClashes->clear();
    } else {
        m_pUi->labelClashes->setText(
                tr("%n key(s) are used by more than one action", "", clashes));
    }
}

int DlgPrefKeyboard::selectedRow() const {
    const QModelIndexList rows = m_pUi->tableKeys->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        return -1;
    }
    return rows.first().row();
}

bool DlgPrefKeyboard::isEditableRow(int row) const {
    return row >= 0 && row < m_pModel->rowCount() && !m_pModel->row(row).fixed;
}

QString DlgPrefKeyboard::nameFor(const ConfigKey& key) const {
    if (m_pControlPicker) {
        const QString title = m_pControlPicker->controlTitleForConfigKey(key);
        if (!title.isEmpty()) {
            return title;
        }
    }
    if (key.group == kLibraryGroup) {
        if (key.item == QStringLiteral("AddToQueued")) {
            return QueuedList::addToMenuText(QueuedList::nameFromConfig(m_pConfig));
        }
        if (key.item == QStringLiteral("GoBack")) {
            return tr("Go back");
        }
        if (key.item == QStringLiteral("EditItem")) {
            return tr("Edit the selected item");
        }
    }
    if (key.group == kMenuGroup && m_pKeyboardEventFilter) {
        // The text of the menu item, when the main window made the menu.
        return m_pKeyboardEventFilter->menuActionText(key);
    }
    return QString();
}

// End of AI-generated text.
