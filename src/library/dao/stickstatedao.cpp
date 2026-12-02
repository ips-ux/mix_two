// AI-generated (Claude Code). Start of AI-generated text.
#include "library/dao/stickstatedao.h"

#include <QSqlQuery>
#include <QVariant>

#include "library/queryutil.h"

namespace {

constexpr int kKindTrack = 0;
constexpr int kKindHistory = 1;

/// A stick of rekordbox can have no device name: then the volume alone is the
/// key. The column is NOT NULL, and a null text binds as NULL, so a null name
/// is the empty text.
QString deviceNameOf(const StickStateKey& key) {
    return key.deviceName.isNull() ? QStringLiteral("") : key.deviceName;
}

} // namespace

bool StickStateDao::recordTracks(const StickStateKey& key, const QList<StickTrackState>& tracks) {
    ScopedTransaction transaction(m_database);
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "INSERT OR REPLACE INTO stick_state "
            "(volume, device_name, kind, item, anlz_hash, cue_hash, tag_hash, mark) "
            "VALUES (:volume, :device_name, :kind, :item, :anlz_hash, :cue_hash, :tag_hash, "
            ":mark)"));
    for (const StickTrackState& track : tracks) {
        query.bindValue(QStringLiteral(":volume"), key.volume);
        query.bindValue(QStringLiteral(":device_name"), deviceNameOf(key));
        query.bindValue(QStringLiteral(":kind"), kKindTrack);
        query.bindValue(QStringLiteral(":item"), track.stickPath);
        query.bindValue(QStringLiteral(":anlz_hash"), track.anlzHash);
        query.bindValue(QStringLiteral(":cue_hash"), track.cueHash);
        query.bindValue(QStringLiteral(":tag_hash"), track.tagHash);
        query.bindValue(QStringLiteral(":mark"), static_cast<int>(track.mark));
        if (!query.exec()) {
            LOG_FAILED_QUERY(query);
            transaction.rollback();
            return false;
        }
    }
    return transaction.commit();
}

bool StickStateDao::recordHistories(const StickStateKey& key, const QStringList& names) {
    ScopedTransaction transaction(m_database);
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "INSERT OR IGNORE INTO stick_state (volume, device_name, kind, item) "
            "VALUES (:volume, :device_name, :kind, :item)"));
    for (const QString& name : names) {
        query.bindValue(QStringLiteral(":volume"), key.volume);
        query.bindValue(QStringLiteral(":device_name"), deviceNameOf(key));
        query.bindValue(QStringLiteral(":kind"), kKindHistory);
        query.bindValue(QStringLiteral(":item"), name);
        if (!query.exec()) {
            LOG_FAILED_QUERY(query);
            transaction.rollback();
            return false;
        }
    }
    return transaction.commit();
}

QList<StickTrackState> StickStateDao::tracks(const StickStateKey& key) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT item, anlz_hash, cue_hash, tag_hash, mark FROM stick_state "
            "WHERE volume = :volume AND device_name = :device_name AND kind = :kind "
            "ORDER BY item"));
    query.bindValue(QStringLiteral(":volume"), key.volume);
    query.bindValue(QStringLiteral(":device_name"), deviceNameOf(key));
    query.bindValue(QStringLiteral(":kind"), kKindTrack);
    QList<StickTrackState> result;
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return result;
    }
    while (query.next()) {
        StickTrackState track;
        track.stickPath = query.value(0).toString();
        track.anlzHash = query.value(1).toByteArray();
        track.cueHash = query.value(2).toByteArray();
        track.tagHash = query.value(3).toByteArray();
        const int mark = query.value(4).toInt();
        track.mark = mark == static_cast<int>(StickStateMark::Taken)
                ? StickStateMark::Taken
                : mark == static_cast<int>(StickStateMark::Declined)
                ? StickStateMark::Declined
                : StickStateMark::Exported;
        result.append(track);
    }
    return result;
}

QSet<QString> StickStateDao::seenHistories(const StickStateKey& key) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT item FROM stick_state "
            "WHERE volume = :volume AND device_name = :device_name AND kind = :kind"));
    query.bindValue(QStringLiteral(":volume"), key.volume);
    query.bindValue(QStringLiteral(":device_name"), deviceNameOf(key));
    query.bindValue(QStringLiteral(":kind"), kKindHistory);
    QSet<QString> result;
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return result;
    }
    while (query.next()) {
        result.insert(query.value(0).toString());
    }
    return result;
}
QHash<QString, StickRecord> StickStateDao::recordsOfVolume(const QString& volume) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT DISTINCT device_name FROM stick_state WHERE volume = :volume"));
    query.bindValue(QStringLiteral(":volume"), volume);
    QHash<QString, StickRecord> result;
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return result;
    }
    QStringList deviceNames;
    while (query.next()) {
        deviceNames.append(query.value(0).toString());
    }
    for (const QString& deviceName : std::as_const(deviceNames)) {
        const StickStateKey key{volume, deviceName};
        result.insert(deviceName, StickRecord{tracks(key), seenHistories(key)});
    }
    return result;
}
// End of AI-generated text.
