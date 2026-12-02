// AI-generated (Claude Code). Start of AI-generated text.
#include "library/hotcuebanks/hotcuebankviewmodel.h"

#include <QBuffer>
#include <QImageReader>
#include <QSqlQuery>
#include <QVariant>

#include "library/queryutil.h"
#include "track/cueinfo.h"

namespace {

/// The longest side of stored artwork. Players show small artwork, and a
/// big image makes the library large.
constexpr int kMaxArtworkSide = 500;

/// The colour of a cue row; not valid when the value is not an RGB colour.
QColor colorOf(const QVariant& value) {
    bool ok = false;
    const qlonglong rgb = value.toLongLong(&ok);
    if (!ok || rgb < 0 || rgb > 0xFFFFFF) {
        return QColor();
    }
    return QColor(static_cast<QRgb>(rgb));
}

QString defaultHotCueName(int index) {
    return QStringLiteral("Hot Cue %1").arg(QChar('A' + index));
}

} // namespace

HotCueBankViewModel::HotCueBankViewModel(const QSqlDatabase& database)
        : m_database(database) {
    m_dao.initialize(database);
}

bool HotCueBankViewModel::isVisible(TrackId trackId) const {
    if (!trackId.isValid()) {
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT 1 FROM library WHERE id = :id AND coalesce(mixxx_deleted, 0) = 0"));
    query.bindValue(QStringLiteral(":id"), trackId.toVariant());
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return false;
    }
    return query.next();
}

QString HotCueBankViewModel::titleOf(TrackId trackId) const {
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT l.title, t.filename FROM library l "
            "LEFT JOIN track_locations t ON t.id = l.location WHERE l.id = :id"));
    query.bindValue(QStringLiteral(":id"), trackId.toVariant());
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return {};
    }
    if (!query.next()) {
        return {};
    }
    // A track with no title shows its file name.
    const QString title = query.value(0).toString();
    return title.isEmpty() ? query.value(1).toString() : title;
}

QList<HotCueBank> HotCueBankViewModel::visibleBanks(const QList<HotCueBank>& banks) const {
    QList<HotCueBank> result;
    for (const HotCueBank& bank : banks) {
        if (isVisible(bank.trackId)) {
            result.append(bank);
        }
    }
    return result;
}

QList<HotCueBankList> HotCueBankViewModel::lists(int parentId) const {
    QList<HotCueBankList> result = m_dao.children(parentId);
    for (HotCueBankList& list : result) {
        list.banks = visibleBanks(list.banks);
    }
    return result;
}

int HotCueBankViewModel::createList(const QString& name, int parentId) {
    return m_dao.createList(name, parentId);
}

int HotCueBankViewModel::createFolder(const QString& name, int parentId) {
    return m_dao.createFolder(name, parentId);
}

bool HotCueBankViewModel::rename(int id, const QString& name) {
    return m_dao.renameList(id, name);
}

bool HotCueBankViewModel::remove(int id) {
    return m_dao.deleteList(id);
}

bool HotCueBankViewModel::moveToFolder(int id, int folderId) {
    return m_dao.moveList(id, folderId);
}

void HotCueBankViewModel::addMoveTargets(
        int parentId, int id, QList<HotCueBankList>* pTargets) const {
    const QList<HotCueBankList> children = m_dao.children(parentId);
    for (const HotCueBankList& child : children) {
        // The item itself and everything in it are not targets.
        if (!child.isFolder || child.id == id) {
            continue;
        }
        pTargets->append(child);
        addMoveTargets(child.id, id, pTargets);
    }
}

QList<HotCueBankList> HotCueBankViewModel::moveTargets(int id) const {
    const auto item = m_dao.list(id);
    if (!item) {
        return {};
    }
    QList<HotCueBankList> all;
    addMoveTargets(HotCueBankDao::kTopLevel, id, &all);
    QList<HotCueBankList> result;
    for (const HotCueBankList& target : std::as_const(all)) {
        if (target.id != item->parentId) {
            result.append(target);
        }
    }
    return result;
}

bool HotCueBankViewModel::setArtworkFromFile(int id, const QString& path) {
    QImageReader reader(path);
    reader.setAutoTransform(true);
    QImage image = reader.read();
    if (image.isNull()) {
        return false;
    }
    if (image.width() > kMaxArtworkSide || image.height() > kMaxArtworkSide) {
        image = image.scaled(kMaxArtworkSide,
                kMaxArtworkSide,
                Qt::KeepAspectRatio,
                Qt::SmoothTransformation);
    }
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
        return false;
    }
    return m_dao.setImage(id, png);
}

bool HotCueBankViewModel::clearArtwork(int id) {
    return m_dao.setImage(id, QByteArray());
}

QImage HotCueBankViewModel::artwork(int id) const {
    const auto list = m_dao.list(id);
    if (!list || list->image.isEmpty()) {
        return QImage();
    }
    return QImage::fromData(list->image, "PNG");
}

QList<HotCueBankTrackCue> HotCueBankViewModel::hotCuesOf(TrackId trackId) const {
    QList<HotCueBankTrackCue> result;
    if (!trackId.isValid()) {
        return result;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
            "SELECT hotcue, label, color FROM cues "
            "WHERE track_id = :track_id AND type = :type AND hotcue >= 0 AND hotcue < :count "
            "ORDER BY hotcue"));
    query.bindValue(QStringLiteral(":track_id"), trackId.toVariant());
    query.bindValue(QStringLiteral(":type"), static_cast<int>(mixxx::CueType::HotCue));
    query.bindValue(QStringLiteral(":count"), HotCueBankDao::kSlotCount);
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return result;
    }
    while (query.next()) {
        HotCueBankTrackCue cue;
        cue.index = query.value(0).toInt();
        if (!result.isEmpty() && result.last().index == cue.index) {
            continue;
        }
        cue.label = query.value(1).toString();
        cue.color = colorOf(query.value(2));
        result.append(cue);
    }
    return result;
}

QList<HotCueBankPad> HotCueBankViewModel::pads(int listId) const {
    const auto list = m_dao.list(listId);
    if (!list || list->isFolder) {
        return {};
    }
    QList<HotCueBankPad> result;
    for (int slot = 0; slot < HotCueBankDao::kSlotCount; ++slot) {
        HotCueBankPad pad;
        pad.slot = slot;
        pad.letter = QChar('A' + slot);
        result.append(pad);
    }
    for (const HotCueBank& bank : visibleBanks(list->banks)) {
        if (bank.slot < 0 || bank.slot >= HotCueBankDao::kSlotCount) {
            continue;
        }
        HotCueBankPad& pad = result[bank.slot];
        pad.trackId = bank.trackId;
        pad.title = titleOf(bank.trackId);
        pad.hotCueIndex = bank.hotCueIndex;
        pad.hotCueName = defaultHotCueName(bank.hotCueIndex);
        // A hot cue that the track does not have now shows its letter and
        // the grey of an empty pad.
        for (const HotCueBankTrackCue& cue : hotCuesOf(bank.trackId)) {
            if (cue.index == bank.hotCueIndex) {
                if (!cue.label.isEmpty()) {
                    pad.hotCueName = cue.label;
                }
                pad.color = cue.color;
            }
        }
    }
    return result;
}

bool HotCueBankViewModel::assignTrack(int listId, int slot, TrackId trackId) {
    if (!isVisible(trackId)) {
        return false;
    }
    const QList<HotCueBankTrackCue> cues = hotCuesOf(trackId);
    if (cues.isEmpty()) {
        return false;
    }
    return m_dao.setBank(listId, slot, trackId, cues.first().index);
}

bool HotCueBankViewModel::pickHotCue(int listId, int slot, int hotCueIndex) {
    const QList<HotCueBankPad> current = pads(listId);
    if (slot < 0 || slot >= current.size() || current[slot].isEmpty()) {
        return false;
    }
    const TrackId trackId = current[slot].trackId;
    for (const HotCueBankTrackCue& cue : hotCuesOf(trackId)) {
        if (cue.index == hotCueIndex) {
            return m_dao.setBank(listId, slot, trackId, hotCueIndex);
        }
    }
    return false;
}

bool HotCueBankViewModel::clearPad(int listId, int slot) {
    return m_dao.clearBank(listId, slot);
}

// End of AI-generated text.
