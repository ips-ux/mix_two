// AI-generated (Hermes implementer subagent). Start of AI-generated text.
#include "library/tags/tagimport.h"

#include <QSet>
#include <QSqlQuery>
#include <algorithm>

#include "library/dao/tagdao.h"

namespace mixxx {

namespace {

using rekordbox::kStickTagLevelCount;
using rekordbox::StickTag;
using rekordbox::StickTagLevel;

/// The tag of a level with this name (without case), or -1.
int tagIdByName(const QList<Tag>& tags, const QString& name) {
    const QString folded = name.toCaseFolded();
    for (const Tag& item : tags) {
        if (item.name.toCaseFolded() == folded) {
            return item.id;
        }
    }
    return -1;
}

} // namespace

QList<StickTagLevel> stickTagLevelsOf(const TagDao& dao) {
    QList<StickTagLevel> result;
    const QList<TagLevel> levels = dao.levels();
    for (int i = 0; i < levels.size() && i < kStickTagLevelCount; ++i) {
        StickTagLevel level;
        level.name = levels[i].name;
        for (const Tag& item : dao.tags(levels[i].id)) {
            level.tags.append(item.name);
        }
        result.append(level);
    }
    return result;
}

QHash<qint64, QList<StickTag>> libraryTagsByTrack(const TagDao& dao) {
    // The place of a level comes from the order of the levels, as for the
    // Tag columns.
    const QList<TagLevel> levels = dao.levels();
    QHash<int, int> placeOfLevel;
    for (int i = 0; i < levels.size() && i < kStickTagLevelCount; ++i) {
        placeOfLevel.insert(levels[i].id, i);
    }
    struct Row {
        qint64 trackId;
        int place;
        int position;
        StickTag tag;
    };
    QList<Row> rows;
    QSqlQuery query(dao.database());
    query.setForwardOnly(true);
    if (!query.exec(QStringLiteral(
                "SELECT tt.track_id, t.level_id, t.position, t.name FROM track_tags tt "
                "JOIN tags t ON t.id = tt.tag_id"))) {
        return {};
    }
    while (query.next()) {
        const auto place = placeOfLevel.constFind(query.value(1).toInt());
        if (place == placeOfLevel.constEnd()) {
            continue;
        }
        rows.append(Row{query.value(0).toLongLong(),
                *place,
                query.value(2).toInt(),
                StickTag{*place, levels[*place].name, query.value(3).toString()}});
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        if (a.trackId != b.trackId) {
            return a.trackId < b.trackId;
        }
        return a.place != b.place ? a.place < b.place : a.position < b.position;
    });
    QHash<qint64, QList<StickTag>> result;
    for (const Row& row : rows) {
        result[row.trackId].append(row.tag);
    }
    return result;
}

StickTagTakeResult applyStickTags(
        TagDao& dao, TrackId trackId, const QList<StickTag>& onStick) {
    StickTagTakeResult result;
    if (!trackId.isValid()) {
        return result;
    }
    // Make the levels up to the last one that the stick uses.
    int lastLevel = -1;
    for (const StickTag& item : onStick) {
        if (item.level >= 0 && item.level < kStickTagLevelCount) {
            lastLevel = std::max(lastLevel, item.level);
        }
    }
    QList<TagLevel> levels = dao.levels();
    const QStringList defaultNames = TagDao::defaultLevelNames();
    while (levels.size() <= lastLevel) {
        const int place = static_cast<int>(levels.size());
        QString name;
        for (const StickTag& item : onStick) {
            if (item.level == place && !item.levelName.trimmed().isEmpty()) {
                name = item.levelName;
                break;
            }
        }
        int levelId = name.isEmpty() ? -1 : dao.createLevel(name);
        if (levelId <= 0 && place < defaultNames.size()) {
            levelId = dao.createLevel(defaultNames[place]);
        }
        if (levelId <= 0) {
            levelId = dao.createLevel(QStringLiteral("Level %1").arg(place + 1));
        }
        if (levelId <= 0) {
            return result;
        }
        ++result.levelsCreated;
        levels = dao.levels();
    }
    // Find or make each tag of the stick in its level.
    QSet<int> wanted;
    for (const StickTag& item : onStick) {
        if (item.level < 0 || item.level >= kStickTagLevelCount || item.name.trimmed().isEmpty()) {
            continue;
        }
        const int levelId = levels[item.level].id;
        int tagId = tagIdByName(dao.tags(levelId), item.name);
        if (tagId <= 0) {
            tagId = dao.createTag(levelId, item.name);
            if (tagId <= 0) {
                return result;
            }
            ++result.tagsCreated;
        }
        wanted.insert(tagId);
    }
    // Set the track's tags of levels 1-4 to the wanted ones.
    QSet<int> levelIds;
    for (int i = 0; i < levels.size() && i < kStickTagLevelCount; ++i) {
        levelIds.insert(levels[i].id);
    }
    QSet<int> current;
    for (const Tag& item : dao.tagsOfTrack(trackId)) {
        if (!levelIds.contains(item.levelId)) {
            continue;
        }
        current.insert(item.id);
        if (!wanted.contains(item.id) && !dao.setTrackTag({trackId}, item.id, false)) {
            return result;
        }
    }
    for (const int tagId : std::as_const(wanted)) {
        if (!current.contains(tagId) && !dao.setTrackTag({trackId}, tagId, true)) {
            return result;
        }
    }
    result.ok = true;
    return result;
}

} // namespace mixxx

// End of AI-generated text.
