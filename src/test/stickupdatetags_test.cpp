// AI-generated (Hermes implementer subagent). Start of AI-generated text.
// Mix Two: My Tag in "Update from stick": the stick read, the
// compare, the dialog rows, the record marks and the take into the library.
#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <string>

#include "database/mixxxdb.h"
#include "database/schemamanager.h"
#include "library/dao/tagdao.h"
#include "library/rekordbox/devicelibraryplusdb.h"
#include "library/rekordbox/stickupdate.h"
#include "library/tags/tagimport.h"
#include "test/mixxxdbtest.h"

namespace mixxx::rekordbox {
namespace {

constexpr qint64 kMixTwoDbId = 1234;

StickTag tag(int level, const QString& levelName, const QString& name) {
    return StickTag{level, levelName, name};
}

/// "0 Genre/House|2 Situation/Peak Time" (level, level name, tag name).
std::string tagsText(const QList<StickTag>& tags) {
    QStringList parts;
    for (const StickTag& item : tags) {
        parts.append(QStringLiteral("%1 %2/%3").arg(item.level).arg(item.levelName, item.name));
    }
    return parts.join(QLatin1Char('|')).toStdString();
}

std::string str(const QString& text) {
    return text.toStdString();
}

/// The levels of a library with rekordbox's first three categories and a
/// fourth level.
QList<StickTagLevel> libraryLevels() {
    return {
            {QStringLiteral("Genre"), {QStringLiteral("House"), QStringLiteral("Techno")}},
            {QStringLiteral("Components"), {QStringLiteral("Vocal")}},
            {QStringLiteral("Situation"), {QStringLiteral("Main Floor")}},
            {QStringLiteral("Level 4"), {}},
    };
}

/// A stick track of Mix Two (own master IDs) with these My Tags.
StickTrackRef stickTrackWithTags(const QList<StickTag>& tags) {
    StickTrackRef track;
    track.contentId = 7;
    track.title = QStringLiteral("Tagged");
    track.stickPath = QStringLiteral("/Contents/A/tagged.mp3");
    track.analyzePath = QStringLiteral("/PIONEER/USBANLZ/P000/7/ANLZ0000.DAT");
    track.fileSize = 1000;
    track.masterDbId = kMixTwoDbId;
    track.masterContentId = 42;
    track.hasMyTags = true;
    track.myTags = tags;
    return track;
}

/// Readers with the same analysis on both sides, so that only the tags
/// can differ.
StickUpdateReaders readersWithLibraryTags(const QList<StickTag>& inLibrary) {
    StickTrackAnalysis analysis;
    analysis.hotCues = {AnlzCue{}};
    analysis.hotCues[0].hotCue = 1;
    analysis.hotCues[0].timeMs = 1000;
    StickUpdateReaders readers;
    readers.readStickAnalysis = [analysis](const StickTrackRef&, int) { return analysis; };
    readers.readLibraryAnalysis = [analysis](qint64) { return analysis; };
    readers.findLibraryTrack = [](const StickTrackRef&) { return std::optional<qint64>(); };
    readers.readLibraryTags = [inLibrary](qint64 trackId) {
        return trackId == 42 ? inLibrary : QList<StickTag>();
    };
    readers.libraryTagLevels = libraryLevels();
    return readers;
}

/// The My Tag rows as rekordbox wrote them on a real stick (IDs, parents,
/// sequenceNo), added out of their order.
QList<StickMyTagRow> stickStyleRows() {
    return {
            {1, 0, 0, QStringLiteral("Genre")},
            {2, 0, 1, QStringLiteral("Components")},
            {3, 0, 2, QStringLiteral("Situation")},
            {4, 0, 3, QStringLiteral("Untitled Column")},
            {166412561, 1, 2, QStringLiteral("Techno")},
            {3029741607, 1, 0, QStringLiteral("Acid House")},
            {276215682, 1, 1, QStringLiteral("Deep House")},
            {747317176, 2, 1, QStringLiteral("Vocal")},
            {2700525531, 3, 6, QStringLiteral("Peak Time")},
            {2144994683, 4, 0, QStringLiteral("My Comment")},
    };
}

} // namespace

TEST(StickUpdateTagsTest, MyTagRowsGiveTheTagsOfEachContentInOrder) {
    const QList<QPair<qint64, qint64>> links = {
            {166412561, 10},
            {2700525531, 10},
            {276215682, 10},
            {747317176, 10},
            {2144994683, 11},
    };
    const auto byContent = stickMyTagsByContent(stickStyleRows(), links);
    EXPECT_EQ(byContent.size(), 2);
    EXPECT_EQ(tagsText(byContent.value(10)),
            "0 Genre/Deep House|0 Genre/Techno|1 Components/Vocal|2 Situation/Peak Time");
    EXPECT_EQ(tagsText(byContent.value(11)), "3 Untitled Column/My Comment");
    EXPECT_FALSE(byContent.contains(12));
    EXPECT_EQ(str(stickTagCells(byContent.value(10)).join(QLatin1Char('|'))),
            "Deep House, Techno|Vocal|Peak Time|");
    EXPECT_EQ(str(stickTagCells({}).join(QLatin1Char('|'))), "|||");
}

TEST(StickUpdateTagsTest, TheTextOfTagsNamesEachLevel) {
    EXPECT_EQ(str(stickTagsText({tag(0, "Genre", "Deep House"),
                      tag(0, "Genre", "Techno"),
                      tag(2, "Situation", "Peak Time")})),
            "Genre: Deep House, Techno; Situation: Peak Time");
    EXPECT_EQ(str(stickTagsText({})), "no tags");
}

// A tag that differs is a tag change; a stick tag that the level does not
// have is a new tag (a tag of another level with the same name does not
// count).
TEST(StickUpdateTagsTest, ADifferentTagIsATagChangeAndANewTag) {
    const QList<StickTag> onStick = {tag(0, "Genre", "Techno"),
            tag(2, "Situation", "Peak Time"),
            tag(3, "Untitled Column", "Vocal")};
    const QList<StickTag> inLibrary = {tag(0, "Genre", "House")};
    const StickTrackDiff diff = compareStickWithLibrary(
            {stickTrackWithTags(onStick)}, kMixTwoDbId, readersWithLibraryTags(inLibrary));
    EXPECT_EQ(diff.tracksCompared, 1);
    ASSERT_EQ(diff.changes.size(), 1);
    const StickTrackChange& change = diff.changes[0];
    EXPECT_TRUE(change.tagsChanged);
    EXPECT_FALSE(change.hotCuesChanged || change.memoryCuesChanged || change.loopsChanged ||
            change.beatGridChanged || change.colorChanged || change.ratingChanged ||
            change.commentChanged);
    EXPECT_EQ(change.libraryTrackId, 42);
    EXPECT_EQ(tagsText(change.tagsOnStick), tagsText(onStick));
    EXPECT_EQ(tagsText(change.tagsInLibrary), tagsText(inLibrary));
    EXPECT_EQ(tagsText(change.newTags), "2 Situation/Peak Time|3 Untitled Column/Vocal");
}

// The same tags in another order or with other capitals are no change.
TEST(StickUpdateTagsTest, TheSameTagsWithOtherCapitalsAreNoChange) {
    const QList<StickTag> onStick = {
            tag(1, "Components", "VOCAL"), tag(0, "Genre", "techno"), tag(0, "Genre", "House")};
    const QList<StickTag> inLibrary = {
            tag(0, "Genre", "House"), tag(0, "Genre", "Techno"), tag(1, "Components", "Vocal")};
    const StickTrackDiff diff = compareStickWithLibrary(
            {stickTrackWithTags(onStick)}, kMixTwoDbId, readersWithLibraryTags(inLibrary));
    EXPECT_EQ(diff.tracksCompared, 1);
    EXPECT_TRUE(diff.changes.isEmpty());
}

// A tag that only the library has is a change too (take removes it).
TEST(StickUpdateTagsTest, ATagThatOnlyTheLibraryHasIsAChange) {
    const QList<StickTag> inLibrary = {tag(0, "Genre", "House"), tag(1, "Components", "Vocal")};
    const StickTrackDiff diff = compareStickWithLibrary({stickTrackWithTags(
                                                                {tag(0, "Genre", "House")})},
            kMixTwoDbId,
            readersWithLibraryTags(inLibrary));
    ASSERT_EQ(diff.changes.size(), 1);
    EXPECT_TRUE(diff.changes[0].tagsChanged);
    EXPECT_TRUE(diff.changes[0].newTags.isEmpty());
}

// A stick without My Tag (legacy only) gives no tag change, also when the
// library track has tags.
TEST(StickUpdateTagsTest, AStickWithoutMyTagGivesNoTagChange) {
    StickTrackRef track = stickTrackWithTags({});
    track.hasMyTags = false;
    const StickTrackDiff diff = compareStickWithLibrary(
            {track}, kMixTwoDbId, readersWithLibraryTags({tag(0, "Genre", "House")}));
    EXPECT_EQ(diff.tracksCompared, 1);
    EXPECT_TRUE(diff.changes.isEmpty());
}

// The dialog has a "Tags" row with the stick's and the library's tags and
// the new tags; its tick takes the tags; the record marks follow the tick
// as for cues.
TEST(StickUpdateTagsTest, TheTagsRowGivesTheChoiceAndTheMark) {
    const QList<StickTag> onStick = {tag(0, "Genre", "Techno"), tag(2, "Situation", "Peak Time")};
    const StickTrackDiff diff =
            compareStickWithLibrary({stickTrackWithTags(onStick)},
                    kMixTwoDbId,
                    readersWithLibraryTags({tag(0, "Genre", "House")}));
    ASSERT_EQ(diff.changes.size(), 1);
    const QList<StickUpdateItem> items = stickUpdateItems(diff, {});
    ASSERT_EQ(items.size(), 1);
    EXPECT_EQ(items[0].kind, StickUpdateItemKind::Tags);
    EXPECT_EQ(items[0].index, 0);
    EXPECT_TRUE(items[0].tickedAtStart);
    EXPECT_EQ(str(items[0].text),
            "Tags: Genre: Techno; Situation: Peak Time on the stick, Genre: House in "
            "the library (new tag: Situation: Peak Time)");

    const StickUpdateChoice taken = stickUpdateChoice(items, {true});
    ASSERT_EQ(taken.tracks.size(), 1);
    EXPECT_TRUE(taken.tracks[0].second.tags);
    EXPECT_TRUE(taken.tracks[0].second.any());
    const StickUpdateChoice declined = stickUpdateChoice(items, {false});
    EXPECT_TRUE(declined.tracks.isEmpty());

    StickTrackState state;
    state.anlzHash = QByteArray("anlz");
    const QHash<QString, StickTrackState> hashesNow = {
            {QStringLiteral("/Contents/A/tagged.mp3"), state}};
    const StickStateRecord takenRecord = stickStateAfterUpdate(diff, {}, taken, hashesNow);
    ASSERT_EQ(takenRecord.tracks.size(), 1);
    EXPECT_EQ(takenRecord.tracks[0].mark, StickStateMark::Taken);
    const StickStateRecord declinedRecord = stickStateAfterUpdate(diff, {}, declined, hashesNow);
    ASSERT_EQ(declinedRecord.tracks.size(), 1);
    EXPECT_EQ(declinedRecord.tracks[0].mark, StickStateMark::Declined);
}

// readStickTracks() gives the My Tags of each track of a Plus stick whose
// rows have the shape that rekordbox writes.
TEST(StickUpdateTagsStickTest, ReadStickTracksGivesTheMyTagsOfAPlusStick) {
    QTemporaryDir stick;
    ASSERT_TRUE(stick.isValid());
    QString error;
    auto pDb = DeviceLibraryPlusDb::create(
            stick.path(), QStringLiteral("TEST STICK"), kMixTwoDbId, &error);
    ASSERT_TRUE(pDb) << error.toStdString();
    QList<qint64> ids;
    for (int i = 1; i <= 2; ++i) {
        DlpContent content;
        content.title = QStringLiteral("Track %1").arg(i);
        content.artistId = pDb->findOrAddArtist(QStringLiteral("Artist"));
        content.path = QStringLiteral("/Contents/Artist/t%1.mp3").arg(i);
        content.fileName = QStringLiteral("t%1.mp3").arg(i);
        content.fileType = 1;
        content.dateAdded = QStringLiteral("2026-12-02");
        content.dateCreated = QStringLiteral("2026-12-02");
        content.analysisDataFilePath =
                QStringLiteral("/PIONEER/USBANLZ/P00%1/0000000%1/ANLZ0000.DAT").arg(i);
        const qint64 id = pDb->addContent(content);
        ASSERT_GT(id, 0);
        ids.append(id);
    }
    for (const StickMyTagRow& row : stickStyleRows()) {
        DlpMyTag myTag;
        myTag.id = row.id;
        myTag.parentId = row.parentId;
        myTag.sequenceNo = row.sequenceNo;
        myTag.name = row.name;
        myTag.attribute = row.parentId == 0 ? 1 : 0;
        ASSERT_EQ(pDb->addMyTag(myTag), row.id);
    }
    pDb->setMyTagContents(ids[0], {166412561, 276215682, 747317176, 2700525531});
    pDb->updateContentCount();
    ASSERT_TRUE(pDb->save(&error)) << error.toStdString();
    pDb.reset();

    const auto tracks = readStickTracks(stick.path(), &error);
    ASSERT_TRUE(tracks) << error.toStdString();
    ASSERT_EQ(tracks->size(), 2);
    EXPECT_TRUE((*tracks)[0].hasMyTags);
    EXPECT_EQ(tagsText((*tracks)[0].myTags),
            "0 Genre/Deep House|0 Genre/Techno|1 Components/Vocal|2 Situation/Peak Time");
    EXPECT_TRUE((*tracks)[1].hasMyTags);
    EXPECT_TRUE((*tracks)[1].myTags.isEmpty());
}

// AI-generated (Claude Code). Start of AI-generated text.
// readStickTracks() gives the My Tags of each track of a legacy-only stick
// from exportExt.pdb, by the track IDs of export.pdb.
TEST(StickUpdateTagsStickTest, ReadStickTracksGivesTheMyTagsOfALegacyStick) {
    QTemporaryDir stick;
    ASSERT_TRUE(stick.isValid());
    LegacyLibrary library;
    LegacyTrack tagged;
    tagged.id = 7;
    tagged.title = QStringLiteral("Tagged");
    tagged.filePath = QStringLiteral("/Contents/a.mp3");
    tagged.fileName = QStringLiteral("a.mp3");
    LegacyTrack plain = tagged;
    plain.id = 8;
    plain.title = QStringLiteral("Plain");
    plain.filePath = QStringLiteral("/Contents/b.mp3");
    plain.fileName = QStringLiteral("b.mp3");
    library.tracks = {tagged, plain};
    library.tags = {
            LegacyTag{1, 0, 0, QStringLiteral("Genre")},
            LegacyTag{2, 0, 1, QStringLiteral("Situation")},
            LegacyTag{3029741607u, 1, 0, QStringLiteral("Techno")},
            LegacyTag{2700525531u, 2, 0, QStringLiteral("Peak Time")},
    };
    library.tagLinks = {{7, 2700525531u}, {7, 3029741607u}};
    QString error;
    const QDir folder(stick.filePath(QStringLiteral("PIONEER/rekordbox")));
    ASSERT_TRUE(QDir().mkpath(folder.path()));
    const auto write = [&](const QString& name, const QByteArray& bytes) {
        ASSERT_FALSE(bytes.isEmpty()) << error.toStdString();
        QFile file(folder.filePath(name));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        ASSERT_EQ(file.write(bytes), bytes.size());
    };
    write(QStringLiteral("export.pdb"), legacyPdbBytes(library, &error));
    write(QStringLiteral("exportExt.pdb"), legacyExtPdbBytes(library, &error));

    const auto tracks = readStickTracks(stick.path(), &error);
    ASSERT_TRUE(tracks) << error.toStdString();
    ASSERT_EQ(tracks->size(), 2);
    for (const StickTrackRef& track : *tracks) {
        EXPECT_TRUE(track.hasMyTags);
        EXPECT_EQ(tagsText(track.myTags),
                track.title == QStringLiteral("Tagged")
                        ? "0 Genre/Techno|1 Situation/Peak Time"
                        : "");
    }
}
// End of AI-generated text.

namespace {

TrackId trackId(int id) {
    return TrackId(QVariant(id));
}

class StickUpdateTagsTakeTest : public MixxxDbTest {
  protected:
    void SetUp() override {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        MixxxDb::kRequiredSchemaVersion, MixxxDb::kDefaultSchemaFile));
        m_dao.initialize(dbConnection());
    }

    int levelAt(int position) const {
        const QList<TagLevel> levels = m_dao.levels();
        return position < levels.size() ? levels[position].id : -1;
    }

    /// The tag names of a level, in their order.
    std::string tagNames(int levelId) const {
        QStringList names;
        for (const Tag& item : m_dao.tags(levelId)) {
            names.append(item.name);
        }
        return names.join(QLatin1Char('|')).toStdString();
    }

    /// The tag names of a track, level by level, tag by tag.
    std::string trackTagNames(int id) const {
        QStringList names;
        for (const Tag& item : m_dao.tagsOfTrack(trackId(id))) {
            names.append(item.name);
        }
        names.sort();
        return names.join(QLatin1Char('|')).toStdString();
    }

    TagDao m_dao;
};

} // namespace

// The library side gives its first four levels and the tags of each track.
TEST_F(StickUpdateTagsTakeTest, TheLibrarySideGivesTheLevelsAndTheTagsOfEachTrack) {
    const int house = m_dao.createTag(levelAt(0), QStringLiteral("House"));
    const int vocal = m_dao.createTag(levelAt(1), QStringLiteral("Vocal"));
    const int extra = m_dao.createLevel(QStringLiteral("Extra"));
    const int beyond = m_dao.createTag(extra, QStringLiteral("Beyond"));
    ASSERT_GT(house, 0);
    ASSERT_GT(vocal, 0);
    ASSERT_GT(beyond, 0);
    ASSERT_TRUE(m_dao.setTrackTag({trackId(1)}, vocal, true));
    ASSERT_TRUE(m_dao.setTrackTag({trackId(1)}, house, true));
    ASSERT_TRUE(m_dao.setTrackTag({trackId(1), trackId(2)}, beyond, true));

    const QList<StickTagLevel> levels = stickTagLevelsOf(m_dao);
    ASSERT_EQ(levels.size(), 4);
    EXPECT_EQ(str(levels[0].name), "Genre");
    EXPECT_EQ(str(levels[0].tags.join(QLatin1Char('|'))), "House");
    EXPECT_EQ(str(levels[1].tags.join(QLatin1Char('|'))), "Vocal");

    const auto byTrack = libraryTagsByTrack(m_dao);
    EXPECT_EQ(tagsText(byTrack.value(1)), "0 Genre/House|1 Components/Vocal");
    // Level 5 is not compared: track 2 has no tag of levels 1-4.
    EXPECT_FALSE(byTrack.contains(2));
}

// Take makes the new tag in its level, sets the track's tags of levels 1-4
// to the stick's (House goes), and uses the library's tag for another
// spelling (no second "Techno").
TEST_F(StickUpdateTagsTakeTest, TakeMakesTheNewTagAndLinksTheTrack) {
    const int genre = levelAt(0);
    const int situation = levelAt(2);
    const int house = m_dao.createTag(genre, QStringLiteral("House"));
    ASSERT_GT(house, 0);
    ASSERT_GT(m_dao.createTag(genre, QStringLiteral("Techno")), 0);
    ASSERT_TRUE(m_dao.setTrackTag({trackId(1)}, house, true));

    const StickTagTakeResult result = applyStickTags(m_dao,
            trackId(1),
            {tag(0, "Genre", "techno"), tag(2, "Situation", "Peak Time")});
    EXPECT_TRUE(result.ok);
    EXPECT_EQ(result.tagsCreated, 1);
    EXPECT_EQ(result.levelsCreated, 0);
    EXPECT_EQ(tagNames(genre), "House|Techno");
    EXPECT_EQ(tagNames(situation), "Peak Time");
    EXPECT_EQ(trackTagNames(1), "Peak Time|Techno");

    // After the take, the compare finds no change.
    const auto byTrack = libraryTagsByTrack(m_dao);
    StickUpdateReaders readers = readersWithLibraryTags({});
    readers.readLibraryTags = [byTrack](qint64) { return byTrack.value(1); };
    readers.libraryTagLevels = stickTagLevelsOf(m_dao);
    const StickTrackDiff diff = compareStickWithLibrary(
            {stickTrackWithTags({tag(0, "Genre", "techno"), tag(2, "Situation", "Peak Time")})},
            kMixTwoDbId,
            readers);
    EXPECT_TRUE(diff.changes.isEmpty());
}

// A level that the library does not have is made with the stick's category
// name; tags of level 5 and up stay.
TEST_F(StickUpdateTagsTakeTest, TakeMakesAMissingLevelAndKeepsLevelFive) {
    ASSERT_TRUE(m_dao.deleteLevel(levelAt(3)));
    ASSERT_TRUE(m_dao.deleteLevel(levelAt(2)));
    // Two levels now. A fifth-place level cannot exist without 3 and 4, so
    // level 5 is checked through a level added after the take.
    const StickTagTakeResult result = applyStickTags(
            m_dao, trackId(1), {tag(2, "Situation", "Lounge")});
    EXPECT_TRUE(result.ok);
    EXPECT_EQ(result.levelsCreated, 1);
    EXPECT_EQ(result.tagsCreated, 1);
    const QList<TagLevel> levels = m_dao.levels();
    ASSERT_EQ(levels.size(), 3);
    EXPECT_EQ(str(levels[2].name), "Situation");
    EXPECT_EQ(tagNames(levels[2].id), "Lounge");
    EXPECT_EQ(trackTagNames(1), "Lounge");

    ASSERT_GT(m_dao.createLevel(QStringLiteral("Level 4")), 0);
    const int extra = m_dao.createLevel(QStringLiteral("Extra"));
    const int beyond = m_dao.createTag(extra, QStringLiteral("Beyond"));
    ASSERT_GT(beyond, 0);
    ASSERT_TRUE(m_dao.setTrackTag({trackId(1)}, beyond, true));
    EXPECT_TRUE(applyStickTags(m_dao, trackId(1), {tag(0, "Genre", "House")}).ok);
    EXPECT_EQ(trackTagNames(1), "Beyond|House");
}

} // namespace mixxx::rekordbox

// End of AI-generated text.
