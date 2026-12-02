#include <sqlite3.h>

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QList>
#include <QString>
#include <optional>

#include "library/rekordbox/devicelibraryplusdb.h"
#include "library/rekordbox/devicelibraryplusdbsql.h"

namespace mixxx {
namespace rekordbox {

namespace {

using namespace dlpsql;

QString changeError(const QString& reason) {
    return QCoreApplication::translate("DeviceLibraryPlusDb", "Cannot change the library: %1")
            .arg(reason);
}

QString noContentError(qint64 contentId) {
    return QCoreApplication::translate("DeviceLibraryPlusDb",
            "The library has no track with the ID %1.")
            .arg(contentId);
}

/// The values of playlist.attribute.
constexpr int kPlaylistAttribute = 0;
constexpr int kFolderAttribute = 1;

/// The album artist in the key of the album cache for an album with no artist.
constexpr qint64 kNoAlbumArtist = -1;

/// The first column of the first row as an ID. Empty if there is no row or if
/// the statement fails; then statement.error() is set.
std::optional<qint64> firstId(NamedStatement& statement) {
    if (statement.step() != NamedStatement::Result::Row) {
        return std::nullopt;
    }
    return statement.columnInt(0);
}

/// A column of the content table, and the SQL text of the value that
/// addContent() and updateContent() write to it: a named parameter or a fixed
/// value (spec section 6).
struct ContentColumn {
    const char* column;
    const char* value;
};

// All columns of the content table except content_id, in the order of the
// table. bindContent() binds the parameters.
constexpr ContentColumn kContentColumns[] = {
        {"title", ":title"},
        {"titleForSearch", "NULL"},
        {"subtitle", ":subtitle"},
        {"bpmx100", ":bpmx100"},
        {"length", ":length"},
        {"trackNo", ":trackNo"},
        {"discNo", ":discNo"},
        {"artist_id_artist", ":artist"},
        {"artist_id_remixer", ":remixer"},
        {"artist_id_originalArtist", ":originalArtist"},
        {"artist_id_composer", ":composer"},
        {"artist_id_lyricist", "0"},
        {"album_id", ":album"},
        {"genre_id", ":genre"},
        {"label_id", ":label"},
        {"key_id", ":key"},
        {"color_id", ":color"},
        {"image_id", ":image"},
        {"djComment", ":djComment"},
        {"rating", ":rating"},
        {"releaseYear", ":releaseYear"},
        {"releaseDate", ":releaseDate"},
        {"dateCreated", ":dateCreated"},
        {"dateAdded", ":dateAdded"},
        {"path", ":path"},
        {"fileName", ":fileName"},
        {"fileSize", ":fileSize"},
        {"fileType", ":fileType"},
        {"bitrate", ":bitrate"},
        {"bitDepth", ":bitDepth"},
        {"samplingRate", ":samplingRate"},
        {"isrc", ":isrc"},
        {"djPlayCount", ":playCount"},
        {"isHotCueAutoLoadOn", ":hotCueAutoLoad"},
        {"isKuvoDeliverStatusOn", "0"},
        {"kuvoDeliveryComment", ":kuvoDeliveryComment"},
        {"masterDbId", ":masterDbId"},
        {"masterContentId", ":masterContentId"},
        {"analysisDataFilePath", ":analysisDataFilePath"},
        {"analysedBits", "41"},
        {"contentLink", "788224"},
        {"hasModified", "0"},
        {"cueUpdateCount", "NULL"},
        {"analysisDataUpdateCount", "NULL"},
        {"informationUpdateCount", "NULL"},
};

/// SQL for a new track. SQLite gives the new row the ID MAX(content_id) + 1,
/// or 1 for an empty table.
QByteArray insertContentSql() {
    QByteArray columns;
    QByteArray values;
    for (const ContentColumn& entry : kContentColumns) {
        if (!columns.isEmpty()) {
            columns.append(", ");
            values.append(", ");
        }
        columns.append(entry.column);
        values.append(entry.value);
    }
    QByteArray sql("INSERT INTO content(");
    sql.append(columns).append(") VALUES (").append(values).append(')');
    return sql;
}

/// SQL for a track that exists. The parameter :id is the ID of the track.
QByteArray updateContentSql() {
    QByteArray assignments;
    for (const ContentColumn& entry : kContentColumns) {
        if (!assignments.isEmpty()) {
            assignments.append(", ");
        }
        assignments.append(entry.column).append(" = ").append(entry.value);
    }
    QByteArray sql("UPDATE content SET ");
    sql.append(assignments).append(" WHERE content_id = :id");
    return sql;
}

/// Binds the parameters of kContentColumns.
void bindContent(NamedStatement& statement, const DlpContent& content) {
    statement.bindText(":title", content.title);
    statement.bindInt(":bpmx100", content.bpmx100);
    statement.bindInt(":length", content.lengthSeconds);
    statement.bindOptionalInt(":artist", content.artistId);
    statement.bindOptionalInt(":composer", content.composerId);
    statement.bindOptionalInt(":album", content.albumId);
    statement.bindOptionalInt(":genre", content.genreId);
    statement.bindOptionalInt(":key", content.keyId);
    statement.bindInt(":color", content.colorId);
    statement.bindOptionalInt(":image", content.imageId);
    statement.bindText(":djComment", content.djComment);
    statement.bindInt(":rating", content.rating);
    statement.bindInt(":releaseYear", content.releaseYear);
    statement.bindText(":dateCreated", content.dateCreated);
    statement.bindText(":dateAdded", content.dateAdded);
    statement.bindText(":path", content.path);
    statement.bindText(":fileName", content.fileName);
    statement.bindInt(":fileSize", content.fileSize);
    statement.bindInt(":fileType", content.fileType);
    statement.bindInt(":bitrate", content.bitrate);
    statement.bindInt(":bitDepth", content.bitDepth);
    statement.bindInt(":samplingRate", content.samplingRate);
    statement.bindInt(":playCount", content.playCount);
    statement.bindInt(":hotCueAutoLoad", content.hotCueAutoLoad ? 1 : 0);
    statement.bindInt(":masterDbId", content.masterDbId);
    statement.bindInt(":masterContentId", content.masterContentId);
    statement.bindText(":analysisDataFilePath", content.analysisDataFilePath);
    // AI-generated (Claude Code). Start of AI-generated text.
    statement.bindOptionalInt(":remixer", content.remixerId);
    statement.bindOptionalInt(":originalArtist", content.originalArtistId);
    statement.bindOptionalInt(":label", content.labelId);
    statement.bindInt(":trackNo", content.trackNo);
    statement.bindInt(":discNo", content.discNo);
    statement.bindText(":subtitle", content.subtitle);
    statement.bindText(":releaseDate", content.releaseDate);
    statement.bindText(":isrc", content.isrc);
    statement.bindText(":kuvoDeliveryComment", content.kuvoDeliveryComment);
    // End of AI-generated text.
}

} // namespace

// The typed row methods. A table with an integer primary key gives a new row
// the ID MAX(id) + 1 (1 for an empty table) when the INSERT sets no ID.

qint64 DeviceLibraryPlusDb::failChange(const QString& reason) {
    setLastError(changeError(reason));
    return -1;
}

bool DeviceLibraryPlusDb::loadNameCache(
        const char* table, const char* idColumn, NameCache& cache) {
    QByteArray sql("SELECT ");
    sql.append(idColumn).append(", name FROM \"").append(table);
    sql.append("\" ORDER BY ").append(idColumn);
    NamedStatement select(m_pDb, sql.constData());
    cache.ids.clear();
    while (true) {
        switch (select.step()) {
        case NamedStatement::Result::Row:
            // A row with no name never matches a name, also not the empty one.
            if (!select.columnIsNull(1)) {
                const QString name = select.columnText(1);
                // The first row of a name wins.
                if (!cache.ids.contains(name)) {
                    cache.ids.insert(name, select.columnInt(0));
                }
            }
            break;
        case NamedStatement::Result::Done:
            cache.loaded = true;
            return true;
        case NamedStatement::Result::Error:
            cache.ids.clear();
            failChange(select.error());
            return false;
        }
    }
}

bool DeviceLibraryPlusDb::loadAlbumCache() {
    NamedStatement select(m_pDb,
            "SELECT album_id, name, artist_id FROM album ORDER BY album_id");
    m_albumIds.clear();
    while (true) {
        switch (select.step()) {
        case NamedStatement::Result::Row:
            if (!select.columnIsNull(1)) {
                const QPair<QString, qint64> key(select.columnText(1),
                        select.columnIsNull(2) ? kNoAlbumArtist : select.columnInt(2));
                if (!m_albumIds.contains(key)) {
                    m_albumIds.insert(key, select.columnInt(0));
                }
            }
            break;
        case NamedStatement::Result::Done:
            m_albumCacheLoaded = true;
            return true;
        case NamedStatement::Result::Error:
            m_albumIds.clear();
            failChange(select.error());
            return false;
        }
    }
}

void DeviceLibraryPlusDb::clearNameCaches() {
    for (NameCache* pCache : {&m_artistCache, &m_genreCache, &m_keyCache}) {
        pCache->loaded = false;
        pCache->ids.clear();
    }
    m_albumCacheLoaded = false;
    m_albumIds.clear();
}

qint64 DeviceLibraryPlusDb::findOrAddNamed(const char* table,
        const char* idColumn,
        NameCache& cache,
        const QString& name) {
    if (!cache.loaded && !loadNameCache(table, idColumn, cache)) {
        return -1;
    }
    const auto it = cache.ids.constFind(name);
    if (it != cache.ids.constEnd()) {
        return it.value();
    }
    QByteArray addSql("INSERT INTO \"");
    addSql.append(table).append("\"(name) VALUES (:name)");
    NamedStatement add(m_pDb, addSql.constData());
    add.bindText(":name", name);
    if (add.step() != NamedStatement::Result::Done) {
        return failChange(add.error());
    }
    const qint64 id = add.insertedId();
    cache.ids.insert(name, id);
    return id;
}

qint64 DeviceLibraryPlusDb::findOrAddArtist(const QString& name) {
    return findOrAddNamed("artist", "artist_id", m_artistCache, name);
}

qint64 DeviceLibraryPlusDb::findOrAddAlbum(
        const QString& name, std::optional<qint64> artistId) {
    if (!m_albumCacheLoaded && !loadAlbumCache()) {
        return -1;
    }
    const QPair<QString, qint64> key(name, artistId.value_or(kNoAlbumArtist));
    const auto it = m_albumIds.constFind(key);
    if (it != m_albumIds.constEnd()) {
        return it.value();
    }
    NamedStatement add(m_pDb,
            "INSERT INTO album(name, artist_id, image_id, isComplation, nameForSearch) "
            "VALUES (:name, :artist, NULL, 0, NULL)");
    add.bindText(":name", name);
    add.bindOptionalInt(":artist", artistId);
    if (add.step() != NamedStatement::Result::Done) {
        return failChange(add.error());
    }
    const qint64 id = add.insertedId();
    m_albumIds.insert(key, id);
    return id;
}

qint64 DeviceLibraryPlusDb::findOrAddGenre(const QString& name) {
    return findOrAddNamed("genre", "genre_id", m_genreCache, name);
}

qint64 DeviceLibraryPlusDb::findOrAddKey(const QString& name) {
    return findOrAddNamed("key", "key_id", m_keyCache, name);
}

qint64 DeviceLibraryPlusDb::addImage(const QString& stickPath) {
    NamedStatement add(m_pDb, "INSERT INTO image(path) VALUES (:path)");
    add.bindText(":path", stickPath);
    if (add.step() != NamedStatement::Result::Done) {
        return failChange(add.error());
    }
    return add.insertedId();
}

qint64 DeviceLibraryPlusDb::addContent(const DlpContent& content) {
    NamedStatement add(m_pDb, insertContentSql().constData());
    bindContent(add, content);
    if (add.step() != NamedStatement::Result::Done) {
        return failChange(add.error());
    }
    return add.insertedId();
}

void DeviceLibraryPlusDb::updateContent(qint64 contentId, const DlpContent& content) {
    NamedStatement update(m_pDb, updateContentSql().constData());
    bindContent(update, content);
    update.bindInt(":id", contentId);
    if (update.step() != NamedStatement::Result::Done) {
        failChange(update.error());
    } else if (update.changes() == 0) {
        // The library would not have the new values of the track.
        setLastError(noContentError(contentId));
    }
}

std::optional<qint64> DeviceLibraryPlusDb::findContentByMaster(
        qint64 masterDbId, qint64 masterContentId) {
    NamedStatement find(m_pDb,
            "SELECT content_id FROM content WHERE masterDbId = :masterDbId "
            "AND masterContentId = :masterContentId ORDER BY content_id LIMIT 1");
    find.bindInt(":masterDbId", masterDbId);
    find.bindInt(":masterContentId", masterContentId);
    const auto id = firstId(find);
    if (!id && !find.error().isEmpty()) {
        failChange(find.error());
    }
    return id;
}

std::optional<qint64> DeviceLibraryPlusDb::findContentByPath(const QString& stickPath) {
    NamedStatement find(m_pDb,
            "SELECT content_id FROM content WHERE path = :path "
            "ORDER BY content_id LIMIT 1");
    find.bindText(":path", stickPath);
    const auto id = firstId(find);
    if (!id && !find.error().isEmpty()) {
        failChange(find.error());
    }
    return id;
}

qint64 DeviceLibraryPlusDb::addPlaylist(
        const QString& name, qint64 parentId, bool isFolder) {
    // The sequence number is the number of playlists and folders that have
    // the same parent. attribute: 0 for a playlist, 1 for a folder.
    NamedStatement add(m_pDb,
            "INSERT INTO playlist(sequenceNo, name, image_id, attribute, "
            "playlist_id_parent) VALUES ((SELECT COUNT(*) FROM playlist "
            "WHERE playlist_id_parent = :parent), :name, NULL, :attribute, :parent)");
    add.bindText(":name", name);
    add.bindInt(":attribute", isFolder ? kFolderAttribute : kPlaylistAttribute);
    add.bindInt(":parent", parentId);
    if (add.step() != NamedStatement::Result::Done) {
        return failChange(add.error());
    }
    return add.insertedId();
}

std::optional<qint64> DeviceLibraryPlusDb::findPlaylistRow(
        const QString& name, qint64 parentId, std::optional<int> attribute) {
    NamedStatement find(m_pDb,
            "SELECT playlist_id FROM playlist WHERE name = :name "
            "AND playlist_id_parent = :parent "
            "AND (:attribute IS NULL OR attribute = :attribute) "
            "ORDER BY playlist_id LIMIT 1");
    find.bindText(":name", name);
    find.bindInt(":parent", parentId);
    find.bindOptionalInt(":attribute", attribute);
    const auto id = firstId(find);
    if (!id && !find.error().isEmpty()) {
        failChange(find.error());
    }
    return id;
}

std::optional<qint64> DeviceLibraryPlusDb::findPlaylist(
        const QString& name, qint64 parentId) {
    return findPlaylistRow(name, parentId, std::nullopt);
}

std::optional<qint64> DeviceLibraryPlusDb::findFolder(
        const QString& name, qint64 parentId) {
    return findPlaylistRow(name, parentId, kFolderAttribute);
}

std::optional<qint64> DeviceLibraryPlusDb::findPlaylistOnly(
        const QString& name, qint64 parentId) {
    return findPlaylistRow(name, parentId, kPlaylistAttribute);
}

// AI-generated (Claude Code). Start of AI-generated text.
QHash<qint64, QByteArray> DeviceLibraryPlusDb::cueRowHashes() {
    // Every column but cue_id: the ID of a row says nothing about the cue.
    constexpr int kValueColumns = 20;
    NamedStatement select(m_pDb,
            "SELECT content_id, kind, colorTableIndex, cueComment, isActiveLoop, "
            "beatLoopNumerator, beatLoopDenominator, inUsec, outUsec, in150FramePerSec, "
            "out150FramePerSec, inMpegFrameNumber, outMpegFrameNumber, inMpegAbs, outMpegAbs, "
            "inDecodingStartFramePosition, outDecodingStartFramePosition, "
            "inFileOffsetInBlock, OutFileOffsetInBlock, inNumberOfSampleInBlock, "
            "outNumberOfSampleInBlock FROM cue");
    QHash<qint64, QStringList> rowsByContent;
    bool done = false;
    while (!done) {
        switch (select.step()) {
        case NamedStatement::Result::Row: {
            QStringList values;
            for (int column = 1; column <= kValueColumns; ++column) {
                values.append(select.columnIsNull(column)
                                ? QStringLiteral("\u001e")
                                : select.columnText(column));
            }
            rowsByContent[select.columnInt(0)].append(values.join(QChar(0x1f)));
            break;
        }
        case NamedStatement::Result::Done:
            done = true;
            break;
        case NamedStatement::Result::Error:
            failChange(select.error());
            return {};
        }
    }
    QHash<qint64, QByteArray> hashes;
    for (auto it = rowsByContent.begin(); it != rowsByContent.end(); ++it) {
        // The order of the rows says nothing about the cues.
        it.value().sort();
        hashes.insert(it.key(),
                QCryptographicHash::hash(
                        it.value().join(QChar(0x1d)).toUtf8(), QCryptographicHash::Sha256));
    }
    return hashes;
}
// End of AI-generated text.

QList<DlpContentRef> DeviceLibraryPlusDb::listContents() {
    NamedStatement select(m_pDb,
            "SELECT c.content_id, c.path, c.masterDbId, c.masterContentId, "
            "c.analysisDataFilePath, c.image_id, c.title, a.name FROM content c "
            "LEFT JOIN artist a ON a.artist_id = c.artist_id_artist "
            "ORDER BY c.content_id");
    QList<DlpContentRef> contents;
    while (true) {
        switch (select.step()) {
        case NamedStatement::Result::Row: {
            DlpContentRef ref;
            ref.id = select.columnInt(0);
            ref.path = select.columnText(1);
            // The columns of a row that another program wrote can be NULL; a
            // NULL ID is 0.
            ref.masterDbId = select.columnInt(2);
            ref.masterContentId = select.columnInt(3);
            ref.analysisDataFilePath = select.columnText(4);
            if (!select.columnIsNull(5)) {
                ref.imageId = select.columnInt(5);
            }
            ref.title = select.columnText(6);
            ref.artistName = select.columnText(7);
            contents.append(ref);
            break;
        }
        case NamedStatement::Result::Done:
            return contents;
        case NamedStatement::Result::Error:
            failChange(select.error());
            return QList<DlpContentRef>();
        }
    }
}

QList<QPair<qint64, QString>> DeviceLibraryPlusDb::listImages() {
    NamedStatement select(m_pDb, "SELECT image_id, path FROM image ORDER BY image_id");
    QList<QPair<qint64, QString>> images;
    while (true) {
        switch (select.step()) {
        case NamedStatement::Result::Row:
            images.append(qMakePair(select.columnInt(0), select.columnText(1)));
            break;
        case NamedStatement::Result::Done:
            return images;
        case NamedStatement::Result::Error:
            failChange(select.error());
            return QList<QPair<qint64, QString>>();
        }
    }
}

void DeviceLibraryPlusDb::setPlaylistContents(
        qint64 playlistId, const QList<qint64>& contentIds) {
    setListContents("playlist_content", "playlist_id", playlistId, contentIds);
}

// AI-generated (Claude Code). Start of AI-generated text.
void DeviceLibraryPlusDb::setHistoryContents(
        qint64 historyId, const QList<qint64>& contentIds) {
    setListContents("history_content", "history_id", historyId, contentIds);
}

qint64 DeviceLibraryPlusDb::addNamed(const char* table, NameCache* pCache, const QString& name) {
    QByteArray addSql("INSERT INTO \"");
    addSql.append(table).append("\"(name) VALUES (:name)");
    NamedStatement add(m_pDb, addSql.constData());
    add.bindText(":name", name);
    if (add.step() != NamedStatement::Result::Done) {
        return failChange(add.error());
    }
    const qint64 id = add.insertedId();
    if (pCache && pCache->loaded && !pCache->ids.contains(name)) {
        pCache->ids.insert(name, id);
    }
    return id;
}

qint64 DeviceLibraryPlusDb::addArtist(const QString& name) {
    return addNamed("artist", &m_artistCache, name);
}

qint64 DeviceLibraryPlusDb::addGenre(const QString& name) {
    return addNamed("genre", &m_genreCache, name);
}

qint64 DeviceLibraryPlusDb::addKey(const QString& name) {
    return addNamed("key", &m_keyCache, name);
}

qint64 DeviceLibraryPlusDb::addLabel(const QString& name) {
    return addNamed("label", nullptr, name);
}

qint64 DeviceLibraryPlusDb::addAlbum(const QString& name, std::optional<qint64> artistId) {
    NamedStatement add(m_pDb,
            "INSERT INTO album(name, artist_id, image_id, isComplation, nameForSearch) "
            "VALUES (:name, :artist, NULL, 0, NULL)");
    add.bindText(":name", name);
    add.bindOptionalInt(":artist", artistId);
    if (add.step() != NamedStatement::Result::Done) {
        return failChange(add.error());
    }
    const qint64 id = add.insertedId();
    const QPair<QString, qint64> key(name, artistId.value_or(kNoAlbumArtist));
    if (m_albumCacheLoaded && !m_albumIds.contains(key)) {
        m_albumIds.insert(key, id);
    }
    return id;
}

qint64 DeviceLibraryPlusDb::addHistory(const QString& name) {
    // attribute 0 is a history list; the lists have no parent folder.
    NamedStatement add(m_pDb,
            "INSERT INTO history(sequenceNo, name, attribute, history_id_parent) "
            "VALUES ((SELECT COUNT(*) + 1 FROM history), :name, 0, 0)");
    add.bindText(":name", name);
    if (add.step() != NamedStatement::Result::Done) {
        return failChange(add.error());
    }
    return add.insertedId();
}

qint64 DeviceLibraryPlusDb::addPlaylistAt(
        const QString& name, qint64 parentId, bool isFolder, int sequenceNo) {
    NamedStatement add(m_pDb,
            "INSERT INTO playlist(sequenceNo, name, image_id, attribute, "
            "playlist_id_parent) VALUES (:sequence, :name, NULL, :attribute, :parent)");
    add.bindInt(":sequence", sequenceNo);
    add.bindText(":name", name);
    add.bindInt(":attribute", isFolder ? kFolderAttribute : kPlaylistAttribute);
    add.bindInt(":parent", parentId);
    if (add.step() != NamedStatement::Result::Done) {
        return failChange(add.error());
    }
    return add.insertedId();
}
// End of AI-generated text.

void DeviceLibraryPlusDb::setListContents(const char* table,
        const char* listColumn,
        qint64 listId,
        const QList<qint64>& contentIds) {
    // One savepoint makes the delete and all inserts one commit to the file,
    // and a failed insert leaves the old list as it was.
    Savepoint savepoint(m_pDb);
    if (!savepoint.isOpen()) {
        failChange(savepoint.error());
        return;
    }
    {
        QByteArray clearSql("DELETE FROM ");
        clearSql.append(table).append(" WHERE ").append(listColumn).append(" = :list");
        NamedStatement clear(m_pDb, clearSql.constData());
        clear.bindInt(":list", listId);
        if (clear.step() != NamedStatement::Result::Done) {
            failChange(clear.error());
            return;
        }

        QByteArray insertSql("INSERT INTO ");
        insertSql.append(table).append('(').append(listColumn);
        insertSql.append(", content_id, sequenceNo) VALUES (:list, :content, :sequence)");
        NamedStatement insert(m_pDb, insertSql.constData());
        int sequenceNo = 0;
        for (const qint64 contentId : contentIds) {
            insert.reset();
            insert.bindInt(":list", listId);
            insert.bindInt(":content", contentId);
            insert.bindInt(":sequence", ++sequenceNo);
            if (insert.step() != NamedStatement::Result::Done) {
                failChange(insert.error());
                return;
            }
        }
    }
    if (!savepoint.release()) {
        failChange(savepoint.error());
    }
}

void DeviceLibraryPlusDb::updateContentCount() {
    NamedStatement update(m_pDb,
            "UPDATE property SET numberOfContents = (SELECT COUNT(*) FROM content)");
    if (update.step() != NamedStatement::Result::Done) {
        failChange(update.error());
    }
}

// AI-generated (Claude Code). Start of AI-generated text.
QList<DlpPlaylistRef> DeviceLibraryPlusDb::listPlaylists() {
    NamedStatement select(m_pDb,
            "SELECT playlist_id, name, playlist_id_parent, attribute, sequenceNo "
            "FROM playlist ORDER BY playlist_id");
    QList<DlpPlaylistRef> playlists;
    while (true) {
        switch (select.step()) {
        case NamedStatement::Result::Row: {
            DlpPlaylistRef ref;
            ref.id = select.columnInt(0);
            ref.name = select.columnText(1);
            ref.parentId = select.columnInt(2);
            ref.isFolder = select.columnInt(3) == kFolderAttribute;
            ref.sequenceNo = static_cast<int>(select.columnInt(4));
            playlists.append(ref);
            break;
        }
        case NamedStatement::Result::Done:
            return playlists;
        case NamedStatement::Result::Error:
            failChange(select.error());
            return QList<DlpPlaylistRef>();
        }
    }
}

QList<qint64> DeviceLibraryPlusDb::listPlaylistContentIds(qint64 playlistId) {
    NamedStatement select(m_pDb,
            "SELECT content_id FROM playlist_content WHERE playlist_id = :playlist "
            "ORDER BY sequenceNo, rowid");
    select.bindInt(":playlist", playlistId);
    QList<qint64> ids;
    while (true) {
        switch (select.step()) {
        case NamedStatement::Result::Row: {
            const qint64 id = select.columnInt(0);
            if (!ids.contains(id)) {
                ids.append(id);
            }
            break;
        }
        case NamedStatement::Result::Done:
            return ids;
        case NamedStatement::Result::Error:
            failChange(select.error());
            return QList<qint64>();
        }
    }
}

QSet<qint64> DeviceLibraryPlusDb::contentIdsInOtherPlaylists(qint64 playlistId) {
    NamedStatement select(m_pDb,
            "SELECT DISTINCT content_id FROM playlist_content WHERE playlist_id <> :playlist");
    select.bindInt(":playlist", playlistId);
    QSet<qint64> ids;
    while (true) {
        switch (select.step()) {
        case NamedStatement::Result::Row:
            ids.insert(select.columnInt(0));
            break;
        case NamedStatement::Result::Done:
            return ids;
        case NamedStatement::Result::Error:
            failChange(select.error());
            return QSet<qint64>();
        }
    }
}

QSet<qint64> DeviceLibraryPlusDb::imageIdsOfAlbumsAndPlaylists() {
    NamedStatement select(m_pDb,
            "SELECT image_id FROM album WHERE image_id IS NOT NULL "
            "UNION SELECT image_id FROM playlist WHERE image_id IS NOT NULL "
            "UNION SELECT image_id FROM hotCueBankList WHERE image_id IS NOT NULL");
    QSet<qint64> ids;
    while (true) {
        switch (select.step()) {
        case NamedStatement::Result::Row:
            ids.insert(select.columnInt(0));
            break;
        case NamedStatement::Result::Done:
            return ids;
        case NamedStatement::Result::Error:
            failChange(select.error());
            return QSet<qint64>();
        }
    }
}

void DeviceLibraryPlusDb::removePlaylist(qint64 playlistId, const QList<qint64>& contentIds) {
    Savepoint savepoint(m_pDb);
    if (!savepoint.isOpen()) {
        failChange(savepoint.error());
        return;
    }
    // The rows of a track in the tables that only the track uses. The cue
    // entries of the hot cue banks come first: they find the cues by the track.
    static const char* const kTrackSql[] = {
            "DELETE FROM hotCueBankList_cue WHERE cue_id IN "
            "(SELECT cue_id FROM cue WHERE content_id = :id)",
            "DELETE FROM cue WHERE content_id = :id",
            "DELETE FROM history_content WHERE content_id = :id",
            "DELETE FROM myTag_content WHERE content_id = :id",
            "DELETE FROM recommendedLike WHERE content_id_1 = :id OR content_id_2 = :id",
            "DELETE FROM content WHERE content_id = :id",
    };
    for (const qint64 contentId : contentIds) {
        for (const char* sql : kTrackSql) {
            NamedStatement remove(m_pDb, sql);
            remove.bindInt(":id", contentId);
            if (remove.step() != NamedStatement::Result::Done) {
                failChange(remove.error());
                return;
            }
        }
    }

    {
        NamedStatement find(m_pDb,
                "SELECT playlist_id_parent, sequenceNo FROM playlist "
                "WHERE playlist_id = :id");
        find.bindInt(":id", playlistId);
        if (find.step() != NamedStatement::Result::Row) {
            if (find.error().isEmpty()) {
                failChange(QCoreApplication::translate("DeviceLibraryPlusDb",
                        "The library has no playlist with the ID %1.")
                                   .arg(playlistId));
            } else {
                failChange(find.error());
            }
            return;
        }
        const qint64 parentId = find.columnInt(0);
        const qint64 sequenceNo = find.columnInt(1);

        NamedStatement clear(m_pDb, "DELETE FROM playlist_content WHERE playlist_id = :id");
        clear.bindInt(":id", playlistId);
        if (clear.step() != NamedStatement::Result::Done) {
            failChange(clear.error());
            return;
        }
        NamedStatement remove(m_pDb, "DELETE FROM playlist WHERE playlist_id = :id");
        remove.bindInt(":id", playlistId);
        if (remove.step() != NamedStatement::Result::Done) {
            failChange(remove.error());
            return;
        }
        NamedStatement renumber(m_pDb,
                "UPDATE playlist SET sequenceNo = sequenceNo - 1 "
                "WHERE playlist_id_parent = :parent AND sequenceNo > :sequence");
        renumber.bindInt(":parent", parentId);
        renumber.bindInt(":sequence", sequenceNo);
        if (renumber.step() != NamedStatement::Result::Done) {
            failChange(renumber.error());
            return;
        }
    }
    if (!savepoint.release()) {
        failChange(savepoint.error());
    }
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
qint64 DeviceLibraryPlusDb::addHotCueBankList(
        const QString& name, qint64 parentId, bool isFolder) {
    // As for a playlist: the sequence number is the number of lists and
    // folders with the same parent, and the attribute is 1 for a folder.
    // The attribute value of a folder is a best guess: no rekordbox stick
    // with a hot cue bank folder was examined.
    NamedStatement add(m_pDb,
            "INSERT INTO hotCueBankList(sequenceNo, name, image_id, attribute, "
            "hotCueBankList_id_parent) VALUES ((SELECT COUNT(*) FROM hotCueBankList "
            "WHERE hotCueBankList_id_parent = :parent), :name, NULL, :attribute, :parent)");
    add.bindText(":name", name);
    add.bindInt(":attribute", isFolder ? kFolderAttribute : kPlaylistAttribute);
    add.bindInt(":parent", parentId);
    if (add.step() != NamedStatement::Result::Done) {
        return failChange(add.error());
    }
    return add.insertedId();
}

std::optional<qint64> DeviceLibraryPlusDb::findHotCueBankList(
        const QString& name, qint64 parentId, bool isFolder) {
    NamedStatement find(m_pDb,
            "SELECT hotCueBankList_id FROM hotCueBankList WHERE name = :name "
            "AND hotCueBankList_id_parent = :parent AND attribute = :attribute "
            "ORDER BY hotCueBankList_id LIMIT 1");
    find.bindText(":name", name);
    find.bindInt(":parent", parentId);
    find.bindInt(":attribute", isFolder ? kFolderAttribute : kPlaylistAttribute);
    const auto id = firstId(find);
    if (!id && !find.error().isEmpty()) {
        failChange(find.error());
    }
    return id;
}

std::optional<qint64> DeviceLibraryPlusDb::hotCueBankListImage(qint64 listId) {
    NamedStatement find(m_pDb,
            "SELECT image_id FROM hotCueBankList WHERE hotCueBankList_id = :id "
            "AND image_id IS NOT NULL");
    find.bindInt(":id", listId);
    const auto id = firstId(find);
    if (!id && !find.error().isEmpty()) {
        failChange(find.error());
    }
    return id;
}

void DeviceLibraryPlusDb::setHotCueBankListImage(qint64 listId, std::optional<qint64> imageId) {
    NamedStatement update(m_pDb,
            "UPDATE hotCueBankList SET image_id = :image WHERE hotCueBankList_id = :id");
    update.bindOptionalInt(":image", imageId);
    update.bindInt(":id", listId);
    if (update.step() != NamedStatement::Result::Done) {
        failChange(update.error());
    }
}

void DeviceLibraryPlusDb::setHotCueBankListCues(
        qint64 listId, const QList<QPair<int, DlpCue>>& cues) {
    Savepoint savepoint(m_pDb);
    if (!savepoint.isOpen()) {
        failChange(savepoint.error());
        return;
    }
    // The old banks: the cue rows that no other entry uses go with them.
    // Each bank has a cue row of its own, so a cue row of the track itself
    // is not touched unless the list pointed at it.
    static const char* const kRemoveSql[] = {
            "DELETE FROM cue WHERE cue_id IN (SELECT cue_id FROM hotCueBankList_cue "
            "WHERE hotCueBankList_id = :id) AND cue_id NOT IN (SELECT cue_id FROM "
            "hotCueBankList_cue WHERE hotCueBankList_id <> :id)",
            "DELETE FROM hotCueBankList_cue WHERE hotCueBankList_id = :id",
    };
    for (const char* sql : kRemoveSql) {
        NamedStatement remove(m_pDb, sql);
        remove.bindInt(":id", listId);
        if (remove.step() != NamedStatement::Result::Done) {
            failChange(remove.error());
            return;
        }
    }
    for (const QPair<int, DlpCue>& entry : cues) {
        const DlpCue& cue = entry.second;
        NamedStatement addCue(m_pDb,
                "INSERT INTO cue(content_id, kind, colorTableIndex, cueComment, "
                "isActiveLoop, inUsec, outUsec, in150FramePerSec, out150FramePerSec) "
                "VALUES (:content, :kind, :color, :comment, 0, :in, :out, :in150, :out150)");
        addCue.bindInt(":content", cue.contentId);
        addCue.bindInt(":kind", cue.kind);
        addCue.bindOptionalInt(":color", cue.colorTableIndex);
        addCue.bindText(":comment", cue.comment);
        addCue.bindInt(":in", cue.inUsec);
        addCue.bindOptionalInt(":out", cue.outUsec);
        addCue.bindInt(":in150", cue.inUsec * 150 / 1000000);
        addCue.bindOptionalInt(":out150",
                cue.outUsec ? std::optional<qint64>(*cue.outUsec * 150 / 1000000)
                            : std::nullopt);
        if (addCue.step() != NamedStatement::Result::Done) {
            failChange(addCue.error());
            return;
        }
        NamedStatement addEntry(m_pDb,
                "INSERT INTO hotCueBankList_cue(hotCueBankList_id, cue_id, sequenceNo) "
                "VALUES (:list, :cue, :sequenceNo)");
        addEntry.bindInt(":list", listId);
        addEntry.bindInt(":cue", addCue.insertedId());
        addEntry.bindInt(":sequenceNo", entry.first);
        if (addEntry.step() != NamedStatement::Result::Done) {
            failChange(addEntry.error());
            return;
        }
    }
    if (!savepoint.release()) {
        failChange(savepoint.error());
    }
}
// End of AI-generated text.

// AI-generated (Hermes implementer subagent). Start of AI-generated text.
QList<DlpMyTag> DeviceLibraryPlusDb::listMyTags() {
    NamedStatement select(m_pDb,
            "SELECT myTag_id, myTag_id_parent, sequenceNo, name, attribute FROM myTag "
            "ORDER BY myTag_id_parent, sequenceNo, myTag_id");
    QList<DlpMyTag> rows;
    while (true) {
        switch (select.step()) {
        case NamedStatement::Result::Row: {
            DlpMyTag row;
            row.id = select.columnInt(0);
            row.parentId = select.columnIsNull(1) ? 0 : select.columnInt(1);
            row.sequenceNo = select.columnIsNull(2) ? 0 : static_cast<int>(select.columnInt(2));
            row.name = select.columnIsNull(3) ? QString() : select.columnText(3);
            row.attribute = select.columnIsNull(4) ? 0 : static_cast<int>(select.columnInt(4));
            rows.append(row);
            break;
        }
        case NamedStatement::Result::Done:
            return rows;
        case NamedStatement::Result::Error:
            failChange(select.error());
            return {};
        }
    }
}

qint64 DeviceLibraryPlusDb::addMyTag(const DlpMyTag& row) {
    NamedStatement add(m_pDb,
            "INSERT INTO myTag(myTag_id, sequenceNo, name, attribute, myTag_id_parent) "
            "VALUES (:id, :sequenceNo, :name, :attribute, :parent)");
    add.bindInt(":id", row.id);
    add.bindInt(":sequenceNo", row.sequenceNo);
    add.bindText(":name", row.name);
    add.bindInt(":attribute", row.attribute);
    add.bindInt(":parent", row.parentId);
    if (add.step() != NamedStatement::Result::Done) {
        failChange(add.error());
        return 0;
    }
    return row.id;
}

void DeviceLibraryPlusDb::updateMyTag(const DlpMyTag& row) {
    NamedStatement update(m_pDb,
            "UPDATE myTag SET sequenceNo = :sequenceNo, name = :name, "
            "attribute = :attribute, myTag_id_parent = :parent WHERE myTag_id = :id");
    update.bindInt(":id", row.id);
    update.bindInt(":sequenceNo", row.sequenceNo);
    update.bindText(":name", row.name);
    update.bindInt(":attribute", row.attribute);
    update.bindInt(":parent", row.parentId);
    if (update.step() != NamedStatement::Result::Done) {
        failChange(update.error());
    }
}

QList<QPair<qint64, qint64>> DeviceLibraryPlusDb::listMyTagContents() {
    NamedStatement select(m_pDb,
            "SELECT myTag_id, content_id FROM myTag_content ORDER BY content_id, myTag_id");
    QList<QPair<qint64, qint64>> rows;
    while (true) {
        switch (select.step()) {
        case NamedStatement::Result::Row:
            rows.append(qMakePair(select.columnInt(0), select.columnInt(1)));
            break;
        case NamedStatement::Result::Done:
            return rows;
        case NamedStatement::Result::Error:
            failChange(select.error());
            return {};
        }
    }
}

void DeviceLibraryPlusDb::setMyTagContents(qint64 contentId, const QList<qint64>& myTagIds) {
    Savepoint savepoint(m_pDb);
    if (!savepoint.isOpen()) {
        failChange(savepoint.error());
        return;
    }
    {
        NamedStatement remove(m_pDb, "DELETE FROM myTag_content WHERE content_id = :id");
        remove.bindInt(":id", contentId);
        if (remove.step() != NamedStatement::Result::Done) {
            failChange(remove.error());
            return;
        }
    }
    for (const qint64 myTagId : myTagIds) {
        NamedStatement add(m_pDb,
                "INSERT INTO myTag_content(myTag_id, content_id) VALUES (:tag, :content)");
        add.bindInt(":tag", myTagId);
        add.bindInt(":content", contentId);
        if (add.step() != NamedStatement::Result::Done) {
            failChange(add.error());
            return;
        }
    }
    if (!savepoint.release()) {
        failChange(savepoint.error());
    }
}
// End of AI-generated text.

} // namespace rekordbox
} // namespace mixxx
