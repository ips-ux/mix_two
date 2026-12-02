// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/mysettings.h"

#include <gtest/gtest.h>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>

using namespace mixxx::rekordbox;

namespace {

// Builds a settings file the way the format puts it together, from a
// payload and the checksum found in a file that rekordbox 6.6.1 wrote.
// This does not use the code under test.
QByteArray settingsFile(const QByteArray& brand,
        const QByteArray& version,
        const QByteArray& payloadHex,
        quint16 storedChecksum) {
    const QByteArray payload = QByteArray::fromHex(payloadHex);
    QByteArray file;
    auto appendU32 = [&file](quint32 value) {
        for (int i = 0; i < 4; ++i) {
            file.append(static_cast<char>((value >> (8 * i)) & 0xFF));
        }
    };
    auto appendText = [&file](const QByteArray& text) {
        QByteArray field = text;
        field.resize(0x20, '\0');
        file.append(field);
    };
    appendU32(0x60);
    appendText(brand);
    appendText("rekordbox");
    appendText(version);
    appendU32(static_cast<quint32>(payload.size()));
    file.append(payload);
    file.append(static_cast<char>(storedChecksum & 0xFF));
    file.append(static_cast<char>(storedChecksum >> 8));
    file.append('\0');
    file.append('\0');
    return file;
}

// The files rekordbox writes for a new stick (all default values).
const QByteArray kMySettingDefaultHex =
        "7856341202000000818381888101828181010101828080818081800000810000"
        "8181818081800000";
const QByteArray kMySetting2DefaultHex =
        "8180838381000000000080818500000000000000000000000000000000000000"
        "0000000000000000";
const QByteArray kDevSettingDefaultHex =
        "7856341201000000010101010101000000000000000000000000000000000000";
const QByteArray kDjmMySettingDefaultHex =
        "7856341201000000200000008182808081818081808085828000000000000000"
        "0000000000000000000000000000000000000000";

QByteArray defaultMySettingFile() {
    return settingsFile("PIONEER", "0.001", kMySettingDefaultHex, 0x7a48);
}
QByteArray defaultMySetting2File() {
    return settingsFile("PIONEER", "0.001", kMySetting2DefaultHex, 0xbb40);
}
QByteArray defaultDevSettingFile() {
    return settingsFile("PIONEER DJ", "6.6.1", kDevSettingDefaultHex, 0xd016);
}
QByteArray defaultDjmMySettingFile() {
    return settingsFile("PioneerDJ", "1.000", kDjmMySettingDefaultHex, 0x6c38);
}

MySetting changedMySetting() {
    MySetting s;
    s.onAirDisplay = MySettingOnOff::Off;
    s.lcdBrightness = MySettingBrightness5::Five;
    s.quantize = MySettingOnOff::Off;
    s.autoCueLevel = MySettingAutoCueLevel::Minus60dB;
    s.language = MySettingLanguage::Japanese;
    s.jogRingBrightness = MySettingOffDarkBright::Dark;
    s.jogRingIndicator = MySettingOnOff::Off;
    s.slipFlashing = MySettingOnOff::Off;
    s.discSlotIllumination = MySettingOffDarkBright::Off;
    s.ejectLoadLock = MySettingLock::Lock;
    s.sync = MySettingOnOff::On;
    s.playMode = MySettingPlayMode::Continue;
    s.quantizeBeatValue = MySettingQuantizeBeatValue::QuarterBeat;
    s.hotCueAutoLoad = MySettingHotCueAutoLoad::RekordboxSetting;
    s.hotCueColor = MySettingOnOff::On;
    s.needleLock = MySettingLock::Unlock;
    s.timeMode = MySettingTimeMode::Elapsed;
    s.jogMode = MySettingJogMode::Cdj;
    s.autoCue = MySettingOnOff::Off;
    s.masterTempo = MySettingOnOff::On;
    s.tempoRange = MySettingTempoRange::Wide;
    s.phaseMeter = MySettingPhaseMeter::Type2;
    return s;
}

MySetting2 changedMySetting2() {
    MySetting2 s;
    s.vinylSpeedAdjust = MySettingVinylSpeedAdjust::Release;
    s.jogDisplayMode = MySettingJogDisplayMode::Artwork;
    s.padButtonBrightness = MySettingBrightness4::One;
    s.jogLcdBrightness = MySettingBrightness5::Five;
    s.waveformDivisions = MySettingWaveformDivisions::TimeScale;
    s.waveformOrPhaseMeter = MySettingWaveformOrPhaseMeter::PhaseMeter;
    s.beatJumpBeatValue = MySettingBeatJumpBeatValue::SixtyFourBeats;
    return s;
}

DevSetting changedDevSetting() {
    DevSetting s;
    s.overviewWaveformType = DevSettingOverviewWaveformType::FullWaveform;
    s.waveformColor = DevSettingWaveformColor::Rgb;
    s.keyDisplayFormat = DevSettingKeyDisplayFormat::Alphanumeric;
    s.waveformCurrentPosition = DevSettingWaveformCurrentPosition::Left;
    return s;
}

DjmMySetting changedDjmMySetting() {
    DjmMySetting s;
    s.channelFaderCurve = DjmChannelFaderCurve::SteepBottom;
    s.crossfaderCurve = DjmCrossfaderCurve::ConstantPower;
    s.headphonesPreEq = DjmHeadphonesPreEq::PreEq;
    s.headphonesMonoSplit = DjmHeadphonesMonoSplit::MonoSplit;
    s.beatFxQuantize = MySettingOnOff::Off;
    s.micLowCut = MySettingOnOff::Off;
    s.talkOverMode = DjmTalkOverMode::Normal;
    s.talkOverLevel = DjmTalkOverLevel::Minus6dB;
    s.midiChannel = 16;
    s.midiButtonType = DjmMidiButtonType::Trigger;
    s.displayBrightness = DjmDisplayBrightness::White;
    s.indicatorBrightness = DjmIndicatorBrightness::One;
    s.channelFaderCurveLongFader = DjmChannelFaderCurveLongFader::Linear;
    return s;
}

} // namespace

TEST(MySettingsTest, Crc16XmodemCheckValue) {
    // The catalogue check value of CRC-16/XMODEM.
    EXPECT_EQ(0x31C3, mySettingsCrc16Xmodem(QByteArray("123456789")));
    EXPECT_EQ(0x0000, mySettingsCrc16Xmodem(QByteArray()));
}

TEST(MySettingsTest, Crc16XmodemMatchesRekordboxFiles) {
    EXPECT_EQ(0x7a48, mySettingsCrc16Xmodem(QByteArray::fromHex(kMySettingDefaultHex)));
    EXPECT_EQ(0xbb40, mySettingsCrc16Xmodem(QByteArray::fromHex(kMySetting2DefaultHex)));
    EXPECT_EQ(0xd016, mySettingsCrc16Xmodem(QByteArray::fromHex(kDevSettingDefaultHex)));
    // DJMMYSETTING.DAT: the checksum covers the frame and the payload.
    const QByteArray djm = defaultDjmMySettingFile();
    EXPECT_EQ(0x6c38, mySettingsCrc16Xmodem(djm.left(djm.size() - 4)));
}

TEST(MySettingsTest, DefaultsWriteTheBytesOfRekordbox) {
    EXPECT_EQ(defaultMySettingFile().toHex(), writeMySettingFile(MySetting{}).toHex());
    EXPECT_EQ(defaultMySetting2File().toHex(), writeMySetting2File(MySetting2{}).toHex());
    EXPECT_EQ(defaultDevSettingFile().toHex(),
            writeDevSettingFile(DevSetting{}, "6.6.1").toHex());
    EXPECT_EQ(defaultDjmMySettingFile().toHex(),
            writeDjmMySettingFile(DjmMySetting{}).toHex());
}

TEST(MySettingsTest, FileSizes) {
    EXPECT_EQ(148, writeMySettingFile(MySetting{}).size());
    EXPECT_EQ(148, writeMySetting2File(MySetting2{}).size());
    EXPECT_EQ(140, writeDevSettingFile(DevSetting{}).size());
    EXPECT_EQ(160, writeDjmMySettingFile(DjmMySetting{}).size());
}

TEST(MySettingsTest, DevSettingCarriesTheRekordboxVersion) {
    const QByteArray file = writeDevSettingFile(DevSetting{});
    ASSERT_EQ(140, file.size());
    EXPECT_EQ(QByteArray("6.8.5"), file.mid(0x44, 5));
    EXPECT_EQ('\0', file.at(0x49));
}

TEST(MySettingsTest, ReadDefaultRekordboxFiles) {
    QString error;
    const auto my = readMySettingFile(defaultMySettingFile(), &error);
    ASSERT_TRUE(my.has_value()) << error.toStdString();
    EXPECT_EQ(MySetting{}, *my);

    const auto my2 = readMySetting2File(defaultMySetting2File(), &error);
    ASSERT_TRUE(my2.has_value()) << error.toStdString();
    EXPECT_EQ(MySetting2{}, *my2);

    const auto dev = readDevSettingFile(defaultDevSettingFile(), &error);
    ASSERT_TRUE(dev.has_value()) << error.toStdString();
    EXPECT_EQ(DevSetting{}, *dev);

    const auto djm = readDjmMySettingFile(defaultDjmMySettingFile(), &error);
    ASSERT_TRUE(djm.has_value()) << error.toStdString();
    EXPECT_EQ(DjmMySetting{}, *djm);
}

TEST(MySettingsTest, ReadRekordboxFilesWithOneChangedValue) {
    // Files rekordbox 6.6.1 wrote after one change on its My Settings page.
    {
        const auto s = readMySettingFile(settingsFile("PIONEER",
                "0.001",
                "7856341202000000818381888101828181010101828080818081800000810000"
                "8181818083800000",
                0x9720));
        ASSERT_TRUE(s.has_value());
        MySetting expected;
        expected.tempoRange = MySettingTempoRange::Wide;
        EXPECT_EQ(expected, *s);
    }
    {
        const auto s = readMySettingFile(settingsFile("PIONEER",
                "0.001",
                "7856341202000000818381888101828181010101828080818082800000810000"
                "8181818081800000",
                0x996d));
        ASSERT_TRUE(s.has_value());
        MySetting expected;
        expected.hotCueAutoLoad = MySettingHotCueAutoLoad::RekordboxSetting;
        EXPECT_EQ(expected, *s);
    }
    {
        const auto s = readMySettingFile(settingsFile("PIONEER",
                "0.001",
                "7856341202000000818381889201828181010101828080818081800000810000"
                "8181818081800000",
                0x7ef6));
        ASSERT_TRUE(s.has_value());
        MySetting expected;
        expected.language = MySettingLanguage::Turkish;
        EXPECT_EQ(expected, *s);
    }
    {
        const auto s = readMySetting2File(settingsFile("PIONEER",
                "0.001",
                "8180838381000000000080818700000000000000000000000000000000000000"
                "0000000000000000",
                0xf268));
        ASSERT_TRUE(s.has_value());
        MySetting2 expected;
        expected.beatJumpBeatValue = MySettingBeatJumpBeatValue::SixtyFourBeats;
        EXPECT_EQ(expected, *s);
    }
    {
        const auto s = readDevSettingFile(settingsFile("PIONEER DJ",
                "6.6.1",
                "7856341201000000010104010101000000000000000000000000000000000000",
                0x1a8f));
        ASSERT_TRUE(s.has_value());
        DevSetting expected;
        expected.waveformColor = DevSettingWaveformColor::ThreeBand;
        EXPECT_EQ(expected, *s);
    }
    {
        const auto s = readDjmMySettingFile(settingsFile("PioneerDJ",
                "1.000",
                "7856341201000000200000008182808081818081" // MIDI CH 16 = 0x8f
                "8f80858280000000000000000000000000000000"
                "000000000000000000000000",
                0x18b9));
        ASSERT_TRUE(s.has_value());
        DjmMySetting expected;
        expected.midiChannel = 16;
        EXPECT_EQ(expected, *s);
    }
}

TEST(MySettingsTest, RoundTripEveryFieldChanged) {
    QString error;
    const MySetting my = changedMySetting();
    const auto myBack = readMySettingFile(writeMySettingFile(my), &error);
    ASSERT_TRUE(myBack.has_value()) << error.toStdString();
    EXPECT_EQ(my, *myBack);

    const MySetting2 my2 = changedMySetting2();
    const auto my2Back = readMySetting2File(writeMySetting2File(my2), &error);
    ASSERT_TRUE(my2Back.has_value()) << error.toStdString();
    EXPECT_EQ(my2, *my2Back);

    const DevSetting dev = changedDevSetting();
    const auto devBack = readDevSettingFile(writeDevSettingFile(dev), &error);
    ASSERT_TRUE(devBack.has_value()) << error.toStdString();
    EXPECT_EQ(dev, *devBack);

    const DjmMySetting djm = changedDjmMySetting();
    const auto djmBack = readDjmMySettingFile(writeDjmMySettingFile(djm), &error);
    ASSERT_TRUE(djmBack.has_value()) << error.toStdString();
    EXPECT_EQ(djm, *djmBack);
}

TEST(MySettingsTest, ReadAcceptsOtherVersionText) {
    // A player may write its own version text; only the checksum counts.
    const auto s = readMySettingFile(
            settingsFile("PIONEER", "9.999", kMySettingDefaultHex, 0x7a48));
    ASSERT_TRUE(s.has_value());
    EXPECT_EQ(MySetting{}, *s);
}

TEST(MySettingsTest, RejectWrongSize) {
    QString error;
    QByteArray shortFile = defaultMySettingFile();
    shortFile.chop(1);
    EXPECT_FALSE(readMySettingFile(shortFile, &error).has_value());
    EXPECT_FALSE(error.isEmpty());

    QByteArray longFile = defaultMySettingFile();
    longFile.append('\0');
    EXPECT_FALSE(readMySettingFile(longFile).has_value());

    EXPECT_FALSE(readMySettingFile(QByteArray()).has_value());
    EXPECT_FALSE(readDevSettingFile(defaultDevSettingFile().left(100)).has_value());
}

TEST(MySettingsTest, RejectWrongKindOfFile) {
    // Each reader wants its own payload length.
    EXPECT_FALSE(readDevSettingFile(defaultMySettingFile()).has_value());
    EXPECT_FALSE(readDjmMySettingFile(defaultMySettingFile()).has_value());
    EXPECT_FALSE(readMySettingFile(defaultDevSettingFile()).has_value());
    // MYSETTING.DAT and MYSETTING2.DAT have the same length; the first
    // starts with a magic number and the second does not.
    EXPECT_FALSE(readMySettingFile(defaultMySetting2File()).has_value());
}

TEST(MySettingsTest, RejectWrongChecksum) {
    QString error;
    QByteArray file = defaultMySettingFile();
    file[0x68 + 0x24] = static_cast<char>(0x83); // tempo range, checksum kept
    EXPECT_FALSE(readMySettingFile(file, &error).has_value());
    EXPECT_FALSE(error.isEmpty());

    QByteArray zeroChecksum = defaultMySetting2File();
    zeroChecksum[0x68 + 40] = 0;
    zeroChecksum[0x68 + 41] = 0;
    EXPECT_FALSE(readMySetting2File(zeroChecksum).has_value());

    // DJMMYSETTING.DAT: the checksum also covers the frame.
    QByteArray djm = defaultDjmMySettingFile();
    djm[0x04] = 'X';
    EXPECT_FALSE(readDjmMySettingFile(djm).has_value());
}

TEST(MySettingsTest, RejectWrongFrame) {
    QByteArray badStrings = defaultMySettingFile();
    badStrings[0] = 0x5F;
    EXPECT_FALSE(readMySettingFile(badStrings).has_value());

    QByteArray badTail = defaultMySettingFile();
    badTail[badTail.size() - 1] = 1;
    EXPECT_FALSE(readMySettingFile(badTail).has_value());
}

TEST(MySettingsTest, UnknownOptionCodeGivesTheDefaultAndAWarning) {
    // A valid checksum over a payload with a tempo range code that Mix Two
    // does not know (0x84): a newer player may add values, so the file is
    // read, the option gets its default and the reader warns.
    QByteArray payload = QByteArray::fromHex(kMySettingDefaultHex);
    payload[0x24] = static_cast<char>(0x84);
    payload[0x23] = static_cast<char>(0x81); // master tempo on: kept
    const quint16 crc = mySettingsCrc16Xmodem(payload);
    ASSERT_NE(0, crc);
    QString error;
    QStringList warnings;
    const auto s = readMySettingFile(
            settingsFile("PIONEER", "0.001", payload.toHex(), crc), &error, &warnings);
    ASSERT_TRUE(s.has_value()) << error.toStdString();
    MySetting expected;
    expected.masterTempo = MySettingOnOff::On;
    EXPECT_EQ(expected, *s);
    ASSERT_EQ(1, warnings.size());
    EXPECT_TRUE(warnings.first().contains(QStringLiteral("tempoRange")))
            << warnings.first().toStdString();
}

TEST(MySettingsTest, OptionTableMatchesTheModel) {
    // Every option has a unique key, and the default of each option is
    // one of its values.
    QSet<QString> keys;
    const DeckSettings defaults;
    for (const DeckSettingsOption& option : deckSettingsOptions()) {
        EXPECT_FALSE(keys.contains(QLatin1String(option.key))) << option.key;
        keys.insert(QLatin1String(option.key));
        EXPECT_NE(nullptr, option.nameOf(deckSettingsOptionCode(defaults, option)))
                << option.key;
        // Each value can be set and read back.
        for (const DeckSettingsOptionValue& value : option.values) {
            DeckSettings settings;
            ASSERT_TRUE(setDeckSettingsOptionCode(&settings, option, value.code)) << option.key;
            EXPECT_EQ(value.code, deckSettingsOptionCode(settings, option)) << option.key;
            EXPECT_EQ(value.code, option.codeOf(QLatin1String(value.name))) << option.key;
        }
    }
    EXPECT_EQ(46, keys.size());
    DeckSettings settings;
    const DeckSettingsOption& first = deckSettingsOptions().first();
    EXPECT_FALSE(setDeckSettingsOptionCode(&settings, first, 0x7F));
    EXPECT_EQ(DeckSettings{}, settings);
}

TEST(MySettingsTest, WriteAndReadTheFourFilesInAFolder) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    DeckSettings settings;
    settings.mySetting = changedMySetting();
    settings.mySetting2 = changedMySetting2();
    settings.devSetting = changedDevSetting();
    settings.djmMySetting = changedDjmMySetting();

    QString error;
    ASSERT_TRUE(writeDeckSettingsFiles(dir.path(), settings, &error)) << error.toStdString();
    const QDir pioneer(dir.path());
    EXPECT_EQ(148, QFileInfo(pioneer.filePath(kMySettingFileName)).size());
    EXPECT_EQ(148, QFileInfo(pioneer.filePath(kMySetting2FileName)).size());
    EXPECT_EQ(140, QFileInfo(pioneer.filePath(kDevSettingFileName)).size());
    EXPECT_EQ(160, QFileInfo(pioneer.filePath(kDjmMySettingFileName)).size());

    const auto back = readDeckSettingsFiles(dir.path(), &error);
    ASSERT_TRUE(back.has_value()) << error.toStdString();
    EXPECT_EQ(settings, *back);
}

TEST(MySettingsTest, ReadFolderFailsWhenAFileIsMissing) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    ASSERT_TRUE(writeDeckSettingsFiles(dir.path(), DeckSettings{}));
    ASSERT_TRUE(QFile::remove(QDir(dir.path()).filePath(kDevSettingFileName)));
    QString error;
    EXPECT_FALSE(readDeckSettingsFiles(dir.path(), &error).has_value());
    EXPECT_FALSE(error.isEmpty());
}

// End of AI-generated text.
