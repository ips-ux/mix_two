#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <optional>
#include <vector>

#include "library/dao/dao.h"
#include "track/trackid.h"

/// Mix Two: a tag level, as a My Tag category of rekordbox.
struct TagLevel {
    int id = -1;
    /// The place of the level, 0 is level 1.
    int position = 0;
    QString name;
};

/// Mix Two: a tag of a level.
struct Tag {
    int id = -1;
    int levelId = -1;
    /// The place of the tag in its level, 0 first.
    int position = 0;
    QString name;
};

/// Mix Two: reads and writes the tag levels, the tags and the tags of the
/// tracks of the Mix Two library (tables `tag_levels`, `tags` and
/// `track_tags`). The positions of the levels, and of the tags in a level,
/// are always 0..n-1. The tables have no limit on the number of levels.
class TagDao : public DAO {
  public:
    /// The level count that the editor offers at most. The tables and this
    /// class do not use it.
    static constexpr int kSoftLevelCap = 4;
    /// The library track table has one column for each of these levels.
    static constexpr int kColumnLevelCount = 4;

    ~TagDao() override = default;

    /// The names of the levels of a new library, level 1 first.
    static QStringList defaultLevelNames();

    /// The levels in their order.
    QList<TagLevel> levels() const;
    std::optional<TagLevel> level(int id) const;
    /// Adds a level after the last one. Returns its ID, or -1 when the name
    /// is empty or another level has it.
    int createLevel(const QString& name);
    /// False when the name is empty, another level has it, or the level
    /// does not exist.
    bool renameLevel(int id, const QString& name);
    /// Removes a level with its tags and their links to tracks. The levels
    /// after it move up.
    bool deleteLevel(int id);
    /// Moves a level to a place (0 first). False when the place is not
    /// 0..count-1 or the level does not exist.
    bool moveLevel(int id, int position);

    /// The tags of a level in their order.
    QList<Tag> tags(int levelId) const;
    std::optional<Tag> tag(int id) const;
    /// Adds a tag after the last tag of a level. Returns its ID, or -1 when
    /// the name is empty, the level has a tag with that name, or the level
    /// does not exist.
    int createTag(int levelId, const QString& name);
    bool renameTag(int id, const QString& name);
    /// Removes a tag and its links to tracks. The tags after it move up.
    bool deleteTag(int id);
    /// Moves a tag to a place in a level (its own or another one). The
    /// tracks keep the tag. False when the place is not valid, the level
    /// does not exist, or the other level has a tag with that name.
    bool moveTag(int id, int levelId, int position);

    /// Gives the tag to the tracks (on) or takes it away (off). A track
    /// can have several tags of one level.
    bool setTrackTag(const QList<TrackId>& trackIds, int tagId, bool on);
    /// The tags of a track: by level order, then by tag order.
    QList<Tag> tagsOfTrack(TrackId trackId) const;
    /// Removes all tag links of the tracks (for tracks that leave the
    /// library).
    bool removeTracks(const QList<TrackId>& trackIds);

    int trackCountOfTag(int tagId) const;
    /// The number of tracks with at least one tag of the level.
    int trackCountOfLevel(int levelId) const;
    /// For each tag that one or more of the tracks have: how many of them
    /// have it. The track menu shows a tag checked when all have it.
    QHash<int, int> trackCountsOfTags(const QList<TrackId>& trackIds) const;

    /// An SQL expression for the text of the tag column of the level at a
    /// place (0 is level 1) for the track ID that `trackIdSql` gives: the
    /// tag names of that level in their order, joined with ", ", or NULL.
    static QString columnSql(int levelPosition, const QString& trackIdSql);

    /// An SQL SELECT of the IDs of the tracks that have a tag whose name
    /// contains `name` (or is `name`, when `exact`), case-insensitive, in
    /// the level at a place (0 is level 1) or in any level (-1). The IDs
    /// come sorted and once each. For the search filters `tag:`, `tagN:`.
    QString trackIdsByTagNameSql(int levelPosition, const QString& name, bool exact) const;
    /// The IDs that trackIdsByTagNameSql() selects, sorted.
    std::vector<TrackId> trackIdsByTagName(
            int levelPosition, const QString& name, bool exact) const;
    /// An SQL SELECT of the IDs of the tracks that have any tag of the
    /// level at a place, or any tag at all (-1). Sorted.
    static QString trackIdsWithTagSql(int levelPosition);
    /// The IDs that trackIdsWithTagSql() selects, sorted.
    std::vector<TrackId> trackIdsWithTag(int levelPosition) const;

  private:
    bool levelNameIsFree(const QString& name, int exceptId) const;
    bool tagNameIsFree(int levelId, const QString& name, int exceptId) const;
    /// Writes level and place 0..n-1 for the tags in this order.
    bool writeTagPositions(const QList<Tag>& ordered, int levelId);
};

// End of AI-generated text.
