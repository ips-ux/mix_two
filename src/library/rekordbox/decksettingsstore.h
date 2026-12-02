#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QString>
#include <optional>

#include "library/rekordbox/mysettings.h"
#include "preferences/usersettings.h"

namespace mixxx {
namespace rekordbox {

/// Mix Two: names one stick for its deck settings: the volume identity
/// (serial number, label and file system) and the device name. It is the
/// key of the stick state of the library, so the per-stick settings can
/// move there later without a change of meaning.
struct DeckSettingsStickKey {
    QString volume;
    QString deviceName;
};

/// Mix Two: the deck settings (the My Settings files of rekordbox) in the
/// settings of Mix Two.
///
/// The global set is in the group `[DeckSettings]`, one item per option:
/// the option key (`deckSettingsOptions()`) with the name of its value,
/// for example `tempoRange wide`. A stick has its own group
/// `[DeckSettings:<volume>:<device name>]` (both percent-encoded) with
/// `adoptsGlobal` (1 when missing) and the same items. A missing item or
/// an unknown name gives the default of the option (with a warning for an
/// unknown name).
class DeckSettingsStore {
  public:
    explicit DeckSettingsStore(UserSettingsPointer pConfig);

    DeckSettings globalSettings() const;
    /// Stores the global set. It does not set the applied flag.
    void setGlobalSettings(const DeckSettings& settings);
    /// Stores the global set and sets the applied flag (`applied` in
    /// `[DeckSettings]`): from now on, an export writes the global set to
    /// the sticks that adopt it. The Preferences page calls this on Apply.
    void applyGlobalSettings(const DeckSettings& settings);
    /// True when the global set was applied at least once.
    bool globalApplied() const;

    /// True unless the DJ gave the stick its own set.
    bool adoptsGlobal(const DeckSettingsStickKey& key) const;
    void setAdoptsGlobal(const DeckSettingsStickKey& key, bool adopts);

    /// The own set of the stick. Options that the stick does not have take
    /// the global value.
    DeckSettings stickSettings(const DeckSettingsStickKey& key) const;
    void setStickSettings(const DeckSettingsStickKey& key, const DeckSettings& settings);

    /// The set that goes to the stick: the global set when the stick adopts
    /// it or has no volume identity, else its own set.
    DeckSettings effectiveSettingsFor(const DeckSettingsStickKey& key) const;

    /// True when the stick has a stored set: its group has the
    /// `adoptsGlobal` item or an option item.
    bool hasStickSettings(const DeckSettingsStickKey& key) const;

    /// The first contact with a stick. When the stick has no stored set
    /// and its PIONEER folder (any letter case) under `stickRoot` has the
    /// four My Settings files, they become its own set and the stick does
    /// not adopt the global set. Returns true when it read the files.
    /// A stick without files or without a volume identity is not stored
    /// (it adopts the global set).
    bool meetStick(const DeckSettingsStickKey& key, const QString& stickRoot);

    /// The set that the export writes to the stick, after `meetStick`.
    /// Nothing when the stick has no stored set and the global set was
    /// never applied: then the export leaves the files on the stick alone.
    std::optional<DeckSettings> settingsForExport(
            const DeckSettingsStickKey& key, const QString& stickRoot);

    static QString globalGroup();
    static QString stickGroup(const DeckSettingsStickKey& key);

  private:
    DeckSettings read(const QString& group, const DeckSettings& fallback) const;
    void write(const QString& group, const DeckSettings& settings);

    UserSettingsPointer m_pConfig;
};

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
