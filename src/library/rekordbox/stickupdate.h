#pragma once

// AI-generated (Claude Code). Start of AI-generated text.

#include <QByteArray>
#include <QHash>
#include <QPair>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtGlobal>
#include <functional>
#include <optional>

#include "library/dao/stickstatedao.h"
#include "library/rekordbox/anlztrackdata.h"
#include "library/rekordbox/anlzwriter.h"
#include "library/rekordbox/legacylibrary.h"

class Track;

namespace mixxx {
namespace rekordbox {

/// Mix Two: "Update from stick". The DJ asks Mix Two to compare a stick with
/// the library. The functions here find what changed on the stick (cues,
/// loops and beat grids of tracks that are in the library, and the histories
/// of the players) and never write to the stick. The readers come from the
/// caller, so that the compare has no file, database or thread rules.

/// One beat of a grid as audio time.
struct StickBeat {
    quint32 timeMs = 0;
    /// The tempo from this beat on, in BPM x 100.
    int bpmx100 = 0;
};

/// The cues, loops and beat grid of one track, as audio time in ms (without
/// the MP3 timing offset of the ANLZ files).
struct StickTrackAnalysis {
    /// hotCue 1-8; a hot cue with an end is a hot loop.
    QList<AnlzCue> hotCues;
    /// hotCue 0; a memory cue with an end is a memory loop.
    QList<AnlzCue> memoryCues;
    QVector<StickBeat> beats;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The phrases (PSSI) with the grid that their beat numbers index;
    /// nullopt when there are none.
    std::optional<AnlzStickPhrases> phrases;
    // End of AI-generated text.
    /// The MP3 timing offset of the audio file in ms (0 for other formats).
    /// The library side sets it from the file of the library; the compare
    /// gives it to the reader of the stick.
    int timingOffsetMs = 0;
    /// The fields of the track row. The compare reads them only when both
    /// sides have them.
    bool hasTrackFields = false;
    /// The ID of one of the 8 rekordbox colours, or 0 for none.
    int colorId = 0;
    /// 0 to 5.
    int rating = 0;
    QString comment;
};

// AI-generated (Hermes implementer subagent). Start of AI-generated text.
class DeviceLibraryPlusDb;

/// The My Tag categories that Mix Two reads: rekordbox has four.
constexpr int kStickTagLevelCount = 4;

/// A My Tag of a track: rekordbox category N is the library level at place
/// N-1 (`level` 0-3), and the tag is found by its name in that level.
struct StickTag {
    /// 0 = category 1 = level 1.
    int level = 0;
    /// The name of the category (on the stick) or of the level (in the
    /// library). Take uses it when it makes a level that is missing.
    QString levelName;
    QString name;
};

/// A level of the library, as the compare needs it: its name and the names
/// of its tags, in their order.
struct StickTagLevel {
    QString name;
    QStringList tags;
};

/// The My Tags of each content row of a Device Library Plus, from the rows
/// of `myTag` (DlpMyTag as id, parentId, sequenceNo, name) and of
/// `myTag_content` (myTag_id, content_id). The categories are the rows with
/// parent 0, in `sequenceNo` order; only the first four count. Each list is
/// ordered by category, then by the `sequenceNo` of the tag. Content rows
/// with no tag are not in the hash.
struct StickMyTagRow {
    qint64 id = 0;
    qint64 parentId = 0;
    int sequenceNo = 0;
    QString name;
};
QHash<qint64, QList<StickTag>> stickMyTagsByContent(
        const QList<StickMyTagRow>& rows, const QList<QPair<qint64, qint64>>& links);

/// stickMyTagsByContent() with the rows of an open Device Library Plus.
QHash<qint64, QList<StickTag>> stickMyTagsOf(DeviceLibraryPlusDb& db);

// AI-generated (Claude Code). Start of AI-generated text.
/// stickMyTagsByContent() with the rows of `exportExt.pdb`: the result is by
/// the track ID of `export.pdb`.
QHash<qint64, QList<StickTag>> stickMyTagsOfLegacy(
        const QList<LegacyTag>& tags, const QList<LegacyTagLink>& links);
// End of AI-generated text.

/// The four Tag column texts of a track (level 1-4): the tag names of each
/// level joined with ", ", as the Tag columns of the library show them.
QStringList stickTagCells(const QList<StickTag>& tags);

/// The tags as text for a row of the dialog: "Genre: House, Techno;
/// Situation: Peak Time", or "no tags".
QString stickTagsText(const QList<StickTag>& tags);
// End of AI-generated text.

/// A track of the library on the stick (Device Library Plus, or the legacy
/// library when the stick has no Device Library Plus).
struct StickTrackRef {
    /// The ID of the row in the library on the stick.
    qint64 contentId = 0;
    QString title;
    QString artist;
    /// From the root of the stick, with a leading '/'.
    QString stickPath;
    /// The ANLZ0000.DAT path from the root of the stick; may be empty.
    QString analyzePath;
    qint64 fileSize = 0;
    qint64 masterDbId = 0;
    qint64 masterContentId = 0;
    /// The fields of the row on the stick.
    int colorId = 0;
    int rating = 0;
    QString comment;
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    /// True when the stick format has My Tag (Device Library Plus). A legacy
    /// stick has none until Mix Two reads `exportExt.pdb`.
    bool hasMyTags = false;
    /// The My Tags of the track on the stick (stickMyTagsByContent()).
    QList<StickTag> myTags;
    // End of AI-generated text.
};

/// The readers that the compare uses.
struct StickUpdateReaders {
    /// The analysis on the stick of a track (its ANLZ files). No value when
    /// the files are missing or cannot be read. The second argument is the
    /// MP3 timing offset of the library file (the stick file has the same
    /// bytes; the library file is on a faster drive).
    std::function<std::optional<StickTrackAnalysis>(const StickTrackRef&, int timingOffsetMs)>
            readStickAnalysis;
    /// The analysis in the library of the track with this track ID. The
    /// compare reads it first.
    std::function<std::optional<StickTrackAnalysis>(qint64 trackId)> readLibraryAnalysis;
    /// The track ID in the library of a stick track that another library
    /// wrote (the check by file size and name); no value when it is not in
    /// the library.
    std::function<std::optional<qint64>(const StickTrackRef&)> findLibraryTrack;
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    /// The tags in levels 1-4 of the library track with this track ID (an
    /// empty list for a track with no tag). Empty function: no tag compare.
    std::function<QList<StickTag>(qint64 trackId)> readLibraryTags;
    /// The first four levels of the library, for the "new tag" check.
    QList<StickTagLevel> libraryTagLevels;
    // End of AI-generated text.
};

/// A track whose analysis on the stick is not the same as in the library.
struct StickTrackChange {
    StickTrackRef stickTrack;
    qint64 libraryTrackId = 0;
    bool hotCuesChanged = false;
    bool memoryCuesChanged = false;
    bool loopsChanged = false;
    bool beatGridChanged = false;
    bool colorChanged = false;
    bool ratingChanged = false;
    bool commentChanged = false;
    StickTrackAnalysis onStick;
    StickTrackAnalysis inLibrary;
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    /// The tags of levels 1-4 differ (names compared without case).
    bool tagsChanged = false;
    QList<StickTag> tagsOnStick;
    QList<StickTag> tagsInLibrary;
    /// The tags of `tagsOnStick` that the library does not have in that
    /// level. Take makes them.
    QList<StickTag> newTags;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The stick has phrases and the library has none or other ones.
    bool phrasesChanged = false;
    // End of AI-generated text.
    // End of AI-generated text.
};

/// What compareStickWithLibrary() found.
struct StickTrackDiff {
    QList<StickTrackChange> changes;
    /// The tracks that are in the library and that the compare read.
    int tracksCompared = 0;
    /// The tracks that are not in the library. The compare skips them.
    int tracksNotInLibrary = 0;
    /// The tracks that are not in the library, in the order of the stick.
    /// The dialog lists them, and the DJ can add them to the library.
    QList<StickTrackRef> notInLibrary;
    /// The stick paths of tracks in the library whose analysis on the stick
    /// cannot be read.
    QStringList unreadable;
};

/// Two times are the same when they differ by 1 ms or less: each format
/// keeps whole ms.
constexpr quint32 kStickUpdateToleranceMs = 1;

/// The root of a stick as DeviceLibraryPlusDb::open() needs it: a drive root
/// keeps its '/' ("E:/"), other folders have no '/' at the end.
QString stickRootForOpen(const QString& stickRoot);

/// Compares each stick track that is in the library with the library. A
/// track is in the library when its masterDbId is `mixTwoMasterDbId` (not 0)
/// and its masterContentId is a track ID; else findLibraryTrack() decides.
StickTrackDiff compareStickWithLibrary(const QList<StickTrackRef>& stickTracks,
        qint64 mixTwoMasterDbId,
        const StickUpdateReaders& readers);

/// The analysis as audio time in ms, from the values that the ANLZ writer
/// writes. No track fields.
StickTrackAnalysis stickAnalysisFromAnlzData(const AnlzTrackData& data);

/// The analysis of a library track, with the same rules as the export
/// (anlzCuesAndGridFrom()), and its colour, rating and comment. No value
/// when the track has no valid sample rate or no length. Any thread can
/// call it: it reads the track only through its getters.
std::optional<StickTrackAnalysis> libraryAnalysisOf(const Track& track);

/// Reads the ANLZ files of a track on the stick: the beat grid from
/// ANLZ0000.DAT, the cues from ANLZ0000.EXT (from the DAT file when there
/// is no EXT file). `timingOffsetMs` is the MP3 offset of the audio file;
/// the function removes it. No value when the DAT file is missing or cannot
/// be read. It only reads.
std::optional<StickTrackAnalysis> readStickAnalysisFiles(
        const QString& stickRoot, const QString& analyzePath, int timingOffsetMs);

/// The tracks of the library on the stick: the Device Library Plus when the
/// stick has one, else `export.pdb`. It never writes to the stick. No value
/// and *pError when no format can be read.
std::optional<QList<StickTrackRef>> readStickTracks(const QString& stickRoot, QString* pError);

/// The parts of a change that the DJ takes.
struct StickTakePicks {
    bool hotCues = false;
    bool memoryCues = false;
    bool loops = false;
    bool beatGrid = false;
    bool color = false;
    bool rating = false;
    bool comment = false;
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    bool tags = false;
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    bool phrases = false;
    // End of AI-generated text.
    bool any() const {
        return hotCues || memoryCues || loops || beatGrid || color || rating || comment ||
                tags || phrases;
    }
};

/// What applyStickAnalysis() did.
struct StickTakeResult {
    /// The track refused the beat grid (the grid is locked).
    bool beatGridRefused = false;
};

/// Writes the picked parts of the stick analysis into a library track. A
/// picked part replaces that part of the track: for example the hot cues
/// that the stick does not have go. The first memory cue becomes the cue
/// point, as the stick import does. Call it on the thread that owns the
/// track (the GUI thread).
StickTakeResult applyStickAnalysis(
        Track* pTrack, const StickTrackAnalysis& onStick, const StickTakePicks& picks);

/// One track of a history on the stick.
struct StickHistoryTrack {
    QString title;
    QString artist;
    QString stickPath;
    /// The track ID in the library, when the track is in the library.
    std::optional<qint64> libraryTrackId;
};

enum class StickHistorySource {
    Legacy,
    DeviceLibraryPlus,
    /// The same name and tracks are in both formats.
    Both,
};

/// A history list of a player on the stick.
struct StickHistory {
    QString name;
    StickHistorySource source = StickHistorySource::Legacy;
    /// In the order of play.
    QList<StickHistoryTrack> tracks;
};

/// Reads the histories of both formats of the stick: `export.pdb` and
/// `exportLibrary.db`, because an older player writes history only to the
/// legacy format. A history with the same name and the same track paths in
/// both formats is one item (source Both). The order is the order of the
/// Device Library Plus, then the histories that only the legacy library has.
/// It never writes to the stick. `findLibraryTrack` (may be empty) sets
/// `libraryTrackId`. Returns no value and sets *pError when no format can be
/// read.
std::optional<QList<StickHistory>> readStickHistories(const QString& stickRoot,
        const std::function<std::optional<qint64>(const StickTrackRef&)>& findLibraryTrack,
        QString* pError);

/// What the worker of "Update from stick" found.
struct StickUpdateScan {
    StickTrackDiff diff;
    /// The stick and the hashes of its tracks now, for the record of what
    /// the DJ took or did not take.
    StickStateKey key;
    QHash<QString, StickTrackState> hashesNow;
    QList<StickHistory> histories;
    /// Not empty when the stick cannot be read (ASD-STE100).
    QString error;
};

/// The kind of a row of the dialog.
enum class StickUpdateItemKind {
    HotCues,
    MemoryCues,
    Loops,
    BeatGrid,
    Color,
    Rating,
    Comment,
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    /// The My Tags of the track (levels 1-4).
    Tags,
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The phrases of the track.
    Phrases,
    // End of AI-generated text.
    /// Import the history as a playlist.
    History,
    /// Add the tracks of the history that are not in the library.
    AddHistoryTracks,
    /// Add a stick track that is not in the library (the index is in
    /// StickTrackDiff::notInLibrary).
    AddStickTrack,
};

/// A row with a tick box in the dialog.
struct StickUpdateItem {
    StickUpdateItemKind kind = StickUpdateItemKind::HotCues;
    /// The index in StickTrackDiff::changes, or in the histories.
    int index = 0;
    /// The text of the row (ASD-STE100).
    QString text;
    bool tickedAtStart = true;
};

/// The rows of the dialog: for each change, one row for each part that
/// changed; for each track that is not in the library, one "add" row with
/// no tick at the start; for each history, one row, and one more row
/// ("add") when tracks of the history are not in the library.
QList<StickUpdateItem> stickUpdateItems(
        const StickTrackDiff& diff, const QList<StickHistory>& histories);

/// The text above the rows of the dialog, and the text of the message when
/// there are no rows (ASD-STE100). It names the tracks that are not in the
/// library: the compare skips them, so they are not "no changes".
QString stickUpdateSummaryText(const QString& stickLabel,
        const StickTrackDiff& diff,
        const QList<StickHistory>& histories);

/// What the DJ chose in the dialog.
struct StickUpdateChoice {
    /// The index of a change and the parts to take.
    QList<QPair<int, StickTakePicks>> tracks;
    /// The indexes of the histories to import.
    QList<int> histories;
    /// The indexes of the imported histories whose missing tracks the DJ
    /// adds to the library.
    QList<int> addTracksOfHistories;
    /// The indexes in StickTrackDiff::notInLibrary of the tracks to add.
    QList<int> addStickTracks;
    bool isEmpty() const {
        return tracks.isEmpty() && histories.isEmpty() && addStickTracks.isEmpty();
    }
};

/// Turns the ticks (one for each item) into the choice. An "add" row
/// counts only when the row of its history has a tick.
StickUpdateChoice stickUpdateChoice(
        const QList<StickUpdateItem>& items, const QList<bool>& ticked);

/// The name of the playlist for an imported history: the stick label and
/// the history name. When `nameIsUsed` gives true, a number follows.
QString stickHistoryPlaylistName(const QString& stickLabel,
        const QString& historyName,
        const std::function<bool(const QString&)>& nameIsUsed);

/// What the export finds before it writes over the stick.
struct StickChangesNotTaken {
    /// The stick paths of tracks whose ANLZ files changed after the last
    /// export from Mix Two to this stick.
    QStringList changedTracks;
    /// The names of histories that the last export did not see.
    QStringList newHistories;
    bool isEmpty() const {
        return changedTracks.isEmpty() && newHistories.isEmpty();
    }
};

/// Compares the stick with what the last export recorded. `exportedHashes`
/// maps a stick path to the hash of the ANLZ files that the export wrote;
/// `currentHash` gives the hash now (an empty array for a file that is
/// gone: that is not a change). `seenHistories` holds the history names of
/// the stick at the last export or the last Update from stick.
StickChangesNotTaken findStickChangesNotTaken(const QHash<QString, QByteArray>& exportedHashes,
        const std::function<QByteArray(const QString& stickPath)>& currentHash,
        const QSet<QString>& seenHistories,
        const QStringList& historiesNow);

/// The warning of the export (ASD-STE100). Empty when `changes` is empty.
QString stickChangesNotTakenText(const StickChangesNotTaken& changes);

/// The hash of the bytes of an ANLZ set: DAT, EXT and 2EX, in this order,
/// each with its size. A missing file counts as no bytes.
QByteArray stickAnlzSetHash(const AnlzFileSet& set);

/// The hash of the ANLZ files of a track on the stick (stickAnlzSetHash() of
/// the files next to `analyzePath`). Empty when the DAT file is missing.
QByteArray stickAnlzHash(const QString& stickRoot, const QString& analyzePath);

/// The hash of the rows of a track in the `cue` table, from the hashes of
/// DeviceLibraryPlusDb::cueRowHashes(). A track with no row has the hash of
/// no rows.
QByteArray stickCueHash(const QHash<qint64, QByteArray>& cueRowHashes, qint64 contentId);

// AI-generated (Claude Code). Start of AI-generated text.
/// The hash of the My Tags of a track: for each level 1-4, the sorted tag
/// names without case. The order of the tags and the letter case do not
/// change it. A track with no tag has the hash of no tags, not an empty hash.
QByteArray stickTagHash(const QList<StickTag>& tags);
// End of AI-generated text.

/// What the stick holds now, for the compare with the record.
struct StickStateNow {
    /// The device name of the Device Library Plus; empty for a stick with
    /// only the legacy library.
    QString deviceName;
    /// The hashes of the tracks by stick path (anlzHash, cueHash, tagHash;
    /// the mark is not used).
    QHash<QString, StickTrackState> tracks;
    /// The names of the histories on the stick.
    QStringList historyNames;
};

/// Reads the stick. `pathsToHash` gets the device name and gives the stick
/// paths whose hashes the caller needs (the record of the stick): only these
/// ANLZ files are read. It never writes to the stick. No value and *pError
/// when the stick has no library that Mix Two can read.
std::optional<StickStateNow> readStickStateNow(const QString& stickRoot,
        const std::function<QSet<QString>(const QString& deviceName)>& pathsToHash,
        QString* pError);

/// Compares the stick now with the record of the stick.
StickChangesNotTaken stickChangesBeforeExport(const QList<StickTrackState>& recorded,
        const QSet<QString>& seenHistories,
        const StickStateNow& now);

/// What the check before an export found.
struct StickCheckBeforeExport {
    /// False when the stick has no library that Mix Two can read: then
    /// there is nothing to lose.
    bool hasLibrary = false;
    /// The history names on the stick now.
    QStringList historiesNow;
    /// The changes that the DJ did not take into the library. Empty when
    /// the record of the stick is empty (Mix Two never exported to it).
    StickChangesNotTaken changes;
};

/// The check before an export: reads the stick (it copies the Device
/// Library Plus once, for the hashes and the histories) and compares it
/// with the record of its device name in `recordsByDeviceName`. It never
/// writes to the stick and does not use the Mix Two library, so it can run
/// on a worker thread.
StickCheckBeforeExport checkStickBeforeExport(
        const QString& stickRoot, const QHash<QString, StickRecord>& recordsByDeviceName);

/// What Update from stick records after the DJ's choice: each compared
/// track gets its hashes now and the mark Taken (no change, or a change
/// with at least one ticked part) or Declined (a change with no ticked
/// part). Every history of the scan is seen. `hashesNow` holds the hashes
/// of the compared tracks; a track without hashes is not recorded.
struct StickStateRecord {
    QList<StickTrackState> tracks;
    QStringList historyNames;
};
StickStateRecord stickStateAfterUpdate(const StickTrackDiff& diff,
        const QList<StickHistory>& histories,
        const StickUpdateChoice& choice,
        const QHash<QString, StickTrackState>& hashesNow);

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
