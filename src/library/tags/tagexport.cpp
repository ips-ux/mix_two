// AI-generated (Hermes implementer subagent). Start of AI-generated text.
#include "library/tags/tagexport.h"

#include <QHash>

#include "library/dao/tagdao.h"

namespace mixxx {

namespace {

/// The stick has four My Tag categories.
constexpr int kExportedLevelCount = 4;

} // namespace

rekordbox::DlpExportMyTags myTagsForExport(const TagDao& dao, const QList<TrackId>& trackIds) {
    rekordbox::DlpExportMyTags result;
    // The level ID gives the place of the level in `result.levels`.
    QHash<int, int> placeOfLevel;
    const QList<TagLevel> levels = dao.levels();
    for (const TagLevel& level : levels) {
        if (result.levels.size() >= kExportedLevelCount) {
            break;
        }
        rekordbox::DlpExportTagLevel exported;
        exported.name = level.name;
        for (const Tag& tag : dao.tags(level.id)) {
            exported.tagNames.append(tag.name);
        }
        placeOfLevel.insert(level.id, static_cast<int>(result.levels.size()));
        result.levels.append(exported);
    }
    for (const TrackId& trackId : trackIds) {
        QList<rekordbox::DlpExportTagRef> refs;
        // tagsOfTrack() gives the tags level by level and tag by tag.
        for (const Tag& tag : dao.tagsOfTrack(trackId)) {
            const auto it = placeOfLevel.constFind(tag.levelId);
            if (it == placeOfLevel.constEnd()) {
                continue;
            }
            refs.append(rekordbox::DlpExportTagRef{it.value(), tag.position});
        }
        if (!refs.isEmpty()) {
            result.trackTags.insert(trackId, refs);
        }
    }
    return result;
}

} // namespace mixxx

// End of AI-generated text.
