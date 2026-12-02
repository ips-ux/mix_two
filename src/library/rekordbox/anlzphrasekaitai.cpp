// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/anlzphrasekaitai.h"

#include <QByteArray>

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

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
