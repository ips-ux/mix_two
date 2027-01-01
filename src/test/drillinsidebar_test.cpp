// AI-generated (Claude Code). Start of AI-generated text.
// Tests for the parts of the drill-in sidebar that need no widget: the path
// keys that find an item again after a tree rebuild, the level model that
// shows one level of a tree, the breadcrumb, and the sidebar style preference.
// They run on a plain tree model that looks like the library sidebar.
#include <gtest/gtest.h>

#include <QDomDocument>
#include <QFile>
#include <QListView>
#include <QMimeData>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QWidget>
#include <memory>
#include <vector>

#include "library/sidebar/pinnedplaylistmodel.h"
#include "preferences/usersettings.h"
#include "library/sidebar/pinnedplaylists.h"
#include "library/sidebar/sidebarexport.h"
#include "library/sidebarmodel.h"
#include "library/sidebar/sidebarbreadcrumb.h"
#include "library/sidebar/sidebarknob.h"
#include "library/sidebar/sidebarpages.h"
#include "library/sidebar/sidebarsearch.h"
#include "library/sidebar/sidebarlevelmodel.h"
#include "library/rekordbox/sticklabel.h"
#include "library/sidebar/sidebarpath.h"
#include "library/sidebar/sidebarsections.h"
#include "library/sidebar/sidebarstate.h"
#include "library/sidebar/sidebarstyle.h"
#include "library/treeitem.h"
#include "library/treeitemmodel.h"
#include "skin/legacy/legacyskinparser.h"
#include "test/mixxxtest.h"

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
// Sections (slice 2): the Library section and one section per stick

// AI-generated (Claude Code). Start of AI-generated text.
const QString kStickMarker = QStringLiteral("::isRecordboxDevice::");

// The key of a sections test item: the first entry of its data (a stick row
// has {root, kind}), else its label. Same rule as the sidebar widget.
QString sectionsKey(const QModelIndex& index) {
    const QString key = SidebarPath::keyFromItemData(index.data(TreeItemModel::kDataRole));
    if (!key.isEmpty()) {
        return key;
    }
    return index.data(Qt::DisplayRole).toString();
}

class DrillInSidebarSectionsTest : public DrillInSidebarTest {
  protected:
    void SetUp() override {
        m_pModel = std::make_unique<TreeItemModel>();
        m_pModel->setRootItem(buildSticksTree(false));
        m_pSections = std::make_unique<SidebarSections>(m_pModel.get(), sectionsKey);
        m_pSections->setStickParentKey(QStringLiteral("rekordbox"));
        m_pSections->setLibrary(QStringLiteral("Library"), kPrimaryKeys, QStringLiteral("More"));
    }

    // Collection (tracks), Queued (autodj),
    // Playlists (playlist) > Folder A (node:1) > House (node:2); Warmup (node:6)
    // Crates (crates) > Crate X (c1)
    // Rekordbox (rekordbox) > STICK_A {E:/} > Lists (p:1) > Set 1 (p:2), Set 2 (p:3)
    // History (history)
    // `rebuilt`: Warmup first in Playlists (as after a feature rebuild).
    static std::unique_ptr<TreeItem> buildSticksTree(bool rebuilt) {
        auto pRoot = std::make_unique<TreeItem>();
        pRoot->appendChild(QStringLiteral("Collection"), QStringLiteral("tracks"));
        pRoot->appendChild(QStringLiteral("Queued"), QStringLiteral("autodj"));
        TreeItem* pPlaylists =
                pRoot->appendChild(QStringLiteral("Playlists"), QStringLiteral("playlist"));
        if (rebuilt) {
            pPlaylists->appendChild(QStringLiteral("Warmup"), QStringLiteral("node:6"));
        }
        TreeItem* pFolderA =
                pPlaylists->appendChild(QStringLiteral("Folder A"), QStringLiteral("node:1"));
        pFolderA->appendChild(QStringLiteral("House"), QStringLiteral("node:2"));
        if (!rebuilt) {
            pPlaylists->appendChild(QStringLiteral("Warmup"), QStringLiteral("node:6"));
        }
        TreeItem* pCrates = pRoot->appendChild(QStringLiteral("Crates"), QStringLiteral("crates"));
        pCrates->appendChild(QStringLiteral("Crate X"), QStringLiteral("c1"));
        TreeItem* pRekordbox =
                pRoot->appendChild(QStringLiteral("Rekordbox"), QStringLiteral("rekordbox"));
        TreeItem* pStick = pRekordbox->appendChild(QStringLiteral("STICK_A"),
                QVariant(QStringList{QStringLiteral("E:/"), kStickMarker}));
        TreeItem* pLists = pStick->appendChild(QStringLiteral("Lists"), QStringLiteral("p:1"));
        pLists->appendChild(QStringLiteral("Set 1"), QStringLiteral("p:2"));
        pLists->appendChild(QStringLiteral("Set 2"), QStringLiteral("p:3"));
        TreeItem* pHistory =
                pRoot->appendChild(QStringLiteral("History"), QStringLiteral("history"));
        pHistory->appendChild(QStringLiteral("2026-12-01"));
        return pRoot;
    }

    void addStick(const QString& label, const QString& root) {
        std::vector<std::unique_ptr<TreeItem>> rows;
        rows.push_back(std::make_unique<TreeItem>(
                label, QVariant(QStringList{root, kStickMarker})));
        const QModelIndex parent = find({"Rekordbox"});
        m_pModel->insertTreeItemRows(std::move(rows), m_pModel->rowCount(parent), parent);
    }

    void removeStick(const QString& label) {
        const QModelIndex stick = find({"Rekordbox", label});
        ASSERT_TRUE(stick.isValid());
        m_pModel->removeRows(stick.row(), 1, find({"Rekordbox"}));
    }

    std::unique_ptr<SidebarSections> m_pSections;
};

TEST_F(DrillInSidebarSectionsTest, SectionsAreTheLibraryThenOneSectionPerStick) {
    ASSERT_EQ(2, m_pSections->count());
    EXPECT_TRUE(m_pSections->isLibrary(0));
    EXPECT_EQ(QStringLiteral("Library"), m_pSections->label(0));
    EXPECT_FALSE(m_pSections->isLibrary(1));
    EXPECT_EQ(QStringLiteral("STICK_A"), m_pSections->label(1));
    EXPECT_EQ(QStringLiteral("E:/"), m_pSections->key(1));
    EXPECT_EQ(find({"Rekordbox", "STICK_A"}), m_pSections->rootIndex(1));
    EXPECT_EQ(-1, m_pSections->openSection());
}

TEST_F(DrillInSidebarSectionsTest, TheStickParentIsNeitherASectionNorBehindMore) {
    SidebarBreadcrumb* pLibrary = m_pSections->breadcrumb(0);
    ASSERT_NE(nullptr, pLibrary);
    EXPECT_EQ(QStringList({"Collection", "Playlists", "Queued", "History"}),
            labelsOf(pLibrary->levelRows()));
    ASSERT_TRUE(pLibrary->pushMore());
    EXPECT_EQ(QStringList({"Crates"}), labelsOf(pLibrary->levelRows()));
    EXPECT_EQ(-1, m_pSections->sectionOf(find({"Rekordbox"})));
}

TEST_F(DrillInSidebarSectionsTest, AStickRowInsertedAddsASectionAfterTheOthers) {
    QSignalSpy changed(m_pSections.get(), &SidebarSections::sectionsChanged);

    addStick(QStringLiteral("STICK_B"), QStringLiteral("F:/"));

    EXPECT_GE(changed.count(), 1);
    ASSERT_EQ(3, m_pSections->count());
    EXPECT_EQ(QStringLiteral("STICK_B"), m_pSections->label(2));
    EXPECT_EQ(QStringLiteral("F:/"), m_pSections->key(2));
}

TEST_F(DrillInSidebarSectionsTest, AStickRowRemovedRemovesItsSection) {
    addStick(QStringLiteral("STICK_B"), QStringLiteral("F:/"));
    ASSERT_EQ(3, m_pSections->count());
    QSignalSpy changed(m_pSections.get(), &SidebarSections::sectionsChanged);

    removeStick(QStringLiteral("STICK_A"));

    EXPECT_GE(changed.count(), 1);
    ASSERT_EQ(2, m_pSections->count());
    EXPECT_EQ(QStringLiteral("STICK_B"), m_pSections->label(1));
}

TEST_F(DrillInSidebarSectionsTest, RemovingTheOpenStickGoesBackToTheOverview) {
    m_pSections->open(1);
    ASSERT_EQ(1, m_pSections->openSection());
    QSignalSpy opened(m_pSections.get(), &SidebarSections::openSectionChanged);

    removeStick(QStringLiteral("STICK_A"));

    EXPECT_EQ(-1, m_pSections->openSection());
    EXPECT_GE(opened.count(), 1);
}

TEST_F(DrillInSidebarSectionsTest, RemovingAnotherStickKeepsTheOpenSection) {
    addStick(QStringLiteral("STICK_B"), QStringLiteral("F:/"));
    m_pSections->open(2);

    removeStick(QStringLiteral("STICK_A"));

    ASSERT_EQ(1, m_pSections->openSection());
    EXPECT_EQ(QStringLiteral("STICK_B"), m_pSections->label(1));
}

TEST_F(DrillInSidebarSectionsTest, TheHeaderIsTheFirstBreadcrumbStepOfAStick) {
    m_pSections->open(1);
    SidebarBreadcrumb* pStick = m_pSections->breadcrumb(1);
    ASSERT_NE(nullptr, pStick);
    EXPECT_EQ(QStringList({"STICK_A"}), pStick->labels());
    EXPECT_EQ(QStringList({"Lists"}), labelsOf(pStick->levelRows()));

    ASSERT_TRUE(pStick->push(find({"Rekordbox", "STICK_A", "Lists"})));
    EXPECT_EQ(QStringList({"STICK_A", "Lists"}), pStick->labels());
    EXPECT_EQ(QStringList({"Set 1", "Set 2"}), labelsOf(pStick->levelRows()));

    // A click on the header of the open section = breadcrumb step 0.
    m_pSections->activateHeader(1);
    EXPECT_EQ(1, m_pSections->openSection());
    EXPECT_EQ(0, pStick->depth());
}

TEST_F(DrillInSidebarSectionsTest, AHeaderOfAShrunkSectionOpensIt) {
    m_pSections->open(0);
    ASSERT_EQ(0, m_pSections->openSection());

    m_pSections->activateHeader(1);

    EXPECT_EQ(1, m_pSections->openSection());
}

TEST_F(DrillInSidebarSectionsTest, ALabelChangeOfAStickRowChangesItsHeader) {
    QSignalSpy changed(m_pSections.get(), &SidebarSections::sectionsChanged);

    m_pModel->setData(find({"Rekordbox", "STICK_A"}), QStringLiteral("DJ BAG"), Qt::DisplayRole);

    EXPECT_GE(changed.count(), 1);
    EXPECT_EQ(QStringLiteral("DJ BAG"), m_pSections->label(1));
}

TEST_F(DrillInSidebarSectionsTest, AnOpenStickSectionSurvivesAModelReset) {
    m_pSections->open(1);
    ASSERT_NE(nullptr, m_pSections->breadcrumb(1));
    ASSERT_TRUE(m_pSections->breadcrumb(1)->push(find({"Rekordbox", "STICK_A", "Lists"})));

    m_pModel->setRootItem(buildSticksTree(true));

    ASSERT_EQ(2, m_pSections->count());
    EXPECT_EQ(1, m_pSections->openSection());
    EXPECT_EQ(find({"Rekordbox", "STICK_A"}), m_pSections->rootIndex(1));
    ASSERT_NE(nullptr, m_pSections->breadcrumb(1));
    EXPECT_EQ(QStringList({"STICK_A", "Lists"}), m_pSections->breadcrumb(1)->labels());
    EXPECT_EQ(find({"Rekordbox", "STICK_A", "Lists"}), m_pSections->breadcrumb(1)->levelParent());
}

TEST_F(DrillInSidebarSectionsTest, SelectingAnItemOpensItsSectionAndLevel) {
    QSignalSpy selected(m_pSections.get(), &SidebarSections::selectionChanged);

    ASSERT_TRUE(m_pSections->selectIndex(find({"Rekordbox", "STICK_A", "Lists", "Set 2"})));

    EXPECT_GE(selected.count(), 1);
    EXPECT_EQ(1, m_pSections->openSection());
    ASSERT_NE(nullptr, m_pSections->breadcrumb(1));
    EXPECT_EQ(QStringList({"STICK_A", "Lists"}), m_pSections->breadcrumb(1)->labels());
    EXPECT_EQ(find({"Rekordbox", "STICK_A", "Lists", "Set 2"}), m_pSections->selectedIndex());
    EXPECT_EQ(1, m_pSections->selectedRow());
}

TEST_F(DrillInSidebarSectionsTest, ALibraryItemSelectedFromCodeIsSelectedInItsLevel) {
    // A feature selects a new playlist (featureSelect -> selectIndex).
    ASSERT_TRUE(m_pSections->selectIndex(find({"Playlists", "Warmup"})));

    EXPECT_EQ(0, m_pSections->openSection());
    EXPECT_EQ(QStringList({"Library", "Playlists"}), m_pSections->breadcrumb(0)->labels());
    EXPECT_EQ(1, m_pSections->selectedRow());
}

TEST_F(DrillInSidebarSectionsTest, TheSelectionIsFoundAgainAfterAModelReset) {
    ASSERT_TRUE(m_pSections->selectIndex(find({"Playlists", "Warmup"})));
    ASSERT_EQ(1, m_pSections->selectedRow());

    m_pModel->setRootItem(buildSticksTree(true));

    EXPECT_EQ(0, m_pSections->openSection());
    EXPECT_EQ(find({"Playlists", "Warmup"}), m_pSections->selectedIndex());
    EXPECT_EQ(0, m_pSections->selectedRow());
}

TEST_F(DrillInSidebarSectionsTest, AnItemOfNoSectionIsNotSelected) {
    EXPECT_FALSE(m_pSections->selectIndex(find({"Rekordbox"})));
    EXPECT_EQ(-1, m_pSections->openSection());
    EXPECT_FALSE(m_pSections->selectedIndex().isValid());
}

// AI-generated (Claude Code). Start of AI-generated text.
// The knob cursor: the order the browse knob moves through, press, BACK and
// the highlight time (the clock is a test variable).
class DrillInSidebarKnobTest : public DrillInSidebarSectionsTest {
  protected:
    void SetUp() override {
        DrillInSidebarSectionsTest::SetUp();
        m_pKnob = std::make_unique<SidebarKnob>(m_pSections.get(), [this]() {
            return m_now;
        });
        m_pKnob->setActivateHook([this](const QModelIndex& index) {
            m_activated.append(QPersistentModelIndex(index));
        });
    }

    static QStringList knobLabels(const QList<SidebarKnobItem>& items) {
        QStringList labels;
        for (const auto& item : items) {
            labels.append(item.label);
        }
        return labels;
    }

    QStringList orderLabels() const {
        return knobLabels(m_pKnob->order());
    }

    // Moves the cursor to the first item of the order with `label`.
    void moveTo(const QString& label) {
        const int target = orderLabels().indexOf(label);
        ASSERT_GE(target, 0) << label.toStdString();
        m_pKnob->move(target - m_pKnob->position());
        ASSERT_EQ(label, m_pKnob->cursor().label);
    }

    qint64 m_now = 1000;
    std::unique_ptr<SidebarKnob> m_pKnob;
    QList<QPersistentModelIndex> m_activated;
};

TEST_F(DrillInSidebarKnobTest, OverviewOrderIsTheLibraryHeaderItsFirstLevelThenEachStickHeader) {
    ASSERT_EQ(-1, m_pSections->openSection());
    const QList<SidebarKnobItem> order = m_pKnob->order();

    EXPECT_EQ(QStringList({"Library", "Collection", "Playlists", "Queued", "History",
                      "More", "STICK_A"}),
            knobLabels(order));
    ASSERT_EQ(7, order.size());
    EXPECT_EQ(SidebarKnobItem::Kind::SectionHeader, order[0].kind);
    EXPECT_EQ(0, order[0].section);
    EXPECT_EQ(SidebarKnobItem::Kind::Row, order[1].kind);
    EXPECT_EQ(find({"Collection"}), QModelIndex(order[1].source));
    EXPECT_EQ(SidebarKnobItem::Kind::MoreRow, order[5].kind);
    EXPECT_EQ(SidebarKnobItem::Kind::SectionHeader, order[6].kind);
    EXPECT_EQ(1, order[6].section);
    EXPECT_EQ(find({"Rekordbox", "STICK_A"}), QModelIndex(order[6].source));
}

TEST_F(DrillInSidebarKnobTest, TopSelectionsAndPinsComeBeforeTheLibraryHeader) {
    m_pKnob->setTopSelections({QStringLiteral("Library"), QStringLiteral("Categories")});
    m_pKnob->setPins({QStringLiteral("Warmup")});
    const QList<SidebarKnobItem> order = m_pKnob->order();

    ASSERT_GE(order.size(), 4);
    EXPECT_EQ(QStringList({"Library", "Categories", "Warmup", "Library"}),
            knobLabels(order.mid(0, 4)));
    EXPECT_EQ(SidebarKnobItem::Kind::TopSelection, order[0].kind);
    EXPECT_EQ(SidebarKnobItem::Kind::TopSelection, order[1].kind);
    EXPECT_EQ(1, order[1].row);
    EXPECT_EQ(SidebarKnobItem::Kind::Pin, order[2].kind);
    EXPECT_EQ(SidebarKnobItem::Kind::SectionHeader, order[3].kind);
}

TEST_F(DrillInSidebarKnobTest, AnOpenStickShowsItsLevelAndEveryOtherSectionOnlyItsHeader) {
    addStick(QStringLiteral("STICK_B"), QStringLiteral("F:/"));
    m_pSections->open(1);
    ASSERT_TRUE(m_pSections->breadcrumb(1)->push(find({"Rekordbox", "STICK_A", "Lists"})));

    EXPECT_EQ(QStringList({"Library", "STICK_A", "Set 1", "Set 2", "STICK_B"}), orderLabels());
}

TEST_F(DrillInSidebarKnobTest, TheCursorStartsOnTheLibraryHeader) {
    EXPECT_EQ(0, m_pKnob->position());
    EXPECT_EQ(SidebarKnobItem::Kind::SectionHeader, m_pKnob->cursor().kind);
    EXPECT_EQ(QStringLiteral("Library"), m_pKnob->cursor().label);
}

TEST_F(DrillInSidebarKnobTest, ATurnStopsAtTheFirstAndTheLastItem) {
    EXPECT_EQ(0, m_pKnob->move(-3));
    EXPECT_EQ(6, m_pKnob->move(100));
    EXPECT_EQ(QStringLiteral("STICK_A"), m_pKnob->cursor().label);
    EXPECT_EQ(6, m_pKnob->move(1));
    EXPECT_EQ(5, m_pKnob->move(-1));
}

TEST_F(DrillInSidebarKnobTest, ATurnCrossesFromTheLibraryLevelIntoTheStickHeaders) {
    moveTo(QStringLiteral("History"));
    m_pKnob->move(1);
    EXPECT_EQ(SidebarKnobItem::Kind::MoreRow, m_pKnob->cursor().kind);
    m_pKnob->move(1);
    EXPECT_EQ(SidebarKnobItem::Kind::SectionHeader, m_pKnob->cursor().kind);
    EXPECT_EQ(QStringLiteral("STICK_A"), m_pKnob->cursor().label);
}

TEST_F(DrillInSidebarKnobTest, PressOnAStickHeaderOpensItAndPutsTheCursorOnItsFirstRow) {
    moveTo(QStringLiteral("STICK_A"));

    const SidebarKnobItem pressed = m_pKnob->press();

    EXPECT_EQ(SidebarKnobItem::Kind::SectionHeader, pressed.kind);
    EXPECT_EQ(1, m_pSections->openSection());
    EXPECT_EQ(QStringLiteral("Lists"), m_pKnob->cursor().label);
    EXPECT_EQ(SidebarKnobItem::Kind::Row, m_pKnob->cursor().kind);
    ASSERT_EQ(1, m_activated.size());
    EXPECT_EQ(find({"Rekordbox", "STICK_A"}), QModelIndex(m_activated[0]));
}

TEST_F(DrillInSidebarKnobTest, PressOnAFolderGoesOneLevelIn) {
    moveTo(QStringLiteral("Playlists"));

    const SidebarKnobItem pressed = m_pKnob->press();

    EXPECT_EQ(QStringLiteral("Playlists"), pressed.label);
    EXPECT_EQ(0, m_pSections->openSection());
    EXPECT_EQ(QStringList({"Library", "Playlists"}), m_pSections->breadcrumb(0)->labels());
    EXPECT_EQ(QStringLiteral("Folder A"), m_pKnob->cursor().label);
    ASSERT_EQ(1, m_activated.size());
    EXPECT_EQ(find({"Playlists"}), QModelIndex(m_activated[0]));
    EXPECT_EQ(QStringList({"Library", "Folder A", "Warmup", "STICK_A"}), orderLabels());
}

TEST_F(DrillInSidebarKnobTest, PressOnAListKeepsTheLevelAndTheCursor) {
    moveTo(QStringLiteral("Playlists"));
    m_pKnob->press();
    moveTo(QStringLiteral("Warmup"));
    m_activated.clear();

    const SidebarKnobItem pressed = m_pKnob->press();

    EXPECT_EQ(SidebarKnobItem::Kind::Row, pressed.kind);
    EXPECT_EQ(find({"Playlists", "Warmup"}), QModelIndex(pressed.source));
    EXPECT_EQ(1, m_pSections->breadcrumb(0)->depth());
    EXPECT_EQ(QStringLiteral("Warmup"), m_pKnob->cursor().label);
    ASSERT_EQ(1, m_activated.size());
    EXPECT_EQ(find({"Playlists", "Warmup"}), QModelIndex(m_activated[0]));
}

TEST_F(DrillInSidebarKnobTest, PressOnMoreOpensTheMoreLevel) {
    moveTo(QStringLiteral("More"));

    m_pKnob->press();

    EXPECT_TRUE(m_pSections->breadcrumb(0)->isInMore());
    EXPECT_EQ(QStringLiteral("Crates"), m_pKnob->cursor().label);
}

TEST_F(DrillInSidebarKnobTest, BackGoesUpOneStepWithTheCursorOnTheFolderItCameFrom) {
    moveTo(QStringLiteral("Playlists"));
    m_pKnob->press();
    m_pKnob->press(); // Folder A
    ASSERT_EQ(QStringList({"Library", "Playlists", "Folder A"}),
            m_pSections->breadcrumb(0)->labels());

    EXPECT_TRUE(m_pKnob->back());

    EXPECT_EQ(QStringList({"Library", "Playlists"}), m_pSections->breadcrumb(0)->labels());
    EXPECT_EQ(QStringLiteral("Folder A"), m_pKnob->cursor().label);
}

TEST_F(DrillInSidebarKnobTest, BackFromTheMoreLevelPutsTheCursorOnTheMoreLine) {
    moveTo(QStringLiteral("More"));
    m_pKnob->press();

    EXPECT_TRUE(m_pKnob->back());

    EXPECT_FALSE(m_pSections->breadcrumb(0)->isInMore());
    EXPECT_EQ(SidebarKnobItem::Kind::MoreRow, m_pKnob->cursor().kind);
}

TEST_F(DrillInSidebarKnobTest, BackAtTheRootOfAStickGoesToTheOverviewOnItsHeader) {
    moveTo(QStringLiteral("STICK_A"));
    m_pKnob->press();
    ASSERT_EQ(1, m_pSections->openSection());

    EXPECT_TRUE(m_pKnob->back());

    EXPECT_EQ(-1, m_pSections->openSection());
    EXPECT_EQ(SidebarKnobItem::Kind::SectionHeader, m_pKnob->cursor().kind);
    EXPECT_EQ(QStringLiteral("STICK_A"), m_pKnob->cursor().label);
}

TEST_F(DrillInSidebarKnobTest, BackAtTheRootOfTheOpenLibraryGoesToTheOverview) {
    m_pSections->open(0);

    EXPECT_TRUE(m_pKnob->back());

    EXPECT_EQ(-1, m_pSections->openSection());
    EXPECT_EQ(QStringLiteral("Library"), m_pKnob->cursor().label);
}

TEST_F(DrillInSidebarKnobTest, BackInTheOverviewDoesNothing) {
    moveTo(QStringLiteral("Queued"));
    const QStringList before = orderLabels();

    EXPECT_FALSE(m_pKnob->back());

    EXPECT_EQ(before, orderLabels());
    EXPECT_EQ(QStringLiteral("Queued"), m_pKnob->cursor().label);
}

TEST_F(DrillInSidebarKnobTest, TheHighlightHidesTenSecondsAfterTheLastKnobAction) {
    EXPECT_FALSE(m_pKnob->isHighlightVisible());
    EXPECT_FALSE(m_pKnob->highlighted().isValid());

    m_pKnob->move(1);
    EXPECT_TRUE(m_pKnob->isHighlightVisible());
    EXPECT_EQ(QStringLiteral("Collection"), m_pKnob->highlighted().label);
    EXPECT_EQ(SidebarKnob::kHighlightMs, m_pKnob->msUntilHide());

    m_now += SidebarKnob::kHighlightMs - 1;
    EXPECT_TRUE(m_pKnob->isHighlightVisible());
    m_pKnob->move(1); // a new turn starts the time again
    m_now += SidebarKnob::kHighlightMs - 1;
    EXPECT_TRUE(m_pKnob->isHighlightVisible());
    EXPECT_EQ(1, m_pKnob->msUntilHide());

    m_now += 1;
    EXPECT_FALSE(m_pKnob->isHighlightVisible());
    EXPECT_FALSE(m_pKnob->highlighted().isValid());
    EXPECT_EQ(0, m_pKnob->msUntilHide());
    // The cursor stays where it was; the next turn goes on from there.
    EXPECT_EQ(QStringLiteral("Playlists"), m_pKnob->cursor().label);
    m_pKnob->move(1);
    EXPECT_EQ(QStringLiteral("Queued"), m_pKnob->highlighted().label);
}

TEST_F(DrillInSidebarKnobTest, AMouseClickHidesTheHighlightAndTheNextTurnStartsThere) {
    m_pKnob->move(1);
    ASSERT_TRUE(m_pKnob->isHighlightVisible());

    m_pKnob->syncToMouse(find({"History"}));

    EXPECT_FALSE(m_pKnob->isHighlightVisible());
    EXPECT_EQ(QStringLiteral("History"), m_pKnob->cursor().label);
    m_pKnob->move(1);
    EXPECT_EQ(SidebarKnobItem::Kind::MoreRow, m_pKnob->highlighted().kind);
}

// AI-generated (Claude Code). Start of AI-generated text.
// The track list takes the focus: the highlight hides at once; the cursor
// stays and the next turn goes on from there.
TEST_F(DrillInSidebarKnobTest, TheHighlightHidesWhenTheTrackListTakesTheFocus) {
    m_pKnob->move(2);
    ASSERT_TRUE(m_pKnob->isHighlightVisible());
    const SidebarKnobItem before = m_pKnob->cursor();
    QSignalSpy changed(m_pKnob.get(), &SidebarKnob::changed);

    m_pKnob->hideHighlight();

    EXPECT_FALSE(m_pKnob->isHighlightVisible());
    EXPECT_FALSE(m_pKnob->highlighted().isValid());
    EXPECT_EQ(0, m_pKnob->msUntilHide());
    EXPECT_EQ(1, changed.count());
    EXPECT_EQ(before.label, m_pKnob->cursor().label);
    // Hidden already: no change.
    m_pKnob->hideHighlight();
    EXPECT_EQ(1, changed.count());
    m_pKnob->move(1);
    EXPECT_TRUE(m_pKnob->isHighlightVisible());
}
// End of AI-generated text.

TEST_F(DrillInSidebarKnobTest, BackFromTheTracksPutsTheCursorOnTheOpenList) {
    ASSERT_TRUE(m_pSections->selectIndex(find({"Rekordbox", "STICK_A", "Lists", "Set 2"})));

    m_pKnob->enterFromTracks();

    EXPECT_TRUE(m_pKnob->isHighlightVisible());
    EXPECT_EQ(SidebarKnobItem::Kind::Row, m_pKnob->cursor().kind);
    EXPECT_EQ(1, m_pKnob->cursor().section);
    EXPECT_EQ(QStringLiteral("Set 2"), m_pKnob->cursor().label);
}

TEST_F(DrillInSidebarKnobTest, TheCursorStaysOnItsItemWhenTheTreeIsRebuilt) {
    moveTo(QStringLiteral("Playlists"));
    m_pKnob->press();
    moveTo(QStringLiteral("Warmup"));
    ASSERT_EQ(QStringList({"Library", "Folder A", "Warmup", "STICK_A"}), orderLabels());

    m_pModel->setRootItem(buildSticksTree(true)); // Warmup first now

    EXPECT_EQ(QStringList({"Library", "Warmup", "Folder A", "STICK_A"}), orderLabels());
    EXPECT_EQ(QStringLiteral("Warmup"), m_pKnob->cursor().label);
    EXPECT_EQ(1, m_pKnob->position());
}

TEST_F(DrillInSidebarKnobTest, TheCursorGoesToTheLibraryHeaderWhenItsStickIsRemoved) {
    moveTo(QStringLiteral("STICK_A"));
    m_pKnob->press();
    m_pKnob->press(); // Lists
    moveTo(QStringLiteral("Set 2"));

    removeStick(QStringLiteral("STICK_A"));

    EXPECT_EQ(-1, m_pSections->openSection());
    EXPECT_EQ(SidebarKnobItem::Kind::SectionHeader, m_pKnob->cursor().kind);
    EXPECT_EQ(QStringLiteral("Library"), m_pKnob->cursor().label);
}

TEST_F(DrillInSidebarKnobTest, ATurnEmitsChanged) {
    QSignalSpy changed(m_pKnob.get(), &SidebarKnob::changed);

    m_pKnob->move(1);

    EXPECT_GE(changed.count(), 1);
}

TEST_F(DrillInSidebarKnobTest, TheLevelModelMarksExactlyTheKnobRow) {
    auto pCrumb = libraryBreadcrumb();
    SidebarLevelModel level(m_pModel.get());
    level.showLevel(*pCrumb);
    ASSERT_GE(level.rowCount(), 3);
    const auto knobRows = [&level]() {
        QList<int> rows;
        for (int row = 0; row < level.rowCount(); ++row) {
            if (level.index(row, 0).data(SidebarLevelModel::IsKnobRole).toBool()) {
                rows.append(row);
            }
        }
        return rows;
    };
    QSignalSpy dataChanged(&level, &QAbstractItemModel::dataChanged);

    level.setKnobRow(2);
    EXPECT_EQ(QList<int>({2}), knobRows());
    EXPECT_EQ(2, level.knobRow());
    EXPECT_GE(dataChanged.count(), 1);

    level.setKnobRow(-1);
    EXPECT_EQ(QList<int>(), knobRows());
}

// End of AI-generated text.

TEST_F(DrillInSidebarTest, AnItemRootedBreadcrumbFindsItsRootAgainAfterTheTreeIsRebuilt) {
    SidebarBreadcrumb crumb(m_pModel.get(), QStringLiteral("STICK"), testKey);
    crumb.setRootIndex(find({"Playlists", "Folder A"}));
    ASSERT_TRUE(crumb.push(find({"Playlists", "Folder A", "Folder Deep"})));

    m_pModel->setRootItem(buildTree(true));

    EXPECT_EQ(QStringList({"STICK", "Folder Deep"}), crumb.labels());
    EXPECT_EQ(find({"Playlists", "Folder A2", "Folder Deep"}), crumb.levelParent());
    EXPECT_EQ(QStringList({"Deep 1"}), labelsOf(crumb.levelRows()));
}

TEST(DrillInSidebarKeyTest, AStickRowKeyIsItsRootAndTextDataIsTheKey) {
    EXPECT_EQ(QStringLiteral("E:/"),
            SidebarPath::keyFromItemData(
                    QVariant(QStringList{QStringLiteral("E:/"), kStickMarker})));
    EXPECT_EQ(QStringLiteral("E:/"),
            SidebarPath::keyFromItemData(QVariant(QVariantList{
                    QStringLiteral("E:/"), kStickMarker})));
    EXPECT_EQ(QStringLiteral("node:4"),
            SidebarPath::keyFromItemData(QVariant(QStringLiteral("node:4"))));
    EXPECT_EQ(QStringLiteral("12"), SidebarPath::keyFromItemData(QVariant(12)));
    EXPECT_TRUE(SidebarPath::keyFromItemData(QVariant()).isEmpty());
}

// ---------------------------------------------------------------------------
// Stick label (volume name, else drive letter)

TEST(DrillInSidebarStickLabelTest, TheVolumeNameIsTheLabel) {
    EXPECT_EQ(QStringLiteral("DJ BAG"),
            mixxx::rekordbox::stickLabel(QStringLiteral("E:/"), QStringLiteral("DJ BAG")));
    EXPECT_EQ(QStringLiteral("DJ BAG"),
            mixxx::rekordbox::stickLabel(QStringLiteral("E:/"), QStringLiteral(" DJ BAG ")));
}

TEST(DrillInSidebarStickLabelTest, NoVolumeNameGivesTheDriveLetter) {
    EXPECT_EQ(QStringLiteral("E:"),
            mixxx::rekordbox::stickLabel(QStringLiteral("E:/"), QString()));
    EXPECT_EQ(QStringLiteral("E:"),
            mixxx::rekordbox::stickLabel(QStringLiteral("E:/"), QStringLiteral("  ")));
}

TEST(DrillInSidebarStickLabelTest, NoVolumeNameGivesTheFolderNameOfAFolderRoot) {
    EXPECT_EQ(QStringLiteral("STICK1"),
            mixxx::rekordbox::stickLabel(QStringLiteral("/media/dj/STICK1"), QString()));
}
// End of AI-generated text.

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


// AI-generated (Claude Code). Start of AI-generated text.
TEST(DrillInSidebarStyleTest, TheSlideTakes150MsOrNothing) {
    using namespace mixxx::library;
    EXPECT_EQ(150, sidebarSlideDurationMs(true));
    EXPECT_EQ(0, sidebarSlideDurationMs(false));
    EXPECT_EQ(QStringLiteral("[Library]"), kSidebarSlideConfigKey.group);
    EXPECT_EQ(QStringLiteral("sidebar_slide"), kSidebarSlideConfigKey.item);
}

// The LateNight style sheets must parse: Qt drops a whole style sheet that
// does not parse, and the skin then shows white, unstyled widgets.
QStringList s_styleWarnings;
QtMessageHandler s_previousHandler = nullptr;

void collectStyleWarnings(QtMsgType type, const QMessageLogContext& context, const QString& text) {
    if (text.contains(QStringLiteral("Could not parse"))) {
        s_styleWarnings.append(text);
    }
    if (s_previousHandler) {
        s_previousHandler(type, context, text);
    }
}

class DrillInSidebarSkinTest : public MixxxTest,
                               public ::testing::WithParamInterface<const char*> {};

TEST_P(DrillInSidebarSkinTest, LateNightStyleSheetParses) {
    const QString path = config()->getResourcePath() + QStringLiteral("skins/") +
            QString::fromUtf8(GetParam());
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::ReadOnly | QIODevice::Text)) << path.toStdString();
    const QString styleSheet = QString::fromUtf8(file.readAll());

    s_styleWarnings.clear();
    s_previousHandler = qInstallMessageHandler(collectStyleWarnings);
    {
        QWidget widget;
        widget.setObjectName(QStringLiteral("DrillSidebar"));
        auto* pList = new QListView(&widget);
        pList->setObjectName(QStringLiteral("SidebarLevelList"));
        widget.setStyleSheet(styleSheet);
        widget.ensurePolished();
        pList->ensurePolished();
    }
    qInstallMessageHandler(s_previousHandler);
    s_previousHandler = nullptr;

    EXPECT_TRUE(s_styleWarnings.isEmpty()) << s_styleWarnings.join('\n').toStdString();
}

// The live check of slice 1 showed a white, unstyled skin: the log said
// "Could not parse stylesheet of object WWidgetGroup Mixxx". The app was
// started with --resource-path in Windows form (backslashes), and the skin
// puts that path into every url(skins:...) of the style sheet.
QStringList parseWarningsOf(const QString& styleSheet) {
    s_styleWarnings.clear();
    s_previousHandler = qInstallMessageHandler(collectStyleWarnings);
    {
        QWidget widget;
        auto* pList = new QListView(&widget);
        pList->setObjectName(QStringLiteral("SidebarLevelList"));
        widget.setStyleSheet(styleSheet);
        widget.ensurePolished();
        pList->ensurePolished();
    }
    qInstallMessageHandler(s_previousHandler);
    s_previousHandler = nullptr;
    return s_styleWarnings;
}

const QString kUrlStyle = QStringLiteral(
        "#SidebarLevelList { image: url(skins:LateNight/palemoon/icon.svg); }\n"
        "#SidebarLevelList::item { image: url(skin:/icon.svg); }\n");

TEST(DrillInSidebarSkinUrlTest, AStyleUrlWithBackslashesDoesNotParse) {
    // Shows the cause: the raw replacement with a Windows path.
    QString style = kUrlStyle;
    style.replace(QStringLiteral("url(skins:"),
            QStringLiteral("url(Z:\\Development\\ips-ux\\tools\\mix_two_e\\res\\/skins/"));
    EXPECT_FALSE(parseWarningsOf(style).isEmpty());
}

#if defined(Q_OS_WIN)
TEST(DrillInSidebarSkinUrlTest, AbsoluteStyleUrlsUseForwardSlashesAndParse) {
    const QString style = LegacySkinParser::absoluteStyleUrls(kUrlStyle,
            QStringLiteral("Z:\\Development\\ips-ux\\tools\\mix_two_e\\res\\/"),
            QStringLiteral("Z:\\Development\\ips-ux\\tools\\mix_two_e\\res\\skins\\LateNight"));
    EXPECT_TRUE(style.contains(QStringLiteral(
            "url(Z:/Development/ips-ux/tools/mix_two_e/res/skins/LateNight/palemoon/icon.svg)")))
            << style.toStdString();
    EXPECT_FALSE(style.contains(QLatin1Char('\\'))) << style.toStdString();
    EXPECT_TRUE(parseWarningsOf(style).isEmpty());
}
#endif

INSTANTIATE_TEST_SUITE_P(LateNight,
        DrillInSidebarSkinTest,
        ::testing::Values("LateNight/style.qss",
                "LateNight/style_palemoon.qss",
                "LateNight/style_classic.qss",
                "default-menu-styles-windows.qss"));
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// ---------------------------------------------------------------------------
// Jump box (slice 4): a plain search of list names at any depth, the Library
// section first, then each read stick; a result opens its level.

class DrillInSidebarJumpTest : public DrillInSidebarSectionsTest {
  protected:
    static SidebarSearchOptions searchOptions() {
        SidebarSearchOptions options;
        options.libraryLabel = QStringLiteral("Library");
        options.stickParentKey = QStringLiteral("rekordbox");
        options.skipKeys = {QStringLiteral("computer")};
        options.keyFunction = sectionsKey;
        return options;
    }

    QList<SidebarSearchResult> search(const QString& text) const {
        return findLists(*m_pModel, text, searchOptions());
    }

    static QStringList resultLabels(const QList<SidebarSearchResult>& results) {
        QStringList labels;
        for (const auto& result : results) {
            labels.append(result.label);
        }
        return labels;
    }
};

TEST_F(DrillInSidebarJumpTest, AListAtDepthThreeIsFoundWithItsPath) {
    const QList<SidebarSearchResult> results = search(QStringLiteral("house"));

    ASSERT_EQ(1, results.size());
    EXPECT_EQ(QStringLiteral("House"), results[0].label);
    EXPECT_EQ(QStringLiteral("Library > Playlists > Folder A"), results[0].pathText);
    EXPECT_EQ(QStringLiteral("Library"), results[0].sectionLabel);
    EXPECT_TRUE(results[0].sectionKey.isEmpty());
    EXPECT_EQ(find({"Playlists", "Folder A", "House"}), QModelIndex(results[0].index));
    EXPECT_FALSE(results[0].hasChildren);
}

TEST_F(DrillInSidebarJumpTest, TheSearchIgnoresCaseAndFindsStickListsWithTheStickName) {
    const QList<SidebarSearchResult> results = search(QStringLiteral("SET"));

    ASSERT_EQ(QStringList({"Set 1", "Set 2"}), resultLabels(results));
    EXPECT_EQ(QStringLiteral("STICK_A > Lists"), results[0].pathText);
    EXPECT_EQ(QStringLiteral("STICK_A"), results[0].sectionLabel);
    EXPECT_EQ(QStringLiteral("E:/"), results[0].sectionKey);
    EXPECT_EQ(find({"Rekordbox", "STICK_A", "Lists", "Set 2"}), QModelIndex(results[1].index));
}

TEST_F(DrillInSidebarJumpTest, EmptyTextOrSpacesFindNothing) {
    EXPECT_TRUE(search(QString()).isEmpty());
    EXPECT_TRUE(search(QStringLiteral("   ")).isEmpty());
    EXPECT_TRUE(search(QStringLiteral("zzz")).isEmpty());
    // Spaces around a name are not part of the search.
    EXPECT_EQ(QStringList({"House"}), resultLabels(search(QStringLiteral("  house "))));
}

TEST_F(DrillInSidebarJumpTest, FeatureRootsAndStickRowsAreNotResults) {
    // "Playlists" and "STICK_A" hold an "a" too, but they are not lists.
    EXPECT_EQ(QStringList({"Folder A", "Warmup", "Crate X"}),
            resultLabels(search(QStringLiteral("a"))));
}

TEST_F(DrillInSidebarJumpTest, LibraryResultsComeFirstDepthFirstThenEachStick) {
    addStick(QStringLiteral("STICK_B"), QStringLiteral("F:/"));
    appendRow(find({"Rekordbox", "STICK_B"}), QStringLiteral("Encore"), QStringLiteral("q:1"));

    const QList<SidebarSearchResult> results = search(QStringLiteral("e"));

    ASSERT_EQ(QStringList({"Folder A", "House", "Crate X", "Set 1", "Set 2", "Encore"}),
            resultLabels(results));
    EXPECT_EQ(QStringLiteral("Library > Crates"), results[2].pathText);
    EXPECT_EQ(QStringLiteral("STICK_B"), results[5].pathText);
    EXPECT_TRUE(results[0].hasChildren);
}

TEST_F(DrillInSidebarJumpTest, AStickThatIsNotReadAddsNothing) {
    addStick(QStringLiteral("STICK_B"), QStringLiteral("F:/"));

    EXPECT_EQ(QStringList({"Set 1", "Set 2"}), resultLabels(search(QStringLiteral("set"))));
}

TEST_F(DrillInSidebarJumpTest, TheComputerFeatureIsNotSearched) {
    appendRow(QModelIndex(), QStringLiteral("Computer"), QStringLiteral("computer"));
    appendRow(find({"Computer"}), QStringLiteral("House Music Folder"), QStringLiteral("dir:1"));

    EXPECT_EQ(QStringList({"House"}), resultLabels(search(QStringLiteral("house"))));
}

TEST_F(DrillInSidebarJumpTest, TheResultsStopAtTheLimit) {
    SidebarSearchOptions options = searchOptions();
    options.maxResults = 2;

    EXPECT_EQ(QStringList({"Folder A", "House"}),
            resultLabels(findLists(*m_pModel, QStringLiteral("e"), options)));
}

TEST_F(DrillInSidebarJumpTest, TheJumpModelShowsResultsWhileTheBoxHasText) {
    SidebarJumpModel jump(m_pModel.get(), searchOptions());
    QSignalSpy active(&jump, &SidebarJumpModel::activeChanged);
    ASSERT_FALSE(jump.isActive());

    jump.setText(QStringLiteral("set"));

    EXPECT_TRUE(jump.isActive());
    ASSERT_EQ(1, active.count());
    EXPECT_TRUE(active[0][0].toBool());
    ASSERT_EQ(2, jump.rowCount());
    EXPECT_EQ(QStringLiteral("Set 1"), jump.index(0, 0).data(Qt::DisplayRole).toString());
    EXPECT_EQ(QStringLiteral("STICK_A > Lists"),
            jump.index(0, 0).data(SidebarJumpModel::PathTextRole).toString());
    EXPECT_EQ(QStringLiteral("STICK_A"),
            jump.index(1, 0).data(SidebarJumpModel::SectionLabelRole).toString());
    EXPECT_EQ(find({"Rekordbox", "STICK_A", "Lists", "Set 2"}), jump.sourceIndex(1));

    jump.setText(QString());

    EXPECT_FALSE(jump.isActive());
    EXPECT_EQ(0, jump.rowCount());
    EXPECT_EQ(2, active.count());
}

TEST_F(DrillInSidebarJumpTest, TheJumpModelSearchesAgainWhenTheTreeChanges) {
    SidebarJumpModel jump(m_pModel.get(), searchOptions());
    jump.setText(QStringLiteral("set"));
    ASSERT_EQ(2, jump.rowCount());

    appendRow(find({"Rekordbox", "STICK_A", "Lists"}), QStringLiteral("Set 3"), QStringLiteral("p:4"));
    EXPECT_EQ(3, jump.rowCount());

    m_pModel->setData(find({"Rekordbox", "STICK_A", "Lists", "Set 1"}),
            QStringLiteral("Opening"),
            Qt::DisplayRole);
    EXPECT_EQ(2, jump.rowCount());

    m_pModel->setRootItem(buildSticksTree(true));
    ASSERT_EQ(2, jump.rowCount());
    EXPECT_EQ(find({"Rekordbox", "STICK_A", "Lists", "Set 1"}), jump.sourceIndex(0));
}

TEST_F(DrillInSidebarJumpTest, OpeningAListResultOpensItsLevelAndSelectsIt) {
    ASSERT_TRUE(m_pSections->openItem(find({"Playlists", "Folder A", "House"})));

    EXPECT_EQ(0, m_pSections->openSection());
    EXPECT_EQ(QStringList({"Library", "Playlists", "Folder A"}),
            m_pSections->breadcrumb(0)->labels());
    EXPECT_EQ(find({"Playlists", "Folder A", "House"}), m_pSections->selectedIndex());
    EXPECT_EQ(0, m_pSections->selectedRow());

    EXPECT_FALSE(m_pSections->openItem(find({"Rekordbox"})));
}

TEST_F(DrillInSidebarJumpTest, OpeningAFolderResultGoesIntoIt) {
    ASSERT_TRUE(m_pSections->openItem(find({"Playlists", "Folder A"})));

    EXPECT_EQ(0, m_pSections->openSection());
    EXPECT_EQ(QStringList({"Library", "Playlists", "Folder A"}),
            m_pSections->breadcrumb(0)->labels());
    EXPECT_EQ(find({"Playlists", "Folder A"}), m_pSections->breadcrumb(0)->levelParent());
    EXPECT_EQ(find({"Playlists", "Folder A"}), m_pSections->selectedIndex());
}

TEST_F(DrillInSidebarJumpTest, OpeningAStickResultOpensTheStickSection) {
    ASSERT_TRUE(m_pSections->openItem(find({"Rekordbox", "STICK_A", "Lists", "Set 2"})));

    EXPECT_EQ(1, m_pSections->openSection());
    EXPECT_EQ(QStringList({"STICK_A", "Lists"}), m_pSections->breadcrumb(1)->labels());
    EXPECT_EQ(1, m_pSections->selectedRow());
}

TEST_F(DrillInSidebarJumpTest, OpeningACrateResultGoesThroughMore) {
    ASSERT_TRUE(m_pSections->openItem(find({"Crates", "Crate X"})));

    EXPECT_EQ(0, m_pSections->openSection());
    EXPECT_EQ(QStringList({"Library", "More", "Crates"}), m_pSections->breadcrumb(0)->labels());
    EXPECT_EQ(find({"Crates", "Crate X"}), m_pSections->selectedIndex());
}

// ---------------------------------------------------------------------------
// Pinned playlists (slice 4): paths in the configuration, order, drag, a pin
// whose list is gone.

class DrillInSidebarPinsTest : public DrillInSidebarSectionsTest {
  protected:
    void SetUp() override {
        DrillInSidebarSectionsTest::SetUp();
        m_pConfig = UserSettingsPointer(new UserSettings(QString()));
    }

    SidebarPath pathOf(const QStringList& labels) const {
        return SidebarPath::fromIndex(find(labels), QModelIndex(), sectionsKey);
    }

    static QStringList lastKeys(const QList<SidebarPath>& pins) {
        QStringList keys;
        for (const auto& pin : pins) {
            keys.append(pin.isEmpty() ? QString() : pin.steps().last().key);
        }
        return keys;
    }

    // A third playlist at the end of Playlists: Peak (node:7).
    void addPeak() {
        appendRow(find({"Playlists"}), QStringLiteral("Peak"), QStringLiteral("node:7"));
    }

    UserSettingsPointer m_pConfig;
};

TEST_F(DrillInSidebarPinsTest, PinsKeepTheOrderTheyWerePinnedIn) {
    PinnedPlaylists pins(m_pConfig);
    QSignalSpy changed(&pins, &PinnedPlaylists::changed);

    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Warmup"})));
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));

    EXPECT_EQ(2, pins.count());
    EXPECT_EQ(QStringList({"node:6", "node:2"}), lastKeys(pins.pins()));
    EXPECT_EQ(2, changed.count());
}

TEST_F(DrillInSidebarPinsTest, PinningAPinnedPlaylistAgainChangesNothing) {
    PinnedPlaylists pins(m_pConfig);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));

    EXPECT_FALSE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));

    EXPECT_EQ(1, pins.count());
    EXPECT_TRUE(pins.isPinned(pathOf({"Playlists", "Folder A", "House"})));
    EXPECT_TRUE(pins.isPinnedKey(QStringLiteral("node:2")));
    EXPECT_FALSE(pins.isPinnedKey(QStringLiteral("node:6")));
}

TEST_F(DrillInSidebarPinsTest, OnlyLibraryPlaylistsCanBePinned) {
    PinnedPlaylists pins(m_pConfig);

    EXPECT_TRUE(pins.canPin(pathOf({"Playlists", "Folder A", "House"})));
    EXPECT_TRUE(pins.canPin(pathOf({"Playlists", "Warmup"})));
    EXPECT_FALSE(pins.canPin(pathOf({"Playlists"})));
    EXPECT_FALSE(pins.canPin(pathOf({"Crates", "Crate X"})));
    EXPECT_FALSE(pins.canPin(pathOf({"Rekordbox", "STICK_A", "Lists", "Set 1"})));
    EXPECT_FALSE(pins.canPin(SidebarPath()));

    EXPECT_FALSE(pins.pin(pathOf({"Rekordbox", "STICK_A", "Lists", "Set 1"})));
    EXPECT_EQ(0, pins.count());
}

TEST_F(DrillInSidebarPinsTest, PinsAreSavedAndReadBackInTheirOrder) {
    {
        PinnedPlaylists pins(m_pConfig);
        ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Warmup"})));
        ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));
    }
    EXPECT_FALSE(m_pConfig->getValueString(kPinnedPlaylistsConfigKey).isEmpty());

    PinnedPlaylists reloaded(m_pConfig);

    ASSERT_EQ(2, reloaded.count());
    EXPECT_TRUE(reloaded.pins()[0] == pathOf({"Playlists", "Warmup"}));
    EXPECT_TRUE(reloaded.pins()[1] == pathOf({"Playlists", "Folder A", "House"}));
}

TEST_F(DrillInSidebarPinsTest, UnpinRemovesThePinAndSaves) {
    PinnedPlaylists pins(m_pConfig);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Warmup"})));
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));

    EXPECT_TRUE(pins.unpin(pathOf({"Playlists", "Folder A", "House"})));
    EXPECT_EQ(QStringList({"node:6"}), lastKeys(PinnedPlaylists(m_pConfig).pins()));

    EXPECT_FALSE(pins.unpinAt(5));
    EXPECT_TRUE(pins.unpinAt(0));
    EXPECT_EQ(0, pins.count());
    EXPECT_EQ(0, PinnedPlaylists(m_pConfig).count());
}

TEST_F(DrillInSidebarPinsTest, MoveGivesANewOrderAndSaves) {
    addPeak();
    PinnedPlaylists pins(m_pConfig);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Warmup"})));
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Peak"})));

    ASSERT_TRUE(pins.move(0, 2));

    EXPECT_EQ(QStringList({"node:6", "node:7", "node:2"}), lastKeys(pins.pins()));
    EXPECT_EQ(QStringList({"node:6", "node:7", "node:2"}),
            lastKeys(PinnedPlaylists(m_pConfig).pins()));
    EXPECT_FALSE(pins.move(0, 9));
}

TEST_F(DrillInSidebarPinsTest, AConfigEntryThatIsNotAPathIsSkipped) {
    const QString house = QString::fromUtf8(
            QUrl::toPercentEncoding(pathOf({"Playlists", "Folder A", "House"}).toString()));
    m_pConfig->setValue(kPinnedPlaylistsConfigKey, QString(house + QStringLiteral(",not-a-path,")));

    PinnedPlaylists pins(m_pConfig);

    EXPECT_EQ(QStringList({"node:2"}), lastKeys(pins.pins()));
}

TEST_F(DrillInSidebarPinsTest, TheModelShowsThePinsInOrderWithTheirLabels) {
    PinnedPlaylists pins(m_pConfig);
    PinnedPlaylistModel model(&pins, m_pModel.get(), sectionsKey);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Warmup"})));

    ASSERT_EQ(2, model.rowCount());
    EXPECT_EQ(QStringList({"House", "Warmup"}), model.labels());
    EXPECT_EQ(find({"Playlists", "Folder A", "House"}), model.sourceIndex(0));
    EXPECT_FALSE(model.isMissing(0));
    EXPECT_TRUE(model.flags(model.index(0, 0)).testFlag(Qt::ItemIsEnabled));
    EXPECT_TRUE(model.flags(model.index(0, 0)).testFlag(Qt::ItemIsDragEnabled));
    EXPECT_TRUE(model.supportedDropActions().testFlag(Qt::MoveAction));
}

TEST_F(DrillInSidebarPinsTest, ARenameChangesTheLabelOfThePin) {
    PinnedPlaylists pins(m_pConfig);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));
    PinnedPlaylistModel model(&pins, m_pModel.get(), sectionsKey);
    QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);

    m_pModel->setData(find({"Playlists", "Folder A", "House"}),
            QStringLiteral("House Classics"),
            Qt::DisplayRole);

    EXPECT_GE(changed.count(), 1);
    EXPECT_EQ(QStringList({"House Classics"}), model.labels());
}

TEST_F(DrillInSidebarPinsTest, APinWhoseListIsGoneIsGreyedUntilItIsUnpinned) {
    PinnedPlaylists pins(m_pConfig);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));
    PinnedPlaylistModel model(&pins, m_pModel.get(), sectionsKey);

    m_pModel->removeRows(0, 1, find({"Playlists", "Folder A"}));

    ASSERT_EQ(1, model.rowCount());
    EXPECT_TRUE(model.isMissing(0));
    EXPECT_TRUE(model.index(0, 0).data(PinnedPlaylistModel::MissingRole).toBool());
    EXPECT_EQ(QStringLiteral("House"), model.index(0, 0).data(Qt::DisplayRole).toString());
    EXPECT_FALSE(model.flags(model.index(0, 0)).testFlag(Qt::ItemIsEnabled));
    EXPECT_FALSE(model.sourceIndex(0).isValid());
    EXPECT_EQ(1, pins.count());

    ASSERT_TRUE(pins.unpinAt(0));
    EXPECT_EQ(0, model.rowCount());
}

TEST_F(DrillInSidebarPinsTest, APinFindsItsListAfterTheTreeIsRebuilt) {
    PinnedPlaylists pins(m_pConfig);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Warmup"})));
    PinnedPlaylistModel model(&pins, m_pModel.get(), sectionsKey);

    m_pModel->setRootItem(buildSticksTree(true));

    EXPECT_FALSE(model.isMissing(0));
    EXPECT_EQ(find({"Playlists", "Warmup"}), model.sourceIndex(0));
    EXPECT_EQ(0, model.sourceIndex(0).row());
}

TEST_F(DrillInSidebarPinsTest, APinFindsAPlaylistThatMovedToAnotherFolder) {
    PinnedPlaylists pins(m_pConfig);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Warmup"})));
    PinnedPlaylistModel model(&pins, m_pModel.get(), sectionsKey);

    m_pModel->removeRows(find({"Playlists", "Warmup"}).row(), 1, find({"Playlists"}));
    appendRow(find({"Playlists", "Folder A"}), QStringLiteral("Warmup"), QStringLiteral("node:6"));

    EXPECT_FALSE(model.isMissing(0));
    EXPECT_EQ(find({"Playlists", "Folder A", "Warmup"}), model.sourceIndex(0));
    ASSERT_EQ(1, pins.count());
    EXPECT_EQ(3, pins.pins()[0].depth());
}

TEST_F(DrillInSidebarPinsTest, ADragMovesAPin) {
    addPeak();
    PinnedPlaylists pins(m_pConfig);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Warmup"})));
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Peak"})));
    PinnedPlaylistModel model(&pins, m_pModel.get(), sectionsKey);

    // Row 0 dropped after the last row.
    ASSERT_TRUE(model.moveRows(QModelIndex(), 0, 1, QModelIndex(), 3));

    EXPECT_EQ(QStringList({"Warmup", "Peak", "House"}), model.labels());
    EXPECT_EQ(QStringList({"node:6", "node:7", "node:2"}), lastKeys(pins.pins()));
}

TEST_F(DrillInSidebarPinsTest, PinsComeAfterTheTopSelectionsInTheKnobOrder) {
    PinnedPlaylists pins(m_pConfig);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));
    PinnedPlaylistModel model(&pins, m_pModel.get(), sectionsKey);
    SidebarPages pages;
    SidebarKnob knob(m_pSections.get(), []() {
        return qint64(0);
    });

    knob.setTopSelections(pages.labels());
    knob.setPins(model.labels());

    QStringList labels;
    for (const auto& item : knob.order()) {
        labels.append(item.label);
    }
    EXPECT_EQ(QStringList({"Library", "Categories", "House", "Library"}), labels.mid(0, 4));
}

// ---------------------------------------------------------------------------
// The Library / Categories selections at the top (slice 4; Categories is a
// placeholder until slice 6).

TEST(DrillInSidebarPagesTest, TheSidebarStartsOnLibrary) {
    SidebarPages pages;

    EXPECT_EQ(SidebarPages::Page::Library, pages.page());
    EXPECT_EQ(QStringList({"Library", "Categories"}), pages.labels());
}

TEST(DrillInSidebarPagesTest, ASelectionChangesThePageOnce) {
    SidebarPages pages;
    QSignalSpy changed(&pages, &SidebarPages::pageChanged);

    pages.setPage(SidebarPages::Page::Categories);
    pages.setPage(SidebarPages::Page::Categories);

    EXPECT_EQ(SidebarPages::Page::Categories, pages.page());
    ASSERT_EQ(1, changed.count());
    EXPECT_EQ(1, changed[0][0].toInt());

    EXPECT_TRUE(pages.activate(0));
    EXPECT_EQ(SidebarPages::Page::Library, pages.page());
    EXPECT_EQ(2, changed.count());
    EXPECT_FALSE(pages.activate(2));
    EXPECT_EQ(SidebarPages::Page::Library, pages.page());
}

TEST(DrillInSidebarPagesTest, TheSelectedPageIsSavedAndOpensAgain) {
    UserSettingsPointer pConfig(new UserSettings(QString()));
    {
        SidebarPages pages(pConfig);
        EXPECT_EQ(SidebarPages::Page::Library, pages.page());
        pages.setPage(SidebarPages::Page::Categories);
    }
    EXPECT_EQ(SidebarPages::Page::Categories, SidebarPages(pConfig).page());

    SidebarPages(pConfig).setPage(SidebarPages::Page::Library);
    EXPECT_EQ(SidebarPages::Page::Library, SidebarPages(pConfig).page());
}

// End of AI-generated text.

// ---------------------------------------------------------------------------
// Export from the sidebar (slice 5): drag data, sticks as drop targets, the
// "Export to device" menu, the drag of a playlist into a folder, tracks
// dropped on a pin, history pins.

using sidebarexport::ExportMenuEntry;
using sidebarexport::StickTarget;

const QString kNodeMime = QString::fromLatin1(SidebarModel::kNodeMimeType);

std::unique_ptr<QMimeData> nodeMime(const QStringList& nodeIds) {
    auto pData = std::make_unique<QMimeData>();
    pData->setData(kNodeMime, sidebarexport::encodeNodeIds(nodeIds));
    return pData;
}

class DrillInSidebarExportTest : public DrillInSidebarSectionsTest {};

TEST_F(DrillInSidebarExportTest, DragDataHoldsEveryItemInItsOrder) {
    const QStringList ids = {"playlist:2", "folder:1", "playlist:6"};
    EXPECT_EQ(ids, sidebarexport::decodeNodeIds(sidebarexport::encodeNodeIds(ids)));
    EXPECT_EQ(QStringList({"playlist:2", "playlist:6"}),
            sidebarexport::decodeNodeIds(QByteArray("playlist:2\n\nplaylist:6\n")));
    EXPECT_TRUE(sidebarexport::decodeNodeIds(QByteArray()).isEmpty());
}

TEST_F(DrillInSidebarExportTest, PlaylistIdsKeepTheirOrderWithoutFoldersOrRepeats) {
    EXPECT_EQ((QList<int>{6, 2}),
            sidebarexport::playlistIdsOfNodes(
                    {"playlist:6", "folder:1", "playlist:2", "playlist:6", "node:3"}));
    EXPECT_TRUE(sidebarexport::playlistIdsOfNodes({"folder:1"}).isEmpty());
}

TEST_F(DrillInSidebarExportTest, ConnectedSticksAreTheStickSectionsInOrder) {
    addStick(QStringLiteral("STICK_B"), QStringLiteral("F:/"));
    const QList<StickTarget> sticks = sidebarexport::connectedSticks(*m_pSections);
    ASSERT_EQ(2, sticks.size());
    EXPECT_EQ((StickTarget{QStringLiteral("STICK_A"), QStringLiteral("E:/")}), sticks[0]);
    EXPECT_EQ((StickTarget{QStringLiteral("STICK_B"), QStringLiteral("F:/")}), sticks[1]);
}

TEST_F(DrillInSidebarExportTest, TheExportMenuHasOneEntryPerStickThenChoose) {
    const QList<ExportMenuEntry> entries = sidebarexport::exportMenuEntries(
            {{QStringLiteral("STICK_A"), QStringLiteral("E:/")},
                    {QStringLiteral("STICK_B"), QStringLiteral("F:/")}});
    ASSERT_EQ(3, entries.size());
    EXPECT_EQ((ExportMenuEntry{QStringLiteral("STICK_A"), QStringLiteral("E:/")}), entries[0]);
    EXPECT_EQ((ExportMenuEntry{QStringLiteral("STICK_B"), QStringLiteral("F:/")}), entries[1]);
    EXPECT_EQ(QStringLiteral("Choose..."), entries[2].text);
    EXPECT_TRUE(entries[2].stickRoot.isEmpty());
}

TEST_F(DrillInSidebarExportTest, WithNoStickTheExportMenuHasOnlyChoose) {
    const QList<ExportMenuEntry> entries = sidebarexport::exportMenuEntries({});
    ASSERT_EQ(1, entries.size());
    EXPECT_EQ(QStringLiteral("Choose..."), entries[0].text);
    EXPECT_TRUE(entries[0].stickRoot.isEmpty());
}

TEST_F(DrillInSidebarExportTest, ADragOfAPlaylistOpensTheStickHeadersAsDropTargets) {
    addStick(QStringLiteral("STICK_B"), QStringLiteral("F:/"));
    SidebarDragState drag(m_pSections.get());
    QSignalSpy shown(&drag, &SidebarDragState::sticksShownChanged);

    drag.begin({"playlist:2"});

    EXPECT_TRUE(drag.isActive());
    EXPECT_TRUE(drag.sticksShown());
    ASSERT_EQ(1, shown.count());
    EXPECT_TRUE(shown.at(0).at(0).toBool());
    EXPECT_FALSE(drag.isDropTarget(0)); // Library
    EXPECT_TRUE(drag.isDropTarget(1));
    EXPECT_TRUE(drag.isDropTarget(2));
    EXPECT_FALSE(drag.isDropTarget(3));
    EXPECT_FALSE(drag.isDropTarget(-1));
}

TEST_F(DrillInSidebarExportTest, ADragOfFoldersOnlyOrOfNothingKeepsTheSticksClosed) {
    SidebarDragState drag(m_pSections.get());
    QSignalSpy shown(&drag, &SidebarDragState::sticksShownChanged);

    drag.begin({"folder:1"});
    EXPECT_TRUE(drag.isActive());
    EXPECT_FALSE(drag.sticksShown());
    EXPECT_FALSE(drag.isDropTarget(1));
    drag.cancel();

    drag.begin({});
    EXPECT_FALSE(drag.isActive());
    EXPECT_FALSE(drag.sticksShown());
    EXPECT_EQ(0, shown.count());
}

TEST_F(DrillInSidebarExportTest, ADraggedFolderOpensTheSticksAndExportsItsPlaylists) {
    SidebarDragState drag(m_pSections.get());
    drag.setFolderPlaylistsFunction([](int folderId) {
        return folderId == 1 ? QList<int>{4, 2} : QList<int>{};
    });
    QSignalSpy exportSpy(&drag, &SidebarDragState::exportToStickRequested);

    drag.begin({"folder:1"});
    EXPECT_TRUE(drag.sticksShown());
    EXPECT_TRUE(drag.isDropTarget(1));
    drag.cancel();

    // An empty folder exports nothing.
    drag.begin({"folder:9"});
    EXPECT_FALSE(drag.sticksShown());
    drag.cancel();

    // The folder's playlists at its place, each once.
    drag.begin({"playlist:2", "folder:1", "playlist:7"});
    EXPECT_TRUE(drag.drop(1));
    ASSERT_EQ(1, exportSpy.count());
    EXPECT_EQ((QList<int>{2, 4, 7}), exportSpy.at(0).at(0).value<QList<int>>());
}

TEST_F(DrillInSidebarExportTest, HoverHighlightsOnlyAStickHeader) {
    SidebarDragState drag(m_pSections.get());
    QSignalSpy highlight(&drag, &SidebarDragState::highlightChanged);
    drag.begin({"playlist:2"});

    drag.hover(1);
    EXPECT_EQ(1, drag.highlightedSection());
    ASSERT_EQ(1, highlight.count());
    EXPECT_EQ(1, highlight.at(0).at(0).toInt());

    drag.hover(0); // the Library header is no target
    EXPECT_EQ(-1, drag.highlightedSection());
    drag.hover(1);
    drag.hover(-1);
    EXPECT_EQ(-1, drag.highlightedSection());
}

TEST_F(DrillInSidebarExportTest, ADropOnAStickAsksForTheExportOfEveryDraggedPlaylist) {
    SidebarDragState drag(m_pSections.get());
    QSignalSpy exportSpy(&drag, &SidebarDragState::exportToStickRequested);
    QSignalSpy shown(&drag, &SidebarDragState::sticksShownChanged);
    drag.begin({"playlist:2", "folder:1", "playlist:6"});
    drag.hover(1);

    EXPECT_TRUE(drag.drop(1));

    ASSERT_EQ(1, exportSpy.count());
    EXPECT_EQ((QList<int>{2, 6}), exportSpy.at(0).at(0).value<QList<int>>());
    EXPECT_EQ(QStringLiteral("E:/"), exportSpy.at(0).at(1).toString());
    EXPECT_FALSE(drag.isActive());
    EXPECT_FALSE(drag.sticksShown());
    EXPECT_EQ(-1, drag.highlightedSection());
    ASSERT_EQ(2, shown.count());
    EXPECT_FALSE(shown.at(1).at(0).toBool());
}

TEST_F(DrillInSidebarExportTest, ADropOnTheLibraryOrACancelExportsNothing) {
    SidebarDragState drag(m_pSections.get());
    QSignalSpy exportSpy(&drag, &SidebarDragState::exportToStickRequested);

    drag.begin({"playlist:2"});
    EXPECT_FALSE(drag.drop(0));
    EXPECT_FALSE(drag.isActive());

    drag.begin({"playlist:2"});
    drag.cancel();
    EXPECT_FALSE(drag.isActive());
    EXPECT_FALSE(drag.sticksShown());

    drag.begin({"folder:1"});
    EXPECT_FALSE(drag.drop(1));
    EXPECT_EQ(0, exportSpy.count());
}

TEST_F(DrillInSidebarExportTest, ADropOnAStickThatWasRemovedDuringTheDragExportsNothing) {
    SidebarDragState drag(m_pSections.get());
    QSignalSpy exportSpy(&drag, &SidebarDragState::exportToStickRequested);
    drag.begin({"playlist:2"});
    ASSERT_TRUE(drag.isDropTarget(1));

    removeStick(QStringLiteral("STICK_A"));

    EXPECT_FALSE(drag.isDropTarget(1));
    EXPECT_FALSE(drag.drop(1));
    EXPECT_EQ(0, exportSpy.count());
}

// The drag of a playlist or folder into a folder in the drill-in list.
class DrillInSidebarFolderDragTest : public DrillInSidebarTest {
  protected:
    struct DropCall {
        QPersistentModelIndex target;
        QString dragId;
        bool commit;
    };

    void SetUp() override {
        DrillInSidebarTest::SetUp();
        m_pLevel = std::make_unique<SidebarLevelModel>(m_pModel.get());
        m_pLevel->setLevel(find({"Playlists"})); // Folder A, Warmup
        m_pLevel->setNodeDragFunctions(testKey,
                [this](const QModelIndex& target, const QString& dragId, bool commit) {
                    m_calls.push_back(DropCall{target, dragId, commit});
                    // Only Folder A takes items.
                    return target.data(Qt::DisplayRole).toString() ==
                            QStringLiteral("Folder A");
                });
    }

    std::unique_ptr<SidebarLevelModel> m_pLevel;
    std::vector<DropCall> m_calls;
};

TEST_F(DrillInSidebarFolderDragTest, RowsDragTheirNodeIdsTogether) {
    ASSERT_EQ(QStringList({"Folder A", "Warmup"}), labelsOf(*m_pLevel));
    EXPECT_TRUE(m_pLevel->mimeTypes().contains(kNodeMime));
    EXPECT_TRUE(m_pLevel->flags(m_pLevel->index(1, 0)).testFlag(Qt::ItemIsDragEnabled));
    EXPECT_TRUE(m_pLevel->flags(m_pLevel->index(0, 0)).testFlag(Qt::ItemIsDropEnabled));
    EXPECT_TRUE(m_pLevel->supportedDragActions().testFlag(Qt::MoveAction));
    EXPECT_TRUE(m_pLevel->supportedDropActions().testFlag(Qt::MoveAction));

    std::unique_ptr<QMimeData> pData(
            m_pLevel->mimeData({m_pLevel->index(0, 0), m_pLevel->index(1, 0)}));
    ASSERT_TRUE(pData);
    EXPECT_EQ(QStringList({"node:1", "node:6"}),
            sidebarexport::decodeNodeIds(pData->data(kNodeMime)));
}

TEST_F(DrillInSidebarFolderDragTest, ADropOnAFolderRowAsksThenMovesEachItem) {
    const auto pData = nodeMime({"node:6"});
    const QModelIndex folderRow = m_pLevel->index(0, 0);

    EXPECT_TRUE(m_pLevel->canDropMimeData(pData.get(), Qt::MoveAction, -1, -1, folderRow));
    ASSERT_EQ(1u, m_calls.size());
    EXPECT_EQ(find({"Playlists", "Folder A"}), QModelIndex(m_calls[0].target));
    EXPECT_EQ(QStringLiteral("node:6"), m_calls[0].dragId);
    EXPECT_FALSE(m_calls[0].commit);

    EXPECT_TRUE(m_pLevel->dropMimeData(pData.get(), Qt::MoveAction, -1, -1, folderRow));
    ASSERT_EQ(2u, m_calls.size());
    EXPECT_TRUE(m_calls[1].commit);
    EXPECT_EQ(QStringLiteral("node:6"), m_calls[1].dragId);
}

TEST_F(DrillInSidebarFolderDragTest, ADropBetweenRowsOnARefusingRowOrOfOtherDataFails) {
    const auto pData = nodeMime({"node:1"});
    // Between rows: no target item.
    EXPECT_FALSE(m_pLevel->canDropMimeData(pData.get(), Qt::MoveAction, 1, 0, QModelIndex()));
    EXPECT_TRUE(m_calls.empty());
    // Warmup refuses.
    EXPECT_FALSE(m_pLevel->dropMimeData(
            pData.get(), Qt::MoveAction, -1, -1, m_pLevel->index(1, 0)));
    // Tracks are not sidebar items.
    QMimeData urls;
    urls.setUrls({QUrl::fromLocalFile(QStringLiteral("C:/a.mp3"))});
    const size_t before = m_calls.size();
    EXPECT_FALSE(m_pLevel->canDropMimeData(&urls, Qt::MoveAction, -1, -1, m_pLevel->index(0, 0)));
    EXPECT_EQ(before, m_calls.size());
}

// Tracks dropped on a pin; history pins.
TEST_F(DrillInSidebarPinsTest, DroppingTracksOnAPinAddsThemToItsPlaylist) {
    PinnedPlaylists pins(m_pConfig);
    PinnedPlaylistModel model(&pins, m_pModel.get(), sectionsKey);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Warmup"})));
    QPersistentModelIndex dropped;
    QList<QUrl> droppedUrls;
    model.setUrlDropFunction([&](const QModelIndex& source, const QList<QUrl>& urls) {
        dropped = source;
        droppedUrls = urls;
        return true;
    });
    QMimeData data;
    const QList<QUrl> urls = {QUrl::fromLocalFile(QStringLiteral("C:/a.mp3")),
            QUrl::fromLocalFile(QStringLiteral("C:/b.mp3"))};
    data.setUrls(urls);

    EXPECT_TRUE(model.mimeTypes().contains(QStringLiteral("text/uri-list")));
    EXPECT_TRUE(model.flags(model.index(1, 0)).testFlag(Qt::ItemIsDropEnabled));
    EXPECT_TRUE(model.canDropMimeData(&data, Qt::CopyAction, -1, -1, model.index(1, 0)));
    EXPECT_TRUE(model.dropMimeData(&data, Qt::CopyAction, -1, -1, model.index(1, 0)));
    EXPECT_EQ(find({"Playlists", "Warmup"}), QModelIndex(dropped));
    EXPECT_EQ(urls, droppedUrls);
}

TEST_F(DrillInSidebarPinsTest, TracksDroppedBetweenPinsOrOnAMissingPinGoNowhere) {
    PinnedPlaylists pins(m_pConfig);
    PinnedPlaylistModel model(&pins, m_pModel.get(), sectionsKey);
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Folder A", "House"})));
    ASSERT_TRUE(pins.pin(pathOf({"Playlists", "Warmup"})));
    int calls = 0;
    model.setUrlDropFunction([&](const QModelIndex&, const QList<QUrl>&) {
        ++calls;
        return true;
    });
    QMimeData data;
    data.setUrls({QUrl::fromLocalFile(QStringLiteral("C:/a.mp3"))});

    // Between pins.
    EXPECT_FALSE(model.dropMimeData(&data, Qt::CopyAction, 1, 0, QModelIndex()));
    // No tracks in the data.
    QMimeData empty;
    EXPECT_FALSE(model.dropMimeData(&empty, Qt::CopyAction, -1, -1, model.index(1, 0)));
    // House is gone: its pin is greyed and takes nothing.
    m_pModel->removeRows(0, 1, find({"Playlists", "Folder A"}));
    ASSERT_TRUE(model.isMissing(0));
    EXPECT_FALSE(model.flags(model.index(0, 0)).testFlag(Qt::ItemIsDropEnabled));
    EXPECT_FALSE(model.dropMimeData(&data, Qt::CopyAction, -1, -1, model.index(0, 0)));
    EXPECT_EQ(0, calls);
}

TEST_F(DrillInSidebarPinsTest, HistoryListsCanBePinnedWhenHistoryIsARootKey) {
    PinnedPlaylists pins(m_pConfig);
    const SidebarPath historyList = pathOf({"History", "2026-12-01"});
    EXPECT_FALSE(pins.canPin(historyList)); // default: Playlists only

    pins.setRootKeys({QStringLiteral("playlist"), QStringLiteral("history")});
    EXPECT_EQ(QStringList({"playlist", "history"}), pins.rootKeys());
    EXPECT_TRUE(pins.canPin(historyList));
    EXPECT_FALSE(pins.canPin(pathOf({"History"})));
    EXPECT_TRUE(pins.canPin(pathOf({"Playlists", "Warmup"})));
    EXPECT_FALSE(pins.canPin(pathOf({"Crates", "Crate X"})));

    ASSERT_TRUE(pins.pin(historyList));
    PinnedPlaylistModel model(&pins, m_pModel.get(), sectionsKey);
    ASSERT_EQ(1, model.rowCount());
    EXPECT_EQ(QStringList({"2026-12-01"}), model.labels());
    EXPECT_EQ(find({"History", "2026-12-01"}), model.sourceIndex(0));
}

} // namespace

// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// The Categories page: its own sidebar model with one feature item, no header
// line, the knob over the top selections and the open level, BACK.

namespace {

// The flags of the Categories sidebar: a category of a later update is shown
// but not enabled.
class CategoriesPageTestModel : public TreeItemModel {
  public:
    Qt::ItemFlags flags(const QModelIndex& index) const override {
        Qt::ItemFlags itemFlags = TreeItemModel::flags(index);
        if (m_disabledKeys.contains(testKey(index))) {
            itemFlags &= ~Qt::ItemIsEnabled;
        }
        return itemFlags;
    }

    QStringList m_disabledKeys;
};

} // namespace

class DrillInSidebarCategoriesTest : public DrillInSidebarTest {
  protected:
    void SetUp() override {
        auto pModel = std::make_unique<CategoriesPageTestModel>();
        pModel->m_disabledKeys = {QStringLiteral("bytagclassic"),
                QStringLiteral("bytag"),
                QStringLiteral("key")};
        m_pModel = std::move(pModel);
        m_pModel->setRootItem(buildCategoriesTree());
        m_pSections = std::make_unique<SidebarSections>(m_pModel.get(), testKey);
        m_pSections->setLibrary(QStringLiteral("Categories"), QStringList(), QString());
        m_pSections->setLibraryRootKey(QStringLiteral("categories"));
        m_pSections->setLibraryHeaderShown(false);
        m_pKnob = std::make_unique<SidebarKnob>(m_pSections.get(), [this]() {
            return m_now;
        });
        m_pKnob->setTopSelections({QStringLiteral("Library"), QStringLiteral("Categories")});
        m_pKnob->setActivateHook([this](const QModelIndex& index) {
            m_activated.append(QPersistentModelIndex(index));
        });
    }

    // As the Categories sidebar model has it: the feature item, then the
    // categories with the values that the feature made on a pick.
    //   Categories (categories) > Artist (artist) > Air > Moon Safari
    //                                             > Daft Punk > Discovery, Homework
    //                           > Album (album) > Discovery
    //                           > Genre (genre) > House > Daft Punk
    //                           > By Tag (Classic), By Tag, Key (not enabled)
    static std::unique_ptr<TreeItem> buildCategoriesTree() {
        auto pRoot = std::make_unique<TreeItem>();
        TreeItem* pCategories = pRoot->appendChild(
                QStringLiteral("Categories"), QStringLiteral("categories"));
        TreeItem* pArtist =
                pCategories->appendChild(QStringLiteral("Artist"), QStringLiteral("artist"));
        TreeItem* pAir = pArtist->appendChild(QStringLiteral("Air"));
        pAir->appendChild(QStringLiteral("Moon Safari"));
        TreeItem* pDaftPunk = pArtist->appendChild(QStringLiteral("Daft Punk"));
        pDaftPunk->appendChild(QStringLiteral("Discovery"));
        pDaftPunk->appendChild(QStringLiteral("Homework"));
        TreeItem* pAlbum =
                pCategories->appendChild(QStringLiteral("Album"), QStringLiteral("album"));
        pAlbum->appendChild(QStringLiteral("Discovery"));
        TreeItem* pGenre =
                pCategories->appendChild(QStringLiteral("Genre"), QStringLiteral("genre"));
        TreeItem* pHouse = pGenre->appendChild(QStringLiteral("House"));
        pHouse->appendChild(QStringLiteral("Daft Punk"));
        pCategories->appendChild(QStringLiteral("By Tag (Classic)"), QStringLiteral("bytagclassic"));
        pCategories->appendChild(QStringLiteral("By Tag"), QStringLiteral("bytag"));
        pCategories->appendChild(QStringLiteral("Key"), QStringLiteral("key"));
        return pRoot;
    }

    QStringList orderLabels() const {
        QStringList labels;
        for (const auto& item : m_pKnob->order()) {
            labels.append(item.label);
        }
        return labels;
    }

    void moveTo(const QString& label) {
        const int target = orderLabels().indexOf(label);
        ASSERT_GE(target, 0) << label.toStdString();
        m_pKnob->move(target - m_pKnob->position());
        ASSERT_EQ(label, m_pKnob->cursor().label);
    }

    SidebarBreadcrumb* breadcrumb() const {
        return m_pSections->breadcrumb(0);
    }

    std::unique_ptr<SidebarSections> m_pSections;
    qint64 m_now = 1000;
    std::unique_ptr<SidebarKnob> m_pKnob;
    QList<QPersistentModelIndex> m_activated;
};

TEST_F(DrillInSidebarCategoriesTest, ThePageStartsBelowTheFeatureItemWithEveryCategory) {
    ASSERT_EQ(1, m_pSections->count());
    EXPECT_FALSE(m_pSections->libraryHeaderShown());
    ASSERT_NE(nullptr, breadcrumb());
    EXPECT_EQ(QStringList({"Categories"}), breadcrumb()->labels());
    EXPECT_EQ(find({"Categories"}), breadcrumb()->rootIndex());
    EXPECT_EQ(QStringList({"Artist", "Album", "Genre", "By Tag (Classic)", "By Tag", "Key"}),
            labelsOf(breadcrumb()->levelRows()));
    EXPECT_FALSE(breadcrumb()->levelHasMoreLine());
}

TEST_F(DrillInSidebarCategoriesTest, KnobOrderIsTheTopSelectionsThenTheEnabledCategories) {
    const QList<SidebarKnobItem> order = m_pKnob->order();

    EXPECT_EQ(QStringList({"Library", "Categories", "Artist", "Album", "Genre"}), orderLabels());
    ASSERT_EQ(5, order.size());
    EXPECT_EQ(SidebarKnobItem::Kind::TopSelection, order[0].kind);
    EXPECT_EQ(SidebarKnobItem::Kind::TopSelection, order[1].kind);
    EXPECT_EQ(SidebarKnobItem::Kind::Row, order[2].kind);
    EXPECT_EQ(find({"Categories", "Artist"}), QModelIndex(order[2].source));
}

TEST_F(DrillInSidebarCategoriesTest, ATurnStopsAtTheTopSelectionAndTheLastCategory) {
    EXPECT_EQ(0, m_pKnob->move(-3));
    EXPECT_EQ(4, m_pKnob->move(100));
    EXPECT_EQ(QStringLiteral("Genre"), m_pKnob->cursor().label);
}

TEST_F(DrillInSidebarCategoriesTest, PressOnACategoryDrillsInAndShowsItsValues) {
    moveTo(QStringLiteral("Artist"));

    m_pKnob->press();

    EXPECT_EQ(QStringList({"Categories", "Artist"}), breadcrumb()->labels());
    ASSERT_EQ(1, m_activated.size());
    EXPECT_EQ(find({"Categories", "Artist"}), QModelIndex(m_activated[0]));
    EXPECT_EQ(QStringList({"Library", "Categories", "Air", "Daft Punk"}), orderLabels());
    EXPECT_EQ(QStringLiteral("Air"), m_pKnob->cursor().label);
}

TEST_F(DrillInSidebarCategoriesTest, BreadcrumbIsCategoriesThenTheCategoryThenTheValue) {
    moveTo(QStringLiteral("Artist"));
    m_pKnob->press();
    moveTo(QStringLiteral("Daft Punk"));

    m_pKnob->press();

    EXPECT_EQ(QStringList({"Categories", "Artist", "Daft Punk"}), breadcrumb()->labels());
    EXPECT_EQ(QStringList({"Discovery", "Homework"}), labelsOf(breadcrumb()->levelRows()));
    EXPECT_EQ(QStringList({"Library", "Categories", "Discovery", "Homework"}), orderLabels());
}

TEST_F(DrillInSidebarCategoriesTest, BackGoesUpOneLevelAndDoesNothingAtTheRoot) {
    moveTo(QStringLiteral("Genre"));
    m_pKnob->press();
    moveTo(QStringLiteral("House"));
    m_pKnob->press();
    ASSERT_EQ(QStringList({"Categories", "Genre", "House"}), breadcrumb()->labels());

    EXPECT_TRUE(m_pKnob->back());
    EXPECT_EQ(QStringList({"Categories", "Genre"}), breadcrumb()->labels());
    EXPECT_EQ(QStringLiteral("House"), m_pKnob->cursor().label);

    EXPECT_TRUE(m_pKnob->back());
    EXPECT_EQ(QStringList({"Categories"}), breadcrumb()->labels());
    EXPECT_EQ(QStringLiteral("Genre"), m_pKnob->cursor().label);

    EXPECT_FALSE(m_pKnob->back());
    EXPECT_EQ(0, breadcrumb()->depth());
}

TEST_F(DrillInSidebarCategoriesTest, ThePathStaysWhenTheValuesAreMadeAgain) {
    ASSERT_TRUE(breadcrumb()->push(find({"Categories", "Artist"})));
    ASSERT_TRUE(breadcrumb()->push(find({"Categories", "Artist", "Daft Punk"})));

    // A library change makes the values of the open level again.
    m_pModel->setRootItem(buildCategoriesTree());

    EXPECT_EQ(QStringList({"Categories", "Artist", "Daft Punk"}), breadcrumb()->labels());
    EXPECT_EQ(find({"Categories", "Artist", "Daft Punk"}), breadcrumb()->levelParent());
}

// End of AI-generated text.

// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
// ---------------------------------------------------------------------------
// Slice 7a: the skin gives the default style; the preference has "Skin
// default"; the one-time clean-up of the "tree" that the old Apply wrote.

namespace {

QDomElement sidebarNode(const QString& xml) {
    QDomDocument document;
    document.setContent(xml);
    return document.documentElement();
}

UserSettingsPointer emptyConfig() {
    return UserSettingsPointer(new UserSettings(QString()));
}

using mixxx::library::kSidebarStyleChosenConfigKey;
using mixxx::library::kSidebarStyleConfigKey;
using mixxx::library::SidebarStyle;

} // namespace

TEST(DrillInSidebarStyleTest, TheSkinNodeGivesItsDefaultStyle) {
    EXPECT_EQ(QStringLiteral("drillin"),
            mixxx::library::sidebarSkinDefaultStyle(sidebarNode(QStringLiteral(
                    "<LibrarySidebar><DefaultStyle> drillin </DefaultStyle></LibrarySidebar>"))));
    EXPECT_EQ(QString(),
            mixxx::library::sidebarSkinDefaultStyle(
                    sidebarNode(QStringLiteral("<LibrarySidebar></LibrarySidebar>"))));
}

TEST(DrillInSidebarStyleTest, ASavedStyleWinsOverTheSkinDefault) {
    using mixxx::library::resolveSidebarStyle;
    EXPECT_EQ(SidebarStyle::Tree, resolveSidebarStyle(QStringLiteral("tree"), QStringLiteral("drillin")));
    EXPECT_EQ(SidebarStyle::DrillIn, resolveSidebarStyle(QStringLiteral("drillin"), QString()));
    EXPECT_EQ(SidebarStyle::DrillIn, resolveSidebarStyle(QStringLiteral("drillin"), QStringLiteral("tree")));
}

TEST(DrillInSidebarStyleTest, NoSavedStyleUsesTheSkinDefault) {
    using mixxx::library::resolveSidebarStyle;
    EXPECT_EQ(SidebarStyle::DrillIn, resolveSidebarStyle(QString(), QStringLiteral("drillin")));
    EXPECT_EQ(SidebarStyle::DrillIn, resolveSidebarStyle(QStringLiteral("junk"), QStringLiteral("drillin")));
    EXPECT_EQ(SidebarStyle::Tree, resolveSidebarStyle(QString(), QStringLiteral("tree")));
}

TEST(DrillInSidebarStyleTest, NoSavedStyleAndNoSkinDefaultGivesTheTree) {
    using mixxx::library::resolveSidebarStyle;
    EXPECT_EQ(SidebarStyle::Tree, resolveSidebarStyle(QString(), QString()));
    EXPECT_EQ(SidebarStyle::Tree, resolveSidebarStyle(QStringLiteral("junk"), QStringLiteral("junk")));
}

TEST(DrillInSidebarStyleTest, ThePreferenceOffersSkinDefaultFirst) {
    EXPECT_EQ(QStringList({QString(), QStringLiteral("tree"), QStringLiteral("drillin")}),
            mixxx::library::sidebarStyleChoiceData());
    EXPECT_EQ(QStringList({QStringLiteral("Skin default"),
                      QStringLiteral("Tree"),
                      QStringLiteral("Drill-in")}),
            mixxx::library::sidebarStyleChoiceLabels());
}

TEST(DrillInSidebarStyleTest, ThePreferenceShowsSkinDefaultForNoOrAnUnknownValue) {
    auto pConfig = emptyConfig();
    EXPECT_EQ(QString(), mixxx::library::sidebarStyleChoiceFromConfig(pConfig));
    pConfig->setValue(kSidebarStyleConfigKey, QStringLiteral("junk"));
    EXPECT_EQ(QString(), mixxx::library::sidebarStyleChoiceFromConfig(pConfig));
    pConfig->setValue(kSidebarStyleConfigKey, QStringLiteral("tree"));
    EXPECT_EQ(QStringLiteral("tree"), mixxx::library::sidebarStyleChoiceFromConfig(pConfig));
}

TEST(DrillInSidebarStyleTest, ApplyingSkinDefaultRemovesTheSavedStyle) {
    auto pConfig = emptyConfig();
    pConfig->setValue(kSidebarStyleConfigKey, QStringLiteral("tree"));

    mixxx::library::applySidebarStyleChoice(pConfig, QString());

    EXPECT_FALSE(pConfig->exists(kSidebarStyleConfigKey));
    EXPECT_EQ(1, pConfig->getValue(kSidebarStyleChosenConfigKey, 0));
}

TEST(DrillInSidebarStyleTest, ATreeAppliedOnThePreferencePageIsKeptAtTheNextStart) {
    auto pConfig = emptyConfig();
    mixxx::library::applySidebarStyleChoice(pConfig, QStringLiteral("tree"));
    EXPECT_EQ(1, pConfig->getValue(kSidebarStyleChosenConfigKey, 0));

    EXPECT_FALSE(mixxx::library::migrateSidebarStyleConfig(pConfig));
    EXPECT_EQ(QStringLiteral("tree"), pConfig->getValueString(kSidebarStyleConfigKey));
}

TEST(DrillInSidebarStyleTest, TheCleanUpRemovesATreeTheOldApplyWroteOnce) {
    auto pConfig = emptyConfig();
    pConfig->setValue(kSidebarStyleConfigKey, QStringLiteral("tree"));

    EXPECT_TRUE(mixxx::library::migrateSidebarStyleConfig(pConfig));
    EXPECT_FALSE(pConfig->exists(kSidebarStyleConfigKey));
    EXPECT_EQ(1, pConfig->getValue(kSidebarStyleChosenConfigKey, 0));

    // A Tree chosen after the clean-up stays.
    pConfig->setValue(kSidebarStyleConfigKey, QStringLiteral("tree"));
    EXPECT_FALSE(mixxx::library::migrateSidebarStyleConfig(pConfig));
    EXPECT_EQ(QStringLiteral("tree"), pConfig->getValueString(kSidebarStyleConfigKey));
}

TEST(DrillInSidebarStyleTest, TheCleanUpKeepsADrillInAndMarksIt) {
    auto pConfig = emptyConfig();
    pConfig->setValue(kSidebarStyleConfigKey, QStringLiteral("drillin"));

    EXPECT_FALSE(mixxx::library::migrateSidebarStyleConfig(pConfig));
    EXPECT_EQ(QStringLiteral("drillin"), pConfig->getValueString(kSidebarStyleConfigKey));
    EXPECT_EQ(1, pConfig->getValue(kSidebarStyleChosenConfigKey, 0));
}

TEST(DrillInSidebarStyleTest, TheCleanUpOnANewProfileOnlyWritesTheMark) {
    auto pConfig = emptyConfig();

    EXPECT_FALSE(mixxx::library::migrateSidebarStyleConfig(pConfig));
    EXPECT_FALSE(pConfig->exists(kSidebarStyleConfigKey));
    EXPECT_EQ(1, pConfig->getValue(kSidebarStyleChosenConfigKey, 0));
}

class LegacySkinSidebarStyleTest : public MixxxTest {
  protected:
    QDomElement librarySidebarOf(const QString& skin) {
        QFile file(config()->getResourcePath() + QStringLiteral("skins/") + skin +
                QStringLiteral("/library.xml"));
        EXPECT_TRUE(file.open(QIODevice::ReadOnly)) << skin.toStdString();
        EXPECT_TRUE(m_document.setContent(&file)) << skin.toStdString();
        return m_document.elementsByTagName(QStringLiteral("LibrarySidebar")).item(0).toElement();
    }

    QDomDocument m_document;
};

TEST_F(LegacySkinSidebarStyleTest, TheParserReadsTheSkinDefaultOfTheNode) {
    const QDomElement node = sidebarNode(QStringLiteral(
            "<LibrarySidebar><DefaultStyle>drillin</DefaultStyle></LibrarySidebar>"));
    auto pConfig = emptyConfig();
    EXPECT_EQ(SidebarStyle::DrillIn, LegacySkinParser::librarySidebarStyle(node, pConfig));

    pConfig->setValue(kSidebarStyleConfigKey, QStringLiteral("tree"));
    EXPECT_EQ(SidebarStyle::Tree, LegacySkinParser::librarySidebarStyle(node, pConfig));
}

TEST_F(LegacySkinSidebarStyleTest, LateNightDefaultsToDrillInAndDeereAndShadeToTheTree) {
    auto pConfig = emptyConfig();
    const QDomElement lateNight = librarySidebarOf(QStringLiteral("LateNight"));
    ASSERT_FALSE(lateNight.isNull());
    EXPECT_EQ(QStringLiteral("drillin"), mixxx::library::sidebarSkinDefaultStyle(lateNight));
    EXPECT_EQ(SidebarStyle::DrillIn, LegacySkinParser::librarySidebarStyle(lateNight, pConfig));

    for (const QString& skin : {QStringLiteral("Deere"), QStringLiteral("Shade")}) {
        const QDomElement node = librarySidebarOf(skin);
        ASSERT_FALSE(node.isNull()) << skin.toStdString();
        EXPECT_EQ(QString(), mixxx::library::sidebarSkinDefaultStyle(node)) << skin.toStdString();
        EXPECT_EQ(SidebarStyle::Tree, LegacySkinParser::librarySidebarStyle(node, pConfig))
                << skin.toStdString();
    }
}

// ---------------------------------------------------------------------------
// Slice 7b: the saved place ([Library],sidebar_path) and its restore in the
// sections (the widget test is in drillinsidebarrestore_test.cpp).

TEST(DrillInSidebarStateTest, TheKeyIsLibrarySidebarPath) {
    EXPECT_EQ(QStringLiteral("[Library]"), kSidebarPathConfigKey.group);
    EXPECT_EQ(QStringLiteral("sidebar_path"), kSidebarPathConfigKey.item);
}

TEST(DrillInSidebarStateTest, TheTextRoundTripKeepsEveryCharacter) {
    SidebarState state;
    state.sectionKey = QStringLiteral("E:/odd|key%\nx");
    state.path = SidebarPath({
            {QStringLiteral("playlist"), QStringLiteral("Play|lists"), 2},
            {QStringLiteral("node:1"), QStringLiteral("A/B"), 0},
            {QStringLiteral("node:2"), QStringLiteral("50% \nnew"), 3}});

    const QString text = encodeSidebarState(state);
    EXPECT_FALSE(text.isEmpty());
    EXPECT_EQ(state, decodeSidebarState(text));

    SidebarState library;
    library.sectionKey = SidebarSections::libraryKey();
    EXPECT_EQ(library, decodeSidebarState(encodeSidebarState(library)));
}

// The config file holds one key per line, so the saved state must survive a
// save and a reload of the file. The first version used a line break as the
// separator and lost the path at the next start.
TEST(DrillInSidebarStateTest, TheStateSurvivesASaveAndReloadOfTheConfigFile) {
    QTemporaryDir dir;
    ASSERT_TRUE(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("mixxx.cfg"));
    SidebarState state;
    state.sectionKey = SidebarSections::libraryKey();
    state.path = SidebarPath({
            {QStringLiteral("playlist"), QStringLiteral("Playlists"), 1},
            {QStringLiteral("node:7"), QStringLiteral("Fresh digs"), 3}});
    {
        UserSettings settings(file);
        settings.set(kSidebarPathConfigKey, ConfigValue(encodeSidebarState(state)));
        ASSERT_TRUE(settings.save());
    }
    UserSettings reloaded(file);
    EXPECT_EQ(state,
            decodeSidebarState(reloaded.getValue(kSidebarPathConfigKey, QString())));
    // No second half of the value became a key of its own.
    QFile saved(file);
    ASSERT_TRUE(saved.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(saved.readAll());
    EXPECT_EQ(1, text.count(QStringLiteral("sidebar_path")));
    EXPECT_FALSE(text.contains(QStringLiteral("\nnode")));
}

TEST(DrillInSidebarStateTest, EmptyOrBadTextGivesTheOverview) {
    EXPECT_TRUE(decodeSidebarState(QString()).isOverview());
    EXPECT_TRUE(decodeSidebarState(QStringLiteral("junk without a line break")).isOverview());
    EXPECT_TRUE(encodeSidebarState(SidebarState()).isEmpty());
}

TEST_F(DrillInSidebarSectionsTest, TheLibraryKeyIsTheKeyOfTheOpenLibrary) {
    EXPECT_EQ(QStringLiteral("::library"), SidebarSections::libraryKey());
}

TEST_F(DrillInSidebarSectionsTest, TheStateIsTheSelectedListOfTheLibrary) {
    ASSERT_TRUE(m_pSections->selectIndex(find({"Playlists", "Folder A", "House"})));

    const SidebarState state = m_pSections->state();
    EXPECT_EQ(SidebarSections::libraryKey(), state.sectionKey);
    EXPECT_EQ(SidebarPath::fromIndex(find({"Playlists", "Folder A", "House"}),
                      QModelIndex(),
                      sectionsKey),
            state.path);
}

TEST_F(DrillInSidebarSectionsTest, TheStateIsTheOpenFolderWhenNothingInItIsSelected) {
    m_pSections->open(0);
    ASSERT_TRUE(m_pSections->breadcrumb(0)->push(find({"Playlists"})));
    ASSERT_TRUE(m_pSections->breadcrumb(0)->push(find({"Playlists", "Folder A"})));

    const SidebarState state = m_pSections->state();
    EXPECT_EQ(SidebarSections::libraryKey(), state.sectionKey);
    EXPECT_EQ(SidebarPath::fromIndex(find({"Playlists", "Folder A"}), QModelIndex(), sectionsKey),
            state.path);
}

TEST_F(DrillInSidebarSectionsTest, TheStateOfAnOpenStickHasTheStickKey) {
    ASSERT_TRUE(m_pSections->selectIndex(find({"Rekordbox", "STICK_A", "Lists", "Set 1"})));
    EXPECT_EQ(QStringLiteral("E:/"), m_pSections->state().sectionKey);
}

namespace {

SidebarState libraryState(const QList<SidebarPathStep>& steps) {
    SidebarState state;
    state.sectionKey = SidebarSections::libraryKey();
    state.path = SidebarPath(steps);
    return state;
}

SidebarPathStep step(const char* key, const char* label, int row) {
    return SidebarPathStep{QString::fromUtf8(key), QString::fromUtf8(label), row};
}

} // namespace

TEST_F(DrillInSidebarSectionsTest, RestoringAListOpensItsLevelAndSelectsIt) {
    const QModelIndex house = find({"Playlists", "Folder A", "House"});

    const QModelIndex restored = m_pSections->restoreState(libraryState(
            {step("playlist", "Playlists", 2), step("node:1", "Folder A", 0),
                    step("node:2", "House", 0)}));

    EXPECT_EQ(house, restored);
    EXPECT_EQ(0, m_pSections->openSection());
    EXPECT_EQ(QStringList({"Library", "Playlists", "Folder A"}),
            m_pSections->breadcrumb(0)->labels());
    EXPECT_EQ(house, m_pSections->selectedIndex());
}

TEST_F(DrillInSidebarSectionsTest, RestoringADeletedListOpensItsFolderWithNothingSelected) {
    const QModelIndex restored = m_pSections->restoreState(libraryState(
            {step("playlist", "Playlists", 2), step("node:1", "Folder A", 0),
                    step("node:99", "Gone", 1)}));

    EXPECT_FALSE(restored.isValid());
    EXPECT_EQ(0, m_pSections->openSection());
    EXPECT_EQ(QStringList({"Library", "Playlists", "Folder A"}),
            m_pSections->breadcrumb(0)->labels());
    EXPECT_FALSE(m_pSections->selectedIndex().isValid());
}

TEST_F(DrillInSidebarSectionsTest, RestoringADeletedFolderOpensTheLevelAboveIt) {
    const QModelIndex restored = m_pSections->restoreState(libraryState(
            {step("playlist", "Playlists", 2), step("node:77", "Folder Gone", 0),
                    step("node:2", "House", 0)}));

    EXPECT_FALSE(restored.isValid());
    EXPECT_EQ(0, m_pSections->openSection());
    EXPECT_EQ(QStringList({"Library", "Playlists"}), m_pSections->breadcrumb(0)->labels());
    EXPECT_FALSE(m_pSections->selectedIndex().isValid());
}

TEST_F(DrillInSidebarSectionsTest, RestoringAGoneFeatureOpensTheLibraryRoot) {
    const QModelIndex restored = m_pSections->restoreState(
            libraryState({step("gone", "Gone", 9), step("x", "X", 0)}));

    EXPECT_FALSE(restored.isValid());
    EXPECT_EQ(0, m_pSections->openSection());
    EXPECT_EQ(QStringList({"Library"}), m_pSections->breadcrumb(0)->labels());
}

TEST_F(DrillInSidebarSectionsTest, RestoringAStickPathGivesTheOverviewAndOpensNoStick) {
    SidebarState state;
    state.sectionKey = QStringLiteral("E:/");
    state.path = SidebarPath::fromIndex(
            find({"Rekordbox", "STICK_A", "Lists", "Set 1"}), QModelIndex(), sectionsKey);
    QSignalSpy opened(m_pSections.get(), &SidebarSections::openSectionChanged);

    EXPECT_FALSE(m_pSections->restoreState(state).isValid());
    EXPECT_EQ(-1, m_pSections->openSection());
    EXPECT_EQ(0, opened.count());
    EXPECT_FALSE(m_pSections->selectedIndex().isValid());
}

TEST_F(DrillInSidebarSectionsTest, RestoringAnUnknownSectionKeyGivesTheOverview) {
    SidebarState state;
    state.sectionKey = QStringLiteral("junk");
    state.path = SidebarPath({step("playlist", "Playlists", 2)});

    EXPECT_FALSE(m_pSections->restoreState(state).isValid());
    EXPECT_EQ(-1, m_pSections->openSection());
}

TEST_F(DrillInSidebarSectionsTest, ARestoredPathEndsAtAStopKey) {
    const QModelIndex restored = m_pSections->restoreState(
            libraryState({step("crates", "Crates", 3), step("c1", "Crate X", 0)}),
            {QStringLiteral("crates")});

    EXPECT_FALSE(restored.isValid());
    EXPECT_EQ(0, m_pSections->openSection());
    EXPECT_EQ(QStringLiteral("Crates"), m_pSections->breadcrumb(0)->labels().last());
    EXPECT_FALSE(m_pSections->selectedIndex().isValid());
}

// End of AI-generated text.
