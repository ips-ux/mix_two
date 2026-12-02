#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QCoreApplication>
#include <QString>

#include "library/dao/playlistdao.h"
#include "preferences/usersettings.h"
#include "track/trackid.h"

class TrackCollectionManager;

/// The Auto DJ queue is also the DJ's temporary list of tracks to play soon
/// (the Tag List in rekordbox). The DJ sees it as "Queued" or as "Requests".
/// These functions give the shown name and add tracks to the list.
class QueuedList {
    Q_DECLARE_TR_FUNCTIONS(QueuedList)

  public:
    enum class Name {
        Queued,
        Requests,
    };

    /// [Library] QueuedListName: "Queued" (default) or "Requests".
    static const ConfigKey kNameConfigKey;

    static Name nameFromConfig(const UserSettingsPointer& pConfig);
    static void setName(const UserSettingsPointer& pConfig, Name name);

    /// The name in the sidebar and in the view title.
    static QString shownName(Name name);
    /// The text of the track menu item that adds tracks to the list.
    static QString addToMenuText(Name name);
    /// The text of the sidebar menu item that changes the shown name.
    static QString switchNameMenuText(Name current);

    /// Shows hidden tracks again and adds them to the Auto DJ queue at loc.
    /// The track menu uses this for all its Auto DJ items.
    static void addTracks(TrackCollectionManager* pTrackCollectionManager,
            const TrackIdList& trackIds,
            PlaylistDAO::AutoDJSendLoc loc = PlaylistDAO::AutoDJSendLoc::BOTTOM);
};

// End of AI-generated text.
