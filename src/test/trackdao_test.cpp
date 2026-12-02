#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <QTemporaryDir>

#include "library/library_prefs.h"
// AI-generated (Claude Code). Start of AI-generated text.
#include <QSqlQuery>
#include <mpegfile.h>
#include <textidentificationframe.h>

#include "sources/metadatasourcetaglib.h"
#include "sources/soundsourceproxy.h"
#include "test/mixxxtest.h"
// End of AI-generated text.
#include "test/bitdepthtestfiles.h"
#include "test/librarytest.h"
#include "track/globaltrackcache.h"
#include "track/track.h"

using ::testing::UnorderedElementsAre;

class TrackDAOTest : public LibraryTest {
};


TEST_F(TrackDAOTest, detectMovedTracks) {
    TrackDAO& trackDAO = internalCollection()->getTrackDAO();

    QString filename = QStringLiteral("file.mp3");

    mixxx::FileInfo oldFile(QDir(QDir::tempPath() + QStringLiteral("/old/dir1")), filename);
    mixxx::FileInfo newFile(QDir(QDir::tempPath() + QStringLiteral("/new/dir1")), filename);
    mixxx::FileInfo otherFile(QDir(QDir::tempPath() + QStringLiteral("/new")), filename);

    TrackPointer pOldTrack = Track::newTemporary(mixxx::FileAccess(oldFile));
    TrackPointer pNewTrack = Track::newTemporary(mixxx::FileAccess(newFile));
    TrackPointer pOtherTrack = Track::newTemporary(mixxx::FileAccess(otherFile));

    // Arbitrary duration
    pOldTrack->setDuration(135);
    pNewTrack->setDuration(135.7);
    pOtherTrack->setDuration(135.7);

    TrackId oldId = internalCollection()->addTrack(pOldTrack, false);
    TrackId newId = internalCollection()->addTrack(pNewTrack, false);
    internalCollection()->addTrack(pOtherTrack, false);

    // Mark as missing
    QSqlQuery query(dbConnection());
    query.prepare("UPDATE track_locations SET fs_deleted=1 WHERE location=:location");
    query.bindValue(":location", oldFile.location());
    query.exec();

    QList<RelocatedTrack> relocatedTracks;
    QStringList addedTracks(newFile.location());
    bool cancel = false;
    trackDAO.detectMovedTracks(&relocatedTracks, addedTracks, &cancel);

    QSet<TrackId> updatedTrackIds;
    QSet<TrackId> removedTrackIds;
    for (const auto& relocatedTrack : std::as_const(relocatedTracks)) {
        updatedTrackIds.insert(relocatedTrack.updatedTrackRef().getId());
        removedTrackIds.insert(relocatedTrack.deletedTrackId());
    }

    EXPECT_THAT(updatedTrackIds, UnorderedElementsAre(oldId));
    EXPECT_THAT(removedTrackIds, UnorderedElementsAre(newId));

    QSet<QString> trackLocations = trackDAO.getAllTrackLocations();
    EXPECT_THAT(trackLocations, UnorderedElementsAre(newFile.location(), otherFile.location()));
}

// Regression test for the bug where a BPM-locked track without a beatgrid
// loses its lock when reloaded from the database.
// https://github.com/mixxxdj/mixxx/issues/15196
TEST_F(TrackDAOTest, bpmLockPreservedForTrackWithoutBeats) {
    const mixxx::FileInfo fileInfo(
            QDir(QDir::tempPath()), QStringLiteral("bpmlocked-no-beats.mp3"));
    TrackPointer pTrack = Track::newTemporary(mixxx::FileAccess(fileInfo));
    pTrack->setDuration(135);
    // Lock the BPM although the track has no beatgrid at all.
    pTrack->setBpmLocked(true);
    ASSERT_FALSE(pTrack->getBeats());
    ASSERT_TRUE(pTrack->isBpmLocked());

    const TrackId trackId = internalCollection()->addTrack(pTrack, false);
    ASSERT_TRUE(trackId.isValid());

    // Dropping the last reference evicts the track from the cache
    // synchronously (eviction runs as a direct call on this thread), so the
    // lookup below reloads it from the database instead of returning the
    // cached in-memory object whose lock flag was never lost.
    pTrack.reset();
    ASSERT_TRUE(GlobalTrackCacheLocker().isEmpty());

    const TrackPointer pReloaded = internalCollection()->getTrackById(trackId);
    ASSERT_TRUE(pReloaded);
    EXPECT_FALSE(pReloaded->getBeats());
    EXPECT_TRUE(pReloaded->isBpmLocked());
}

TEST_F(TrackDAOTest, markTrackLocationsAsVerifiedRecoversPresentFilesOnly) {
    // Regression cover for both directions of mixxxdj/mixxx#13533:
    //   1. A track erroneously flagged fs_deleted=1 must be revived when the
    //      file is still present in an unchanged-hash directory (the original
    //      bug).
    //   2. A track legitimately flagged fs_deleted=1 because the file was
    //      removed before the saved directory hash was last updated must NOT
    //      be revived on a subsequent unchanged-hash rescan.
    //
    // markTrackLocationsAsVerified is the cleanup-phase entry point that the
    // scanner uses for every verified location, including those collected
    // from unchanged-hash directories. It should clear fs_deleted /
    // needs_verification for exactly the locations passed in, and leave
    // unrelated rows untouched.
    TrackDAO& trackDAO = internalCollection()->getTrackDAO();

    QDir dir(QDir::tempPath() + QStringLiteral("/verified_dir"));
    mixxx::FileInfo presentFile(dir, QStringLiteral("present.mp3"));
    mixxx::FileInfo deletedFile(dir, QStringLiteral("deleted.mp3"));

    TrackPointer pPresent = Track::newTemporary(mixxx::FileAccess(presentFile));
    TrackPointer pDeleted = Track::newTemporary(mixxx::FileAccess(deletedFile));
    pPresent->setDuration(180);
    pDeleted->setDuration(180);

    TrackId presentId = internalCollection()->addTrack(pPresent, false);
    TrackId deletedId = internalCollection()->addTrack(pDeleted, false);
    ASSERT_TRUE(presentId.isValid());
    ASSERT_TRUE(deletedId.isValid());

    // Both rows simulate the post-`invalidateTrackLocationsInLibrary` state at
    // the start of a scan. The "deleted" row additionally carries the
    // fs_deleted=1 that the previous scan's verifyRemainingTracks set when
    // the file disappeared from disk between scans.
    QSqlQuery setQuery(dbConnection());
    setQuery.prepare(
            "UPDATE track_locations "
            "SET fs_deleted=:fs_deleted, needs_verification=1 "
            "WHERE location=:location");
    setQuery.bindValue(":fs_deleted", 1);
    setQuery.bindValue(":location", presentFile.location());
    ASSERT_TRUE(setQuery.exec());
    setQuery.bindValue(":fs_deleted", 1);
    setQuery.bindValue(":location", deletedFile.location());
    ASSERT_TRUE(setQuery.exec());

    // The recursive scanner only feeds locations whose file is currently
    // present in the directory into markTrackLocationsAsVerified. Simulate
    // that for a delete-then-rescan: only `presentFile` is in the list.
    trackDAO.markTrackLocationsAsVerified(QStringList{presentFile.location()});

    QSqlQuery readQuery(dbConnection());
    readQuery.prepare(
            "SELECT fs_deleted, needs_verification FROM track_locations "
            "WHERE location=:location");

    readQuery.bindValue(":location", presentFile.location());
    ASSERT_TRUE(readQuery.exec());
    ASSERT_TRUE(readQuery.next());
    EXPECT_EQ(0, readQuery.value(0).toInt())
            << "fs_deleted should be cleared for a still-present file";
    EXPECT_EQ(0, readQuery.value(1).toInt())
            << "needs_verification should be cleared for a still-present file";

    readQuery.bindValue(":location", deletedFile.location());
    ASSERT_TRUE(readQuery.exec());
    ASSERT_TRUE(readQuery.next());
    EXPECT_EQ(1, readQuery.value(0).toInt())
            << "fs_deleted must be preserved for a file no longer in the directory";
    EXPECT_EQ(1, readQuery.value(1).toInt())
            << "needs_verification must remain set so verifyRemainingTracks can confirm deletion";
}

// AI-generated (Claude Code). Start of AI-generated text.
namespace {

int countPlayedTracks(const QSqlDatabase& db) {
    QSqlQuery query(db);
    EXPECT_TRUE(query.exec(QStringLiteral("SELECT COUNT(*) FROM library WHERE played>0")));
    return query.next() ? query.value(0).toInt() : -1;
}

} // namespace

TEST_F(TrackDAOTest, clearPlayedClearsAllPlayedMarks) {
    TrackPointer pTrack = getOrAddTrackByLocation(
            getTestDir().filePath(QStringLiteral("id3-test-data/artist.mp3")));
    ASSERT_TRUE(pTrack);
    QSqlQuery update(dbConnection());
    ASSERT_TRUE(update.exec(QStringLiteral("UPDATE library SET played=1")));
    ASSERT_EQ(1, countPlayedTracks(dbConnection()));

    EXPECT_TRUE(internalCollection()->getTrackDAO().clearPlayed());
    EXPECT_EQ(0, countPlayedTracks(dbConnection()));
}

TEST_F(TrackDAOTest, finishClearsPlayedByDefault) {
    TrackPointer pTrack = getOrAddTrackByLocation(
            getTestDir().filePath(QStringLiteral("id3-test-data/artist.mp3")));
    ASSERT_TRUE(pTrack);
    QSqlQuery update(dbConnection());
    ASSERT_TRUE(update.exec(QStringLiteral("UPDATE library SET played=1")));

    internalCollection()->getTrackDAO().finish();
    EXPECT_EQ(0, countPlayedTracks(dbConnection()));
}

TEST_F(TrackDAOTest, finishKeepsPlayedWhenResetOnExitIsOff) {
    config()->setValue(mixxx::library::prefs::kResetPlayedOnExitConfigKey, false);
    TrackPointer pTrack = getOrAddTrackByLocation(
            getTestDir().filePath(QStringLiteral("id3-test-data/artist.mp3")));
    ASSERT_TRUE(pTrack);
    QSqlQuery update(dbConnection());
    ASSERT_TRUE(update.exec(QStringLiteral("UPDATE library SET played=1")));

    internalCollection()->getTrackDAO().finish();
    EXPECT_EQ(1, countPlayedTracks(dbConnection()));
}
TEST_F(TrackDAOTest, clearPlayedClearsCachedTrackAndKeepsPlayCount) {
    TrackPointer pTrack = getOrAddTrackByLocation(
            getTestDir().filePath(QStringLiteral("id3-test-data/artist.mp3")));
    ASSERT_TRUE(pTrack);
    pTrack->setPlayCounter(PlayCounter(3));
    pTrack->updatePlayedStatusKeepPlayCount(true);
    ASSERT_TRUE(pTrack->getPlayCounter().isPlayed());
    trackCollectionManager()->saveTrack(pTrack);
    ASSERT_EQ(1, countPlayedTracks(dbConnection()));

    EXPECT_TRUE(internalCollection()->getTrackDAO().clearPlayed());

    // The track object, the database and the play count.
    EXPECT_FALSE(pTrack->getPlayCounter().isPlayed());
    EXPECT_EQ(0, countPlayedTracks(dbConnection()));
    EXPECT_EQ(3, pTrack->getPlayCounter().getTimesPlayed());

    // A later save of the track does not bring the mark back.
    pTrack->setComment(QStringLiteral("changed after reset"));
    trackCollectionManager()->saveTrack(pTrack);
    EXPECT_EQ(0, countPlayedTracks(dbConnection()));
    EXPECT_EQ(3, pTrack->getPlayCounter().getTimesPlayed());
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(TrackDAOTest, hotCueAutoLoadIsOnForNewTrackAndSaved) {
    const QString dir = getTestDir().filePath(QStringLiteral("id3-test-data/"));
    TrackPointer pTrack = getOrAddTrackByLocation(dir + QStringLiteral("artist.mp3"));
    TrackPointer pOffTrack = getOrAddTrackByLocation(dir + QStringLiteral("all.mp3"));
    ASSERT_TRUE(pTrack);
    ASSERT_TRUE(pOffTrack);
    const TrackId onId = pTrack->getId();
    const TrackId offId = pOffTrack->getId();
    ASSERT_TRUE(onId.isValid());
    ASSERT_TRUE(offId.isValid());

    // A track that comes into the library has the flag on.
    EXPECT_TRUE(pTrack->isHotCueAutoLoad());
    EXPECT_TRUE(pOffTrack->isHotCueAutoLoad());

    // A change of the flag of a track in the library is saved.
    pTrack->setHotCueAutoLoad(false);
    pOffTrack->setHotCueAutoLoad(false);
    EXPECT_EQ(TrackCollectionManager::SaveTrackResult::Saved,
            trackCollectionManager()->saveTrack(pTrack));
    EXPECT_EQ(TrackCollectionManager::SaveTrackResult::Saved,
            trackCollectionManager()->saveTrack(pOffTrack));

    // Dropping the last reference evicts the tracks, so that the lookups
    // below read the database.
    pTrack.reset();
    pOffTrack.reset();
    ASSERT_TRUE(GlobalTrackCacheLocker().isEmpty());

    TrackPointer pReloaded = trackCollectionManager()->getTrackById(onId);
    ASSERT_TRUE(pReloaded);
    EXPECT_FALSE(pReloaded->isHotCueAutoLoad());
    // The flag can go back on and stays on.
    pReloaded->setHotCueAutoLoad(true);
    EXPECT_EQ(TrackCollectionManager::SaveTrackResult::Saved,
            trackCollectionManager()->saveTrack(pReloaded));
    pReloaded.reset();
    ASSERT_TRUE(GlobalTrackCacheLocker().isEmpty());
    const TrackPointer pAgain = trackCollectionManager()->getTrackById(onId);
    ASSERT_TRUE(pAgain);
    EXPECT_TRUE(pAgain->isHotCueAutoLoad());
    const TrackPointer pOffReloaded = trackCollectionManager()->getTrackById(offId);
    ASSERT_TRUE(pOffReloaded);
    EXPECT_FALSE(pOffReloaded->isHotCueAutoLoad());
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(TrackDAOTest, bitDepthIsReadAtImportAndSaved) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString wav24 = bitdepthtest::writeFile(
            QDir(dir.path()), QStringLiteral("deep.wav"), bitdepthtest::wavBytes(24));
    const QString aiff24 = bitdepthtest::writeFile(
            QDir(dir.path()), QStringLiteral("deep.aiff"), bitdepthtest::aiffBytes(24));
    const QString dataDir = getTestDir().filePath(QStringLiteral("id3-test-data/"));

    TrackPointer pWav24 = getOrAddTrackByLocation(wav24);
    TrackPointer pAiff24 = getOrAddTrackByLocation(aiff24);
    TrackPointer pFlac16 = getOrAddTrackByLocation(getTestFile(u".flac"));
    TrackPointer pWav16 = getOrAddTrackByLocation(getTestFile(u".wav"));
    TrackPointer pMp3 = getOrAddTrackByLocation(dataDir + QStringLiteral("artist.mp3"));
    ASSERT_TRUE(pWav24);
    ASSERT_TRUE(pAiff24);
    ASSERT_TRUE(pFlac16);
    ASSERT_TRUE(pWav16);
    ASSERT_TRUE(pMp3);

    // The import reads the bit depth. A lossy format has none.
    EXPECT_EQ(24, pWav24->getBitDepth());
    EXPECT_EQ(24, pAiff24->getBitDepth());
    EXPECT_EQ(16, pFlac16->getBitDepth());
    EXPECT_EQ(16, pWav16->getBitDepth());
    EXPECT_EQ(0, pMp3->getBitDepth());

    const TrackId wavId = pWav24->getId();
    const TrackId flacId = pFlac16->getId();
    const TrackId mp3Id = pMp3->getId();
    ASSERT_TRUE(wavId.isValid());
    ASSERT_TRUE(flacId.isValid());
    ASSERT_TRUE(mp3Id.isValid());

    // The value is in the database: it is there when the track is read again.
    for (const auto& pTrack : {pWav24, pFlac16, pMp3}) {
        trackCollectionManager()->saveTrack(pTrack);
    }
    pWav24.reset();
    pAiff24.reset();
    pFlac16.reset();
    pWav16.reset();
    pMp3.reset();
    ASSERT_TRUE(GlobalTrackCacheLocker().isEmpty());

    EXPECT_EQ(24, trackCollectionManager()->getTrackById(wavId)->getBitDepth());
    EXPECT_EQ(16, trackCollectionManager()->getTrackById(flacId)->getBitDepth());
    EXPECT_EQ(0, trackCollectionManager()->getTrackById(mp3Id)->getBitDepth());
}

TEST_F(TrackDAOTest, bitDepthOfOldRowIsUnknownAndChangeIsSaved) {
    // A row of an old library has 0. Nothing reads the file when the row is read.
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString wav24 = bitdepthtest::writeFile(
            QDir(dir.path()), QStringLiteral("old.wav"), bitdepthtest::wavBytes(24));
    TrackPointer pTrack = getOrAddTrackByLocation(wav24);
    ASSERT_TRUE(pTrack);
    const TrackId id = pTrack->getId();
    ASSERT_TRUE(id.isValid());
    pTrack.reset();
    ASSERT_TRUE(GlobalTrackCacheLocker().isEmpty());

    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec(QStringLiteral("UPDATE library SET bit_depth=0 WHERE id=%1")
                                   .arg(id.toString())));
    EXPECT_EQ(0, trackCollectionManager()->getTrackById(id)->getBitDepth());

    // A new value is saved. A negative value is the same as unknown.
    {
        TrackPointer pReloaded = trackCollectionManager()->getTrackById(id);
        pReloaded->setBitDepth(32);
        EXPECT_EQ(TrackCollectionManager::SaveTrackResult::Saved,
                trackCollectionManager()->saveTrack(pReloaded));
    }
    ASSERT_TRUE(GlobalTrackCacheLocker().isEmpty());
    EXPECT_EQ(32, trackCollectionManager()->getTrackById(id)->getBitDepth());
    {
        TrackPointer pReloaded = trackCollectionManager()->getTrackById(id);
        pReloaded->setBitDepth(-1);
        EXPECT_EQ(0, pReloaded->getBitDepth());
    }
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
namespace {

/// A copy of empty.mp3 in `dir` with an ID3v2 tag that has only a record
/// label frame (TPUB) with `label`.
QString writeMp3WithLabel(const QDir& dir, const QString& name, const QString& label) {
    const QString path = dir.filePath(name);
    mixxxtest::copyFile(
            MixxxTest::getOrInitTestDir().filePath(QStringLiteral("id3-test-data/empty.mp3")),
            path);
    TagLib::MPEG::File file(TAGLIB_FILENAME_FROM_QSTRING(path));
    TagLib::ID3v2::Tag* pTag = file.ID3v2Tag(true);
    auto* pFrame = new TagLib::ID3v2::TextIdentificationFrame("TPUB", TagLib::String::UTF8);
    pFrame->setText(TagLib::String(label.toStdString(), TagLib::String::UTF8));
    pTag->addFrame(pFrame);
    pTag->setTitle(TagLib::String("Kerala"));
    EXPECT_TRUE(file.save());
    return path;
}

QVariant labelColumnOf(const QSqlDatabase& db, TrackId id) {
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT label FROM library WHERE id=%1").arg(id.toString())) ||
            !query.next()) {
        return QVariant(QStringLiteral("<no label column or row>"));
    }
    return query.value(0);
}

} // namespace

TEST_F(TrackDAOTest, labelIsReadFromTheFileTagAndSaved) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeMp3WithLabel(
            QDir(dir.path()), QStringLiteral("label.mp3"), QStringLiteral("Ninja Tune"));

    TrackPointer pTrack = getOrAddTrackByLocation(path);
    ASSERT_TRUE(pTrack);
    EXPECT_EQ(QStringLiteral("Kerala"), pTrack->getTitle());
    EXPECT_EQ(QStringLiteral("Ninja Tune"), pTrack->getRecordLabel());
    const TrackId id = pTrack->getId();
    ASSERT_TRUE(id.isValid());
    trackCollectionManager()->saveTrack(pTrack);
    pTrack.reset();
    ASSERT_TRUE(GlobalTrackCacheLocker().isEmpty());

    EXPECT_EQ(QStringLiteral("Ninja Tune"), labelColumnOf(dbConnection(), id).toString());
    const TrackPointer pReloaded = trackCollectionManager()->getTrackById(id);
    ASSERT_TRUE(pReloaded);
    EXPECT_EQ(QStringLiteral("Ninja Tune"), pReloaded->getRecordLabel());
}

TEST_F(TrackDAOTest, labelChangeIsSavedAndReadAgain) {
    const QString dataDir = getTestDir().filePath(QStringLiteral("id3-test-data/"));
    TrackPointer pTrack = getOrAddTrackByLocation(dataDir + QStringLiteral("artist.mp3"));
    ASSERT_TRUE(pTrack);
    const TrackId id = pTrack->getId();
    ASSERT_TRUE(id.isValid());
    // The file has no label.
    EXPECT_TRUE(pTrack->getRecordLabel().isEmpty());

    pTrack->setRecordLabel(QStringLiteral("Warp \"Records\" 100%"));
    EXPECT_EQ(TrackCollectionManager::SaveTrackResult::Saved,
            trackCollectionManager()->saveTrack(pTrack));
    pTrack.reset();
    ASSERT_TRUE(GlobalTrackCacheLocker().isEmpty());

    EXPECT_EQ(QStringLiteral("Warp \"Records\" 100%"),
            labelColumnOf(dbConnection(), id).toString());
    EXPECT_EQ(QStringLiteral("Warp \"Records\" 100%"),
            trackCollectionManager()->getTrackById(id)->getRecordLabel());
}

TEST_F(TrackDAOTest, labelOfAnOldRowFillsOnTheNextMetadataReRead) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString path = writeMp3WithLabel(
            QDir(dir.path()), QStringLiteral("old.mp3"), QStringLiteral("Kompakt"));
    TrackId id;
    {
        const TrackPointer pTrack = getOrAddTrackByLocation(path);
        ASSERT_TRUE(pTrack);
        id = pTrack->getId();
    }
    ASSERT_TRUE(id.isValid());
    ASSERT_TRUE(GlobalTrackCacheLocker().isEmpty());

    // A row from before schema 49: no label. The load of the track merges
    // the file tags into empty fields, so the label fills at once.
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec(QStringLiteral("UPDATE library SET label=NULL WHERE id=%1")
                                   .arg(id.toString())));
    TrackPointer pTrack = trackCollectionManager()->getTrackById(id);
    ASSERT_TRUE(pTrack);
    EXPECT_EQ(QStringLiteral("Kompakt"), pTrack->getRecordLabel());

    // "Import metadata from files" fills it too.
    pTrack->setRecordLabel(QString());
    ASSERT_TRUE(pTrack->getRecordLabel().isEmpty());
    SoundSourceProxy(pTrack).updateTrackFromSource(
            SoundSourceProxy::UpdateTrackFromSourceMode::Always,
            SyncTrackMetadataParams{});
    EXPECT_EQ(QStringLiteral("Kompakt"), pTrack->getRecordLabel());
    trackCollectionManager()->saveTrack(pTrack);
    pTrack.reset();
    EXPECT_EQ(QStringLiteral("Kompakt"), labelColumnOf(dbConnection(), id).toString());
}
// End of AI-generated text.
