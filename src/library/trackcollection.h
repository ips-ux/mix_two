#pragma once

#include <gtest/gtest_prod.h>

#include <QList>
#include <QStringList>
#include <atomic>
#include <QSharedPointer>
#include <QSqlDatabase>

#include "library/dao/analysisdao.h"
#include "library/dao/cuedao.h"
#include "library/dao/directorydao.h"
#include "library/dao/libraryhashdao.h"
#include "library/dao/playlistdao.h"
#include "library/dao/tagdao.h"
#include "library/dao/trackdao.h"
#include "library/trackset/crate/cratestorage.h"
#include "preferences/usersettings.h"
#include "util/thread_affinity.h"

// forward declaration(s)
class BaseTrackCache;
class QDir;

// AI-generated (Claude Code). Start of AI-generated text.
namespace mixxx {
namespace library {

/// What a Relocate or Auto Relocate run did. A relocation only changes the
/// location that the library stores. It never changes a file on disk.
struct RelocateOutcome {
    /// Tracks that now point at the found file.
    int relocated = 0;
    /// Missing tracks for which no file was found.
    int notFound = 0;
    /// Tracks whose file is present: they stay as they are.
    int skipped = 0;
    /// A file was found, but the library could not use it (for example,
    /// another track already uses it).
    int failed = 0;
};

/// A file in a search folder that can be the new place of a missing track.
struct RelocateCandidate {
    QString location;
    QString fileName;
    qint64 sizeInBytes = 0;
};

/// One planned change of Auto Relocate: the track and its old and new place.
struct RelocateMatch {
    TrackId trackId;
    QString oldLocation;
    QString newLocation;
};

/// The matches that Auto Relocate found, and the tracks it did not change.
/// Nothing is changed until the matches are applied.
struct RelocatePlan {
    QList<RelocateMatch> matches;
    int notFound = 0;
    int skipped = 0;
};

/// One line for each match, "old path -> new path", for the list that the
/// user checks before Auto Relocate changes anything.
QStringList relocateMatchLines(const QList<RelocateMatch>& matches);

/// All audio files in the folders and their subfolders. A folder that is not
/// in the list is not searched. `pCancel` is read between files.
QList<RelocateCandidate> findRelocateCandidates(
        const QStringList& folders, const std::atomic_bool* pCancel = nullptr);

/// The search folders of Auto Relocate as one text for the configuration.
QString encodeRelocateFolders(const QStringList& folders);
QStringList decodeRelocateFolders(const QString& text);

} // namespace library
} // namespace mixxx
// End of AI-generated text.

// Manages the internal database.
class TrackCollection : public QObject,
    public virtual /*implements*/ SqlStorage {
    Q_OBJECT

  public:
    TrackCollection(
            QObject* parent,
            const UserSettingsPointer& pConfig);
    ~TrackCollection() override;

    void repairDatabase(
            const QSqlDatabase& database) override;

    void connectDatabase(
            const QSqlDatabase& database) override;
    void disconnectDatabase() override;

    QSqlDatabase database() const {
        DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(this);
        return m_database;
    }

    QList<mixxx::FileInfo> loadRootDirs(
            bool skipInvalidOrMissing = false) const;
    QStringList getRootDirStrings() const;
    QList<DirectoryDAO::RootDirectoryInfo> getRootDirectories() const;

    const CrateStorage& crates() const {
        DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(this);
        return m_crates;
    }

    TrackDAO& getTrackDAO() {
        DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(this);
        return m_trackDao;
    }
    PlaylistDAO& getPlaylistDAO() {
        DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(this);
        return m_playlistDao;
    }
    const DirectoryDAO& getDirectoryDAO() const {
        DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(this);
        return m_directoryDao;
    }
    AnalysisDao& getAnalysisDAO() {
        DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(this);
        return m_analysisDao;
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Mix Two: the tag levels, the tags and the tags of the tracks.
    const TagDao& getTagDao() const {
        DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(this);
        return m_tagDao;
    }
    /// Mix Two: gives a tag to the tracks or takes it away, and updates the
    /// tag columns of the track tables.
    bool setTrackTag(const QList<TrackId>& trackIds, int tagId, bool on);
    /// Mix Two: the tags editor changes levels and tags through this.
    TagDao& tagDao() {
        DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(this);
        return m_tagDao;
    }
    /// Mix Two: the tag columns of these tracks changed (a tag or level was
    /// renamed, moved or deleted): the track tables show the new text.
    void tagsOfTracksChanged(const QList<TrackId>& trackIds);
    // End of AI-generated text.

    void connectTrackSource(QSharedPointer<BaseTrackCache> pTrackSource);
    QWeakPointer<BaseTrackCache> disconnectTrackSource();

    QSharedPointer<BaseTrackCache> getTrackSource() const {
        DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(this);
        return m_pTrackSource;
    }

    bool insertCrate(const Crate& crate, CrateId* pCrateId = nullptr);
    bool updateCrate(const Crate& crate);
    bool deleteCrate(CrateId crateId);
    bool addCrateTracks(CrateId crateId, const QList<TrackId>& trackIds);
    bool removeCrateTracks(CrateId crateId, const QList<TrackId>& trackIds);

    bool updateAutoDjCrate(CrateId crateId, bool isAutoDjSource);

    // AI-generated (Claude Code). Start of AI-generated text.
    /// Points a track at another file: the location, the file name and the
    /// folder in the library change, the track keeps its id, cues, playlists
    /// and crates. Returns false (and changes nothing) when the track is
    /// unknown or another track already uses `newLocation`. The file must
    /// exist at `newLocation`. Used by consolidate.
    bool relocateTrackLocation(TrackId trackId, const QString& newLocation);
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    /// Relocate: the track `anchorId` gets `anchorNewLocation`. Every other
    /// track in the list gets the file with its own file name in the folder
    /// of `anchorNewLocation`. A track whose file is present is skipped. The
    /// order of the list does not matter.
    mixxx::library::RelocateOutcome relocateTracksToFile(const QList<TrackId>& trackIds,
            TrackId anchorId,
            const QString& anchorNewLocation);

    /// Auto Relocate, step 1: finds the matches. Changes nothing.
    mixxx::library::RelocatePlan planAutoRelocate(const QList<TrackId>& trackIds,
            const QList<mixxx::library::RelocateCandidate>& candidates) const;

    /// Auto Relocate, step 2: applies the matches that the user accepted.
    mixxx::library::RelocateOutcome applyRelocateMatches(
            const QList<mixxx::library::RelocateMatch>& matches);

    /// Auto Relocate: a missing track gets the candidate that has the same
    /// file name and the same file size as the library stores for it. The
    /// library stores no content hash of a file, so these two values are all
    /// that it can compare.
    mixxx::library::RelocateOutcome autoRelocateTracks(const QList<TrackId>& trackIds,
            const QList<mixxx::library::RelocateCandidate>& candidates);
    // End of AI-generated text.

  signals:
    // Forwarded signals from LibraryScanner
    void scanTrackAdded(TrackPointer pTrack);

    // Forwarded signals from TrackDAO
    void trackDirty(TrackId trackId);
    void tracksAdded(const QSet<TrackId>& trackIds);
    void tracksChanged(const QSet<TrackId>& trackIds);
    void tracksRemoved(const QSet<TrackId>& trackIds);
    void multipleTracksChanged();

    void crateInserted(CrateId id);
    void crateUpdated(CrateId id);
    void crateDeleted(CrateId id);

    void crateTracksChanged(
            CrateId crate,
            const QList<TrackId>& tracksAdded,
            const QList<TrackId>& tracksRemoved);
    void crateSummaryChanged(
            const QSet<CrateId>& crates);

  private:
    friend class TrackCollectionManager;
    friend class Upgrade;

    // No parent during database schema upgrade
    explicit TrackCollection(const UserSettingsPointer& pConfig)
            : TrackCollection(nullptr, pConfig) {
    }

    // TODO: All functions that load tracks or that may add tracks
    // will soon require additional context data that is provided
    // by TrackCollectionManager as an additional parameter. These
    // functions must only be invoked by TrackCollectionManager and
    // therefore don't appear in the public interface of this class.
    // See also: https://github.com/mixxxdj/mixxx/pull/2656

    // This function returns a track ID of all file in the list not already visible,
    // it adds and unhides the tracks as well.
    QList<TrackId> resolveTrackIds(
            const QList<mixxx::FileInfo>& trackFiles,
            TrackDAO::ResolveTrackIdFlags flags);
    QList<TrackId> resolveTrackIds(
            const QList<mixxx::FileInfo>& trackFiles,
            QObject* pSource);
    QList<TrackId> resolveTrackIds(
            const QList<QUrl>& urls,
            TrackDAO::ResolveTrackIdFlags flags);
    QList<TrackId> resolveTrackIdsFromUrls(
            const QList<QUrl>& urls,
            bool addMissing);
    QList<TrackId> resolveTrackIdsFromLocations(
            const QList<QString>& locations);

    TrackPointer getTrackById(
            TrackId trackId) const;
    TrackPointer getTrackByRef(
            const TrackRef& trackRef) const;

    TrackPointer getOrAddTrack(
            const TrackRef& trackRef,
            bool* pAlreadyInLibrary = nullptr);
    FRIEND_TEST(DirectoryDAOTest, relocateDirectory);
    FRIEND_TEST(TrackDAOTest, detectMovedTracks);
    // AI-generated (Claude Code). Start of AI-generated text.
    FRIEND_TEST(ConsolidateTrackTest, RelocateTrackLocationChangesTheDatabaseRow);
    FRIEND_TEST(ConsolidateTrackTest, RelocateTrackLocationRefusesALocationInUse);
    FRIEND_TEST(ConsolidateTrackTest, RelocateTrackLocationMovesTheCachedTrackToo);
    FRIEND_TEST(ConsolidateTrackTest, TrashRunsAfterTheLibraryHasTheNewLocation);
    FRIEND_TEST(ConsolidateTrackTest, RelativeLibraryRootChangesNothing);
    FRIEND_TEST(ConsolidateTrackTest, ConsolidateTrackMovesTheFileAndTheLocation);
    // End of AI-generated text.
    FRIEND_TEST(TrackDAOTest, bpmLockPreservedForTrackWithoutBeats);
    FRIEND_TEST(TrackDAOTest, markTrackLocationsAsVerifiedRecoversPresentFilesOnly);
    TrackId addTrack(
            const TrackPointer& pTrack,
            bool unremove);

    bool hideTracks(const QList<TrackId>& trackIds);
    bool unhideTracks(const QList<TrackId>& trackIds);
    void hideAllTracks(const QDir& rootDir);

    bool purgeTracks(const QList<TrackId>& trackIds);
    bool purgeAllTracks(const QDir& rootDir);

    DirectoryDAO::AddResult addDirectory(const mixxx::FileInfo& rootDir);
    DirectoryDAO::RemoveResult removeDirectory(const mixxx::FileInfo& rootDir);
    DirectoryDAO::RelocateResult relocateDirectory(const QString& oldDir, const QString& newDir);

    bool saveTrack(Track* pTrack) const;

    QSqlDatabase m_database;

    PlaylistDAO m_playlistDao;
    CrateStorage m_crates;
    CueDAO m_cueDao;
    DirectoryDAO m_directoryDao;
    AnalysisDao m_analysisDao;
    LibraryHashDAO m_libraryHashDao;
    TrackDAO m_trackDao;
    // AI-generated (Claude Code). Start of AI-generated text.
    TagDao m_tagDao;
    // End of AI-generated text.

    QSharedPointer<BaseTrackCache> m_pTrackSource;
};
