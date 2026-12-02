#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QtGlobal>
#include <optional>

namespace mixxx {
namespace rekordbox {

/// Mix Two: the player settings files that rekordbox writes to /PIONEER/ on a
/// stick (the "My Settings" page of rekordbox 6 > Preferences > DJ System).
///
/// Each file has the same frame, little endian:
///   0x00 u32  length of the three strings (always 0x60)
///   0x04 32 bytes brand, NUL-padded ("PIONEER", "PIONEER DJ", "PioneerDJ")
///   0x24 32 bytes software, NUL-padded ("rekordbox")
///   0x44 32 bytes version, NUL-padded (it differs per file)
///   0x64 u32  length of the payload (40, 40, 32 or 52 bytes)
///   0x68 payload
///   then u16 CRC-16/XMODEM and u16 zero.
/// The CRC covers the payload; for DJMMYSETTING.DAT it covers every byte
/// before it, the frame included.
///
/// Most values are option codes from 0x80 up; the enum values below are
/// the bytes in the file.

enum class MySettingOnOff : quint8 {
    Off = 0x80,
    On = 0x81,
};

enum class MySettingBrightness5 : quint8 {
    One = 0x81,
    Two,
    Three,
    Four,
    Five,
};

enum class MySettingAutoCueLevel : quint8 {
    Minus36dB = 0x80,
    Minus42dB,
    Minus48dB,
    Minus54dB,
    Minus60dB,
    Minus66dB,
    Minus72dB,
    Minus78dB,
    Memory = 0x88,
};

enum class MySettingLanguage : quint8 {
    English = 0x81,
    French,
    German,
    Italian,
    Dutch,
    Spanish,
    Russian,
    Korean,
    ChineseSimplified,
    ChineseTraditional,
    Japanese,
    Portuguese,
    Swedish,
    Czech,
    Hungarian,
    Danish,
    Greek,
    Turkish = 0x92,
};

enum class MySettingOffDarkBright : quint8 {
    Off = 0x80,
    Dark,
    Bright,
};

enum class MySettingLock : quint8 {
    Unlock = 0x80,
    Lock = 0x81,
};

enum class MySettingPlayMode : quint8 {
    Continue = 0x80,
    Single = 0x81,
};

enum class MySettingQuantizeBeatValue : quint8 {
    OneBeat = 0x80,
    HalfBeat,
    QuarterBeat,
    EighthBeat,
};

enum class MySettingHotCueAutoLoad : quint8 {
    Off = 0x80,
    On = 0x81,
    RekordboxSetting = 0x82,
};

enum class MySettingTimeMode : quint8 {
    Elapsed = 0x80,
    Remain = 0x81,
};

enum class MySettingJogMode : quint8 {
    Cdj = 0x80,
    Vinyl = 0x81,
};

enum class MySettingTempoRange : quint8 {
    SixPercent = 0x80,
    TenPercent,
    SixteenPercent,
    Wide,
};

enum class MySettingPhaseMeter : quint8 {
    Type1 = 0x80,
    Type2 = 0x81,
};

/// MYSETTING.DAT: the main player settings (payload 40 bytes).
/// Defaults are the values rekordbox 6 writes for a new stick.
struct MySetting {
    MySettingOnOff onAirDisplay = MySettingOnOff::On;                 // 0x08
    MySettingBrightness5 lcdBrightness = MySettingBrightness5::Three; // 0x09
    MySettingOnOff quantize = MySettingOnOff::On;                     // 0x0A
    MySettingAutoCueLevel autoCueLevel = MySettingAutoCueLevel::Memory; // 0x0B
    MySettingLanguage language = MySettingLanguage::English;          // 0x0C
    MySettingOffDarkBright jogRingBrightness = MySettingOffDarkBright::Bright; // 0x0E
    MySettingOnOff jogRingIndicator = MySettingOnOff::On;             // 0x0F
    MySettingOnOff slipFlashing = MySettingOnOff::On;                 // 0x10
    MySettingOffDarkBright discSlotIllumination = MySettingOffDarkBright::Bright; // 0x14
    MySettingLock ejectLoadLock = MySettingLock::Unlock;              // 0x15
    MySettingOnOff sync = MySettingOnOff::Off;                        // 0x16
    MySettingPlayMode playMode = MySettingPlayMode::Single;           // 0x17
    MySettingQuantizeBeatValue quantizeBeatValue = MySettingQuantizeBeatValue::OneBeat; // 0x18
    MySettingHotCueAutoLoad hotCueAutoLoad = MySettingHotCueAutoLoad::On; // 0x19
    MySettingOnOff hotCueColor = MySettingOnOff::Off;                 // 0x1A
    MySettingLock needleLock = MySettingLock::Lock;                   // 0x1D
    MySettingTimeMode timeMode = MySettingTimeMode::Remain;           // 0x20
    MySettingJogMode jogMode = MySettingJogMode::Vinyl;               // 0x21
    MySettingOnOff autoCue = MySettingOnOff::On;                      // 0x22
    MySettingOnOff masterTempo = MySettingOnOff::Off;                 // 0x23
    MySettingTempoRange tempoRange = MySettingTempoRange::TenPercent; // 0x24
    MySettingPhaseMeter phaseMeter = MySettingPhaseMeter::Type1;      // 0x25

    bool operator==(const MySetting& other) const = default;
};

enum class MySettingVinylSpeedAdjust : quint8 {
    TouchRelease = 0x80,
    Touch,
    Release,
};

enum class MySettingJogDisplayMode : quint8 {
    Auto = 0x80,
    Info,
    Simple,
    Artwork,
};

enum class MySettingBrightness4 : quint8 {
    One = 0x81,
    Two,
    Three,
    Four,
};

enum class MySettingWaveformDivisions : quint8 {
    TimeScale = 0x80,
    Phrase = 0x81,
};

enum class MySettingWaveformOrPhaseMeter : quint8 {
    Waveform = 0x80,
    PhaseMeter = 0x81,
};

enum class MySettingBeatJumpBeatValue : quint8 {
    HalfBeat = 0x80,
    OneBeat,
    TwoBeats,
    FourBeats,
    EightBeats,
    SixteenBeats,
    ThirtyTwoBeats,
    SixtyFourBeats,
};

/// MYSETTING2.DAT: later player settings (payload 40 bytes).
struct MySetting2 {
    MySettingVinylSpeedAdjust vinylSpeedAdjust = MySettingVinylSpeedAdjust::Touch; // 0x00
    MySettingJogDisplayMode jogDisplayMode = MySettingJogDisplayMode::Auto;      // 0x01
    MySettingBrightness4 padButtonBrightness = MySettingBrightness4::Three;      // 0x02
    MySettingBrightness5 jogLcdBrightness = MySettingBrightness5::Three;         // 0x03
    MySettingWaveformDivisions waveformDivisions = MySettingWaveformDivisions::Phrase; // 0x04
    MySettingWaveformOrPhaseMeter waveformOrPhaseMeter =
            MySettingWaveformOrPhaseMeter::Waveform; // 0x0A
    MySettingBeatJumpBeatValue beatJumpBeatValue =
            MySettingBeatJumpBeatValue::SixteenBeats; // 0x0C

    bool operator==(const MySetting2& other) const = default;
};

enum class DevSettingOverviewWaveformType : quint8 {
    HalfWaveform = 0x01,
    FullWaveform = 0x02,
};

enum class DevSettingWaveformColor : quint8 {
    Blue = 0x01,
    Rgb = 0x03,
    ThreeBand = 0x04,
};

enum class DevSettingKeyDisplayFormat : quint8 {
    Classic = 0x01,
    Alphanumeric = 0x02,
};

enum class DevSettingWaveformCurrentPosition : quint8 {
    Center = 0x01,
    Left = 0x02,
};

/// DEVSETTING.DAT: the device settings of rekordbox's "General" group
/// (payload 32 bytes). These values are not option codes from 0x80.
struct DevSetting {
    DevSettingOverviewWaveformType overviewWaveformType =
            DevSettingOverviewWaveformType::HalfWaveform; // 0x09
    DevSettingWaveformColor waveformColor = DevSettingWaveformColor::Blue; // 0x0A
    DevSettingKeyDisplayFormat keyDisplayFormat =
            DevSettingKeyDisplayFormat::Classic; // 0x0C
    DevSettingWaveformCurrentPosition waveformCurrentPosition =
            DevSettingWaveformCurrentPosition::Center; // 0x0D

    bool operator==(const DevSetting& other) const = default;
};

enum class DjmChannelFaderCurve : quint8 {
    SteepTop = 0x80,
    Linear,
    SteepBottom,
};

enum class DjmCrossfaderCurve : quint8 {
    ConstantPower = 0x80,
    SlowCut,
    FastCut,
};

enum class DjmHeadphonesPreEq : quint8 {
    PostEq = 0x80,
    PreEq = 0x81,
};

enum class DjmHeadphonesMonoSplit : quint8 {
    Stereo = 0x80,
    MonoSplit = 0x81,
};

enum class DjmTalkOverMode : quint8 {
    Advanced = 0x80,
    Normal = 0x81,
};

enum class DjmTalkOverLevel : quint8 {
    Minus24dB = 0x80,
    Minus18dB,
    Minus12dB,
    Minus6dB,
};

enum class DjmMidiButtonType : quint8 {
    Toggle = 0x80,
    Trigger = 0x81,
};

enum class DjmDisplayBrightness : quint8 {
    White = 0x80,
    One,
    Two,
    Three,
    Four,
    Five,
};

enum class DjmIndicatorBrightness : quint8 {
    One = 0x80,
    Two,
    Three,
};

enum class DjmChannelFaderCurveLongFader : quint8 {
    Exponential = 0x80,
    Smooth,
    Linear,
};

/// DJMMYSETTING.DAT: the mixer settings (payload 52 bytes).
struct DjmMySetting {
    DjmChannelFaderCurve channelFaderCurve = DjmChannelFaderCurve::Linear; // 0x0C
    DjmCrossfaderCurve crossfaderCurve = DjmCrossfaderCurve::FastCut;      // 0x0D
    DjmHeadphonesPreEq headphonesPreEq = DjmHeadphonesPreEq::PostEq;       // 0x0E
    DjmHeadphonesMonoSplit headphonesMonoSplit = DjmHeadphonesMonoSplit::Stereo; // 0x0F
    MySettingOnOff beatFxQuantize = MySettingOnOff::On;                    // 0x10
    MySettingOnOff micLowCut = MySettingOnOff::On;                         // 0x11
    DjmTalkOverMode talkOverMode = DjmTalkOverMode::Advanced;              // 0x12
    DjmTalkOverLevel talkOverLevel = DjmTalkOverLevel::Minus18dB;          // 0x13
    /// MIDI channel 1 to 16 (stored as 0x80 + channel - 1).
    int midiChannel = 1; // 0x14
    DjmMidiButtonType midiButtonType = DjmMidiButtonType::Toggle;          // 0x15
    DjmDisplayBrightness displayBrightness = DjmDisplayBrightness::Five;   // 0x16
    DjmIndicatorBrightness indicatorBrightness = DjmIndicatorBrightness::Three; // 0x17
    DjmChannelFaderCurveLongFader channelFaderCurveLongFader =
            DjmChannelFaderCurveLongFader::Exponential; // 0x18

    bool operator==(const DjmMySetting& other) const = default;
};

/// The four files of one stick.
struct DeckSettings {
    MySetting mySetting;
    MySetting2 mySetting2;
    DevSetting devSetting;
    DjmMySetting djmMySetting;

    bool operator==(const DeckSettings& other) const = default;
};

inline constexpr const char* kMySettingFileName = "MYSETTING.DAT";
inline constexpr const char* kMySetting2FileName = "MYSETTING2.DAT";
inline constexpr const char* kDevSettingFileName = "DEVSETTING.DAT";
inline constexpr const char* kDjmMySettingFileName = "DJMMYSETTING.DAT";

/// The version text that DEVSETTING.DAT carries: the rekordbox version.
inline constexpr const char* kDevSettingDefaultVersion = "6.8.5";

/// CRC-16/XMODEM (polynomial 0x1021, start 0, no reflection, no final XOR).
quint16 mySettingsCrc16Xmodem(const QByteArray& data);

/// The complete file bytes.
QByteArray writeMySettingFile(const MySetting& setting);
QByteArray writeMySetting2File(const MySetting2& setting);
QByteArray writeDevSettingFile(const DevSetting& setting,
        const QByteArray& version = kDevSettingDefaultVersion);
QByteArray writeDjmMySettingFile(const DjmMySetting& setting);

/// Reads a file that rekordbox or a player wrote. Returns nothing (and
/// sets `pError`) when the size, the frame lengths, the payload length,
/// the checksum or (MYSETTING.DAT) the magic number is wrong. The brand
/// and version texts are not checked. An option code that Mix Two does
/// not know (a newer player may add values) gives the default of that
/// option and a line in `pWarnings`; the file is still read.
std::optional<MySetting> readMySettingFile(const QByteArray& bytes,
        QString* pError = nullptr,
        QStringList* pWarnings = nullptr);
std::optional<MySetting2> readMySetting2File(const QByteArray& bytes,
        QString* pError = nullptr,
        QStringList* pWarnings = nullptr);
std::optional<DevSetting> readDevSettingFile(const QByteArray& bytes,
        QString* pError = nullptr,
        QStringList* pWarnings = nullptr);
std::optional<DjmMySetting> readDjmMySettingFile(const QByteArray& bytes,
        QString* pError = nullptr,
        QStringList* pWarnings = nullptr);

/// Writes the four files into `pioneerDirPath` (the stick's PIONEER
/// folder), replacing files that exist. The folder is made if needed.
bool writeDeckSettingsFiles(const QString& pioneerDirPath,
        const DeckSettings& settings,
        QString* pError = nullptr);

/// Reads the four files from `pioneerDirPath`. Fails when one is missing
/// or not valid; unknown option codes give warnings as above.
std::optional<DeckSettings> readDeckSettingsFiles(const QString& pioneerDirPath,
        QString* pError = nullptr,
        QStringList* pWarnings = nullptr);

/// The four files.
enum class DeckSettingsFile {
    MySetting,
    MySetting2,
    DevSetting,
    DjmMySetting,
};

/// One value of an option: the byte in the file and the name that Mix Two
/// stores in its settings.
struct DeckSettingsOptionValue {
    quint8 code;
    const char* name;
};

/// One option of the four files: where it is and its values. Mix Two
/// stores each option by `key` with the name of its value.
struct DeckSettingsOption {
    DeckSettingsFile file;
    /// The offset in the payload.
    int offset;
    const char* key;
    QList<DeckSettingsOptionValue> values;

    /// The name of `code`, or nullptr when the option has no such value.
    const char* nameOf(quint8 code) const;
    /// The code of `name`, or nothing.
    std::optional<quint8> codeOf(const QString& name) const;
};

/// Every option of the four files, in file order. The keys are unique.
const QList<DeckSettingsOption>& deckSettingsOptions();

/// The code (file byte) of `option` in `settings`.
quint8 deckSettingsOptionCode(const DeckSettings& settings, const DeckSettingsOption& option);

/// Sets `option` in `pSettings` to `code`. False (no change) when `code`
/// is not a value of the option.
bool setDeckSettingsOptionCode(
        DeckSettings* pSettings, const DeckSettingsOption& option, quint8 code);

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
