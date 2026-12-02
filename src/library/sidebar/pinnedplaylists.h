#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The pinned playlists of the drill-in sidebar: the playlists the DJ keeps at
// the top of Library, below the jump box, in the order the DJ pinned them (the
// DJ can drag them to a new order). Each pin is the sidebar path of its
// playlist (one key per step from the top of the sidebar model), so a pin
// survives a rename and a tree rebuild. Only playlists of the library can be
// pinned (not stick playlists, not crates). The pins are saved in the
// configuration at each change.

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include "library/sidebar/sidebarpath.h"
#include "preferences/usersettings.h"

// [Library],pinned_playlists: the path text of each pin, percent-encoded,
// joined with ",".
extern const ConfigKey kPinnedPlaylistsConfigKey;

class PinnedPlaylists : public QObject {
    Q_OBJECT
  public:
    // `playlistRootKey` is the key of the Playlists feature root.
    explicit PinnedPlaylists(UserSettingsPointer pConfig,
            const QString& playlistRootKey = QStringLiteral("playlist"),
            QObject* pParent = nullptr);
    ~PinnedPlaylists() override;

    // True for a path below the Playlists feature root (not the root).
    bool canPin(const SidebarPath& path) const;
    /// The keys of the feature roots whose lists can be pinned (default: the
    /// Playlists root only). The History root is added for history lists.
    void setRootKeys(const QStringList& rootKeys);
    QStringList rootKeys() const;

    QList<SidebarPath> pins() const;
    int count() const;
    // A pin is the same as another when the key of the last step (the
    // playlist) is the same.
    bool isPinned(const SidebarPath& path) const;
    bool isPinnedKey(const QString& playlistKey) const;

    // Adds the pin at the end. False when it cannot be pinned or is pinned.
    bool pin(const SidebarPath& path);
    bool unpin(const SidebarPath& path);
    bool unpinAt(int row);
    // Moves the pin at `from` so that it is at `to` after the move.
    bool move(int from, int to);
    // Stores a new path for the pin at `row` (its playlist moved).
    void updatePath(int row, const SidebarPath& path);

  signals:
    void changed();

  private:
    void load();
    void save() const;

    UserSettingsPointer m_pConfig;
    QString m_playlistRootKey;
    // Empty: the Playlists root only.
    QStringList m_rootKeys;
    QList<SidebarPath> m_pins;
};

// End of AI-generated text.
