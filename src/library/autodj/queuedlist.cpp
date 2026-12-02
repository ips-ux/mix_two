// AI-generated (Claude Code). Start of AI-generated text.
#include "library/autodj/queuedlist.h"

#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "util/assert.h"

namespace {
const QString kQueuedValue = QStringLiteral("Queued");
const QString kRequestsValue = QStringLiteral("Requests");
} // namespace

const ConfigKey QueuedList::kNameConfigKey =
        ConfigKey(QStringLiteral("[Library]"), QStringLiteral("QueuedListName"));

QueuedList::Name QueuedList::nameFromConfig(const UserSettingsPointer& pConfig) {
    if (pConfig &&
            pConfig->getValueString(kNameConfigKey).trimmed().compare(
                    kRequestsValue, Qt::CaseInsensitive) == 0) {
        return Name::Requests;
    }
    return Name::Queued;
}

void QueuedList::setName(const UserSettingsPointer& pConfig, Name name) {
    VERIFY_OR_DEBUG_ASSERT(pConfig) {
        return;
    }
    pConfig->setValue(kNameConfigKey,
            name == Name::Requests ? kRequestsValue : kQueuedValue);
}

QString QueuedList::shownName(Name name) {
    switch (name) {
    case Name::Requests:
        return tr("Requests");
    case Name::Queued:
        break;
    }
    return tr("Queued");
}

QString QueuedList::addToMenuText(Name name) {
    switch (name) {
    case Name::Requests:
        return tr("Add to Requests");
    case Name::Queued:
        break;
    }
    return tr("Add to Queued Tracks");
}

QString QueuedList::switchNameMenuText(Name current) {
    switch (current) {
    case Name::Requests:
        return tr("Show as Queued");
    case Name::Queued:
        break;
    }
    return tr("Show as Requests");
}

void QueuedList::addTracks(TrackCollectionManager* pTrackCollectionManager,
        const TrackIdList& trackIds,
        PlaylistDAO::AutoDJSendLoc loc) {
    VERIFY_OR_DEBUG_ASSERT(pTrackCollectionManager) {
        return;
    }
    if (trackIds.isEmpty()) {
        return;
    }
    // A hidden track must show in the library again before it goes into
    // the queue.
    pTrackCollectionManager->unhideTracks(trackIds);
    pTrackCollectionManager->internalCollection()
            ->getPlaylistDAO()
            .addTracksToAutoDJQueue(trackIds, loc);
}

// End of AI-generated text.
