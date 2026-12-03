#pragma once

#include <QString>

#include "audio/types.h"
#include "track/track_decl.h"

namespace mixxx {
namespace rekordbox {

/// Applies rekordbox's analysis (beat grid, memory and hot cues) to a track.
///
/// `anlzPath` is the legacy ANLZ0000.DAT. When an ANLZ0000.EXT sits next to
/// it, the grid comes from the .DAT and the cues from the .EXT (which adds
/// colours and comments); otherwise both come from the .DAT.
void readAnalysisFiles(TrackPointer track,
        audio::SampleRate sampleRate,
        int timingOffset,
        const QString& anlzPath);

// AI-generated (Claude Code). Start of AI-generated text.
/// The text of the Phrases column of the stick view for the track whose
/// ANLZ0000.DAT is `anlzPath`: the mood and the count of the phrases of the
/// .EXT file beside it, as the library's Phrases column shows them (for
/// example "High (11)"). Empty when the track has no phrases.
QString stickPhraseColumnText(const QString& anlzPath);
// End of AI-generated text.

} // namespace rekordbox
} // namespace mixxx
