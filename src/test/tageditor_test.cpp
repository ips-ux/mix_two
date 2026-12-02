// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>

#include <QCheckBox>
#include <QMenu>
#include <QSqlError>
#include <QWidgetAction>
#include <QSqlQuery>
#include <string>
#include <utility>

#include "database/mixxxdb.h"
#include "database/schemamanager.h"
#include "library/dao/tagdao.h"
#include "library/tags/tageditormodel.h"
#include "test/mixxxdbtest.h"
#include "widget/wtrackmenu.h"

namespace {

/// Text for gtest messages: QString prints as bytes otherwise.
std::string str(const QString& text) {
    return text.toStdString();
}

std::string str(const QStringList& texts) {
    const QString joined = QStringLiteral("[") + texts.join(QStringLiteral(", ")) +
            QStringLiteral("]");
    return joined.toStdString();
}

TrackId track(int id) {
    return TrackId(QVariant(id));
}

QStringList levelNames(const QList<TagEditorLevel>& levels) {
    QStringList names;
    for (const auto& level : levels) {
        names.append(level.level.name);
    }
    return names;
}

/// The level at a place, or an empty one (a failed check, not a crash).
TagEditorLevel at(const QList<TagEditorLevel>& levels, int index) {
    return index < levels.size() ? levels[index] : TagEditorLevel();
}

QStringList tagNames(const TagEditorLevel& level) {
    QStringList names;
    for (const auto& tag : level.tags) {
        names.append(tag.tag.name);
    }
    return names;
}

/// The editor's logic on a scratch library database with the four default
/// levels (Genre, Components, Situation, Level 4).
class TagEditorTest : public MixxxDbTest {
  protected:
    TagEditorTest()
            : m_model(&m_dao) {
    }

    void SetUp() override {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        MixxxDb::kRequiredSchemaVersion, MixxxDb::kDefaultSchemaFile));
        m_dao.initialize(dbConnection());
        ASSERT_EQ(4, m_dao.levels().size());
    }

    int levelId(const QString& name) const {
        for (const auto& level : m_dao.levels()) {
            if (level.name == name) {
                return level.id;
            }
        }
        return -1;
    }

    /// A tag with these tracks.
    int tagWithTracks(int levelId, const QString& name, const QList<int>& trackIds) {
        const int tagId = m_dao.createTag(levelId, name);
        EXPECT_GE(tagId, 0) << name.toStdString();
        QList<TrackId> ids;
        for (int id : trackIds) {
            ids.append(track(id));
        }
        if (!ids.isEmpty()) {
            EXPECT_TRUE(m_dao.setTrackTag(ids, tagId, true));
        }
        return tagId;
    }

    /// A crate with these tracks, written as the crate code writes it.
    int crateWithTracks(const QString& name, const QList<int>& trackIds) {
        QSqlQuery query(dbConnection());
        query.prepare(QStringLiteral("INSERT INTO crates (name) VALUES (:name)"));
        query.bindValue(QStringLiteral(":name"), name);
        EXPECT_TRUE(query.exec()) << query.lastError().text().toStdString();
        const int crateId = query.lastInsertId().toInt();
        for (int id : trackIds) {
            QSqlQuery insert(dbConnection());
            EXPECT_TRUE(insert.exec(
                    QStringLiteral("INSERT INTO crate_tracks (crate_id, track_id) "
                                   "VALUES (%1, %2)")
                            .arg(crateId)
                            .arg(id)))
                    << insert.lastError().text().toStdString();
        }
        return crateId;
    }

    int count(const QString& sql) const {
        QSqlQuery query(dbConnection());
        if (!query.exec(sql) || !query.next()) {
            ADD_FAILURE() << sql.toStdString();
            return -1;
        }
        return query.value(0).toInt();
    }

    TagDao m_dao;
    TagEditorModel m_model;
};

TEST_F(TagEditorTest, ListsLevelsWithTagsAndTrackCounts) {
    const int genre = levelId("Genre");
    tagWithTracks(genre, "House", {1, 2});
    tagWithTracks(genre, "Techno", {3});

    const QList<TagEditorLevel> levels = m_model.levels();
    ASSERT_EQ(4, levels.size());
    EXPECT_EQ(str(QStringList({"Genre", "Components", "Situation", "Level 4"})), str(levelNames(levels)));
    for (const auto& level : levels) {
        EXPECT_TRUE(level.exported) << level.level.name.toStdString();
    }
    ASSERT_EQ(str(QStringList({"House", "Techno"})), str(tagNames(at(levels, 0))));
    EXPECT_EQ(2, at(levels, 0).tags[0].trackCount);
    EXPECT_EQ(1, at(levels, 0).tags[1].trackCount);
    EXPECT_TRUE(at(levels, 1).tags.isEmpty());
}

TEST_F(TagEditorTest, AFifthLevelNeedsAConfirm) {
    EXPECT_TRUE(m_model.addLevelNeedsConfirm());
    EXPECT_EQ(str(QStringLiteral(
                      "rekordbox sticks hold four categories; a fifth level is not exported")),
            str(TagEditorModel::extraLevelWarning()));

    // Not confirmed: nothing is added.
    EXPECT_EQ(-1, m_model.addLevel("Mood", false));
    EXPECT_EQ(4, m_dao.levels().size());

    // Confirmed: the fifth level is added and marked as not exported.
    const int mood = m_model.addLevel("Mood", true);
    EXPECT_GE(mood, 0);
    QList<TagEditorLevel> levels = m_model.levels();
    ASSERT_EQ(5, levels.size());
    EXPECT_EQ(str(QStringLiteral("Mood")), str(at(levels, 4).level.name));
    EXPECT_FALSE(at(levels, 4).exported);
    EXPECT_TRUE(m_model.addLevelNeedsConfirm());

    // The export follows the place: moved to the front, Mood is exported
    // and the level that is now fifth is not.
    EXPECT_TRUE(m_model.moveLevel(mood, 0));
    levels = m_model.levels();
    ASSERT_EQ(5, levels.size());
    EXPECT_EQ(str(QStringLiteral("Mood")), str(at(levels, 0).level.name));
    EXPECT_TRUE(at(levels, 0).exported);
    EXPECT_EQ(str(QStringLiteral("Level 4")), str(at(levels, 4).level.name));
    EXPECT_FALSE(at(levels, 4).exported);
}

TEST_F(TagEditorTest, UnderFourLevelsAddsWithoutAConfirm) {
    ASSERT_TRUE(m_dao.deleteLevel(levelId("Level 4")));
    EXPECT_FALSE(m_model.addLevelNeedsConfirm());
    const int mood = m_model.addLevel("Mood", false);
    EXPECT_GE(mood, 0);
    const QList<TagEditorLevel> levels = m_model.levels();
    ASSERT_EQ(4, levels.size());
    EXPECT_EQ(str(QStringLiteral("Mood")), str(at(levels, 3).level.name));
    EXPECT_TRUE(at(levels, 3).exported);
}

TEST_F(TagEditorTest, RenamesALevelAndRefusesBadNames) {
    const int genre = levelId("Genre");
    EXPECT_EQ(str(QStringLiteral("A level needs a name.")), str(m_model.levelNameError("  ")));
    EXPECT_EQ(str(QStringLiteral("There is a level 'Situation' already.")),
            str(m_model.levelNameError("Situation")));
    // Its own name is fine for a rename.
    EXPECT_EQ(str(QString()), str(m_model.levelNameError("Genre", genre)));
    EXPECT_EQ(str(QString()), str(m_model.levelNameError("Style")));

    EXPECT_FALSE(m_model.renameLevel(genre, "Situation"));
    EXPECT_FALSE(m_model.addLevel("", true) >= 0);
    EXPECT_TRUE(m_model.renameLevel(genre, "Style"));
    EXPECT_EQ(str(QStringLiteral("Style")), str(at(m_model.levels(), 0).level.name));
}

TEST_F(TagEditorTest, ReordersLevelsUpAndDown) {
    const int genre = levelId("Genre");
    const int level4 = levelId("Level 4");
    EXPECT_FALSE(m_model.moveLevelUp(genre));
    EXPECT_FALSE(m_model.moveLevelDown(level4));

    EXPECT_TRUE(m_model.moveLevelDown(genre));
    EXPECT_EQ(str(QStringList({"Components", "Genre", "Situation", "Level 4"})),
            str(levelNames(m_model.levels())));
    EXPECT_TRUE(m_model.moveLevelUp(level4));
    EXPECT_EQ(str(QStringList({"Components", "Genre", "Level 4", "Situation"})),
            str(levelNames(m_model.levels())));
    EXPECT_TRUE(m_model.moveLevel(level4, 0));
    EXPECT_EQ(str(QStringList({"Level 4", "Components", "Genre", "Situation"})),
            str(levelNames(m_model.levels())));
}

TEST_F(TagEditorTest, AddsRenamesAndReordersTags) {
    const int genre = levelId("Genre");
    const int components = levelId("Components");
    const int house = m_model.addTag(genre, "House");
    const int techno = m_model.addTag(genre, "Techno");
    const int disco = m_model.addTag(genre, "Disco");
    ASSERT_GE(house, 0);
    ASSERT_GE(techno, 0);
    ASSERT_GE(disco, 0);

    EXPECT_EQ(str(QStringLiteral("A tag needs a name.")), str(m_model.tagNameError(genre, "")));
    EXPECT_EQ(str(QStringLiteral("Level 'Genre' has a tag 'House' already.")),
            str(m_model.tagNameError(genre, "House")));
    EXPECT_EQ(str(QString()), str(m_model.tagNameError(genre, "House", house)));
    // The same name in another level is fine.
    EXPECT_EQ(str(QString()), str(m_model.tagNameError(components, "House")));
    EXPECT_EQ(-1, m_model.addTag(genre, "House"));

    EXPECT_FALSE(m_model.moveTagUp(house));
    EXPECT_FALSE(m_model.moveTagDown(disco));
    EXPECT_TRUE(m_model.moveTagUp(disco));
    EXPECT_EQ(str(QStringList({"House", "Disco", "Techno"})), str(tagNames(at(m_model.levels(), 0))));
    EXPECT_TRUE(m_model.moveTagDown(house));
    EXPECT_EQ(str(QStringList({"Disco", "House", "Techno"})), str(tagNames(at(m_model.levels(), 0))));

    EXPECT_FALSE(m_model.renameTag(techno, "Disco"));
    EXPECT_TRUE(m_model.renameTag(techno, "Minimal"));
    EXPECT_EQ(str(QStringList({"Disco", "House", "Minimal"})), str(tagNames(at(m_model.levels(), 0))));
}

TEST_F(TagEditorTest, MovesATagToAnotherLevelAndItKeepsItsTracks) {
    const int genre = levelId("Genre");
    const int situation = levelId("Situation");
    const int peak = tagWithTracks(genre, "Peak", {1, 2});
    tagWithTracks(situation, "Warm up", {3});

    EXPECT_TRUE(m_model.moveTag(peak, situation, 0));
    const QList<TagEditorLevel> levels = m_model.levels();
    EXPECT_TRUE(at(levels, 0).tags.isEmpty());
    ASSERT_EQ(str(QStringList({"Peak", "Warm up"})), str(tagNames(at(levels, 2))));
    EXPECT_EQ(2, at(levels, 2).tags[0].trackCount);
}

TEST_F(TagEditorTest, DeleteTagAsksWithTheTrackCount) {
    const int situation = levelId("Situation");
    const int peak = tagWithTracks(situation, "Peak", {1, 2, 3});
    const int opener = tagWithTracks(situation, "Opener", {4});
    const int closer = tagWithTracks(situation, "Closer", {});

    EXPECT_EQ(str(QStringLiteral("Delete tag 'Peak'? It is on 3 tracks.")),
            str(m_model.deleteTagQuestion(peak)));
    EXPECT_EQ(str(QStringLiteral("Delete tag 'Opener'? It is on 1 track.")),
            str(m_model.deleteTagQuestion(opener)));
    EXPECT_EQ(str(QStringLiteral("Delete tag 'Closer'? No track has it.")),
            str(m_model.deleteTagQuestion(closer)));

    EXPECT_TRUE(m_model.deleteTag(peak));
    EXPECT_EQ(str(QStringList({"Opener", "Closer"})), str(tagNames(at(m_model.levels(), 2))));
    EXPECT_EQ(0, count(QStringLiteral("SELECT COUNT(*) FROM track_tags WHERE tag_id = %1").arg(peak)));
}

TEST_F(TagEditorTest, DeleteLevelAsksWithTagAndTrackCounts) {
    const int situation = levelId("Situation");
    const int components = levelId("Components");
    tagWithTracks(situation, "Peak", {1, 2});
    tagWithTracks(situation, "Opener", {2, 3});
    tagWithTracks(components, "Vocal", {7});

    EXPECT_EQ(str(QStringLiteral("Delete level 'Situation' and its 2 tags? They are on 3 tracks.")),
            str(m_model.deleteLevelQuestion(situation)));
    EXPECT_EQ(str(QStringLiteral("Delete level 'Components' and its 1 tag? It is on 1 track.")),
            str(m_model.deleteLevelQuestion(components)));
    EXPECT_EQ(str(QStringLiteral("Delete level 'Level 4'? It has no tags.")),
            str(m_model.deleteLevelQuestion(levelId("Level 4"))));

    EXPECT_TRUE(m_model.deleteLevel(situation));
    EXPECT_EQ(str(QStringList({"Genre", "Components", "Level 4"})), str(levelNames(m_model.levels())));
}

TEST_F(TagEditorTest, CratesBecomeTagsAndTheCratesStay) {
    const int house = crateWithTracks("House", {1, 2});
    const int techno = crateWithTracks("Techno", {3, 2});
    const int genre = levelId("Genre");

    const CratesToTagsResult result = m_model.convertCratesToTags({house, techno}, genre);
    EXPECT_TRUE(result.ok);
    EXPECT_EQ(2, result.tagsCreated);
    EXPECT_EQ(0, result.tagsMerged);
    EXPECT_EQ(QList<TrackId>({track(1), track(2), track(3)}), result.trackIds);

    const QList<TagEditorLevel> levels = m_model.levels();
    ASSERT_EQ(str(QStringList({"House", "Techno"})), str(tagNames(at(levels, 0))));
    EXPECT_EQ(2, at(levels, 0).tags[0].trackCount);
    EXPECT_EQ(2, at(levels, 0).tags[1].trackCount);

    // The crates and their tracks are untouched.
    EXPECT_EQ(2, count("SELECT COUNT(*) FROM crates"));
    EXPECT_EQ(4, count("SELECT COUNT(*) FROM crate_tracks"));
}

TEST_F(TagEditorTest, ACrateWithANameTheLevelHasJoinsThatTag) {
    const int genre = levelId("Genre");
    tagWithTracks(genre, "House", {5});
    const int house = crateWithTracks("House", {1, 5});

    const CratesToTagsResult result = m_model.convertCratesToTags({house}, genre);
    EXPECT_TRUE(result.ok);
    EXPECT_EQ(0, result.tagsCreated);
    EXPECT_EQ(1, result.tagsMerged);
    const QList<TagEditorLevel> levels = m_model.levels();
    ASSERT_EQ(str(QStringList({"House"})), str(tagNames(at(levels, 0))));
    EXPECT_EQ(2, at(levels, 0).tags[0].trackCount);
}

TEST_F(TagEditorTest, CratesToAnUnknownLevelChangeNothing) {
    const int house = crateWithTracks("House", {1});
    const CratesToTagsResult result = m_model.convertCratesToTags({house}, 9999);
    EXPECT_FALSE(result.ok);
    EXPECT_EQ(0, count("SELECT COUNT(*) FROM tags"));
}

TEST_F(TagEditorTest, EachTagLevelIsASubmenuWithItsName) {
    const QList<TagLevel> levels{TagLevel{1, 0, QStringLiteral("Genre")},
            TagLevel{2, 1, QStringLiteral("Mood")}};
    const QHash<int, QList<Tag>> tags{
            {1, {Tag{10, 1, 0, QStringLiteral("House")}, Tag{11, 1, 1, QStringLiteral("Techno")}}}};
    QMenu menu;
    int newTagLevel = -1;
    WTrackMenu::fillTagMenu(&menu,
            levels,
            [&](int levelId) { return tags.value(levelId); },
            QHash<int, int>{{10, 1}},
            1,
            false,
            [](QCheckBox*) {},
            [&](int levelId) { newTagLevel = levelId; });
    const QList<QAction*> top = menu.actions();
    ASSERT_EQ(top.size(), 2);
    ASSERT_NE(top[0]->menu(), nullptr);
    EXPECT_EQ(top[0]->text(), QStringLiteral("Genre"));
    EXPECT_EQ(top[1]->text(), QStringLiteral("Mood"));
    // Genre: two tags with tick boxes, then "New tag...".
    const QList<QAction*> genre = top[0]->menu()->actions();
    ASSERT_EQ(genre.size(), 3);
    auto* pHouse = qobject_cast<QCheckBox*>(qobject_cast<QWidgetAction*>(genre[0])->defaultWidget());
    ASSERT_NE(pHouse, nullptr);
    EXPECT_EQ(pHouse->text(), QStringLiteral("House"));
    EXPECT_TRUE(pHouse->isChecked());
    // Mood: no tags, then "New tag...", which makes a tag in that level.
    const QList<QAction*> mood = top[1]->menu()->actions();
    ASSERT_EQ(mood.size(), 2);
    EXPECT_FALSE(mood[0]->isEnabled());
    mood[1]->trigger();
    EXPECT_EQ(newTagLevel, 2);

    // A second fill replaces the submenus.
    WTrackMenu::fillTagMenu(&menu, levels, [&](int levelId) { return tags.value(levelId); },
            {}, 1, true, [](QCheckBox*) {}, [](int) {});
    EXPECT_EQ(menu.actions().size(), 2);
    EXPECT_EQ(menu.findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly).size(), 2);
}

// AI-generated (Claude Code). Start of AI-generated text.
// Enter on a tag row triggers its action (a click toggles the box itself):
// the box toggles and the tag applies with the new state.
TEST(TagEditorTrackMenu, EnterOnATagRowTicksOrUnticksIt) {
    const QList<TagLevel> levels{TagLevel{1, 0, QStringLiteral("Genre")}};
    const QHash<int, QList<Tag>> tags{
            {1, {Tag{10, 1, 0, QStringLiteral("House")}, Tag{11, 1, 1, QStringLiteral("Techno")}}}};
    QMenu menu;
    QList<std::pair<int, Qt::CheckState>> applied;
    WTrackMenu::fillTagMenu(&menu,
            levels,
            [&](int levelId) { return tags.value(levelId); },
            QHash<int, int>{{10, 1}},
            1,
            false,
            [&](QCheckBox* pBox) {
                applied.append({pBox->property("tagId").toInt(), pBox->checkState()});
            },
            [](int) {});
    const QList<QAction*> genre = menu.actions().at(0)->menu()->actions();
    ASSERT_EQ(genre.size(), 3);

    genre[1]->trigger();
    ASSERT_EQ(1, applied.size());
    EXPECT_EQ(11, applied[0].first);
    EXPECT_EQ(Qt::Checked, applied[0].second);

    genre[0]->trigger();
    ASSERT_EQ(2, applied.size());
    EXPECT_EQ(10, applied[1].first);
    EXPECT_EQ(Qt::Unchecked, applied[1].second);
}
// End of AI-generated text.

TEST(TagEditorTrackMenu, TheDeckTrackMenuHasTags) {
    EXPECT_TRUE(WTrackMenu::kDeckTrackMenuFeatures.testFlag(WTrackMenu::Feature::Tags));
}

} // namespace

// End of AI-generated text.
