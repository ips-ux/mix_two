// AI-generated (Claude Code). Start of AI-generated text.

#include "library/rekordbox/legacylibrary.h"

#include <QDate>
#include <QObject>
#include <QSet>
#include <QStringView>
#include <QtEndian>
#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <utility>
#include <vector>

namespace mixxx {
namespace rekordbox {
namespace {
constexpr int kPageSize = 4096;
constexpr int kPageHeader = 40;
constexpr int kRowsPerGroup = 16;
constexpr int kGroupSize = 36;
constexpr int kMaxRowSize = kPageSize - kPageHeader - kGroupSize;

enum Table : quint32 {
    Tracks, Genres, Artists, Albums, Labels, Keys, Colors, PlaylistTree, PlaylistEntries,
    Unknown9, Unknown10, HistoryPlaylists, HistoryEntries, Artwork,
    Unknown14, Unknown15, Columns, Categories, SortOrder, HistorySync, TableCount,
};

void put16(QByteArray& bytes, qsizetype offset, quint16 value) {
    qToLittleEndian(value, bytes.data() + offset);
}

void put32(QByteArray& bytes, qsizetype offset, quint32 value) {
    qToLittleEndian(value, bytes.data() + offset);
}

bool isAscii(QStringView text) {
    return std::all_of(text.begin(), text.end(), [](QChar c) { return c.unicode() <= 0x7f; });
}

class Row {
  public:
    void clear() {
        m_bytes.resize(0);
        m_valid = true;
    }

    void u8(quint8 value) {
        m_bytes.append(static_cast<char>(value));
    }

    void u16(quint16 value) {
        char bytes[2];
        qToLittleEndian(value, bytes);
        m_bytes.append(bytes, sizeof(bytes));
    }

    void u32(quint32 value) {
        char bytes[4];
        qToLittleEndian(value, bytes);
        m_bytes.append(bytes, sizeof(bytes));
    }

    void setOffset(int field) {
        put16(m_bytes, field, static_cast<quint16>(m_bytes.size()));
    }

    void setNearOffset(int field) {
        m_bytes[field] = static_cast<char>(m_bytes.size());
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    /// A string with a long header starts on a multiple of 4 bytes in its row,
    /// as rekordbox writes it. Call this before the offset of the string is set.
    void alignFor(QStringView text) {
        if (text.size() > 126 || !isAscii(text)) {
            zeros((4 - m_bytes.size() % 4) % 4);
        }
    }
    // End of AI-generated text.

    void raw(const QByteArray& bytes) {
        m_bytes.append(bytes);
    }

    void zeros(qsizetype count) {
        m_bytes.append(QByteArray(count, '\0'));
    }

    qsizetype size() const {
        return m_bytes.size();
    }

    void string(QStringView text) {
        if (text.size() > kMaxRowSize) {
            m_valid = false;
            return;
        }
        if (!isAscii(text)) {
            wideString(text);
            return;
        }
        if (text.size() <= 126) {
            u8(static_cast<quint8>(text.size() * 2 + 3));
        } else {
            longHeader(0x40, text.size());
        }
        asciiPayload(text);
    }

    void wideString(QStringView text, bool column = false) {
        longHeader(0x90, text.size() * 2 + (column ? 4 : 0));
        if (column) {
            u16(0xfffa);
        }
        for (const QChar c : text) {
            u16(c.unicode());
        }
        if (column) {
            u16(0xfffb);
        }
    }

    void isrc(QStringView text) {
        if (text.isEmpty()) {
            u8(3);
        } else {
            // ISRC uses the UTF-16 marker but stores a prefix, ASCII, and a terminator.
            longHeader(0x90, text.size() + 2);
            u8(3);
            asciiPayload(text);
            u8(0);
        }
    }

    bool fits() const {
        return m_valid && m_bytes.size() <= kMaxRowSize;
    }

    const QByteArray& bytes() const {
        return m_bytes;
    }

  private:
    void asciiPayload(QStringView text) {
        for (const QChar c : text) {
            u8(static_cast<quint8>(c.unicode()));
        }
    }

    void longHeader(quint8 kind, qsizetype payloadSize) {
        u8(kind);
        u16(static_cast<quint16>(payloadSize + 4));
        u8(0);
    }

    QByteArray m_bytes;
    bool m_valid = true;
};

/// The tables of a DeviceSQL file: `export.pdb` has 20, `exportExt.pdb` has 9.
/// Each table has its index page at 1 + 2 * type, and its first data page
/// after it.
struct Layout {
    quint32 tableCount = 0;
    /// The pages of the file before any table needs a second data page.
    quint32 filePages = 0;
    /// The order in which populated tables get their empty candidate page:
    /// ascending type for `export.pdb`, descending type for `exportExt.pdb`
    /// (as rekordbox does).
    bool descendingCandidates = false;
};

constexpr Layout kExportLayout{TableCount, 1 + 2 * TableCount, false};
constexpr quint32 kExtTableCount = 9;
// The last table of `exportExt.pdb` is empty; its candidate page is past the end.
constexpr Layout kExtLayout{kExtTableCount, 2 * kExtTableCount, true};

/// What a table does other than the default.
struct TableOptions {
    /// The sequence of each data page; 0 counts up from the last page.
    quint32 fixedSequence = 0;
    /// The history tables of `export.pdb` set the word at 0x26 of each data page.
    bool historyMark = false;
};

class PdbWriter {
  public:
    explicit PdbWriter(const Layout& layout = kExportLayout)
            : m_layout(layout),
              m_bytes(kPageSize * layout.filePages, '\0'),
              m_lastPages(layout.tableCount) {
        put32(m_bytes, 4, kPageSize);
        put32(m_bytes, 8, layout.tableCount);
        put32(m_bytes, 16, 5);
        for (quint32 type = 0; type < layout.tableCount; ++type) {
            m_lastPages[type] = firstPage(type);
        }
    }

    void begin(quint32 type, TableOptions options = {}) {
        m_type = type;
        m_options = options;
        m_first = firstPage(type);
        m_last = m_first;
        m_used = m_count = 0;
    }

    bool add(const Row& row, bool indexed = false) {
        if (!row.fits()) {
            return false;
        }
        const auto& bytes = row.bytes();
        const int padded = (static_cast<int>(bytes.size()) + 3) & ~3;
        if (m_last == m_first) {
            ++m_last;
            if (pageOffset(m_last) >= m_bytes.size()) {
                m_bytes.resize(pageOffset(m_last) + kPageSize, '\0');
            }
            pageHeader(m_last, 0x24, nextSequence());
        } else if (m_used + padded + indexSize(m_count + 1) > kPageSize - kPageHeader) {
            const auto next = allocatePage();
            if (!next) {
                return false;
            }
            finishPage(next);
            m_last = next;
            m_used = m_count = 0;
            pageHeader(m_last, 0x24, nextSequence());
        }
        const auto page = pageOffset(m_last);
        const auto start = page + kPageHeader + m_used;
        std::memcpy(m_bytes.data() + start, bytes.constData(), bytes.size());
        if (indexed) {
            put16(m_bytes, start + 2, static_cast<quint16>(m_count * 32));
        }
        const auto groupEnd = page + kPageSize - (m_count / kRowsPerGroup) * kGroupSize;
        put16(m_bytes, groupEnd - 6 - (m_count % kRowsPerGroup) * 2, m_used);
        m_used += padded;
        ++m_count;
        return true;
    }

    void end() {
        if (m_last != m_first) {
            finishPage(0); // The empty candidate is assigned once all physical pages exist.
        }
        m_lastPages[m_type] = m_last;
    }

    QByteArray finish() && {
        const quint32 count = m_layout.tableCount;
        auto candidate = std::max(static_cast<quint32>(m_bytes.size() / kPageSize), reservedPages());
        std::vector<quint32> empties(count);
        for (quint32 i = 0; i < count; ++i) {
            const quint32 type = m_layout.descendingCandidates ? count - 1 - i : i;
            const bool hasRows = firstPage(type) != m_lastPages[type];
            empties[type] = hasRows ? candidate++ : firstPage(type) + 1;
        }
        for (quint32 type = 0; type < count; ++type) {
            m_type = type;
            const quint32 first = firstPage(type);
            const quint32 last = m_lastPages[type];
            const bool hasRows = first != last;
            const quint32 empty = empties[type];
            const auto directory = 28 + 16 * type;
            put32(m_bytes, directory, type);
            put32(m_bytes, directory + 4, empty);
            put32(m_bytes, directory + 8, first);
            put32(m_bytes, directory + 12, last);
            indexPage(first, hasRows ? first + 1 : empty, hasRows);
            if (hasRows) {
                put32(m_bytes, pageOffset(last) + 12, empty);
            }
        }
        put32(m_bytes, 12, candidate);
        put32(m_bytes, 20, m_sequence + 1);
        return std::move(m_bytes);
    }

  private:
    static qsizetype pageOffset(quint32 index) {
        return static_cast<qsizetype>(index) * kPageSize;
    }

    static quint32 firstPage(quint32 type) {
        return 1 + 2 * type;
    }

    /// The index page and the first data page of every table.
    quint32 reservedPages() const {
        return 1 + 2 * m_layout.tableCount;
    }

    /// The bytes that the row index takes at the end of a page. Pages are
    /// filled as if each group of 16 rows takes all its 36 bytes.
    static int indexSize(int count) {
        return (count + kRowsPerGroup - 1) / kRowsPerGroup * kGroupSize;
    }

    quint32 nextSequence() {
        return m_options.fixedSequence ? m_options.fixedSequence : ++m_sequence;
    }

    quint32 allocatePage() {
        // Some readers calculate page offsets with 32-bit arithmetic.
        constexpr auto limit = std::min<qint64>(
                std::numeric_limits<qsizetype>::max(), std::numeric_limits<quint32>::max());
        // The pages of the tables come first, also a page that no table uses.
        if (m_bytes.size() < pageOffset(reservedPages())) {
            m_bytes.resize(pageOffset(reservedPages()), '\0');
        }
        if (m_bytes.size() > limit - kPageSize) {
            return 0;
        }
        const auto index = static_cast<quint32>(m_bytes.size() / kPageSize);
        m_bytes.append(QByteArray(kPageSize, '\0'));
        return index;
    }

    void pageHeader(quint32 index, char flags, quint32 sequence) {
        const auto page = pageOffset(index);
        put32(m_bytes, page + 4, index);
        put32(m_bytes, page + 8, m_type);
        put32(m_bytes, page + 16, sequence);
        m_bytes[page + 27] = flags;
    }

    void indexPage(quint32 index, quint32 next, bool hasRows) {
        constexpr quint32 kNoPage = 0x03ffffff;
        pageHeader(index, 0x64, 1);
        const auto page = pageOffset(index);
        put32(m_bytes, page + 12, next);
        put16(m_bytes, page + 32, 0x1fff);
        put16(m_bytes, page + 34, 0x1fff);
        put16(m_bytes, page + 36, 0x03ec);
        put32(m_bytes, page + 40, index);
        // AI-generated (Claude Code). Start of AI-generated text.
        // As rekordbox does: copy the next-page link for a populated table, and
        // write the no-page sentinel for an empty table.
        // End of AI-generated text.
        put32(m_bytes, page + 44, hasRows ? next : kNoPage);
        put32(m_bytes, page + 48, kNoPage);
        put16(m_bytes, page + 58, 0x1fff);
        for (int i = 60; i < kPageSize - 20; i += 4) {
            put32(m_bytes, page + i, 0x1ffffff8); // Empty index entry.
        }
    }

    void finishPage(quint32 next) {
        const auto page = pageOffset(m_last);
        const int groups = (m_count + kRowsPerGroup - 1) / kRowsPerGroup;
        put32(m_bytes, page + 12, next);
        // One insertion transaction, no deleted rows. The two counts share 24 bits.
        put32(m_bytes, page + 24, static_cast<quint32>(m_count | (m_count << 13)) | 0x24000000);
        // As rekordbox does: the free space leaves 2 bytes for each row offset
        // and 4 bytes for the flags of each group.
        put16(m_bytes, page + 28, kPageSize - kPageHeader - m_used - (2 * m_count + 4 * groups));
        put16(m_bytes, page + 30, m_used);
        // AI-generated (Claude Code). Start of AI-generated text.
        // The rows that the last write touched: how many, and the first of
        // them. As rekordbox does, a page of more than 255 rows names only its
        // last row. rekordbox follows these fields when it changes the page.
        const bool lastRowOnly = m_count > 255;
        put16(m_bytes, page + 32, lastRowOnly ? 1 : m_count);
        put16(m_bytes, page + 34, lastRowOnly ? m_count - 1 : 0);
        // End of AI-generated text.
        if (m_options.historyMark) {
            put16(m_bytes, page + 38, 1);
        }
        for (int start = 0; start < m_count; start += kRowsPerGroup) {
            const auto groupEnd = page + kPageSize - (start / kRowsPerGroup) * kGroupSize;
            const auto mask = static_cast<quint16>((1u << std::min(kRowsPerGroup, m_count - start)) - 1);
            put16(m_bytes, groupEnd - 4, mask); // Present rows.
            // Rows touched by the last write.
            const bool lastGroup = start + kRowsPerGroup >= m_count;
            put16(m_bytes,
                    groupEnd - 2,
                    !lastRowOnly        ? mask
                            : lastGroup ? static_cast<quint16>(1u << (m_count - 1 - start))
                                        : 0);
        }
    }

    Layout m_layout;
    QByteArray m_bytes;
    std::vector<quint32> m_lastPages;
    TableOptions m_options;
    quint32 m_type = 0;
    quint32 m_sequence = 1;
    quint32 m_first = 0;
    quint32 m_last = 0;
    int m_used = 0;
    int m_count = 0;
};

bool fitsTrackFields(const LegacyTrack& track) {
    constexpr auto max = std::numeric_limits<quint16>::max();
    return track.discNumber <= max && track.playCount <= max && track.year <= max &&
            track.sampleDepth <= max && track.duration <= max && track.fileType <= max &&
            track.colorId <= 8 && track.rating <= 5 && track.isrc.size() <= kMaxRowSize &&
            isAscii(track.isrc) && !track.isrc.contains(QChar(0));
}

void writeTrack(Row& row, const LegacyTrack& track) {
    row.u16(0x24);
    row.u16(0); // Filled with the index in the destination page.
    row.u32(0x000c0700);
    row.u32(track.sampleRate);
    row.u32(track.composerId);
    row.u32(track.fileSize);
    row.u32(track.masterContentId);
    row.u32(track.masterDbId);
    row.u32(track.artworkId);
    row.u32(track.keyId);
    row.u32(track.originalArtistId);
    row.u32(track.labelId);
    row.u32(track.remixerId);
    row.u32(track.bitrate);
    row.u32(track.trackNumber);
    row.u32(track.tempo);
    row.u32(track.genreId);
    row.u32(track.albumId);
    row.u32(track.artistId);
    row.u32(track.id);
    row.u16(track.discNumber);
    row.u16(track.playCount);
    row.u16(track.year);
    row.u16(track.sampleDepth);
    row.u16(track.duration);
    row.u16(0x29);
    row.u8(track.colorId);
    row.u8(track.rating);
    row.u16(track.fileType);
    row.u16(3);

    const std::array<QStringView, 20> strings{{
            {}, // Lyricist.
            u"1", // Initial export revision.
            {}, {}, track.message, {}, // Publish track information is off.
            track.autoLoadHotCues ? QStringView(u"ON") : QStringView(),
            {}, {}, track.dateAdded, track.releaseDate, track.mixName, {},
            track.analyzePath, track.analyzeDate, track.comment, track.title, {},
            track.fileName, track.filePath,
    }};
    constexpr int kOffsets = 94;
    for (size_t i = 0; i <= strings.size(); ++i) {
        row.u16(0);
    }
    row.setOffset(kOffsets);
    row.isrc(track.isrc);
    for (size_t i = 0; i < strings.size(); ++i) {
        row.alignFor(strings[i]);
        row.setOffset(kOffsets + 2 * (static_cast<int>(i) + 1));
        row.string(strings[i]);
    }
}

void writeNamed(Row& row, quint32 id, QStringView name) {
    row.u32(id);
    row.string(name);
}

void writeArtistOrAlbum(Row& row, quint32 id, QStringView name, const LegacyAlbum* album = nullptr) {
    const bool farOffset = name.size() > 200 || (name.size() > 100 && !isAscii(name));
    row.u16((album ? 0x80 : 0x60) | (farOffset ? 4 : 0));
    row.u16(0);
    if (album) {
        row.u32(0);
        row.u32(album->artistId);
    }
    row.u32(id);
    if (album) {
        row.u32(0);
    }
    if (farOffset) {
        row.u16(3);
        row.u16(album ? 24 : 12);
    } else {
        row.u8(3);
        const int offsetField = static_cast<int>(row.size());
        row.u8(0);
        row.alignFor(name);
        row.setNearOffset(offsetField);
    }
    row.string(name);
}

void writeDefaults(PdbWriter& writer, const LegacyLibrary& library) {
    Row row;
    constexpr std::array<QStringView, 8> colors{{
            u"Pink", u"Red", u"Orange", u"Yellow", u"Green", u"Aqua", u"Blue", u"Purple",
    }};
    writer.begin(Colors);
    quint8 colorId = 0;
    for (const auto color : colors) {
        row.clear();
        row.u32(0);
        row.u8(++colorId);
        row.u16(colorId);
        row.u8(0);
        row.string(color);
        writer.add(row);
    }
    writer.end();

    struct Column {
        quint16 id;
        QStringView name;
    };
    constexpr Column columns[] = {
            {0x80, u"GENRE"}, {0x81, u"ARTIST"}, {0x82, u"ALBUM"}, {0x83, u"TRACK"},
            {0x85, u"BPM"}, {0x86, u"RATING"}, {0x87, u"YEAR"}, {0x88, u"REMIXER"},
            {0x89, u"LABEL"}, {0x8a, u"ORIGINAL ARTIST"}, {0x8b, u"KEY"}, {0x8d, u"CUE"},
            {0x8e, u"COLOR"}, {0x92, u"TIME"}, {0x93, u"BITRATE"}, {0x94, u"FILE NAME"},
            {0x84, u"PLAYLIST"}, {0x98, u"HOT CUE BANK"}, {0x95, u"HISTORY"}, {0x91, u"SEARCH"},
            {0x96, u"COMMENTS"}, {0x8c, u"DATE ADDED"}, {0x97, u"DJ PLAY COUNT"}, {0x90, u"FOLDER"},
            {0xa1, u"DEFAULT"}, {0xa2, u"ALPHABET"}, {0xaa, u"MATCHING"},
    };
    writer.begin(Columns);
    quint16 position = 0;
    for (const auto& column : columns) {
        row.clear();
        row.u16(++position);
        row.u16(column.id);
        row.wideString(column.name, true);
        writer.add(row);
    }
    writer.end();

    // Default category and sorting settings exist on a freshly formatted stick.
    constexpr quint16 categories[][4] = {
            {1, 1, 0x163, 0}, {5, 6, 0x105, 0}, {6, 7, 0x163, 0}, {7, 8, 0x163, 0},
            {8, 9, 0x163, 0}, {9, 10, 0x163, 0}, {10, 11, 0x163, 0}, {13, 15, 0x163, 0},
            {14, 19, 0x104, 0}, {15, 20, 0x106, 0}, {16, 21, 0x163, 0}, {18, 23, 0x163, 0},
            {2, 2, 2, 1}, {3, 3, 3, 2}, {4, 4, 1, 3}, {11, 12, 0x63, 4}, {17, 5, 0x63, 5},
            {19, 22, 0x63, 6}, {20, 18, 0x63, 7}, {27, 26, 0x263, 8}, {24, 17, 0x63, 9},
            {22, 27, 0x63, 10},
    };
    constexpr quint16 sortOrder[][4] = {
            {1, 6, 1, 0}, {21, 7, 1, 0}, {14, 8, 1, 0}, {8, 9, 1, 0}, {9, 10, 1, 0},
            {10, 11, 1, 0}, {15, 13, 1, 0}, {13, 15, 1, 0}, {23, 16, 1, 0}, {22, 17, 1, 0},
            {25, 0, 0x100, 0}, {26, 1, 0x200, 0}, {2, 2, 0x300, 0}, {3, 3, 0x400, 0},
            {5, 4, 0x500, 0}, {6, 5, 0x600, 0}, {11, 12, 0x700, 0},
    };
    const auto writeSettings = [&](Table table, const auto& values) {
        writer.begin(table);
        for (const auto& valuesRow : values) {
            row.clear();
            for (quint16 value : valuesRow) {
                row.u16(value);
            }
            writer.add(row);
        }
        writer.end();
    };
    writeSettings(Categories, categories);
    writeSettings(SortOrder, sortOrder);

    writer.begin(HistorySync);
    row.clear();
    row.u16(0x280);
    row.u16(0);
    row.u32(static_cast<quint32>(library.tracks.size()));
    row.u32(0);
    const auto date = QDate::currentDate().toString(Qt::ISODate);
    row.string(date);
    // AI-generated (Claude Code). Start of AI-generated text.
    const int versionOffset = static_cast<int>(row.size());
    row.u8(0);
    row.u8(0);
    row.setNearOffset(versionOffset);
    row.string(u"1000");
    // A long name is cut: this row must always fit in its page.
    const QString deviceName = library.deviceName.left(100);
    row.alignFor(deviceName);
    row.setNearOffset(versionOffset + 1);
    row.string(deviceName);
    row.zeros(9);
    // End of AI-generated text.
    writer.add(row, true);
    writer.end();
}

class LibraryWriter {
  public:
    explicit LibraryWriter(QString* pError) : m_pError(pError) {
        if (m_pError) {
            m_pError->clear();
        }
    }

    QByteArray write(const LegacyLibrary& library) {
        if (!table(Tracks, library.tracks, [&](const LegacyTrack& track) {
                    if (!fitsTrackFields(track)) {
                        return error(QObject::tr("A track has a value that the Device Library cannot store."));
                    }
                    writeTrack(m_row, track);
                    return add(true);
                }) ||
                !namedTable(Genres, library.genres) ||
                !table(Artists, library.artists, [&](const LegacyNamedRow& artist) {
                    writeArtistOrAlbum(m_row, artist.id, artist.name);
                    return add(true);
                }) ||
                !table(Albums, library.albums, [&](const LegacyAlbum& album) {
                    writeArtistOrAlbum(m_row, album.id, album.name, &album);
                    return add(true);
                }) ||
                !namedTable(Labels, library.labels) ||
                !table(Keys, library.keys, [&](const LegacyNamedRow& key) {
                    m_row.u32(key.id);
                    writeNamed(m_row, key.id, key.name);
                    return add();
                }) ||
                !table(PlaylistTree, library.playlists, [&](const LegacyPlaylistNode& node) {
                    m_row.u32(node.parentId);
                    m_row.u32(0);
                    m_row.u32(node.sortOrder);
                    m_row.u32(node.id);
                    m_row.u32(node.isFolder);
                    m_row.string(node.name);
                    return add();
                }) ||
                !entries(PlaylistEntries, library.playlistEntries) ||
                !namedTable(HistoryPlaylists, library.historyPlaylists) ||
                !entries(HistoryEntries, library.historyEntries) ||
                !table(Artwork, library.artwork, [&](const LegacyArtwork& art) {
                    writeNamed(m_row, art.id, art.path);
                    return add();
                })) {
            return {};
        }
        for (const auto type : {Unknown9, Unknown10, Unknown14, Unknown15}) {
            m_writer.begin(type);
            m_writer.end();
        }
        writeDefaults(m_writer, library);
        return std::move(m_writer).finish();
    }

  private:
    bool error(const QString& reason) {
        if (m_pError) {
            *m_pError = reason;
        }
        return false;
    }

    bool add(bool indexed = false) {
        return m_writer.add(m_row, indexed) ||
                error(QObject::tr("The Device Library has too much data."));
    }

    void begin(Table type) {
        m_writer.begin(type, {0, type == HistoryPlaylists || type == HistoryEntries});
    }

    template<typename T, typename Encode>
    bool table(Table type, const QList<T>& rows, const Encode& encode) {
        begin(type);
        QSet<quint32> ids;
        ids.reserve(rows.size());
        for (const T& row : rows) {
            if (row.id == 0) {
                return error(QObject::tr("The Device Library has a row with ID 0."));
            }
            if (ids.contains(row.id)) {
                return error(QObject::tr("The Device Library has a duplicate row ID."));
            }
            ids.insert(row.id);
            m_row.clear();
            if (!encode(row)) {
                return false;
            }
        }
        m_writer.end();
        return true;
    }

    template<typename T>
    bool namedTable(Table type, const QList<T>& rows) {
        return table(type, rows, [&](const T& row) {
            writeNamed(m_row, row.id, row.name);
            return add();
        });
    }

    template<typename T>
    bool entries(Table type, const QList<T>& rows) {
        begin(type);
        QSet<quint64> positions;
        positions.reserve(rows.size());
        for (const T& row : rows) {
            if (!row.trackId || !row.playlistId || !row.entryIndex) {
                return error(QObject::tr("The Device Library has a playlist entry with ID or position 0."));
            }
            const auto position = (static_cast<quint64>(row.playlistId) << 32) | row.entryIndex;
            if (positions.contains(position)) {
                return error(QObject::tr("The Device Library has a duplicate playlist position."));
            }
            positions.insert(position);
            m_row.clear();
            if (type == PlaylistEntries) {
                m_row.u32(row.entryIndex);
            }
            m_row.u32(row.trackId);
            m_row.u32(row.playlistId);
            if (type == HistoryEntries) {
                m_row.u32(row.entryIndex);
            }
            if (!add()) {
                return false;
            }
        }
        m_writer.end();
        return true;
    }

    QString* m_pError;
    PdbWriter m_writer;
    Row m_row;
};
} // namespace

QByteArray legacyPdbBytes(const LegacyLibrary& library, QString* pError) {
    return LibraryWriter(pError).write(library);
}

// AI-generated (Claude Code). Start of AI-generated text.
namespace {
// The tables of `exportExt.pdb` that Mix Two writes.
constexpr quint32 kExtTags = 3;
constexpr quint32 kExtTagLinks = 4;
constexpr quint32 kExtUnknown7 = 7;
constexpr qsizetype kMaxTags = 2000;

/// The one row of table 7 in every rekordbox-made `exportExt.pdb`.
const char kExtTable7Row[] =
        "00070000000000000000000000000000000000000000000081fae7050322"
        "232425260303030303000000000000000000000000000000000000000000";

void writeTag(Row& row, const LegacyTag& tag) {
    const bool farOffset = tag.name.size() > 200 || (tag.name.size() > 100 && !isAscii(tag.name));
    row.u16(farOffset ? 0x0684 : 0x0680);
    row.u16(0); // Filled with the index in the destination page.
    row.u32(0);
    row.u32(0);
    row.u32(tag.categoryId);
    row.u32(tag.position);
    row.u32(tag.id);
    row.u32(tag.isCategory() ? 0x01000000 : 0);
    if (farOffset) {
        row.u16(3);
        row.u16(0);
        row.u16(0);
        row.alignFor(tag.name);
        row.setOffset(0x1e);
        row.string(tag.name);
        row.setOffset(0x20);
        row.string({});
    } else {
        row.u8(3);
        row.u8(0);
        row.u8(0);
        row.alignFor(tag.name);
        row.setNearOffset(0x1d);
        row.string(tag.name);
        row.setNearOffset(0x1e);
        row.string({});
    }
    // As rekordbox does: each tag row has 8 more bytes after its padding.
    row.zeros(((row.size() + 3) & ~3) - row.size() + 8);
}

QByteArray extError(QString* pError, const QString& reason) {
    if (pError) {
        *pError = reason;
    }
    return {};
}
} // namespace

QByteArray legacyExtPdbBytes(const LegacyLibrary& library, QString* pError) {
    if (pError) {
        pError->clear();
    }
    if (library.tags.size() > kMaxTags) {
        return extError(pError, QObject::tr("The library has too many My Tag rows."));
    }
    QList<LegacyTag> categories;
    QSet<quint32> ids;
    QSet<quint32> tagIds;
    for (const LegacyTag& tag : library.tags) {
        if (tag.id == 0) {
            return extError(pError, QObject::tr("A My Tag row has the ID 0."));
        }
        if (ids.contains(tag.id)) {
            return extError(pError, QObject::tr("Two My Tag rows have the same ID."));
        }
        ids.insert(tag.id);
        if (tag.isCategory()) {
            if (tag.id > 4) {
                return extError(pError, QObject::tr("A My Tag category has an ID that is not 1 to 4."));
            }
            categories.append(tag);
        } else {
            tagIds.insert(tag.id);
        }
    }
    for (const LegacyTag& tag : library.tags) {
        if (!tag.isCategory() &&
                std::none_of(categories.cbegin(), categories.cend(), [&](const LegacyTag& c) {
                    return c.id == tag.categoryId;
                })) {
            return extError(pError, QObject::tr("A My Tag has no category."));
        }
    }
    const auto byPosition = [](const LegacyTag& a, const LegacyTag& b) {
        return a.position < b.position;
    };
    std::stable_sort(categories.begin(), categories.end(), byPosition);

    PdbWriter writer(kExtLayout);
    Row row;
    // Each category, then its tags.
    writer.begin(kExtTags);
    const auto addTag = [&](const LegacyTag& tag) {
        row.clear();
        writeTag(row, tag);
        return writer.add(row, true);
    };
    for (const LegacyTag& category : std::as_const(categories)) {
        QList<LegacyTag> tags;
        for (const LegacyTag& tag : library.tags) {
            if (!tag.isCategory() && tag.categoryId == category.id) {
                tags.append(tag);
            }
        }
        std::stable_sort(tags.begin(), tags.end(), byPosition);
        if (!addTag(category)) {
            return extError(pError, QObject::tr("A My Tag name is too long."));
        }
        for (const LegacyTag& tag : std::as_const(tags)) {
            if (!addTag(tag)) {
                return extError(pError, QObject::tr("A My Tag name is too long."));
            }
        }
    }
    writer.end();

    writer.begin(kExtTagLinks);
    QSet<quint64> links;
    for (const LegacyTagLink& link : library.tagLinks) {
        if (link.trackId == 0 || !tagIds.contains(link.tagId)) {
            return extError(pError, QObject::tr("A track has a My Tag that is not in the library."));
        }
        const quint64 key = (static_cast<quint64>(link.trackId) << 32) | link.tagId;
        if (links.contains(key)) {
            continue;
        }
        links.insert(key);
        row.clear();
        row.u32(0);
        row.u32(link.trackId);
        row.u32(link.tagId);
        row.u32(3);
        if (!writer.add(row)) {
            return extError(pError, QObject::tr("The Device Library has too much data."));
        }
    }
    writer.end();

    writer.begin(kExtUnknown7, {1, false});
    row.clear();
    // AI-generated (Claude Code). Start of AI-generated text.
    // The owner of the tags is the same number as in Device Library Plus.
    QByteArray ownerRow = QByteArray::fromHex(kExtTable7Row);
    if (library.myTagMasterDbId != 0) {
        put32(ownerRow, 24, library.myTagMasterDbId);
    }
    // End of AI-generated text.
    row.raw(ownerRow);
    writer.add(row);
    writer.end();
    return std::move(writer).finish();
}
// End of AI-generated text.

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
