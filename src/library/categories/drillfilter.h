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

class QueryNode;

/// A category of the Categories page that filters by one library field.
enum class CategoryField {
    Artist,
    Album,
    Genre,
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

/// The library column of a field (`artist`, `album`, `genre`).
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
/// out) that match `path`, sorted without case; the empty value last.
QList<CategoryValue> categoryValues(const QSqlDatabase& database,
        CategoryField field,
        const DrillFilter& path = DrillFilter());

// End of AI-generated text.
