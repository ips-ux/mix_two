// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/anlzphrasekaitai.h"

#include <QByteArray>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <algorithm>
#include <exception>
#include <sstream>
#include <string>

namespace mixxx {
namespace rekordbox {

std::optional<AnlzPhrases> anlzPhrasesFrom(
        rekordbox_anlz_t::song_structure_tag_t* pTag, bool* pMasked) {
    if (!pTag) {
        return std::nullopt;
    }
    // Rebuild the bytes of the section as they are in the file: the parser
    // keeps the bytes after the phrase count before it removes the mask.
    const std::string& raw = pTag->_raw__raw_body();
    const quint32 lenTag = static_cast<quint32>(12 + 4 + 2 + raw.size());
    QByteArray section("PSSI");
    const auto putU32 = [&section](quint32 value) {
        section.append(static_cast<char>(value >> 24));
        section.append(static_cast<char>((value >> 16) & 0xff));
        section.append(static_cast<char>((value >> 8) & 0xff));
        section.append(static_cast<char>(value & 0xff));
    };
    putU32(0x20);
    putU32(lenTag);
    putU32(pTag->len_entry_bytes());
    section.append(static_cast<char>(pTag->len_entries() >> 8));
    section.append(static_cast<char>(pTag->len_entries() & 0xff));
    section.append(raw.data(), static_cast<int>(raw.size()));
    return anlz::phrasesFromSection(section, pMasked);
}

namespace {

/// Parses one ANLZ file and calls `use` with the parsed file. False when the
/// file is missing or the parser fails.
template<typename Use>
bool parseAnlzFile(const QString& path, Use use) {
    QFile file(path);
    if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly)) {
        return false;
    }
    // The bytes go through memory: the path may have letters that a narrow
    // file stream cannot open on Windows.
    const QByteArray bytes = file.readAll();
    try {
        std::istringstream stream(
                std::string(bytes.constData(), static_cast<size_t>(bytes.size())));
        kaitai::kstream kaitaiStream(&stream);
        rekordbox_anlz_t anlz(&kaitaiStream);
        use(anlz);
        return true;
    } catch (const std::exception& e) {
        qWarning() << "Rekordbox ANLZ: cannot read" << path << e.what();
        return false;
    }
}

} // namespace

std::optional<AnlzStickPhrases> readAnlzStickPhrases(
        const QString& datPath, int timingOffsetMs) {
    // As readAnalysisFiles(): the .EXT file has the name of the .DAT file.
    const QString extPath = datPath.left(datPath.length() - 3) + QStringLiteral("EXT");
    std::optional<AnlzPhrases> phrases;
    const bool extRead = parseAnlzFile(extPath, [&phrases](rekordbox_anlz_t& anlz) {
        for (const auto& pSection : *anlz.sections()) {
            if (pSection->fourcc() == rekordbox_anlz_t::SECTION_TAGS_SONG_STRUCTURE) {
                phrases = anlzPhrasesFrom(
                        static_cast<rekordbox_anlz_t::song_structure_tag_t*>(
                                pSection->body()));
                return;
            }
        }
    });
    if (!extRead || !phrases) {
        return std::nullopt;
    }
    // The grid that the beat numbers index: the PQTZ of the .DAT file, with
    // the same times that the stick reader gives the track.
    QVector<quint32> gridMs;
    const bool datRead = parseAnlzFile(datPath, [&](rekordbox_anlz_t& anlz) {
        for (const auto& pSection : *anlz.sections()) {
            if (pSection->fourcc() != rekordbox_anlz_t::SECTION_TAGS_BEAT_GRID) {
                continue;
            }
            auto* pGrid =
                    static_cast<rekordbox_anlz_t::beat_grid_tag_t*>(pSection->body());
            for (const auto& pBeat : *pGrid->beats()) {
                const qint64 time = static_cast<qint64>(pBeat->time()) - timingOffsetMs;
                // As the stick reader: no time below 1.
                gridMs.append(static_cast<quint32>(std::max<qint64>(time, 1)));
            }
            return;
        }
    });
    if (!datRead || gridMs.isEmpty()) {
        return std::nullopt;
    }
    return AnlzStickPhrases{*phrases, gridMs};
}

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
