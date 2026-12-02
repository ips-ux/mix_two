#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QHash>
#include <memory>

#include "library/rekordbox/decksettingspage.h"
#include "preferences/dialog/dlgpreferencepage.h"
#include "preferences/dialog/ui_dlgprefdecksettingsdlg.h"
#include "preferences/usersettings.h"

class QComboBox;

/// Mix Two: the deck settings page. It sets the My Settings files that a
/// player reads from a stick: the global set, and an own set per stick.
class DlgPrefDeckSettings : public DlgPreferencePage, public Ui::DlgPrefDeckSettingsDlg {
    Q_OBJECT
  public:
    DlgPrefDeckSettings(QWidget* pParent, UserSettingsPointer pConfig);
    ~DlgPrefDeckSettings() override;

    /// Shows the stick at `root`. With `ownSet`, the stick does not adopt
    /// the global set (the DJ applies it).
    void showStick(const QString& root, bool ownSet);

  public slots:
    void slotUpdate() override;
    void slotApply() override;
    void slotResetToDefaults() override;

  public:
    /// A choice in "Settings for" is not a change; a changed set is.
    bool hasUnappliedChanges() const override;

  private:
    void reload();
    void refresh();
    void slotEntryChanged(int index);
    void slotAdoptToggled(bool adopts);
    void slotImport();

    UserSettingsPointer m_pConfig;
    std::unique_ptr<mixxx::rekordbox::DeckSettingsPageModel> m_pModel;
    /// One combo box per option, by option key.
    QHash<QString, QComboBox*> m_combos;
    bool m_refreshing = false;
};

// End of AI-generated text.
