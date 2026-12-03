// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the phrase band under the overview waveform.
#include <gtest/gtest.h>

#include <QImage>
#include <QPainter>

#include "widget/overviewphrases.h"

namespace {

using mixxx::OverviewPhraseBand;
using mixxx::rekordbox::AnlzPhrase;
using mixxx::rekordbox::AnlzStickPhrases;

AnlzPhrase phrase(quint16 kind, quint16 beat, quint8 k1 = 0, quint8 k2 = 0, quint8 k3 = 0) {
    AnlzPhrase result;
    result.kind = kind;
    result.beat = beat;
    result.k1 = k1;
    result.k2 = k2;
    result.k3 = k3;
    return result;
}

/// A high-mood track at 120 BPM: beat n at (n - 1) x 500 ms. Intro 1 from
/// beat 1 (0 s), Chorus 1 from beat 33 (16 s), Outro 1 from beat 65 (32 s),
/// end beat 97 (48 s).
AnlzStickPhrases highSample() {
    AnlzStickPhrases stick;
    stick.phrases.mood = 1;
    stick.phrases.endBeat = 97;
    stick.phrases.phrases = {phrase(1, 1, 1), phrase(5, 33, 1), phrase(6, 65, 1)};
    for (int i = 0; i < 200; ++i) {
        stick.gridMs.append(static_cast<quint32>(i * 500));
    }
    return stick;
}

TEST(OverviewPhrasesTest, LabelsFollowTheMoodAndTheVariant) {
    using mixxx::overviewPhraseLabel;
    EXPECT_EQ(QStringLiteral("Intro 1"), overviewPhraseLabel(1, phrase(1, 1, 1)));
    EXPECT_EQ(QStringLiteral("Intro 2"), overviewPhraseLabel(1, phrase(1, 1, 0)));
    EXPECT_EQ(QStringLiteral("Up 1"), overviewPhraseLabel(1, phrase(2, 1, 0, 0, 0)));
    EXPECT_EQ(QStringLiteral("Up 2"), overviewPhraseLabel(1, phrase(2, 1, 0, 0, 1)));
    EXPECT_EQ(QStringLiteral("Up 3"), overviewPhraseLabel(1, phrase(2, 1, 0, 1, 0)));
    EXPECT_EQ(QStringLiteral("Down"), overviewPhraseLabel(1, phrase(3, 1)));
    EXPECT_EQ(QStringLiteral("Chorus 1"), overviewPhraseLabel(1, phrase(5, 1, 1)));
    EXPECT_EQ(QStringLiteral("Chorus 2"), overviewPhraseLabel(1, phrase(5, 1, 0)));
    EXPECT_EQ(QStringLiteral("Outro 1"), overviewPhraseLabel(1, phrase(6, 1, 1)));
    EXPECT_EQ(QStringLiteral("Outro 2"), overviewPhraseLabel(1, phrase(6, 1, 0)));
    EXPECT_EQ(QStringLiteral("Intro"), overviewPhraseLabel(2, phrase(1, 1)));
    EXPECT_EQ(QStringLiteral("Verse 1"), overviewPhraseLabel(2, phrase(2, 1)));
    EXPECT_EQ(QStringLiteral("Verse 6"), overviewPhraseLabel(2, phrase(7, 1)));
    EXPECT_EQ(QStringLiteral("Bridge"), overviewPhraseLabel(2, phrase(8, 1)));
    EXPECT_EQ(QStringLiteral("Chorus"), overviewPhraseLabel(2, phrase(9, 1)));
    EXPECT_EQ(QStringLiteral("Outro"), overviewPhraseLabel(2, phrase(10, 1)));
    // Low mood: kinds 2-4 are Verse 1, 5-7 Verse 2.
    EXPECT_EQ(QStringLiteral("Verse 1"), overviewPhraseLabel(3, phrase(4, 1)));
    EXPECT_EQ(QStringLiteral("Verse 2"), overviewPhraseLabel(3, phrase(5, 1)));
    EXPECT_EQ(QStringLiteral("Chorus"), overviewPhraseLabel(3, phrase(9, 1)));
    // Unknown.
    EXPECT_EQ(QString(), overviewPhraseLabel(1, phrase(4, 1)));
    EXPECT_EQ(QString(), overviewPhraseLabel(7, phrase(1, 1)));
}

TEST(OverviewPhrasesTest, ColoursAreTheBeatLinkPhraseColours) {
    using mixxx::overviewPhraseColor;
    EXPECT_EQ(QColor(200, 0, 0), overviewPhraseColor(1, phrase(1, 1, 1)));
    EXPECT_EQ(QColor(200, 50, 0), overviewPhraseColor(1, phrase(1, 1, 0)));
    EXPECT_EQ(QColor(140, 50, 255), overviewPhraseColor(1, phrase(2, 1, 0, 0, 0)));
    EXPECT_EQ(QColor(105, 50, 255), overviewPhraseColor(1, phrase(2, 1, 0, 0, 1)));
    EXPECT_EQ(QColor(90, 50, 255), overviewPhraseColor(1, phrase(2, 1, 0, 1, 0)));
    EXPECT_EQ(QColor(155, 115, 45), overviewPhraseColor(1, phrase(3, 1)));
    EXPECT_EQ(QColor(15, 170, 0), overviewPhraseColor(1, phrase(5, 1, 1)));
    EXPECT_EQ(QColor(80, 135, 195), overviewPhraseColor(1, phrase(6, 1, 1)));
    EXPECT_EQ(QColor(95, 135, 175), overviewPhraseColor(1, phrase(6, 1, 0)));
    EXPECT_EQ(QColor(225, 70, 70), overviewPhraseColor(2, phrase(1, 1)));
    EXPECT_EQ(QColor(80, 110, 255), overviewPhraseColor(2, phrase(2, 1)));
    EXPECT_EQ(QColor(160, 80, 255), overviewPhraseColor(2, phrase(7, 1)));
    EXPECT_EQ(QColor(225, 215, 65), overviewPhraseColor(2, phrase(8, 1)));
    EXPECT_EQ(QColor(120, 195, 125), overviewPhraseColor(2, phrase(9, 1)));
    EXPECT_EQ(QColor(115, 130, 150), overviewPhraseColor(2, phrase(10, 1)));
    EXPECT_EQ(QColor(255, 170, 180), overviewPhraseColor(3, phrase(1, 1)));
    EXPECT_EQ(QColor(165, 160, 255), overviewPhraseColor(3, phrase(3, 1)));
    EXPECT_EQ(QColor(190, 160, 255), overviewPhraseColor(3, phrase(6, 1)));
    EXPECT_EQ(QColor(255, 250, 165), overviewPhraseColor(3, phrase(8, 1)));
    EXPECT_EQ(QColor(185, 225, 185), overviewPhraseColor(3, phrase(9, 1)));
    EXPECT_EQ(QColor(145, 160, 180), overviewPhraseColor(3, phrase(10, 1)));
    EXPECT_EQ(QColor(Qt::white), overviewPhraseColor(1, phrase(4, 1)));
}

TEST(OverviewPhrasesTest, BlocksGoFromPhraseToPhraseAndTheLastToTheEndBeat) {
    const QList<OverviewPhraseBand> bands = mixxx::overviewPhraseBands(highSample(), 100000.0);
    ASSERT_EQ(3, bands.size());
    EXPECT_DOUBLE_EQ(0.0, bands.at(0).startFraction);
    EXPECT_DOUBLE_EQ(0.16, bands.at(0).endFraction);
    EXPECT_DOUBLE_EQ(0.16, bands.at(1).startFraction);
    EXPECT_DOUBLE_EQ(0.32, bands.at(1).endFraction);
    EXPECT_DOUBLE_EQ(0.32, bands.at(2).startFraction);
    EXPECT_DOUBLE_EQ(0.48, bands.at(2).endFraction);
    EXPECT_EQ(QColor(200, 0, 0), bands.at(0).color);
    EXPECT_EQ(QColor(15, 170, 0), bands.at(1).color);
    EXPECT_EQ(QColor(80, 135, 195), bands.at(2).color);
    EXPECT_EQ(QStringLiteral("Intro 1"), bands.at(0).label);
    EXPECT_EQ(QStringLiteral("Chorus 1"), bands.at(1).label);
    EXPECT_EQ(QStringLiteral("Outro 1"), bands.at(2).label);
}

TEST(OverviewPhrasesTest, NoPhrasesNoLengthOrABeatOutsideTheGridGiveNoBlock) {
    EXPECT_TRUE(mixxx::overviewPhraseBands(AnlzStickPhrases(), 100000.0).isEmpty());
    EXPECT_TRUE(mixxx::overviewPhraseBands(highSample(), 0.0).isEmpty());
    // A phrase after the end of the grid is left out; the one before it
    // then ends at the end beat.
    AnlzStickPhrases stick = highSample();
    stick.gridMs.resize(60);
    stick.phrases.endBeat = 60;
    const QList<OverviewPhraseBand> bands = mixxx::overviewPhraseBands(stick, 100000.0);
    ASSERT_EQ(2, bands.size());
    EXPECT_DOUBLE_EQ(0.16, bands.at(1).startFraction);
    EXPECT_DOUBLE_EQ(0.295, bands.at(1).endFraction);
}

TEST(OverviewPhrasesTest, PaintFillsTheBandWithTheColoursOfThePhrases) {
    // A band 8 px high: too low for a label, so every pixel of a block has
    // the colour of its phrase.
    QImage image(1000, 8, QImage::Format_ARGB32);
    image.fill(Qt::black);
    {
        QPainter painter(&image);
        mixxx::paintOverviewPhraseBands(&painter,
                image.rect(),
                mixxx::overviewPhraseBands(highSample(), 100000.0));
    }
    for (int y : {0, 7}) {
        EXPECT_EQ(QColor(200, 0, 0), image.pixelColor(80, y)) << y;
        EXPECT_EQ(QColor(15, 170, 0), image.pixelColor(240, y)) << y;
        EXPECT_EQ(QColor(80, 135, 195), image.pixelColor(400, y)) << y;
        // After the end beat: no block.
        EXPECT_EQ(QColor(Qt::black), image.pixelColor(700, y)) << y;
    }
}

TEST(OverviewPhrasesTest, BandIsAnEighthOfTheOverviewAndAtLeast6Px) {
    // LateNight's deck overview is about 34 px high.
    EXPECT_EQ(6, mixxx::overviewPhraseBandHeight(34));
    EXPECT_EQ(6, mixxx::overviewPhraseBandHeight(20));
    EXPECT_EQ(6, mixxx::overviewPhraseBandHeight(48));
    EXPECT_EQ(10, mixxx::overviewPhraseBandHeight(80));
    EXPECT_EQ(20, mixxx::overviewPhraseBandHeight(160));
    EXPECT_FALSE(mixxx::overviewPhraseBandShowsLabels(9));
    EXPECT_TRUE(mixxx::overviewPhraseBandShowsLabels(10));
}

TEST(OverviewPhrasesTest, BandOf10PxShowsTheNames) {
    // The first block ("Intro 1", 160 px wide) gets its name: some pixels
    // of the block have the colour of the text, not of the block.
    QImage image(1000, 10, QImage::Format_ARGB32);
    image.fill(Qt::black);
    {
        QPainter painter(&image);
        mixxx::paintOverviewPhraseBands(&painter,
                image.rect(),
                mixxx::overviewPhraseBands(highSample(), 100000.0));
    }
    int textPixels = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < 150; ++x) {
            if (image.pixelColor(x, y) != QColor(200, 0, 0)) {
                ++textPixels;
            }
        }
    }
    EXPECT_GT(textPixels, 0);
}

} // namespace

// End of AI-generated text.
