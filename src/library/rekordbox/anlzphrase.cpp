// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/anlzphrase.h"

namespace mixxx {
namespace rekordbox {

namespace {

// The layout of a PSSI section. All values are big-endian.
constexpr int kHeaderBytes = 0x20;     // the section header with the phrase header
constexpr int kEntryBytes = 24;        // one phrase
constexpr int kMaskStart = 0x12;       // the mask starts at the mood
constexpr int kLenEntryBytesAt = 0x0c; // u4, always 24
constexpr int kLenEntriesAt = 0x10;    // u2, the phrase count
constexpr int kMoodAt = 0x12;
constexpr int kEndBeatAt = 0x1a;
constexpr int kHeaderBytesAt = 0x1c; // two bytes of unknown meaning
constexpr int kBankAt = 0x1e;

constexpr quint8 kMaskBase[19] = {0xCB,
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

class Writer {
  public:
    Writer& u8(quint8 value) {
        m_bytes.append(static_cast<char>(value));
        return *this;
    }
    Writer& u16(quint16 value) {
        return u8(static_cast<quint8>(value >> 8)).u8(static_cast<quint8>(value & 0xff));
    }
    Writer& u32(quint32 value) {
        return u16(static_cast<quint16>(value >> 16)).u16(static_cast<quint16>(value & 0xffff));
    }
    Writer& zeros(int count) {
        m_bytes.append(QByteArray(count, '\0'));
        return *this;
    }
    QByteArray& bytes() {
        return m_bytes;
    }

  private:
    QByteArray m_bytes;
};

quint8 u8At(const QByteArray& bytes, int offset) {
    return static_cast<quint8>(bytes.at(offset));
}

quint16 u16At(const QByteArray& bytes, int offset) {
    return static_cast<quint16>((u8At(bytes, offset) << 8) | u8At(bytes, offset + 1));
}

quint32 u32At(const QByteArray& bytes, int offset) {
    return (static_cast<quint32>(u16At(bytes, offset)) << 16) | u16At(bytes, offset + 2);
}

/// XORs the bytes from the mood to the end with the mask (both ways).
void applyMask(QByteArray* pSection, int phraseCount) {
    const QByteArray mask = anlz::phraseMask(phraseCount);
    for (int i = kMaskStart; i < pSection->size(); ++i) {
        (*pSection)[i] = static_cast<char>(
                u8At(*pSection, i) ^ u8At(mask, (i - kMaskStart) % mask.size()));
    }
}

/// One reading of unmasked section bytes whose size is already checked.
/// Returns nullopt when the reading is not plausible.
std::optional<AnlzPhrases> readPlain(const QByteArray& bytes, int phraseCount) {
    AnlzPhrases result;
    result.mood = u16At(bytes, kMoodAt);
    if (result.mood < 1 || result.mood > 3) {
        return std::nullopt;
    }
    result.endBeat = u16At(bytes, kEndBeatAt);
    result.headerBytes = {u8At(bytes, kHeaderBytesAt), u8At(bytes, kHeaderBytesAt + 1)};
    result.bank = u8At(bytes, kBankAt);
    result.phrases.reserve(phraseCount);
    for (int i = 0; i < phraseCount; ++i) {
        const int at = kHeaderBytes + kEntryBytes * i;
        if (u16At(bytes, at) != i + 1) {
            return std::nullopt;
        }
        AnlzPhrase phrase;
        phrase.beat = u16At(bytes, at + 2);
        phrase.kind = u16At(bytes, at + 4);
        phrase.k1 = u8At(bytes, at + 7);
        phrase.k2 = u8At(bytes, at + 9);
        phrase.b = u8At(bytes, at + 11);
        phrase.beat2 = u16At(bytes, at + 12);
        phrase.beat3 = u16At(bytes, at + 14);
        phrase.beat4 = u16At(bytes, at + 16);
        phrase.k3 = u8At(bytes, at + 19);
        phrase.fill = u8At(bytes, at + 21);
        phrase.fillBeat = u16At(bytes, at + 22);
        result.phrases.append(phrase);
    }
    return result;
}

} // namespace

namespace anlz {

QByteArray phraseMask(int phraseCount) {
    QByteArray mask;
    mask.reserve(static_cast<int>(sizeof(kMaskBase)));
    for (const quint8 base : kMaskBase) {
        mask.append(static_cast<char>((base + phraseCount) & 0xff));
    }
    return mask;
}

QByteArray phraseSection(const AnlzPhrases& phrases, bool masked) {
    const int count = static_cast<int>(phrases.phrases.size());
    Writer writer;
    writer.bytes().append("PSSI", 4);
    writer.u32(kHeaderBytes)
            .u32(static_cast<quint32>(kHeaderBytes + kEntryBytes * count))
            .u32(kEntryBytes)
            .u16(static_cast<quint16>(count))
            .u16(phrases.mood)
            .zeros(6)
            .u16(phrases.endBeat)
            .u8(phrases.headerBytes[0])
            .u8(phrases.headerBytes[1])
            .u8(phrases.bank)
            .u8(0);
    for (int i = 0; i < count; ++i) {
        const AnlzPhrase& phrase = phrases.phrases[i];
        writer.u16(static_cast<quint16>(i + 1))
                .u16(phrase.beat)
                .u16(phrase.kind)
                .u8(0)
                .u8(phrase.k1)
                .u8(0)
                .u8(phrase.k2)
                .u8(0)
                .u8(phrase.b)
                .u16(phrase.beat2)
                .u16(phrase.beat3)
                .u16(phrase.beat4)
                .u8(0)
                .u8(phrase.k3)
                .u8(0)
                .u8(phrase.fill)
                .u16(phrase.fillBeat);
    }
    if (masked) {
        applyMask(&writer.bytes(), count);
    }
    return writer.bytes();
}

std::optional<AnlzPhrases> phrasesFromSection(
        const QByteArray& section, bool* pMasked) {
    if (section.size() < kHeaderBytes || !section.startsWith("PSSI") ||
            u32At(section, 4) != static_cast<quint32>(kHeaderBytes) ||
            u32At(section, 8) != static_cast<quint32>(section.size()) ||
            u32At(section, kLenEntryBytesAt) != static_cast<quint32>(kEntryBytes)) {
        return std::nullopt;
    }
    const int count = u16At(section, kLenEntriesAt);
    if (section.size() != kHeaderBytes + kEntryBytes * count) {
        return std::nullopt;
    }
    // Both readings are tried. In practice at most one is plausible: the
    // mask changes the mood bytes so that only one reading gives a mood of
    // 1-3. If both were plausible, the unmasked reading wins, as the parser
    // decides (masked only when the raw mood is above 20).
    std::optional<AnlzPhrases> result = readPlain(section, count);
    bool masked = false;
    if (!result) {
        QByteArray unmasked = section;
        applyMask(&unmasked, count);
        result = readPlain(unmasked, count);
        masked = result.has_value();
    }
    if (result && pMasked) {
        *pMasked = masked;
    }
    return result;
}

} // namespace anlz

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
