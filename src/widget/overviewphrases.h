#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QColor>
#include <QList>
#include <QRect>
#include <QString>

#include "library/rekordbox/anlzphrase.h"

class QPainter;

namespace mixxx {

/// Mix Two: one phrase as a block of the band under the overview waveform.
/// The fractions are of the track length (0 start, 1 end).
struct OverviewPhraseBand {
    double startFraction = 0.0;
    double endFraction = 0.0;
    QColor color;
    QString label;
    bool operator==(const OverviewPhraseBand& other) const = default;
};

/// The name of a phrase for its mood: high "Intro 1", "Intro 2", "Up 1",
/// "Up 2", "Up 3", "Down", "Chorus 1", "Chorus 2", "Outro 1", "Outro 2";
/// mid "Intro", "Verse 1" to "Verse 6", "Bridge", "Chorus", "Outro"; low
/// "Intro", "Verse 1", "Verse 2", "Bridge", "Chorus", "Outro". An empty
/// string for an unknown kind or mood.
QString overviewPhraseLabel(int mood, const rekordbox::AnlzPhrase& phrase);

/// The colour of a phrase for its mood. The colours are the phrase colours
/// of Deep Symmetry's beat-link (org.deepsymmetry.beatlink.Util
/// phraseColor()), which follow rekordbox's display. White for an unknown
/// kind or mood.
QColor overviewPhraseColor(int mood, const rekordbox::AnlzPhrase& phrase);

/// The blocks of the band: one for each phrase, from the time of its first
/// beat to the time of the first beat of the next phrase (the last one to
/// the end beat). Times come from `phrases.gridMs`; `durationMs` is the
/// track length. A phrase whose beat is not in the grid is left out. No
/// blocks for no phrases or no length.
QList<OverviewPhraseBand> overviewPhraseBands(
        const rekordbox::AnlzStickPhrases& phrases, double durationMs);

/// The height of the band in an overview `overviewHeight` px high: one
/// eighth, at least 6 px.
int overviewPhraseBandHeight(int overviewHeight);

/// True when a band this high shows the names of its blocks (10 px or more).
bool overviewPhraseBandShowsLabels(int bandHeight);

/// Paints the blocks into `bandRect` (one block for each band, its colour,
/// the label when the block is wide enough for it).
void paintOverviewPhraseBands(QPainter* pPainter,
        const QRect& bandRect,
        const QList<OverviewPhraseBand>& bands);

} // namespace mixxx

// End of AI-generated text.
