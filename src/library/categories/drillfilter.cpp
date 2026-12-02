// AI-generated (Claude Code). Start of AI-generated text.
#include "library/categories/drillfilter.h"

#include <QSqlError>
#include <QSqlQuery>
#include <algorithm>

#include "library/queryutil.h"
#include "library/searchquery.h"
#include "track/track.h"

namespace {

QString trackValue(const TrackPointer& pTrack, CategoryField field) {
    switch (field) {
    case CategoryField::Artist:
        return pTrack->getArtist();
    case CategoryField::Album:
        return pTrack->getAlbum();
    case CategoryField::Genre:
        return pTrack->getGenre();
    }
    return QString();
}

/// One step: the field holds exactly the value. Not a LIKE match, so `%`
/// and `_` in the value are plain characters. An empty value matches a
/// track with no value (NULL or empty text).
class ExactValueNode : public QueryNode {
  public:
    ExactValueNode(CategoryField field, const QString& value, const QSqlDatabase& database)
            : m_field(field),
              m_value(value) {
        const QString column = categoryColumn(field);
        if (m_value.isEmpty()) {
            m_sql = QStringLiteral("(%1 IS NULL OR %1 = '')").arg(column);
        } else {
            m_sql = QStringLiteral("%1 = %2").arg(column,
                    FieldEscaper(database).escapeString(m_value));
        }
    }

    bool match(const TrackPointer& pTrack) const override {
        if (!pTrack) {
            return false;
        }
        const QString value = trackValue(pTrack, m_field);
        if (m_value.isEmpty()) {
            return value.isEmpty();
        }
        return value == m_value;
    }

    QString toSql() const override {
        return m_sql;
    }

  private:
    const CategoryField m_field;
    const QString m_value;
    QString m_sql;
};

} // namespace

DrillFilter& DrillFilter::append(CategoryField field, const QString& value) {
    m_steps.append(DrillStep{field, value});
    return *this;
}

QString categoryColumn(CategoryField field) {
    switch (field) {
    case CategoryField::Artist:
        return QStringLiteral("artist");
    case CategoryField::Album:
        return QStringLiteral("album");
    case CategoryField::Genre:
        return QStringLiteral("genre");
    }
    return QString();
}

std::unique_ptr<QueryNode> drillFilterNode(
        const DrillFilter& filter, const QSqlDatabase& database) {
    auto pAnd = std::make_unique<AndNode>();
    for (const auto& step : filter.steps()) {
        pAnd->addNode(std::make_unique<ExactValueNode>(step.field, step.value, database));
    }
    return pAnd;
}

QList<CategoryValue> categoryValues(const QSqlDatabase& database,
        CategoryField field,
        const DrillFilter& path) {
    const QString column = categoryColumn(field);
    QString where = QStringLiteral("mixxx_deleted=0");
    if (!path.isEmpty()) {
        const QString pathSql = drillFilterNode(path, database)->toSql();
        if (!pathSql.isEmpty()) {
            where += QStringLiteral(" AND (%1)").arg(pathSql);
        }
    }
    QSqlQuery query(database);
    query.setForwardOnly(true);
    if (!query.exec(QStringLiteral("SELECT %1, COUNT(*) FROM library WHERE %2 GROUP BY %1")
                            .arg(column, where))) {
        qWarning() << "categoryValues:" << query.lastError().text();
        return {};
    }
    QList<CategoryValue> values;
    int noneCount = 0;
    while (query.next()) {
        const QString value = query.value(0).toString();
        const int count = query.value(1).toInt();
        if (value.isEmpty()) {
            // NULL and the empty text are one "(none)" item.
            noneCount += count;
        } else {
            values.append(CategoryValue{value, count});
        }
    }
    // Sorted without case; the plain text order breaks a tie.
    std::sort(values.begin(), values.end(), [](const CategoryValue& a, const CategoryValue& b) {
        const int result = a.value.compare(b.value, Qt::CaseInsensitive);
        if (result != 0) {
            return result < 0;
        }
        return a.value < b.value;
    });
    if (noneCount > 0) {
        values.append(CategoryValue{QString(), noneCount});
    }
    return values;
}

// End of AI-generated text.
