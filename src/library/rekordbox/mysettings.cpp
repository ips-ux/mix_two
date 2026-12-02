// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/mysettings.h"

#include <QDir>
#include <QFile>
#include <QPair>
#include <QSaveFile>
#include <QtDebug>

namespace mixxx {
namespace rekordbox {

namespace {

constexpr quint32 kStringsLength = 0x60;
constexpr int kTextFieldLength = 0x20;
constexpr int kPayloadOffset = 0x68;
constexpr int kTrailerLength = 4;

/// What differs between the four files.
struct FileKind {
    const char* fileName;
    const char* brand;
    const char* version;
    int payloadLength;
    /// DJMMYSETTING.DAT: the checksum covers the frame too.
    bool checksumCoversFrame;
    /// The magic number at the start of the payload that the reader
    /// requires (empty: none).
    const char* requiredMagicHex;
    /// The payload of a new stick: the default values and the bytes of
    /// unknown meaning, as rekordbox 6.6.1 writes them.
    const char* defaultPayloadHex;
};

const FileKind& fileKind(DeckSettingsFile file) {
    static const FileKind kMySetting{kMySettingFileName,
            "PIONEER",
            "0.001",
            40,
            false,
            "7856341202000000",
            "7856341202000000818381888101828181010101828080818081800000810000"
            "8181818081800000"};
    static const FileKind kMySetting2{kMySetting2FileName,
            "PIONEER",
            "0.001",
            40,
            false,
            "",
            "8180838381000000000080818500000000000000000000000000000000000000"
            "0000000000000000"};
    static const FileKind kDevSetting{kDevSettingFileName,
            "PIONEER DJ",
            kDevSettingDefaultVersion,
            32,
            false,
            "",
            "7856341201000000010101010101000000000000000000000000000000000000"};
    static const FileKind kDjmMySetting{kDjmMySettingFileName,
            "PioneerDJ",
            "1.000",
            52,
            true,
            "",
            "7856341201000000200000008182808081818081808085828000000000000000"
            "0000000000000000000000000000000000000000"};
    switch (file) {
    case DeckSettingsFile::MySetting:
        return kMySetting;
    case DeckSettingsFile::MySetting2:
        return kMySetting2;
    case DeckSettingsFile::DevSetting:
        return kDevSetting;
    case DeckSettingsFile::DjmMySetting:
        break;
    }
    return kDjmMySetting;
}

QByteArray defaultPayload(DeckSettingsFile file) {
    return QByteArray::fromHex(fileKind(file).defaultPayloadHex);
}

void appendU32(QByteArray* pBytes, quint32 value) {
    for (int i = 0; i < 4; ++i) {
        pBytes->append(static_cast<char>((value >> (8 * i)) & 0xFF));
    }
}

quint32 readU32(const QByteArray& bytes, int offset) {
    quint32 value = 0;
    for (int i = 0; i < 4; ++i) {
        value |= static_cast<quint32>(static_cast<quint8>(bytes.at(offset + i))) << (8 * i);
    }
    return value;
}

void appendText(QByteArray* pBytes, const QByteArray& text) {
    QByteArray field = text.left(kTextFieldLength - 1);
    field.resize(kTextFieldLength, '\0');
    pBytes->append(field);
}

QByteArray frameFile(DeckSettingsFile file, const QByteArray& payload, const QByteArray& version) {
    const FileKind& kind = fileKind(file);
    QByteArray bytes;
    bytes.reserve(kPayloadOffset + payload.size() + kTrailerLength);
    appendU32(&bytes, kStringsLength);
    appendText(&bytes, kind.brand);
    appendText(&bytes, "rekordbox");
    appendText(&bytes, version);
    appendU32(&bytes, static_cast<quint32>(payload.size()));
    bytes.append(payload);
    const quint16 crc = mySettingsCrc16Xmodem(kind.checksumCoversFrame ? bytes : payload);
    bytes.append(static_cast<char>(crc & 0xFF));
    bytes.append(static_cast<char>(crc >> 8));
    bytes.append('\0');
    bytes.append('\0');
    return bytes;
}

void setError(QString* pError, const QString& message) {
    if (pError) {
        *pError = message;
    }
}

/// The payload of a valid file, or nothing.
std::optional<QByteArray> unframeFile(
        DeckSettingsFile file, const QByteArray& bytes, QString* pError) {
    const FileKind& kind = fileKind(file);
    const QString fileName = QLatin1String(kind.fileName);
    const int expectedSize = kPayloadOffset + kind.payloadLength + kTrailerLength;
    if (bytes.size() != expectedSize) {
        setError(pError,
                QStringLiteral("%1: %2 bytes, expected %3")
                        .arg(fileName)
                        .arg(bytes.size())
                        .arg(expectedSize));
        return std::nullopt;
    }
    if (readU32(bytes, 0) != kStringsLength) {
        setError(pError, QStringLiteral("%1: wrong frame").arg(fileName));
        return std::nullopt;
    }
    if (readU32(bytes, kPayloadOffset - 4) != static_cast<quint32>(kind.payloadLength)) {
        setError(pError, QStringLiteral("%1: wrong payload length").arg(fileName));
        return std::nullopt;
    }
    const int checksumOffset = kPayloadOffset + kind.payloadLength;
    if (bytes.at(checksumOffset + 2) != '\0' || bytes.at(checksumOffset + 3) != '\0') {
        setError(pError, QStringLiteral("%1: wrong end of file").arg(fileName));
        return std::nullopt;
    }
    const QByteArray payload = bytes.mid(kPayloadOffset, kind.payloadLength);
    const auto stored = static_cast<quint16>(static_cast<quint8>(bytes.at(checksumOffset)) |
            (static_cast<quint8>(bytes.at(checksumOffset + 1)) << 8));
    const quint16 computed = mySettingsCrc16Xmodem(
            kind.checksumCoversFrame ? bytes.left(checksumOffset) : payload);
    if (stored != computed) {
        setError(pError, QStringLiteral("%1: wrong checksum").arg(fileName));
        return std::nullopt;
    }
    if (!payload.startsWith(QByteArray::fromHex(kind.requiredMagicHex))) {
        setError(pError, QStringLiteral("%1: wrong kind of file").arg(fileName));
        return std::nullopt;
    }
    return payload;
}

QList<DeckSettingsOptionValue> codesFrom(quint8 first, std::initializer_list<const char*> names) {
    QList<DeckSettingsOptionValue> values;
    quint8 code = first;
    for (const char* name : names) {
        values.append(DeckSettingsOptionValue{code++, name});
    }
    return values;
}

QList<DeckSettingsOptionValue> onOff() {
    return codesFrom(0x80, {"off", "on"});
}

QList<DeckSettingsOptionValue> numbers(quint8 first, int count) {
    static const char* const kNumbers[] = {
            "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};
    QList<DeckSettingsOptionValue> values;
    for (int i = 0; i < count; ++i) {
        values.append(DeckSettingsOptionValue{static_cast<quint8>(first + i), kNumbers[i]});
    }
    return values;
}

/// Replaces each unknown option code of `pPayload` with its default, with a
/// warning: a newer player may know more values.
void checkOptionCodes(DeckSettingsFile file, QByteArray* pPayload, QStringList* pWarnings) {
    const QByteArray defaults = defaultPayload(file);
    for (const DeckSettingsOption& option : deckSettingsOptions()) {
        if (option.file != file) {
            continue;
        }
        const auto code = static_cast<quint8>(pPayload->at(option.offset));
        if (option.nameOf(code)) {
            continue;
        }
        const QString warning =
                QStringLiteral("%1: unknown value 0x%2 of %3 at 0x%4; the default is used")
                        .arg(QLatin1String(fileKind(file).fileName))
                        .arg(code, 2, 16, QLatin1Char('0'))
                        .arg(QLatin1String(option.key))
                        .arg(option.offset, 2, 16, QLatin1Char('0'));
        qWarning() << "My Settings:" << warning;
        if (pWarnings) {
            pWarnings->append(warning);
        }
        (*pPayload)[option.offset] = defaults.at(option.offset);
    }
}

template<typename E>
void put(QByteArray* pPayload, int offset, E value) {
    (*pPayload)[offset] = static_cast<char>(static_cast<quint8>(value));
}

template<typename E>
void take(const QByteArray& payload, int offset, E* pValue) {
    *pValue = static_cast<E>(static_cast<quint8>(payload.at(offset)));
}

QByteArray encodeMySetting(const MySetting& s) {
    QByteArray p = defaultPayload(DeckSettingsFile::MySetting);
    put(&p, 0x08, s.onAirDisplay);
    put(&p, 0x09, s.lcdBrightness);
    put(&p, 0x0A, s.quantize);
    put(&p, 0x0B, s.autoCueLevel);
    put(&p, 0x0C, s.language);
    put(&p, 0x0E, s.jogRingBrightness);
    put(&p, 0x0F, s.jogRingIndicator);
    put(&p, 0x10, s.slipFlashing);
    put(&p, 0x14, s.discSlotIllumination);
    put(&p, 0x15, s.ejectLoadLock);
    put(&p, 0x16, s.sync);
    put(&p, 0x17, s.playMode);
    put(&p, 0x18, s.quantizeBeatValue);
    put(&p, 0x19, s.hotCueAutoLoad);
    put(&p, 0x1A, s.hotCueColor);
    put(&p, 0x1D, s.needleLock);
    put(&p, 0x20, s.timeMode);
    put(&p, 0x21, s.jogMode);
    put(&p, 0x22, s.autoCue);
    put(&p, 0x23, s.masterTempo);
    put(&p, 0x24, s.tempoRange);
    put(&p, 0x25, s.phaseMeter);
    return p;
}

MySetting decodeMySetting(const QByteArray& p) {
    MySetting s;
    take(p, 0x08, &s.onAirDisplay);
    take(p, 0x09, &s.lcdBrightness);
    take(p, 0x0A, &s.quantize);
    take(p, 0x0B, &s.autoCueLevel);
    take(p, 0x0C, &s.language);
    take(p, 0x0E, &s.jogRingBrightness);
    take(p, 0x0F, &s.jogRingIndicator);
    take(p, 0x10, &s.slipFlashing);
    take(p, 0x14, &s.discSlotIllumination);
    take(p, 0x15, &s.ejectLoadLock);
    take(p, 0x16, &s.sync);
    take(p, 0x17, &s.playMode);
    take(p, 0x18, &s.quantizeBeatValue);
    take(p, 0x19, &s.hotCueAutoLoad);
    take(p, 0x1A, &s.hotCueColor);
    take(p, 0x1D, &s.needleLock);
    take(p, 0x20, &s.timeMode);
    take(p, 0x21, &s.jogMode);
    take(p, 0x22, &s.autoCue);
    take(p, 0x23, &s.masterTempo);
    take(p, 0x24, &s.tempoRange);
    take(p, 0x25, &s.phaseMeter);
    return s;
}

QByteArray encodeMySetting2(const MySetting2& s) {
    QByteArray p = defaultPayload(DeckSettingsFile::MySetting2);
    put(&p, 0x00, s.vinylSpeedAdjust);
    put(&p, 0x01, s.jogDisplayMode);
    put(&p, 0x02, s.padButtonBrightness);
    put(&p, 0x03, s.jogLcdBrightness);
    put(&p, 0x04, s.waveformDivisions);
    put(&p, 0x0A, s.waveformOrPhaseMeter);
    put(&p, 0x0C, s.beatJumpBeatValue);
    return p;
}

MySetting2 decodeMySetting2(const QByteArray& p) {
    MySetting2 s;
    take(p, 0x00, &s.vinylSpeedAdjust);
    take(p, 0x01, &s.jogDisplayMode);
    take(p, 0x02, &s.padButtonBrightness);
    take(p, 0x03, &s.jogLcdBrightness);
    take(p, 0x04, &s.waveformDivisions);
    take(p, 0x0A, &s.waveformOrPhaseMeter);
    take(p, 0x0C, &s.beatJumpBeatValue);
    return s;
}

QByteArray encodeDevSetting(const DevSetting& s) {
    QByteArray p = defaultPayload(DeckSettingsFile::DevSetting);
    put(&p, 0x09, s.overviewWaveformType);
    put(&p, 0x0A, s.waveformColor);
    put(&p, 0x0C, s.keyDisplayFormat);
    put(&p, 0x0D, s.waveformCurrentPosition);
    return p;
}

DevSetting decodeDevSetting(const QByteArray& p) {
    DevSetting s;
    take(p, 0x09, &s.overviewWaveformType);
    take(p, 0x0A, &s.waveformColor);
    take(p, 0x0C, &s.keyDisplayFormat);
    take(p, 0x0D, &s.waveformCurrentPosition);
    return s;
}

constexpr int kMidiChannelOffset = 0x14;

QByteArray encodeDjmMySetting(const DjmMySetting& s) {
    QByteArray p = defaultPayload(DeckSettingsFile::DjmMySetting);
    put(&p, 0x0C, s.channelFaderCurve);
    put(&p, 0x0D, s.crossfaderCurve);
    put(&p, 0x0E, s.headphonesPreEq);
    put(&p, 0x0F, s.headphonesMonoSplit);
    put(&p, 0x10, s.beatFxQuantize);
    put(&p, 0x11, s.micLowCut);
    put(&p, 0x12, s.talkOverMode);
    put(&p, 0x13, s.talkOverLevel);
    // A channel out of 1 to 16 is written as channel 1.
    const int channel = (s.midiChannel >= 1 && s.midiChannel <= 16) ? s.midiChannel : 1;
    p[kMidiChannelOffset] = static_cast<char>(0x80 + channel - 1);
    put(&p, 0x15, s.midiButtonType);
    put(&p, 0x16, s.displayBrightness);
    put(&p, 0x17, s.indicatorBrightness);
    put(&p, 0x18, s.channelFaderCurveLongFader);
    return p;
}

DjmMySetting decodeDjmMySetting(const QByteArray& p) {
    DjmMySetting s;
    take(p, 0x0C, &s.channelFaderCurve);
    take(p, 0x0D, &s.crossfaderCurve);
    take(p, 0x0E, &s.headphonesPreEq);
    take(p, 0x0F, &s.headphonesMonoSplit);
    take(p, 0x10, &s.beatFxQuantize);
    take(p, 0x11, &s.micLowCut);
    take(p, 0x12, &s.talkOverMode);
    take(p, 0x13, &s.talkOverLevel);
    s.midiChannel = static_cast<quint8>(p.at(kMidiChannelOffset)) - 0x80 + 1;
    take(p, 0x15, &s.midiButtonType);
    take(p, 0x16, &s.displayBrightness);
    take(p, 0x17, &s.indicatorBrightness);
    take(p, 0x18, &s.channelFaderCurveLongFader);
    return s;
}

QByteArray encode(const DeckSettings& settings, DeckSettingsFile file) {
    switch (file) {
    case DeckSettingsFile::MySetting:
        return encodeMySetting(settings.mySetting);
    case DeckSettingsFile::MySetting2:
        return encodeMySetting2(settings.mySetting2);
    case DeckSettingsFile::DevSetting:
        return encodeDevSetting(settings.devSetting);
    case DeckSettingsFile::DjmMySetting:
        break;
    }
    return encodeDjmMySetting(settings.djmMySetting);
}

void decodeInto(DeckSettings* pSettings, DeckSettingsFile file, const QByteArray& payload) {
    switch (file) {
    case DeckSettingsFile::MySetting:
        pSettings->mySetting = decodeMySetting(payload);
        return;
    case DeckSettingsFile::MySetting2:
        pSettings->mySetting2 = decodeMySetting2(payload);
        return;
    case DeckSettingsFile::DevSetting:
        pSettings->devSetting = decodeDevSetting(payload);
        return;
    case DeckSettingsFile::DjmMySetting:
        pSettings->djmMySetting = decodeDjmMySetting(payload);
        return;
    }
}

/// The payload of a valid file with every unknown option code replaced by
/// its default.
std::optional<QByteArray> readPayload(DeckSettingsFile file,
        const QByteArray& bytes,
        QString* pError,
        QStringList* pWarnings) {
    std::optional<QByteArray> payload = unframeFile(file, bytes, pError);
    if (payload) {
        checkOptionCodes(file, &*payload, pWarnings);
    }
    return payload;
}

} // namespace

const char* DeckSettingsOption::nameOf(quint8 code) const {
    for (const DeckSettingsOptionValue& value : values) {
        if (value.code == code) {
            return value.name;
        }
    }
    return nullptr;
}

std::optional<quint8> DeckSettingsOption::codeOf(const QString& name) const {
    for (const DeckSettingsOptionValue& value : values) {
        if (name == QLatin1String(value.name)) {
            return value.code;
        }
    }
    return std::nullopt;
}

const QList<DeckSettingsOption>& deckSettingsOptions() {
    using F = DeckSettingsFile;
    static const QList<DeckSettingsOption> kOptions = {
            // MYSETTING.DAT
            {F::MySetting, 0x08, "onAirDisplay", onOff()},
            {F::MySetting, 0x09, "lcdBrightness", numbers(0x81, 5)},
            {F::MySetting, 0x0A, "quantize", onOff()},
            {F::MySetting,
                    0x0B,
                    "autoCueLevel",
                    codesFrom(0x80,
                            {"-36dB",
                                    "-42dB",
                                    "-48dB",
                                    "-54dB",
                                    "-60dB",
                                    "-66dB",
                                    "-72dB",
                                    "-78dB",
                                    "memory"})},
            {F::MySetting,
                    0x0C,
                    "language",
                    codesFrom(0x81,
                            {"english",
                                    "french",
                                    "german",
                                    "italian",
                                    "dutch",
                                    "spanish",
                                    "russian",
                                    "korean",
                                    "chineseSimplified",
                                    "chineseTraditional",
                                    "japanese",
                                    "portuguese",
                                    "swedish",
                                    "czech",
                                    "hungarian",
                                    "danish",
                                    "greek",
                                    "turkish"})},
            {F::MySetting, 0x0E, "jogRingBrightness", codesFrom(0x80, {"off", "dark", "bright"})},
            {F::MySetting, 0x0F, "jogRingIndicator", onOff()},
            {F::MySetting, 0x10, "slipFlashing", onOff()},
            {F::MySetting,
                    0x14,
                    "discSlotIllumination",
                    codesFrom(0x80, {"off", "dark", "bright"})},
            {F::MySetting, 0x15, "ejectLoadLock", codesFrom(0x80, {"unlock", "lock"})},
            {F::MySetting, 0x16, "sync", onOff()},
            {F::MySetting, 0x17, "playMode", codesFrom(0x80, {"continue", "single"})},
            {F::MySetting,
                    0x18,
                    "quantizeBeatValue",
                    codesFrom(0x80, {"1", "1/2", "1/4", "1/8"})},
            {F::MySetting,
                    0x19,
                    "hotCueAutoLoad",
                    codesFrom(0x80, {"off", "on", "rekordboxSetting"})},
            {F::MySetting, 0x1A, "hotCueColor", onOff()},
            {F::MySetting, 0x1D, "needleLock", codesFrom(0x80, {"unlock", "lock"})},
            {F::MySetting, 0x20, "timeMode", codesFrom(0x80, {"elapsed", "remain"})},
            {F::MySetting, 0x21, "jogMode", codesFrom(0x80, {"cdj", "vinyl"})},
            {F::MySetting, 0x22, "autoCue", onOff()},
            {F::MySetting, 0x23, "masterTempo", onOff()},
            {F::MySetting, 0x24, "tempoRange", codesFrom(0x80, {"6", "10", "16", "wide"})},
            {F::MySetting, 0x25, "phaseMeter", codesFrom(0x80, {"type1", "type2"})},
            // MYSETTING2.DAT
            {F::MySetting2,
                    0x00,
                    "vinylSpeedAdjust",
                    codesFrom(0x80, {"touchAndRelease", "touch", "release"})},
            {F::MySetting2,
                    0x01,
                    "jogDisplayMode",
                    codesFrom(0x80, {"auto", "info", "simple", "artwork"})},
            {F::MySetting2, 0x02, "padButtonBrightness", numbers(0x81, 4)},
            {F::MySetting2, 0x03, "jogLcdBrightness", numbers(0x81, 5)},
            {F::MySetting2, 0x04, "waveformDivisions", codesFrom(0x80, {"timeScale", "phrase"})},
            {F::MySetting2,
                    0x0A,
                    "waveformOrPhaseMeter",
                    codesFrom(0x80, {"waveform", "phaseMeter"})},
            {F::MySetting2,
                    0x0C,
                    "beatJumpBeatValue",
                    codesFrom(0x80, {"1/2", "1", "2", "4", "8", "16", "32", "64"})},
            // DEVSETTING.DAT
            {F::DevSetting,
                    0x09,
                    "overviewWaveformType",
                    codesFrom(0x01, {"halfWaveform", "fullWaveform"})},
            {F::DevSetting,
                    0x0A,
                    "waveformColor",
                    {{0x01, "blue"}, {0x03, "rgb"}, {0x04, "threeBand"}}},
            {F::DevSetting,
                    0x0C,
                    "keyDisplayFormat",
                    codesFrom(0x01, {"classic", "alphanumeric"})},
            {F::DevSetting,
                    0x0D,
                    "waveformCurrentPosition",
                    codesFrom(0x01, {"center", "left"})},
            // DJMMYSETTING.DAT
            {F::DjmMySetting,
                    0x0C,
                    "channelFaderCurve",
                    codesFrom(0x80, {"steepTop", "linear", "steepBottom"})},
            {F::DjmMySetting,
                    0x0D,
                    "crossfaderCurve",
                    codesFrom(0x80, {"constantPower", "slowCut", "fastCut"})},
            {F::DjmMySetting, 0x0E, "headphonesPreEq", codesFrom(0x80, {"postEq", "preEq"})},
            {F::DjmMySetting,
                    0x0F,
                    "headphonesMonoSplit",
                    codesFrom(0x80, {"stereo", "monoSplit"})},
            {F::DjmMySetting, 0x10, "beatFxQuantize", onOff()},
            {F::DjmMySetting, 0x11, "micLowCut", onOff()},
            {F::DjmMySetting, 0x12, "talkOverMode", codesFrom(0x80, {"advanced", "normal"})},
            {F::DjmMySetting,
                    0x13,
                    "talkOverLevel",
                    codesFrom(0x80, {"-24dB", "-18dB", "-12dB", "-6dB"})},
            {F::DjmMySetting, kMidiChannelOffset, "midiChannel", numbers(0x80, 16)},
            {F::DjmMySetting, 0x15, "midiButtonType", codesFrom(0x80, {"toggle", "trigger"})},
            {F::DjmMySetting,
                    0x16,
                    "displayBrightness",
                    codesFrom(0x80, {"white", "1", "2", "3", "4", "5"})},
            {F::DjmMySetting, 0x17, "indicatorBrightness", numbers(0x80, 3)},
            {F::DjmMySetting,
                    0x18,
                    "channelFaderCurveLongFader",
                    codesFrom(0x80, {"exponential", "smooth", "linear"})},
    };
    return kOptions;
}

quint8 deckSettingsOptionCode(const DeckSettings& settings, const DeckSettingsOption& option) {
    return static_cast<quint8>(encode(settings, option.file).at(option.offset));
}

bool setDeckSettingsOptionCode(
        DeckSettings* pSettings, const DeckSettingsOption& option, quint8 code) {
    if (!option.nameOf(code)) {
        return false;
    }
    QByteArray payload = encode(*pSettings, option.file);
    payload[option.offset] = static_cast<char>(code);
    decodeInto(pSettings, option.file, payload);
    return true;
}

quint16 mySettingsCrc16Xmodem(const QByteArray& data) {
    quint16 crc = 0;
    for (const char byte : data) {
        crc ^= static_cast<quint16>(static_cast<quint8>(byte) << 8);
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000) ? static_cast<quint16>((crc << 1) ^ 0x1021)
                                 : static_cast<quint16>(crc << 1);
        }
    }
    return crc;
}

QByteArray writeMySettingFile(const MySetting& setting) {
    return frameFile(DeckSettingsFile::MySetting,
            encodeMySetting(setting),
            fileKind(DeckSettingsFile::MySetting).version);
}

QByteArray writeMySetting2File(const MySetting2& setting) {
    return frameFile(DeckSettingsFile::MySetting2,
            encodeMySetting2(setting),
            fileKind(DeckSettingsFile::MySetting2).version);
}

QByteArray writeDevSettingFile(const DevSetting& setting, const QByteArray& version) {
    return frameFile(DeckSettingsFile::DevSetting, encodeDevSetting(setting), version);
}

QByteArray writeDjmMySettingFile(const DjmMySetting& setting) {
    return frameFile(DeckSettingsFile::DjmMySetting,
            encodeDjmMySetting(setting),
            fileKind(DeckSettingsFile::DjmMySetting).version);
}

std::optional<MySetting> readMySettingFile(
        const QByteArray& bytes, QString* pError, QStringList* pWarnings) {
    const auto payload = readPayload(DeckSettingsFile::MySetting, bytes, pError, pWarnings);
    if (!payload) {
        return std::nullopt;
    }
    return decodeMySetting(*payload);
}

std::optional<MySetting2> readMySetting2File(
        const QByteArray& bytes, QString* pError, QStringList* pWarnings) {
    const auto payload = readPayload(DeckSettingsFile::MySetting2, bytes, pError, pWarnings);
    if (!payload) {
        return std::nullopt;
    }
    return decodeMySetting2(*payload);
}

std::optional<DevSetting> readDevSettingFile(
        const QByteArray& bytes, QString* pError, QStringList* pWarnings) {
    const auto payload = readPayload(DeckSettingsFile::DevSetting, bytes, pError, pWarnings);
    if (!payload) {
        return std::nullopt;
    }
    return decodeDevSetting(*payload);
}

std::optional<DjmMySetting> readDjmMySettingFile(
        const QByteArray& bytes, QString* pError, QStringList* pWarnings) {
    const auto payload = readPayload(DeckSettingsFile::DjmMySetting, bytes, pError, pWarnings);
    if (!payload) {
        return std::nullopt;
    }
    return decodeDjmMySetting(*payload);
}

bool writeDeckSettingsFiles(const QString& pioneerDirPath,
        const DeckSettings& settings,
        QString* pError) {
    if (!QDir().mkpath(pioneerDirPath)) {
        setError(pError, QStringLiteral("Cannot make the folder %1").arg(pioneerDirPath));
        return false;
    }
    const QDir dir(pioneerDirPath);
    const QList<QPair<const char*, QByteArray>> files = {
            {kMySettingFileName, writeMySettingFile(settings.mySetting)},
            {kMySetting2FileName, writeMySetting2File(settings.mySetting2)},
            {kDevSettingFileName, writeDevSettingFile(settings.devSetting)},
            {kDjmMySettingFileName, writeDjmMySettingFile(settings.djmMySetting)},
    };
    for (const auto& nameAndBytes : files) {
        const QByteArray& bytes = nameAndBytes.second;
        QSaveFile file(dir.filePath(QString::fromLatin1(nameAndBytes.first)));
        // A stick with FAT32 may refuse the rename of a temporary file.
        file.setDirectWriteFallback(true);
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() ||
                !file.commit()) {
            setError(pError,
                    QStringLiteral("Cannot write %1: %2").arg(file.fileName(), file.errorString()));
            return false;
        }
    }
    return true;
}

std::optional<DeckSettings> readDeckSettingsFiles(
        const QString& pioneerDirPath, QString* pError, QStringList* pWarnings) {
    const QDir dir(pioneerDirPath);
    DeckSettings settings;
    for (const DeckSettingsFile kind : {DeckSettingsFile::MySetting,
                 DeckSettingsFile::MySetting2,
                 DeckSettingsFile::DevSetting,
                 DeckSettingsFile::DjmMySetting}) {
        QFile file(dir.filePath(QString::fromLatin1(fileKind(kind).fileName)));
        if (!file.open(QIODevice::ReadOnly)) {
            setError(pError,
                    QStringLiteral("Cannot read %1: %2").arg(file.fileName(), file.errorString()));
            return std::nullopt;
        }
        const auto payload = readPayload(kind, file.readAll(), pError, pWarnings);
        if (!payload) {
            return std::nullopt;
        }
        decodeInto(&settings, kind, *payload);
    }
    return settings;
}

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
