#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <rekordbox_anlz.h>

#include <optional>

#include "library/rekordbox/anlzphrase.h"

namespace mixxx {
namespace rekordbox {

/// Mix Two: the phrases of a PSSI section that Kaitai parsed. The function
/// does not use the mask decision of the parser (it is wrong for one case:
/// a masked mid-mood section with 53 phrases); it reads the bytes before
/// the unmask and decides as anlz::phrasesFromSection() does.
std::optional<AnlzPhrases> anlzPhrasesFrom(
        rekordbox_anlz_t::song_structure_tag_t* pTag, bool* pMasked = nullptr);

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
