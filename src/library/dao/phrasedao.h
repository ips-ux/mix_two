#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QString>
#include <optional>

#include "library/dao/dao.h"
#include "library/rekordbox/anlzphrase.h"
#include "track/trackid.h"

namespace mixxx {

/// Mix Two: where the phrases of a track come from.
enum class PhraseSource {
    /// Read from the analysis files of a USB stick (rekordbox's phrases).
    Stick = 0,
    /// Made by Mix Two's phrase analyser (a later slice).
    Analysed = 1,
};

/// Mix Two: the phrases of a library track, as stored in `track_phrases`.
struct StoredPhrases {
    rekordbox::AnlzStickPhrases phrases;
    PhraseSource source = PhraseSource::Stick;
    bool operator==(const StoredPhrases& other) const = default;
};

/// Mix Two: the table `track_phrases` (schema revision 50). One row for
/// each track that has phrases. The row keeps the PSSI section without the
/// mask (anlz::phraseSection(phrases, false)), so the bytes stay the same,
/// and the beat grid that the beat numbers index (one big-endian u32 ms
/// value for each beat). The columns mood, bank, phrase_count, end_beat and
/// source repeat values of the section for the library column and for
/// queries.
class PhraseDao : public DAO {
  public:
    ~PhraseDao() override = default;

    /// Writes (or replaces) the phrases of the track. Returns false on a
    /// database error or an invalid track ID.
    bool save(TrackId trackId,
            const rekordbox::AnlzStickPhrases& phrases,
            PhraseSource source = PhraseSource::Stick) const;

    /// The phrases of the track, or nullopt when it has none or the stored
    /// bytes cannot be read.
    std::optional<StoredPhrases> load(TrackId trackId) const;

    /// Removes the phrases of the track. Returns false on a database error.
    bool remove(TrackId trackId) const;

    /// The SQL expression of the "Phrases" column of the library view for
    /// the track whose ID is `trackIdSql`: the mood text and the phrase
    /// count ("High (7)"), NULL when the track has no phrases.
    static QString columnSql(const QString& trackIdSql);
};

/// Mix Two: the text of the "Phrases" column: the mood ("High", "Mid",
/// "Low") and the phrase count in brackets, for example "High (7)". An
/// empty string for no phrases. The same text as PhraseDao::columnSql().
QString phraseColumnText(const rekordbox::AnlzPhrases* pPhrases);

} // namespace mixxx

// End of AI-generated text.
