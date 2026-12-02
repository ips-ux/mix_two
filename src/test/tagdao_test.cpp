// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>

#include <QElapsedTimer>
#include <QSqlError>
#include <QSqlQuery>
#include <iostream>

#include "database/mixxxdb.h"
#include "database/schemamanager.h"
#include "library/dao/tagdao.h"
#include "library/queryutil.h"
#include "library/tags/tagcells.h"
#include "test/mixxxdbtest.h"
#include "util/db/dbconnection.h"

namespace {

TrackId track(int id) {
    return TrackId(QVariant(id));
}

QStringList namesOf(const QList<TagLevel>& levels) {
    QStringList names;
    for (const auto& level : levels) {
        names.append(level.name);
    }
    return names;
}

QStringList namesOf(const QList<Tag>& tags) {
    QStringList names;
    for (const auto& tag : tags) {
        names.append(tag.name);
    }
    return names;
}

QList<int> positionsOf(const QList<Tag>& tags) {
    QList<int> positions;
    for (const auto& tag : tags) {
        positions.append(tag.position);
    }
    return positions;
}

const QStringList kDefaultNames = {
        QStringLiteral("Genre"),
        QStringLiteral("Components"),
        QStringLiteral("Situation"),
        QStringLiteral("Level 4")};

class TagDaoTest : public MixxxDbTest {
  protected:
    void SetUp() override {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        MixxxDb::kRequiredSchemaVersion, MixxxDb::kDefaultSchemaFile));
        m_dao.initialize(dbConnection());
    }

    /// The ID of the default level at a place (0 is level 1).
    int levelAt(int position) const {
        const QList<TagLevel> levels = m_dao.levels();
        return position < levels.size() ? levels[position].id : -1;
    }

    /// The column text of a level for a track, from the SQL that the
    /// library track table uses.
    QString columnText(int levelPosition, int trackId) const {
        QSqlQuery query(dbConnection());
        const QString sql = QStringLiteral("SELECT ") +
                TagDao::columnSql(levelPosition, QString::number(trackId));
        if (!query.exec(sql) || !query.next()) {
            ADD_FAILURE() << sql.toStdString() << ": "
                          << query.lastError().text().toStdString();
            return QStringLiteral("<query failed>");
        }
        return query.value(0).toString();
    }

    TagDao m_dao;
};

TEST_F(TagDaoTest, SchemaHasTheTables) {
    EXPECT_GE(MixxxDb::kRequiredSchemaVersion, 47);
    QSqlQuery query(dbConnection());
    EXPECT_TRUE(query.exec(QStringLiteral("SELECT id, position, name FROM tag_levels")))
            << query.lastError().text().toStdString();
    EXPECT_TRUE(query.exec(QStringLiteral("SELECT id, level_id, name, position FROM tags")))
            << query.lastError().text().toStdString();
    EXPECT_TRUE(query.exec(QStringLiteral("SELECT track_id, tag_id FROM track_tags")))
            << query.lastError().text().toStdString();
}

TEST_F(TagDaoTest, NewLibraryHasTheFourDefaultLevels) {
    EXPECT_EQ(kDefaultNames, TagDao::defaultLevelNames());
    const QList<TagLevel> levels = m_dao.levels();
    ASSERT_EQ(4, levels.size());
    EXPECT_EQ(kDefaultNames, namesOf(levels));
    for (int i = 0; i < levels.size(); ++i) {
        EXPECT_EQ(i, levels[i].position);
        EXPECT_TRUE(m_dao.tags(levels[i].id).isEmpty());
    }
}

TEST_F(TagDaoTest, CreatesRenamesAndDeletesALevel) {
    // No limit in the tables: a fifth level is allowed.
    const int fifth = m_dao.createLevel(QStringLiteral("Energy"));
    ASSERT_GE(fifth, 0);
    auto level = m_dao.level(fifth);
    ASSERT_TRUE(level);
    EXPECT_EQ(4, level->position);
    EXPECT_EQ(QStringLiteral("Energy"), level->name);
    const int sixth = m_dao.createLevel(QStringLiteral("Mood"));
    ASSERT_GE(sixth, 0);
    EXPECT_EQ(6, m_dao.levels().size());

    EXPECT_EQ(-1, m_dao.createLevel(QString()));
    EXPECT_EQ(-1, m_dao.createLevel(QStringLiteral("Genre")));

    ASSERT_TRUE(m_dao.renameLevel(levelAt(3), QStringLiteral("Vibe")));
    EXPECT_EQ(QStringLiteral("Vibe"), m_dao.level(levelAt(3))->name);
    EXPECT_FALSE(m_dao.renameLevel(levelAt(3), QString()));
    EXPECT_FALSE(m_dao.renameLevel(levelAt(3), QStringLiteral("Genre")));
    EXPECT_FALSE(m_dao.renameLevel(fifth + 1000, QStringLiteral("None")));

    // Deleting a level moves the levels after it up.
    ASSERT_TRUE(m_dao.deleteLevel(levelAt(1)));
    const QList<TagLevel> levels = m_dao.levels();
    ASSERT_EQ(5, levels.size());
    EXPECT_EQ((QStringList{QStringLiteral("Genre"),
                      QStringLiteral("Situation"),
                      QStringLiteral("Vibe"),
                      QStringLiteral("Energy"),
                      QStringLiteral("Mood")}),
            namesOf(levels));
    for (int i = 0; i < levels.size(); ++i) {
        EXPECT_EQ(i, levels[i].position);
    }
    EXPECT_FALSE(m_dao.deleteLevel(fifth + 1000));
}

TEST_F(TagDaoTest, MovesALevel) {
    const int situation = levelAt(2);
    ASSERT_TRUE(m_dao.moveLevel(situation, 0));
    EXPECT_EQ((QStringList{QStringLiteral("Situation"),
                      QStringLiteral("Genre"),
                      QStringLiteral("Components"),
                      QStringLiteral("Level 4")}),
            namesOf(m_dao.levels()));
    ASSERT_TRUE(m_dao.moveLevel(situation, 3));
    EXPECT_EQ((QStringList{QStringLiteral("Genre"),
                      QStringLiteral("Components"),
                      QStringLiteral("Level 4"),
                      QStringLiteral("Situation")}),
            namesOf(m_dao.levels()));
    EXPECT_EQ(3, m_dao.level(situation)->position);
    EXPECT_FALSE(m_dao.moveLevel(situation, 4));
    EXPECT_FALSE(m_dao.moveLevel(situation, -1));
    EXPECT_FALSE(m_dao.moveLevel(situation + 1000, 0));
}

TEST_F(TagDaoTest, CreatesRenamesAndDeletesATag) {
    const int genre = levelAt(0);
    const int situation = levelAt(2);
    const int house = m_dao.createTag(genre, QStringLiteral("House"));
    const int techno = m_dao.createTag(genre, QStringLiteral("Techno"));
    const int disco = m_dao.createTag(genre, QStringLiteral("Disco"));
    ASSERT_GE(house, 0);
    ASSERT_GE(techno, 0);
    ASSERT_GE(disco, 0);
    EXPECT_EQ((QStringList{QStringLiteral("House"),
                      QStringLiteral("Techno"),
                      QStringLiteral("Disco")}),
            namesOf(m_dao.tags(genre)));
    EXPECT_EQ((QList<int>{0, 1, 2}), positionsOf(m_dao.tags(genre)));
    auto tag = m_dao.tag(techno);
    ASSERT_TRUE(tag);
    EXPECT_EQ(genre, tag->levelId);
    EXPECT_EQ(1, tag->position);

    // Names are unique in a level only.
    EXPECT_EQ(-1, m_dao.createTag(genre, QStringLiteral("House")));
    EXPECT_GE(m_dao.createTag(situation, QStringLiteral("House")), 0);
    EXPECT_EQ(-1, m_dao.createTag(genre, QString()));
    EXPECT_EQ(-1, m_dao.createTag(genre + 1000, QStringLiteral("Lost")));

    ASSERT_TRUE(m_dao.renameTag(disco, QStringLiteral("Nu Disco")));
    EXPECT_EQ(QStringLiteral("Nu Disco"), m_dao.tag(disco)->name);
    EXPECT_FALSE(m_dao.renameTag(disco, QStringLiteral("House")));
    EXPECT_FALSE(m_dao.renameTag(disco, QString()));

    // Deleting a tag removes its links and moves the tags after it up.
    ASSERT_TRUE(m_dao.setTrackTag({track(1), track(2)}, house, true));
    ASSERT_TRUE(m_dao.deleteTag(house));
    EXPECT_FALSE(m_dao.tag(house));
    EXPECT_EQ((QStringList{QStringLiteral("Techno"), QStringLiteral("Nu Disco")}),
            namesOf(m_dao.tags(genre)));
    EXPECT_EQ((QList<int>{0, 1}), positionsOf(m_dao.tags(genre)));
    EXPECT_TRUE(m_dao.tagsOfTrack(track(1)).isEmpty());
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec(QStringLiteral("SELECT COUNT(*) FROM track_tags")));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(0, query.value(0).toInt());
}

TEST_F(TagDaoTest, MovesATagInItsLevelAndToAnotherLevel) {
    const int genre = levelAt(0);
    const int components = levelAt(1);
    const int a = m_dao.createTag(genre, QStringLiteral("A"));
    const int b = m_dao.createTag(genre, QStringLiteral("B"));
    const int c = m_dao.createTag(genre, QStringLiteral("C"));
    ASSERT_GE(a, 0);
    ASSERT_GE(b, 0);
    ASSERT_GE(c, 0);

    ASSERT_TRUE(m_dao.moveTag(c, genre, 0));
    EXPECT_EQ((QStringList{QStringLiteral("C"), QStringLiteral("A"), QStringLiteral("B")}),
            namesOf(m_dao.tags(genre)));
    EXPECT_EQ((QList<int>{0, 1, 2}), positionsOf(m_dao.tags(genre)));
    EXPECT_FALSE(m_dao.moveTag(c, genre, 3));

    // To another level: the tracks keep the tag.
    const int vocal = m_dao.createTag(components, QStringLiteral("Vocal"));
    ASSERT_GE(vocal, 0);
    ASSERT_TRUE(m_dao.setTrackTag({track(5)}, a, true));
    ASSERT_TRUE(m_dao.moveTag(a, components, 0));
    EXPECT_EQ((QStringList{QStringLiteral("A"), QStringLiteral("Vocal")}),
            namesOf(m_dao.tags(components)));
    EXPECT_EQ((QStringList{QStringLiteral("C"), QStringLiteral("B")}),
            namesOf(m_dao.tags(genre)));
    EXPECT_EQ((QList<int>{0, 1}), positionsOf(m_dao.tags(genre)));
    EXPECT_EQ(components, m_dao.tag(a)->levelId);
    EXPECT_EQ(1, m_dao.trackCountOfTag(a));

    // The other level has a tag with that name.
    const int b2 = m_dao.createTag(components, QStringLiteral("B"));
    ASSERT_GE(b2, 0);
    EXPECT_FALSE(m_dao.moveTag(b, components, 0));
    EXPECT_EQ(genre, m_dao.tag(b)->levelId);
    EXPECT_FALSE(m_dao.moveTag(b, components + 1000, 0));
}

TEST_F(TagDaoTest, TagsAndUntagsTracks) {
    const int genre = levelAt(0);
    const int situation = levelAt(2);
    const int house = m_dao.createTag(genre, QStringLiteral("House"));
    const int techno = m_dao.createTag(genre, QStringLiteral("Techno"));
    const int peak = m_dao.createTag(situation, QStringLiteral("Peak"));
    ASSERT_GE(house, 0);
    ASSERT_GE(techno, 0);
    ASSERT_GE(peak, 0);

    // Several tags of one level on one track; order by level, then tag.
    ASSERT_TRUE(m_dao.setTrackTag({track(1)}, peak, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(1), track(2)}, techno, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(1)}, house, true));
    EXPECT_EQ((QStringList{QStringLiteral("House"),
                      QStringLiteral("Techno"),
                      QStringLiteral("Peak")}),
            namesOf(m_dao.tagsOfTrack(track(1))));
    EXPECT_EQ(QStringList{QStringLiteral("Techno")}, namesOf(m_dao.tagsOfTrack(track(2))));

    // Tagging again changes nothing.
    ASSERT_TRUE(m_dao.setTrackTag({track(1), track(2)}, techno, true));
    EXPECT_EQ(2, m_dao.trackCountOfTag(techno));

    ASSERT_TRUE(m_dao.setTrackTag({track(1)}, techno, false));
    EXPECT_EQ((QStringList{QStringLiteral("House"), QStringLiteral("Peak")}),
            namesOf(m_dao.tagsOfTrack(track(1))));
    EXPECT_EQ(1, m_dao.trackCountOfTag(techno));
    // Taking away a tag that the track does not have is not an error.
    EXPECT_TRUE(m_dao.setTrackTag({track(3)}, techno, false));
    EXPECT_FALSE(m_dao.setTrackTag({track(1)}, peak + 1000, true));
}

TEST_F(TagDaoTest, CountsTracks) {
    const int genre = levelAt(0);
    const int house = m_dao.createTag(genre, QStringLiteral("House"));
    const int techno = m_dao.createTag(genre, QStringLiteral("Techno"));
    ASSERT_GE(house, 0);
    ASSERT_GE(techno, 0);
    ASSERT_TRUE(m_dao.setTrackTag({track(1), track(2), track(3)}, house, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(2), track(4)}, techno, true));

    EXPECT_EQ(3, m_dao.trackCountOfTag(house));
    EXPECT_EQ(2, m_dao.trackCountOfTag(techno));
    // Track 2 has both tags; it counts once for the level.
    EXPECT_EQ(4, m_dao.trackCountOfLevel(genre));
    EXPECT_EQ(0, m_dao.trackCountOfLevel(levelAt(1)));

    const QHash<int, int> counts = m_dao.trackCountsOfTags({track(1), track(2), track(9)});
    EXPECT_EQ(2, counts.size());
    EXPECT_EQ(2, counts.value(house));
    EXPECT_EQ(1, counts.value(techno));
}

TEST_F(TagDaoTest, DeletingALevelRemovesItsTagsAndLinks) {
    const int genre = levelAt(0);
    const int situation = levelAt(2);
    const int house = m_dao.createTag(genre, QStringLiteral("House"));
    const int peak = m_dao.createTag(situation, QStringLiteral("Peak"));
    ASSERT_GE(house, 0);
    ASSERT_GE(peak, 0);
    ASSERT_TRUE(m_dao.setTrackTag({track(1)}, house, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(1)}, peak, true));

    ASSERT_TRUE(m_dao.deleteLevel(genre));
    EXPECT_FALSE(m_dao.tag(house));
    EXPECT_EQ(QStringList{QStringLiteral("Peak")}, namesOf(m_dao.tagsOfTrack(track(1))));
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec(QStringLiteral("SELECT COUNT(*) FROM tags")));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(1, query.value(0).toInt());
}

TEST_F(TagDaoTest, RemovedTracksLoseTheirLinks) {
    const int house = m_dao.createTag(levelAt(0), QStringLiteral("House"));
    ASSERT_GE(house, 0);
    ASSERT_TRUE(m_dao.setTrackTag({track(1), track(2)}, house, true));
    ASSERT_TRUE(m_dao.removeTracks({track(1)}));
    EXPECT_TRUE(m_dao.tagsOfTrack(track(1)).isEmpty());
    EXPECT_EQ(1, m_dao.trackCountOfTag(house));
    // The tag stays.
    EXPECT_TRUE(m_dao.tag(house));
}

TEST_F(TagDaoTest, ColumnSqlListsTheTagsOfALevelInOrder) {
    const int genre = levelAt(0);
    const int situation = levelAt(2);
    const int house = m_dao.createTag(genre, QStringLiteral("House"));
    const int techno = m_dao.createTag(genre, QStringLiteral("Techno"));
    const int peak = m_dao.createTag(situation, QStringLiteral("Peak"));
    ASSERT_GE(house, 0);
    ASSERT_GE(techno, 0);
    ASSERT_GE(peak, 0);
    // Tagged in the other order: the text follows the tag order.
    ASSERT_TRUE(m_dao.setTrackTag({track(7)}, techno, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(7)}, house, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(7)}, peak, true));

    EXPECT_EQ(QStringLiteral("House, Techno"), columnText(0, 7));
    EXPECT_EQ(QString(), columnText(1, 7));
    EXPECT_EQ(QStringLiteral("Peak"), columnText(2, 7));
    EXPECT_EQ(QString(), columnText(0, 8));

    // A reorder changes the text.
    ASSERT_TRUE(m_dao.moveTag(techno, genre, 0));
    EXPECT_EQ(QStringLiteral("Techno, House"), columnText(0, 7));
}

// The library view computes the tag columns with one subselect per row and
// level. Sorting a big library by a tag column must stay fast.
TEST_F(TagDaoTest, SortsATagColumnOf20000TracksInUnderASecond) {
    constexpr int kTracks = 20000;
    const int genre = levelAt(0);
    const int situation = levelAt(2);
    QList<int> genreTags;
    for (const auto& name : {"House", "Techno", "Disco", "Ambient", "Funk"}) {
        genreTags.append(m_dao.createTag(genre, QString::fromLatin1(name)));
    }
    const int peak = m_dao.createTag(situation, QStringLiteral("Peak"));
    ASSERT_GE(peak, 0);
    {
        ScopedTransaction transaction(dbConnection());
        QSqlQuery insert(dbConnection());
        insert.prepare(QStringLiteral(
                "INSERT INTO library (id, title, location) VALUES (:id, :title, :id)"));
        QSqlQuery location(dbConnection());
        location.prepare(QStringLiteral(
                "INSERT INTO track_locations (id, location) VALUES (:id, :location)"));
        QSqlQuery link(dbConnection());
        link.prepare(QStringLiteral(
                "INSERT INTO track_tags (track_id, tag_id) VALUES (:track, :tag)"));
        for (int id = 1; id <= kTracks; ++id) {
            location.bindValue(QStringLiteral(":id"), id);
            location.bindValue(QStringLiteral(":location"), QStringLiteral("/m/%1.mp3").arg(id));
            ASSERT_TRUE(location.exec()) << location.lastError().text().toStdString();
            insert.bindValue(QStringLiteral(":id"), id);
            insert.bindValue(QStringLiteral(":title"), QStringLiteral("Track %1").arg(id));
            ASSERT_TRUE(insert.exec()) << insert.lastError().text().toStdString();
            // Most tracks have one or two genre tags; one in three is a peak track.
            if (id % 7 != 0) {
                link.bindValue(QStringLiteral(":track"), id);
                link.bindValue(QStringLiteral(":tag"), genreTags[id % 5]);
                ASSERT_TRUE(link.exec());
            }
            if (id % 4 == 0) {
                link.bindValue(QStringLiteral(":track"), id);
                link.bindValue(QStringLiteral(":tag"), genreTags[(id + 1) % 5]);
                ASSERT_TRUE(link.exec());
            }
            if (id % 3 == 0) {
                link.bindValue(QStringLiteral(":track"), id);
                link.bindValue(QStringLiteral(":tag"), peak);
                ASSERT_TRUE(link.exec());
            }
        }
        ASSERT_TRUE(transaction.commit());
    }
    QStringList columns = {QStringLiteral("library.id"), QStringLiteral("library.title")};
    for (int level = 0; level < TagDao::kColumnLevelCount; ++level) {
        columns.append(TagDao::columnSql(level, QStringLiteral("library.id")) +
                QStringLiteral(" AS tag%1").arg(level + 1));
    }
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec(QStringLiteral(
            "CREATE TEMPORARY VIEW tag_sort_view AS SELECT %1 FROM library "
            "INNER JOIN track_locations ON library.location = track_locations.id")
                    .arg(columns.join(QLatin1Char(',')))))
            << query.lastError().text().toStdString();

    // As the track cache: read every row once, then sort by a tag column.
    QElapsedTimer timer;
    timer.start();
    ASSERT_TRUE(query.exec(QStringLiteral("SELECT id, title, tag1, tag2, tag3, tag4 "
                                          "FROM tag_sort_view")));
    int rows = 0;
    while (query.next()) {
        ++rows;
    }
    const qint64 readMs = timer.restart();
    query.setForwardOnly(true);
    ASSERT_TRUE(query.exec(QStringLiteral("SELECT id FROM tag_sort_view ORDER BY ") +
            mixxx::DbConnection::collateLexicographically(QStringLiteral("lower(tag1)")) +
            QStringLiteral(" DESC")))
            << query.lastError().text().toStdString();
    int sorted = 0;
    QVariant first;
    while (query.next()) {
        if (sorted++ == 0) {
            first = query.value(0);
        }
    }
    const qint64 sortMs = timer.elapsed();
    std::cout << "[ TAG SORT ] " << kTracks << " tracks: read all rows " << readMs
              << " ms, sort by Tag 1 " << sortMs << " ms" << std::endl;
    EXPECT_EQ(kTracks, rows);
    EXPECT_EQ(kTracks, sorted);
    // "Techno" sorts first in descending order.
    EXPECT_EQ(QStringLiteral("Techno"), columnText(0, first.toInt()).section(',', 0, 0));
    EXPECT_LT(sortMs, 1000);
    EXPECT_LT(readMs, 1000);
}

// The queries of the search filters "tag:" and "tag1:" .. "tag4:".
TEST_F(TagDaoTest, FindsTracksByTagName) {
    const int house = m_dao.createTag(levelAt(0), "House");
    const int deepHouse = m_dao.createTag(levelAt(0), "Deep House");
    const int vocal = m_dao.createTag(levelAt(1), "Vocal");
    const int peak = m_dao.createTag(levelAt(2), "Peak");
    ASSERT_TRUE(m_dao.setTrackTag({track(2), track(1)}, house, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(3)}, deepHouse, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(4)}, vocal, true));
    ASSERT_TRUE(m_dao.setTrackTag({track(1)}, peak, true));

    using Ids = std::vector<TrackId>;
    // Any level, part of the name, any case; sorted, once each.
    EXPECT_EQ(Ids({track(1), track(2), track(3)}), m_dao.trackIdsByTagName(-1, "hOuSe", false));
    // The whole name only.
    EXPECT_EQ(Ids({track(1), track(2)}), m_dao.trackIdsByTagName(-1, "house", true));
    // One level only.
    EXPECT_EQ(Ids(), m_dao.trackIdsByTagName(0, "vocal", false));
    EXPECT_EQ(Ids({track(4)}), m_dao.trackIdsByTagName(1, "VOCAL", false));
    EXPECT_EQ(Ids({track(1)}), m_dao.trackIdsByTagName(2, "pea", false));
    // A quote in the name is no SQL problem.
    EXPECT_EQ(Ids(), m_dao.trackIdsByTagName(-1, "it's", false));

    EXPECT_EQ(Ids({track(1), track(2), track(3), track(4)}), m_dao.trackIdsWithTag(-1));
    EXPECT_EQ(Ids({track(1)}), m_dao.trackIdsWithTag(2));
    EXPECT_EQ(Ids(), m_dao.trackIdsWithTag(3));

    // The SQL forms select the same IDs.
    auto idsOf = [this](const QString& sql) {
        Ids ids;
        QSqlQuery query(dbConnection());
        if (!query.exec(sql)) {
            ADD_FAILURE() << sql.toStdString() << ": "
                          << query.lastError().text().toStdString();
            return ids;
        }
        while (query.next()) {
            ids.push_back(TrackId(query.value(0)));
        }
        return ids;
    };
    EXPECT_EQ(Ids({track(1), track(2), track(3)}),
            idsOf(m_dao.trackIdsByTagNameSql(-1, "house", false)));
    EXPECT_EQ(Ids({track(4)}), idsOf(m_dao.trackIdsByTagNameSql(1, "vocal", true)));
    EXPECT_EQ(Ids({track(1)}), idsOf(TagDao::trackIdsWithTagSql(2)));
}

// The schema upgrade of an existing library.
class TagDaoSchemaTest : public MixxxDbTest {};

TEST_F(TagDaoSchemaTest, UpgradeAddsTheFourDefaultLevels) {
    {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(46, MixxxDb::kDefaultSchemaFile));
        QSqlQuery query(dbConnection());
        ASSERT_TRUE(query.exec("INSERT INTO Playlists (name, hidden) VALUES ('Friday', 0)"));
        EXPECT_FALSE(query.exec("SELECT id FROM tag_levels"));
    }

    SchemaManager schemaManager(dbConnection());
    ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
            schemaManager.upgradeToSchemaVersion(47, MixxxDb::kDefaultSchemaFile));

    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec("SELECT position, name FROM tag_levels ORDER BY position"));
    QStringList names;
    int expectedPosition = 0;
    while (query.next()) {
        EXPECT_EQ(expectedPosition++, query.value(0).toInt());
        names.append(query.value(1).toString());
    }
    EXPECT_EQ(kDefaultNames, names);
    ASSERT_TRUE(query.exec("SELECT COUNT(*) FROM tags"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(0, query.value(0).toInt());
    ASSERT_TRUE(query.exec("SELECT name FROM Playlists"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(QStringLiteral("Friday"), query.value(0).toString());

    // Unique names in a level; one link per track and tag.
    EXPECT_TRUE(query.exec("INSERT INTO tags (level_id, name, position) VALUES (1, 'House', 0)"));
    EXPECT_FALSE(query.exec("INSERT INTO tags (level_id, name, position) VALUES (1, 'House', 1)"));
    EXPECT_TRUE(query.exec("INSERT INTO tags (level_id, name, position) VALUES (2, 'House', 0)"));
    const char* link = "INSERT INTO track_tags (track_id, tag_id) VALUES (7, 1)";
    EXPECT_TRUE(query.exec(link));
    EXPECT_FALSE(query.exec(link));
}

// The text and the warning of the tag cells.

Tag tagAt(int position, const QString& name) {
    Tag tag;
    tag.id = 100 + position;
    tag.levelId = 1;
    tag.position = position;
    tag.name = name;
    return tag;
}

TEST(TagDaoCellsTest, CellTextJoinsTheNamesInTagOrder) {
    EXPECT_EQ(QStringLiteral("House, Techno, Disco"),
            mixxx::tagcells::cellText({tagAt(2, QStringLiteral("Disco")),
                    tagAt(0, QStringLiteral("House")),
                    tagAt(1, QStringLiteral("Techno"))}));
    EXPECT_EQ(QStringLiteral("Peak"), mixxx::tagcells::cellText({tagAt(0, QStringLiteral("Peak"))}));
    EXPECT_EQ(QString(), mixxx::tagcells::cellText({}));
}

TEST(TagDaoCellsTest, NoWarningWhenTheLevelsAreFilledFromTheTop) {
    EXPECT_TRUE(mixxx::tagcells::warningLevels({"", "", "", ""}).isEmpty());
    EXPECT_TRUE(mixxx::tagcells::warningLevels({"House", "", "", ""}).isEmpty());
    EXPECT_TRUE(mixxx::tagcells::warningLevels({"House", "Vocal", "Peak", "Dark"}).isEmpty());
    EXPECT_TRUE(mixxx::tagcells::warningLevels({}).isEmpty());
    EXPECT_EQ(QString(), mixxx::tagcells::warningToolTip({"House", "Vocal", "", ""}, 2));
    EXPECT_EQ(QString(), mixxx::tagcells::warningToolTip({"", "", "", ""}, 3));
}

TEST(TagDaoCellsTest, WarnsForATagBelowAnEmptyLevel) {
    const QStringList gapAtTop = {"", "Vocal", "", "Dark"};
    EXPECT_EQ((QList<int>{2, 4}), mixxx::tagcells::warningLevels(gapAtTop));
    EXPECT_EQ(QStringLiteral("Set a tag in level 1 first"),
            mixxx::tagcells::warningToolTip(gapAtTop, 2));
    EXPECT_EQ(QStringLiteral("Set a tag in level 1 first"),
            mixxx::tagcells::warningToolTip(gapAtTop, 4));
    // An empty cell shows no warning.
    EXPECT_EQ(QString(), mixxx::tagcells::warningToolTip(gapAtTop, 1));
    EXPECT_EQ(QString(), mixxx::tagcells::warningToolTip(gapAtTop, 3));

    const QStringList gapInMiddle = {"House", "", "Peak", ""};
    EXPECT_EQ(QList<int>{3}, mixxx::tagcells::warningLevels(gapInMiddle));
    EXPECT_EQ(QStringLiteral("Set a tag in level 2 first"),
            mixxx::tagcells::warningToolTip(gapInMiddle, 3));
}

TEST(TagDaoCellsTest, WarningWorksForAnyLevelCount) {
    EXPECT_EQ(QList<int>{5},
            mixxx::tagcells::warningLevels({"A", "B", "C", "", "E"}));
    EXPECT_EQ(QStringLiteral("Set a tag in level 4 first"),
            mixxx::tagcells::warningToolTip({"A", "B", "C", "", "E"}, 5));
    EXPECT_EQ(QList<int>{2}, mixxx::tagcells::warningLevels({"", "B"}));
    // A level outside the cells shows no warning.
    EXPECT_EQ(QString(), mixxx::tagcells::warningToolTip({"", "B"}, 3));
    EXPECT_EQ(QString(), mixxx::tagcells::warningToolTip({"", "B"}, 0));
}

} // namespace

// End of AI-generated text.
