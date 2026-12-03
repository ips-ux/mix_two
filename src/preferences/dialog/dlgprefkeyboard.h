#pragma once

// AI-generated (Claude Code). Start of AI-generated text.

#include <QPointer>
#include <memory>

#include "controllers/keyboard/keyboardmappingfile.h"
#include "preferences/dialog/dlgpreferencepage.h"
#include "preferences/usersettings.h"

class KeyboardEventFilter;
class KeyboardPageModel;
class KeyCaptureEdit;
class ControlPickerMenu;
namespace Ui {
class DlgPrefKeyboardDlg;
} // namespace Ui

// Preferences > Keyboard: the keyboard shortcuts of the app.
//
// The page lists the actions of the keyboard mapping with their keys, lets the
// DJ set a key by pressing it, clear it, or reset a row or every row to the
// shipped value. A key that two rows use is shown as a clash; it is not moved.
// Fixed keys of the app are shown read-only. Apply writes the full mapping to
// Custom.kbd.cfg (or removes it when every row has its shipped value) and
// makes the keyboard event filter read the mapping again.
//
// The widgets of the .ui file are kept out of this header (the test target
// cannot include the generated ui header); tests find them by object name.
class DlgPrefKeyboard : public DlgPreferencePage {
    Q_OBJECT
  public:
    DlgPrefKeyboard(QWidget* pParent,
            UserSettingsPointer pConfig,
            std::shared_ptr<KeyboardEventFilter> pKeyboardEventFilter);
    ~DlgPrefKeyboard() override;

    bool hasUnappliedChanges() const override;

    KeyboardPageModel* model() const {
        return m_pModel;
    }
    KeyCaptureEdit* keyCapture() const {
        return m_pKeyCapture;
    }

  public slots:
    void slotUpdate() override;
    void slotApply() override;
    void slotResetToDefaults() override;

    // Act on the selected row.
    void slotSetKey();
    void slotClearKey();
    void slotResetKey();
    // Every row to its shipped value.
    void slotResetAll();

  private slots:
    // A key press in the capture box: the key of the selected row.
    void slotKeyCaptured(const QKeySequence& keys);
    // Set, Clear and Reset only for a row that can change.
    void updateButtons();
    void updateClashLabel();

  private:
    int selectedRow() const;
    bool isEditableRow(int row) const;
    // The shown name of an action: the control picker's title, else a name
    // of the library actions or of the menu item; else empty.
    QString nameFor(const ConfigKey& key) const;

    std::unique_ptr<Ui::DlgPrefKeyboardDlg> m_pUi;
    UserSettingsPointer m_pConfig;
    std::shared_ptr<KeyboardEventFilter> m_pKeyboardEventFilter;
    KeyboardPageModel* m_pModel;
    KeyCaptureEdit* m_pKeyCapture;
    ControlPickerMenu* m_pControlPicker;
};

// End of AI-generated text.
