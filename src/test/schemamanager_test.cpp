#include "database/schemamanager.h"

#include <QSqlQuery>

#include "library/dao/settingsdao.h"
#include "test/mixxxdbtest.h"

class SchemaManagerTest : public MixxxDbTest {};

TEST_F(SchemaManagerTest, UpgradeFromPreviousToNextVersion) {
    // Verify that all schema migrations work as expected
    for (int currentVersion = 0;
            currentVersion < MixxxDb::kRequiredSchemaVersion;
            ++currentVersion) {
        const auto targetVersion = currentVersion + 1;
        SchemaManager schemaManager(dbConnection());

        {
            const auto result = schemaManager.upgradeToSchemaVersion(
                    targetVersion, MixxxDb::kDefaultSchemaFile);
            EXPECT_EQ(SchemaManager::Result::UpgradeSucceeded, result);
            EXPECT_EQ(targetVersion, schemaManager.readCurrentVersion());
            EXPECT_EQ(targetVersion, schemaManager.readLastUsedVersion());
        }

        {
            const auto result = schemaManager.upgradeToSchemaVersion(
                    targetVersion, MixxxDb::kDefaultSchemaFile);
            EXPECT_EQ(SchemaManager::Result::CurrentVersion, result);
            EXPECT_EQ(targetVersion, schemaManager.readCurrentVersion());
            EXPECT_EQ(targetVersion, schemaManager.readLastUsedVersion());
        }

        const auto minCompatibleVersion = schemaManager.readMinBackwardsCompatibleVersion();
        ASSERT_TRUE(minCompatibleVersion <= targetVersion);
        if (minCompatibleVersion == targetVersion) {
            continue;
        }

        // Verify that backwards compatibility works as advertised

        {
            const auto result = schemaManager.upgradeToSchemaVersion(
                    minCompatibleVersion, MixxxDb::kDefaultSchemaFile);
            EXPECT_EQ(SchemaManager::Result::NewerVersionBackwardsCompatible, result);
            EXPECT_EQ(targetVersion, schemaManager.readCurrentVersion());
            EXPECT_EQ(minCompatibleVersion, schemaManager.readLastUsedVersion());
        }

        if (minCompatibleVersion > 0) {
            const auto result = schemaManager.upgradeToSchemaVersion(
                    minCompatibleVersion - 1, MixxxDb::kDefaultSchemaFile);
            EXPECT_EQ(SchemaManager::Result::NewerVersionIncompatible, result);
            EXPECT_EQ(targetVersion, schemaManager.readCurrentVersion());
            EXPECT_EQ(minCompatibleVersion, schemaManager.readLastUsedVersion());
        }

        {
            const auto result = schemaManager.upgradeToSchemaVersion(
                    targetVersion, MixxxDb::kDefaultSchemaFile);
            EXPECT_EQ(SchemaManager::Result::UpgradeSucceeded, result);
            EXPECT_EQ(targetVersion, schemaManager.readCurrentVersion());
            EXPECT_EQ(targetVersion, schemaManager.readLastUsedVersion());
        }
    }
}

TEST_F(SchemaManagerTest, NonExistentSchema) {
    SchemaManager schemaManager(dbConnection());
    SchemaManager::Result result = schemaManager.upgradeToSchemaVersion(
            MixxxDb::kRequiredSchemaVersion, ":file_doesnt_exist.xml");
    EXPECT_EQ(SchemaManager::Result::SchemaError, result);
}

TEST_F(SchemaManagerTest, UpgradeFailed) {
    // Establish preconditions for test
    {
        // Upgrade to version 3 to get the modern library table.
        SchemaManager schemaManager(dbConnection());
        SchemaManager::Result result = schemaManager.upgradeToSchemaVersion(
                3, MixxxDb::kDefaultSchemaFile);
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded, result);

        // Drop a table that is expected to exist.
        QSqlQuery query(dbConnection());
        ASSERT_TRUE(query.exec("DROP TABLE PlaylistTracks"));
    }

    SchemaManager schemaManager(dbConnection());
    SchemaManager::Result result = schemaManager.upgradeToSchemaVersion(
            MixxxDb::kRequiredSchemaVersion, MixxxDb::kDefaultSchemaFile);
    EXPECT_EQ(SchemaManager::Result::UpgradeFailed, result);
}

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(SchemaManagerTest, HotCueAutoLoadIsOnForExistingTracks) {
    // A library of the version before the flag exists, with two tracks.
    {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        41, MixxxDb::kDefaultSchemaFile));
        QSqlQuery query(dbConnection());
        ASSERT_TRUE(query.exec("INSERT INTO library (artist, title) VALUES ('a', 'one')"));
        ASSERT_TRUE(query.exec("INSERT INTO library (artist, title) VALUES ('b', 'two')"));
        EXPECT_FALSE(query.exec("SELECT hotcue_autoload FROM library"));
    }

    SchemaManager schemaManager(dbConnection());
    ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
            schemaManager.upgradeToSchemaVersion(
                    42, MixxxDb::kDefaultSchemaFile));

    // The tracks of the old library have the flag on.
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec("SELECT hotcue_autoload FROM library ORDER BY id"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(1, query.value(0).toInt());
    ASSERT_TRUE(query.next());
    EXPECT_EQ(1, query.value(0).toInt());
    EXPECT_FALSE(query.next());

    // A row that does not set the flag gets it on as well.
    ASSERT_TRUE(query.exec("INSERT INTO library (artist, title) VALUES ('c', 'three')"));
    ASSERT_TRUE(query.exec("SELECT hotcue_autoload FROM library WHERE title='three'"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(1, query.value(0).toInt());
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(SchemaManagerTest, BitDepthIsUnknownForExistingTracks) {
    // A library of the version before the bit depth exists, with two tracks.
    {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        42, MixxxDb::kDefaultSchemaFile));
        QSqlQuery query(dbConnection());
        ASSERT_TRUE(query.exec("INSERT INTO library (artist, title) VALUES ('a', 'one')"));
        ASSERT_TRUE(query.exec("INSERT INTO library (artist, title) VALUES ('b', 'two')"));
        EXPECT_FALSE(query.exec("SELECT bit_depth FROM library"));
    }

    SchemaManager schemaManager(dbConnection());
    ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
            schemaManager.upgradeToSchemaVersion(
                    43, MixxxDb::kDefaultSchemaFile));

    // The tracks of the old library keep their rows. Their bit depth is 0
    // (unknown), not NULL. The migration does not read any file.
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec("SELECT title, bit_depth FROM library ORDER BY id"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(QStringLiteral("one"), query.value(0).toString());
    EXPECT_FALSE(query.value(1).isNull());
    EXPECT_EQ(0, query.value(1).toInt());
    ASSERT_TRUE(query.next());
    EXPECT_EQ(QStringLiteral("two"), query.value(0).toString());
    EXPECT_FALSE(query.value(1).isNull());
    EXPECT_EQ(0, query.value(1).toInt());
    EXPECT_FALSE(query.next());

    // The flag column of the version before is still there.
    ASSERT_TRUE(query.exec("SELECT hotcue_autoload FROM library"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(1, query.value(0).toInt());

    // A row that does not set the bit depth gets 0 as well.
    ASSERT_TRUE(query.exec("INSERT INTO library (artist, title) VALUES ('c', 'three')"));
    ASSERT_TRUE(query.exec("SELECT bit_depth FROM library WHERE title='three'"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(0, query.value(0).toInt());
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(SchemaManagerTest, PlaylistArtworkIsEmptyForExistingPlaylists) {
    // A library of the version before the playlist artwork exists.
    {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        43, MixxxDb::kDefaultSchemaFile));
        QSqlQuery query(dbConnection());
        ASSERT_TRUE(query.exec("INSERT INTO Playlists (name, hidden) VALUES ('Friday', 0)"));
        ASSERT_TRUE(query.exec("INSERT INTO Playlists (name, hidden) VALUES ('Sat', 0)"));
        EXPECT_FALSE(query.exec("SELECT artwork FROM Playlists"));
    }

    SchemaManager schemaManager(dbConnection());
    ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
            schemaManager.upgradeToSchemaVersion(
                    44, MixxxDb::kDefaultSchemaFile));

    // The playlists of the old library keep their rows and have no artwork.
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec("SELECT name, artwork FROM Playlists ORDER BY id"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(QStringLiteral("Friday"), query.value(0).toString());
    EXPECT_TRUE(query.value(1).isNull());
    ASSERT_TRUE(query.next());
    EXPECT_EQ(QStringLiteral("Sat"), query.value(0).toString());
    EXPECT_TRUE(query.value(1).isNull());
    EXPECT_FALSE(query.next());

    // The column of the version before is still there.
    EXPECT_TRUE(query.exec("SELECT bit_depth FROM library"));
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(SchemaManagerTest, StickStateIsEmptyAfterTheUpgrade) {
    // A library of the version before the record of the sticks.
    {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        44, MixxxDb::kDefaultSchemaFile));
        QSqlQuery query(dbConnection());
        ASSERT_TRUE(query.exec("INSERT INTO Playlists (name, hidden) VALUES ('Friday', 0)"));
        EXPECT_FALSE(query.exec("SELECT volume FROM stick_state"));
    }

    SchemaManager schemaManager(dbConnection());
    ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
            schemaManager.upgradeToSchemaVersion(
                    45, MixxxDb::kDefaultSchemaFile));

    // The table is there and empty; the old rows stay.
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec("SELECT COUNT(*) FROM stick_state"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(0, query.value(0).toInt());
    ASSERT_TRUE(query.exec("SELECT name, artwork FROM Playlists"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(QStringLiteral("Friday"), query.value(0).toString());

    // One row for each stick, kind and item.
    const char* insert =
            "INSERT INTO stick_state (volume, device_name, kind, item, anlz_hash, "
            "cue_hash, mark) VALUES ('v', 'STICK', 0, '/Contents/a.mp3', x'01', x'02', 0)";
    EXPECT_TRUE(query.exec(insert));
    EXPECT_FALSE(query.exec(insert));
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(SchemaManagerTest, HotCueBankListsAreEmptyAfterTheUpgrade) {
    // A library of the version before the hot cue bank lists.
    {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        45, MixxxDb::kDefaultSchemaFile));
        QSqlQuery query(dbConnection());
        ASSERT_TRUE(query.exec("INSERT INTO Playlists (name, hidden) VALUES ('Friday', 0)"));
        EXPECT_FALSE(query.exec("SELECT id FROM hot_cue_bank_lists"));
    }

    SchemaManager schemaManager(dbConnection());
    ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
            schemaManager.upgradeToSchemaVersion(
                    46, MixxxDb::kDefaultSchemaFile));

    // The tables are there and empty; the old rows stay.
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec("SELECT COUNT(*) FROM hot_cue_bank_lists"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(0, query.value(0).toInt());
    ASSERT_TRUE(query.exec("SELECT COUNT(*) FROM hot_cue_banks"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(0, query.value(0).toInt());
    ASSERT_TRUE(query.exec("SELECT name FROM Playlists"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(QStringLiteral("Friday"), query.value(0).toString());

    // A new list is at the top level with no artwork; one bank per pad.
    ASSERT_TRUE(query.exec("INSERT INTO hot_cue_bank_lists (name) VALUES ('Banks')"));
    ASSERT_TRUE(query.exec("SELECT parent_id, position, is_folder, image FROM hot_cue_bank_lists"));
    ASSERT_TRUE(query.next());
    EXPECT_TRUE(query.value(0).isNull());
    EXPECT_EQ(0, query.value(1).toInt());
    EXPECT_EQ(0, query.value(2).toInt());
    EXPECT_TRUE(query.value(3).isNull());
    const char* insert =
            "INSERT INTO hot_cue_banks (list_id, slot, track_id, hot_cue_index) "
            "VALUES (1, 0, 7, 0)";
    EXPECT_TRUE(query.exec(insert));
    EXPECT_FALSE(query.exec(insert));
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(SchemaManagerTest, StickStateKeepsItsRowsWithNoTagHashAfterTheUpgrade) {
    // A library of the version before the tag hash, with one record.
    {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        47, MixxxDb::kDefaultSchemaFile));
        QSqlQuery query(dbConnection());
        ASSERT_TRUE(query.exec(
                "INSERT INTO stick_state (volume, device_name, kind, item, anlz_hash, "
                "cue_hash, mark) VALUES ('v', 'STICK', 0, '/Contents/a.mp3', x'01', x'02', 0)"));
        EXPECT_FALSE(query.exec("SELECT tag_hash FROM stick_state"));
    }

    SchemaManager schemaManager(dbConnection());
    ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
            schemaManager.upgradeToSchemaVersion(
                    48, MixxxDb::kDefaultSchemaFile));

    // The row stays, with no tag hash.
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec("SELECT item, anlz_hash, tag_hash FROM stick_state"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(QStringLiteral("/Contents/a.mp3"), query.value(0).toString());
    EXPECT_EQ(QByteArray("\x01"), query.value(1).toByteArray());
    EXPECT_TRUE(query.value(2).isNull());
    EXPECT_FALSE(query.next());
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(SchemaManagerTest, LibraryRowsHaveNoLabelAfterTheUpgradeTo49) {
    // Categories slice 4: the record label column comes with revision 49.
    // (An upgrade to a missing revision is a debug assertion that ends the
    // test program, so stop here without it.)
    // AI-generated (Claude Code): revision 50 follows.
    ASSERT_GE(MixxxDb::kRequiredSchemaVersion, 49);
    // A library of the version before the label, with one track row.
    {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        48, MixxxDb::kDefaultSchemaFile));
        QSqlQuery query(dbConnection());
        ASSERT_TRUE(query.exec(
                "INSERT INTO library (artist, title) VALUES ('Bonobo', 'Kerala')"));
        EXPECT_FALSE(query.exec("SELECT label FROM library"));
    }

    SchemaManager schemaManager(dbConnection());
    ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
            schemaManager.upgradeToSchemaVersion(
                    49, MixxxDb::kDefaultSchemaFile));
    EXPECT_EQ(49, schemaManager.readCurrentVersion());

    // The row stays, with no label; a label can be written.
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec("SELECT artist, label FROM library"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(QStringLiteral("Bonobo"), query.value(0).toString());
    EXPECT_TRUE(query.value(1).isNull());
    EXPECT_FALSE(query.next());
    ASSERT_TRUE(query.exec("UPDATE library SET label = 'Ninja Tune'"));
    ASSERT_TRUE(query.exec("SELECT label FROM library"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(QStringLiteral("Ninja Tune"), query.value(0).toString());
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
TEST_F(SchemaManagerTest, TrackPhrasesAreEmptyAfterTheUpgradeTo50) {
    // Revision 50: the phrases of the tracks come with revision 50. (An upgrade
    // to a missing revision is a debug assertion that ends the test program,
    // so stop here without it.)
    ASSERT_GE(MixxxDb::kRequiredSchemaVersion, 50);
    {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        49, MixxxDb::kDefaultSchemaFile));
        QSqlQuery query(dbConnection());
        ASSERT_TRUE(query.exec(
                "INSERT INTO library (artist, title) VALUES ('Bonobo', 'Kerala')"));
        EXPECT_FALSE(query.exec("SELECT track_id FROM track_phrases"));
    }

    SchemaManager schemaManager(dbConnection());
    ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
            schemaManager.upgradeToSchemaVersion(
                    50, MixxxDb::kDefaultSchemaFile));
    EXPECT_EQ(50, schemaManager.readCurrentVersion());

    // The library row stays; the table is empty and takes one row for each
    // track.
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec("SELECT id, artist FROM library"));
    ASSERT_TRUE(query.next());
    const int trackId = query.value(0).toInt();
    EXPECT_EQ(QStringLiteral("Bonobo"), query.value(1).toString());
    ASSERT_TRUE(query.exec("SELECT COUNT(*) FROM track_phrases"));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(0, query.value(0).toInt());
    const QString insert = QStringLiteral(
            "INSERT INTO track_phrases (track_id, source, mood, bank, phrase_count, "
            "end_beat, section, grid) VALUES (%1, 0, 1, 0, 2, 65, x'00', x'00')")
                                   .arg(trackId);
    EXPECT_TRUE(query.exec(insert));
    // One row for each track.
    EXPECT_FALSE(query.exec(insert));
}
// End of AI-generated text.
