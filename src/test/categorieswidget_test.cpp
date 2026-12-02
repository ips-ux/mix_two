// AI-generated (Claude Code). Start of AI-generated text.
// The Categories page through the real drill-in sidebar widget: a mouse
// click, a double click and a knob press go the way the app sends them
// (WDrillSidebar -> SidebarModel -> the feature), not to the feature
// directly. Also the look fixes of the same round: greyed later
// categories, back to the Library page, the page icon, the Confirm
// Deletion buttons.

#include <gtest/gtest.h>

#include <QAbstractButton>
#include <QApplication>
#include <QCoreApplication>
#include <QFile>
#include <QIcon>
#include <QItemSelectionModel>
#include <QLabel>
#include <QListView>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QSignalSpy>
#include <QSqlError>
#include <QSqlQuery>
#include <QTest>
#include <QToolButton>
#include <memory>
#include <vector>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "library/categories/categoriesfeature.h"
#include "library/categories/categorieslist.h"
#include "library/categories/drillfilter.h"
#include "library/categories/wcategorieslist.h"
#include "library/library_prefs.h"
#include "library/libraryfeature.h"
#include "library/sidebarmodel.h"
#include "library/treeitem.h"
#include "library/treeitemmodel.h"
#include "test/librarytest.h"
#include "track/keyutils.h"
#include "track/track.h"
#include "util/parented_ptr.h"
#include "widget/wdrillsidebar.h"

namespace {

/// A Library feature with a flat list of lists; it records what the
/// sidebar activates.
class FakeListsFeature : public LibraryFeature {
  public:
    FakeListsFeature(UserSettingsPointer pConfig,
            const QString& key,
            const QString& title,
            const QStringList& lists)
            : LibraryFeature(nullptr, std::move(pConfig), key),
              m_title(title),
              m_pModel(make_parented<TreeItemModel>(this)) {
        std::unique_ptr<TreeItem> pRoot = TreeItem::newRoot(this);
        for (const QString& list : lists) {
            pRoot->appendChild(list, QString(QStringLiteral("node:") + list));
        }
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

    /// Makes the rows again, as a playlist feature does after a delete.
    void setLists(const QStringList& lists) {
        m_pModel->removeRows(0, m_pModel->rowCount());
        std::vector<std::unique_ptr<TreeItem>> rows;
        for (const QString& list : lists) {
            rows.push_back(std::make_unique<TreeItem>(list, QString(QStringLiteral("node:") + list)));
        }
        m_pModel->insertTreeItemRows(std::move(rows), 0);
    }

    QStringList m_activated;

  private:
    QString m_title;
    parented_ptr<TreeItemModel> m_pModel;
};

} // namespace

class CategoriesWidgetTest : public LibraryTest {
  protected:
    void SetUp() override {
        LibraryTest::SetUp();
        if (!ControlObject::exists(mixxx::library::prefs::kKeyNotationConfigKey)) {
            m_pKeyNotationControl = std::make_unique<ControlObject>(
                    mixxx::library::prefs::kKeyNotationConfigKey);
        }
        makeTrack(1, QStringLiteral("Daft Punk"), QStringLiteral("Discovery"), QStringLiteral("House"));
        makeTrack(2, QStringLiteral("Daft Punk"), QStringLiteral("Homework"), QStringLiteral("House"));
        makeTrack(3, QStringLiteral("Air"), QStringLiteral("Moon Safari"), QStringLiteral("Downtempo"));

        m_pConfig = UserSettingsPointer(new UserSettings(QString()));
        m_pCategories = std::make_unique<CategoriesFeature>(
                nullptr, m_pConfig, internalCollection()->database());
        m_pTracks = std::make_unique<FakeListsFeature>(
                m_pConfig, QStringLiteral("tracks"), QStringLiteral("Tracks"), QStringList());
        m_pPlaylists = std::make_unique<FakeListsFeature>(m_pConfig,
                QStringLiteral("playlist"),
                QStringLiteral("Playlists"),
                QStringList{QStringLiteral("List A"), QStringLiteral("List B")});
        m_pLibraryModel = std::make_unique<SidebarModel>();
        m_pLibraryModel->addLibraryFeature(m_pTracks.get());
        m_pLibraryModel->addLibraryFeature(m_pPlaylists.get());
        m_pCategoriesModel = std::make_unique<SidebarModel>();
        m_pCategoriesModel->addLibraryFeature(m_pCategories.get());

        m_pSidebar = std::make_unique<WDrillSidebar>();
        m_pSidebar->setPinnedPlaylists(nullptr, m_pConfig);
        m_pSidebar->setSidebarModel(m_pLibraryModel.get());
        m_pSidebar->setCategoriesModel(m_pCategoriesModel.get());
        m_pSidebar->setSlideDurationMs(0);
        // As Library::bindSidebarWidget does: each index goes to its model.
        QObject::connect(m_pSidebar.get(),
                &WDrillSidebar::clicked,
                m_pSidebar.get(),
                [this](const QModelIndex& index) {
                    modelOf(index)->clicked(index);
                });
        QObject::connect(m_pSidebar.get(),
                &WDrillSidebar::expanded,
                m_pSidebar.get(),
                [this](const QModelIndex& index) {
                    modelOf(index)->doubleClicked(index);
                });
        m_pSidebar->resize(300, 600);
        m_pSidebar->show();
        settle();
    }

    void TearDown() override {
        m_pSidebar.reset();
        m_pCategoriesModel.reset();
        m_pLibraryModel.reset();
        m_pPlaylists.reset();
        m_pTracks.reset();
        m_pCategories.reset();
        m_pKeyNotationControl.reset();
        LibraryTest::TearDown();
    }

    SidebarModel* modelOf(const QModelIndex& index) const {
        return index.model() == m_pCategoriesModel.get() ? m_pCategoriesModel.get()
                                                          : m_pLibraryModel.get();
    }

    void makeTrack(int n, const QString& artist, const QString& album, const QString& genre) {
        const QString target = getTestDataDir().filePath(QStringLiteral("w%1.wav").arg(n));
        ASSERT_TRUE(QFile::copy(getTestDir().filePath(QStringLiteral("sine-30.wav")), target));
        TrackId trackId;
        {
            const TrackPointer pTrack = getOrAddTrackByLocation(target);
            ASSERT_TRUE(pTrack);
            trackId = pTrack->getId();
        }
        QSqlQuery query(internalCollection()->database());
        query.prepare(QStringLiteral(
                "UPDATE library SET artist=:artist, album=:album, genre=:genre WHERE id=:id"));
        query.bindValue(QStringLiteral(":artist"), artist);
        query.bindValue(QStringLiteral(":album"), album);
        query.bindValue(QStringLiteral(":genre"), genre);
        query.bindValue(QStringLiteral(":id"), trackId.toVariant());
        ASSERT_TRUE(query.exec()) << query.lastError().text().toStdString();
    }

    static void settle() {
        for (int i = 0; i < 5; ++i) {
            QCoreApplication::processEvents();
        }
    }

    QListView* list() const {
        return m_pSidebar->listView();
    }

    QStringList labels() const {
        QStringList labels;
        QListView* pList = list();
        if (!pList || !pList->model()) {
            return labels;
        }
        for (int row = 0; row < pList->model()->rowCount(); ++row) {
            labels.append(pList->model()->index(row, 0).data(Qt::DisplayRole).toString());
        }
        return labels;
    }

    QModelIndex rowIndex(const QString& label) const {
        QListView* pList = list();
        for (int row = 0; pList && row < pList->model()->rowCount(); ++row) {
            const QModelIndex index = pList->model()->index(row, 0);
            if (index.data(Qt::DisplayRole).toString() == label) {
                return index;
            }
        }
        return QModelIndex();
    }

    /// A mouse click (or double click) on the row with `label`.
    void clickRow(const QString& label, bool doubleClick = false) {
        const QModelIndex index = rowIndex(label);
        ASSERT_TRUE(index.isValid()) << label.toStdString() << " in "
                                     << labels().join(QStringLiteral(" | ")).toStdString();
        const QPoint pos = list()->visualRect(index).center();
        if (doubleClick) {
            // As the system sends a double click: press, release, then the
            // double click event and a release.
            QWidget* pViewport = list()->viewport();
            QTest::mousePress(pViewport, Qt::LeftButton, Qt::NoModifier, pos);
            QTest::mouseRelease(pViewport, Qt::LeftButton, Qt::NoModifier, pos);
            settle();
            QTest::mouseDClick(pViewport, Qt::LeftButton, Qt::NoModifier, pos);
        } else {
            QTest::mouseClick(list()->viewport(), Qt::LeftButton, Qt::NoModifier, pos);
        }
        settle();
    }

    void showPage(const QString& label) {
        const auto buttons =
                m_pSidebar->findChildren<QToolButton*>(QStringLiteral("SidebarPageButton"));
        for (auto* pButton : buttons) {
            if (pButton->text() == label) {
                pButton->click();
                settle();
                return;
            }
        }
        ADD_FAILURE() << "no page button " << label.toStdString();
    }

    std::unique_ptr<ControlObject> m_pKeyNotationControl;
    UserSettingsPointer m_pConfig;
    std::unique_ptr<CategoriesFeature> m_pCategories;
    std::unique_ptr<FakeListsFeature> m_pTracks;
    std::unique_ptr<FakeListsFeature> m_pPlaylists;
    std::unique_ptr<SidebarModel> m_pLibraryModel;
    std::unique_ptr<SidebarModel> m_pCategoriesModel;
    std::unique_ptr<WDrillSidebar> m_pSidebar;
};

TEST_F(CategoriesWidgetTest, AClickOnArtistDrillsInAndAClickOnAnArtistPicksIt) {
    showPage(QStringLiteral("Categories"));
    ASSERT_TRUE(labels().contains(QStringLiteral("Artist")));

    clickRow(QStringLiteral("Artist"));
    EXPECT_EQ(QStringList({QStringLiteral("Air"), QStringLiteral("Daft Punk")}), labels());

    clickRow(QStringLiteral("Daft Punk"));
    EXPECT_EQ(DrillFilter().append(CategoryField::Artist, QStringLiteral("Daft Punk")),
            m_pCategories->currentDrillFilter());
    EXPECT_EQ(QStringList({QStringLiteral("Discovery"), QStringLiteral("Homework")}), labels());
}

TEST_F(CategoriesWidgetTest, ADoubleClickOnGenreDrillsIn) {
    showPage(QStringLiteral("Categories"));
    clickRow(QStringLiteral("Genre"), true);
    EXPECT_TRUE(labels().contains(QStringLiteral("House")))
            << labels().join(QStringLiteral(" | ")).toStdString();
    EXPECT_TRUE(labels().contains(QStringLiteral("Downtempo")));
}

// AI-generated (Claude Code). Start of AI-generated text.
// The first click of a double click drills in; the second one lands on the
// next level and must not pick the row under the pointer there. The events
// come as the system sends them: press, release, double click, release.
TEST_F(CategoriesWidgetTest, TheSecondClickOfADoubleClickPicksNothingOnTheNextLevel) {
    // Artist is the third row, so the next level needs three rows for the
    // pointer to meet one; a third artist gives it that.
    makeTrack(9, QStringLiteral("Zomby"), QStringLiteral("Dedication"), QStringLiteral("Dubstep"));
    showPage(QStringLiteral("Categories"));
    const QModelIndex artist = rowIndex(QStringLiteral("Artist"));
    ASSERT_TRUE(artist.isValid());
    const QPoint pos = list()->visualRect(artist).center();
    QWidget* pViewport = list()->viewport();
    QTest::mousePress(pViewport, Qt::LeftButton, Qt::NoModifier, pos);
    QTest::mouseRelease(pViewport, Qt::LeftButton, Qt::NoModifier, pos);
    settle();
    const DrillFilter drilled = m_pCategories->currentDrillFilter();
    ASSERT_EQ(QStringList({QStringLiteral("Air"), QStringLiteral("Daft Punk"), QStringLiteral("Zomby")}),
            labels());
    // The next level has a row under the pointer.
    ASSERT_TRUE(list()->indexAt(pos).isValid());

    const QPointF global = pViewport->mapToGlobal(QPointF(pos));
    QMouseEvent doubleClick(QEvent::MouseButtonDblClick,
            QPointF(pos),
            global,
            Qt::LeftButton,
            Qt::LeftButton,
            Qt::NoModifier);
    QApplication::sendEvent(pViewport, &doubleClick);
    QMouseEvent release(QEvent::MouseButtonRelease,
            QPointF(pos),
            global,
            Qt::LeftButton,
            Qt::NoButton,
            Qt::NoModifier);
    QApplication::sendEvent(pViewport, &release);
    settle();

    EXPECT_EQ(drilled, m_pCategories->currentDrillFilter());
    EXPECT_EQ(QStringList({QStringLiteral("Air"), QStringLiteral("Daft Punk"), QStringLiteral("Zomby")}),
            labels());

    // A later single click picks as before.
    clickRow(QStringLiteral("Daft Punk"));
    EXPECT_EQ(DrillFilter().append(CategoryField::Artist, QStringLiteral("Daft Punk")),
            m_pCategories->currentDrillFilter());
}

// BACK to the Categories root shows the categories editor, as the
// breadcrumb link "Categories" does.
TEST_F(CategoriesWidgetTest, BackToTheCategoriesRootShowsTheEditor) {
    showPage(QStringLiteral("Categories"));
    clickRow(QStringLiteral("Artist"));
    clickRow(QStringLiteral("Daft Punk"));
    QSignalSpy views(m_pCategories.get(), &LibraryFeature::switchToView);

    // One level up: still in Artist, no editor.
    EXPECT_TRUE(m_pSidebar->goBack());
    settle();
    EXPECT_TRUE(labels().contains(QStringLiteral("Air")))
            << labels().join(QStringLiteral(" | ")).toStdString();
    for (const auto& arguments : views) {
        EXPECT_NE(CategoriesFeature::kEditorViewName, arguments.at(0).toString());
    }

    // To the root: the editor.
    EXPECT_TRUE(m_pSidebar->goBack());
    settle();
    EXPECT_TRUE(labels().contains(QStringLiteral("Artist")));
    ASSERT_FALSE(views.isEmpty());
    EXPECT_EQ(CategoriesFeature::kEditorViewName, views.last().at(0).toString());
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
// A breadcrumb wider than the sidebar goes on more lines; no step is cut.
TEST_F(CategoriesWidgetTest, ALongBreadcrumbGoesOnMoreLinesAndCutsNoStep) {
    showPage(QStringLiteral("Categories"));
    clickRow(QStringLiteral("Artist"));
    clickRow(QStringLiteral("Daft Punk"));
    m_pSidebar->resize(110, 600);
    settle();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    settle();

    QList<QWidget*> steps;
    for (QWidget* pWidget : m_pSidebar->findChildren<QWidget*>()) {
        if ((pWidget->objectName() == QStringLiteral("SidebarBreadcrumbLink") ||
                    pWidget->objectName() == QStringLiteral("SidebarBreadcrumbCurrent")) &&
                pWidget->isVisible()) {
            steps.append(pWidget);
        }
    }
    ASSERT_EQ(3, steps.size());
    QWidget* pBar = steps[0]->parentWidget();
    int lines = 0;
    int lastTop = -1;
    for (QWidget* pStep : std::as_const(steps)) {
        const auto* pButton = qobject_cast<QToolButton*>(pStep);
        const auto* pLabel = qobject_cast<QLabel*>(pStep);
        const std::string text = (pButton ? pButton->text() : pLabel->text()).toStdString();
        EXPECT_GE(pStep->width(), pStep->sizeHint().width()) << text;
        EXPECT_LE(pStep->geometry().right(), pBar->width() - 1) << text;
        EXPECT_LE(pStep->geometry().bottom(), pBar->height() - 1) << text;
        if (pStep->y() != lastTop) {
            ++lines;
            lastTop = pStep->y();
        }
    }
    EXPECT_GT(lines, 1);
}
// End of AI-generated text.

TEST_F(CategoriesWidgetTest, AKnobPressOnArtistDrillsIn) {
    showPage(QStringLiteral("Categories"));
    // The cursor is on the top selection "Categories"; By Tag (Classic) and
    // By Tag come first, so three steps = Artist.
    m_pSidebar->moveCursor(3);
    m_pSidebar->activateCursor();
    settle();
    EXPECT_EQ(QStringList({QStringLiteral("Air"), QStringLiteral("Daft Punk")}), labels());
}

TEST_F(CategoriesWidgetTest, EveryCategoryIsEnabled) {
    // Categories slice 3: the last categories that were greyed (By Tag
    // (Classic), By Tag) are enabled.
    showPage(QStringLiteral("Categories"));
    for (const QString& label : labels()) {
        const QModelIndex index = rowIndex(label);
        ASSERT_TRUE(index.isValid()) << label.toStdString();
        EXPECT_TRUE(index.flags() & Qt::ItemIsEnabled) << label.toStdString();
        EXPECT_TRUE(index.flags() & Qt::ItemIsSelectable) << label.toStdString();
    }
}

TEST_F(CategoriesWidgetTest, BackToLibraryShowsTheLastListAgainAfterItsRowsWereMadeAgain) {
    clickRow(QStringLiteral("Playlists"));
    clickRow(QStringLiteral("List A"));
    ASSERT_EQ(QStringLiteral("List A"), m_pPlaylists->m_activated.value(m_pPlaylists->m_activated.size() - 1));
    showPage(QStringLiteral("Categories"));
    // A playlist is deleted while the Categories page shows.
    m_pPlaylists->setLists({QStringLiteral("List A"), QStringLiteral("List C")});
    m_pPlaylists->m_activated.clear();
    m_pTracks->m_activated.clear();

    showPage(QStringLiteral("Library"));

    EXPECT_EQ(QStringList({QStringLiteral("List A")}), m_pPlaylists->m_activated);
    EXPECT_TRUE(m_pTracks->m_activated.isEmpty());
}

TEST_F(CategoriesWidgetTest, BackToLibraryWithNoListShowsTracks) {
    showPage(QStringLiteral("Categories"));
    m_pTracks->m_activated.clear();

    showPage(QStringLiteral("Library"));

    EXPECT_EQ(QStringList({QStringLiteral("Tracks")}), m_pTracks->m_activated);
}

TEST_F(CategoriesWidgetTest, TheCategoriesIconIsInTheResources) {
    const QString path = QStringLiteral(":/images/library/ic_library_categories.svg");
    EXPECT_TRUE(QFile::exists(path));
}

TEST_F(CategoriesWidgetTest, TheConfirmDeletionButtonsTakeTheSkinRule) {
    QWidget parent;
    parent.setStyleSheet(QStringLiteral(
            "QMessageBox#ConfirmDeletion QPushButton { background-color: #2a2a2a; "
            "color: #dddd00; border: 1px solid #444; }"));
    const auto pBox = LibraryFeature::makeConfirmDeletionBox(&parent,
            QStringLiteral("Confirm Deletion"),
            QStringLiteral("Delete?"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No,
            QMessageBox::Question);
    pBox->ensurePolished();
    QAbstractButton* pYes = pBox->button(QMessageBox::Yes);
    ASSERT_NE(nullptr, pYes);
    pYes->ensurePolished();
    EXPECT_EQ(QColor(0xdd, 0xdd, 0x00), pYes->palette().color(QPalette::ButtonText));
}

// Slice 2: a number category through the same click path. The notation of
// the key labels is the DJ's (`[Library],key_notation`).
TEST_F(CategoriesWidgetTest, AClickOnKeyListsTheKeysAndAClickOnAKeyPicksIt) {
    QSqlQuery query(internalCollection()->database());
    ASSERT_TRUE(query.exec(QStringLiteral(
            "UPDATE library SET key_id=22, rating=5 WHERE artist='Daft Punk'")))
            << query.lastError().text().toStdString();
    ASSERT_TRUE(query.exec(QStringLiteral("UPDATE library SET key_id=1 WHERE artist='Air'")))
            << query.lastError().text().toStdString();
    ControlProxy notation(mixxx::library::prefs::kKeyNotationConfigKey);
    const double oldNotation = notation.get();
    notation.set(static_cast<double>(KeyUtils::KeyNotation::Lancelot));
    showPage(QStringLiteral("Categories"));

    clickRow(QStringLiteral("Key"));
    EXPECT_EQ(QStringList({QStringLiteral("8A"), QStringLiteral("8B")}), labels());

    clickRow(QStringLiteral("8A"));
    EXPECT_EQ(DrillFilter().append(CategoryField::Key, QStringLiteral("22")),
            m_pCategories->currentDrillFilter());
    // A value has no level below it: the Key level stays.
    EXPECT_EQ(QStringList({QStringLiteral("8A"), QStringLiteral("8B")}), labels());
    notation.set(oldNotation);
}

TEST_F(CategoriesWidgetTest, AClickOnRatingListsStarsAndAClickPicksThem) {
    QSqlQuery query(internalCollection()->database());
    ASSERT_TRUE(query.exec(QStringLiteral(
            "UPDATE library SET rating=5 WHERE artist='Daft Punk'")))
            << query.lastError().text().toStdString();
    const QString fiveStars = QString(5, QChar(0x2605));
    showPage(QStringLiteral("Categories"));

    clickRow(QStringLiteral("Rating"));
    EXPECT_EQ(QStringList({fiveStars, QStringLiteral("(none)")}), labels());

    clickRow(fiveStars);
    EXPECT_EQ(DrillFilter().append(CategoryField::Rating, QStringLiteral("5")),
            m_pCategories->currentDrillFilter());
}

// Slice 4: Label through the click path, and the categories list of the
// editor drives the rows of the real Categories page and the knob.
TEST_F(CategoriesWidgetTest, AClickOnLabelListsTheLabelsAndAClickPicksOne) {
    QSqlQuery query(internalCollection()->database());
    ASSERT_TRUE(query.exec(QStringLiteral(
            "UPDATE library SET label='Warp' WHERE artist='Daft Punk'")))
            << query.lastError().text().toStdString();
    showPage(QStringLiteral("Categories"));

    clickRow(QStringLiteral("Label"));
    EXPECT_EQ(QStringList({QStringLiteral("Warp"), QStringLiteral("(none)")}), labels());

    clickRow(QStringLiteral("Warp"));
    EXPECT_EQ(DrillFilter().append(CategoryField::Label, QStringLiteral("Warp")),
            m_pCategories->currentDrillFilter());
    EXPECT_EQ(QStringList({QStringLiteral("Warp"), QStringLiteral("(none)")}), labels());
}

TEST_F(CategoriesWidgetTest, TheEditorListHidesAndMovesRowsOfTheCategoriesPage) {
    WCategoriesList editorList(nullptr, m_pConfig);
    // As Library wires the editor to the feature.
    QObject::connect(&editorList,
            &WCategoriesList::categoriesListChanged,
            m_pCategories.get(),
            &CategoriesFeature::reloadCategoriesList);
    editorList.show();
    settle();
    auto* pItems = editorList.findChild<QListWidget*>(WCategoriesList::kListObjectName);
    auto* pUp = editorList.findChild<QPushButton*>(WCategoriesList::kUpObjectName);
    ASSERT_NE(nullptr, pItems);
    ASSERT_NE(nullptr, pUp);
    ASSERT_EQ(11, pItems->count());
    // Rows are picked by their text, never by position.
    const QList<QListWidgetItem*> artists =
            pItems->findItems(QStringLiteral("Artist"), Qt::MatchExactly);
    ASSERT_EQ(1, artists.size());
    EXPECT_EQ(Qt::Checked, artists.first()->checkState());
    EXPECT_EQ(QStringLiteral("Label"), pItems->item(pItems->count() - 1)->text());

    // Untick Artist; move Label (last) to the top with Up.
    artists.first()->setCheckState(Qt::Unchecked);
    pItems->setCurrentRow(pItems->count() - 1);
    for (int i = 0; i < 10; ++i) {
        QTest::mouseClick(pUp, Qt::LeftButton);
    }
    settle();
    EXPECT_EQ(QStringLiteral("Label"), pItems->item(0)->text());
    EXPECT_EQ(QStringLiteral("label"), editorList.keys().value(0));
    EXPECT_FALSE(editorList.shownKeys().contains(QStringLiteral("artist")));
    // Saved at once.
    EXPECT_EQ(QStringLiteral("artist"),
            m_pConfig->getValueString(mixxx::categories::kCategoriesHiddenConfigKey));
    EXPECT_TRUE(m_pConfig->getValueString(mixxx::categories::kCategoriesOrderConfigKey)
                        .startsWith(QStringLiteral("label,")));

    showPage(QStringLiteral("Categories"));
    const QStringList rows = labels();
    EXPECT_EQ(QStringLiteral("Label"), rows.value(0))
            << rows.join(QStringLiteral(" | ")).toStdString();
    EXPECT_FALSE(rows.contains(QStringLiteral("Artist")));
    EXPECT_TRUE(rows.contains(QStringLiteral("Album")));

    // The knob: one step from the top selection "Categories" is now Label.
    m_pSidebar->moveCursor(1);
    m_pSidebar->activateCursor();
    settle();
    EXPECT_EQ(QStringList({QStringLiteral("(none)")}), labels());
    EXPECT_EQ(DrillFilter(), m_pCategories->currentDrillFilter());
}

// End of AI-generated text.
