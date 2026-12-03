// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/anlzphrase.h"
#include "library/rekordbox/anlzphrasekaitai.h"

#include <gtest/gtest.h>
#include <rekordbox_anlz.h>

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <array>
#include <cmath>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "audio/types.h"
#include "library/rekordbox/anlztrackdata.h"
#include "library/rekordbox/anlzwriter.h"

// The samples in this file are synthetic. They are made from the public
// description of the PSSI section: a 12 byte section header, then
// len_entry_bytes (u4, always 24), len_entries (u2), mood (u2), 6 bytes,
// end_beat (u2), 2 unknown bytes (offset 0x1c-0x1d), bank (u1), 1 byte, and
// 24 bytes for each phrase. All values are big-endian. On a USB stick, the
// bytes from offset 0x12 to the end are XORed with a 19 byte pattern plus
// the phrase count.

namespace {

using mixxx::rekordbox::AnlzPhrase;
using mixxx::rekordbox::AnlzPhrases;
using mixxx::rekordbox::AnlzTrackData;
using mixxx::rekordbox::anlzPhrasesFrom;
namespace anlz = mixxx::rekordbox::anlz;

constexpr std::array<quint8, 19> kMaskBase = {0xCB,
        0xE1,
        0xEE,
        0xFA,
        0xE5,
        0xEE,
        0xAD,
        0xEE,
        0xE9,
        0xD2,
        0xE9,
        0xEB,
        0xE1,
        0xE9,
        0xF3,
        0xE8,
        0xE9,
        0xF4,
        0xE1};

void putU8(QByteArray* pBytes, quint8 value) {
    pBytes->append(static_cast<char>(value));
}

void putU16(QByteArray* pBytes, quint16 value) {
    putU8(pBytes, static_cast<quint8>(value >> 8));
    putU8(pBytes, static_cast<quint8>(value & 0xff));
}

void putU32(QByteArray* pBytes, quint32 value) {
    putU16(pBytes, static_cast<quint16>(value >> 16));
    putU16(pBytes, static_cast<quint16>(value & 0xffff));
}

/// The test's own model of the mask, made from the public description.
QByteArray expectedMask(int phraseCount) {
    QByteArray mask;
    for (const quint8 base : kMaskBase) {
        putU8(&mask, static_cast<quint8>((base + phraseCount) & 0xff));
    }
    return mask;
}

/// The bytes of a PSSI section, written byte by byte from the public
/// description, independent of the writer under test.
QByteArray handSection(const AnlzPhrases& data, bool masked) {
    const int count = static_cast<int>(data.phrases.size());
    QByteArray bytes("PSSI");
    putU32(&bytes, 0x20);
    putU32(&bytes, static_cast<quint32>(0x20 + 24 * count));
    putU32(&bytes, 24);
    putU16(&bytes, static_cast<quint16>(count));
    putU16(&bytes, data.mood);
    bytes.append(QByteArray(6, '\0'));
    putU16(&bytes, data.endBeat);
    putU8(&bytes, data.headerBytes[0]);
    putU8(&bytes, data.headerBytes[1]);
    putU8(&bytes, data.bank);
    putU8(&bytes, 0);
    for (int i = 0; i < count; ++i) {
        const AnlzPhrase& phrase = data.phrases[i];
        putU16(&bytes, static_cast<quint16>(i + 1));
        putU16(&bytes, phrase.beat);
        putU16(&bytes, phrase.kind);
        putU8(&bytes, 0);
        putU8(&bytes, phrase.k1);
        putU8(&bytes, 0);
        putU8(&bytes, phrase.k2);
        putU8(&bytes, 0);
        putU8(&bytes, phrase.b);
        putU16(&bytes, phrase.beat2);
        putU16(&bytes, phrase.beat3);
        putU16(&bytes, phrase.beat4);
        putU8(&bytes, 0);
        putU8(&bytes, phrase.k3);
        putU8(&bytes, 0);
        putU8(&bytes, phrase.fill);
        putU16(&bytes, phrase.fillBeat);
    }
    if (masked) {
        const QByteArray mask = expectedMask(count);
        for (int i = 0x12; i < bytes.size(); ++i) {
            bytes[i] = static_cast<char>(
                    static_cast<quint8>(bytes.at(i)) ^
                    static_cast<quint8>(mask.at((i - 0x12) % mask.size())));
        }
    }
    return bytes;
}

AnlzPhrase phrase(quint16 kind,
        quint16 beat,
        quint8 fill = 0,
        quint16 fillBeat = 0) {
    AnlzPhrase result;
    result.kind = kind;
    result.beat = beat;
    result.fill = fill;
    result.fillBeat = fillBeat;
    return result;
}

/// A high-mood track with every field in use: variant flags, an "Up 3"
/// phrase with three extra beats, fills, a lighting bank and both unknown
/// header bytes.
AnlzPhrases highMoodSample() {
    AnlzPhrases data;
    data.mood = 1;
    data.endBeat = 225;
    data.bank = 5;
    data.headerBytes = {0x01, 0x00};

    AnlzPhrase intro = phrase(1, 1, 1, 29);
    intro.k1 = 1;
    AnlzPhrase up = phrase(2, 33, 1, 61);
    up.k2 = 1;
    up.b = 1;
    up.beat2 = 33;
    up.beat3 = 41;
    up.beat4 = 49;
    AnlzPhrase chorus = phrase(5, 65, 1, 93);
    chorus.k1 = 1;
    AnlzPhrase down = phrase(3, 97);
    AnlzPhrase upTwo = phrase(2, 129);
    upTwo.k3 = 1;
    AnlzPhrase chorusTwo = phrase(5, 161, 1, 191);
    AnlzPhrase outro = phrase(6, 193);
    outro.k1 = 1;
    data.phrases = {intro, up, chorus, down, upTwo, chorusTwo, outro};
    return data;
}

/// A mid-mood track with `count` phrases.
AnlzPhrases midMoodSample(int count) {
    AnlzPhrases data;
    data.mood = 2;
    data.bank = 0;
    data.headerBytes = {0x00, 0x01};
    for (int i = 0; i < count; ++i) {
        const quint16 kind = (i == 0) ? 1 : (i == count - 1) ? 10 : static_cast<quint16>(2 + i % 8);
        data.phrases.append(phrase(kind, static_cast<quint16>(1 + 16 * i)));
    }
    data.endBeat = static_cast<quint16>(1 + 16 * count);
    return data;
}

/// A path section with an empty path.
QByteArray emptyPathSection() {
    QByteArray path;
    putU32(&path, 0);
    return anlz::section("PPTH", 16, path);
}

/// An .EXT file made of one path section and the given PSSI section.
QByteArray extFileWith(const QByteArray& pssi) {
    return anlz::fileBytes({emptyPathSection(), pssi});
}

/// A parsed analysis file. The Kaitai objects read from the stream, so the
/// stream must live as long as the parsed file.
class ParsedFile {
  public:
    explicit ParsedFile(const QByteArray& bytes)
            : m_stream(std::string(bytes.constData(), static_cast<size_t>(bytes.size()))),
              m_kaitaiStream(&m_stream),
              m_anlz(&m_kaitaiStream) {
    }

    rekordbox_anlz_t& anlz() {
        return m_anlz;
    }

    /// The PSSI section, or null.
    rekordbox_anlz_t::song_structure_tag_t* songStructure() {
        for (const auto& pSection : *m_anlz.sections()) {
            if (pSection->fourcc() == rekordbox_anlz_t::SECTION_TAGS_SONG_STRUCTURE) {
                return static_cast<rekordbox_anlz_t::song_structure_tag_t*>(
                        pSection->body());
            }
        }
        return nullptr;
    }

  private:
    std::istringstream m_stream;
    kaitai::kstream m_kaitaiStream;
    rekordbox_anlz_t m_anlz;
};

quint32 u32At(const QByteArray& bytes, int offset) {
    return (static_cast<quint32>(static_cast<quint8>(bytes.at(offset))) << 24) |
            (static_cast<quint32>(static_cast<quint8>(bytes.at(offset + 1))) << 16) |
            (static_cast<quint32>(static_cast<quint8>(bytes.at(offset + 2))) << 8) |
            static_cast<quint32>(static_cast<quint8>(bytes.at(offset + 3)));
}

/// The four letters of each section after the 28 byte file header, and the
/// bytes of the last section.
QStringList fourccsOf(const QByteArray& file, QByteArray* pLast = nullptr) {
    QStringList result;
    int offset = static_cast<int>(u32At(file, 4));
    while (offset + 12 <= file.size()) {
        const int length = static_cast<int>(u32At(file, offset + 8));
        result << QString::fromLatin1(file.mid(offset, 4));
        if (pLast) {
            *pLast = file.mid(offset, length);
        }
        if (length <= 0) {
            break;
        }
        offset += length;
    }
    return result;
}

/// A minimal track for extBytes(): no beats, no cues, no waveforms.
AnlzTrackData minimalTrack() {
    AnlzTrackData data;
    data.stickPath = QStringLiteral("/Contents/Artist/Album/file.mp3");
    data.sampleRate = mixxx::audio::SampleRate(44100);
    data.frames = 44100 * 60;
    return data;
}

/// Read, then write again, of one PSSI section in an .EXT file.
void expectRoundTrip(const AnlzPhrases& sample, bool masked) {
    const QByteArray source = handSection(sample, masked);
    const QByteArray file = extFileWith(source);
    ParsedFile parsed(file);
    auto* pTag = parsed.songStructure();
    ASSERT_NE(nullptr, pTag);

    bool wasMasked = !masked;
    const std::optional<AnlzPhrases> read = anlzPhrasesFrom(pTag, &wasMasked);
    ASSERT_TRUE(read.has_value());
    EXPECT_EQ(masked, wasMasked);
    EXPECT_EQ(sample, *read);

    const QByteArray written = anlz::phraseSection(*read, wasMasked);
    EXPECT_EQ(source.toHex(), written.toHex());
    EXPECT_EQ(file.toHex(), anlz::fileBytes({emptyPathSection(), written}).toHex());
}

TEST(AnlzPhraseTest, MaskIsThePatternPlusTheCount) {
    EXPECT_EQ(expectedMask(7).toHex(), anlz::phraseMask(7).toHex());
    EXPECT_EQ(expectedMask(11).toHex(), anlz::phraseMask(11).toHex());
    // The first mask byte is 0 for 53 phrases (0xCB + 53 = 0x100).
    const QByteArray mask53 = anlz::phraseMask(53);
    ASSERT_EQ(19, mask53.size());
    EXPECT_EQ(0, mask53.at(0));
    EXPECT_EQ(0x16, static_cast<quint8>(mask53.at(1)));
}

TEST(AnlzPhraseTest, WritesUnmaskedSectionBytes) {
    const AnlzPhrases sample = highMoodSample();
    const QByteArray expected = handSection(sample, false);
    EXPECT_EQ(0x20 + 24 * 7, expected.size());
    EXPECT_EQ(expected.toHex(), anlz::phraseSection(sample, false).toHex());
}

TEST(AnlzPhraseTest, WritesMaskedSectionBytes) {
    const AnlzPhrases sample = highMoodSample();
    EXPECT_EQ(handSection(sample, true).toHex(), anlz::phraseSection(sample, true).toHex());
}

TEST(AnlzPhraseTest, KeepsTheUnknownHeaderBytes) {
    for (const std::array<quint8, 2>& header : {std::array<quint8, 2>{0x00, 0x00},
                 std::array<quint8, 2>{0x01, 0x00},
                 std::array<quint8, 2>{0x00, 0x01},
                 std::array<quint8, 2>{0x01, 0x01}}) {
        AnlzPhrases sample = highMoodSample();
        sample.headerBytes = header;
        const QByteArray written = anlz::phraseSection(sample, false);
        ASSERT_EQ(0x20 + 24 * 7, written.size());
        EXPECT_EQ(header[0], static_cast<quint8>(written.at(0x1c)));
        EXPECT_EQ(header[1], static_cast<quint8>(written.at(0x1d)));
        const std::optional<AnlzPhrases> read =
                anlz::phrasesFromSection(anlz::phraseSection(sample, true));
        ASSERT_TRUE(read.has_value());
        EXPECT_EQ(header, read->headerBytes);
    }
}

TEST(AnlzPhraseTest, UnmaskedExtRoundTrip) {
    expectRoundTrip(highMoodSample(), false);
}

TEST(AnlzPhraseTest, MaskedExtRoundTrip) {
    expectRoundTrip(highMoodSample(), true);
}

TEST(AnlzPhraseTest, MidMoodRoundTrip) {
    expectRoundTrip(midMoodSample(12), false);
    expectRoundTrip(midMoodSample(12), true);
}

TEST(AnlzPhraseTest, SectionReaderWithoutKaitai) {
    const AnlzPhrases sample = highMoodSample();
    for (const bool masked : {false, true}) {
        bool wasMasked = !masked;
        const std::optional<AnlzPhrases> read =
                anlz::phrasesFromSection(handSection(sample, masked), &wasMasked);
        ASSERT_TRUE(read.has_value()) << "masked " << masked;
        EXPECT_EQ(masked, wasMasked);
        EXPECT_EQ(sample, *read);
    }
}

// The parser decides "masked" from the raw mood value (> 20). For a masked
// mid-mood section with 53 phrases the raw value is 0x0016 ^ 2 = 20, so the
// parser takes it as not masked. The reader must still read it correctly.
TEST(AnlzPhraseTest, MaskedMidMood53PhrasesIsReadAsMasked) {
    const AnlzPhrases sample = midMoodSample(53);
    const QByteArray source = handSection(sample, true);
    ParsedFile parsed(extFileWith(source));
    auto* pTag = parsed.songStructure();
    ASSERT_NE(nullptr, pTag);
    // The fault of the parser that this test is about.
    EXPECT_EQ(20, pTag->raw_mood());
    EXPECT_FALSE(pTag->is_masked());

    bool wasMasked = false;
    const std::optional<AnlzPhrases> read = anlzPhrasesFrom(pTag, &wasMasked);
    ASSERT_TRUE(read.has_value());
    EXPECT_TRUE(wasMasked);
    EXPECT_EQ(2, read->mood);
    EXPECT_EQ(53, read->phrases.size());
    EXPECT_EQ(sample, *read);
    EXPECT_EQ(source.toHex(), anlz::phraseSection(*read, true).toHex());
}

TEST(AnlzPhraseTest, UnmaskedMidMood53PhrasesIsReadAsUnmasked) {
    const AnlzPhrases sample = midMoodSample(53);
    expectRoundTrip(sample, false);
}

TEST(AnlzPhraseTest, RejectsSectionsThatAreNotPlausible) {
    const AnlzPhrases sample = highMoodSample();
    // A mood that is not 1-3 in both readings.
    AnlzPhrases badMood = sample;
    badMood.mood = 0x55;
    EXPECT_FALSE(anlz::phrasesFromSection(handSection(badMood, false)).has_value());
    // Phrase numbers that are not 1 to n.
    QByteArray badIndex = handSection(sample, false);
    badIndex[0x20 + 24 + 1] = 7;
    EXPECT_FALSE(anlz::phrasesFromSection(badIndex).has_value());
    // A section that is too short for its phrase count.
    EXPECT_FALSE(anlz::phrasesFromSection(handSection(sample, false).chopped(24))
                    .has_value());
    EXPECT_FALSE(anlz::phrasesFromSection(QByteArray()).has_value());
}

TEST(AnlzPhraseTest, ExtWritesPhrasesLastAndMasked) {
    AnlzTrackData data = minimalTrack();
    data.phrases = highMoodSample();
    const QByteArray file = anlz::extBytes(data);

    QByteArray last;
    const QStringList sections = fourccsOf(file, &last);
    EXPECT_EQ((QStringList{"PPTH", "PWV3", "PCOB", "PCOB", "PCO2", "PCO2", "PWV5", "PWV4", "PSSI"}),
            sections);
    EXPECT_EQ(handSection(*data.phrases, true).toHex(), last.toHex());
    EXPECT_EQ(static_cast<quint32>(file.size()), u32At(file, 8));

    ParsedFile parsed(file);
    EXPECT_EQ(9u, parsed.anlz().sections()->size());
    auto* pTag = parsed.songStructure();
    ASSERT_NE(nullptr, pTag);
    EXPECT_TRUE(pTag->is_masked());
    bool wasMasked = false;
    const std::optional<AnlzPhrases> read = anlzPhrasesFrom(pTag, &wasMasked);
    ASSERT_TRUE(read.has_value());
    EXPECT_TRUE(wasMasked);
    EXPECT_EQ(*data.phrases, *read);
}

TEST(AnlzPhraseTest, ExtWithoutPhrasesHasNoPhraseSection) {
    const AnlzTrackData data = minimalTrack();
    ASSERT_FALSE(data.phrases.has_value());
    const QStringList sections = fourccsOf(anlz::extBytes(data));
    EXPECT_FALSE(sections.contains(QStringLiteral("PSSI")));
    EXPECT_EQ(8, sections.size());
}

// The S2 tests: the phrases follow the beat grid that the export writes.

/// A grid of `count` beats at `bpm`, the first beat at `firstMs`, in whole
/// ms (as in a PQTZ section).
QVector<quint32> gridMs(double bpm, double firstMs, int count) {
    QVector<quint32> grid;
    for (int i = 0; i < count; ++i) {
        grid.append(static_cast<quint32>(std::lround(firstMs + i * 60000.0 / bpm)));
    }
    return grid;
}

mixxx::rekordbox::AnlzStickPhrases stickSample() {
    mixxx::rekordbox::AnlzStickPhrases stick;
    stick.phrases = highMoodSample();
    stick.gridMs = gridMs(128.0, 50.0, 240);
    return stick;
}

TEST(AnlzPhraseTest, PhrasesForTheSameGridAreUnchanged) {
    const auto stick = stickSample();
    const auto result = anlz::phrasesForGrid(stick, stick.gridMs);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(stick.phrases, *result);
    // The export grid may round each beat 1 ms the other way.
    QVector<quint32> rounded = stick.gridMs;
    for (int i = 1; i < rounded.size(); i += 2) {
        rounded[i] += 1;
    }
    const auto roundedResult = anlz::phrasesForGrid(stick, rounded);
    ASSERT_TRUE(roundedResult.has_value());
    EXPECT_EQ(stick.phrases, *roundedResult);
}

TEST(AnlzPhraseTest, PhrasesFollowAGridThatStartsTwoBeatsEarlier) {
    // The stick grid starts at 1000 ms; the export grid has two more beats
    // before it (for example a grid that starts at the first beat of the
    // track): every beat number moves by 2.
    mixxx::rekordbox::AnlzStickPhrases stick = stickSample();
    stick.gridMs = gridMs(128.0, 1000.0, 240);
    const QVector<quint32> exportGrid = gridMs(128.0, 1000.0 - 2 * 60000.0 / 128.0, 300);
    ASSERT_EQ(stick.gridMs.first(), exportGrid.at(2));
    const auto result = anlz::phrasesForGrid(stick, exportGrid);
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(stick.phrases.phrases.size(), result->phrases.size());
    EXPECT_EQ(stick.phrases.endBeat + 2, result->endBeat);
    for (int i = 0; i < result->phrases.size(); ++i) {
        const AnlzPhrase& before = stick.phrases.phrases.at(i);
        const AnlzPhrase& after = result->phrases.at(i);
        EXPECT_EQ(before.beat + 2, after.beat) << i;
        EXPECT_EQ(before.fillBeat == 0 ? 0 : before.fillBeat + 2, after.fillBeat) << i;
        EXPECT_EQ(before.beat2 == 0 ? 0 : before.beat2 + 2, after.beat2) << i;
        EXPECT_EQ(before.beat3 == 0 ? 0 : before.beat3 + 2, after.beat3) << i;
        EXPECT_EQ(before.beat4 == 0 ? 0 : before.beat4 + 2, after.beat4) << i;
        EXPECT_EQ(before.kind, after.kind) << i;
    }
    EXPECT_EQ(stick.phrases.headerBytes, result->headerBytes);
}

TEST(AnlzPhraseTest, PhrasesDoNotFitAnotherGrid) {
    const auto stick = stickSample();
    // Another tempo.
    EXPECT_FALSE(anlz::phrasesForGrid(stick, gridMs(126.0, 50.0, 240)).has_value());
    // The same tempo, moved by half a beat.
    EXPECT_FALSE(anlz::phrasesForGrid(stick, gridMs(128.0, 50.0 + 234.0, 240)).has_value());
    // The export grid ends before the end beat of the phrases.
    EXPECT_FALSE(anlz::phrasesForGrid(stick, gridMs(128.0, 50.0, 200)).has_value());
    // No grid.
    EXPECT_FALSE(anlz::phrasesForGrid(stick, {}).has_value());
}

// AI-generated (Claude Code). Start of AI-generated text.
// The S3 tests: a grid that moved by a constant time (a few ms, and whole
// beats) re-maps the beat numbers instead of dropping the phrases.

TEST(AnlzPhraseTest, PhrasesFollowAGridNudgedByAFewMs) {
    const auto stick = stickSample();
    // The same tempo, 15 ms earlier (a grid moved by hand or analysed
    // again): the same beat numbers.
    const auto result = anlz::phrasesForGrid(stick, gridMs(128.0, 50.0 - 15.0, 240));
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(stick.phrases, *result);
}

TEST(AnlzPhraseTest, PhrasesFollowAGridMovedByOneBeatAndAFewMs) {
    // The export grid has one more beat before the stick grid and is 20 ms
    // later: every beat number moves by 1.
    mixxx::rekordbox::AnlzStickPhrases stick = stickSample();
    stick.gridMs = gridMs(128.0, 1000.0, 240);
    const QVector<quint32> exportGrid = gridMs(128.0, 1000.0 + 20.0 - 60000.0 / 128.0, 300);
    const auto result = anlz::phrasesForGrid(stick, exportGrid);
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(stick.phrases.phrases.size(), result->phrases.size());
    EXPECT_EQ(stick.phrases.endBeat + 1, result->endBeat);
    for (int i = 0; i < result->phrases.size(); ++i) {
        const AnlzPhrase& before = stick.phrases.phrases.at(i);
        const AnlzPhrase& after = result->phrases.at(i);
        EXPECT_EQ(before.beat + 1, after.beat) << i;
        EXPECT_EQ(before.fillBeat == 0 ? 0 : before.fillBeat + 1, after.fillBeat) << i;
        EXPECT_EQ(before.beat2 == 0 ? 0 : before.beat2 + 1, after.beat2) << i;
        EXPECT_EQ(before.beat4 == 0 ? 0 : before.beat4 + 1, after.beat4) << i;
        EXPECT_EQ(before.kind, after.kind) << i;
    }
    // Another tempo stays refused (PhrasesDoNotFitAnotherGrid), and so does
    // a move by half a beat.
}
// End of AI-generated text.

} // namespace

// End of AI-generated text.
