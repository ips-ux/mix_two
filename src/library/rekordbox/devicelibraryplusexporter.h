#pragma once

#include <QAtomicInteger>
#include <QHash>
#include <QImage>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QtGlobal>
#include <functional>
#include <limits>
#include <optional>
#include <utility>

#include "library/rekordbox/anlzwriter.h"
#include "library/rekordbox/devicelibraryplusdb.h"
#include "library/rekordbox/devicelibraryplusexportcleanup.h"
#include "track/track_decl.h"
#include "track/trackid.h"
#include "util/cache.h"
#include "waveform/waveform.h"

namespace mixxx {
namespace rekordbox {

/// Mix Two: one track to export, with the data that the export job loads on
/// the main thread.
struct DlpExportTrack {
    /// The track, loaded on the main thread. It must have a valid ID: the ID
    /// is the `masterContentId` of its row (a row of another program keeps
    /// its own `masterContentId`).
    TrackPointer pTrack;
    /// The waveform of the analysis database. May be null; then the track is
    /// skipped.
    ConstWaveformPointer pWaveform;
    /// The cover image. May be null; then the track has no image.
    QImage cover;
    /// The Mix Two cover hash. Tracks of one export with the same hash share
    /// one image row.
    std::optional<mixxx::cache_key_t> coverHash;
};

/// Mix Two: a Mix Two playlist or crate to export.
struct DlpExportPlaylist {
    QString name;
    /// In Mix Two order.
    QList<TrackId> trackIds;
};

// AI-generated (Claude Code). Start of AI-generated text.
/// Mix Two: one bank of a hot cue bank list to export: pad A-H plays one hot
/// cue of one track.
struct DlpExportHotCueBank {
    /// 0-7 for the pads A-H.
    int slot = 0;
    TrackId trackId;
    /// The Mix Two hot cue number of the track (0 is hot cue A).
    int hotCueIndex = 0;
};

/// Mix Two: a hot cue bank list or a folder of lists to export.
struct DlpExportHotCueBankList {
    QString name;
    bool isFolder = false;
    /// A list: its banks. A folder has none.
    QList<DlpExportHotCueBank> banks;
    /// A folder: the lists and folders in it, in their order.
    QList<DlpExportHotCueBankList> children;
    /// The artwork of the list; a null image for none.
    QImage image;
};
// End of AI-generated text.

// AI-generated (Hermes implementer subagent). Start of AI-generated text.
/// Mix Two: one tag level to export as a My Tag category. The level at place
/// N (0-based) is the category with `myTag_id` N + 1.
struct DlpExportTagLevel {
    QString name;
    /// The names of the tags of the level, in their order.
    QStringList tagNames;
};

/// Mix Two: one tag of a track: the place of its level in
/// DlpExportMyTags::levels and the place of the tag in that level.
struct DlpExportTagRef {
    int level = 0;
    int tag = 0;
    bool operator==(const DlpExportTagRef& other) const {
        return level == other.level && tag == other.tag;
    }
};

/// Mix Two: the tags of the library for the My Tag tables of the stick. It
/// holds only values: the export job makes it on the main thread.
struct DlpExportMyTags {
    /// At most four levels (the stick has four My Tag categories).
    QList<DlpExportTagLevel> levels;
    /// The tags of each track of the export. A track that is not in the hash
    /// has no tags.
    QHash<TrackId, QList<DlpExportTagRef>> trackTags;
};
// End of AI-generated text.

/// Mix Two: a track for the estimate of bytesToCopy(). The data is what the
/// export job reads from the Mix Two library; it needs no loaded track.
struct DlpCopyCandidate {
    TrackId trackId;
    /// The location of the audio file.
    QString location;
    QString artist;
    QString album;
};

/// Mix Two: what exportTrack() did with a track.
struct DlpTrackResult {
    /// The ID of the row of the track. Empty when the track was skipped (a
    /// skipped track can still be in the playlists with an older row; then
    /// a warning says so).
    std::optional<qint64> contentId;
    /// Why the track was skipped (ASD-STE100). Empty when it was exported.
    QString skipReason;
    /// The warnings of the ANLZ builder and of the exporter (ASD-STE100).
    QStringList warnings;
};

// AI-generated (Claude Code). Start of AI-generated text.
/// Mix Two: what planTrack() found for a track, before anything is written.
struct DlpTrackPlan {
    /// The location of the audio file, with '/'.
    QString location;
    /// The `fileType` of the file; 0 when the checks skip the track.
    int fileType = 0;
    /// The stick path that the track gets when the tracks before it are
    /// exported. Empty when the checks skip the track (commitTrack() gives
    /// the reason).
    QString stickPath;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The absolute path of the ANLZ0000.DAT file of the row that the export
    /// updates, or empty. prepareTrack() reads the phrases of a track without
    /// phrases from these files, so that an update keeps them.
    QString rowAnalysisFile;
    // End of AI-generated text.
};

/// Mix Two: what prepareTrack() made for a track. It holds only values: it
/// can come from another thread.
struct DlpPreparedTrack {
    /// True when the job was cancelled before the work; then nothing else is
    /// set.
    bool cancelled = false;
    /// The stick path of the plan. The DAT file holds it, so the files are
    /// good only for this path.
    QString stickPath;
    /// The timing offset and the MP3 frame count of the audio file, when set.
    std::optional<int> timingOffsetMs;
    quint32 mp3PcmFrames = 0;
    /// The ANLZ files; empty when the builder refused the track (then
    /// `anlzError` has the reason) or nothing was prepared.
    std::optional<AnlzFileSet> anlzFiles;
    QString anlzError;
    /// The warnings of the ANLZ builder.
    QStringList anlzWarnings;
    /// The JPEG bytes of bN.jpg and bN_m.jpg of the cover, when the cover
    /// was encoded. Empty bytes: the cover cannot be encoded.
    std::optional<std::pair<QByteArray, QByteArray>> artworkJpegs;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The hot cues of the ANLZ files, for the cue rows of the hot cue banks.
    QList<AnlzCue> hotCues;
    /// The `rowAnalysisFile` of the plan.
    QString rowAnalysisFile;
    // End of AI-generated text.
};
// End of AI-generated text.

/// Mix Two: exports Mix Two tracks, playlists and crates to the Device
/// Library Plus of one stick (spec sections 6, 7 and 8).
///
/// The object does all its work on one thread (the worker thread of the
/// export job) and reads no Mix Two library data: all data comes in
/// DlpExportTrack and DlpExportPlaylist. It reads the audio files of the
/// tracks.
///
/// Order of use: prepare(), exportTrack() for each track, exportPlaylists(),
/// finish(). For each track it writes the audio, then the ANLZ files and the
/// artwork to the stick. The rows go into one batch of the database, and only
/// finish() writes the database to the stick (DeviceLibraryPlusDb::save()).
/// Without finish(), the library on the stick does not change; the files that
/// the export wrote stay, and the next export can use the audio files again.
///
/// The export never writes over a file that the library on the stick uses
/// (Rulings R17 and R18): a re-exported track gets a new ANLZ folder when
/// the bytes of its ANLZ files changed (else it keeps the folder of its row
/// and nothing is written), a new
/// image when the cover bytes changed, and a new audio copy (" (2)", ...)
/// when its copy in /Contents has another size than its file. finish()
/// removes the replaced files only after a good save, and only when no row
/// uses them (dlpRemoveReplacedFiles()). A file outside /Contents is never
/// copied over or removed. Each path of the database must pass
/// dlpIsSafeStickPath(); a row that the export updates with a path that
/// does not is used as a row without that path, and the files of the bad path are never
/// touched.
///
// AI-generated (Claude Code). Start of AI-generated text.
/// A stick has one library. The row with the `masterDbId` of the options and
/// the ID of the track as `masterContentId` is the row of the track: an
/// export updates it and does not add a second row. A track without such a
/// row uses a row that rekordbox or another program wrote (another
/// `masterDbId`) for the same file, when its file is on the stick and that
/// row has the path of the file (Ruling R8), or when that row has the
/// /Contents path of the track and the file there has the size of the track
/// (Ruling R19). The export updates that row in place with the data of Mix
/// Two, as for its own row; the row keeps its `masterDbId` and
/// `masterContentId`, so that the other program can find it again. Such a
/// row is found by its stick path only: the `masterContentId` of another
/// program is not an ID of the Mix Two library. A row of another program at
/// the target with a file of another size is another track: it does not
/// change. All stick paths are compared through dlpPathKey().
// End of AI-generated text.
class DeviceLibraryPlusExporter {
  public:
    struct Options {
        /// The root folder of the stick.
        QString stickRoot;
        /// The library ID of Mix Two (the `masterDbId` of its rows).
        qint64 masterDbId = 0;
        /// A larger audio file is skipped: kFat32MaxFileSize on FAT32.
        qint64 maxFileSize = std::numeric_limits<qint64>::max();
        // AI-generated (Hermes implementer subagent). Start of AI-generated text.
        /// For tests: called with the path on the disk of each audio copy,
        /// ANLZ folder and artwork file that the export writes, and of each
        /// file that finish() removes.
        std::function<void(const QString&)> diskPathObserver;
        // End of AI-generated text.
    };

    /// The database must stay valid while the object lives.
    DeviceLibraryPlusExporter(DeviceLibraryPlusDb* pDb, Options options);

    /// Reads the tracks and images of the library and opens the batch.
    /// Returns false and sets *pErrorMessage (if it is not null) on an error
    /// of the database, when `masterDbId` is not larger than 0, and when the
    /// stick root is not an absolute path to an existing folder.
    bool prepare(QString* pErrorMessage);

    /// The number of bytes of audio files that exportTrack() would copy to the
    /// stick for these tracks now. It decides with the same rules as
    /// exportTrack(): a file that is on the stick already, a track that has a
    /// row of its own whose file exists (with the size of the track, or
    /// outside /Contents), a file of the same size at the target, a track
    /// whose file a row of another program has (Rulings R8 and R19), and a
    /// track that exportTrack() skips (missing file, file type, size) count
    /// 0. Call it after prepare().
    /// It writes nothing.
    qint64 bytesToCopy(const QList<DlpCopyCandidate>& tracks) const;

    /// Exports one track (spec section 6): it copies the audio file when the
    /// stick does not have it, writes the ANLZ files and the artwork, and adds
    /// or updates the row of the track. A track that cannot be exported is
    /// skipped; the export goes on. A track without a valid ID is skipped.
    /// A skipped track that has a row on the stick (its own row, or the row
    /// of another program for its file of Ruling R8) keeps that row in the
    /// playlists, with
    /// the warning "The stick has an older copy of this track. The playlist
    /// uses it." (Ruling R20).
    DlpTrackResult exportTrack(const DlpExportTrack& item);

    // AI-generated (Claude Code). Start of AI-generated text.
    /// exportTrack() in three steps, so that an export job can prepare the
    /// next tracks in other threads while this thread writes to the stick.
    /// exportTrack() is commitTrack(item, prepareTrack(item, planTrack(item))).
    ///
    /// planTrack(): this thread; it writes nothing. The checks of the file and
    /// the stick path of the track. `pendingPathKeys` are the dlpPathKey() of
    /// the stick paths of the planned tracks that are not committed yet: they
    /// count as used, as they will be when those tracks are exported.
    DlpTrackPlan planTrack(const DlpExportTrack& item,
            const QSet<QString>& pendingPathKeys = {}) const;

    /// Any thread: the CPU work of a track (timing offset, MP3 frame count,
    /// the ANLZ files for the stick path of the plan, the JPEG bytes of the
    /// cover). It reads only its arguments, the track getters, the audio
    /// file and (for the phrases) the ANLZ files of the plan's row; it uses
    /// no exporter and no database. When `*pCancel` is not 0,
    /// it does nothing and sets `cancelled`.
    static DlpPreparedTrack prepareTrack(const DlpExportTrack& item,
            const DlpTrackPlan& plan,
            const QAtomicInteger<int>* pCancel = nullptr);

    /// This thread, in the order of the tracks: the rest of exportTrack()
    /// with the prepared data. It finds the stick path again; when it is not
    /// the path of the preparation (an earlier track was skipped), or the
    /// preparation was cancelled, it builds the ANLZ files here. So the stick
    /// is the same as with exportTrack() for each track in turn.
    DlpTrackResult commitTrack(const DlpExportTrack& item, DlpPreparedTrack prepared);
    // End of AI-generated text.

    /// Writes the playlists at the top level and the crates as playlists in
    /// the folder `Crates`. A playlist with the same name at the same level
    /// gets the new track list. Only the tracks that exportTrack() exported
    /// are in the lists. Returns false and sets *pErrorMessage (if it is not
    /// null) on an error of the database.
    bool exportPlaylists(const QList<DlpExportPlaylist>& playlists,
            const QList<DlpExportPlaylist>& crates,
            QString* pErrorMessage);

    // AI-generated (Claude Code). Start of AI-generated text.
    /// Writes the hot cue bank lists (tables `hotCueBankList` and
    /// `hotCueBankList_cue`) with one `cue` row for each bank. A bank whose
    /// track exportTrack() did not export, or whose track has no such hot
    /// cue, is left out. A list with the same name in the same folder gets
    /// the new banks. Returns false and sets *pErrorMessage (if it is not
    /// null) on an error of the database.
    bool exportHotCueBankLists(const QList<DlpExportHotCueBankList>& lists,
            QString* pErrorMessage);
    // End of AI-generated text.
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    /// Writes the My Tag tables (`myTag`, `myTag_content`). Level N (0-based)
    /// is the category row with `myTag_id` N + 1, `sequenceNo` N, `attribute`
    /// 1 and `myTag_id_parent` 0 (as rekordbox writes it); its name becomes
    /// the name of the level. Each tag is a row with `attribute` 0, the
    /// `myTag_id` of its category as parent and its place as `sequenceNo`. A
    /// tag row on the stick with the same name in the same category (without
    /// regard to case) is the same tag: it keeps its `myTag_id` and spelling
    /// and gets the new place. A new tag gets
    /// a new ID above all IDs on the stick. Tag rows of the stick that the
    /// library does not have stay, after the tags of the library. The tags of
    /// each track that exportTrack() exported replace the `myTag_content`
    /// rows of its row; the rows of other tracks, and of a skipped track that
    /// keeps its older row, do not change. With no
    /// levels, the My Tag rows of the stick stay and only the links of the
    /// exported tracks are removed. `property.myTagMasterDBID` does not
    /// change. Returns false and sets *pErrorMessage (if it is not null) on an
    /// error of the database.
    bool exportMyTags(const DlpExportMyTags& tags, QString* pErrorMessage);
    // End of AI-generated text.

    /// Sets the number of tracks, commits the batch and writes the library to
    /// the stick. After a good save it removes the replaced files that no row
    /// uses (a failure there is logged and does not fail finish()). Returns
    /// false and sets *pErrorMessage (if it is not null) when the database
    /// has an error, when save() fails, or when exportTrack() had tracks and
    /// none of them has a row (usableTrackCount() is 0; Ruling R20): then the
    /// library on the stick does not change.
    // AI-generated (Claude Code). Start of AI-generated text.
    /// If supplied, allowCleanup runs after a good save and before removal.
    /// Returning false keeps the replaced files without failing finish().
    /// When allowCleanup returns false, the replaced files go into the record
    /// of kept files on the stick (dlpWriteKeptFiles()). When finish() removes
    /// replaced files, it also removes the files of that record, and then
    /// deletes the record (it keeps in it the files that it could not remove).
    bool finish(QString* pErrorMessage, const std::function<bool()>& allowCleanup = {});

    /// The number of old files that this export replaced. finish() removes
    /// them only when allowCleanup allows it.
    int replacedFileCount() const {
        return static_cast<int>(m_replaced.anlzFolders.size() +
                m_replaced.imagePaths.size() + m_replaced.audioPaths.size());
    }

    /// The number of entries in the record of kept files of earlier exports
    /// (read by prepare()). finish() removes them with the replaced files.
    int keptFileCount() const {
        return static_cast<int>(m_kept.anlzFolders.size() + m_kept.imagePaths.size() +
                m_kept.audioPaths.size());
    }
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    /// The bytes of the audio files that exportTrack() copied to the stick.
    qint64 bytesCopied() const {
        return m_bytesCopied;
    }
    /// The number of audio files that exportTrack() copied to the stick.
    int audioFilesCopied() const {
        return m_audioFilesCopied;
    }
    /// The number of tracks for which exportTrack() wrote new ANLZ files.
    int anlzWrittenCount() const {
        return m_anlzWritten;
    }
    /// The number of tracks that kept the ANLZ folder of their row, because
    /// the files had the same bytes (Ruling R17).
    int anlzKeptCount() const {
        return m_anlzKept;
    }
    // End of AI-generated text.

    /// The number of playlists that exportPlaylists() wrote, crates included
    /// (the folder `Crates` is not counted).
    int playlistCount() const {
        return m_playlistCount;
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    /// The number of hot cue bank lists that exportHotCueBankLists() wrote
    /// (folders are not counted).
    int hotCueBankListCount() const {
        return m_hotCueBankListCount;
    }
    // End of AI-generated text.

    /// The number of tracks of this export that the playlists can use: the
    /// exported tracks and the skipped tracks that keep an older row (Ruling
    /// R20).
    int usableTrackCount() const {
        return static_cast<int>(m_exportedContentIds.size());
    }

    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    /// Removes the folders that this export made on the stick and that are
    /// empty (a copy that failed leaves them). Folders that were there
    /// before and folders with files stay. Returns the number removed.
    int removeEmptyMadeFolders();
    // End of AI-generated text.

  private:
    /// The stick path of a track and whether the export copies the file there.
    struct Target {
        QString stickPath;
        bool needsCopy = false;
        /// Ruling R18: the copy in /Contents of the own row that the new
        /// copy replaces.
        std::optional<QString> replacedPath;
        /// Ruling R19: the row of another program at the /Contents path, with
        /// the file of the track. The export updates it.
        std::optional<DlpContentRef> otherRow;
    };

    /// The path from the stick root of a file below the stick root, else none.
    std::optional<QString> stickPathOf(const QString& location) const;
    /// Where the audio file of a track goes. exportTrack() and bytesToCopy()
    /// both use it, so that the estimate follows the export.
    struct Placement {
        /// The row that the export updates: the row of the Mix Two track ID,
        /// or else the row of another program for the file of the track
        /// (Rulings R8 and R19).
        std::optional<DlpContentRef> ownRow;
        /// True when `ownRow` is the row of another program. The row keeps
        /// its `masterDbId` and `masterContentId`.
        bool otherProgramRow = false;
        Target target;
    };
    // AI-generated (Claude Code). Start of AI-generated text.
    /// `pPendingPathKeys` (if it is not null): more paths that count as used
    /// (planTrack()).
    Placement placementOf(qint64 trackId,
            const QString& location,
            const QString& artist,
            const QString& album,
            const QSet<QString>* pPendingPathKeys = nullptr) const;
    /// The absolute path of the ANLZ0000.DAT file of `row`, or empty
    /// (DlpTrackPlan::rowAnalysisFile).
    QString rowAnalysisFileOf(const std::optional<DlpContentRef>& row) const;
    Target targetOf(const QString& artist,
            const QString& album,
            const QString& location,
            const std::optional<QString>& ownStickPath,
            const std::optional<DlpContentRef>& ownRow,
            const QSet<QString>* pPendingPathKeys = nullptr) const;
    /// The checks of step 1 of exportTrack(): the plan without the stick
    /// path, or the reason to skip the track.
    DlpTrackPlan checkTrack(const DlpExportTrack& item, QString* pSkipReason) const;
    // End of AI-generated text.
    QString absolutePath(const QString& stickPath) const;
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    /// Calls the diskPathObserver of the options, if it is set.
    void observe(const QString& diskPath) const;
    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    /// QDir::mkpath() that records each folder it makes (removeEmptyMadeFolders()).
    bool makeFolder(const QString& folder);
    // End of AI-generated text.
    /// The stick path with the letter case of each folder and file that is on
    /// the stick (a stick can have `/contents` and `/pioneer/usbanlz`). Names
    /// that are not on the stick keep their case. The folders that it found
    /// are kept for the rest of the export, so that a folder is read once.
    QString diskStickPath(const QString& stickPath) const;
    // End of AI-generated text.
    /// The row that the stick has for a track already: its own row, or the
    /// row of another program for its file on the stick (Ruling R20).
    std::optional<qint64> olderRowOf(const Track& track) const;
    /// The path of a new `bN.jpg`: no image row and no file has the number.
    QString freeArtworkPath();
    /// The image row of a track; empty when the track has no cover. When the
    /// artwork cannot be written, the track keeps the image of its row and
    /// a warning is added.
    // AI-generated (Claude Code). Start of AI-generated text.
    /// `pJpegs` (if it is not null): the JPEG bytes that prepareTrack() made.
    std::optional<qint64> imageOf(const DlpExportTrack& item,
            const std::optional<DlpContentRef>& ownRow,
            QStringList* pWarnings,
            const std::pair<QByteArray, QByteArray>* pJpegs = nullptr);
    // End of AI-generated text.
    /// Records a row in the look-ups.
    void remember(const DlpContentRef& row);
    bool writePlaylist(const DlpExportPlaylist& playlist, qint64 parentId);
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Writes a hot cue bank list or a folder with everything in it.
    bool writeHotCueBankList(const DlpExportHotCueBankList& list, qint64 parentId);
    /// The cue row of one bank; empty when the track was not exported or has
    /// no such hot cue.
    std::optional<DlpCue> bankCue(const DlpExportHotCueBank& bank) const;
    /// The image row for the artwork of a hot cue bank list: the old row
    /// when its files have the same bytes, else a new image. Empty for no
    /// artwork or when the files cannot be written.
    std::optional<qint64> bankListImageOf(const QImage& image, std::optional<qint64> oldImageId);
    // End of AI-generated text.
    bool failWithDbError(QString* pErrorMessage) const;

    DeviceLibraryPlusDb* const m_pDb;
    const Options m_options;
    /// The stick root with `/` and no `/` at the end.
    const QString m_root;

    /// The row of each Mix Two track ID: the first row with the `masterDbId`
    /// of the options. A path of the row that does not pass
    /// dlpIsSafeStickPath() is empty here.
    QHash<qint64, DlpContentRef> m_ownRows;
    /// The first row of another program (another `masterDbId`) by the
    /// dlpPathKey() of its path; a row of this export replaces the one that
    /// it updated. A path of the row that does not pass dlpIsSafeStickPath()
    /// is empty here.
    QHash<QString, DlpContentRef> m_otherRowsByPath;
    /// The dlpPathKey() of the paths that rows use (also paths that are not
    /// safe).
    QSet<QString> m_usedPathKeys;
    /// The dlpPathKey() of the ANLZ folders that rows use.
    QSet<QString> m_usedAnlzFolderKeys;
    /// The path of each image row.
    QHash<qint64, QString> m_imagePaths;
    /// The image rows of this export by cover hash.
    QHash<mixxx::cache_key_t, qint64> m_imageIdsByCoverHash;
    /// The N of the next new `bN.jpg`.
    int m_nextImageNumber = 1;
    /// The rows of the tracks of this export.
    QHash<TrackId, qint64> m_exportedContentIds;
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    /// The skipped tracks in m_exportedContentIds: the playlists keep their
    /// older row, but exportMyTags() does not change its links.
    QSet<TrackId> m_skippedTracksWithOlderRow;
    // End of AI-generated text.
    /// The number of exportTrack() calls.
    int m_offeredTrackCount = 0;
    /// The files that this export replaced; finish() removes them.
    DlpReplacedFiles m_replaced;
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    /// The files that earlier exports kept (dlpReadKeptFiles()), read by
    /// prepare().
    DlpReplacedFiles m_kept;
    /// diskStickPath(): the dlpPathKey() of a stick folder and its stick path
    /// with the letter case of the stick.
    mutable QHash<QString, QString> m_diskFolders;
    // End of AI-generated text.
    int m_playlistCount = 0;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The hot cues of each track that this export wrote, with the timing
    /// offset of its ANLZ files.
    struct TrackHotCues {
        QList<AnlzCue> hotCues;
        int timingOffsetMs = 0;
    };
    QHash<TrackId, TrackHotCues> m_hotCuesOfTracks;
    int m_hotCueBankListCount = 0;
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The dlpPathKey() of the old ANLZ folders that tracks of this export
    /// kept. A folder is kept for one track only, also when two rows use it.
    QSet<QString> m_keptAnlzFolderKeys;
    qint64 m_bytesCopied = 0;
    int m_audioFilesCopied = 0;
    int m_anlzWritten = 0;
    int m_anlzKept = 0;
    // End of AI-generated text.
    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    /// The folders that makeFolder() made, from the top down.
    QStringList m_madeFolders;
    // End of AI-generated text.
};

} // namespace rekordbox
} // namespace mixxx
