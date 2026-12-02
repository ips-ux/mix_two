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
    const QList<DrillStep>& steps() const {
        return m_steps;
    }
    bool isEmpty() const {
        return m_steps.isEmpty();
    }

    bool operator==(const DrillFilter& other) const {
        return m_steps == other.m_steps;
    }
    bool operator!=(const DrillFilter& other) const {
        return !(*this == other);
    }

  private:
    QList<DrillStep> m_steps;
};

/// The library column of a field (`artist`, `album`, `genre`, `key_id`,
/// `bpm`, `rating`, `color`, `year`).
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

// End of AI-generated text.
