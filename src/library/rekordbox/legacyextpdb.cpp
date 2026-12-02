// AI-generated (Claude Code). Start of AI-generated text.

#include "library/rekordbox/legacyextpdb.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QtDebug>
#include <QtEndian>
#include <functional>

namespace mixxx::rekordbox {

namespace {

constexpr qsizetype kPageSize = 4096;
constexpr qsizetype kPageHeader = 40;
constexpr qsizetype kGroupSize = 36;
constexpr int kRowsPerGroup = 16;
constexpr quint32 kMaxTables = 64;
constexpr quint32 kTagsTable = 3;
constexpr quint32 kTagLinksTable = 4;
/// Some descriptions of the format give this type to the tags of the tracks.
constexpr quint32 kOtherTagLinksTable = 8;

using RowReader = std::function<bool(qsizetype, qsizetype)>;

class ExtReader {
  public:
    explicit ExtReader(const QByteArray& bytes)
            : m_bytes(bytes) {
    }

    bool readHeader() {
        if (m_bytes.size() < kPageSize || m_bytes.size() % kPageSize != 0 ||
                u32(4) != kPageSize) {
            return fail(QStringLiteral("The bytes are not a DeviceSQL file."));
        }
        m_tableCount = u32(8);
        if (m_tableCount == 0 || m_tableCount > kMaxTables) {
            return fail(QStringLiteral("The file has no valid table list."));
        }
        return true;
    }

    /// Calls `readRow(row start, end of the row area)` for each present row
    /// of each data page of the table. False on a broken file.
    bool forEachRow(quint32 type, const RowReader& readRow) {
        quint32 page = 0;
        quint32 last = 0;
        if (!table(type, &page, &last)) {
            return true; // No such table: no rows.
        }
        QSet<quint32> visited;
        for (;;) {
            if (visited.contains(page) || pageCount() <= page) {
                return fail(QStringLiteral("A page of table %1 is outside the file.").arg(type));
            }
            visited.insert(page);
            const qsizetype start = static_cast<qsizetype>(page) * kPageSize;
            if (u32(start + 8) != type) {
                return fail(QStringLiteral("Page %1 is not a page of table %2.")
                                .arg(page)
                                .arg(type));
            }
            if ((u8(start + 27) & 0x40) == 0 && !readPage(start, readRow)) {
                return false;
            }
            if (page == last) {
                return true;
            }
            page = u32(start + 12);
        }
    }

    quint32 u32(qsizetype at) const {
        return qFromLittleEndian<quint32>(m_bytes.constData() + at);
    }

    quint16 u16(qsizetype at) const {
        return qFromLittleEndian<quint16>(m_bytes.constData() + at);
    }

    quint8 u8(qsizetype at) const {
        return static_cast<quint8>(m_bytes[at]);
    }

    /// A DeviceSQL string that must end before `end`.
    std::optional<QString> string(qsizetype at, qsizetype end) const {
        if (at >= end) {
            return std::nullopt;
        }
        const quint8 kind = u8(at);
        if (kind & 1) {
            const qsizetype size = (kind >> 1) - 1;
            if (size < 0 || at + 1 + size > end) {
                return std::nullopt;
            }
            return QString::fromLatin1(m_bytes.constData() + at + 1, size);
        }
        if (at + 4 > end) {
            return std::nullopt;
        }
        const qsizetype size = static_cast<qsizetype>(u16(at + 1)) - 4;
        if (size < 0 || at + 4 + size > end) {
            return std::nullopt;
        }
        if (kind == 0x40) {
            return QString::fromLatin1(m_bytes.constData() + at + 4, size);
        }
        if (kind == 0x90 && size % 2 == 0) {
            QString text;
            text.reserve(size / 2);
            for (qsizetype i = 0; i < size; i += 2) {
                text.append(QChar(u16(at + 4 + i)));
            }
            return text;
        }
        return std::nullopt;
    }

    const QString& error() const {
        return m_error;
    }

  private:
    bool fail(const QString& reason) {
        m_error = reason;
        return false;
    }

    quint32 pageCount() const {
        return static_cast<quint32>(m_bytes.size() / kPageSize);
    }

    /// The first and last page of a table, or false when there is no table.
    bool table(quint32 type, quint32* pFirst, quint32* pLast) const {
        for (quint32 i = 0; i < m_tableCount; ++i) {
            const qsizetype at = 28 + 16 * static_cast<qsizetype>(i);
            if (at + 16 > kPageSize) {
                return false;
            }
            if (u32(at) == type) {
                *pFirst = u32(at + 8);
                *pLast = u32(at + 12);
                return true;
            }
        }
        return false;
    }

    bool readPage(qsizetype start, const RowReader& readRow) {
        int count = static_cast<int>(u32(start + 24) & 0x1fff);
        const int large = u16(start + 34);
        // Pages with more than 255 rows also give the count here.
        if (large > count && large != 0x1fff) {
            count = large;
        }
        const int groups = (count + kRowsPerGroup - 1) / kRowsPerGroup;
        const qsizetype heapEnd = start + kPageSize - groups * kGroupSize;
        if (heapEnd < start + kPageHeader) {
            return fail(QStringLiteral("A page has too many rows."));
        }
        for (int group = 0; group < groups; ++group) {
            const qsizetype groupEnd = start + kPageSize - group * kGroupSize;
            const quint16 present = u16(groupEnd - 4);
            for (int i = 0; i < kRowsPerGroup && group * kRowsPerGroup + i < count; ++i) {
                if (!(present & (1u << i))) {
                    continue;
                }
                const qsizetype row = start + kPageHeader + u16(groupEnd - 6 - 2 * i);
                if (row >= heapEnd || !readRow(row, heapEnd)) {
                    return fail(QStringLiteral("A row is outside its page."));
                }
            }
        }
        return true;
    }

    const QByteArray& m_bytes;
    quint32 m_tableCount = 0;
    QString m_error;
};

} // namespace

std::optional<LegacyExtTags> legacyExtTagsFromPdb(const QByteArray& bytes, QString* pError) {
    if (pError) {
        pError->clear();
    }
    ExtReader reader(bytes);
    LegacyExtTags result;
    const auto failed = [&]() -> std::optional<LegacyExtTags> {
        if (pError) {
            *pError = reader.error();
        }
        return std::nullopt;
    };
    if (!reader.readHeader()) {
        return failed();
    }
    const bool tagsRead = reader.forEachRow(kTagsTable, [&](qsizetype row, qsizetype end) {
        if (row + 0x22 > end) {
            return false;
        }
        const bool farOffset = reader.u16(row) & 0x04;
        const qsizetype nameAt = farOffset ? reader.u16(row + 0x1e) : reader.u8(row + 0x1d);
        const auto name = reader.string(row + nameAt, end);
        if (!name) {
            return false;
        }
        result.tags.append(LegacyTag{
                reader.u32(row + 0x14), reader.u32(row + 0x0c), reader.u32(row + 0x10), *name});
        return true;
    });
    if (!tagsRead) {
        return failed();
    }
    const auto readLinks = [&](quint32 type, bool checkShape) {
        return reader.forEachRow(type, [&](qsizetype row, qsizetype end) {
            if (row + 16 > end) {
                return false;
            }
            if (checkShape && (reader.u32(row) != 0 || reader.u32(row + 12) != 3)) {
                return true; // Not a row of track tags: skip it.
            }
            result.tagLinks.append(LegacyTagLink{reader.u32(row + 4), reader.u32(row + 8)});
            return true;
        });
    };
    if (!readLinks(kTagLinksTable, false)) {
        return failed();
    }
    if (result.tagLinks.isEmpty()) {
        // The tags of the tracks in table 8, as some descriptions of the
        // format say.
        if (!readLinks(kOtherTagLinksTable, true)) {
            return failed();
        }
        if (!result.tagLinks.isEmpty()) {
            qWarning() << "exportExt.pdb: reads the tags of the tracks from table 8";
        }
    }
    return result;
}

std::optional<LegacyExtTags> legacyExtTagsBesidePdb(const QString& pdbPath, QString* pError) {
    if (pError) {
        pError->clear();
    }
    const QDir folder = QFileInfo(pdbPath).dir();
    const QStringList files = folder.entryList(QDir::Files | QDir::Hidden | QDir::System);
    for (const QString& name : files) {
        if (name.compare(QStringLiteral("exportExt.pdb"), Qt::CaseInsensitive) != 0) {
            continue;
        }
        QFile file(folder.filePath(name));
        if (!file.open(QIODevice::ReadOnly)) {
            if (pError) {
                *pError = file.errorString();
            }
            return std::nullopt;
        }
        return legacyExtTagsFromPdb(file.readAll(), pError);
    }
    return std::nullopt;
}

} // namespace mixxx::rekordbox

// End of AI-generated text.
