// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
// Slice 7b: the drill-in sidebar opens where the DJ left it. Real
// WDrillSidebar + SidebarModel + fake features; a restart is a second widget
// on the same config and new features (rows picked by label).

#include <gtest/gtest.h>

#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QListView>
#include <QSignalSpy>
#include <QTest>
#include <QToolButton>
#include <functional>
#include <memory>

#include "library/libraryfeature.h"
#include "library/sidebar/sidebarbreadcrumb.h"
#include "library/sidebar/sidebarknob.h"
#include "library/sidebar/sidebarpages.h"
#include "library/sidebar/sidebarsections.h"
#include "library/sidebar/sidebarstate.h"
#include "library/sidebarmodel.h"
#include "library/treeitem.h"
#include "library/treeitemmodel.h"
#include "test/mixxxtest.h"
#include "util/parented_ptr.h"
#include "widget/wdrillsidebar.h"

namespace {

const QString kNotReadMarker = QStringLiteral("::isRecordboxDevice::");

/// A Library feature whose tree a function builds; it records what the
/// sidebar activates.
class FakeTreeFeature : public LibraryFeature {
  public:
    FakeTreeFeature(UserSettingsPointer pConfig,
            const QString& key,
            const QString& title,
            const std::function<void(TreeItem*)>& build)
            : LibraryFeature(nullptr, std::move(pConfig), key),
              m_title(title),
              m_pModel(make_parented<TreeItemModel>(this)) {
        std::unique_ptr<TreeItem> pRoot = TreeItem::newRoot(this);
        build(pRoot.get());
        m_pModel->setRootItem(std::move(pRoot));
    }

    QVariant title() override {
        return m_title;
    }
    TreeItemModel* sidebarModel() const override {
        return m_pModel;
    }
    void activate() override {
        m_activated.append(m_title);
    }
    void activateChild(const QModelIndex& index) override {
        m_activated.append(index.data(Qt::DisplayRole).toString());
    }

    QStringList m_activated;

  private:
    QString m_title;
    parented_ptr<TreeItemModel> m_pModel;
};

/// What the playlists feature holds at a start.
struct Layout {
    bool folderA = true;
    bool list2 = true;
};

/// One app start: the features, the sidebar model and the widget.
///   Tracks (tracks)
///   Playlists (playlist) > Folder A (node:A) > List 1 (node:1), List 2 (node:2)
///                        > Warmup (node:W)
///   Computer (computer) > C: (C:/) > Music (C:/Music)
///   Rekordbox (rekordbox) > STICK_A {E:/} > Lists (p:1) > Set 1 (p:2)
///   Categories model: Categories (categories) > Artist (artist) > Air (air)
class Start {
  public:
    Start(UserSettingsPointer pConfig, Layout layout) {
        m_pTracks = std::make_unique<FakeTreeFeature>(
                pConfig, QStringLiteral("tracks"), QStringLiteral("Tracks"), [](TreeItem*) {});
        m_pPlaylists = std::make_unique<FakeTreeFeature>(pConfig,
                QStringLiteral("playlist"),
                QStringLiteral("Playlists"),
                [layout](TreeItem* pRoot) {
                    if (layout.folderA) {
                        TreeItem* pFolder = pRoot->appendChild(
                                QStringLiteral("Folder A"), QStringLiteral("node:A"));
                        pFolder->appendChild(QStringLiteral("List 1"), QStringLiteral("node:1"));
                        if (layout.list2) {
                            pFolder->appendChild(
                                    QStringLiteral("List 2"), QStringLiteral("node:2"));
                        }
                    }
                    pRoot->appendChild(QStringLiteral("Warmup"), QStringLiteral("node:W"));
                });
        m_pComputer = std::make_unique<FakeTreeFeature>(pConfig,
                QStringLiteral("computer"),
                QStringLiteral("Computer"),
                [](TreeItem* pRoot) {
                    TreeItem* pDrive =
                            pRoot->appendChild(QStringLiteral("C:"), QStringLiteral("C:/"));
                    pDrive->appendChild(QStringLiteral("Music"), QStringLiteral("C:/Music"));
                });
        m_pRekordbox = std::make_unique<FakeTreeFeature>(pConfig,
                QStringLiteral("rekordbox"),
                QStringLiteral("Rekordbox"),
                [](TreeItem* pRoot) {
                    TreeItem* pStick = pRoot->appendChild(QStringLiteral("STICK_A"),
                            QVariant(QStringList{QStringLiteral("E:/"), kNotReadMarker}));
                    TreeItem* pLists =
                            pStick->appendChild(QStringLiteral("Lists"), QStringLiteral("p:1"));
                    pLists->appendChild(QStringLiteral("Set 1"), QStringLiteral("p:2"));
                });
        m_pCategories = std::make_unique<FakeTreeFeature>(pConfig,
                QStringLiteral("categories"),
                QStringLiteral("Categories"),
                [](TreeItem* pRoot) {
                    TreeItem* pArtist =
                            pRoot->appendChild(QStringLiteral("Artist"), QStringLiteral("artist"));
                    pArtist->appendChild(QStringLiteral("Air"), QStringLiteral("air"));
                });
        m_pModel = std::make_unique<SidebarModel>();
        m_pModel->addLibraryFeature(m_pTracks.get());
        m_pModel->addLibraryFeature(m_pPlaylists.get());
        m_pModel->addLibraryFeature(m_pComputer.get());
        m_pModel->addLibraryFeature(m_pRekordbox.get());
        m_pCategoriesModel = std::make_unique<SidebarModel>();
        m_pCategoriesModel->addLibraryFeature(m_pCategories.get());

        m_pSidebar = std::make_unique<WDrillSidebar>();
        m_pSidebar->setPinnedPlaylists(nullptr, pConfig);
        m_pSidebar->setSidebarModel(m_pModel.get());
        m_pSidebar->setCategoriesModel(m_pCategoriesModel.get());
        m_pSidebar->setStateConfig(pConfig);
        m_pSidebar->setSlideDurationMs(0);
        m_pSidebar->resize(300, 600);
        m_pSidebar->show();
        settle();
    }

    ~Start() {
        m_pSidebar.reset();
        m_pCategoriesModel.reset();
        m_pModel.reset();
    }

    static void settle() {
        for (int i = 0; i < 5; ++i) {
            QCoreApplication::processEvents();
        }
    }

    /// Waits until a debounced save is written.
    static void waitForSave() {
        QTest::qWait(kSidebarStateSaveDelayMs + 200);
    }

    static QModelIndex findIn(const SidebarModel& model, const QStringList& labels) {
        QModelIndex parent;
        for (const QString& label : labels) {
            QModelIndex found;
            for (int row = 0; row < model.rowCount(parent); ++row) {
                const QModelIndex child = model.index(row, 0, parent);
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

    QModelIndex find(const QStringList& labels) const {
        return findIn(*m_pModel, labels);
    }
    QModelIndex findCategory(const QStringList& labels) const {
        return findIn(*m_pCategoriesModel, labels);
    }

    /// The start selection of the app (Library selects Tracks at start).
    void selectStartView() {
        m_pSidebar->selectIndex(find({"Tracks"}));
        settle();
    }

    WDrillSidebar& sidebar() {
        return *m_pSidebar;
    }
    const SidebarSections& sections() const {
        return *m_pSidebar->sections();
    }

  private:
    std::unique_ptr<FakeTreeFeature> m_pTracks;
    std::unique_ptr<FakeTreeFeature> m_pPlaylists;
    std::unique_ptr<FakeTreeFeature> m_pComputer;
    std::unique_ptr<FakeTreeFeature> m_pRekordbox;
    std::unique_ptr<FakeTreeFeature> m_pCategories;
    std::unique_ptr<SidebarModel> m_pModel;
    std::unique_ptr<SidebarModel> m_pCategoriesModel;
    std::unique_ptr<WDrillSidebar> m_pSidebar;
};

QStringList keysOf(const SidebarPath& path) {
    QStringList keys;
    for (const auto& step : path.steps()) {
        keys.append(step.key);
    }
    return keys;
}

QStringList labelsOf(const QList<QVariant>& clickedArguments) {
    QStringList labels;
    for (const auto& argument : clickedArguments) {
        labels.append(argument.value<QModelIndex>().data(Qt::DisplayRole).toString());
    }
    return labels;
}

QStringList clickedLabels(const QSignalSpy& spy) {
    QStringList labels;
    for (const auto& arguments : spy) {
        labels.append(labelsOf(arguments));
    }
    return labels;
}

} // namespace

class DrillInSidebarRestoreTest : public MixxxTest {
  protected:
    SidebarState savedState() const {
        return decodeSidebarState(m_pStateConfig->getValueString(kSidebarPathConfigKey));
    }

    /// A first start where the DJ opens List 2, then the app closes.
    void leaveOnList2() {
        Start first(m_pStateConfig, Layout{});
        first.selectStartView();
        first.sidebar().selectIndex(first.find({"Playlists", "Folder A", "List 2"}));
        Start::waitForSave();
        ASSERT_EQ(QStringList({"playlist", "node:A", "node:2"}), keysOf(savedState().path));
    }

    void saveState(const QString& sectionKey, const QList<SidebarPathStep>& steps) {
        SidebarState state;
        state.sectionKey = sectionKey;
        state.path = SidebarPath(steps);
        m_pStateConfig->setValue(kSidebarPathConfigKey, encodeSidebarState(state));
    }

    // Not MixxxTest's config: a fresh one with no saved place.
    UserSettingsPointer m_pStateConfig{new UserSettings(QString())};
};

TEST_F(DrillInSidebarRestoreTest, ANavigationIsSavedAfterTheDelay) {
    Start start(m_pStateConfig, Layout{});
    start.selectStartView();
    Start::waitForSave();

    start.sidebar().selectIndex(start.find({"Playlists", "Folder A", "List 2"}));
    // Debounced: not written at once.
    EXPECT_NE(QStringList({"playlist", "node:A", "node:2"}), keysOf(savedState().path));

    Start::waitForSave();
    const SidebarState state = savedState();
    EXPECT_EQ(SidebarSections::libraryKey(), state.sectionKey);
    EXPECT_EQ(QStringList({"playlist", "node:A", "node:2"}), keysOf(state.path));
}

TEST_F(DrillInSidebarRestoreTest, BackIsSavedAsTheOpenLevel) {
    Start start(m_pStateConfig, Layout{});
    start.selectStartView();
    start.sidebar().selectIndex(start.find({"Playlists", "Folder A", "List 2"}));
    Start::waitForSave();

    ASSERT_TRUE(start.sidebar().goBack());
    Start::waitForSave();

    EXPECT_EQ(QStringList({"playlist"}), keysOf(savedState().path));
}

TEST_F(DrillInSidebarRestoreTest, ARestartOpensTheSavedListAfterTheStartSelection) {
    leaveOnList2();

    Start second(m_pStateConfig, Layout{});
    QSignalSpy clicked(&second.sidebar(), &WDrillSidebar::clicked);
    second.selectStartView();
    clicked.clear();

    second.sidebar().restoreSavedState();
    Start::settle();

    EXPECT_EQ(QStringList({"List 2"}), clickedLabels(clicked));
    EXPECT_EQ(0, second.sections().openSection());
    EXPECT_EQ(QStringList({"Library", "Playlists", "Folder A"}),
            second.sections().breadcrumb(0)->labels());
    EXPECT_EQ(QStringLiteral("List 2"),
            second.sections().selectedIndex().data(Qt::DisplayRole).toString());

    // Only once.
    second.sidebar().restoreSavedState();
    Start::settle();
    EXPECT_EQ(1, clicked.count());
}

// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
// The saved list is gone: its folder opens and the track list shows the
// folder (one click on it), not the Tracks item of the start selection; the
// same as a switch from the Categories page.
TEST_F(DrillInSidebarRestoreTest, ADeletedListOpensAndShowsItsFolder) {
    leaveOnList2();

    Start second(m_pStateConfig, Layout{true, false});
    QSignalSpy clicked(&second.sidebar(), &WDrillSidebar::clicked);
    second.selectStartView();
    clicked.clear();

    second.sidebar().restoreSavedState();
    Start::settle();

    EXPECT_EQ(QStringList({"Folder A"}), clickedLabels(clicked));
    EXPECT_EQ(0, second.sections().openSection());
    EXPECT_EQ(QStringList({"Library", "Playlists", "Folder A"}),
            second.sections().breadcrumb(0)->labels());
    EXPECT_EQ(-1, second.sections().selectedRow());
    // The restore does not overwrite the saved place.
    Start::waitForSave();
    EXPECT_EQ(QStringList({"playlist", "node:A", "node:2"}), keysOf(savedState().path));
}

TEST_F(DrillInSidebarRestoreTest, ADeletedFolderOpensAndShowsPlaylists) {
    leaveOnList2();

    Start second(m_pStateConfig, Layout{false, false});
    QSignalSpy clicked(&second.sidebar(), &WDrillSidebar::clicked);
    second.selectStartView();
    clicked.clear();

    second.sidebar().restoreSavedState();
    Start::settle();

    EXPECT_EQ(QStringList({"Playlists"}), clickedLabels(clicked));
    EXPECT_EQ(0, second.sections().openSection());
    EXPECT_EQ(QStringList({"Library", "Playlists"}), second.sections().breadcrumb(0)->labels());
}

// A list picked by a right-click (for its menu) shows its tracks before the
// menu opens and is the saved place, as a list picked by a left click.
TEST_F(DrillInSidebarRestoreTest, ARightClickedListShowsItsTracksAndIsSaved) {
    Start start(m_pStateConfig, Layout{});
    start.selectStartView();
    start.sidebar().selectIndex(start.find({"Playlists", "Folder A", "List 1"}));
    Start::waitForSave();
    ASSERT_EQ(QStringList({"playlist", "node:A", "node:1"}), keysOf(savedState().path));

    // The list of the open level and its row "List 2".
    QListView* pList = nullptr;
    QModelIndex row;
    for (QListView* pView : start.sidebar().findChildren<QListView*>()) {
        if (!pView->isVisible() || !pView->model()) {
            continue;
        }
        for (int i = 0; i < pView->model()->rowCount(); ++i) {
            const QModelIndex index = pView->model()->index(i, 0);
            if (index.data(Qt::DisplayRole).toString() == QStringLiteral("List 2")) {
                pList = pView;
                row = index;
            }
        }
    }
    ASSERT_NE(nullptr, pList);
    // The signals in their order: the track list first, then the menu.
    QStringList order;
    QObject::connect(&start.sidebar(),
            &WDrillSidebar::clicked,
            &start.sidebar(),
            [&order](const QModelIndex& index) {
                order.append(QStringLiteral("clicked ") +
                        index.data(Qt::DisplayRole).toString());
            });
    QObject::connect(&start.sidebar(),
            &WDrillSidebar::rightClicked,
            &start.sidebar(),
            [&order](const QPoint&, const QModelIndex& index) {
                order.append(QStringLiteral("rightClicked ") +
                        index.data(Qt::DisplayRole).toString());
            });
    const QPoint pos = pList->visualRect(row).center();
    QTest::mousePress(pList->viewport(), Qt::RightButton, {}, pos);
    QTest::mouseRelease(pList->viewport(), Qt::RightButton, {}, pos);
    QContextMenuEvent menuEvent(
            QContextMenuEvent::Mouse, pos, pList->viewport()->mapToGlobal(pos));
    QCoreApplication::sendEvent(pList->viewport(), &menuEvent);
    Start::settle();
    // The list shows its tracks (as a left click and as the tree sidebar),
    // then the menu opens.
    EXPECT_EQ(QStringList({QStringLiteral("clicked List 2"),
                      QStringLiteral("rightClicked List 2")}),
            order);
    EXPECT_EQ(QStringLiteral("List 2"),
            start.sections().selectedIndex().data(Qt::DisplayRole).toString());

    Start::waitForSave();
    EXPECT_EQ(QStringList({"playlist", "node:A", "node:2"}), keysOf(savedState().path));
}

// A right-click on a folder shows its content (the tracks of all its lists, as
// the tree sidebar shows for a folder), then the menu. The folder does not open
// and the saved place does not change.
TEST_F(DrillInSidebarRestoreTest, ARightClickedFolderShowsItsContentAndIsNotSaved) {
    Start start(m_pStateConfig, Layout{});
    start.selectStartView();
    start.sidebar().selectIndex(start.find({"Playlists", "Warmup"}));
    Start::waitForSave();
    ASSERT_EQ(QStringList({"playlist", "node:W"}), keysOf(savedState().path));

    QListView* pList = nullptr;
    QModelIndex row;
    for (QListView* pView : start.sidebar().findChildren<QListView*>()) {
        if (!pView->isVisible() || !pView->model()) {
            continue;
        }
        for (int i = 0; i < pView->model()->rowCount(); ++i) {
            const QModelIndex index = pView->model()->index(i, 0);
            if (index.data(Qt::DisplayRole).toString() == QStringLiteral("Folder A")) {
                pList = pView;
                row = index;
            }
        }
    }
    ASSERT_NE(nullptr, pList);
    QStringList order;
    QObject::connect(&start.sidebar(),
            &WDrillSidebar::clicked,
            &start.sidebar(),
            [&order](const QModelIndex& index) {
                order.append(QStringLiteral("clicked ") +
                        index.data(Qt::DisplayRole).toString());
            });
    QObject::connect(&start.sidebar(),
            &WDrillSidebar::rightClicked,
            &start.sidebar(),
            [&order](const QPoint&, const QModelIndex& index) {
                order.append(QStringLiteral("rightClicked ") +
                        index.data(Qt::DisplayRole).toString());
            });
    const QPoint pos = pList->visualRect(row).center();
    QTest::mousePress(pList->viewport(), Qt::RightButton, {}, pos);
    QTest::mouseRelease(pList->viewport(), Qt::RightButton, {}, pos);
    QContextMenuEvent menuEvent(
            QContextMenuEvent::Mouse, pos, pList->viewport()->mapToGlobal(pos));
    QCoreApplication::sendEvent(pList->viewport(), &menuEvent);
    Start::waitForSave();
    // The feature gets the folder (it shows the tracks of all its lists),
    // then the menu opens.
    EXPECT_EQ(QStringList({QStringLiteral("clicked Folder A"),
                      QStringLiteral("rightClicked Folder A")}),
            order);
    EXPECT_EQ(QStringList({"Library", "Playlists"}), start.sections().breadcrumb(0)->labels());
    EXPECT_EQ(QStringList({"playlist", "node:W"}), keysOf(savedState().path));
}
// End of AI-generated text.

TEST_F(DrillInSidebarRestoreTest, AStickPathGivesTheOverviewAndReadsNoStick) {
    saveState(QStringLiteral("E:/"),
            {{QStringLiteral("p:1"), QStringLiteral("Lists"), 0},
                    {QStringLiteral("p:2"), QStringLiteral("Set 1"), 0}});

    Start start(m_pStateConfig, Layout{});
    QSignalSpy clicked(&start.sidebar(), &WDrillSidebar::clicked);
    QSignalSpy expanded(&start.sidebar(), &WDrillSidebar::expanded);
    start.selectStartView();
    clicked.clear();
    expanded.clear();

    start.sidebar().restoreSavedState();
    Start::settle();

    EXPECT_EQ(-1, start.sections().openSection());
    EXPECT_EQ(0, clicked.count());
    EXPECT_EQ(0, expanded.count());
    // The restore itself does not overwrite the saved place.
    EXPECT_EQ(QStringLiteral("E:/"), savedState().sectionKey);
}

TEST_F(DrillInSidebarRestoreTest, AComputerPathStopsAtTheComputerRoot) {
    saveState(SidebarSections::libraryKey(),
            {{QStringLiteral("computer"), QStringLiteral("Computer"), 2},
                    {QStringLiteral("C:/"), QStringLiteral("C:"), 0},
                    {QStringLiteral("C:/Music"), QStringLiteral("Music"), 0}});

    Start start(m_pStateConfig, Layout{});
    QSignalSpy clicked(&start.sidebar(), &WDrillSidebar::clicked);
    QSignalSpy expanded(&start.sidebar(), &WDrillSidebar::expanded);
    start.selectStartView();
    clicked.clear();
    expanded.clear();

    start.sidebar().restoreSavedState();
    Start::settle();

    EXPECT_EQ(0, clicked.count());
    EXPECT_EQ(0, expanded.count());
    EXPECT_EQ(0, start.sections().openSection());
    EXPECT_EQ(QStringLiteral("Computer"), start.sections().breadcrumb(0)->labels().last());
    EXPECT_EQ(-1, start.sections().selectedRow());
}

TEST_F(DrillInSidebarRestoreTest, JunkTextGivesTheOverview) {
    m_pStateConfig->setValue(kSidebarPathConfigKey, QStringLiteral("junk"));

    Start start(m_pStateConfig, Layout{});
    QSignalSpy clicked(&start.sidebar(), &WDrillSidebar::clicked);
    start.selectStartView();
    clicked.clear();

    start.sidebar().restoreSavedState();
    Start::settle();

    EXPECT_EQ(-1, start.sections().openSection());
    EXPECT_EQ(0, clicked.count());
}

TEST_F(DrillInSidebarRestoreTest, TheCategoriesPathIsNeitherSavedNorRestored) {
    leaveOnList2();
    const QString saved = m_pStateConfig->getValueString(kSidebarPathConfigKey);
    SidebarPages(m_pStateConfig).setPage(SidebarPages::Page::Categories);

    Start second(m_pStateConfig, Layout{});
    QSignalSpy clicked(&second.sidebar(), &WDrillSidebar::clicked);
    second.selectStartView();
    clicked.clear();
    second.sidebar().restoreSavedState();
    Start::settle();

    // The Categories page shows: no Library list is clicked behind it, and
    // the Categories page stays at its root.
    EXPECT_EQ(0, clicked.count());
    EXPECT_EQ(1, second.sections().breadcrumb(0)->labels().size());

    // A drill-in on the Categories page does not change the saved place.
    second.sidebar().selectIndex(second.findCategory({"Categories", "Artist", "Air"}));
    Start::waitForSave();
    EXPECT_EQ(saved, m_pStateConfig->getValueString(kSidebarPathConfigKey));
}

// The saved list is gone and the app starts on the Categories page: the
// Library page shows the nearest step of the saved place (as a start on the
// Library page does), not the Tracks level of the start selection.
TEST_F(DrillInSidebarRestoreTest, ADeletedListBehindTheCategoriesPageOpensItsFolder) {
    leaveOnList2();
    SidebarPages(m_pStateConfig).setPage(SidebarPages::Page::Categories);

    Start second(m_pStateConfig, Layout{true, false});
    QSignalSpy clicked(&second.sidebar(), &WDrillSidebar::clicked);
    second.selectStartView();
    second.sidebar().restoreSavedState();
    Start::settle();
    clicked.clear();

    QToolButton* pLibraryButton = nullptr;
    for (QToolButton* pButton : second.sidebar().findChildren<QToolButton*>(
                 QStringLiteral("SidebarPageButton"))) {
        if (pButton->text() == QStringLiteral("Library")) {
            pLibraryButton = pButton;
        }
    }
    ASSERT_NE(nullptr, pLibraryButton);
    QTest::mouseClick(pLibraryButton, Qt::LeftButton);
    Start::settle();
    SidebarPages* pPages = second.sidebar().findChild<SidebarPages*>();
    ASSERT_NE(nullptr, pPages);
    ASSERT_EQ(SidebarPages::Page::Library, pPages->page());

    EXPECT_EQ(0, second.sections().openSection());
    EXPECT_EQ(QStringList({"Library", "Playlists", "Folder A"}),
            second.sections().breadcrumb(0)->labels());
    EXPECT_EQ(-1, second.sections().selectedRow());
    // The track list shows the open folder, not the Tracks item.
    EXPECT_EQ(QStringList({"Folder A"}), clickedLabels(clicked));
}

// A mouse click on the Categories page button, then a mouse click on Artist
// (a drill-in): the focus is on the list and a knob press acts on the open
// level, as after a drill-in by the knob; the Library page does not open.
TEST_F(DrillInSidebarRestoreTest, AKnobPressAfterAMouseDrillInStaysOnTheCategoriesPage) {
    Start start(m_pStateConfig, Layout{});
    start.selectStartView();
    QToolButton* pCategoriesButton = nullptr;
    for (QToolButton* pButton : start.sidebar().findChildren<QToolButton*>(
                 QStringLiteral("SidebarPageButton"))) {
        if (pButton->text() == QStringLiteral("Categories")) {
            pCategoriesButton = pButton;
        }
    }
    ASSERT_NE(nullptr, pCategoriesButton);
    QTest::mouseClick(pCategoriesButton, Qt::LeftButton);
    Start::settle();
    SidebarPages* pPages = start.sidebar().findChild<SidebarPages*>();
    ASSERT_NE(nullptr, pPages);
    ASSERT_EQ(SidebarPages::Page::Categories, pPages->page());

    QListView* pList = nullptr;
    QModelIndex artist;
    for (QListView* pView : start.sidebar().findChildren<QListView*>()) {
        if (!pView->isVisible() || !pView->model()) {
            continue;
        }
        for (int row = 0; row < pView->model()->rowCount(); ++row) {
            const QModelIndex index = pView->model()->index(row, 0);
            if (index.data(Qt::DisplayRole).toString() == QStringLiteral("Artist")) {
                pList = pView;
                artist = index;
            }
        }
    }
    ASSERT_NE(nullptr, pList);
    QTest::mouseClick(pList->viewport(),
            Qt::LeftButton,
            Qt::NoModifier,
            pList->visualRect(artist).center());
    Start::settle();
    ASSERT_EQ(QStringList({"Categories", "Artist"}), start.sections().breadcrumb(0)->labels());
    // The list has the key focus, not a page button.
    EXPECT_EQ(pList, start.sidebar().focusWidget());
    ASSERT_NE(nullptr, start.sidebar().knob());
    EXPECT_EQ(QStringLiteral("Air"), start.sidebar().knob()->cursor().label);

    start.sidebar().activateCursor();
    Start::settle();
    EXPECT_EQ(SidebarPages::Page::Categories, pPages->page());
    EXPECT_EQ(QStringList({"Categories", "Artist"}), start.sections().breadcrumb(0)->labels());
}

// End of AI-generated text.
