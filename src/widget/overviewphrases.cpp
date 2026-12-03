// AI-generated (Claude Code). Start of AI-generated text.
#include "widget/overviewphrases.h"

#include <QFontMetrics>
#include <QPainter>
#include <QRectF>
#include <algorithm>

namespace mixxx {

namespace {

using rekordbox::AnlzPhrase;

// A label needs a block this wide and a band this high (in px).
constexpr int kMinLabelWidth = 40;
constexpr int kMinLabelHeight = 10;
// The band is never lower than this (in px).
constexpr int kMinBandHeight = 6;

constexpr int kMoodHigh = 1;
constexpr int kMoodMid = 2;
constexpr int kMoodLow = 3;

// The phrase colours of Deep Symmetry's beat-link (Util.java, the
// *_COLOR constants of phraseColor()). Only the values are used.
const QColor kLowIntro(255, 170, 180);
const QColor kLowVerse1(165, 160, 255);
const QColor kLowVerse2(190, 160, 255);
const QColor kLowBridge(255, 250, 165);
const QColor kLowChorus(185, 225, 185);
const QColor kLowOutro(145, 160, 180);
const QColor kMidIntro(225, 70, 70);
const QColor kMidVerse[] = {QColor(80, 110, 255),
        QColor(80, 85, 255),
        QColor(100, 80, 255),
        QColor(120, 80, 255),
        QColor(140, 80, 255),
        QColor(160, 80, 255)};
const QColor kMidBridge(225, 215, 65);
const QColor kMidChorus(120, 195, 125);
const QColor kMidOutro(115, 130, 150);
const QColor kHighIntro1(200, 0, 0);
const QColor kHighIntro2(200, 50, 0);
const QColor kHighUp1(140, 50, 255);
const QColor kHighUp2(105, 50, 255);
const QColor kHighUp3(90, 50, 255);
const QColor kHighDown(155, 115, 45);
const QColor kHighChorus1(15, 170, 0);
const QColor kHighChorus2(15, 170, 0);
const QColor kHighOutro1(80, 135, 195);
const QColor kHighOutro2(95, 135, 175);

/// The variant of a high-mood "Up" phrase: 1, 2 or 3.
int upVariant(const AnlzPhrase& phrase) {
    if (phrase.k2 != 0) {
        return 3;
    }
    return phrase.k3 != 0 ? 2 : 1;
}

/// The time in ms of beat number `beat` (from 1) of the grid, or -1.
double msOfBeat(const QVector<quint32>& gridMs, int beat) {
    if (beat < 1 || beat > gridMs.size()) {
        return -1.0;
    }
    return gridMs.at(beat - 1);
}

} // namespace

QString overviewPhraseLabel(int mood, const AnlzPhrase& phrase) {
    const int kind = phrase.kind;
    switch (mood) {
    case kMoodHigh:
        switch (kind) {
        case 1:
            return phrase.k1 == 1 ? QStringLiteral("Intro 1") : QStringLiteral("Intro 2");
        case 2:
            return QStringLiteral("Up %1").arg(upVariant(phrase));
        case 3:
            return QStringLiteral("Down");
        case 5:
            return phrase.k1 == 1 ? QStringLiteral("Chorus 1") : QStringLiteral("Chorus 2");
        case 6:
            return phrase.k1 == 1 ? QStringLiteral("Outro 1") : QStringLiteral("Outro 2");
        default:
            return {};
        }
    case kMoodMid:
    case kMoodLow:
        if (kind == 1) {
            return QStringLiteral("Intro");
        }
        if (kind >= 2 && kind <= 7) {
            // Mid: Verse 1 to 6. Low: kinds 2-4 Verse 1, 5-7 Verse 2.
            const int verse = mood == kMoodMid ? kind - 1 : (kind <= 4 ? 1 : 2);
            return QStringLiteral("Verse %1").arg(verse);
        }
        if (kind == 8) {
            return QStringLiteral("Bridge");
        }
        if (kind == 9) {
            return QStringLiteral("Chorus");
        }
        if (kind == 10) {
            return QStringLiteral("Outro");
        }
        return {};
    default:
        return {};
    }
}

QColor overviewPhraseColor(int mood, const AnlzPhrase& phrase) {
    const int kind = phrase.kind;
    switch (mood) {
    case kMoodHigh:
        switch (kind) {
        case 1:
            return phrase.k1 == 1 ? kHighIntro1 : kHighIntro2;
        case 2: {
            const int variant = upVariant(phrase);
            return variant == 1 ? kHighUp1 : (variant == 2 ? kHighUp2 : kHighUp3);
        }
        case 3:
            return kHighDown;
        case 5:
            return phrase.k1 == 1 ? kHighChorus1 : kHighChorus2;
        case 6:
            return phrase.k1 == 1 ? kHighOutro1 : kHighOutro2;
        default:
            return QColor(Qt::white);
        }
    case kMoodMid:
        if (kind == 1) {
            return kMidIntro;
        }
        if (kind >= 2 && kind <= 7) {
            return kMidVerse[kind - 2];
        }
        if (kind == 8) {
            return kMidBridge;
        }
        if (kind == 9) {
            return kMidChorus;
        }
        if (kind == 10) {
            return kMidOutro;
        }
        return QColor(Qt::white);
    case kMoodLow:
        if (kind == 1) {
            return kLowIntro;
        }
        if (kind >= 2 && kind <= 4) {
            return kLowVerse1;
        }
        if (kind >= 5 && kind <= 7) {
            return kLowVerse2;
        }
        if (kind == 8) {
            return kLowBridge;
        }
        if (kind == 9) {
            return kLowChorus;
        }
        if (kind == 10) {
            return kLowOutro;
        }
        return QColor(Qt::white);
    default:
        return QColor(Qt::white);
    }
}

QList<OverviewPhraseBand> overviewPhraseBands(
        const rekordbox::AnlzStickPhrases& phrases, double durationMs) {
    QList<OverviewPhraseBand> result;
    const QVector<quint32>& gridMs = phrases.gridMs;
    if (durationMs <= 0.0 || gridMs.isEmpty() || phrases.phrases.phrases.isEmpty()) {
        return result;
    }
    // The phrases whose first beat is in the grid.
    QList<AnlzPhrase> inGrid;
    for (const AnlzPhrase& phrase : phrases.phrases.phrases) {
        if (msOfBeat(gridMs, phrase.beat) >= 0.0) {
            inGrid.append(phrase);
        }
    }
    // The last phrase ends at the end beat (or at the last beat of the
    // grid when the end beat is after it).
    const int endBeat = phrases.phrases.endBeat > 0
            ? std::min<int>(phrases.phrases.endBeat, gridMs.size())
            : gridMs.size();
    const double endMs = msOfBeat(gridMs, endBeat);
    const int mood = phrases.phrases.mood;
    for (int i = 0; i < inGrid.size(); ++i) {
        const AnlzPhrase& phrase = inGrid.at(i);
        const double startMs = msOfBeat(gridMs, phrase.beat);
        const double stopMs = i + 1 < inGrid.size() ? msOfBeat(gridMs, inGrid.at(i + 1).beat)
                                                    : endMs;
        if (stopMs <= startMs) {
            continue;
        }
        OverviewPhraseBand band;
        band.startFraction = std::clamp(startMs / durationMs, 0.0, 1.0);
        band.endFraction = std::clamp(stopMs / durationMs, 0.0, 1.0);
        band.color = overviewPhraseColor(mood, phrase);
        band.label = overviewPhraseLabel(mood, phrase);
        result.append(band);
    }
    return result;
}

int overviewPhraseBandHeight(int overviewHeight) {
    return std::max(kMinBandHeight, overviewHeight / 8);
}

bool overviewPhraseBandShowsLabels(int bandHeight) {
    return bandHeight >= kMinLabelHeight;
}

void paintOverviewPhraseBands(QPainter* pPainter,
        const QRect& bandRect,
        const QList<OverviewPhraseBand>& bands) {
    if (!pPainter || bandRect.isEmpty() || bands.isEmpty()) {
        return;
    }
    pPainter->save();
    const double left = bandRect.left();
    const double width = bandRect.width();
    for (const OverviewPhraseBand& band : bands) {
        const double x0 = left + band.startFraction * width;
        const double x1 = left + band.endFraction * width;
        const QRectF block(x0, bandRect.top(), x1 - x0, bandRect.height());
        pPainter->fillRect(block, band.color);
        if (band.label.isEmpty() || block.width() < kMinLabelWidth ||
                !overviewPhraseBandShowsLabels(bandRect.height())) {
            continue;
        }
        // Dark text on a light block, light text on a dark block.
        pPainter->setPen(band.color.lightness() > 150 ? QColor(Qt::black) : QColor(Qt::white));
        const QRectF textRect = block.adjusted(3, 0, -3, 0);
        const QString text = pPainter->fontMetrics().elidedText(
                band.label, Qt::ElideRight, static_cast<int>(textRect.width()));
        pPainter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text);
    }
    pPainter->restore();
}

} // namespace mixxx

// End of AI-generated text.
