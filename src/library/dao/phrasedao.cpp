// AI-generated (Claude Code). Start of AI-generated text.
#include "library/dao/phrasedao.h"

#include <QSqlQuery>
#include <QtEndian>

#include "library/queryutil.h"
#include "util/logger.h"

namespace mixxx {

namespace {

const Logger kLogger("PhraseDao");

QByteArray gridBlob(const QVector<quint32>& gridMs) {
    QByteArray result(4 * gridMs.size(), Qt::Uninitialized);
    for (int i = 0; i < gridMs.size(); ++i) {
        qToBigEndian<quint32>(gridMs.at(i), result.data() + 4 * i);
    }
    return result;
}

std::optional<QVector<quint32>> gridFromBlob(const QByteArray& blob) {
    if (blob.size() % 4 != 0) {
        return std::nullopt;
    }
    QVector<quint32> result;
    result.reserve(blob.size() / 4);
    for (int i = 0; i < blob.size(); i += 4) {
        result.append(qFromBigEndian<quint32>(blob.constData() + i));
    }
    return result;
}

} // namespace

bool PhraseDao::save(TrackId trackId,
        const rekordbox::AnlzStickPhrases& phrases,
        PhraseSource source) const {
    if (!trackId.isValid()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "INSERT OR REPLACE INTO track_phrases (track_id, source, mood, bank, "
            "phrase_count, end_beat, section, grid) VALUES (:track_id, :source, "
            ":mood, :bank, :phrase_count, :end_beat, :section, :grid)"));
    query.bindValue(QStringLiteral(":track_id"), trackId.toVariant());
    query.bindValue(QStringLiteral(":source"), static_cast<int>(source));
    query.bindValue(QStringLiteral(":mood"), static_cast<int>(phrases.phrases.mood));
    query.bindValue(QStringLiteral(":bank"), static_cast<int>(phrases.phrases.bank));
    query.bindValue(QStringLiteral(":phrase_count"),
            static_cast<int>(phrases.phrases.phrases.size()));
    query.bindValue(QStringLiteral(":end_beat"), static_cast<int>(phrases.phrases.endBeat));
    query.bindValue(QStringLiteral(":section"),
            rekordbox::anlz::phraseSection(phrases.phrases, false));
    query.bindValue(QStringLiteral(":grid"), gridBlob(phrases.gridMs));
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return false;
    }
    return true;
}

std::optional<StoredPhrases> PhraseDao::load(TrackId trackId) const {
    if (!trackId.isValid()) {
        return std::nullopt;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT source, section, grid FROM track_phrases WHERE track_id = :track_id"));
    query.bindValue(QStringLiteral(":track_id"), trackId.toVariant());
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return std::nullopt;
    }
    if (!query.next()) {
        return std::nullopt;
    }
    const std::optional<rekordbox::AnlzPhrases> phrases =
            rekordbox::anlz::phrasesFromSection(query.value(1).toByteArray());
    const std::optional<QVector<quint32>> grid = gridFromBlob(query.value(2).toByteArray());
    if (!phrases || !grid) {
        kLogger.warning() << "The stored phrases of track" << trackId
                          << "cannot be read; they are ignored";
        return std::nullopt;
    }
    StoredPhrases result;
    result.phrases.phrases = *phrases;
    result.phrases.gridMs = *grid;
    result.source = query.value(0).toInt() == static_cast<int>(PhraseSource::Analysed)
            ? PhraseSource::Analysed
            : PhraseSource::Stick;
    return result;
}

bool PhraseDao::remove(TrackId trackId) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM track_phrases WHERE track_id = :track_id"));
    query.bindValue(QStringLiteral(":track_id"), trackId.toVariant());
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return false;
    }
    return true;
}

QString PhraseDao::columnSql(const QString& trackIdSql) {
    return QStringLiteral(
            "(SELECT CASE mood WHEN 1 THEN 'High' WHEN 2 THEN 'Mid' WHEN 3 THEN 'Low' "
            "ELSE '' END || ' (' || phrase_count || ')' FROM track_phrases "
            "WHERE track_phrases.track_id = %1)")
            .arg(trackIdSql);
}

QString phraseColumnText(const rekordbox::AnlzPhrases* pPhrases) {
    if (!pPhrases) {
        return {};
    }
    QString mood;
    switch (pPhrases->mood) {
    case 1:
        mood = QStringLiteral("High");
        break;
    case 2:
        mood = QStringLiteral("Mid");
        break;
    case 3:
        mood = QStringLiteral("Low");
        break;
    default:
        break;
    }
    return QStringLiteral("%1 (%2)").arg(mood).arg(pPhrases->phrases.size());
}

} // namespace mixxx

// End of AI-generated text.
