// AI-generated (Claude Code). Start of AI-generated text.
#include "library/categories/drillfilter.h"

#include <QCoreApplication>
#include <QHash>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <algorithm>
#include <cmath>

#include "library/queryutil.h"
#include "library/rekordbox/devicelibraryplusmapping.h"
#include "library/searchquery.h"
#include "track/track.h"

namespace {

using mixxx::rekordbox::dlpColorId;

QString trackValue(const TrackPointer& pTrack, CategoryField field) {
    switch (field) {
    case CategoryField::Artist:
        return pTrack->getArtist();
    case CategoryField::Album:
        return pTrack->getAlbum();
    case CategoryField::Genre:
        return pTrack->getGenre();
    case CategoryField::Label:
        return pTrack->getRecordLabel();
    case CategoryField::Key:
    case CategoryField::Bpm:
    case CategoryField::Rating:
    case CategoryField::Colour:
    case CategoryField::Year:
        // The number fields go through trackBucket().
    case CategoryField::Tag:
        break;
    }
    return QString();
}

bool isNumberField(CategoryField field) {
    switch (field) {
    case CategoryField::Artist:
    case CategoryField::Album:
    case CategoryField::Genre:
    case CategoryField::Label:
        return false;
    case CategoryField::Key:
    case CategoryField::Bpm:
    case CategoryField::Rating:
    case CategoryField::Colour:
    case CategoryField::Year:
        return true;
    case CategoryField::Tag:
        return false;
    }
    return false;
}

/// The year of a year text: its first four characters when they are four
/// digits, else 0 ("2001-05-04" -> 2001, "abc" -> 0).
int yearOf(const QString& text) {
    if (text.size() < 4) {
        return 0;
    }
    int year = 0;
    for (int i = 0; i < 4; ++i) {
        const QChar c = text.at(i);
        if (c < QLatin1Char('0') || c > QLatin1Char('9')) {
            return 0;
        }
        year = year * 10 + (c.unicode() - '0');
    }
    return year;
}

/// The whole BPM of a BPM value: the integer part of the BPM rounded to
/// hundredths (127.6 -> 127, 127.996 -> 128); 0 for no BPM.
int bpmBucketOf(double bpm) {
    if (!(bpm > 0)) {
        return 0;
    }
    return static_cast<int>(std::lround(bpm * 100) / 100);
}

/// The value of a number field of a track as the SQL bucketSql() gives it
/// (0 = "(none)").
int trackBucket(const TrackPointer& pTrack, CategoryField field) {
    switch (field) {
    case CategoryField::Key: {
        const auto key = pTrack->getKey();
        const int id = static_cast<int>(key);
        return id >= 1 && id <= 24 ? id : 0;
    }
    case CategoryField::Bpm:
        return bpmBucketOf(pTrack->getBpm());
    case CategoryField::Rating:
        return std::max(pTrack->getRating(), 0);
    case CategoryField::Colour: {
        const auto color = pTrack->getColor();
        return color ? dlpColorId(QRgb(*color)) : 0;
    }
    case CategoryField::Year:
        return yearOf(pTrack->getYear());
    case CategoryField::Artist:
    case CategoryField::Album:
    case CategoryField::Genre:
    case CategoryField::Tag:
    case CategoryField::Label:
        break;
    }
    return 0;
}

/// The SQL expression of the value of a number field (not Colour: its
/// value needs the nearest colour, see ColourValueNode). 0 and less is
/// "(none)".
QString bucketSql(CategoryField field) {
    switch (field) {
    case CategoryField::Key:
        return QStringLiteral("(CASE WHEN key_id BETWEEN 1 AND 24 THEN key_id ELSE 0 END)");
    case CategoryField::Bpm:
        // Integer division of the BPM in hundredths.
        return QStringLiteral(
                "(CASE WHEN bpm > 0 THEN CAST(ROUND(bpm * 100) AS INTEGER) / 100 "
                "ELSE 0 END)");
    case CategoryField::Rating:
        return QStringLiteral("COALESCE(rating, 0)");
    case CategoryField::Year:
        return QStringLiteral(
                "(CASE WHEN substr(year, 1, 4) GLOB '[0-9][0-9][0-9][0-9]' "
                "THEN CAST(substr(year, 1, 4) AS INTEGER) ELSE 0 END)");
    case CategoryField::Colour:
    case CategoryField::Artist:
    case CategoryField::Album:
    case CategoryField::Genre:
    case CategoryField::Tag:
    case CategoryField::Label:
        break;
    }
    return QString();
}

/// The value number of a step (0 = the empty value, "(none)"); -1 for a
/// text that is not a number of the field (it matches nothing).
int stepNumber(const QString& value) {
    if (value.isEmpty()) {
        return 0;
    }
    bool ok = false;
    const int number = value.toInt(&ok);
    return ok && number > 0 ? number : -1;
}

/// The track colours (RGB) in the library, by their nearest rekordbox
/// colour ID (0 = black, "(none)").
QHash<int, QStringList> libraryColoursById(const QSqlDatabase& database) {
    QHash<int, QStringList> colours;
    QSqlQuery query(database);
    query.setForwardOnly(true);
    if (!query.exec(QStringLiteral(
                "SELECT DISTINCT color FROM library WHERE color IS NOT NULL"))) {
        qWarning() << "libraryColoursById:" << query.lastError().text();
        return colours;
    }
    while (query.next()) {
        const qint64 rgb = query.value(0).toLongLong();
        colours[dlpColorId(QRgb(rgb))].append(QString::number(rgb));
    }
    return colours;
}

/// One step of a number field: the value of the field (see trackBucket())
/// is the step number; the empty step matches the tracks with no value.
class NumberValueNode : public QueryNode {
  public:
    NumberValueNode(CategoryField field, const QString& value, const QSqlDatabase& database)
            : m_field(field),
              m_number(stepNumber(value)) {
        if (m_number < 0) {
            m_sql = QStringLiteral("0");
        } else if (field == CategoryField::Colour) {
            // The colour column holds any RGB: list the RGBs of the library
            // that are nearest to the colour. A track whose colour changed in
            // memory is filtered by match() (the track cache does that).
            const QStringList rgbs = libraryColoursById(database).value(m_number);
            const QString inList = rgbs.isEmpty()
                    ? QStringLiteral("0")
                    : QStringLiteral("color IN (%1)").arg(rgbs.join(QLatin1Char(',')));
            m_sql = m_number == 0
                    ? (rgbs.isEmpty() ? QStringLiteral("color IS NULL")
                                      : QStringLiteral("(color IS NULL OR %1)").arg(inList))
                    : inList;
        } else if (m_number == 0) {
            m_sql = QStringLiteral("%1 <= 0").arg(bucketSql(field));
        } else {
            m_sql = QStringLiteral("%1 = %2").arg(bucketSql(field), QString::number(m_number));
        }
    }

    bool match(const TrackPointer& pTrack) const override {
        if (!pTrack || m_number < 0) {
            return false;
        }
        const int bucket = trackBucket(pTrack, m_field);
        if (m_number == 0) {
            return bucket <= 0;
        }
        return bucket == m_number;
    }

    QString toSql() const override {
        return m_sql;
    }

  private:
    const CategoryField m_field;
    const int m_number;
    QString m_sql;
};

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

/// The SQL of the tracks that have the tag (a list of track IDs).
QString tagTrackIdsSql(int tagId) {
    return QStringLiteral("SELECT track_id FROM track_tags WHERE tag_id = %1")
            .arg(QString::number(tagId));
}

/// One tag (By Tag step, or a tag of a By Tag (Classic) group): the track
/// has the tag. match() looks the track up in the track IDs of the tag,
/// read once when the node is made; a tag change is written to the
/// database at once, so the SQL and match() agree.
class TagIdNode : public QueryNode {
  public:
    TagIdNode(int tagId, const QSqlDatabase& database)
            : m_sql(QStringLiteral("id IN (%1)").arg(tagTrackIdsSql(tagId))) {
        QSqlQuery query(database);
        query.setForwardOnly(true);
        if (!query.exec(tagTrackIdsSql(tagId))) {
            qWarning() << "TagIdNode:" << query.lastError().text();
            return;
        }
        while (query.next()) {
            m_trackIds.insert(TrackId(query.value(0)));
        }
    }

    bool match(const TrackPointer& pTrack) const override {
        return pTrack && m_trackIds.contains(pTrack->getId());
    }

    QString toSql() const override {
        return m_sql;
    }

  private:
    const QString m_sql;
    QSet<TrackId> m_trackIds;
};

} // namespace

DrillFilter& DrillFilter::append(CategoryField field, const QString& value) {
    m_steps.append(DrillStep{field, value});
    return *this;
}

DrillFilter& DrillFilter::appendTag(int tagId) {
    m_steps.append(DrillStep{CategoryField::Tag, QString::number(tagId)});
    return *this;
}

DrillFilter& DrillFilter::addTagGroup(const QList<int>& tagIds, TagMatch match) {
    if (!tagIds.isEmpty()) {
        m_tagGroups.append(TagGroup{tagIds, match});
    }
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
    case CategoryField::Key:
        return QStringLiteral("key_id");
    case CategoryField::Bpm:
        return QStringLiteral("bpm");
    case CategoryField::Rating:
        return QStringLiteral("rating");
    case CategoryField::Colour:
        return QStringLiteral("color");
    case CategoryField::Year:
        return QStringLiteral("year");
    case CategoryField::Label:
        return QStringLiteral("label");
    case CategoryField::Tag:
        break;
    }
    return QString();
}

std::unique_ptr<QueryNode> drillFilterNode(
        const DrillFilter& filter, const QSqlDatabase& database) {
    auto pAnd = std::make_unique<AndNode>();
    for (const auto& step : filter.steps()) {
        if (step.field == CategoryField::Tag) {
            bool ok = false;
            const int tagId = step.value.toInt(&ok);
            pAnd->addNode(std::make_unique<TagIdNode>(ok ? tagId : -1, database));
        } else if (isNumberField(step.field)) {
            pAnd->addNode(std::make_unique<NumberValueNode>(step.field, step.value, database));
        } else {
            pAnd->addNode(std::make_unique<ExactValueNode>(step.field, step.value, database));
        }
    }
    // By Tag (Classic): within a category every tick (And) or one tick (Or);
    // the categories join by AND.
    for (const auto& group : filter.tagGroups()) {
        std::unique_ptr<GroupNode> pGroup;
        if (group.match == TagMatch::Any) {
            pGroup = std::make_unique<OrNode>();
        } else {
            pGroup = std::make_unique<AndNode>();
        }
        for (int tagId : group.tagIds) {
            pGroup->addNode(std::make_unique<TagIdNode>(tagId, database));
        }
        pAnd->addNode(std::move(pGroup));
    }
    return pAnd;
}

namespace {

/// The values of a number field with their track counts (0 = "(none)").
QList<CategoryValue> numberValues(const QSqlDatabase& database,
        CategoryField field,
        const QString& where,
        KeyUtils::KeyNotation notation) {
    const bool colour = field == CategoryField::Colour;
    QSqlQuery query(database);
    query.setForwardOnly(true);
    if (!query.exec(QStringLiteral("SELECT %1, COUNT(*) FROM library WHERE %2 GROUP BY 1")
                            .arg(colour ? QStringLiteral("color") : bucketSql(field), where))) {
        qWarning() << "categoryValues:" << query.lastError().text();
        return {};
    }
    QHash<int, int> counts;
    int noneCount = 0;
    while (query.next()) {
        const int count = query.value(1).toInt();
        int number = 0;
        if (colour) {
            if (!query.value(0).isNull()) {
                number = dlpColorId(QRgb(query.value(0).toLongLong()));
            }
        } else {
            number = query.value(0).toInt();
        }
        if (number <= 0) {
            noneCount += count;
        } else {
            counts[number] += count;
        }
    }
    QList<int> numbers = counts.keys();
    std::sort(numbers.begin(), numbers.end(), [field, notation](int a, int b) {
        switch (field) {
        case CategoryField::Key: {
            const int orderA = KeyUtils::keyToCircleOfFifthsOrder(
                    static_cast<mixxx::track::io::key::ChromaticKey>(a), notation);
            const int orderB = KeyUtils::keyToCircleOfFifthsOrder(
                    static_cast<mixxx::track::io::key::ChromaticKey>(b), notation);
            return orderA != orderB ? orderA < orderB : a < b;
        }
        case CategoryField::Rating:
            return a > b; // most stars first
        default:
            return a < b;
        }
    });
    QList<CategoryValue> values;
    values.reserve(numbers.size() + 1);
    for (int number : std::as_const(numbers)) {
        values.append(CategoryValue{QString::number(number), counts.value(number)});
    }
    if (noneCount > 0) {
        values.append(CategoryValue{QString(), noneCount});
    }
    return values;
}

} // namespace

QList<CategoryValue> categoryValues(const QSqlDatabase& database,
        CategoryField field,
        const DrillFilter& path,
        KeyUtils::KeyNotation notation) {
    const QString column = categoryColumn(field);
    QString where = QStringLiteral("mixxx_deleted=0");
    if (!path.isEmpty()) {
        const QString pathSql = drillFilterNode(path, database)->toSql();
        if (!pathSql.isEmpty()) {
            where += QStringLiteral(" AND (%1)").arg(pathSql);
        }
    }
    if (isNumberField(field)) {
        return numberValues(database, field, where, notation);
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

QString categoryValueLabel(CategoryField field,
        const QString& value,
        KeyUtils::KeyNotation notation) {
    if (value.isEmpty()) {
        return QObject::tr("(none)");
    }
    const int number = stepNumber(value);
    switch (field) {
    case CategoryField::Key:
        if (number >= 1 && number <= 24) {
            return KeyUtils::keyToString(
                    static_cast<mixxx::track::io::key::ChromaticKey>(number), notation);
        }
        break;
    case CategoryField::Rating:
        if (number >= 1 && number <= 5) {
            return QString(number, QChar(0x2605)) + QString(5 - number, QChar(0x2606));
        }
        break;
    case CategoryField::Colour: {
        // The rekordbox colour names, by ID.
        static const char* const kNames[] = {QT_TRANSLATE_NOOP("CategoryValue", "Pink"),
                QT_TRANSLATE_NOOP("CategoryValue", "Red"),
                QT_TRANSLATE_NOOP("CategoryValue", "Orange"),
                QT_TRANSLATE_NOOP("CategoryValue", "Yellow"),
                QT_TRANSLATE_NOOP("CategoryValue", "Green"),
                QT_TRANSLATE_NOOP("CategoryValue", "Aqua"),
                QT_TRANSLATE_NOOP("CategoryValue", "Blue"),
                QT_TRANSLATE_NOOP("CategoryValue", "Purple")};
        if (number >= 1 && number <= 8) {
            return QCoreApplication::translate("CategoryValue", kNames[number - 1]);
        }
        break;
    }
    case CategoryField::Artist:
    case CategoryField::Album:
    case CategoryField::Genre:
    case CategoryField::Bpm:
    case CategoryField::Year:
    case CategoryField::Tag:
    case CategoryField::Label:
        break;
    }
    return value;
}

TagLevelValues nextTagLevel(const QSqlDatabase& database,
        int fromLevelPosition,
        const DrillFilter& path) {
    // The tracks of the path (deleted tracks left out). The subquery reads
    // only the library table, so the path SQL can name its columns plainly.
    QString tracksSql = QStringLiteral("SELECT id FROM library WHERE mixxx_deleted=0");
    if (!path.isEmpty()) {
        const QString pathSql = drillFilterNode(path, database)->toSql();
        if (!pathSql.isEmpty()) {
            tracksSql += QStringLiteral(" AND (%1)").arg(pathSql);
        }
    }
    QSqlQuery levels(database);
    levels.setForwardOnly(true);
    if (!levels.exec(QStringLiteral("SELECT id, position FROM tag_levels "
                                    "WHERE position >= %1 ORDER BY position")
                             .arg(QString::number(std::max(fromLevelPosition, 0))))) {
        qWarning() << "nextTagLevel:" << levels.lastError().text();
        return TagLevelValues();
    }
    QList<std::pair<int, int>> levelIds; // (id, position)
    while (levels.next()) {
        levelIds.append({levels.value(0).toInt(), levels.value(1).toInt()});
    }
    for (const auto& [levelId, position] : std::as_const(levelIds)) {
        QSqlQuery query(database);
        query.setForwardOnly(true);
        // No bound values: a value text in the path SQL may hold a colon.
        if (!query.exec(QStringLiteral(
                    "SELECT t.id, t.position, t.name FROM tags t WHERE t.level_id = %1 "
                    "AND t.id IN (SELECT tag_id FROM track_tags WHERE track_id IN (%2)) "
                    "ORDER BY t.position")
                                .arg(QString::number(levelId), tracksSql))) {
            qWarning() << "nextTagLevel:" << query.lastError().text();
            return TagLevelValues();
        }
        TagLevelValues values;
        while (query.next()) {
            Tag tag;
            tag.id = query.value(0).toInt();
            tag.levelId = levelId;
            tag.position = query.value(1).toInt();
            tag.name = query.value(2).toString();
            values.tags.append(tag);
        }
        if (!values.tags.isEmpty()) {
            values.levelPosition = position;
            return values;
        }
        // A level with no tag in these tracks is skipped.
    }
    return TagLevelValues();
}

// End of AI-generated text.
