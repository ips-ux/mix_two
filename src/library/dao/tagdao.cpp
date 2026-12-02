// AI-generated (Claude Code). Start of AI-generated text.
#include "library/dao/tagdao.h"

#include <QSqlQuery>
#include <QVariant>

#include "library/queryutil.h"

namespace {

bool execOrLog(QSqlQuery& query) {
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return false;
    }
    return true;
}

/// "1,2,3" for an SQL IN list. Track IDs are numbers, so this is safe.
QString idList(const QList<TrackId>& trackIds) {
    QStringList ids;
    ids.reserve(trackIds.size());
    for (const auto& trackId : trackIds) {
        ids.append(trackId.toString());
    }
    return ids.join(QLatin1Char(','));
}

Tag tagFromQuery(const QSqlQuery& query) {
    Tag tag;
    tag.id = query.value(0).toInt();
    tag.levelId = query.value(1).toInt();
    tag.position = query.value(2).toInt();
    tag.name = query.value(3).toString();
    return tag;
}

} // namespace

// static
QStringList TagDao::defaultLevelNames() {
    // The same names as the rows that the schema writes for a new library.
    return {QStringLiteral("Genre"),
            QStringLiteral("Components"),
            QStringLiteral("Situation"),
            QStringLiteral("Level 4")};
}

QList<TagLevel> TagDao::levels() const {
    QList<TagLevel> result;
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT id, position, name FROM tag_levels ORDER BY position"));
    if (!execOrLog(query)) {
        return result;
    }
    while (query.next()) {
        TagLevel level;
        level.id = query.value(0).toInt();
        level.position = query.value(1).toInt();
        level.name = query.value(2).toString();
        result.append(level);
    }
    return result;
}

std::optional<TagLevel> TagDao::level(int id) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT position, name FROM tag_levels WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!execOrLog(query) || !query.next()) {
        return std::nullopt;
    }
    TagLevel level;
    level.id = id;
    level.position = query.value(0).toInt();
    level.name = query.value(1).toString();
    return level;
}

bool TagDao::levelNameIsFree(const QString& name, int exceptId) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT 1 FROM tag_levels WHERE name = :name AND id != :id"));
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":id"), exceptId);
    return execOrLog(query) && !query.next();
}

int TagDao::createLevel(const QString& name) {
    if (name.trimmed().isEmpty() || !levelNameIsFree(name, -1)) {
        return -1;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "INSERT INTO tag_levels (position, name) "
            "SELECT coalesce(max(position) + 1, 0), :name FROM tag_levels"));
    query.bindValue(QStringLiteral(":name"), name);
    if (!execOrLog(query)) {
        return -1;
    }
    return query.lastInsertId().toInt();
}

bool TagDao::renameLevel(int id, const QString& name) {
    if (name.trimmed().isEmpty() || !level(id) || !levelNameIsFree(name, id)) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE tag_levels SET name = :name WHERE id = :id"));
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":id"), id);
    return execOrLog(query);
}

bool TagDao::deleteLevel(int id) {
    const auto oldLevel = level(id);
    if (!oldLevel) {
        return false;
    }
    ScopedTransaction transaction(m_database);
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "DELETE FROM track_tags WHERE tag_id IN "
            "(SELECT id FROM tags WHERE level_id = :id)"));
    query.bindValue(QStringLiteral(":id"), id);
    bool ok = execOrLog(query);
    if (ok) {
        query.prepare(QStringLiteral("DELETE FROM tags WHERE level_id = :id"));
        query.bindValue(QStringLiteral(":id"), id);
        ok = execOrLog(query);
    }
    if (ok) {
        query.prepare(QStringLiteral("DELETE FROM tag_levels WHERE id = :id"));
        query.bindValue(QStringLiteral(":id"), id);
        ok = execOrLog(query);
    }
    if (ok) {
        // The levels after it move up.
        query.prepare(QStringLiteral(
                "UPDATE tag_levels SET position = position - 1 WHERE position > :position"));
        query.bindValue(QStringLiteral(":position"), oldLevel->position);
        ok = execOrLog(query);
    }
    if (!ok) {
        transaction.rollback();
        return false;
    }
    return transaction.commit();
}

bool TagDao::moveLevel(int id, int position) {
    const auto oldLevel = level(id);
    if (!oldLevel) {
        return false;
    }
    QList<TagLevel> ordered = levels();
    if (position < 0 || position >= ordered.size()) {
        return false;
    }
    ordered.move(oldLevel->position, position);
    ScopedTransaction transaction(m_database);
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE tag_levels SET position = :position WHERE id = :id"));
    for (int i = 0; i < ordered.size(); ++i) {
        query.bindValue(QStringLiteral(":position"), i);
        query.bindValue(QStringLiteral(":id"), ordered[i].id);
        if (!execOrLog(query)) {
            transaction.rollback();
            return false;
        }
    }
    return transaction.commit();
}

QList<Tag> TagDao::tags(int levelId) const {
    QList<Tag> result;
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT id, level_id, position, name FROM tags "
            "WHERE level_id = :level_id ORDER BY position"));
    query.bindValue(QStringLiteral(":level_id"), levelId);
    if (!execOrLog(query)) {
        return result;
    }
    while (query.next()) {
        result.append(tagFromQuery(query));
    }
    return result;
}

std::optional<Tag> TagDao::tag(int id) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT id, level_id, position, name FROM tags WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!execOrLog(query) || !query.next()) {
        return std::nullopt;
    }
    return tagFromQuery(query);
}

bool TagDao::tagNameIsFree(int levelId, const QString& name, int exceptId) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT 1 FROM tags WHERE level_id = :level_id AND name = :name AND id != :id"));
    query.bindValue(QStringLiteral(":level_id"), levelId);
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":id"), exceptId);
    return execOrLog(query) && !query.next();
}

int TagDao::createTag(int levelId, const QString& name) {
    if (name.trimmed().isEmpty() || !level(levelId) || !tagNameIsFree(levelId, name, -1)) {
        return -1;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "INSERT INTO tags (level_id, name, position) "
            "SELECT :level_id, :name, coalesce(max(position) + 1, 0) "
            "FROM tags WHERE level_id = :level_id2"));
    query.bindValue(QStringLiteral(":level_id"), levelId);
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":level_id2"), levelId);
    if (!execOrLog(query)) {
        return -1;
    }
    return query.lastInsertId().toInt();
}

bool TagDao::renameTag(int id, const QString& name) {
    const auto oldTag = tag(id);
    if (name.trimmed().isEmpty() || !oldTag || !tagNameIsFree(oldTag->levelId, name, id)) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE tags SET name = :name WHERE id = :id"));
    query.bindValue(QStringLiteral(":name"), name);
    query.bindValue(QStringLiteral(":id"), id);
    return execOrLog(query);
}

bool TagDao::deleteTag(int id) {
    const auto oldTag = tag(id);
    if (!oldTag) {
        return false;
    }
    ScopedTransaction transaction(m_database);
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM track_tags WHERE tag_id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    bool ok = execOrLog(query);
    if (ok) {
        query.prepare(QStringLiteral("DELETE FROM tags WHERE id = :id"));
        query.bindValue(QStringLiteral(":id"), id);
        ok = execOrLog(query);
    }
    if (ok) {
        // The tags after it move up.
        query.prepare(QStringLiteral(
                "UPDATE tags SET position = position - 1 "
                "WHERE level_id = :level_id AND position > :position"));
        query.bindValue(QStringLiteral(":level_id"), oldTag->levelId);
        query.bindValue(QStringLiteral(":position"), oldTag->position);
        ok = execOrLog(query);
    }
    if (!ok) {
        transaction.rollback();
        return false;
    }
    return transaction.commit();
}

bool TagDao::writeTagPositions(const QList<Tag>& ordered, int levelId) {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "UPDATE tags SET level_id = :level_id, position = :position WHERE id = :id"));
    for (int i = 0; i < ordered.size(); ++i) {
        query.bindValue(QStringLiteral(":level_id"), levelId);
        query.bindValue(QStringLiteral(":position"), i);
        query.bindValue(QStringLiteral(":id"), ordered[i].id);
        if (!execOrLog(query)) {
            return false;
        }
    }
    return true;
}

bool TagDao::moveTag(int id, int levelId, int position) {
    const auto oldTag = tag(id);
    if (!oldTag || !level(levelId)) {
        return false;
    }
    QList<Tag> source = tags(oldTag->levelId);
    int sourceIndex = -1;
    for (int i = 0; i < source.size(); ++i) {
        if (source[i].id == id) {
            sourceIndex = i;
            break;
        }
    }
    if (sourceIndex < 0) {
        return false;
    }
    if (levelId == oldTag->levelId) {
        if (position < 0 || position >= source.size()) {
            return false;
        }
        source.move(sourceIndex, position);
        ScopedTransaction transaction(m_database);
        if (!writeTagPositions(source, levelId)) {
            transaction.rollback();
            return false;
        }
        return transaction.commit();
    }
    QList<Tag> target = tags(levelId);
    if (position < 0 || position > target.size() ||
            !tagNameIsFree(levelId, oldTag->name, id)) {
        return false;
    }
    target.insert(position, source.takeAt(sourceIndex));
    ScopedTransaction transaction(m_database);
    if (!writeTagPositions(source, oldTag->levelId) ||
            !writeTagPositions(target, levelId)) {
        transaction.rollback();
        return false;
    }
    return transaction.commit();
}

bool TagDao::setTrackTag(const QList<TrackId>& trackIds, int tagId, bool on) {
    if (!tag(tagId)) {
        return false;
    }
    ScopedTransaction transaction(m_database);
    QSqlQuery query(m_database);
    query.prepare(on
                    ? QStringLiteral("INSERT OR IGNORE INTO track_tags (track_id, tag_id) "
                                     "VALUES (:track_id, :tag_id)")
                    : QStringLiteral("DELETE FROM track_tags "
                                     "WHERE track_id = :track_id AND tag_id = :tag_id"));
    for (const auto& trackId : trackIds) {
        query.bindValue(QStringLiteral(":track_id"), trackId.toVariant());
        query.bindValue(QStringLiteral(":tag_id"), tagId);
        if (!execOrLog(query)) {
            transaction.rollback();
            return false;
        }
    }
    return transaction.commit();
}

QList<Tag> TagDao::tagsOfTrack(TrackId trackId) const {
    QList<Tag> result;
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT t.id, t.level_id, t.position, t.name FROM track_tags tt "
            "JOIN tags t ON t.id = tt.tag_id "
            "JOIN tag_levels l ON l.id = t.level_id "
            "WHERE tt.track_id = :track_id ORDER BY l.position, t.position"));
    query.bindValue(QStringLiteral(":track_id"), trackId.toVariant());
    if (!execOrLog(query)) {
        return result;
    }
    while (query.next()) {
        result.append(tagFromQuery(query));
    }
    return result;
}

bool TagDao::removeTracks(const QList<TrackId>& trackIds) {
    if (trackIds.isEmpty()) {
        return true;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM track_tags WHERE track_id IN (%1)")
                    .arg(idList(trackIds)));
    return execOrLog(query);
}

int TagDao::trackCountOfTag(int tagId) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM track_tags WHERE tag_id = :id"));
    query.bindValue(QStringLiteral(":id"), tagId);
    if (!execOrLog(query) || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

int TagDao::trackCountOfLevel(int levelId) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT COUNT(DISTINCT tt.track_id) FROM track_tags tt "
            "JOIN tags t ON t.id = tt.tag_id WHERE t.level_id = :id"));
    query.bindValue(QStringLiteral(":id"), levelId);
    if (!execOrLog(query) || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

QHash<int, int> TagDao::trackCountsOfTags(const QList<TrackId>& trackIds) const {
    QHash<int, int> result;
    if (trackIds.isEmpty()) {
        return result;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT tag_id, COUNT(*) FROM track_tags "
            "WHERE track_id IN (%1) GROUP BY tag_id")
                    .arg(idList(trackIds)));
    if (!execOrLog(query)) {
        return result;
    }
    while (query.next()) {
        result.insert(query.value(0).toInt(), query.value(1).toInt());
    }
    return result;
}

// static
QString TagDao::columnSql(int levelPosition, const QString& trackIdSql) {
    // The inner ORDER BY gives group_concat the tag order.
    return QStringLiteral(
            "(SELECT group_concat(name, ', ') FROM "
            "(SELECT t.name AS name FROM track_tags tt "
            "JOIN tags t ON t.id = tt.tag_id "
            "JOIN tag_levels l ON l.id = t.level_id "
            "WHERE tt.track_id = %1 AND l.position = %2 "
            "ORDER BY t.position))")
            .arg(trackIdSql, QString::number(levelPosition));
}

namespace {

/// The tracks of tags of the level at a place (-1: of every level).
QString trackIdsOfTagsSql(int levelPosition, const QString& whereSql) {
    QString sql = QStringLiteral(
            "SELECT DISTINCT tt.track_id FROM track_tags tt "
            "JOIN tags t ON t.id = tt.tag_id ");
    if (levelPosition >= 0) {
        sql += QStringLiteral(
                "JOIN tag_levels l ON l.id = t.level_id AND l.position = %1 ")
                       .arg(levelPosition);
    }
    if (!whereSql.isEmpty()) {
        sql += QStringLiteral("WHERE ") + whereSql + QLatin1Char(' ');
    }
    return sql + QStringLiteral("ORDER BY tt.track_id");
}

std::vector<TrackId> trackIdsOfQuery(const QSqlDatabase& database, const QString& sql) {
    std::vector<TrackId> result;
    QSqlQuery query(database);
    if (!query.exec(sql)) {
        LOG_FAILED_QUERY(query);
        return result;
    }
    while (query.next()) {
        result.push_back(TrackId(query.value(0)));
    }
    return result;
}

} // namespace

QString TagDao::trackIdsByTagNameSql(
        int levelPosition, const QString& name, bool exact) const {
    // LIKE ignores the case of ASCII letters. The name's own % and _ are
    // plain characters.
    QString pattern = name;
    pattern.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    pattern.replace(QLatin1Char('%'), QStringLiteral("\\%"));
    pattern.replace(QLatin1Char('_'), QStringLiteral("\\_"));
    if (!exact) {
        pattern = QLatin1Char('%') + pattern + QLatin1Char('%');
    }
    FieldEscaper escaper(m_database);
    return trackIdsOfTagsSql(levelPosition,
            QStringLiteral("t.name LIKE %1 ESCAPE '\\'").arg(escaper.escapeString(pattern)));
}

std::vector<TrackId> TagDao::trackIdsByTagName(
        int levelPosition, const QString& name, bool exact) const {
    return trackIdsOfQuery(m_database, trackIdsByTagNameSql(levelPosition, name, exact));
}

// static
QString TagDao::trackIdsWithTagSql(int levelPosition) {
    return trackIdsOfTagsSql(levelPosition, QString());
}

std::vector<TrackId> TagDao::trackIdsWithTag(int levelPosition) const {
    return trackIdsOfQuery(m_database, trackIdsWithTagSql(levelPosition));
}

// End of AI-generated text.
