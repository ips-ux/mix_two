#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QByteArray>
#include <QList>
#include <QString>
#include <QVector>
#include <QtGlobal>
#include <array>
#include <optional>

namespace mixxx {
namespace rekordbox {

/// Mix Two: one phrase of the song structure section (PSSI) of an analysis
/// file. The values are the raw values of the section, so that the writer
/// can write the same bytes again.
struct AnlzPhrase {
    /// The raw kind of the phrase. Its meaning depends on the mood of the
    /// track (high: 1 Intro, 2 Up, 3 Down, 5 Chorus, 6 Outro; mid and low:
    /// 1 Intro, 2-7 Verse, 8 Bridge, 9 Chorus, 10 Outro).
    quint16 kind = 0;
    /// The beat number (from 1) of the start of the phrase in the beat grid
    /// (PQTZ) of the track.
    quint16 beat = 0;
    /// The variant flags of a high-mood phrase, as read.
    quint8 k1 = 0;
    quint8 k2 = 0;
    quint8 k3 = 0;
    /// The number of extra beat numbers of an "Up 3" phrase (0: beat2 only,
    /// 1: beat2 to beat4).
    quint8 b = 0;
    quint16 beat2 = 0;
    quint16 beat3 = 0;
    quint16 beat4 = 0;
    /// Not 0 when the phrase ends with a fill.
    quint8 fill = 0;
    /// The beat number at which the fill starts.
    quint16 fillBeat = 0;

    bool operator==(const AnlzPhrase& other) const = default;
};

/// Mix Two: the song structure (phrases) of a track, as in a PSSI section.
struct AnlzPhrases {
    /// 1 high, 2 mid, 3 low.
    quint16 mood = 0;
    /// The beat number at which the last phrase ends.
    quint16 endBeat = 0;
    /// The lighting bank (0 default, 1-8).
    quint8 bank = 0;
    /// The two header bytes at offset 0x1c and 0x1d of the section. Their
    /// meaning is not known; the writer writes them as read. The other
    /// unknown bytes of the section are 0 in every known file.
    std::array<quint8, 2> headerBytes{};
    QList<AnlzPhrase> phrases;

    bool operator==(const AnlzPhrases& other) const = default;
};

// AI-generated (Claude Code). Start of AI-generated text.
/// Mix Two: the phrases of a track as read from the analysis files of a USB
/// stick, with the beat grid (PQTZ of the .DAT file) that their beat numbers
/// index.
struct AnlzStickPhrases {
    AnlzPhrases phrases;
    /// The time in ms of each beat of the grid, without the timing offset of
    /// the audio file (as the reader gives the grid to the track). Beat
    /// number n is item n - 1.
    QVector<quint32> gridMs;
    bool operator==(const AnlzStickPhrases& other) const = default;
};
// End of AI-generated text.

namespace anlz {

/// The 19 mask bytes of a PSSI section with `phraseCount` phrases. The mask
/// is XORed over the section from offset 0x12 to its end, repeated.
QByteArray phraseMask(int phraseCount);

/// The bytes of the PSSI section (the 12 byte section header included).
/// `masked` gives the bytes as on a USB stick; else as in the analysis
/// files of the computer library.
QByteArray phraseSection(const AnlzPhrases& phrases, bool masked);

/// Reads the bytes of a PSSI section (the 12 byte section header included).
/// The function decides from the data whether the section is masked: a
/// reading is plausible only when the mood is 1-3 and the phrase numbers
/// are 1 to n. Returns nullopt when no reading is plausible or the size is
/// wrong. Sets *pMasked (if it is not null) to the decision.
std::optional<AnlzPhrases> phrasesFromSection(
        const QByteArray& section, bool* pMasked = nullptr);

// AI-generated (Claude Code). Start of AI-generated text.
/// Mix Two: the phrases for the beat grid that an export writes (`gridMs`:
/// the time in ms of each beat, without the timing offset). When the export
/// grid is the stick grid moved by a constant time of less than a quarter
/// of a beat (every beat up to the end beat within 1 ms of the same move),
/// at a shift of k beats, the result has every beat number moved by k
/// (k = 0: the beat numbers unchanged). Else nullopt: the phrases do not
/// fit the grid (another tempo, a move by half a beat, a grid that ends
/// before the end beat).
std::optional<AnlzPhrases> phrasesForGrid(
        const AnlzStickPhrases& stickPhrases, const QVector<quint32>& gridMs);
// End of AI-generated text.

} // namespace anlz

// AI-generated (Claude Code). Start of AI-generated text.
/// Mix Two: the phrases of the PSSI section of the ANLZ0000.EXT file beside
/// `datPath` (an ANLZ0000.DAT), with the beat grid of the .DAT file (the
/// grid that the beat numbers index). `timingOffsetMs` is taken from the
/// beat times, as the stick reader does for the grid. nullopt when there is
/// no .EXT file, no PSSI section, no grid, or a file cannot be read.
/// The stick view and the export use this one function. It is in
/// anlzphrasekaitai.cpp (the parser), but needs no parser types.
std::optional<AnlzStickPhrases> readAnlzStickPhrases(
        const QString& datPath, int timingOffsetMs);
// End of AI-generated text.

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
