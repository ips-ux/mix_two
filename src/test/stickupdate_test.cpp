// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/stickupdate.h"

#include <gtest/gtest.h>

#include <algorithm>

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QTemporaryDir>

#include "audio/types.h"
#include "library/rekordbox/anlzwriter.h"
#include "library/rekordbox/devicelibraryplusdb.h"
#include "library/rekordbox/legacyfromdlp.h"
#include "library/rekordbox/legacylibrary.h"
#include "library/rekordbox/stickplaylistdelete.h"
#include "track/beats.h"
#include "track/bpm.h"
#include "track/cue.h"
#include "track/track.h"
#include "util/color/rgbcolor.h"
#include "util/duration.h"

namespace mixxx::rekordbox {
namespace {

constexpr qint64 kMixTwoDbId = 1234;
constexpr qint64 kOtherDbId = 999;

AnlzCue hotCue(int number, quint32 timeMs) {
    AnlzCue cue;
    cue.hotCue = number;
    cue.timeMs = timeMs;
    return cue;
}

AnlzCue memoryCue(quint32 timeMs, std::optional<quint32> endMs = std::nullopt) {
    AnlzCue cue;
    cue.timeMs = timeMs;
    cue.loopEndMs = endMs;
    return cue;
}

/// Two hot cues, a memory cue, a memory loop and a grid of 4 beats.
StickTrackAnalysis sampleAnalysis() {
    StickTrackAnalysis analysis;
    analysis.hotCues = {hotCue(1, 1000), hotCue(2, 5000)};
    analysis.memoryCues = {memoryCue(500), memoryCue(8000, 9000)};
    analysis.beats = {{100, 12800}, {569, 12800}, {1038, 12800}, {1506, 12800}};
    return analysis;
}

StickTrackRef stickTrack(qint64 contentId, qint64 masterDbId, qint64 masterContentId) {
    StickTrackRef track;
    track.contentId = contentId;
    track.title = QStringLiteral("Track %1").arg(contentId);
    track.stickPath = QStringLiteral("/Contents/A/t%1.mp3").arg(contentId);
    track.analyzePath = QStringLiteral("/PIONEER/USBANLZ/P000/%1/ANLZ0000.DAT").arg(contentId);
    track.fileSize = 1000;
    track.masterDbId = masterDbId;
    track.masterContentId = masterContentId;
    return track;
}

/// Readers with one analysis for the stick and one for the library.
/// `fallback` is the answer of the check by file size and name.
StickUpdateReaders readers(const StickTrackAnalysis& onStick,
        const StickTrackAnalysis& inLibrary,
        std::optional<qint64> fallback = std::nullopt,
        int* pFallbackCalls = nullptr) {
    StickUpdateReaders result;
    result.readStickAnalysis = [onStick](const StickTrackRef&, int) { return onStick; };
    result.readLibraryAnalysis = [inLibrary](qint64) { return inLibrary; };
    result.findLibraryTrack = [fallback, pFallbackCalls](const StickTrackRef&) {
        if (pFallbackCalls) {
            ++*pFallbackCalls;
        }
        return fallback;
    };
    return result;
}

TEST(StickUpdateDiffTest, SameAnalysisGivesNoChange) {
    const auto diff = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(sampleAnalysis(), sampleAnalysis()));
    EXPECT_EQ(diff.tracksCompared, 1);
    EXPECT_EQ(diff.tracksNotInLibrary, 0);
    EXPECT_TRUE(diff.changes.isEmpty());
}

TEST(StickUpdateDiffTest, OneMillisecondIsNotAChange) {
    StickTrackAnalysis onStick = sampleAnalysis();
    onStick.hotCues[0].timeMs += 1;
    onStick.memoryCues[1].loopEndMs = *onStick.memoryCues[1].loopEndMs - 1;
    onStick.beats[2].timeMs += 1;
    const auto diff = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(onStick, sampleAnalysis()));
    EXPECT_EQ(diff.tracksCompared, 1);
    EXPECT_TRUE(diff.changes.isEmpty());
}

TEST(StickUpdateDiffTest, MatchesByOwnTrackIdWithoutTheFileCheck) {
    StickTrackAnalysis onStick = sampleAnalysis();
    onStick.hotCues[1].timeMs = 6000;
    int fallbackCalls = 0;
    const auto diff = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(onStick, sampleAnalysis(), 7, &fallbackCalls));
    EXPECT_EQ(fallbackCalls, 0);
    ASSERT_EQ(diff.changes.size(), 1);
    EXPECT_EQ(diff.changes[0].libraryTrackId, 42);
    EXPECT_EQ(diff.changes[0].stickTrack.contentId, 1);
}

TEST(StickUpdateDiffTest, TrackOfAnotherLibraryUsesTheFileCheck) {
    StickTrackAnalysis onStick = sampleAnalysis();
    onStick.hotCues[1].timeMs = 6000;
    int fallbackCalls = 0;
    const auto diff = compareStickWithLibrary({stickTrack(1, kOtherDbId, 42)},
            kMixTwoDbId,
            readers(onStick, sampleAnalysis(), 7, &fallbackCalls));
    EXPECT_EQ(fallbackCalls, 1);
    ASSERT_EQ(diff.changes.size(), 1);
    EXPECT_EQ(diff.changes[0].libraryTrackId, 7);
}

TEST(StickUpdateDiffTest, TrackNotInLibraryIsSkipped) {
    StickTrackAnalysis onStick = sampleAnalysis();
    onStick.hotCues.clear();
    const auto diff = compareStickWithLibrary(
            {stickTrack(1, kOtherDbId, 42), stickTrack(2, kMixTwoDbId, 0)},
            kMixTwoDbId,
            readers(onStick, sampleAnalysis(), std::nullopt));
    EXPECT_EQ(diff.tracksCompared, 0);
    EXPECT_EQ(diff.tracksNotInLibrary, 2);
    EXPECT_TRUE(diff.changes.isEmpty());
    // The dialog lists them.
    ASSERT_EQ(diff.notInLibrary.size(), 2);
    EXPECT_EQ(diff.notInLibrary[0].contentId, 1);
    EXPECT_EQ(diff.notInLibrary[1].contentId, 2);
}

TEST(StickUpdateDiffTest, MovedHotCueIsOnlyAHotCueChange) {
    StickTrackAnalysis onStick = sampleAnalysis();
    onStick.hotCues[0].timeMs = 1500;
    const auto diff = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(onStick, sampleAnalysis()));
    ASSERT_EQ(diff.changes.size(), 1);
    const StickTrackChange& change = diff.changes[0];
    EXPECT_TRUE(change.hotCuesChanged);
    EXPECT_FALSE(change.memoryCuesChanged);
    EXPECT_FALSE(change.loopsChanged);
    EXPECT_FALSE(change.beatGridChanged);
    ASSERT_EQ(change.onStick.hotCues.size(), 2);
    EXPECT_EQ(change.onStick.hotCues[0].timeMs, 1500u);
    EXPECT_EQ(change.inLibrary.hotCues[0].timeMs, 1000u);
}

TEST(StickUpdateDiffTest, HotCueCommentOrColourIsAHotCueChange) {
    StickTrackAnalysis comment = sampleAnalysis();
    comment.hotCues[0].comment = QStringLiteral("Drop");
    StickTrackAnalysis colour = sampleAnalysis();
    colour.hotCues[1].color = qRgb(255, 0, 0);
    const auto diffComment = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(comment, sampleAnalysis()));
    const auto diffColour = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(colour, sampleAnalysis()));
    ASSERT_EQ(diffComment.changes.size(), 1);
    EXPECT_TRUE(diffComment.changes[0].hotCuesChanged);
    ASSERT_EQ(diffColour.changes.size(), 1);
    EXPECT_TRUE(diffColour.changes[0].hotCuesChanged);
}

TEST(StickUpdateDiffTest, NewMemoryCueIsNotALoopChange) {
    StickTrackAnalysis onStick = sampleAnalysis();
    onStick.memoryCues.insert(1, memoryCue(3000));
    const auto diff = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(onStick, sampleAnalysis()));
    ASSERT_EQ(diff.changes.size(), 1);
    EXPECT_TRUE(diff.changes[0].memoryCuesChanged);
    EXPECT_FALSE(diff.changes[0].loopsChanged);
    EXPECT_FALSE(diff.changes[0].hotCuesChanged);
}

TEST(StickUpdateDiffTest, ChangedLoopEndIsALoopChange) {
    StickTrackAnalysis onStick = sampleAnalysis();
    onStick.memoryCues[1].loopEndMs = 10000;
    const auto diff = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(onStick, sampleAnalysis()));
    ASSERT_EQ(diff.changes.size(), 1);
    EXPECT_TRUE(diff.changes[0].loopsChanged);
    EXPECT_FALSE(diff.changes[0].memoryCuesChanged);
}

TEST(StickUpdateDiffTest, ShiftedGridIsAGridChange) {
    StickTrackAnalysis shifted = sampleAnalysis();
    for (auto& beat : shifted.beats) {
        beat.timeMs += 20;
    }
    StickTrackAnalysis tempo = sampleAnalysis();
    tempo.beats[3].bpmx100 = 12900;
    const auto diffShift = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(shifted, sampleAnalysis()));
    const auto diffTempo = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(tempo, sampleAnalysis()));
    ASSERT_EQ(diffShift.changes.size(), 1);
    EXPECT_TRUE(diffShift.changes[0].beatGridChanged);
    EXPECT_FALSE(diffShift.changes[0].hotCuesChanged);
    ASSERT_EQ(diffTempo.changes.size(), 1);
    EXPECT_TRUE(diffTempo.changes[0].beatGridChanged);
}

TEST(StickUpdateDiffTest, UnreadableStickAnalysisIsListed) {
    StickUpdateReaders r = readers(sampleAnalysis(), sampleAnalysis());
    r.readStickAnalysis = [](const StickTrackRef&, int) -> std::optional<StickTrackAnalysis> {
        return std::nullopt;
    };
    const auto diff = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)}, kMixTwoDbId, r);
    EXPECT_TRUE(diff.changes.isEmpty());
    EXPECT_EQ(diff.unreadable, QStringList{QStringLiteral("/Contents/A/t1.mp3")});
}

TEST(StickUpdateDiffTest, TheStickReaderGetsTheOffsetOfTheLibraryFile) {
    StickTrackAnalysis inLibrary = sampleAnalysis();
    inLibrary.timingOffsetMs = 26;
    StickUpdateReaders r = readers(sampleAnalysis(), inLibrary);
    int offsetGiven = -1;
    r.readStickAnalysis = [&offsetGiven](const StickTrackRef&, int timingOffsetMs) {
        offsetGiven = timingOffsetMs;
        return std::optional<StickTrackAnalysis>(sampleAnalysis());
    };
    const auto diff = compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)}, kMixTwoDbId, r);
    EXPECT_EQ(diff.tracksCompared, 1);
    EXPECT_EQ(offsetGiven, 26);
}

StickTrackState hashes(const QString& path, const char* anlz) {
    StickTrackState state;
    state.stickPath = path;
    state.anlzHash = QByteArray(anlz);
    state.cueHash = QByteArray("c");
    return state;
}

// AI-generated (Claude Code). Start of AI-generated text.
// A taken My Tag change records the tag hash of now with the mark Taken: the
// next export does not warn about it again.
TEST(StickUpdateStateTest, ATakenTagChangeRecordsTheTagHashOfNow) {
    const QString a = QStringLiteral("/Contents/A/a.mp3");
    StickTrackDiff diff;
    StickTrackChange change;
    change.stickTrack.stickPath = a;
    change.tagsChanged = true;
    diff.changes.append(change);
    diff.tracksCompared = 1;
    StickUpdateChoice choice;
    StickTakePicks picks;
    picks.tags = true;
    choice.tracks.append({0, picks});
    QHash<QString, StickTrackState> now;
    StickTrackState hashesOfA = hashes(a, "1");
    hashesOfA.tagHash = stickTagHash({{0, QStringLiteral("Genre"), QStringLiteral("House")}});
    now.insert(a, hashesOfA);

    const StickStateRecord record = stickStateAfterUpdate(diff, {}, choice, now);
    ASSERT_EQ(record.tracks.size(), 1);
    EXPECT_EQ(record.tracks[0].mark, StickStateMark::Taken);
    EXPECT_EQ(record.tracks[0].tagHash, hashesOfA.tagHash);
    EXPECT_FALSE(record.tracks[0].tagHash.isEmpty());

    // The check before the next export compares with this record.
    StickStateNow stickNow;
    stickNow.tracks = now;
    EXPECT_TRUE(stickChangesBeforeExport(record.tracks, {}, stickNow).isEmpty());
}
// End of AI-generated text.

TEST(StickUpdateStateTest, TakenAndDeclinedChangesGetTheirMark) {
    const QString a = QStringLiteral("/Contents/A/a.mp3");
    const QString b = QStringLiteral("/Contents/A/b.mp3");
    const QString c = QStringLiteral("/Contents/A/c.mp3");
    StickTrackDiff diff;
    for (const QString& path : {a, b}) {
        StickTrackChange change;
        change.stickTrack.stickPath = path;
        change.hotCuesChanged = true;
        diff.changes.append(change);
    }
    diff.tracksCompared = 3;
    StickUpdateChoice choice;
    StickTakePicks picks;
    picks.hotCues = true;
    choice.tracks.append({0, picks});
    QList<StickHistory> histories(2);
    histories[0].name = QStringLiteral("HISTORY 001");
    histories[1].name = QStringLiteral("HISTORY 002");
    choice.histories = {1};
    QHash<QString, StickTrackState> now;
    now.insert(a, hashes(a, "1"));
    now.insert(b, hashes(b, "2"));
    now.insert(c, hashes(c, "3"));

    const StickStateRecord record = stickStateAfterUpdate(diff, histories, choice, now);
    ASSERT_EQ(record.tracks.size(), 3);
    QHash<QString, StickTrackState> byPath;
    for (const StickTrackState& state : record.tracks) {
        byPath.insert(state.stickPath, state);
    }
    EXPECT_EQ(byPath.value(a).mark, StickStateMark::Taken);
    EXPECT_EQ(byPath.value(a).anlzHash, QByteArray("1"));
    EXPECT_EQ(byPath.value(a).cueHash, QByteArray("c"));
    // The DJ did not tick a part of b.
    EXPECT_EQ(byPath.value(b).mark, StickStateMark::Declined);
    // c had no change: the library has what the stick has.
    EXPECT_EQ(byPath.value(c).mark, StickStateMark::Taken);
    // The DJ saw both histories, also the one not imported.
    EXPECT_EQ(record.historyNames,
            (QStringList{QStringLiteral("HISTORY 001"), QStringLiteral("HISTORY 002")}));
}

// Histories on scratch sticks.

/// Each file below the root with its size and SHA-256.
QMap<QString, QString> snapshot(const QString& root) {
    QMap<QString, QString> result;
    QDirIterator it(root,
            QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden,
            QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QFileInfo info = it.fileInfo();
        QString value = QString::number(info.size());
        if (info.isFile()) {
            QFile file(info.filePath());
            if (file.open(QIODevice::ReadOnly)) {
                value += QLatin1Char(' ') +
                        QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256)
                                .toHex();
            }
        }
        result.insert(QDir(root).relativeFilePath(info.filePath()), value);
    }
    return result;
}

class StickUpdateHistoryTest : public testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(m_stick.isValid());
        ASSERT_TRUE(m_scratch.isValid());
    }

    QString root() const {
        return QDir::cleanPath(m_stick.path());
    }

    QString pdbPath() const {
        return root() + QStringLiteral("/PIONEER/rekordbox/export.pdb");
    }

    /// Three tracks A, B, C and the history "HISTORY 001" with C, A.
    void fillLibrary(DeviceLibraryPlusDb* pDb) {
        m_ids.clear();
        for (const char* name : {"A", "B", "C"}) {
            DlpContent content;
            content.title = QString::fromLatin1(name);
            content.artistId = pDb->findOrAddArtist(QStringLiteral("Artist"));
            content.path = QStringLiteral("/Contents/Artist/%1.mp3").arg(QLatin1String(name));
            content.fileName = content.path.section(QLatin1Char('/'), -1);
            content.fileSize = 1000;
            content.fileType = 1;
            content.masterDbId = m_rowMasterDbId;
            content.masterContentId = 100 + m_ids.size();
            content.dateAdded = QStringLiteral("2026-11-26");
            content.dateCreated = QStringLiteral("2026-11-26");
            m_ids.append(pDb->addContent(content));
        }
        const qint64 history = pDb->addHistory(QStringLiteral("HISTORY 001"));
        pDb->setHistoryContents(history, {m_ids[2], m_ids[0]});
        ASSERT_TRUE(pDb->lastErrorMessage().isEmpty()) << qPrintable(pDb->lastErrorMessage());
    }

    /// A stick with a Device Library Plus only.
    void makePlusStick() {
        QString error;
        auto pDb = DeviceLibraryPlusDb::create(root(), QStringLiteral("STICK"), kMixTwoDbId, &error);
        ASSERT_TRUE(pDb) << qPrintable(error);
        fillLibrary(pDb.get());
        pDb->updateContentCount();
        ASSERT_TRUE(pDb->save(&error)) << qPrintable(error);
    }

    /// Writes `export.pdb`: the library of a scratch Device Library Plus, plus
    /// `extraHistory` (with B, C) when it is not empty: the history that an
    /// older player writes only to the legacy library.
    void writeLegacy(const QString& extraHistory = QString()) {
        QString error;
        auto pDb = DeviceLibraryPlusDb::create(
                QDir::cleanPath(m_scratch.path()), QStringLiteral("STICK"), kMixTwoDbId, &error);
        ASSERT_TRUE(pDb) << qPrintable(error);
        fillLibrary(pDb.get());
        auto library = legacyFromDlp(*pDb, &error);
        ASSERT_TRUE(library) << qPrintable(error);
        if (!extraHistory.isEmpty()) {
            quint32 id = 1;
            for (const auto& history : std::as_const(library->historyPlaylists)) {
                id = qMax(id, history.id + 1);
            }
            library->historyPlaylists.append({id, extraHistory});
            quint32 b = 0;
            quint32 c = 0;
            for (const auto& track : std::as_const(library->tracks)) {
                if (track.title == QStringLiteral("B")) {
                    b = track.id;
                } else if (track.title == QStringLiteral("C")) {
                    c = track.id;
                }
            }
            library->historyEntries.append({id, b, 1});
            library->historyEntries.append({id, c, 2});
        }
        const QByteArray bytes = legacyPdbBytes(*library, &error);
        ASSERT_FALSE(bytes.isEmpty()) << qPrintable(error);
        ASSERT_TRUE(QDir().mkpath(QFileInfo(pdbPath()).path()));
        QFile file(pdbPath());
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        ASSERT_EQ(file.write(bytes), bytes.size());
    }

    static QStringList pathsOf(const StickHistory& history) {
        QStringList paths;
        for (const auto& track : history.tracks) {
            paths.append(track.stickPath);
        }
        return paths;
    }

    QTemporaryDir m_stick;
    QTemporaryDir m_scratch;
    QList<qint64> m_ids;
    /// The masterDbId of the rows that fillLibrary() writes.
    qint64 m_rowMasterDbId = kMixTwoDbId;
};

const QStringList kHistory001Paths = {
        QStringLiteral("/Contents/Artist/C.mp3"),
        QStringLiteral("/Contents/Artist/A.mp3")};

TEST_F(StickUpdateHistoryTest, ReadsTheLegacyHistoriesOfALegacyStick) {
    writeLegacy();
    QString error;
    const auto histories = readStickHistories(root(), {}, &error);
    ASSERT_TRUE(histories) << qPrintable(error);
    ASSERT_EQ(histories->size(), 1);
    EXPECT_EQ(histories->at(0).name, QStringLiteral("HISTORY 001"));
    EXPECT_EQ(histories->at(0).source, StickHistorySource::Legacy);
    EXPECT_EQ(pathsOf(histories->at(0)), kHistory001Paths);
    EXPECT_EQ(histories->at(0).tracks[0].title, QStringLiteral("C"));
}

TEST_F(StickUpdateHistoryTest, ReadsTheHistoriesOfAPlusStick) {
    makePlusStick();
    QString error;
    const auto histories = readStickHistories(root(), {}, &error);
    ASSERT_TRUE(histories) << qPrintable(error);
    ASSERT_EQ(histories->size(), 1);
    EXPECT_EQ(histories->at(0).name, QStringLiteral("HISTORY 001"));
    EXPECT_EQ(histories->at(0).source, StickHistorySource::DeviceLibraryPlus);
    EXPECT_EQ(pathsOf(histories->at(0)), kHistory001Paths);
}

TEST_F(StickUpdateHistoryTest, ReadsBothFormatsAndKeepsTheLegacyOnlyHistory) {
    makePlusStick();
    writeLegacy(QStringLiteral("HISTORY 002"));
    QString error;
    const auto histories = readStickHistories(root(), {}, &error);
    ASSERT_TRUE(histories) << qPrintable(error);
    ASSERT_EQ(histories->size(), 2);
    EXPECT_EQ(histories->at(0).name, QStringLiteral("HISTORY 001"));
    EXPECT_EQ(histories->at(0).source, StickHistorySource::Both);
    EXPECT_EQ(pathsOf(histories->at(0)), kHistory001Paths);
    EXPECT_EQ(histories->at(1).name, QStringLiteral("HISTORY 002"));
    EXPECT_EQ(histories->at(1).source, StickHistorySource::Legacy);
    EXPECT_EQ(pathsOf(histories->at(1)),
            (QStringList{QStringLiteral("/Contents/Artist/B.mp3"),
                    QStringLiteral("/Contents/Artist/C.mp3")}));
}

TEST_F(StickUpdateHistoryTest, SetsTheLibraryTrackOfEachHistoryTrack) {
    makePlusStick();
    QString error;
    const auto histories = readStickHistories(root(),
            [](const StickTrackRef& track) -> std::optional<qint64> {
                if (track.stickPath.endsWith(QStringLiteral("/A.mp3"))) {
                    return 77;
                }
                return std::nullopt;
            },
            &error);
    ASSERT_TRUE(histories) << qPrintable(error);
    ASSERT_EQ(histories->size(), 1);
    ASSERT_EQ(histories->at(0).tracks.size(), 2);
    EXPECT_FALSE(histories->at(0).tracks[0].libraryTrackId.has_value());
    EXPECT_EQ(histories->at(0).tracks[1].libraryTrackId, std::optional<qint64>(77));
}

TEST_F(StickUpdateHistoryTest, ReadingDoesNotChangeTheStick) {
    makePlusStick();
    writeLegacy(QStringLiteral("HISTORY 002"));
    const auto before = snapshot(root());
    QString error;
    const auto histories = readStickHistories(root(), {}, &error);
    EXPECT_TRUE(histories) << qPrintable(error);
    EXPECT_EQ(histories ? histories->size() : 0, 2);
    EXPECT_EQ(snapshot(root()), before);
}

TEST_F(StickUpdateHistoryTest, AStickWithNoLibraryIsAnError) {
    QString error;
    const auto histories = readStickHistories(root(), {}, &error);
    EXPECT_FALSE(histories.has_value());
    EXPECT_FALSE(error.isEmpty());
}

// A new profile has the library ID 0, and a stick that another program
// wrote can have rows with masterDbId 0: the IDs are not the same library.
TEST_F(StickUpdateHistoryTest, AnEmptyLibraryListsEveryStickTrackAsNotInTheLibrary) {
    m_rowMasterDbId = 0;
    makePlusStick();
    QString error;
    const auto tracks = readStickTracks(root(), &error);
    ASSERT_TRUE(tracks) << qPrintable(error);
    ASSERT_EQ(tracks->size(), 3);

    // The readers of an empty library: no track ID, no file, no analysis.
    StickUpdateReaders emptyLibrary;
    emptyLibrary.findLibraryTrack = [](const StickTrackRef&) -> std::optional<qint64> {
        return std::nullopt;
    };
    emptyLibrary.readLibraryAnalysis = [](qint64) -> std::optional<StickTrackAnalysis> {
        return std::nullopt;
    };
    emptyLibrary.readStickAnalysis = [](const StickTrackRef&,
                                             int) -> std::optional<StickTrackAnalysis> {
        return StickTrackAnalysis();
    };
    const qint64 newProfileDbId = 0;
    const auto diff = compareStickWithLibrary(*tracks, newProfileDbId, emptyLibrary);

    EXPECT_EQ(diff.notInLibrary.size(), 3);
    EXPECT_EQ(diff.tracksNotInLibrary, 3);
    EXPECT_TRUE(diff.unreadable.isEmpty()) << qPrintable(diff.unreadable.join(QLatin1Char(' ')));
    const auto items = stickUpdateItems(diff, {});
    EXPECT_EQ(std::count_if(items.cbegin(),
                      items.cend(),
                      [](const StickUpdateItem& item) {
                          return item.kind == StickUpdateItemKind::AddStickTrack;
                      }),
            3);
    const QString summary = stickUpdateSummaryText(QStringLiteral("STICK"), diff, {});
    EXPECT_FALSE(summary.contains(QStringLiteral("no changes"))) << qPrintable(summary);
}

// The update read nothing from a stick at a drive root: "E:/" became "E:",
// the current folder of the drive, and the open of the library failed.
TEST(StickUpdateRootTest, ADriveRootKeepsItsSlashForTheOpen) {
    EXPECT_EQ(stickRootForOpen(QStringLiteral("E:/")), QStringLiteral("E:/"));
    EXPECT_EQ(stickRootForOpen(QStringLiteral("E:")), QStringLiteral("E:/"));
#if defined(Q_OS_WIN)
    EXPECT_EQ(stickRootForOpen(QStringLiteral("E:\\")), QStringLiteral("E:/"));
#endif
    EXPECT_EQ(stickRootForOpen(QStringLiteral("/")), QStringLiteral("/"));
    EXPECT_EQ(stickRootForOpen(QStringLiteral("Z:/scratch/stick/")), QStringLiteral("Z:/scratch/stick"));
    EXPECT_EQ(stickRootForOpen(QStringLiteral("/media/STICK")), QStringLiteral("/media/STICK"));
}
// The warning of the export.

TEST(StickUpdateWarningTest, OnlyChangedFilesAndNewHistoriesAreListed) {
    const QHash<QString, QByteArray> exported = {
            {QStringLiteral("/Contents/a.mp3"), QByteArray("hash-a")},
            {QStringLiteral("/Contents/b.mp3"), QByteArray("hash-b")},
            {QStringLiteral("/Contents/gone.mp3"), QByteArray("hash-g")}};
    const auto current = [](const QString& path) -> QByteArray {
        if (path == QStringLiteral("/Contents/a.mp3")) {
            return QByteArray("hash-a");
        }
        if (path == QStringLiteral("/Contents/b.mp3")) {
            return QByteArray("hash-b2");
        }
        return QByteArray();
    };
    const auto changes = findStickChangesNotTaken(exported,
            current,
            {QStringLiteral("HISTORY 001")},
            {QStringLiteral("HISTORY 001"), QStringLiteral("HISTORY 002")});
    EXPECT_EQ(changes.changedTracks, QStringList{QStringLiteral("/Contents/b.mp3")});
    EXPECT_EQ(changes.newHistories, QStringList{QStringLiteral("HISTORY 002")});
    EXPECT_FALSE(changes.isEmpty());
    const QString text = stickChangesNotTakenText(changes);
    EXPECT_TRUE(text.contains(QStringLiteral("Update from stick"))) << qPrintable(text);
    EXPECT_TRUE(text.contains(QStringLiteral("1"))) << qPrintable(text);
}

TEST(StickUpdateWarningTest, NoChangeGivesNoWarning) {
    const QHash<QString, QByteArray> exported = {
            {QStringLiteral("/Contents/a.mp3"), QByteArray("hash-a")}};
    const auto changes = findStickChangesNotTaken(exported,
            [](const QString&) { return QByteArray("hash-a"); },
            {QStringLiteral("HISTORY 001")},
            {QStringLiteral("HISTORY 001")});
    EXPECT_TRUE(changes.isEmpty());
    EXPECT_TRUE(stickChangesNotTakenText(changes).isEmpty());
}

// The real readers: the ANLZ files that the export writes, the library
// track, and the take.

constexpr int kRate = 44100;

mixxx::audio::FramePos framesAtMs(double ms) {
    return mixxx::audio::FramePos(kRate * ms / 1000.0);
}

/// A 60 s track at 128 BPM from 0.5 s, with hot cue A (a label and a
/// colour), a memory cue at 2 s (the cue point) and a memory loop.
TrackPointer makeLibraryTrack() {
    TrackPointer pTrack(Track::newTemporary());
    pTrack->setAudioProperties(mixxx::audio::ChannelCount(2),
            mixxx::audio::SampleRate(kRate),
            mixxx::audio::Bitrate(),
            mixxx::Duration::fromSeconds(60));
    pTrack->trySetBeats(mixxx::Beats::fromConstTempo(
            mixxx::audio::SampleRate(kRate), framesAtMs(500), mixxx::Bpm(128)));
    const CuePointer pHot = pTrack->createAndAddCue(mixxx::CueType::HotCue,
            0,
            framesAtMs(1234.4),
            mixxx::audio::kInvalidFramePos);
    pHot->setLabel(QStringLiteral("Drop"));
    pHot->setColor(mixxx::RgbColor(0x00ff00));
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            framesAtMs(2000),
            mixxx::audio::kInvalidFramePos);
    pTrack->createAndAddCue(mixxx::CueType::MemoryCue,
            Cue::kNoHotCue,
            framesAtMs(3000),
            framesAtMs(4000));
    pTrack->setMainCuePosition(framesAtMs(2000));
    return pTrack;
}

StickUpdateReaders fixedReaders(
        const StickTrackAnalysis& onStick, const StickTrackAnalysis& inLibrary) {
    return readers(onStick, inLibrary);
}

TEST(StickUpdateRoundTripTest, ExportedAnalysisGivesNoChange) {
    const TrackPointer pTrack = makeLibraryTrack();
    auto data = anlzCuesAndGridFrom(*pTrack, nullptr, nullptr);
    ASSERT_TRUE(data);
    data->stickPath = QStringLiteral("/Contents/A/t1.mp3");
    data->timingOffsetMs = 26;
    QTemporaryDir stick;
    ASSERT_TRUE(stick.isValid());
    const QString analyzePath = QStringLiteral("/PIONEER/USBANLZ/P001/0001/ANLZ0000.DAT");
    const QString folder = QDir::cleanPath(stick.path()) + QStringLiteral("/PIONEER/USBANLZ/P001/0001");
    QString error;
    ASSERT_TRUE(writeAnlzFiles(*data, folder, &error)) << qPrintable(error);

    const auto onStick = readStickAnalysisFiles(stick.path(), analyzePath, 26);
    ASSERT_TRUE(onStick);
    const auto inLibrary = libraryAnalysisOf(*pTrack);
    ASSERT_TRUE(inLibrary);
    EXPECT_EQ(onStick->hotCues.size(), 1);
    EXPECT_EQ(onStick->memoryCues.size(), 2);
    EXPECT_GT(onStick->beats.size(), 100);
    EXPECT_EQ(onStick->hotCues[0].comment, QStringLiteral("Drop"));
    EXPECT_EQ(onStick->beats.size(), inLibrary->beats.size());

    const auto diff = compareStickWithLibrary(
            {stickTrack(1, kMixTwoDbId, 42)}, kMixTwoDbId, fixedReaders(*onStick, *inLibrary));
    EXPECT_EQ(diff.tracksCompared, 1);
    EXPECT_TRUE(diff.changes.isEmpty());
}

// AI-generated (Claude Code). Start of AI-generated text.
// A stick with phrases (a synthetic PSSI section, last in the .EXT file):
// "Update from stick" does not compare phrases yet, and the section changes
// nothing in the compare of the cues and the grid.
// S3 (AI-generated, Claude Code): was PhrasesOnTheStickGiveNoChange; the
// compare now has the phrases.
TEST(StickUpdateRoundTripTest, PhrasesOnTheStickAreAChangeUntilTheLibraryHasThem) {
    const TrackPointer pTrack = makeLibraryTrack();
    auto data = anlzCuesAndGridFrom(*pTrack, nullptr, nullptr);
    ASSERT_TRUE(data);
    data->stickPath = QStringLiteral("/Contents/A/t1.mp3");
    data->timingOffsetMs = 26;
    AnlzPhrases phrases;
    phrases.mood = 1;
    phrases.endBeat = 65;
    AnlzPhrase intro;
    intro.kind = 1;
    intro.beat = 1;
    AnlzPhrase chorus;
    chorus.kind = 5;
    chorus.beat = 33;
    phrases.phrases = {intro, chorus};
    data->phrases = phrases;
    QTemporaryDir stick;
    ASSERT_TRUE(stick.isValid());
    const QString analyzePath = QStringLiteral("/PIONEER/USBANLZ/P001/0001/ANLZ0000.DAT");
    const QString folder = QDir::cleanPath(stick.path()) + QStringLiteral("/PIONEER/USBANLZ/P001/0001");
    QString error;
    ASSERT_TRUE(writeAnlzFiles(*data, folder, &error)) << qPrintable(error);

    const auto onStick = readStickAnalysisFiles(stick.path(), analyzePath, 26);
    ASSERT_TRUE(onStick);
    const auto inLibrary = libraryAnalysisOf(*pTrack);
    ASSERT_TRUE(inLibrary);
    EXPECT_EQ(onStick->hotCues.size(), 1);
    EXPECT_EQ(onStick->memoryCues.size(), 2);
    EXPECT_EQ(onStick->beats.size(), inLibrary->beats.size());
    ASSERT_TRUE(onStick->phrases.has_value());
    EXPECT_EQ(phrases, onStick->phrases->phrases);
    EXPECT_FALSE(inLibrary->phrases.has_value());
    const auto diff = compareStickWithLibrary(
            {stickTrack(1, kMixTwoDbId, 42)}, kMixTwoDbId, fixedReaders(*onStick, *inLibrary));
    EXPECT_EQ(diff.tracksCompared, 1);
    ASSERT_EQ(1, diff.changes.size());
    EXPECT_TRUE(diff.changes.first().phrasesChanged);
    EXPECT_FALSE(diff.changes.first().hotCuesChanged);
    EXPECT_FALSE(diff.changes.first().memoryCuesChanged);
    EXPECT_FALSE(diff.changes.first().beatGridChanged);
    // The library track gets the phrases of the stick: no change.
    pTrack->setStickPhrases(std::make_shared<const AnlzStickPhrases>(*onStick->phrases));
    const auto inLibraryNow = libraryAnalysisOf(*pTrack);
    ASSERT_TRUE(inLibraryNow);
    EXPECT_TRUE(compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            fixedReaders(*onStick, *inLibraryNow))
                        .changes.isEmpty());
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// The phrases in the compare, the rows of the dialog, the take
// and the record marks.

AnlzStickPhrases phrasesOf(quint16 mood, std::initializer_list<std::pair<quint16, quint16>> kindBeats) {
    AnlzStickPhrases stick;
    stick.phrases.mood = mood;
    for (const auto& kindBeat : kindBeats) {
        AnlzPhrase phrase;
        phrase.kind = kindBeat.first;
        phrase.beat = kindBeat.second;
        stick.phrases.phrases.append(phrase);
    }
    stick.phrases.endBeat = 4;
    // The grid of sampleAnalysis().
    stick.gridMs = {100, 569, 1038, 1506};
    return stick;
}

TEST(StickUpdateDiffTest, PhrasesOnTheStickAndNoneInTheLibraryAreAPhraseChange) {
    StickTrackAnalysis onStick = sampleAnalysis();
    onStick.phrases = phrasesOf(1, {{1, 1}, {5, 3}});
    const auto diff = compareStickWithLibrary(
            {stickTrack(1, kMixTwoDbId, 42)}, kMixTwoDbId, readers(onStick, sampleAnalysis()));
    ASSERT_EQ(1, diff.changes.size());
    const StickTrackChange& change = diff.changes.first();
    EXPECT_TRUE(change.phrasesChanged);
    EXPECT_FALSE(change.hotCuesChanged);
    EXPECT_FALSE(change.beatGridChanged);
    ASSERT_TRUE(change.onStick.phrases.has_value());

    const QList<StickUpdateItem> items = stickUpdateItems(diff, {});
    ASSERT_EQ(1, items.size());
    EXPECT_EQ(StickUpdateItemKind::Phrases, items.first().kind);
    EXPECT_EQ(QStringLiteral("Phrases: 2 on the stick (High), none in the library"),
            items.first().text);
    EXPECT_TRUE(items.first().tickedAtStart);
    const StickUpdateChoice choice = stickUpdateChoice(items, {true});
    ASSERT_EQ(1, choice.tracks.size());
    EXPECT_TRUE(choice.tracks.first().second.phrases);
    EXPECT_TRUE(choice.tracks.first().second.any());
}

TEST(StickUpdateDiffTest, OtherPhrasesInTheLibraryAreAPhraseChange) {
    StickTrackAnalysis onStick = sampleAnalysis();
    onStick.phrases = phrasesOf(1, {{1, 1}, {5, 3}});
    StickTrackAnalysis inLibrary = sampleAnalysis();
    inLibrary.phrases = phrasesOf(2, {{1, 1}, {9, 2}, {10, 4}});
    const auto diff = compareStickWithLibrary(
            {stickTrack(1, kMixTwoDbId, 42)}, kMixTwoDbId, readers(onStick, inLibrary));
    ASSERT_EQ(1, diff.changes.size());
    EXPECT_TRUE(diff.changes.first().phrasesChanged);
    const QList<StickUpdateItem> items = stickUpdateItems(diff, {});
    ASSERT_EQ(1, items.size());
    EXPECT_EQ(QStringLiteral("Phrases: 2 on the stick (High), 3 in the library (Mid)"),
            items.first().text);
}

TEST(StickUpdateDiffTest, TheSamePhrasesOrNoneOnTheStickAreNoChange) {
    StickTrackAnalysis withPhrases = sampleAnalysis();
    withPhrases.phrases = phrasesOf(1, {{1, 1}, {5, 3}});
    EXPECT_TRUE(compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(withPhrases, withPhrases))
                        .changes.isEmpty());
    // The stick has no phrases (rekordbox did not analyse them): the
    // library keeps its phrases, no change.
    EXPECT_TRUE(compareStickWithLibrary({stickTrack(1, kMixTwoDbId, 42)},
            kMixTwoDbId,
            readers(sampleAnalysis(), withPhrases))
                        .changes.isEmpty());
}

TEST(StickUpdateTakeTest, TakesThePhrasesOnlyWhenTicked) {
    StickTrackAnalysis onStick = sampleAnalysis();
    onStick.phrases = phrasesOf(1, {{1, 1}, {5, 3}});
    const TrackPointer pTrack = makeLibraryTrack();
    StickTakePicks hotCuesOnly;
    hotCuesOnly.hotCues = true;
    applyStickAnalysis(pTrack.get(), onStick, hotCuesOnly);
    EXPECT_FALSE(pTrack->getStickPhrases());
    StickTakePicks picks;
    picks.phrases = true;
    applyStickAnalysis(pTrack.get(), onStick, picks);
    ASSERT_TRUE(pTrack->getStickPhrases());
    EXPECT_EQ(*onStick.phrases, *pTrack->getStickPhrases());
}

TEST(StickUpdateStateTest, ATakenPhraseChangeIsMarkedTaken) {
    const QString a = QStringLiteral("/Contents/A/a.mp3");
    StickTrackDiff diff;
    StickTrackChange change;
    change.stickTrack.stickPath = a;
    change.phrasesChanged = true;
    diff.changes.append(change);
    StickUpdateChoice choice;
    StickTakePicks picks;
    picks.phrases = true;
    choice.tracks.append({0, picks});
    QHash<QString, StickTrackState> now;
    now.insert(a, hashes(a, "1"));
    const StickStateRecord record = stickStateAfterUpdate(diff, {}, choice, now);
    ASSERT_EQ(1, record.tracks.size());
    EXPECT_EQ(StickStateMark::Taken, record.tracks.first().mark);
}
// End of AI-generated text.

TEST(StickUpdateRoundTripTest, AMissingAnalysisFileIsNoAnalysis) {
    QTemporaryDir stick;
    ASSERT_TRUE(stick.isValid());
    EXPECT_FALSE(readStickAnalysisFiles(
            stick.path(), QStringLiteral("/PIONEER/USBANLZ/P001/0001/ANLZ0000.DAT"), 0));
}

TEST(StickUpdateDiffTest, ColourRatingAndCommentOfTheRowAreChanges) {
    StickTrackRef track = stickTrack(1, kMixTwoDbId, 42);
    track.colorId = 2;
    track.rating = 4;
    track.comment = QStringLiteral("Peak time");
    StickTrackAnalysis inLibrary = sampleAnalysis();
    inLibrary.hasTrackFields = true;
    const auto diff = compareStickWithLibrary(
            {track}, kMixTwoDbId, readers(sampleAnalysis(), inLibrary));
    ASSERT_EQ(diff.changes.size(), 1);
    const StickTrackChange& change = diff.changes[0];
    EXPECT_TRUE(change.colorChanged);
    EXPECT_TRUE(change.ratingChanged);
    EXPECT_TRUE(change.commentChanged);
    EXPECT_FALSE(change.hotCuesChanged);
    EXPECT_FALSE(change.beatGridChanged);
    EXPECT_EQ(change.onStick.rating, 4);
}

TEST(StickUpdateTakeTest, TakesOnlyTheTickedParts) {
    const TrackPointer pTrack = makeLibraryTrack();
    auto onStick = libraryAnalysisOf(*pTrack);
    ASSERT_TRUE(onStick);
    const auto before = *onStick;
    onStick->hotCues[0].timeMs = 5000;
    onStick->hotCues.append(hotCue(2, 7000));
    for (auto& beat : onStick->beats) {
        beat.timeMs -= 20;
    }
    onStick->rating = 4;
    onStick->comment = QStringLiteral("From the stick");
    StickTakePicks picks;
    picks.hotCues = true;
    picks.rating = true;
    const auto result = applyStickAnalysis(pTrack.get(), *onStick, picks);
    EXPECT_FALSE(result.beatGridRefused);

    const auto after = libraryAnalysisOf(*pTrack);
    ASSERT_TRUE(after);
    ASSERT_EQ(after->hotCues.size(), 2);
    EXPECT_NEAR(after->hotCues[0].timeMs, 5000, 1);
    EXPECT_EQ(after->hotCues[0].comment, QStringLiteral("Drop"));
    EXPECT_NEAR(after->hotCues[1].timeMs, 7000, 1);
    EXPECT_EQ(after->rating, 4);
    EXPECT_EQ(after->comment, before.comment);
    ASSERT_EQ(after->beats.size(), before.beats.size());
    EXPECT_EQ(after->beats[0].timeMs, before.beats[0].timeMs);
    EXPECT_EQ(after->memoryCues.size(), before.memoryCues.size());
}

TEST(StickUpdateTakeTest, TakenCuesGiveNoChangeAfterwards) {
    const TrackPointer pTrack = makeLibraryTrack();
    auto onStick = libraryAnalysisOf(*pTrack);
    ASSERT_TRUE(onStick);
    onStick->hotCues.clear();
    onStick->hotCues.append(hotCue(3, 9000));
    // A hot cue on a stick always has a colour.
    onStick->hotCues[0].color = qRgb(0x30, 0x5a, 0xff);
    onStick->memoryCues = {memoryCue(1500), memoryCue(2500), memoryCue(10000, 12000)};
    onStick->colorId = 5;
    onStick->comment = QStringLiteral("Warm up");
    StickTakePicks picks;
    picks.hotCues = true;
    picks.memoryCues = true;
    picks.loops = true;
    picks.color = true;
    picks.comment = true;
    applyStickAnalysis(pTrack.get(), *onStick, picks);
    const auto after = libraryAnalysisOf(*pTrack);
    ASSERT_TRUE(after);
    const auto diff = compareStickWithLibrary(
            {stickTrack(1, kMixTwoDbId, 42)}, kMixTwoDbId, fixedReaders(*onStick, *after));
    EXPECT_EQ(diff.tracksCompared, 1);
    EXPECT_TRUE(diff.changes.isEmpty());
    // The first memory cue is the cue point.
    EXPECT_NEAR(pTrack->getMainCuePosition().value(), framesAtMs(1500).value(), 1);
}

TEST(StickUpdateTakeTest, TakesTheBeatGrid) {
    const TrackPointer pTrack = makeLibraryTrack();
    auto onStick = libraryAnalysisOf(*pTrack);
    ASSERT_TRUE(onStick);
    for (auto& beat : onStick->beats) {
        beat.timeMs -= 20;
    }
    StickTakePicks picks;
    picks.beatGrid = true;
    EXPECT_FALSE(applyStickAnalysis(pTrack.get(), *onStick, picks).beatGridRefused);
    const auto after = libraryAnalysisOf(*pTrack);
    ASSERT_TRUE(after);
    ASSERT_FALSE(after->beats.isEmpty());
    EXPECT_NEAR(after->beats[0].timeMs, onStick->beats[0].timeMs, 1);
    EXPECT_EQ(after->beats[0].bpmx100, 12800);
    // The library now has the grid of the stick.
    const auto diff = compareStickWithLibrary(
            {stickTrack(1, kMixTwoDbId, 42)}, kMixTwoDbId, fixedReaders(*onStick, *after));
    EXPECT_TRUE(diff.changes.isEmpty());
}

// The dialog.

TEST(StickUpdateDialogTest, RowsAndTicksGiveTheChoice) {
    StickTrackDiff diff;
    StickTrackChange change;
    change.hotCuesChanged = true;
    change.beatGridChanged = true;
    change.onStick = sampleAnalysis();
    change.inLibrary = sampleAnalysis();
    diff.changes = {change};
    StickHistory history;
    history.name = QStringLiteral("HISTORY 001");
    history.tracks = {StickHistoryTrack{QStringLiteral("A"), {}, QStringLiteral("/a.mp3"), 7},
            StickHistoryTrack{QStringLiteral("B"), {}, QStringLiteral("/b.mp3"), std::nullopt}};
    const auto items = stickUpdateItems(diff, {history});
    ASSERT_EQ(items.size(), 4);
    EXPECT_EQ(items[0].kind, StickUpdateItemKind::HotCues);
    EXPECT_EQ(items[1].kind, StickUpdateItemKind::BeatGrid);
    EXPECT_EQ(items[2].kind, StickUpdateItemKind::History);
    EXPECT_TRUE(items[2].text.contains(QStringLiteral("HISTORY 001"))) << qPrintable(items[2].text);
    EXPECT_EQ(items[3].kind, StickUpdateItemKind::AddHistoryTracks);
    EXPECT_TRUE(items[0].tickedAtStart);
    EXPECT_FALSE(items[3].tickedAtStart);

    const auto choice = stickUpdateChoice(items, {true, false, true, true});
    ASSERT_EQ(choice.tracks.size(), 1);
    EXPECT_EQ(choice.tracks[0].first, 0);
    EXPECT_TRUE(choice.tracks[0].second.hotCues);
    EXPECT_FALSE(choice.tracks[0].second.beatGrid);
    EXPECT_EQ(choice.histories, QList<int>{0});
    EXPECT_EQ(choice.addTracksOfHistories, QList<int>{0});

    // "Add" counts only with its history; no tick gives no choice.
    const auto noHistory = stickUpdateChoice(items, {false, false, false, true});
    EXPECT_TRUE(noHistory.isEmpty());
    EXPECT_TRUE(noHistory.addTracksOfHistories.isEmpty());
}

TEST(StickUpdateDialogTest, TracksNotInTheLibraryGetAnAddRow) {
    StickTrackDiff diff;
    diff.notInLibrary = {stickTrack(1, kOtherDbId, 0), stickTrack(2, kOtherDbId, 0)};
    diff.tracksNotInLibrary = 2;
    const auto items = stickUpdateItems(diff, {});
    ASSERT_EQ(items.size(), 2);
    EXPECT_EQ(items[0].kind, StickUpdateItemKind::AddStickTrack);
    EXPECT_EQ(items[1].index, 1);
    EXPECT_FALSE(items[0].tickedAtStart);
    EXPECT_TRUE(items[1].text.contains(QStringLiteral("Track 2"))) << qPrintable(items[1].text);

    const auto choice = stickUpdateChoice(items, {false, true});
    EXPECT_FALSE(choice.isEmpty());
    EXPECT_EQ(choice.addStickTracks, QList<int>{1});
    EXPECT_TRUE(stickUpdateChoice(items, {false, false}).isEmpty());
}

TEST(StickUpdateDialogTest, TheSummaryNamesTheTracksThatAreNotInTheLibrary) {
    StickTrackDiff diff;
    for (int i = 1; i <= 11; ++i) {
        diff.notInLibrary.append(stickTrack(i, kOtherDbId, 0));
    }
    diff.tracksNotInLibrary = 11;
    diff.tracksCompared = 1;
    const QString summary = stickUpdateSummaryText(QStringLiteral("STICK"), diff, {});
    EXPECT_FALSE(summary.contains(QStringLiteral("no changes"))) << qPrintable(summary);
    EXPECT_TRUE(summary.contains(QStringLiteral("11"))) << qPrintable(summary);
    EXPECT_TRUE(summary.contains(QStringLiteral("not in your library"))) << qPrintable(summary);

    // A stick with nothing new still says so.
    StickTrackDiff same;
    same.tracksCompared = 12;
    EXPECT_TRUE(stickUpdateSummaryText(QStringLiteral("STICK"), same, {})
                    .contains(QStringLiteral("no changes")));
}

TEST(StickUpdateDialogTest, AUsedPlaylistNameGetsANumber) {
    const QSet<QString> used = {QStringLiteral("STICK HISTORY 001"),
            QStringLiteral("STICK HISTORY 001 (2)")};
    EXPECT_EQ(stickHistoryPlaylistName(QStringLiteral("STICK"),
                      QStringLiteral("HISTORY 001"),
                      [&](const QString& name) { return used.contains(name); }),
            QStringLiteral("STICK HISTORY 001 (3)"));
    EXPECT_EQ(stickHistoryPlaylistName(QString(), QStringLiteral("HISTORY 002"), {}),
            QStringLiteral("HISTORY 002"));
}

TEST(StickUpdateDialogTest, TheFileCheckGivesTheTrackId) {
    QTemporaryDir stick;
    ASSERT_TRUE(stick.isValid());
    ASSERT_TRUE(QDir().mkpath(stick.path() + QStringLiteral("/Contents")));
    QFile file(stick.path() + QStringLiteral("/Contents/a.mp3"));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("12345");
    file.close();
    const auto match = dlpFileNameAndSizeMatch(stick.path(), [](qint64 size) {
        QList<LibraryFileRef> files;
        if (size == 5) {
            files.append({QStringLiteral("C:/Music/a.mp3"), QStringLiteral("a.mp3"), 42});
        }
        return files;
    });
    const auto found = match(QStringLiteral("/Contents/a.mp3"));
    ASSERT_TRUE(found);
    EXPECT_EQ(found->trackId, 42);
    EXPECT_FALSE(match(QStringLiteral("/Contents/b.mp3")));
}

} // namespace
} // namespace mixxx::rekordbox
// End of AI-generated text.
