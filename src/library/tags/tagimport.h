#pragma once
// AI-generated (Hermes implementer subagent). Start of AI-generated text.

#include <QHash>
#include <QList>

#include "library/rekordbox/stickupdate.h"
#include "track/trackid.h"

class TagDao;

namespace mixxx {

/// Mix Two: the library side of the My Tag compare of "Update from stick".
/// Call these functions on the thread of the library database.

/// The first four levels of the library with their tag names, in order.
QList<rekordbox::StickTagLevel> stickTagLevelsOf(const TagDao& dao);

/// The tags in levels 1-4 of each library track that has one, by track ID,
/// level by level and tag by tag (one query for the whole library, so the
/// worker of Update from stick needs no database).
QHash<qint64, QList<rekordbox::StickTag>> libraryTagsByTrack(const TagDao& dao);

/// What applyStickTags() did.
struct StickTagTakeResult {
    bool ok = false;
    int levelsCreated = 0;
    int tagsCreated = 0;
};

/// Sets the tags of a library track in levels 1-4 to the tags of the stick:
/// a tag of the stick that the level does not have (names compared without
/// case) is made at the end of the level with the spelling of the stick; a
/// level that is missing is made with the category name of the stick (or
/// the default name); the track's tags of levels 1-4 that the stick does
/// not have go. Levels 5 and up do not change.
StickTagTakeResult applyStickTags(
        TagDao& dao, TrackId trackId, const QList<rekordbox::StickTag>& onStick);

} // namespace mixxx

// End of AI-generated text.
