// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>
#include <sqlite3.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include "database/mixxxdb.h"
#include "database/schemamanager.h"
#include "library/dao/stickstatedao.h"
#include "library/export/stickcheckjob.h"
#include "library/rekordbox/anlzwriter.h"
#include "library/rekordbox/devicelibraryplusdb.h"
#include "library/rekordbox/stickupdate.h"
#include "test/mixxxdbtest.h"

namespace mixxx::rekordbox {

namespace {

StickTrackState state(const QString& path,
        const char* anlz,
        const char* cue,
        StickStateMark mark = StickStateMark::Exported) {
    StickTrackState result;
    result.stickPath = path;
    result.anlzHash = QByteArray(anlz);
    result.cueHash = QByteArray(cue);
    result.mark = mark;
    return result;
}

const QString kPathA = QStringLiteral("/Contents/Artist/A.mp3");
const QString kPathB = QStringLiteral("/Contents/Artist/B.mp3");

} // namespace

// The record in the Mix Two library.

class StickStateDaoTest : public MixxxDbTest {
  protected:
    void SetUp() override {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        MixxxDb::kRequiredSchemaVersion, MixxxDb::kDefaultSchemaFile));
        m_dao.initialize(dbConnection());
    }

    const StickStateKey m_key{QStringLiteral("1234-ABCD|STICK|FAT32"), QStringLiteral("STICK")};
    StickStateDao m_dao;
};

TEST_F(StickStateDaoTest, RecordsAndReadsTheTracksOfOneStick) {
    ASSERT_TRUE(m_dao.recordTracks(m_key,
            {state(kPathB, "b1", "cb"), state(kPathA, "a1", "ca", StickStateMark::Declined)}));
    const QList<StickTrackState> tracks = m_dao.tracks(m_key);
    ASSERT_EQ(tracks.size(), 2);
    EXPECT_EQ(tracks[0].stickPath, kPathA);
    EXPECT_EQ(tracks[0].anlzHash, QByteArray("a1"));
    EXPECT_EQ(tracks[0].cueHash, QByteArray("ca"));
    EXPECT_EQ(tracks[0].mark, StickStateMark::Declined);
    EXPECT_EQ(tracks[1].stickPath, kPathB);
    EXPECT_EQ(tracks[1].mark, StickStateMark::Exported);
}

TEST_F(StickStateDaoTest, RecordsTheTagHash) {
    StickTrackState tagged = state(kPathA, "a1", "ca");
    tagged.tagHash = QByteArray("ta");
    ASSERT_TRUE(m_dao.recordTracks(m_key, {tagged, state(kPathB, "b1", "cb")}));
    const QList<StickTrackState> tracks = m_dao.tracks(m_key);
    ASSERT_EQ(tracks.size(), 2);
    EXPECT_EQ(tracks[0].tagHash, QByteArray("ta"));
    EXPECT_EQ(tracks[0].combinedHash(), QByteArray("a1cata"));
    // A record without a tag hash reads as an empty hash.
    EXPECT_TRUE(tracks[1].tagHash.isEmpty());
}

TEST_F(StickStateDaoTest, AStickWithNoDeviceNameHasARecordOfItsVolume) {
    // A stick of rekordbox can have no device name: the volume alone is the
    // key. A null and an empty name are the same key.
    const StickStateKey noName{m_key.volume, QString()};
    const StickStateKey emptyName{m_key.volume, QStringLiteral("")};
    ASSERT_TRUE(m_dao.recordTracks(noName, {state(kPathA, "a1", "ca")}));
    ASSERT_TRUE(m_dao.recordHistories(noName, {QStringLiteral("HISTORY 001")}));
    ASSERT_TRUE(m_dao.recordTracks(emptyName, {state(kPathB, "b1", "cb")}));

    for (const StickStateKey& key : {noName, emptyName}) {
        const QList<StickTrackState> tracks = m_dao.tracks(key);
        ASSERT_EQ(tracks.size(), 2);
        EXPECT_EQ(tracks[0].stickPath, kPathA);
        EXPECT_EQ(tracks[1].stickPath, kPathB);
        EXPECT_EQ(m_dao.seenHistories(key), QSet<QString>{QStringLiteral("HISTORY 001")});
    }
    const QHash<QString, StickRecord> records = m_dao.recordsOfVolume(m_key.volume);
    ASSERT_EQ(records.size(), 1);
    EXPECT_TRUE(records.contains(QString()));
    EXPECT_EQ(records.value(QString()).tracks.size(), 2);
}

TEST_F(StickStateDaoTest, ARecordReplacesTheHashesOfATrackAndKeepsTheOthers) {
    ASSERT_TRUE(m_dao.recordTracks(m_key, {state(kPathA, "a1", "ca"), state(kPathB, "b1", "cb")}));
    ASSERT_TRUE(m_dao.recordTracks(m_key, {state(kPathA, "a2", "ca2", StickStateMark::Taken)}));
    const QList<StickTrackState> tracks = m_dao.tracks(m_key);
    ASSERT_EQ(tracks.size(), 2);
    EXPECT_EQ(tracks[0].anlzHash, QByteArray("a2"));
    EXPECT_EQ(tracks[0].cueHash, QByteArray("ca2"));
    EXPECT_EQ(tracks[0].mark, StickStateMark::Taken);
    EXPECT_EQ(tracks[1].anlzHash, QByteArray("b1"));
}

TEST_F(StickStateDaoTest, EachStickHasItsOwnRecord) {
    ASSERT_TRUE(m_dao.recordTracks(m_key, {state(kPathA, "a1", "ca")}));
    ASSERT_TRUE(m_dao.recordHistories(m_key, {QStringLiteral("HISTORY 001")}));
    const StickStateKey otherVolume{QStringLiteral("9999-0000|STICK|FAT32"), m_key.deviceName};
    const StickStateKey otherName{m_key.volume, QStringLiteral("OTHER")};
    EXPECT_TRUE(m_dao.tracks(otherVolume).isEmpty());
    EXPECT_TRUE(m_dao.tracks(otherName).isEmpty());
    EXPECT_TRUE(m_dao.seenHistories(otherVolume).isEmpty());
    EXPECT_TRUE(m_dao.seenHistories(otherName).isEmpty());
    EXPECT_EQ(m_dao.tracks(m_key).size(), 1);
}

TEST_F(StickStateDaoTest, HistoriesAreSeenOnce) {
    ASSERT_TRUE(m_dao.recordHistories(m_key, {QStringLiteral("HISTORY 001")}));
    ASSERT_TRUE(m_dao.recordHistories(
            m_key, {QStringLiteral("HISTORY 001"), QStringLiteral("HISTORY 002")}));
    EXPECT_EQ(m_dao.seenHistories(m_key),
            (QSet<QString>{QStringLiteral("HISTORY 001"), QStringLiteral("HISTORY 002")}));
    // The histories are not tracks.
    EXPECT_TRUE(m_dao.tracks(m_key).isEmpty());
}

TEST_F(StickStateDaoTest, TheRecordsOfAVolumeAreByDeviceName) {
    ASSERT_TRUE(m_dao.recordTracks(m_key, {state(kPathA, "a1", "ca")}));
    ASSERT_TRUE(m_dao.recordHistories(m_key, {QStringLiteral("HISTORY 001")}));
    const StickStateKey otherName{m_key.volume, QStringLiteral("OTHER")};
    ASSERT_TRUE(m_dao.recordTracks(otherName, {state(kPathB, "b1", "cb")}));
    const StickStateKey otherVolume{QStringLiteral("9999-0000|STICK|FAT32"), m_key.deviceName};
    ASSERT_TRUE(m_dao.recordTracks(otherVolume, {state(kPathB, "b2", "cb2")}));

    const QHash<QString, StickRecord> records = m_dao.recordsOfVolume(m_key.volume);
    ASSERT_EQ(records.size(), 2);
    const StickRecord stick = records.value(m_key.deviceName);
    ASSERT_EQ(stick.tracks.size(), 1);
    EXPECT_EQ(stick.tracks[0].stickPath, kPathA);
    EXPECT_EQ(stick.seenHistories, QSet<QString>{QStringLiteral("HISTORY 001")});
    const StickRecord other = records.value(otherName.deviceName);
    ASSERT_EQ(other.tracks.size(), 1);
    EXPECT_EQ(other.tracks[0].anlzHash, QByteArray("b1"));
    EXPECT_TRUE(m_dao.recordsOfVolume(QStringLiteral("NONE")).isEmpty());
}

// The hashes of a stick.

class StickStateStickTest : public testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(m_stick.isValid());
    }

    QString root() const {
        return QDir::cleanPath(m_stick.path());
    }

    static void addCueRow(DeviceLibraryPlusDb& db, qint64 cueId, qint64 contentId, int inUsec) {
        const QByteArray sql = QStringLiteral(
                "INSERT INTO cue (cue_id, content_id, kind, inUsec, outUsec) "
                "VALUES (%1, %2, 0, %3, -1)")
                                       .arg(cueId)
                                       .arg(contentId)
                                       .arg(inUsec)
                                       .toUtf8();
        exec(db, sql.constData());
    }

    /// DeviceLibraryPlusDb::handle() is not public.
    static void exec(DeviceLibraryPlusDb& db, const char* sql) {
        char* pMessage = nullptr;
        EXPECT_EQ(SQLITE_OK, sqlite3_exec(db.handle(), sql, nullptr, nullptr, &pMessage))
                << (pMessage ? pMessage : "");
        sqlite3_free(pMessage);
    }

    void writeFile(const QString& stickPath, const QByteArray& bytes) {
        const QString path = root() + stickPath;
        ASSERT_TRUE(QDir().mkpath(QFileInfo(path).path()));
        QFile file(path);
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        ASSERT_EQ(file.write(bytes), bytes.size());
    }

    /// A Plus stick with tracks A and B (ANLZ files for both), a cue row of
    /// A, and the history "HISTORY 001".
    void makeStick() {
        QString error;
        auto pDb = DeviceLibraryPlusDb::create(root(), QStringLiteral("STICK"), 1234, &error);
        ASSERT_TRUE(pDb) << qPrintable(error);
        QList<qint64> ids;
        for (const QString& path : {kPathA, kPathB}) {
            DlpContent content;
            content.title = QFileInfo(path).baseName();
            content.path = path;
            content.fileName = QFileInfo(path).fileName();
            content.fileSize = 1000;
            content.fileType = 1;
            content.analysisDataFilePath =
                    QStringLiteral("/PIONEER/USBANLZ/P00%1/0001/ANLZ0000.DAT").arg(ids.size());
            content.dateAdded = QStringLiteral("2026-12-01");
            content.dateCreated = QStringLiteral("2026-12-01");
            ids.append(pDb->addContent(content));
            writeFile(content.analysisDataFilePath, "DAT" + path.toUtf8());
            writeFile(content.analysisDataFilePath.left(content.analysisDataFilePath.size() - 3) +
                            QStringLiteral("EXT"),
                    "EXT" + path.toUtf8());
        }
        addCueRow(*pDb, 1, ids[0], 5000);
        const qint64 history = pDb->addHistory(QStringLiteral("HISTORY 001"));
        pDb->setHistoryContents(history, {ids[1]});
        pDb->updateContentCount();
        ASSERT_TRUE(pDb->lastErrorMessage().isEmpty()) << qPrintable(pDb->lastErrorMessage());
        ASSERT_TRUE(pDb->save(&error)) << qPrintable(error);
        m_ids = ids;
    }

    QTemporaryDir m_stick;
    QList<qint64> m_ids;
};

TEST_F(StickStateStickTest, TheHashOfTheFilesIsTheHashOfTheBytes) {
    const AnlzFileSet set{QByteArray("dat bytes"), QByteArray("ext bytes"), QByteArray("2ex")};
    const QString analyzePath = QStringLiteral("/PIONEER/USBANLZ/P001/0001/ANLZ0000.DAT");
    writeFile(analyzePath, set.dat);
    writeFile(QStringLiteral("/PIONEER/USBANLZ/P001/0001/ANLZ0000.EXT"), set.ext);
    writeFile(QStringLiteral("/PIONEER/USBANLZ/P001/0001/ANLZ0000.2EX"), set.twoEx);

    const QByteArray hash = stickAnlzHash(root(), analyzePath);
    EXPECT_FALSE(hash.isEmpty());
    EXPECT_EQ(hash, stickAnlzSetHash(set));

    // A player writes a cue into the EXT file.
    writeFile(QStringLiteral("/PIONEER/USBANLZ/P001/0001/ANLZ0000.EXT"), "ext bytes + cue");
    EXPECT_NE(stickAnlzHash(root(), analyzePath), hash);

    // Bytes that move from one file to the next give another hash.
    EXPECT_NE(stickAnlzSetHash({QByteArray("ab"), QByteArray("c"), QByteArray()}),
            stickAnlzSetHash({QByteArray("a"), QByteArray("bc"), QByteArray()}));

    // No DAT file: no hash.
    EXPECT_TRUE(stickAnlzHash(root(), QStringLiteral("/PIONEER/USBANLZ/P002/0001/ANLZ0000.DAT"))
                        .isEmpty());
}

TEST_F(StickStateStickTest, TheCueHashUsesTheValuesOfTheRows) {
    QString error;
    auto pDb = DeviceLibraryPlusDb::create(root(), QStringLiteral("STICK"), 1234, &error);
    ASSERT_TRUE(pDb) << qPrintable(error);
    EXPECT_TRUE(pDb->cueRowHashes().isEmpty());
    // No row: the hash of no rows, not an empty hash.
    const QByteArray noRows = stickCueHash({}, 7);
    EXPECT_FALSE(noRows.isEmpty());

    addCueRow(*pDb, 1, 7, 1000);
    addCueRow(*pDb, 2, 7, 2000);
    addCueRow(*pDb, 3, 8, 1000);
    const QHash<qint64, QByteArray> first = pDb->cueRowHashes();
    EXPECT_EQ(first.size(), 2);
    EXPECT_NE(stickCueHash(first, 7), noRows);
    EXPECT_EQ(stickCueHash(first, 9), noRows);

    // The same cues with other IDs and in another order: the same hash.
    exec(*pDb, "DELETE FROM cue");
    addCueRow(*pDb, 20, 7, 2000);
    addCueRow(*pDb, 21, 7, 1000);
    EXPECT_EQ(stickCueHash(pDb->cueRowHashes(), 7), stickCueHash(first, 7));

    // A moved cue: another hash.
    addCueRow(*pDb, 22, 7, 3000);
    EXPECT_NE(stickCueHash(pDb->cueRowHashes(), 7), stickCueHash(first, 7));
}

TEST_F(StickStateStickTest, TheStateNowHasTheDeviceNameTheHashesAndTheHistories) {
    makeStick();
    QString askedName;
    QString error;
    const auto now = readStickStateNow(
            root(),
            [&askedName](const QString& deviceName) {
                askedName = deviceName;
                return QSet<QString>{kPathA};
            },
            &error);
    ASSERT_TRUE(now) << qPrintable(error);
    EXPECT_EQ(askedName, QStringLiteral("STICK"));
    EXPECT_EQ(now->deviceName, QStringLiteral("STICK"));
    // Only the asked track.
    ASSERT_EQ(now->tracks.size(), 1);
    const StickTrackState a = now->tracks.value(kPathA);
    EXPECT_EQ(a.anlzHash,
            stickAnlzHash(root(), QStringLiteral("/PIONEER/USBANLZ/P000/0001/ANLZ0000.DAT")));
    EXPECT_FALSE(a.anlzHash.isEmpty());
    EXPECT_FALSE(a.cueHash.isEmpty());
    EXPECT_NE(a.cueHash, stickCueHash({}, m_ids[0]));
    EXPECT_EQ(now->historyNames, QStringList{QStringLiteral("HISTORY 001")});
}

TEST_F(StickStateStickTest, AStickWithNoLibraryIsAnError) {
    QString error;
    EXPECT_FALSE(readStickStateNow(
            root(), [](const QString&) { return QSet<QString>(); }, &error));
    EXPECT_FALSE(error.isEmpty());
}

// The check before an export, on a worker thread.

namespace {

/// The record of a stick that got track A and no history from the last
/// export: track A changed since then, and "HISTORY 001" is new.
QHash<QString, StickRecord> recordWithChanges() {
    StickRecord record;
    record.tracks = {state(kPathA, "old", "old")};
    return {{QStringLiteral("STICK"), record}};
}

/// Runs a check job to its end.
struct CheckRun {
    bool allowed = false;
    QStringList historiesNow;
    std::optional<mixxx::StickCheckDecision> stopped;
    int decideCalls = 0;
    StickChangesNotTaken changesAsked;
};

void connectRun(mixxx::StickCheckJob* pJob, CheckRun* pRun) {
    QObject::connect(pJob,
            &mixxx::StickCheckJob::exportAllowed,
            pJob,
            [pRun](const QStringList& historiesNow) {
                pRun->allowed = true;
                pRun->historiesNow = historiesNow;
            });
    QObject::connect(pJob,
            &mixxx::StickCheckJob::exportStopped,
            pJob,
            [pRun](mixxx::StickCheckDecision decision) { pRun->stopped = decision; });
}

} // namespace

TEST_F(StickStateStickTest, TheCheckOnAWorkerGivesTheResultOfTheDirectCall) {
    makeStick();
    const StickCheckBeforeExport direct = checkStickBeforeExport(root(), recordWithChanges());
    ASSERT_TRUE(direct.hasLibrary);
    EXPECT_EQ(direct.changes.changedTracks, QStringList{kPathA});
    EXPECT_EQ(direct.changes.newHistories, QStringList{QStringLiteral("HISTORY 001")});
    EXPECT_EQ(direct.historiesNow, QStringList{QStringLiteral("HISTORY 001")});

    CheckRun run;
    mixxx::StickCheckJob job(nullptr, [&run](const StickChangesNotTaken& changes) {
        ++run.decideCalls;
        run.changesAsked = changes;
        return mixxx::StickCheckDecision::Export;
    });
    connectRun(&job, &run);
    job.start(root(), recordWithChanges());
    ASSERT_TRUE(QTest::qWaitFor([&run] { return run.allowed || run.stopped; }, 10000));
    EXPECT_TRUE(run.allowed);
    EXPECT_FALSE(run.stopped);
    EXPECT_EQ(run.decideCalls, 1);
    EXPECT_EQ(run.changesAsked.changedTracks, direct.changes.changedTracks);
    EXPECT_EQ(run.changesAsked.newHistories, direct.changes.newHistories);
    EXPECT_EQ(run.historiesNow, direct.historiesNow);
}

TEST_F(StickStateStickTest, TheCheckWithNoChangeDoesNotAsk) {
    makeStick();
    // The first export to this stick: no record, no question.
    CheckRun run;
    mixxx::StickCheckJob job(nullptr, [&run](const StickChangesNotTaken&) {
        ++run.decideCalls;
        return mixxx::StickCheckDecision::Cancel;
    });
    connectRun(&job, &run);
    job.start(root(), {});
    ASSERT_TRUE(QTest::qWaitFor([&run] { return run.allowed || run.stopped; }, 10000));
    EXPECT_TRUE(run.allowed);
    EXPECT_EQ(run.decideCalls, 0);
    EXPECT_EQ(run.historiesNow, checkStickBeforeExport(root(), {}).historiesNow);
}

TEST_F(StickStateStickTest, CancelOfTheCheckStopsTheExport) {
    makeStick();
    CheckRun run;
    mixxx::StickCheckJob job(nullptr, [&run](const StickChangesNotTaken&) {
        ++run.decideCalls;
        return mixxx::StickCheckDecision::Export;
    });
    connectRun(&job, &run);
    job.start(root(), recordWithChanges());
    job.cancel();
    ASSERT_TRUE(run.stopped);
    EXPECT_EQ(*run.stopped, mixxx::StickCheckDecision::Cancel);
    // The worker ends; its result does not start the export.
    ASSERT_TRUE(QTest::qWaitFor([&job] { return !job.isRunning(); }, 10000));
    QTest::qWait(50);
    EXPECT_FALSE(run.allowed);
    EXPECT_EQ(run.decideCalls, 0);
}

TEST_F(StickStateStickTest, TheChoiceInTheWarningStopsTheExport) {
    makeStick();
    for (const auto decision : {mixxx::StickCheckDecision::Cancel,
                 mixxx::StickCheckDecision::UpdateFromStick}) {
        CheckRun run;
        mixxx::StickCheckJob job(nullptr, [&run, decision](const StickChangesNotTaken&) {
            ++run.decideCalls;
            return decision;
        });
        connectRun(&job, &run);
        job.start(root(), recordWithChanges());
        ASSERT_TRUE(QTest::qWaitFor([&run] { return run.allowed || run.stopped; }, 10000));
        EXPECT_FALSE(run.allowed);
        ASSERT_TRUE(run.stopped);
        EXPECT_EQ(*run.stopped, decision);
        EXPECT_EQ(run.decideCalls, 1);
    }
}

// The compare before an export.

TEST(StickStateBeforeExportTest, ListsChangedTracksAndNewHistories) {
    StickStateNow now;
    now.tracks.insert(kPathA, state(kPathA, "a1", "ca"));
    now.tracks.insert(kPathB, state(kPathB, "b1", "cb-changed"));
    now.historyNames = {QStringLiteral("HISTORY 001"), QStringLiteral("HISTORY 002")};
    const auto changes = stickChangesBeforeExport(
            {state(kPathA, "a1", "ca"), state(kPathB, "b1", "cb")},
            {QStringLiteral("HISTORY 001")},
            now);
    EXPECT_EQ(changes.changedTracks, QStringList{kPathB});
    EXPECT_EQ(changes.newHistories, QStringList{QStringLiteral("HISTORY 002")});
    EXPECT_FALSE(stickChangesNotTakenText(changes).isEmpty());
}

TEST(StickStateBeforeExportTest, DeclinedOrGoneTracksGiveNoWarning) {
    StickStateNow now;
    // The DJ did not take the change of A: the record has the hashes of now.
    now.tracks.insert(kPathA, state(kPathA, "a2", "ca2"));
    now.historyNames = {QStringLiteral("HISTORY 001")};
    // B is gone from the stick.
    const auto changes = stickChangesBeforeExport(
            {state(kPathA, "a2", "ca2", StickStateMark::Declined), state(kPathB, "b1", "cb")},
            {QStringLiteral("HISTORY 001")},
            now);
    EXPECT_TRUE(changes.isEmpty());
    EXPECT_TRUE(stickChangesNotTakenText(changes).isEmpty());
}

TEST(StickStateTagHashTest, TheTagHashIgnoresOrderAndCase) {
    const QList<StickTag> tags{{0, QStringLiteral("Genre"), QStringLiteral("House")},
            {0, QStringLiteral("Genre"), QStringLiteral("Techno")},
            {2, QStringLiteral("Situation"), QStringLiteral("Peak")}};
    const QByteArray hash = stickTagHash(tags);
    EXPECT_FALSE(hash.isEmpty());
    // No tag: the hash of no tags, not an empty hash.
    EXPECT_FALSE(stickTagHash({}).isEmpty());
    EXPECT_NE(stickTagHash({}), hash);
    // Other order and other letter case: the same hash.
    EXPECT_EQ(stickTagHash({{2, QStringLiteral("Situation"), QStringLiteral("peak")},
                      {0, QStringLiteral("Genre"), QStringLiteral("TECHNO")},
                      {0, QStringLiteral("Genre"), QStringLiteral("house")}}),
            hash);
    // The same name in another level: another hash.
    EXPECT_NE(stickTagHash({{0, QStringLiteral("Genre"), QStringLiteral("House")},
                      {0, QStringLiteral("Genre"), QStringLiteral("Techno")},
                      {1, QStringLiteral("Components"), QStringLiteral("Peak")}}),
            hash);
    // Names that only a join would make the same: another hash.
    EXPECT_NE(stickTagHash({{0, QString(), QStringLiteral("a,b")}}),
            stickTagHash({{0, QString(), QStringLiteral("a")}, {0, QString(), QStringLiteral("b")}}));
}

// A My Tag that rekordbox gives to a track on the stick after the export
// changes the tag hash of the track, and the check before the next export
// finds it.
TEST_F(StickStateStickTest, AChangedMyTagOnTheStickGivesAWarning) {
    makeStick();
    QString error;
    const auto pathsA = [](const QString&) {
        return QSet<QString>{kPathA};
    };
    const auto before = readStickStateNow(root(), pathsA, &error);
    ASSERT_TRUE(before) << qPrintable(error);
    const StickTrackState recorded = before->tracks.value(kPathA);
    EXPECT_EQ(recorded.tagHash, stickTagHash({}));

    {
        auto pDb = DeviceLibraryPlusDb::open(root(), &error);
        ASSERT_TRUE(pDb) << qPrintable(error);
        DlpMyTag category;
        category.id = 1;
        category.sequenceNo = 1;
        category.name = QStringLiteral("Genre");
        category.attribute = 1;
        pDb->addMyTag(category);
        DlpMyTag house;
        house.id = 10;
        house.parentId = 1;
        house.sequenceNo = 1;
        house.name = QStringLiteral("House");
        pDb->addMyTag(house);
        pDb->setMyTagContents(m_ids[0], {10});
        ASSERT_TRUE(pDb->lastErrorMessage().isEmpty()) << qPrintable(pDb->lastErrorMessage());
        ASSERT_TRUE(pDb->save(&error)) << qPrintable(error);
    }

    const auto after = readStickStateNow(root(), pathsA, &error);
    ASSERT_TRUE(after) << qPrintable(error);
    const StickTrackState now = after->tracks.value(kPathA);
    EXPECT_EQ(now.anlzHash, recorded.anlzHash);
    EXPECT_EQ(now.cueHash, recorded.cueHash);
    EXPECT_EQ(now.tagHash,
            stickTagHash({{0, QStringLiteral("Genre"), QStringLiteral("House")}}));
    const auto changes =
            stickChangesBeforeExport({recorded}, {QStringLiteral("HISTORY 001")}, *after);
    EXPECT_EQ(changes.changedTracks, QStringList{kPathA});
    EXPECT_TRUE(stickChangesNotTakenText(changes).contains(QStringLiteral("My Tags")));
}

TEST(StickStateBeforeExportTest, AChangedTagHashIsAChange) {
    StickTrackState recordedA = state(kPathA, "a1", "ca");
    recordedA.tagHash = QByteArray("t1");
    StickTrackState nowA = recordedA;
    nowA.tagHash = QByteArray("t2");
    StickStateNow now;
    now.tracks.insert(kPathA, nowA);
    EXPECT_EQ(stickChangesBeforeExport({recordedA}, {}, now).changedTracks, QStringList{kPathA});
    now.tracks.insert(kPathA, recordedA);
    EXPECT_TRUE(stickChangesBeforeExport({recordedA}, {}, now).isEmpty());
}

// A record from before the tag hash has no tag hash: the tags of the stick
// are not a change, but the ANLZ files still are.
TEST(StickStateBeforeExportTest, ARecordWithoutATagHashIgnoresTheTags) {
    StickTrackState nowA = state(kPathA, "a1", "ca");
    nowA.tagHash = QByteArray("t2");
    StickStateNow now;
    now.tracks.insert(kPathA, nowA);
    EXPECT_TRUE(stickChangesBeforeExport({state(kPathA, "a1", "ca")}, {}, now).isEmpty());
    nowA.anlzHash = QByteArray("a2");
    now.tracks.insert(kPathA, nowA);
    EXPECT_EQ(stickChangesBeforeExport({state(kPathA, "a1", "ca")}, {}, now).changedTracks,
            QStringList{kPathA});
}
} // namespace mixxx::rekordbox
// End of AI-generated text.
