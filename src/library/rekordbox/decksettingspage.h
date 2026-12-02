#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include "library/rekordbox/decksettingsstore.h"
#include "library/rekordbox/mysettings.h"
#include "preferences/usersettings.h"

namespace mixxx {
namespace rekordbox {

/// Mix Two: a connected stick, as the deck settings page shows it.
struct DeckSettingsStick {
    QString root;
    /// The name in the drop-down: the volume label of the stick.
    QString label;
    DeckSettingsStickKey key;
};

/// The stick key and label of the stick at `root`, the same key that the
/// export uses: the volume identity and the volume label (or "Mix Two").
DeckSettingsStick deckSettingsStickAt(const QString& root);

/// The name of the group of a file on the page, as rekordbox groups its
/// My Settings: "Player", "Player 2", "Device", "Mixer".
QString deckSettingsGroupName(DeckSettingsFile file);
/// The rekordbox name of an option, for example "Eject/Load Lock".
QString deckSettingsOptionTitle(const DeckSettingsOption& option);
/// The name of a value as rekordbox shows it, for example "±10%".
QString deckSettingsValueTitle(
        const DeckSettingsOption& option, const DeckSettingsOptionValue& value);

/// The state of the deck settings page without widgets. Entry 0 is the
/// global set; entry 1 + i is stick i. Changes stay in the model until
/// `apply()`.
class DeckSettingsPageModel {
  public:
    /// Meets each stick (see `DeckSettingsStore::meetStick`) and reads the
    /// stored sets.
    DeckSettingsPageModel(UserSettingsPointer pConfig, const QList<DeckSettingsStick>& sticks);

    int entryCount() const;
    /// The label of a stick entry; empty for entry 0.
    QString entryLabel(int entry) const;
    /// The root of a stick entry; empty for entry 0.
    QString entryRoot(int entry) const;
    /// The entry of the stick at `root`, or -1.
    int entryOfStick(const QString& root) const;

    int current() const {
        return m_current;
    }
    void setCurrent(int entry);

    /// True when no stick is connected: the page tells the DJ to insert one.
    bool showsInsertDeviceHint() const;
    /// True when the current entry is a stick.
    bool showsAdoptCheckBox() const;
    /// The tick of "Adopt Global Deck Settings" for the current stick.
    bool adoptsGlobal() const;
    /// False for a stick without a volume identity: it always adopts.
    bool canChangeAdopt() const;
    void setAdoptsGlobal(bool adopts);
    /// False when the current stick adopts the global set: the options
    /// are grey.
    bool optionsEnabled() const;

    /// The set that the page shows: the global set, or the own set of
    /// the current stick when it does not adopt the global set.
    DeckSettings shownSettings() const;
    /// Changes one option of the shown set. False when the options are
    /// grey or the code is not a value of the option.
    bool setShownOption(const DeckSettingsOption& option, quint8 code);
    /// Sets the shown set to the rekordbox defaults (when not grey).
    void resetShownToDefaults();
    /// Reads the four My Settings files that a player saved into the
    /// shown set. `folder` is the folder with the files, a PIONEER folder
    /// or the root of a stick.
    bool importFromFolder(const QString& folder, QString* pError = nullptr);

    /// True after a change on the page.
    bool isDirty() const {
        return m_dirty;
    }

    struct ApplyResult {
        /// The roots of the sticks that got new files.
        QStringList writtenRoots;
        QStringList errors;
    };
    /// Does nothing without a change. Else it stores the global set
    /// (`applyGlobalSettings`) and the state of each stick, then writes
    /// the files of each connected stick whose files differ from its set.
    ApplyResult apply();

  private:
    struct StickEntry {
        DeckSettingsStick stick;
        bool adopts = true;
        DeckSettings own;
    };

    UserSettingsPointer m_pConfig;
    DeckSettings m_global;
    QList<StickEntry> m_sticks;
    int m_current = 0;
    bool m_dirty = false;
};

/// True when Mix Two offers the deck settings for a stick: it has a
/// volume identity, no stored set (call `meetStick` first) and no offer
/// in this connection.
bool shouldOfferDeckSettings(const DeckSettingsStore& store,
        const DeckSettingsStickKey& key,
        bool offeredInThisConnection);

/// "Assign Global Deck Settings": the stick adopts the global set, and
/// the global set goes to its PIONEER folder at once.
bool assignGlobalDeckSettings(UserSettingsPointer pConfig,
        const DeckSettingsStick& stick,
        QString* pError = nullptr);

/// The sticks that the deck settings page lists. The rekordbox feature
/// adds and removes them; the page reads them.
class DeckSettingsSticks : public QObject {
    Q_OBJECT
  public:
    static DeckSettingsSticks* instance();

    QList<DeckSettingsStick> sticks() const {
        return m_sticks;
    }
    void add(const DeckSettingsStick& stick);
    void remove(const QString& root);
    /// Asks Preferences to show the deck settings page with the stick at
    /// `root`, which gets its own set.
    void requestOwnSettings(const QString& root);

  signals:
    void sticksChanged();
    void ownSettingsRequested(const QString& root);

  private:
    QList<DeckSettingsStick> m_sticks;
};

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
