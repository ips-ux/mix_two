#include "library/export/devicelibraryplusexportjob.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QMetaObject>
#include <QSet>
#include <QSqlQuery>
#include <QThreadPool>
#include <QtConcurrent>
#include <QtDebug>
#include <algorithm>
#include <deque>
#include <functional>
#include <memory>
#include <utility>

#include "library/coverart.h"
#include "library/dao/analysisdao.h"
#include "library/dao/hotcuebankdao.h"
#include "library/queryutil.h"
#include "library/rekordbox/devicelibraryplusdb.h"
#include "library/rekordbox/devicelibraryplusmapping.h"
#include "library/rekordbox/devicelibraryplusstick.h"
#include "library/rekordbox/legacyfromdlp.h"
#include "library/rekordbox/stickupdate.h"
#include "library/rekordbox/mysettings.h"
#include "library/tags/tagexport.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "library/trackset/crate/crate.h"
#include "moc_devicelibraryplusexportjob.cpp"
#include "track/track.h"
#include "util/thread_affinity.h"
#include "waveform/waveform.h"
#include "waveform/waveformfactory.h"

namespace mixxx {

namespace {

using rekordbox::DeviceLibraryPlusDb;
using rekordbox::DeviceLibraryPlusExporter;
using rekordbox::DlpCopyCandidate;
using rekordbox::DlpExportPlaylist;
using rekordbox::DlpExportTrack;
using rekordbox::DlpPreparedTrack;
using rekordbox::DlpStickInfo;
using rekordbox::DlpTrackPlan;
using rekordbox::DlpTrackResult;

constexpr qint64 kBytesPerMegabyte = 1024 * 1024;

/// The name of a stick without a volume label.
const QString kDefaultDeviceName = QStringLiteral("Mix Two");

/// "<artist> - <title>" for the lines of the summary. A track without both
/// names gets its file name.
QString trackLabel(const Track& track) {
    const QString artist = track.getArtist().trimmed();
    const QString title = track.getTitle().trimmed();
    if (artist.isEmpty() && title.isEmpty()) {
        return track.getFileInfo().fileName();
    }
    if (artist.isEmpty()) {
        return title;
    }
    if (title.isEmpty()) {
        return artist;
    }
    return artist + QStringLiteral(" - ") + title;
}

QString messageOrDefault(const QString& message) {
    if (!message.isEmpty()) {
        return message;
    }
    return QCoreApplication::translate("DeviceLibraryPlus",
            "Mix Two cannot use the library on the stick.");
}

// AI-generated (Claude Code). Start of AI-generated text.
// Resolve names before Device Library Plus can create its own folders.
QString existingPathOrDefault(const QString& folder, const QString& name) {
    const QString existing = rekordbox::dlpFindPathNoCase(folder, name);
    return existing.isEmpty() ? QDir(folder).filePath(name) : existing;
}
// End of AI-generated text.

} // namespace

DeviceLibraryPlusExportJob::DeviceLibraryPlusExportJob(
        QObject* parent,
        TrackCollectionManager* pTrackCollectionManager,
        const DeviceLibraryPlusExportRequest& request,
        LegacyWriter legacyWriter)
        : QThread{parent},
          m_request(request),
          m_legacyWriter(std::move(legacyWriter)),
          m_pTrackCollectionManager(pTrackCollectionManager) {
    qRegisterMetaType<mixxx::DeviceLibraryPlusExportSummary>();
    // Must be collocated with the TrackCollectionManager.
    if (parent != nullptr) {
        DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(m_pTrackCollectionManager);
    } else {
        DEBUG_ASSERT(m_pTrackCollectionManager);
        moveToThread(m_pTrackCollectionManager->thread());
    }
}

DeviceLibraryPlusExportJob::~DeviceLibraryPlusExportJob() = default;

void DeviceLibraryPlusExportJob::slotCancel() {
    m_cancellationRequested = 1;
}

// AI-generated (Claude Code). Start of AI-generated text.
namespace {

/// Reads and decodes the waveform and loads the cover of a track that the
/// main thread loaded. Runs in the worker thread: it uses no database, and
/// only the getters of the track.
DlpExportTrack loadTrackData(
        TrackPointer pTrack, const QList<AnalysisDao::AnalysisInfo>& waveformFiles) {
    DEBUG_ASSERT(QThread::currentThread() != QCoreApplication::instance()->thread());
    DlpExportTrack item;
    item.pTrack = std::move(pTrack);

    // The first waveform file that reads well, as getAnalysesForTrackByType()
    // leaves out a corrupt one. A track without one stays without; the
    // exporter skips it.
    for (AnalysisDao::AnalysisInfo file : waveformFiles) {
        std::optional<QByteArray> data =
                AnalysisDao::loadAnalysisData(file.dataPath, file.dataChecksum);
        if (!data) {
            continue;
        }
        file.data = std::move(*data);
        item.pWaveform = ConstWaveformPointer(WaveformFactory::loadWaveformFromAnalysis(file));
        break;
    }

    // The cover image and its hash. The copy of the cover info gets a digest
    // when the library has none; the track does not change.
    CoverInfo coverInfo = item.pTrack->getCoverInfoWithLocation();
    if (coverInfo.hasImage()) {
        const CoverInfo::LoadedImage loaded = coverInfo.loadImage(item.pTrack);
        if (loaded.result == CoverInfo::LoadedImage::Result::Ok && !loaded.image.isNull()) {
            if (!coverInfo.hasCacheKey()) {
                coverInfo.setImageDigest(loaded.image);
            }
            item.cover = loaded.image;
            item.coverHash = coverInfo.cacheKey();
        }
    }
    return item;
}

/// A track that a prepare task made ready for the commit.
struct PreparedItem {
    DlpExportTrack item;
    DlpPreparedTrack prepared;
};

/// The prepare task of a track: the waveform and the cover, then the CPU
/// work of the exporter. It uses no database and writes nothing.
PreparedItem prepareItem(const TrackPointer& pTrack,
        const QList<AnalysisDao::AnalysisInfo>& waveformFiles,
        const DlpTrackPlan& plan,
        const QAtomicInteger<int>* pCancel) {
    PreparedItem result;
    if (pCancel->loadAcquire() != 0) {
        result.item.pTrack = pTrack;
        result.prepared.cancelled = true;
        return result;
    }
    result.item = loadTrackData(pTrack, waveformFiles);
    result.prepared = DeviceLibraryPlusExporter::prepareTrack(result.item, plan, pCancel);
    return result;
}

} // namespace

void DeviceLibraryPlusExportJob::setTrackLoadGroupSize(int groupSize) {
    m_trackLoadGroupSize = std::max(1, groupSize);
}

void DeviceLibraryPlusExportJob::setTrackLoadTimeLimit(int microseconds) {
    m_trackLoadTimeLimitUs = std::max(0, microseconds);
}

void DeviceLibraryPlusExportJob::setPrepareThreads(int threadCount, int tracksAhead) {
    m_prepareThreadCount = std::max(0, threadCount);
    m_tracksAhead = std::max(1, tracksAhead);
}

int DeviceLibraryPlusExportJob::defaultPrepareThreadCount() {
    return std::clamp(QThread::idealThreadCount() / 2, 1, 3);
}
// End of AI-generated text.

// AI-generated (Hermes implementer subagent). Start of AI-generated text.
void DeviceLibraryPlusExportJob::setDiskPathObserver(
        std::function<void(const QString&)> observer) {
    m_diskPathObserver = std::move(observer);
}
// End of AI-generated text.

bool DeviceLibraryPlusExportJob::callInMainThread(const char* slotName, int index) {
    // The object lives in the main thread, so the call waits for it. Called
    // from the thread of the object, the call would wait for itself.
    DEBUG_ASSERT(QThread::currentThread() != thread());
    bool invoked;
    if (index < 0) {
        invoked = QMetaObject::invokeMethod(this, slotName, Qt::BlockingQueuedConnection);
    } else {
        invoked = QMetaObject::invokeMethod(
                this, slotName, Qt::BlockingQueuedConnection, Q_ARG(int, index));
    }
    DEBUG_ASSERT(invoked);
    if (!invoked) {
        qWarning() << "Device Library Plus export: cannot call the slot" << slotName;
    }
    return invoked;
}

void DeviceLibraryPlusExportJob::loadIds() {
    DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(m_pTrackCollectionManager);

    m_trackEntries.clear();
    m_crateIds.clear();
    m_playlistIdsAndNames.clear();
    m_hotCueBankLists.clear();
    m_myTags = rekordbox::DlpExportMyTags();
    m_loadError.clear();

    TrackCollection* pCollection = m_pTrackCollectionManager->internalCollection();

    // The data of all tracks in one query: the location, and the artist and
    // album that the exporter needs for the place of the file on the stick.
    struct Details {
        TrackEntry entry;
        bool isHidden = false;
    };
    QHash<TrackId, Details> detailsById;
    QList<TrackId> orderedIds;
    QSqlQuery query(pCollection->database());
    query.prepare(QStringLiteral(
            "SELECT library.id, track_locations.location, library.artist, "
            "library.album, library.mixxx_deleted "
            "FROM library INNER JOIN track_locations "
            "ON library.location=track_locations.id "
            "ORDER BY library.id"));
    if (!query.exec()) {
        LOG_FAILED_QUERY(query) << "could not get the tracks of the library";
        m_loadError = QCoreApplication::translate(
                "DeviceLibraryPlus", "Mix Two cannot read the library.");
        return;
    }
    while (query.next()) {
        const TrackId trackId(query.value(0));
        if (!trackId.isValid()) {
            continue;
        }
        Details details;
        details.entry = TrackEntry{trackId,
                query.value(1).toString(),
                query.value(2).toString(),
                query.value(3).toString()};
        details.isHidden = query.value(4).toBool();
        detailsById.insert(trackId, details);
        orderedIds.append(trackId);
    }

    QSet<TrackId> knownTrackIds;
    const auto addTrack = [&](TrackId trackId) {
        if (!trackId.isValid() || knownTrackIds.contains(trackId)) {
            return;
        }
        knownTrackIds.insert(trackId);
        // A track that is not in the library stays in the list without data;
        // the job lists it as skipped.
        const auto it = detailsById.constFind(trackId);
        m_trackEntries.append(it != detailsById.constEnd() ? it->entry
                                                           : TrackEntry{trackId, {}, {}, {}});
    };

    if (m_request.crateIds.isEmpty() && m_request.playlistIds.isEmpty() &&
            !m_request.trackIds.isEmpty()) {
        // AI-generated (Claude Code). Start of AI-generated text.
        // The tracks of the request only, with no crate and no playlist. A
        // hidden track is exported too: the user chose it. The order of the
        // library keeps the export the same for the same tracks.
        // End of AI-generated text.
        for (const TrackId& trackId : std::as_const(orderedIds)) {
            if (m_request.trackIds.contains(trackId.toVariant().toInt())) {
                addTrack(trackId);
            }
        }
    } else if (m_request.crateIds.isEmpty() && m_request.playlistIds.isEmpty()) {
        // The whole library: the tracks that are not hidden, the crates that
        // contain them, and all playlists (as the Engine DJ export does).
        for (const TrackId& trackId : std::as_const(orderedIds)) {
            if (!detailsById.value(trackId).isHidden) {
                addTrack(trackId);
            }
        }
        QList<TrackId> trackIds;
        trackIds.reserve(m_trackEntries.size());
        for (const TrackEntry& entry : std::as_const(m_trackEntries)) {
            trackIds.append(entry.id);
        }
        const QSet<CrateId> crateIdsOfTracks =
                pCollection->crates().collectCrateIdsOfTracks(trackIds);
        m_crateIds = QList<CrateId>(crateIdsOfTracks.begin(), crateIdsOfTracks.end());
        m_playlistIdsAndNames =
                pCollection->getPlaylistDAO().getPlaylists(PlaylistDAO::PLHT_NOT_HIDDEN);
    } else {
        // The crates and playlists of the request, and their tracks.
        m_crateIds = QList<CrateId>(m_request.crateIds.begin(), m_request.crateIds.end());
        for (const auto& idAndName :
                pCollection->getPlaylistDAO().getPlaylists(PlaylistDAO::PLHT_NOT_HIDDEN)) {
            if (m_request.playlistIds.contains(idAndName.first)) {
                m_playlistIdsAndNames.append(idAndName);
            }
        }
        std::sort(m_crateIds.begin(), m_crateIds.end());
        for (const CrateId& crateId : std::as_const(m_crateIds)) {
            auto result = pCollection->crates().selectCrateTracksSorted(crateId);
            while (result.next()) {
                addTrack(result.trackId());
            }
        }
        for (const auto& idAndName : std::as_const(m_playlistIdsAndNames)) {
            const QList<TrackId> trackIds =
                    pCollection->getPlaylistDAO().getTrackIdsInPlaylistOrder(idAndName.first);
            for (const TrackId& trackId : trackIds) {
                addTrack(trackId);
            }
        }
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // Every hot cue bank list goes with an export of lists or of the whole
    // library (not with "Export Track"). The tracks of the banks join the
    // export as the tracks of a playlist; a bank of a track that is not in
    // the library, or that is hidden, is left out.
    if (!(m_request.crateIds.isEmpty() && m_request.playlistIds.isEmpty() &&
                !m_request.trackIds.isEmpty())) {
        HotCueBankDao bankDao;
        bankDao.initialize(pCollection->database());
        const std::function<QList<rekordbox::DlpExportHotCueBankList>(int)> listsIn =
                [&](int parentId) {
                    QList<rekordbox::DlpExportHotCueBankList> result;
                    const QList<HotCueBankList> lists = bankDao.children(parentId);
                    for (const HotCueBankList& list : lists) {
                        rekordbox::DlpExportHotCueBankList item;
                        item.name = list.name;
                        item.isFolder = list.isFolder;
                        if (!list.image.isEmpty()) {
                            item.image = QImage::fromData(list.image);
                        }
                        if (list.isFolder) {
                            item.children = listsIn(list.id);
                        }
                        for (const HotCueBank& bank : list.banks) {
                            const auto it = detailsById.constFind(bank.trackId);
                            if (it == detailsById.constEnd() || it->isHidden) {
                                continue;
                            }
                            addTrack(bank.trackId);
                            item.banks.append(rekordbox::DlpExportHotCueBank{
                                    bank.slot, bank.trackId, bank.hotCueIndex});
                        }
                        result.append(std::move(item));
                    }
                    return result;
                };
        m_hotCueBankLists = listsIn(HotCueBankDao::kTopLevel);
    }
    // End of AI-generated text.
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    // The tag levels and the tags of every track of the export, for the My
    // Tag tables of the stick.
    {
        QList<TrackId> exportedIds;
        exportedIds.reserve(m_trackEntries.size());
        for (const TrackEntry& entry : std::as_const(m_trackEntries)) {
            exportedIds.append(entry.id);
        }
        m_myTags = mixxx::myTagsForExport(pCollection->getTagDao(), exportedIds);
    }
    // End of AI-generated text.
    std::sort(m_crateIds.begin(), m_crateIds.end());
    qDebug() << "Device Library Plus export: identified" << m_trackEntries.size()
             << "tracks," << m_crateIds.size() << "crates and"
             << m_playlistIdsAndNames.size() << "playlists";
}

// AI-generated (Claude Code). Start of AI-generated text.
void DeviceLibraryPlusExportJob::loadTracks(int first) {
    DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(m_pTrackCollectionManager);

    // Only the database work: the track and the list of its waveform files.
    // The worker reads the files (loadTrackData()). The group ends after the
    // time limit, so the main thread is not blocked for long: run() asks for
    // the next tracks in a new call.
    QElapsedTimer clock;
    clock.start();
    m_loadedTracks.clear();
    ++m_trackLoadCallCount;
    DEBUG_ASSERT(first >= 0 && first < m_trackEntries.size());
    const int end = std::min(first + m_trackLoadGroupSize,
            static_cast<int>(m_trackEntries.size()));
    auto& analysisDao = m_pTrackCollectionManager->internalCollection()->getAnalysisDAO();
    for (int index = first; index < end; ++index) {
        const TrackId trackId = m_trackEntries.at(index).id;
        LoadedTrack loaded;
        loaded.pTrack = m_pTrackCollectionManager->getTrackById(trackId);
        if (loaded.pTrack) {
            loaded.waveformFiles = analysisDao.getAnalysisFilesForTrackByType(
                    trackId, AnalysisDao::TYPE_WAVEFORM);
        }
        m_loadedTracks.append(std::move(loaded));
        if (m_trackLoadTimeLimitUs > 0 &&
                clock.nsecsElapsed() >= m_trackLoadTimeLimitUs * 1000LL) {
            break;
        }
    }
}
// End of AI-generated text.

void DeviceLibraryPlusExportJob::loadCrate(int index) {
    DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(m_pTrackCollectionManager);

    m_loadedList = DlpExportPlaylist();
    DEBUG_ASSERT(index >= 0 && index < m_crateIds.size());
    const CrateId crateId = m_crateIds.at(index);
    TrackCollection* pCollection = m_pTrackCollectionManager->internalCollection();
    Crate crate;
    if (!pCollection->crates().readCrateById(crateId, &crate)) {
        // The crate is gone: no name, and the job skips the list.
        return;
    }
    m_loadedList.name = crate.getName();
    auto result = pCollection->crates().selectCrateTracksSorted(crateId);
    while (result.next()) {
        m_loadedList.trackIds.append(result.trackId());
    }
}

void DeviceLibraryPlusExportJob::loadPlaylist(int index) {
    DEBUG_ASSERT_QOBJECT_THREAD_AFFINITY(m_pTrackCollectionManager);

    m_loadedList = DlpExportPlaylist();
    DEBUG_ASSERT(index >= 0 && index < m_playlistIdsAndNames.size());
    const auto& idAndName = m_playlistIdsAndNames.at(index);
    m_loadedList.name = idAndName.second;
    m_loadedList.trackIds = m_pTrackCollectionManager->internalCollection()
                                    ->getPlaylistDAO()
                                    .getTrackIdsInPlaylistOrder(idAndName.first);
}

void DeviceLibraryPlusExportJob::run() {
    // From here on this runs in the worker thread. The Mix Two library is used
    // only through callInMainThread().
    const QDateTime now = QDateTime::currentDateTime();

    // Old working copies are on the computer, not on the stick.
    rekordbox::dlpRemoveOldWorkingCopies(now.addDays(-1));

    // Important 5: no call into the main thread after a cancel. Quitting Mix
    // Two cancels the job and can destroy the library soon after.
    if (isCancelled()) {
        qInfo() << "Device Library Plus export: cancelled";
        return;
    }
    if (!callInMainThread("loadIds")) {
        // Nothing is written before this point.
        emit failed(QCoreApplication::translate("DeviceLibraryPlus",
                "Mix Two cannot read its library. The stick did not change."));
        return;
    }
    if (!m_loadError.isEmpty()) {
        emit failed(m_loadError);
        return;
    }
    const int trackCount = static_cast<int>(m_trackEntries.size());
    const int crateCount = static_cast<int>(m_crateIds.size());
    const int playlistCount = static_cast<int>(m_playlistIdsAndNames.size());
    // AI-generated (Claude Code). Start of AI-generated text.
    // One count for each track, playlist and crate, and one each for the
    // checks, the opening of the library and the writing of each format.
    // End of AI-generated text.
    emit jobMaximum(trackCount + crateCount + playlistCount + 3 +
            (m_request.writeLegacyLibrary ? 1 : 0));
    int progress = 0;
    emit jobProgress(progress);
    if (isCancelled()) {
        return;
    }

    // The checks of the stick.
    const DlpStickInfo stick = rekordbox::dlpStickInfo(m_request.stickRoot);
    if (!stick.isReady || stick.isReadOnly) {
        emit failed(rekordbox::dlpMessageCannotWrite());
        return;
    }

    // The library on the stick. The database and the exporter live only in
    // this function, and so only in this thread. The exporter is declared after
    // the database and so it is destroyed first. Neither writes to the stick
    // before finish().
    QString error;
    const QString deviceName = m_request.deviceName.trimmed().isEmpty()
            ? kDefaultDeviceName
            : m_request.deviceName.trimmed();
    std::unique_ptr<DeviceLibraryPlusDb> pDb;
    if (stick.hasPlusLibrary) {
        pDb = DeviceLibraryPlusDb::open(m_request.stickRoot, &error);
    } else {
        pDb = DeviceLibraryPlusDb::create(
                m_request.stickRoot, deviceName, m_request.masterDbId, &error);
    }
    if (!pDb) {
        qWarning() << "Device Library Plus export: cannot open the library:" << error;
        emit failed(messageOrDefault(error));
        return;
    }
    DeviceLibraryPlusExporter::Options options;
    options.stickRoot = m_request.stickRoot;
    options.masterDbId = m_request.masterDbId;
    if (stick.fileSystem == rekordbox::DlpFileSystem::Fat32) {
        options.maxFileSize = rekordbox::kFat32MaxFileSize;
    }
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    options.diskPathObserver = m_diskPathObserver;
    // End of AI-generated text.
    DeviceLibraryPlusExporter exporter(pDb.get(), options);
    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    // On each return: the folders that the export made and left empty go
    // (a failed copy leaves them; a failed export says that the stick did
    // not change).
    struct RemoveEmptyMadeFolders {
        DeviceLibraryPlusExporter* pExporter;
        ~RemoveEmptyMadeFolders() {
            const int removed = pExporter->removeEmptyMadeFolders();
            if (removed > 0) {
                qInfo() << "Device Library Plus export: removed" << removed << "empty folders";
            }
        }
    } removeEmptyMadeFolders{&exporter};
    // End of AI-generated text.
    if (!exporter.prepare(&error)) {
        emit failed(messageOrDefault(error));
        return;
    }

    // The free space (Ruling R12): the exporter says which files it copies. A
    // file that an earlier export copied is not counted.
    QList<DlpCopyCandidate> candidates;
    candidates.reserve(trackCount);
    for (const TrackEntry& entry : std::as_const(m_trackEntries)) {
        candidates.append(DlpCopyCandidate{entry.id, entry.location, entry.artist, entry.album});
    }
    const qint64 bytesNeeded =
            rekordbox::dlpBytesNeeded(exporter.bytesToCopy(candidates), trackCount);
    const qint64 bytesFree = rekordbox::dlpStickInfo(m_request.stickRoot).bytesFree;
    if (bytesFree < bytesNeeded) {
        const qint64 missing = bytesNeeded - bytesFree;
        emit failed(rekordbox::dlpMessageNotEnoughSpace(
                (missing + kBytesPerMegabyte - 1) / kBytesPerMegabyte));
        return;
    }
    emit jobProgress(++progress);
    if (isCancelled()) {
        return;
    }

    // The backup of the library on the stick, before anything is written there.
    if (stick.hasPlusLibrary) {
        // The message of the function is complete.
        if (rekordbox::dlpBackupLibrary(m_request.stickRoot,
                    m_request.backupBaseDir,
                    deviceName,
                    now,
                    &error)
                        .isEmpty()) {
            emit failed(messageOrDefault(error));
            return;
        }
    }
    // Ruling R16: after the checks and the backup, the files that an export
    // that did not finish can leave go to the computer. They are never
    // deleted: the names can also be files of the DJ.
    rekordbox::dlpMoveLeftoverFiles(m_request.stickRoot, m_request.backupBaseDir, deviceName, now);
    emit jobProgress(++progress);

    // The message when Qt cannot call a loading slot after the export began.
    const QString loadFailedMessage = QCoreApplication::translate("DeviceLibraryPlus",
            "Mix Two cannot read its library. The export stopped.");

    // The tracks.
    DeviceLibraryPlusExportSummary summary;
    // AI-generated (Claude Code). Start of AI-generated text.
    // The pipeline: plan in the order of the tracks, prepare in the pool,
    // commit in the order of the tracks. The pool is private: the cover and
    // analysis work of the app use the global pool.
    const int prepareThreadCount =
            m_prepareThreadCount < 0 ? defaultPrepareThreadCount() : m_prepareThreadCount;
    std::unique_ptr<QThreadPool> pPool;
    if (prepareThreadCount > 0) {
        pPool = std::make_unique<QThreadPool>();
        pPool->setMaxThreadCount(prepareThreadCount);
    }
    /// A planned track that is not yet committed.
    struct PendingTrack {
        bool hasTrack = false;
        /// The dlpPathKey() of the planned stick path, or empty.
        QString pathKey;
        QFuture<PreparedItem> future;
        std::optional<PreparedItem> ready;
    };
    std::deque<PendingTrack> pending;
    /// Waits for every prepare task on each return: a task must not run
    /// after the job. The tasks see the cancel flag and end soon.
    struct WaitForPrepareTasks {
        std::deque<PendingTrack>* pPending;
        ~WaitForPrepareTasks() {
            for (PendingTrack& track : *pPending) {
                track.future.waitForFinished();
            }
        }
    } waitForPrepareTasks{&pending};
    QSet<QString> pendingPathKeys;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The hash of the ANLZ files of each committed track, by its row ID.
    QHash<qint64, QByteArray> anlzHashes;
    // End of AI-generated text.
    QList<LoadedTrack> group;
    int groupNext = 0;
    int nextToPlan = 0;
    for (int i = 0; i < trackCount; ++i) {
        // Plan and start the preparation of the next tracks.
        while (nextToPlan < trackCount && static_cast<int>(pending.size()) < m_tracksAhead) {
            if (isCancelled()) {
                qInfo() << "Device Library Plus export: cancelled";
                return;
            }
            // The main thread loads the next group of tracks in one call.
            if (groupNext >= group.size()) {
                if (!callInMainThread("loadTracks", nextToPlan)) {
                    emit failed(loadFailedMessage);
                    return;
                }
                group = std::move(m_loadedTracks);
                m_loadedTracks.clear();
                groupNext = 0;
                DEBUG_ASSERT(!group.isEmpty());
                if (isCancelled()) {
                    qInfo() << "Device Library Plus export: cancelled";
                    return;
                }
            }
            LoadedTrack loaded = std::move(group[groupNext]);
            group[groupNext] = LoadedTrack();
            ++groupNext;
            ++nextToPlan;
            PendingTrack track;
            if (loaded.pTrack) {
                track.hasTrack = true;
                DlpExportTrack planItem;
                planItem.pTrack = loaded.pTrack;
                const DlpTrackPlan plan = exporter.planTrack(planItem, pendingPathKeys);
                if (!plan.stickPath.isEmpty()) {
                    track.pathKey = rekordbox::dlpPathKey(plan.stickPath);
                    pendingPathKeys.insert(track.pathKey);
                }
                const QAtomicInteger<int>* pCancel = &m_cancellationRequested;
                auto task = [pTrack = std::move(loaded.pTrack),
                                    waveformFiles = std::move(loaded.waveformFiles),
                                    plan,
                                    pCancel]() {
                    return prepareItem(pTrack, waveformFiles, plan, pCancel);
                };
                if (pPool) {
                    track.future = QtConcurrent::run(pPool.get(), std::move(task));
                } else {
                    track.ready = task();
                }
            }
            pending.push_back(std::move(track));
        }

        // Commit the first planned track.
        DEBUG_ASSERT(!pending.empty());
        PendingTrack track = std::move(pending.front());
        pending.pop_front();
        PreparedItem prepared;
        if (track.ready) {
            prepared = std::move(*track.ready);
        } else if (track.hasTrack) {
            prepared = track.future.result();
        }
        // The future keeps a copy of the result: the track is released in
        // this thread.
        pendingPathKeys.remove(track.pathKey);
        track = PendingTrack();
        if (isCancelled()) {
            qInfo() << "Device Library Plus export: cancelled";
            return;
        }
        // End of AI-generated text.
        if (!prepared.item.pTrack) {
            summary.skipped.append(QStringLiteral("%1: %2")
                            .arg(m_trackEntries.at(i).location,
                                    QCoreApplication::translate("DeviceLibraryPlus",
                                            "The track is not in the Mix Two "
                                            "library.")));
        } else {
            // AI-generated (Claude Code). Start of AI-generated text.
            // The hash of the ANLZ files of the track, for the record of the
            // stick: the files on the stick have these bytes after the commit.
            const QByteArray anlzHash = prepared.prepared.anlzFiles
                    ? rekordbox::stickAnlzSetHash(*prepared.prepared.anlzFiles)
                    : QByteArray();
            const DlpTrackResult result =
                    exporter.commitTrack(prepared.item, std::move(prepared.prepared));
            const QString label = trackLabel(*prepared.item.pTrack);
            if (result.contentId && !anlzHash.isEmpty()) {
                anlzHashes.insert(*result.contentId, anlzHash);
            }
            // End of AI-generated text.
            if (result.contentId) {
                ++summary.tracksExported;
            } else {
                summary.skipped.append(QStringLiteral("%1: %2").arg(label, result.skipReason));
            }
            for (const QString& warning : result.warnings) {
                summary.warnings.append(QStringLiteral("%1: %2").arg(label, warning));
            }
        }
        // The track is released in this thread.
        prepared = PreparedItem();
        emit jobProgress(++progress);
    }

    // The crates and the playlists.
    QList<DlpExportPlaylist> crates;
    for (int i = 0; i < crateCount; ++i) {
        if (isCancelled()) {
            qInfo() << "Device Library Plus export: cancelled";
            return;
        }
        if (!callInMainThread("loadCrate", i)) {
            emit failed(loadFailedMessage);
            return;
        }
        DlpExportPlaylist list = std::move(m_loadedList);
        m_loadedList = DlpExportPlaylist();
        if (isCancelled()) {
            qInfo() << "Device Library Plus export: cancelled";
            return;
        }
        if (!list.name.isEmpty()) {
            crates.append(std::move(list));
        }
        emit jobProgress(++progress);
    }
    QList<DlpExportPlaylist> playlists;
    for (int i = 0; i < playlistCount; ++i) {
        if (isCancelled()) {
            qInfo() << "Device Library Plus export: cancelled";
            return;
        }
        if (!callInMainThread("loadPlaylist", i)) {
            emit failed(loadFailedMessage);
            return;
        }
        DlpExportPlaylist list = std::move(m_loadedList);
        m_loadedList = DlpExportPlaylist();
        if (isCancelled()) {
            qInfo() << "Device Library Plus export: cancelled";
            return;
        }
        if (!list.name.isEmpty()) {
            playlists.append(std::move(list));
        }
        emit jobProgress(++progress);
    }
    if (isCancelled()) {
        qInfo() << "Device Library Plus export: cancelled";
        return;
    }
    if (!exporter.exportPlaylists(playlists, crates, &error)) {
        emit failed(messageOrDefault(error));
        return;
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    if (!exporter.exportHotCueBankLists(m_hotCueBankLists, &error)) {
        emit failed(messageOrDefault(error));
        return;
    }
    // End of AI-generated text.
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    if (!exporter.exportMyTags(m_myTags, &error)) {
        emit failed(messageOrDefault(error));
        return;
    }
    // End of AI-generated text.

    // The last point to stop: finish() writes the library to the stick.
    if (isCancelled()) {
        qInfo() << "Device Library Plus export: cancelled";
        return;
    }
    // Ruling R20: the export had tracks, and none of them has a row on the
    // stick (also when Mix Two could not load them). The stick does not
    // change.
    if (trackCount > 0 && exporter.usableTrackCount() == 0) {
        emit failed(rekordbox::dlpMessageNoTrackExported());
        return;
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // The hashes of the exported tracks, with their path, their cue rows and
    // their My Tags in the library that finish() writes.
    QList<StickTrackState> stickTracks;
    if (!anlzHashes.isEmpty()) {
        const QHash<qint64, QByteArray> cueHashes = pDb->cueRowHashes();
        const QHash<qint64, QList<rekordbox::StickTag>> myTags = rekordbox::stickMyTagsOf(*pDb);
        const QList<rekordbox::DlpContentRef> rows = pDb->listContents();
        for (const rekordbox::DlpContentRef& row : rows) {
            const auto it = anlzHashes.constFind(row.id);
            if (it == anlzHashes.constEnd()) {
                continue;
            }
            StickTrackState state;
            state.stickPath = row.path;
            state.anlzHash = it.value();
            state.cueHash = rekordbox::stickCueHash(cueHashes, row.id);
            state.tagHash = rekordbox::stickTagHash(myTags.value(row.id));
            stickTracks.append(state);
        }
    }
    // The legacy library goes next to the Plus library. The track export can
    // have made a folder with other letter case since the library was opened.
    const QString legacyPath = existingPathOrDefault(
            QFileInfo(pDb->stickFilePath()).absolutePath(), QStringLiteral("export.pdb"));
    // Only files that this export replaced can be kept.
    const bool replacedFiles = exporter.replacedFileCount() > 0;
    // End of AI-generated text.
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    // The files that earlier exports kept stay while the Device Library on
    // the stick can use them.
    const bool keptFiles = exporter.keptFileCount() > 0;
    // End of AI-generated text.
    if (!exporter.finish(&error, [&] {
            emit jobProgress(++progress);
            bool legacyUsesOldFiles = false;
            if (m_request.writeLegacyLibrary) {
                summary.legacyLibraryError = rekordbox::writeLegacyLibraryFromDlp(*pDb,
                        m_request.stickRoot,
                        legacyPath,
                        m_legacyWriter,
                        &summary.legacyClampedTracks);
                emit jobProgress(++progress);
                legacyUsesOldFiles = !summary.legacyLibraryError.isEmpty();
            } else {
                legacyUsesOldFiles = QFileInfo(legacyPath).isFile();
            }
            summary.keptReplacedFiles = replacedFiles && legacyUsesOldFiles;
            return !((replacedFiles || keptFiles) && legacyUsesOldFiles);
        })) {
        emit failed(messageOrDefault(error));
        return;
    }
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    if (m_diskPathObserver) {
        m_diskPathObserver(pDb->stickFilePath());
        if (m_request.writeLegacyLibrary && summary.legacyLibraryError.isEmpty()) {
            m_diskPathObserver(legacyPath);
        }
    }
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    // The deck settings go to the stick after the library. A failure does
    // not undo the library; the result tells the DJ.
    if (m_request.deckSettings) {
        const QString pioneerDir =
                existingPathOrDefault(m_request.stickRoot, QStringLiteral("PIONEER"));
        // AI-generated (Hermes implementer subagent). Start of AI-generated text.
        if (m_diskPathObserver) {
            m_diskPathObserver(pioneerDir);
        }
        // End of AI-generated text.
        QString settingsError;
        if (!rekordbox::writeDeckSettingsFiles(
                    pioneerDir, *m_request.deckSettings, &settingsError)) {
            qWarning() << "Device Library Plus export: cannot write the deck settings:"
                       << settingsError;
            summary.deckSettingsError = settingsError;
        }
    }
    // End of AI-generated text.

    summary.playlistsExported = exporter.playlistCount();
    // AI-generated (Claude Code). Start of AI-generated text.
    summary.hotCueBankListsExported = exporter.hotCueBankListCount();
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    summary.bytesCopied = exporter.bytesCopied();
    summary.audioFilesCopied = exporter.audioFilesCopied();
    summary.anlzWritten = exporter.anlzWrittenCount();
    summary.anlzKept = exporter.anlzKeptCount();
    summary.stickTracks = stickTracks;
    summary.deviceName = pDb->deviceName();
    // End of AI-generated text.
    qInfo() << "Device Library Plus export completed:" << summary.tracksExported
            << "tracks," << summary.playlistsExported << "playlists," << summary.skipped.size()
            << "skipped;" << summary.audioFilesCopied << "audio files copied ("
            << summary.bytesCopied << "bytes)," << summary.anlzWritten << "ANLZ sets written,"
            << summary.anlzKept << "ANLZ sets kept";
    emit completed(summary);
}

// AI-generated (Claude Code). Start of AI-generated text.
QString deviceLibraryPlusCompletionText(const DeviceLibraryPlusExportSummary& summary) {
    QString text = QCoreApplication::translate("DeviceExporter",
            "%1 tracks and %2 playlists are on the stick. "
            "Eject the stick before you remove it.")
                           .arg(summary.tracksExported)
                           .arg(summary.playlistsExported);
    text += QLatin1Char('\n') +
            QCoreApplication::translate("DeviceExporter",
                    "Mix Two copied %1 audio files (%2 MB) and wrote new analysis "
                    "files for %3 tracks.")
                    .arg(summary.audioFilesCopied)
                    .arg(static_cast<double>(summary.bytesCopied) / (1024.0 * 1024.0), 0, 'f', 1)
                    .arg(summary.anlzWritten);
    if (!summary.legacyLibraryError.isEmpty()) {
        text += QStringLiteral("\n\n") +
                QCoreApplication::translate("DeviceExporter",
                        "Mix Two did not write the Device Library. Reason: %1")
                        .arg(summary.legacyLibraryError);
    }
    if (!summary.deckSettingsError.isEmpty()) {
        text += QStringLiteral("\n\n") +
                QCoreApplication::translate("DeviceExporter",
                        "Mix Two did not write the deck settings. Reason: %1")
                        .arg(summary.deckSettingsError);
    }
    if (summary.keptReplacedFiles) {
        text += QStringLiteral("\n\n") +
                QCoreApplication::translate(
                        "DeviceExporter", "Mix Two keeps the replaced files on the stick.");
    }
    if (summary.legacyLibraryError.isEmpty() && summary.legacyClampedTracks > 0) {
        text += QStringLiteral("\n\n") +
                QCoreApplication::translate("DeviceExporter",
                        "Mix Two adjusts values for %n tracks to fit the Device Library.",
                        nullptr,
                        summary.legacyClampedTracks);
    }
    if (!summary.skipped.isEmpty()) {
        text += QStringLiteral("\n\n") +
                QCoreApplication::translate("DeviceExporter",
                        "Mix Two did not export %n tracks.",
                        nullptr,
                        static_cast<int>(summary.skipped.size()));
    }
    return text;
}
// End of AI-generated text.

} // namespace mixxx
