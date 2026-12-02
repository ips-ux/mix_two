#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The drill filter of the Categories page: the values the DJ picked, one step
// per level (for example Artist "Daft Punk", then Album "Discovery"). It is a
// structured value, not search text, because a value can hold any character
// (a quote, a percent sign). The track list joins it with the search box text
// (AND).

#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <memory>

#include "track/keyutils.h"
#include "library/dao/tagdao.h"

class QueryNode;

/// A category of the Categories page that filters by one library field.
enum class CategoryField {
    Artist,
    Album,
    Genre,
    // The fields below use a number as the value text (empty = "(none)").
    /// The ChromaticKey ID (1-24) of the `key_id` column.
    Key,
    /// The whole BPM: the integer part of the BPM in hundredths, as
    /// rekordbox shows it (127.60 is in 127, 127.996 = 128.00 is in 128).
    Bpm,
    /// The stars (1-5); no stars (0 or no value) is the "(none)" item.
    Rating,
    /// The rekordbox colour ID (1-8) nearest to the track colour.
    Colour,
    /// The calendar year: the first four digits of the year text.
    Year,
    /// By Tag: the track has the tag whose ID is the value.
    Tag,
    /// The record label (a text field, the `label` column).
    Label,
};

/// By Tag (Classic): how the ticked tags of one category (tag level) join.
/// The categories always join by AND, as on the CDJ-3000.
enum class TagMatch {
    /// The track has every ticked tag of the category (the default).
    All,
    /// The track has one or more ticked tags of the category.
    Any,
};

/// By Tag (Classic): the ticked tags of one category.
struct TagGroup {
    QList<int> tagIds;
    TagMatch match = TagMatch::All;

    bool operator==(const TagGroup& other) const {
        return tagIds == other.tagIds && match == other.match;
    }
    bool operator!=(const TagGroup& other) const {
        return !(*this == other);
    }
};

struct DrillStep {
    CategoryField field = CategoryField::Artist;
    /// The exact value. An empty value is the "(none)" item: no value.
    QString value;

    bool operator==(const DrillStep& other) const {
        return field == other.field && value == other.value;
    }
    bool operator!=(const DrillStep& other) const {
        return !(*this == other);
    }
};

class DrillFilter {
  public:
    DrillFilter() = default;

    DrillFilter& append(CategoryField field, const QString& value);
    /// A By Tag step: the track has the tag.
    DrillFilter& appendTag(int tagId);
    /// A By Tag (Classic) category with its ticked tags. Groups join by AND;
    /// a group with no tag filters nothing.
    DrillFilter& addTagGroup(const QList<int>& tagIds, TagMatch match);
    const QList<DrillStep>& steps() const {
        return m_steps;
    }
    const QList<TagGroup>& tagGroups() const {
        return m_tagGroups;
    }
    bool isEmpty() const {
        return m_steps.isEmpty() && m_tagGroups.isEmpty();
    }

    bool operator==(const DrillFilter& other) const {
        return m_steps == other.m_steps && m_tagGroups == other.m_tagGroups;
    }
    bool operator!=(const DrillFilter& other) const {
        return !(*this == other);
    }

  private:
    QList<DrillStep> m_steps;
    QList<TagGroup> m_tagGroups;
};

/// The library column of a field (`artist`, `album`, `genre`, `key_id`,
/// `bpm`, `rating`, `color`, `year`, `label`; empty for Tag).
QString categoryColumn(CategoryField field);

/// The filter as query nodes (AND of one exact match per step). The SQL of the
/// node and its match() of a track give the same result.
std::unique_ptr<QueryNode> drillFilterNode(
        const DrillFilter& filter, const QSqlDatabase& database);

/// One value of a category level.
struct CategoryValue {
    /// The exact value; empty = the "(none)" item.
    QString value;
    int trackCount = 0;
};

/// The distinct values of `field` in the library tracks (deleted tracks left
/// out) that match `path`; the empty value ("(none)") last. Text fields are
/// sorted without case; Key in the key wheel order of `notation` (Lancelot
/// 1A 1B 2A .., else 1d 1m 2d ..); BPM and Year by number, lowest first;
/// Rating with the most stars first; Colour by the rekordbox colour ID.
QList<CategoryValue> categoryValues(const QSqlDatabase& database,
        CategoryField field,
        const DrillFilter& path = DrillFilter(),
        KeyUtils::KeyNotation notation = KeyUtils::KeyNotation::OpenKey);

/// The text of a value in the sidebar: the key in `notation`, the BPM and the
/// year as numbers, the rating as five stars ("★★★☆☆"), the colour by its
/// rekordbox name (Pink, Red, Orange, Yellow, Green, Aqua, Blue, Purple);
/// "(none)" for the empty value.
QString categoryValueLabel(CategoryField field,
        const QString& value,
        KeyUtils::KeyNotation notation = KeyUtils::KeyNotation::OpenKey);

/// A By Tag level below a path.
struct TagLevelValues {
    /// The place of the level (0 is level 1); -1 when there is none.
    int levelPosition = -1;
    /// Its tags that the tracks of the path have, in the editor's order.
    QList<Tag> tags;
};

/// The By Tag level that comes below `path`: the first level at or after
/// `fromLevelPosition` whose tags occur in the library tracks (deleted
/// tracks left out) that match `path`. A level with no such tag is skipped.
TagLevelValues nextTagLevel(const QSqlDatabase& database,
        int fromLevelPosition,
        const DrillFilter& path = DrillFilter());

// End of AI-generated text.
