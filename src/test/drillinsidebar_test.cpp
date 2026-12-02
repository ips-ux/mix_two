// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the parts of the drill-in sidebar that need no widget: the path
// keys that find an item again after a tree rebuild, the level model that
// shows one level of a tree, the breadcrumb, and the sidebar style preference.
// They run on a plain tree model that looks like the library sidebar.
#include <gtest/gtest.h>

#include <QSignalSpy>
#include <memory>
#include <vector>

#include "library/sidebar/sidebarbreadcrumb.h"
#include "library/sidebar/sidebarlevelmodel.h"
#include "library/sidebar/sidebarpath.h"
#include "library/sidebar/sidebarstyle.h"
#include "library/treeitem.h"
#include "library/treeitemmodel.h"

namespace {

// The key of a test item: its data (as a node drag ID would be) when set,
// else its label.
QString testKey(const QModelIndex& index) {
    const QString data = index.data(TreeItemModel::kDataRole).toString();
    if (!data.isEmpty()) {
        return data;
    }
    return index.data(Qt::DisplayRole).toString();
}

const QStringList kPrimaryKeys = {
        QStringLiteral("tracks"),
        QStringLiteral("playlist"),
        QStringLiteral("autodj"),
        QStringLiteral("history")};

QStringList labelsOf(const QList<QPersistentModelIndex>& rows) {
    QStringList labels;
    for (const auto& row : rows) {
        labels.append(row.data(Qt::DisplayRole).toString());
    }
    return labels;
}

QStringList labelsOf(const SidebarLevelModel& level) {
    QStringList labels;
    for (int row = 0; row < level.rowCount(); ++row) {
        labels.append(level.index(row, 0).data(Qt::DisplayRole).toString());
    }
    return labels;
}

class DrillInSidebarTest : public ::testing::Test {
  protected:
    void SetUp() override {
        m_pModel = std::make_unique<TreeItemModel>();
        m_pModel->setRootItem(buildTree(false));
    }

    // Top level as the library sidebar has it (feature order of the app):
    //   Collection (tracks), Queued (autodj),
    //   Playlists (playlist) > Folder A (node:1) > House (node:2),
    //                                             Folder Deep (node:4) > Deep 1 (node:5)
    //                        > Warmup (node:6)
    //   Crates (crates) > Crate X (c1), Same, Same
    //   Computer (computer), History (history) > 2026-12-01
    // `rebuilt` gives the same items as a feature rebuild could: Warmup
    // first, Folder A renamed to "Folder A2" (same key).
    static std::unique_ptr<TreeItem> buildTree(bool rebuilt) {
        auto pRoot = std::make_unique<TreeItem>();
        pRoot->appendChild(QStringLiteral("Collection"), QStringLiteral("tracks"));
        pRoot->appendChild(QStringLiteral("Queued"), QStringLiteral("autodj"));
        TreeItem* pPlaylists =
                pRoot->appendChild(QStringLiteral("Playlists"), QStringLiteral("playlist"));
        if (rebuilt) {
            pPlaylists->appendChild(QStringLiteral("Warmup"), QStringLiteral("node:6"));
        }
        TreeItem* pFolderA = pPlaylists->appendChild(
                rebuilt ? QStringLiteral("Folder A2") : QStringLiteral("Folder A"),
                QStringLiteral("node:1"));
        pFolderA->appendChild(QStringLiteral("House"), QStringLiteral("node:2"));
        TreeItem* pDeep = pFolderA->appendChild(
                QStringLiteral("Folder Deep"), QStringLiteral("node:4"));
        pDeep->appendChild(QStringLiteral("Deep 1"), QStringLiteral("node:5"));
        if (!rebuilt) {
            pPlaylists->appendChild(QStringLiteral("Warmup"), QStringLiteral("node:6"));
        }
        TreeItem* pCrates = pRoot->appendChild(QStringLiteral("Crates"), QStringLiteral("crates"));
        pCrates->appendChild(QStringLiteral("Crate X"), QStringLiteral("c1"));
        pCrates->appendChild(QStringLiteral("Same"));
        pCrates->appendChild(QStringLiteral("Same"));
        pRoot->appendChild(QStringLiteral("Computer"), QStringLiteral("computer"));
        TreeItem* pHistory =
                pRoot->appendChild(QStringLiteral("History"), QStringLiteral("history"));
        pHistory->appendChild(QStringLiteral("2026-12-01"));
        return pRoot;
    }

    // The index of the item at the end of `labels`, from the top level down.
    QModelIndex find(const QStringList& labels) const {
        QModelIndex parent;
        for (const QString& label : labels) {
            QModelIndex found;
            for (int row = 0; row < m_pModel->rowCount(parent); ++row) {
                const QModelIndex child = m_pModel->index(row, 0, parent);
                if (child.data(Qt::DisplayRole).toString() == label) {
                    found = child;
                    break;
                }
            }
            if (!found.isValid()) {
                return QModelIndex();
            }
            parent = found;
        }
        return parent;
    }

    void appendRow(const QModelIndex& parent, const QString& label, const QString& data) {
        std::vector<std::unique_ptr<TreeItem>> rows;
        rows.push_back(std::make_unique<TreeItem>(label, data));
        m_pModel->insertTreeItemRows(std::move(rows), m_pModel->rowCount(parent), parent);
    }

    std::unique_ptr<SidebarBreadcrumb> libraryBreadcrumb() {
        auto pCrumb = std::make_unique<SidebarBreadcrumb>(
                m_pModel.get(), QStringLiteral("Library"), testKey);
        pCrumb->setFirstLevel(kPrimaryKeys, QStringLiteral("More"));
        return pCrumb;
    }

    std::unique_ptr<TreeItemModel> m_pModel;
};

// ---------------------------------------------------------------------------
// SidebarPath

TEST_F(DrillInSidebarTest, PathFromIndexHasOneKeyPerStepFromTheRootDown) {
    const QModelIndex deep = find({"Playlists", "Folder A", "Folder Deep"});
    ASSERT_TRUE(deep.isValid());

    const SidebarPath path = SidebarPath::fromIndex(deep, QModelIndex(), testKey);

    ASSERT_EQ(3, path.depth());
    EXPECT_EQ(QStringLiteral("playlist"), path.steps()[0].key);
    EXPECT_EQ(QStringLiteral("node:1"), path.steps()[1].key);
    EXPECT_EQ(QStringLiteral("node:4"), path.steps()[2].key);
    EXPECT_EQ(QStringLiteral("Folder A"), path.steps()[1].label);
    EXPECT_EQ(1, path.steps()[2].row);
}

TEST_F(DrillInSidebarTest, PathFromIndexStartsBelowTheSectionRoot) {
    const QModelIndex playlists = find({"Playlists"});
    const QModelIndex deep = find({"Playlists", "Folder A", "Folder Deep"});

    const SidebarPath path = SidebarPath::fromIndex(deep, playlists, testKey);

    ASSERT_EQ(2, path.depth());
    EXPECT_EQ(QStringLiteral("node:1"), path.steps()[0].key);
    EXPECT_EQ(QStringLiteral("node:4"), path.steps()[1].key);
}

TEST_F(DrillInSidebarTest, PathOfAnIndexOutsideTheSectionIsEmpty) {
    const QModelIndex crates = find({"Crates"});
    const QModelIndex house = find({"Playlists", "Folder A", "House"});

    EXPECT_TRUE(SidebarPath::fromIndex(house, crates, testKey).isEmpty());
}

TEST_F(DrillInSidebarTest, PathFindsTheSameItemAfterTheTreeIsRebuilt) {
    const SidebarPath path = SidebarPath::fromIndex(
            find({"Playlists", "Folder A", "Folder Deep"}), QModelIndex(), testKey);

    m_pModel->setRootItem(buildTree(true));

    int resolvedDepth = -1;
    const QModelIndex found = path.resolve(*m_pModel, QModelIndex(), testKey, &resolvedDepth);
    EXPECT_EQ(3, resolvedDepth);
    EXPECT_EQ(find({"Playlists", "Folder A2", "Folder Deep"}), found);
}

TEST_F(DrillInSidebarTest, PathStopsAtTheDeepestStepThatStillExists) {
    const SidebarPath path = SidebarPath::fromIndex(
            find({"Playlists", "Folder A", "Folder Deep"}), QModelIndex(), testKey);
    const QModelIndex playlists = find({"Playlists"});
    m_pModel->removeRows(find({"Playlists", "Folder A"}).row(), 1, playlists);

    int resolvedDepth = -1;
    const QModelIndex found = path.resolve(*m_pModel, QModelIndex(), testKey, &resolvedDepth);
    EXPECT_EQ(1, resolvedDepth);
    EXPECT_EQ(find({"Playlists"}), found);
}

TEST_F(DrillInSidebarTest, PathUsesTheRowToPickOneOfTwoItemsWithTheSameKey) {
    const QModelIndex crates = find({"Crates"});
    const QModelIndex secondSame = m_pModel->index(2, 0, crates);
    ASSERT_EQ(QStringLiteral("Same"), secondSame.data().toString());

    const SidebarPath path = SidebarPath::fromIndex(secondSame, QModelIndex(), testKey);
    const QModelIndex found = path.resolve(*m_pModel, QModelIndex(), testKey);

    EXPECT_EQ(secondSame, found);
}

TEST_F(DrillInSidebarTest, PathTextRoundTripKeepsEveryCharacter) {
    const SidebarPath path(QList<SidebarPathStep>{
            {QStringLiteral("a/b\\c,d;e"), QStringLiteral("Label \"1\"\n2 %3A |"), 0},
            {SidebarPath::moreKey(), QStringLiteral("More"), -1},
            {QStringLiteral("%20"), QString(), 7}});

    const QString text = path.toString();

    EXPECT_FALSE(text.isEmpty());
    EXPECT_EQ(path, SidebarPath::fromString(text));
}

// ---------------------------------------------------------------------------
// SidebarLevelModel

TEST_F(DrillInSidebarTest, LevelShowsTheChildrenOfOneItemOnly) {
    SidebarLevelModel level(m_pModel.get());
    const QModelIndex playlists = find({"Playlists"});

    level.setLevel(playlists);

    EXPECT_EQ(QStringList({"Folder A", "Warmup"}), labelsOf(level));
    EXPECT_TRUE(level.index(0, 0).data(SidebarLevelModel::HasChildrenRole).toBool());
    EXPECT_FALSE(level.index(1, 0).data(SidebarLevelModel::HasChildrenRole).toBool());
    EXPECT_EQ(find({"Playlists", "Folder A"}), level.sourceIndex(0));
    EXPECT_EQ(1, level.rowOfSource(find({"Playlists", "Warmup"})));
    EXPECT_EQ(-1, level.rowOfSource(find({"Playlists", "Folder A", "House"})));
}

TEST_F(DrillInSidebarTest, LevelOfTheTopShowsEveryTopItem) {
    SidebarLevelModel level(m_pModel.get());

    level.setLevel(QModelIndex());

    EXPECT_EQ(QStringList({"Collection", "Queued", "Playlists", "Crates", "Computer", "History"}),
            labelsOf(level));
}

TEST_F(DrillInSidebarTest, LevelFollowsARowInsertedInTheOpenLevelOnly) {
    SidebarLevelModel level(m_pModel.get());
    const QModelIndex playlists = find({"Playlists"});
    level.setLevel(playlists);
    QSignalSpy inserted(&level, &QAbstractItemModel::rowsInserted);

    appendRow(find({"Playlists", "Folder A"}), QStringLiteral("Other level"), QStringLiteral("n7"));
    EXPECT_EQ(0, inserted.count());

    appendRow(playlists, QStringLiteral("New list"), QStringLiteral("node:8"));
    EXPECT_EQ(1, inserted.count());
    EXPECT_EQ(QStringList({"Folder A", "Warmup", "New list"}), labelsOf(level));
}

TEST_F(DrillInSidebarTest, LevelFollowsARowRemovedFromTheOpenLevel) {
    SidebarLevelModel level(m_pModel.get());
    const QModelIndex playlists = find({"Playlists"});
    level.setLevel(playlists);
    QSignalSpy removed(&level, &QAbstractItemModel::rowsRemoved);

    m_pModel->removeRows(1, 1, playlists);

    EXPECT_EQ(1, removed.count());
    EXPECT_EQ(QStringList({"Folder A"}), labelsOf(level));
}

TEST_F(DrillInSidebarTest, LevelForwardsALabelChange) {
    SidebarLevelModel level(m_pModel.get());
    level.setLevel(find({"Playlists"}));
    QSignalSpy changed(&level, &QAbstractItemModel::dataChanged);

    m_pModel->setData(find({"Playlists", "Warmup"}), QStringLiteral("Warm up"), Qt::DisplayRole);

    ASSERT_EQ(1, changed.count());
    EXPECT_EQ(1, changed.first().at(0).value<QModelIndex>().row());
    EXPECT_EQ(QStringLiteral("Warm up"), level.index(1, 0).data().toString());
}

TEST_F(DrillInSidebarTest, LevelIsLostWhenItsParentIsRemoved) {
    SidebarLevelModel level(m_pModel.get());
    level.setLevel(find({"Playlists", "Folder A"}));
    ASSERT_EQ(2, level.rowCount());
    QSignalSpy lost(&level, &SidebarLevelModel::levelLost);

    m_pModel->removeRows(find({"Playlists"}).row(), 1, QModelIndex());

    EXPECT_EQ(1, lost.count());
    EXPECT_EQ(0, level.rowCount());
}

TEST_F(DrillInSidebarTest, LevelIsLostWhenTheTreeIsReset) {
    SidebarLevelModel level(m_pModel.get());
    level.setLevel(find({"Playlists"}));
    QSignalSpy lost(&level, &SidebarLevelModel::levelLost);

    m_pModel->setRootItem(buildTree(true));

    EXPECT_EQ(1, lost.count());
    EXPECT_EQ(0, level.rowCount());
}

TEST_F(DrillInSidebarTest, FixedRowsEndWithTheMoreLine) {
    SidebarLevelModel level(m_pModel.get());

    level.setFixedRows({QPersistentModelIndex(find({"Collection"})),
                               QPersistentModelIndex(find({"Playlists"}))},
            QStringLiteral("More"));

    EXPECT_EQ(QStringList({"Collection", "Playlists", "More"}), labelsOf(level));
    EXPECT_TRUE(level.isMoreRow(2));
    EXPECT_FALSE(level.isMoreRow(1));
    EXPECT_TRUE(level.index(2, 0).data(SidebarLevelModel::IsMoreRole).toBool());
    EXPECT_TRUE(level.index(2, 0).data(SidebarLevelModel::HasChildrenRole).toBool());
    EXPECT_FALSE(level.sourceIndex(2).isValid());
    EXPECT_EQ(find({"Playlists"}), level.sourceIndex(1));
}

// ---------------------------------------------------------------------------
// SidebarBreadcrumb

TEST_F(DrillInSidebarTest, LibraryStartsWithCollectionPlaylistsQueuedHistoryAndMore) {
    auto pCrumb = libraryBreadcrumb();

    EXPECT_EQ(0, pCrumb->depth());
    EXPECT_EQ(QStringList({"Library"}), pCrumb->labels());
    EXPECT_EQ(QStringList({"Collection", "Playlists", "Queued", "History"}),
            labelsOf(pCrumb->levelRows()));
    EXPECT_TRUE(pCrumb->levelHasMoreLine());
    EXPECT_FALSE(pCrumb->isInMore());

    SidebarLevelModel level(m_pModel.get());
    level.showLevel(*pCrumb);
    EXPECT_EQ(QStringList({"Collection", "Playlists", "Queued", "History", "More"}),
            labelsOf(level));
}

TEST_F(DrillInSidebarTest, MoreOpensALevelWithTheOtherItemsInModelOrder) {
    auto pCrumb = libraryBreadcrumb();

    ASSERT_TRUE(pCrumb->pushMore());

    EXPECT_TRUE(pCrumb->isInMore());
    EXPECT_EQ(1, pCrumb->depth());
    EXPECT_EQ(QStringList({"Library", "More"}), pCrumb->labels());
    EXPECT_EQ(QStringList({"Crates", "Computer"}), labelsOf(pCrumb->levelRows()));
    EXPECT_FALSE(pCrumb->levelHasMoreLine());

    ASSERT_TRUE(pCrumb->push(find({"Crates"})));
    EXPECT_EQ(QStringList({"Library", "More", "Crates"}), pCrumb->labels());
    EXPECT_EQ(QStringList({"Crate X", "Same", "Same"}), labelsOf(pCrumb->levelRows()));
    ASSERT_EQ(2, pCrumb->path().depth());
    EXPECT_EQ(SidebarPath::moreKey(), pCrumb->path().steps()[0].key);
    EXPECT_EQ(QStringLiteral("crates"), pCrumb->path().steps()[1].key);

    ASSERT_TRUE(pCrumb->pop());
    EXPECT_TRUE(pCrumb->isInMore());
    ASSERT_TRUE(pCrumb->pop());
    EXPECT_TRUE(pCrumb->levelHasMoreLine());
}

TEST_F(DrillInSidebarTest, PushingAFolderDrillsInOneLevel) {
    auto pCrumb = libraryBreadcrumb();
    QSignalSpy changed(pCrumb.get(), &SidebarBreadcrumb::changed);

    ASSERT_TRUE(pCrumb->push(find({"Playlists"})));

    EXPECT_EQ(1, changed.count());
    EXPECT_EQ(1, pCrumb->depth());
    EXPECT_EQ(QStringList({"Library", "Playlists"}), pCrumb->labels());
    EXPECT_EQ(find({"Playlists"}), pCrumb->levelParent());
    EXPECT_EQ(QStringList({"Folder A", "Warmup"}), labelsOf(pCrumb->levelRows()));
    EXPECT_FALSE(pCrumb->levelHasMoreLine());

    ASSERT_TRUE(pCrumb->push(find({"Playlists", "Folder A"})));
    EXPECT_EQ(QStringList({"Library", "Playlists", "Folder A"}), pCrumb->labels());
    EXPECT_EQ(QStringList({"House", "Folder Deep"}), labelsOf(pCrumb->levelRows()));
}

TEST_F(DrillInSidebarTest, PushingALeafOrAnItemOfAnotherLevelChangesNothing) {
    auto pCrumb = libraryBreadcrumb();
    QSignalSpy changed(pCrumb.get(), &SidebarBreadcrumb::changed);

    EXPECT_FALSE(pCrumb->push(find({"Collection"})));
    EXPECT_FALSE(pCrumb->push(find({"Playlists", "Folder A"})));
    EXPECT_FALSE(pCrumb->push(find({"Crates"}))); // behind "More"

    EXPECT_EQ(0, changed.count());
    EXPECT_EQ(0, pCrumb->depth());
}

TEST_F(DrillInSidebarTest, BackGoesUpOneLevelAndStopsAtTheRoot) {
    auto pCrumb = libraryBreadcrumb();
    ASSERT_TRUE(pCrumb->push(find({"Playlists"})));
    ASSERT_TRUE(pCrumb->push(find({"Playlists", "Folder A"})));

    EXPECT_TRUE(pCrumb->pop());
    EXPECT_EQ(QStringList({"Library", "Playlists"}), pCrumb->labels());
    EXPECT_TRUE(pCrumb->pop());
    EXPECT_EQ(QStringList({"Library"}), pCrumb->labels());
    EXPECT_FALSE(pCrumb->pop());
    EXPECT_EQ(0, pCrumb->depth());
}

TEST_F(DrillInSidebarTest, ALinkOfTheBreadcrumbGoesBackToThatStep) {
    auto pCrumb = libraryBreadcrumb();
    ASSERT_TRUE(pCrumb->push(find({"Playlists"})));
    ASSERT_TRUE(pCrumb->push(find({"Playlists", "Folder A"})));
    ASSERT_TRUE(pCrumb->push(find({"Playlists", "Folder A", "Folder Deep"})));
    ASSERT_EQ(3, pCrumb->depth());

    EXPECT_FALSE(pCrumb->popTo(3)); // the open level is not a link
    EXPECT_FALSE(pCrumb->popTo(5));
    EXPECT_TRUE(pCrumb->popTo(1));
    EXPECT_EQ(QStringList({"Library", "Playlists"}), pCrumb->labels());
    EXPECT_TRUE(pCrumb->popTo(0));
    EXPECT_EQ(0, pCrumb->depth());
}

TEST_F(DrillInSidebarTest, SetPathOpensTheLevelThatShowsAnItem) {
    auto pCrumb = libraryBreadcrumb();

    pCrumb->setPath(find({"Playlists", "Folder A", "Folder Deep", "Deep 1"}));
    EXPECT_EQ(QStringList({"Library", "Playlists", "Folder A", "Folder Deep"}),
            pCrumb->labels());
    EXPECT_EQ(find({"Playlists", "Folder A", "Folder Deep"}), pCrumb->levelParent());

    pCrumb->setPath(find({"Playlists", "Folder A"}));
    EXPECT_EQ(QStringList({"Library", "Playlists", "Folder A"}), pCrumb->labels());

    pCrumb->setPath(find({"Crates", "Crate X"}));
    EXPECT_EQ(QStringList({"Library", "More", "Crates"}), pCrumb->labels());
}

TEST_F(DrillInSidebarTest, AStickSectionShowsEveryChildOfItsRoot) {
    // A stick section: the root is the stick row, no "More" split.
    SidebarBreadcrumb crumb(m_pModel.get(), QStringLiteral("STICK"), testKey);
    crumb.setRootIndex(find({"Playlists"}));

    EXPECT_EQ(QStringList({"STICK"}), crumb.labels());
    EXPECT_EQ(find({"Playlists"}), crumb.levelParent());
    EXPECT_EQ(QStringList({"Folder A", "Warmup"}), labelsOf(crumb.levelRows()));
    EXPECT_FALSE(crumb.levelHasMoreLine());
    EXPECT_FALSE(crumb.pushMore());
    ASSERT_TRUE(crumb.push(find({"Playlists", "Folder A"})));
    EXPECT_EQ(QStringList({"STICK", "Folder A"}), crumb.labels());
}

TEST_F(DrillInSidebarTest, BreadcrumbFindsItsStepsAgainAfterTheTreeIsRebuilt) {
    auto pCrumb = libraryBreadcrumb();
    ASSERT_TRUE(pCrumb->push(find({"Playlists"})));
    ASSERT_TRUE(pCrumb->push(find({"Playlists", "Folder A"})));

    m_pModel->setRootItem(buildTree(true));

    EXPECT_EQ(2, pCrumb->depth());
    EXPECT_EQ(QStringList({"Library", "Playlists", "Folder A2"}), pCrumb->labels());
    EXPECT_EQ(find({"Playlists", "Folder A2"}), pCrumb->levelParent());
    EXPECT_EQ(QStringList({"House", "Folder Deep"}), labelsOf(pCrumb->levelRows()));
}

TEST_F(DrillInSidebarTest, BreadcrumbStopsAtTheDeepestStepLeftWhenTheOpenLevelIsRemoved) {
    auto pCrumb = libraryBreadcrumb();
    ASSERT_TRUE(pCrumb->push(find({"Playlists"})));
    ASSERT_TRUE(pCrumb->push(find({"Playlists", "Folder A"})));
    ASSERT_TRUE(pCrumb->push(find({"Playlists", "Folder A", "Folder Deep"})));
    QSignalSpy changed(pCrumb.get(), &SidebarBreadcrumb::changed);

    m_pModel->removeRows(find({"Playlists", "Folder A"}).row(), 1, find({"Playlists"}));

    EXPECT_GE(changed.count(), 1);
    EXPECT_EQ(1, pCrumb->depth());
    EXPECT_EQ(QStringList({"Library", "Playlists"}), pCrumb->labels());
    EXPECT_EQ(QStringList({"Warmup"}), labelsOf(pCrumb->levelRows()));
}

TEST_F(DrillInSidebarTest, ARowInsertedInTheOpenLevelShowsInItsRows) {
    auto pCrumb = libraryBreadcrumb();
    ASSERT_TRUE(pCrumb->push(find({"Playlists"})));

    appendRow(find({"Playlists"}), QStringLiteral("New list"), QStringLiteral("node:8"));

    EXPECT_EQ(QStringList({"Folder A", "Warmup", "New list"}), labelsOf(pCrumb->levelRows()));
    EXPECT_EQ(1, pCrumb->depth());
}

// ---------------------------------------------------------------------------
// Sidebar style preference

TEST(DrillInSidebarStyleTest, DrillInTextSelectsTheDrillInSidebar) {
    using namespace mixxx::library;
    EXPECT_EQ(SidebarStyle::DrillIn, sidebarStyleFromString(QStringLiteral("drillin")));
    EXPECT_EQ(QStringLiteral("drillin"), sidebarStyleToString(SidebarStyle::DrillIn));
}

TEST(DrillInSidebarStyleTest, TreeIsTheDefaultForEveryOtherText) {
    using namespace mixxx::library;
    EXPECT_EQ(SidebarStyle::Tree, sidebarStyleFromString(QStringLiteral("tree")));
    EXPECT_EQ(SidebarStyle::Tree, sidebarStyleFromString(QString()));
    EXPECT_EQ(SidebarStyle::Tree, sidebarStyleFromString(QStringLiteral("other")));
    EXPECT_EQ(QStringLiteral("tree"), sidebarStyleToString(SidebarStyle::Tree));
}

TEST(DrillInSidebarStyleTest, TheKeyIsLibrarySidebarStyle) {
    using namespace mixxx::library;
    EXPECT_EQ(QStringLiteral("[Library]"), kSidebarStyleConfigKey.group);
    EXPECT_EQ(QStringLiteral("sidebar_style"), kSidebarStyleConfigKey.item);
}

} // namespace

// End of AI-generated text.
