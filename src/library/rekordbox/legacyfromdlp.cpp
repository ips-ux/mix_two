// AI-generated (Claude Code). Start of AI-generated text.

#include "library/rekordbox/legacyfromdlp.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSaveFile>
#include <algorithm>
#include <limits>
#include <utility>

#include "library/rekordbox/devicelibraryplusdb.h"
#include "library/rekordbox/devicelibraryplusdbsql.h"

namespace mixxx::rekordbox {

namespace {

using dlpsql::NamedStatement;
using IdMap = QHash<qint64, quint32>;

quint32 addId(IdMap& ids, qint64 sourceId) {
    const quint32 id = static_cast<quint32>(ids.size() + 1);
    ids.insert(sourceId, id);
    return id;
}

quint32 reference(const NamedStatement& query, int column, const IdMap& ids) {
    return query.columnIsNull(column) ? 0 : ids.value(query.columnInt(column));
}

quint32 number(const NamedStatement& query,
        int column,
        bool* pClamped = nullptr,
        quint32 max = std::numeric_limits<quint32>::max()) {
    const qint64 value = query.columnInt(column);
    const qint64 bounded = std::clamp<qint64>(value, 0, max);
    if (pClamped && value != bounded) {
        *pClamped = true;
    }
    return static_cast<quint32>(bounded);
}

/// An ISRC has 12 characters. The limit leaves space for other spellings and
/// is much smaller than a row of the Device Library.
constexpr int kMaxIsrcLength = 255;

/// True if the Device Library can store the ISRC: ASCII text without a NUL,
/// not longer than kMaxIsrcLength.
bool isUsableIsrc(const QString& isrc) {
    if (isrc.size() > kMaxIsrcLength) {
        return false;
    }
    for (const QChar character : isrc) {
        if (character.unicode() == 0 || character.unicode() > 0x7f) {
            return false;
        }
    }
    return true;
}

// AI-generated (Claude Code). Start of AI-generated text.
/// An ID of 32 bits, or 0 when the value does not fit.
quint32 idOrZero(const NamedStatement& query, int column) {
    const qint64 value = query.columnInt(column);
    return value > 0 && value <= std::numeric_limits<quint32>::max()
            ? static_cast<quint32>(value)
            : 0;
}
// End of AI-generated text.

class LibraryReader {
  public:
    LibraryReader(sqlite3* pDb, QString* pError)
            : m_pDb(pDb), m_pError(pError) {
    }

    template<typename ReadRow>
    bool read(const char* sql, ReadRow readRow) const {
        NamedStatement query(m_pDb, sql);
        for (;;) {
            switch (query.step()) {
            case NamedStatement::Result::Row:
                if (!readRow(query)) {
                    return missingReference();
                }
                break;
            case NamedStatement::Result::Done:
                return true;
            case NamedStatement::Result::Error:
                if (m_pError) {
                    *m_pError = QCoreApplication::translate("DeviceLibraryPlus",
                            "Mix Two cannot read Device Library Plus: %1")
                                        .arg(query.error());
                }
                return false;
            }
        }
    }

    template<typename Row>
    bool readNamed(const char* sql, QList<Row>& rows, IdMap& ids) const {
        return read(sql, [&](const NamedStatement& query) {
            rows.append(Row{addId(ids, query.columnInt(0)), query.columnText(1)});
            return true;
        });
    }

    template<typename Entry>
    bool readEntries(const char* sql,
            const IdMap& listIds,
            const IdMap& trackIds,
            QList<Entry>& entries) const {
        quint32 previousListId = 0;
        quint32 index = 0;
        return read(sql, [&](const NamedStatement& query) {
            const quint32 listId = reference(query, 0, listIds);
            const quint32 trackId = reference(query, 1, trackIds);
            if (listId == 0 || trackId == 0) {
                return false;
            }
            if (listId != previousListId) {
                previousListId = listId;
                index = 0;
            }
            entries.append(Entry{listId, trackId, ++index});
            return true;
        });
    }

    bool missingReference() const {
        if (m_pError) {
            *m_pError = QCoreApplication::translate("DeviceLibraryPlus",
                    "A list in Device Library Plus refers to a missing row.");
        }
        return false;
    }

  private:
    sqlite3* const m_pDb;
    QString* const m_pError;
};

} // namespace

std::optional<LegacyLibrary> legacyFromDlp(
        const DeviceLibraryPlusDb& db, QString* pError, int* pClampedTracks) {
    if (pError) {
        pError->clear();
    }
    const LibraryReader reader(db.handle(), pError);
    LegacyLibrary library;
    int clampedTracks = 0;
    constexpr quint32 kMax16 = std::numeric_limits<quint16>::max();
    IdMap artists, albums, genres, keys, labels, colors, artwork, tracks, playlists, histories;

    if (!reader.readNamed("SELECT artist_id, name FROM artist ORDER BY artist_id",
                library.artists,
                artists) ||
            !reader.readNamed("SELECT genre_id, name FROM genre ORDER BY genre_id",
                    library.genres,
                    genres) ||
            !reader.readNamed("SELECT key_id, name FROM key ORDER BY key_id", library.keys, keys) ||
            !reader.readNamed("SELECT label_id, name FROM label ORDER BY label_id",
                    library.labels,
                    labels) ||
            !reader.readNamed("SELECT color_id, name FROM color ORDER BY color_id",
                    library.colors,
                    colors) ||
            !reader.readNamed("SELECT image_id, path FROM image ORDER BY image_id",
                    library.artwork,
                    artwork) ||
            !reader.read("SELECT album_id, artist_id, name FROM album ORDER BY album_id",
                    [&](const NamedStatement& query) {
                        library.albums.append(LegacyAlbum{
                                addId(albums, query.columnInt(0)),
                                reference(query, 1, artists),
                                query.columnText(2)});
                        return true;
                    })) {
        return std::nullopt;
    }

    if (!reader.read(
                "SELECT content_id, title, artist_id_artist, artist_id_composer, "
                "artist_id_originalArtist, artist_id_remixer, album_id, genre_id, label_id, "
                "key_id, color_id, image_id, bpmx100, length, rating, releaseYear, trackNo, "
                "discNo, djPlayCount, bitrate, samplingRate, bitDepth, fileSize, fileType, "
                "path, fileName, analysisDataFilePath, dateCreated, dateAdded, releaseDate, "
                "subtitle, djComment, isrc, kuvoDeliveryComment, isHotCueAutoLoadOn, "
                "masterContentId, masterDbId "
                "FROM content ORDER BY content_id",
                [&](const NamedStatement& query) {
                    LegacyTrack track;
                    track.id = addId(tracks, query.columnInt(0));
                    track.title = query.columnText(1);
                    track.artistId = reference(query, 2, artists);
                    track.composerId = reference(query, 3, artists);
                    track.originalArtistId = reference(query, 4, artists);
                    track.remixerId = reference(query, 5, artists);
                    track.albumId = reference(query, 6, albums);
                    track.genreId = reference(query, 7, genres);
                    track.labelId = reference(query, 8, labels);
                    track.keyId = reference(query, 9, keys);
                    track.colorId = reference(query, 10, colors);
                    track.artworkId = reference(query, 11, artwork);
                    bool clamped = track.colorId > 8;
                    if (clamped) {
                        track.colorId = 0;
                    }
                    track.tempo = number(query, 12, &clamped);
                    track.duration = number(query, 13, &clamped, kMax16);
                    track.rating = number(query, 14, &clamped, 5);
                    track.year = number(query, 15, &clamped, kMax16);
                    track.trackNumber = number(query, 16, &clamped);
                    track.discNumber = number(query, 17, &clamped, kMax16);
                    track.playCount = number(query, 18, &clamped, kMax16);
                    track.bitrate = number(query, 19, &clamped);
                    track.sampleRate = number(query, 20, &clamped);
                    track.sampleDepth = number(query, 21, &clamped, kMax16);
                    track.fileSize = number(query, 22, &clamped);
                    track.fileType = number(query, 23, &clamped, kMax16);
                    track.isrc = query.columnText(32);
                    // The Device Library refuses an ISRC that is not short
                    // ASCII text. A bad ISRC is removed, not the library.
                    if (!isUsableIsrc(track.isrc)) {
                        track.isrc.clear();
                        clamped = true;
                    }
                    if (clamped) {
                        ++clampedTracks;
                    }
                    track.filePath = query.columnText(24);
                    track.fileName = query.columnText(25);
                    track.analyzePath = query.columnText(26);
                    track.analyzeDate = query.columnText(27);
                    track.dateAdded = query.columnText(28);
                    track.releaseDate = query.columnText(29);
                    track.mixName = query.columnText(30);
                    track.comment = query.columnText(31);
                    track.message = query.columnText(33);
                    track.autoLoadHotCues = query.columnIsNull(34) || query.columnInt(34) != 0;
                    track.masterContentId = idOrZero(query, 35);
                    track.masterDbId = idOrZero(query, 36);
                    library.tracks.append(std::move(track));
                    return true;
                })) {
        return std::nullopt;
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    if (!reader.read("SELECT deviceName, myTagMasterDBID FROM property LIMIT 1",
                [&](const NamedStatement& query) {
                    library.deviceName = query.columnText(0);
                    library.myTagMasterDbId = idOrZero(query, 1);
                    return true;
                })) {
        return std::nullopt;
    }
    // End of AI-generated text.

    // Map parents after all nodes have IDs. A NULL parent and 0 both mean the root.
    QList<qint64> parentIds;
    if (!reader.read(
                "SELECT playlist_id, playlist_id_parent, attribute, name, "
                "ROW_NUMBER() OVER (PARTITION BY COALESCE(playlist_id_parent, 0) "
                "ORDER BY sequenceNo, playlist_id) - 1 FROM playlist ORDER BY playlist_id",
                [&](const NamedStatement& query) {
                    library.playlists.append(LegacyPlaylistNode{
                            addId(playlists, query.columnInt(0)),
                            0,
                            number(query, 4),
                            query.columnInt(2) == 1,
                            query.columnText(3)});
                    parentIds.append(query.columnInt(1));
                    return true;
                })) {
        return std::nullopt;
    }
    for (qsizetype i = 0; i < parentIds.size(); ++i) {
        if (parentIds[i] != 0) {
            const quint32 parentId = playlists.value(parentIds[i]);
            if (parentId == 0) {
                reader.missingReference();
                return std::nullopt;
            }
            library.playlists[i].parentId = parentId;
        }
    }

    if (!reader.readEntries(
                "SELECT playlist_id, content_id FROM playlist_content "
                "ORDER BY playlist_id, sequenceNo, rowid",
                playlists,
                tracks,
                library.playlistEntries) ||
            !reader.readNamed("SELECT history_id, name FROM history ORDER BY sequenceNo, history_id",
                    library.historyPlaylists,
                    histories) ||
            !reader.readEntries(
                    "SELECT entry.history_id, entry.content_id FROM history_content AS entry "
                    "LEFT JOIN history ON history.history_id = entry.history_id "
                    "ORDER BY history.sequenceNo, entry.history_id, entry.sequenceNo, entry.rowid",
                    histories,
                    tracks,
                    library.historyEntries)) {
        return std::nullopt;
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // My Tag for `exportExt.pdb`: the categories 1-4 (parent 0) and their
    // tags. Positions count from 0 in `sequenceNo` order. A tag ID that does
    // not fit in 32 bits gets a new ID; other IDs stay, as rekordbox uses the
    // same IDs in both files.
    QHash<qint64, quint32> tagIds;
    QList<qint64> tagParents;
    QList<qint64> tagSourceIds;
    if (!reader.read(
                "SELECT myTag_id, COALESCE(myTag_id_parent, 0), name, "
                "ROW_NUMBER() OVER (PARTITION BY COALESCE(myTag_id_parent, 0) "
                "ORDER BY sequenceNo, myTag_id) - 1 FROM myTag ORDER BY myTag_id",
                [&](const NamedStatement& query) {
                    const qint64 parent = query.columnInt(1);
                    const qint64 id = query.columnInt(0);
                    if (parent == 0 && (id < 1 || id > 4)) {
                        return true; // Only the four categories of rekordbox.
                    }
                    LegacyTag tag;
                    tag.position = number(query, 3);
                    tag.name = query.columnText(2);
                    library.tags.append(tag);
                    tagParents.append(parent);
                    tagSourceIds.append(id);
                    return true;
                })) {
        return std::nullopt;
    }
    quint32 nextTagId = 4;
    for (const qint64 id : std::as_const(tagSourceIds)) {
        if (id > 0 && id <= std::numeric_limits<quint32>::max()) {
            nextTagId = std::max(nextTagId, static_cast<quint32>(id));
        }
    }
    QList<LegacyTag> tags;
    for (qsizetype i = 0; i < library.tags.size(); ++i) {
        const qint64 id = tagSourceIds[i];
        const qint64 parent = tagParents[i];
        LegacyTag tag = library.tags[i];
        if (parent != 0 && (parent < 1 || parent > 4 || !tagSourceIds.contains(parent))) {
            continue; // A tag that is not in one of the four categories.
        }
        if (id > 0 && id <= std::numeric_limits<quint32>::max()) {
            tag.id = static_cast<quint32>(id);
        } else if (nextTagId < std::numeric_limits<quint32>::max()) {
            tag.id = ++nextTagId;
        } else {
            continue;
        }
        tag.categoryId = static_cast<quint32>(parent);
        if (parent != 0) {
            tagIds.insert(id, tag.id);
        }
        tags.append(tag);
    }
    library.tags = tags;
    if (!reader.read("SELECT myTag_id, content_id FROM myTag_content ORDER BY content_id, myTag_id",
                [&](const NamedStatement& query) {
                    const quint32 tagId = tagIds.value(query.columnInt(0));
                    const quint32 trackId = tracks.value(query.columnInt(1));
                    // Links to a category, or to a row that is not written, are dropped.
                    if (tagId != 0 && trackId != 0) {
                        library.tagLinks.append(LegacyTagLink{trackId, tagId});
                    }
                    return true;
                })) {
        return std::nullopt;
    }
    // End of AI-generated text.
    if (pClampedTracks) {
        *pClampedTracks = clampedTracks;
    }
    return library;
}

namespace {

bool makeLegacyFolder(const QDir& parent, const QString& name) {
    const QFileInfo folder(parent.filePath(name));
    return !folder.isSymLink() && (folder.isDir() || parent.mkdir(name));
}

// AI-generated (Claude Code). Start of AI-generated text.
/// Writes the bytes through a temporary file and renames it at the end, so
/// that the old file stays until the new file is complete.
bool saveFile(const QString& path, const QByteArray& bytes, QString* pError) {
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() ||
            !file.flush() || !file.commit()) {
        *pError = file.errorString();
        return false;
    }
    return true;
}

/// The path of the file `name` in `folder` with the letter case that the
/// stick already has, else `name`.
QString existingFileOrDefault(const QDir& folder, const QString& name) {
    const QStringList files = folder.entryList(QDir::Files | QDir::Hidden | QDir::System);
    for (const QString& file : files) {
        if (file.compare(name, Qt::CaseInsensitive) == 0) {
            return folder.filePath(file);
        }
    }
    return folder.filePath(name);
}
// End of AI-generated text.

} // namespace

QString writeLegacyLibraryFromDlp(const DeviceLibraryPlusDb& db,
        const QString& stickRoot,
        const QString& pdbPath,
        const LegacyPdbWriter& writer,
        int* pClampedTracks,
        const LegacyPdbWriter& extWriter) {
    QString error;
    const auto library = legacyFromDlp(db, &error, pClampedTracks);
    if (!library) {
        return error;
    }
    const QByteArray bytes = writer(*library, &error);
    if (bytes.isEmpty()) {
        return error.isEmpty()
                ? QCoreApplication::translate("DeviceLibraryPlus",
                          "The Device Library has no data.")
                : error;
    }

    const QDir folder = QFileInfo(pdbPath).dir();
    const QFileInfo pioneer(QFileInfo(folder.path()).path());
    if (!makeLegacyFolder(QDir(stickRoot), pioneer.fileName()) ||
            !makeLegacyFolder(QDir(pioneer.filePath()), folder.dirName())) {
        return QCoreApplication::translate("DeviceLibraryPlus",
                "Mix Two cannot use the Device Library folder.");
    }
    if (QFileInfo(pdbPath).isSymLink()) {
        return QCoreApplication::translate("DeviceLibraryPlus",
                "The Device Library file is a link.");
    }
    // Keep the old file until the new file is complete and ready to rename.
    QString saveError;
    if (!saveFile(pdbPath, bytes, &saveError)) {
        return saveError;
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // My Tag goes into `exportExt.pdb` beside `export.pdb`. The track IDs of
    // `export.pdb` change on each write, so an old `exportExt.pdb` cannot
    // stay: if the new one cannot be written, the old one is removed.
    const QString extPath = existingFileOrDefault(folder, QStringLiteral("exportExt.pdb"));
    const QByteArray extBytes = extWriter(*library, &error);
    if (extBytes.isEmpty() || QFileInfo(extPath).isSymLink() ||
            !saveFile(extPath, extBytes, &saveError)) {
        const QString reason = extBytes.isEmpty() ? error : saveError;
        if (QFileInfo(extPath).isFile() && !QFileInfo(extPath).isSymLink()) {
            QFile::remove(extPath);
        }
        return QCoreApplication::translate("DeviceLibraryPlus",
                "Mix Two cannot write My Tag to the older device library: %1")
                .arg(reason);
    }
    // End of AI-generated text.
    return {};
}

} // namespace mixxx::rekordbox

// End of AI-generated text.
