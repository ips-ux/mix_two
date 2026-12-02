// AI-generated (Claude Code). Start of AI-generated text.
#include <gtest/gtest.h>

#include <QByteArray>
#include <QSqlError>
#include <QSqlQuery>

#include "database/mixxxdb.h"
#include "database/schemamanager.h"
#include "library/dao/hotcuebankdao.h"
#include "test/mixxxdbtest.h"

namespace {

class HotCueBankDaoTest : public MixxxDbTest {
  protected:
    void SetUp() override {
        SchemaManager schemaManager(dbConnection());
        ASSERT_EQ(SchemaManager::Result::UpgradeSucceeded,
                schemaManager.upgradeToSchemaVersion(
                        MixxxDb::kRequiredSchemaVersion, MixxxDb::kDefaultSchemaFile));
        m_dao.initialize(dbConnection());
    }

    static TrackId track(int id) {
        return TrackId(QVariant(id));
    }

    HotCueBankDao m_dao;
};

TEST_F(HotCueBankDaoTest, SchemaHasTheTables) {
    EXPECT_GE(MixxxDb::kRequiredSchemaVersion, 46);
    QSqlQuery lists(dbConnection());
    EXPECT_TRUE(lists.exec(QStringLiteral(
            "SELECT id, name, parent_id, position, is_folder, image FROM hot_cue_bank_lists")))
            << lists.lastError().text().toStdString();
    QSqlQuery banks(dbConnection());
    EXPECT_TRUE(banks.exec(QStringLiteral(
            "SELECT list_id, slot, track_id, hot_cue_index FROM hot_cue_banks")))
            << banks.lastError().text().toStdString();
}

TEST_F(HotCueBankDaoTest, CreatesRenamesAndDeletesAList) {
    const int id = m_dao.createList(QStringLiteral("Warm Up Banks"));
    ASSERT_GE(id, 0);
    auto list = m_dao.list(id);
    ASSERT_TRUE(list);
    EXPECT_EQ(QStringLiteral("Warm Up Banks"), list->name);
    EXPECT_EQ(HotCueBankDao::kTopLevel, list->parentId);
    EXPECT_FALSE(list->isFolder);
    EXPECT_TRUE(list->banks.isEmpty());
    EXPECT_TRUE(list->image.isEmpty());

    ASSERT_TRUE(m_dao.renameList(id, QStringLiteral("Peak Banks")));
    EXPECT_EQ(QStringLiteral("Peak Banks"), m_dao.list(id)->name);
    EXPECT_FALSE(m_dao.renameList(id, QString()));
    EXPECT_FALSE(m_dao.renameList(id + 1000, QStringLiteral("None")));

    ASSERT_TRUE(m_dao.deleteList(id));
    EXPECT_FALSE(m_dao.list(id));
    EXPECT_TRUE(m_dao.children().isEmpty());
    EXPECT_EQ(-1, m_dao.createList(QString()));
}

TEST_F(HotCueBankDaoTest, KeepsTheOrderOfTheLists) {
    const int a = m_dao.createList(QStringLiteral("A"));
    const int b = m_dao.createList(QStringLiteral("B"));
    const int c = m_dao.createList(QStringLiteral("C"));
    ASSERT_GE(a, 0);
    ASSERT_GE(b, 0);
    ASSERT_GE(c, 0);
    QList<HotCueBankList> top = m_dao.children();
    ASSERT_EQ(3, top.size());
    EXPECT_EQ(a, top[0].id);
    EXPECT_EQ(b, top[1].id);
    EXPECT_EQ(c, top[2].id);
    EXPECT_EQ(0, top[0].position);
    EXPECT_EQ(2, top[2].position);

    // The lists after a deleted list move up.
    ASSERT_TRUE(m_dao.deleteList(b));
    top = m_dao.children();
    ASSERT_EQ(2, top.size());
    EXPECT_EQ(c, top[1].id);
    EXPECT_EQ(1, top[1].position);
}

TEST_F(HotCueBankDaoTest, EightSlotsAThroughH) {
    const int id = m_dao.createList(QStringLiteral("Banks"));
    ASSERT_GE(id, 0);
    for (int slot = 0; slot < HotCueBankDao::kSlotCount; ++slot) {
        EXPECT_TRUE(m_dao.setBank(id, slot, track(10 + slot), slot % 3)) << slot;
    }
    EXPECT_FALSE(m_dao.setBank(id, 8, track(30), 0));
    EXPECT_FALSE(m_dao.setBank(id, -1, track(31), 0));

    auto list = m_dao.list(id);
    ASSERT_TRUE(list);
    ASSERT_EQ(8, list->banks.size());
    for (int slot = 0; slot < 8; ++slot) {
        EXPECT_EQ(slot, list->banks[slot].slot);
        EXPECT_EQ(track(10 + slot), list->banks[slot].trackId);
        EXPECT_EQ(slot % 3, list->banks[slot].hotCueIndex);
    }

    // A new bank on a used pad replaces the old one.
    ASSERT_TRUE(m_dao.setBank(id, 2, track(40), 5));
    list = m_dao.list(id);
    ASSERT_EQ(8, list->banks.size());
    EXPECT_EQ(track(40), list->banks[2].trackId);
    EXPECT_EQ(5, list->banks[2].hotCueIndex);

    // A pad can be empty: the other pads keep their slot.
    ASSERT_TRUE(m_dao.clearBank(id, 0));
    list = m_dao.list(id);
    ASSERT_EQ(7, list->banks.size());
    EXPECT_EQ(1, list->banks[0].slot);
}

TEST_F(HotCueBankDaoTest, EachBankIsFromAnotherTrack) {
    const int id = m_dao.createList(QStringLiteral("Banks"));
    ASSERT_GE(id, 0);
    ASSERT_TRUE(m_dao.setBank(id, 0, track(7), 0));
    EXPECT_FALSE(m_dao.setBank(id, 1, track(7), 1));
    // The same pad can get another hot cue of its own track.
    EXPECT_TRUE(m_dao.setBank(id, 0, track(7), 2));
    // Another list can use the track.
    const int other = m_dao.createList(QStringLiteral("Other"));
    ASSERT_GE(other, 0);
    EXPECT_TRUE(m_dao.setBank(other, 0, track(7), 0));
}

TEST_F(HotCueBankDaoTest, FoldersHoldListsAndFolders) {
    const int folder = m_dao.createFolder(QStringLiteral("Sets"));
    ASSERT_GE(folder, 0);
    const int sub = m_dao.createFolder(QStringLiteral("Club"), folder);
    const int inFolder = m_dao.createList(QStringLiteral("Opening"), folder);
    const int inSub = m_dao.createList(QStringLiteral("Late"), sub);
    const int top = m_dao.createList(QStringLiteral("Loose"));
    ASSERT_GE(sub, 0);
    ASSERT_GE(inFolder, 0);
    ASSERT_GE(inSub, 0);
    ASSERT_GE(top, 0);

    EXPECT_TRUE(m_dao.list(folder)->isFolder);
    // A folder has no pads, and a list holds no lists.
    EXPECT_FALSE(m_dao.setBank(folder, 0, track(1), 0));
    EXPECT_EQ(-1, m_dao.createList(QStringLiteral("Bad"), top));

    const QList<HotCueBankList> topLevel = m_dao.children();
    ASSERT_EQ(2, topLevel.size());
    EXPECT_EQ(folder, topLevel[0].id);
    EXPECT_EQ(top, topLevel[1].id);
    const QList<HotCueBankList> inSets = m_dao.children(folder);
    ASSERT_EQ(2, inSets.size());
    EXPECT_EQ(sub, inSets[0].id);
    EXPECT_EQ(inFolder, inSets[1].id);
    EXPECT_EQ(folder, inSets[1].parentId);

    // Deleting a folder removes everything in it, with the banks.
    ASSERT_TRUE(m_dao.setBank(inSub, 0, track(1), 0));
    ASSERT_TRUE(m_dao.deleteList(folder));
    EXPECT_FALSE(m_dao.list(sub));
    EXPECT_FALSE(m_dao.list(inFolder));
    EXPECT_FALSE(m_dao.list(inSub));
    QSqlQuery query(dbConnection());
    ASSERT_TRUE(query.exec(QStringLiteral("SELECT COUNT(*) FROM hot_cue_banks")));
    ASSERT_TRUE(query.next());
    EXPECT_EQ(0, query.value(0).toInt());
    ASSERT_EQ(1, m_dao.children().size());
    EXPECT_EQ(0, m_dao.children()[0].position);
}

TEST_F(HotCueBankDaoTest, StoresTheArtwork) {
    const int id = m_dao.createList(QStringLiteral("Banks"));
    ASSERT_GE(id, 0);
    const QByteArray png = QByteArray::fromHex("89504e470d0a1a0a0000");
    ASSERT_TRUE(m_dao.setImage(id, png));
    EXPECT_EQ(png, m_dao.list(id)->image);
    ASSERT_TRUE(m_dao.setImage(id, QByteArray()));
    EXPECT_TRUE(m_dao.list(id)->image.isEmpty());
}

} // namespace

// End of AI-generated text.
