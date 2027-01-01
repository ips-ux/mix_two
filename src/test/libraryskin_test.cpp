// AI-generated (Claude Code). Start of AI-generated text.
// The look of the library's dialogs in the LateNight skin, with the style
// sheet the skin parser builds (style.qss, the Windows menu styles, then the
// scheme's sheet) on a parent as in the app: the export dialog's group
// boxes, the message boxes and input dialogs of the library, and the tag
// levels editor.
#include <gtest/gtest.h>

#include <QAbstractButton>
#include <QApplication>
#include <iostream>
#include <QDir>
#include <QFile>
#include <QGroupBox>
#include <QImage>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QListView>
#include <QMainWindow>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

#include "library/export/dlgdeviceexport.h"
#include "library/librarydialogs.h"
#include "library/rekordbox/dlgstickupdate.h"
#include "library/rekordbox/stickupdate.h"
#include "library/tags/tageditormodel.h"
#include "library/tags/wtageditor.h"
#include "skin/legacy/legacyskinparser.h"
#include "test/librarytest.h"

using namespace mixxx;

namespace {

QString readFile(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        ADD_FAILURE() << "cannot read " << path.toStdString();
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

int maxLightness(const QImage& image, const QRect& area) {
    int result = 0;
    const QRect clipped = area.intersected(image.rect());
    for (int y = clipped.top(); y <= clipped.bottom(); ++y) {
        for (int x = clipped.left(); x <= clipped.right(); ++x) {
            result = std::max(result, image.pixelColor(x, y).lightness());
        }
    }
    return result;
}

// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
/// The `skins:` prefix of the images in the style sheets, as the app sets it.
/// Without it a rule with an image draws nothing.
void addSkinSearchPath(const QString& resourcePath) {
    const QString skins = resourcePath + QStringLiteral("skins/");
    if (!QDir::searchPaths(QStringLiteral("skins")).contains(skins)) {
        QDir::addSearchPath(QStringLiteral("skins"), skins);
    }
}

/// A tick box is drawn in the area (pixels that are not the colour of the
/// list), and it is dark. The system box of the test platform can draw
/// nothing, so "dark" alone is not a proof.
void expectADarkBoxIsDrawn(const QImage& image, const QRect& area, QRgb background) {
    int drawn = 0;
    const QRect clipped = area.intersected(image.rect());
    for (int y = clipped.top(); y <= clipped.bottom(); ++y) {
        for (int x = clipped.left(); x <= clipped.right(); ++x) {
            if (image.pixel(x, y) != background) {
                ++drawn;
            }
        }
    }
    EXPECT_GT(drawn, 0) << "no tick box is drawn";
    EXPECT_LT(maxLightness(image, area), 128);
}
// End of AI-generated text.

/// The rules of the skin draw the group boxes: a dark frame and light titles.
void expectDarkGroupBoxes(DlgDeviceExport* pDialog, const char* when) {
    const auto groups = pDialog->findChildren<QGroupBox*>();
    ASSERT_EQ(3, groups.size()) << when;
    for (QGroupBox* pGroup : groups) {
        const std::string title = pGroup->title().toStdString() + " " + when;
        EXPECT_GT(pGroup->palette().color(QPalette::WindowText).lightness(), 128) << title;
        const QImage image = pGroup->grab().toImage();
        const qreal ratio = image.devicePixelRatio();
        // The left frame line half-way down: the rule's dark grey.
        const QColor frame = image.pixelColor(0, image.height() / 2);
        EXPECT_LT(frame.lightness(), 80) << title << " frame " << frame.name().toStdString();
        // The title row has light text.
        const int titleHeight = static_cast<int>(
                (pGroup->fontMetrics().height() + 12) * ratio);
        EXPECT_GT(maxLightness(image, QRect(0, 0, static_cast<int>(120 * ratio), titleHeight)),
                160)
                << title;
    }
}

class LibrarySkinTest : public LibraryTest,
                        public ::testing::WithParamInterface<const char*> {
  protected:
    void SetUp() override {
#if defined(Q_OS_WIN)
        // The app's style on Windows (main.cpp): native frames and titles
        // unless a style sheet rule draws them.
        m_previousStyle = QApplication::style()->name();
        ASSERT_NE(nullptr, QApplication::setStyle(QStringLiteral("windowsvista")));
#endif
        const QString skins = config()->getResourcePath() + QStringLiteral("skins/");
        m_skin.setObjectName(QStringLiteral("Mixxx"));
        m_skin.setStyleSheet(readFile(skins + QStringLiteral("LateNight/style.qss")) +
                readFile(skins + QStringLiteral("default-menu-styles-windows.qss")) +
                readFile(skins + QStringLiteral("LateNight/style_") +
                        QString::fromUtf8(GetParam()) + QStringLiteral(".qss")));
        // The library widget of the skin: the parent of the dialogs.
        m_pLibrary = new QWidget(&m_skin);
        m_skin.resize(900, 700);
        m_skin.show();
        QApplication::processEvents();
    }

    void TearDown() override {
        if (!m_previousStyle.isEmpty()) {
            QApplication::setStyle(m_previousStyle);
        }
    }

    QString m_previousStyle;
    QWidget m_skin;
    QWidget* m_pLibrary = nullptr;
};

TEST_P(LibrarySkinTest, TheExportDialogGroupBoxesHaveTheDarkFrameAndLightTitles) {
    auto* pDialog = new DlgDeviceExport(m_pLibrary, config(), trackCollectionManager());
    pDialog->resize(600, 700);
    pDialog->show();
    QApplication::processEvents();
    expectDarkGroupBoxes(pDialog, "made in the skin");
    delete pDialog;
}

// A dialog made and shown once before the skin had its sheet, and a dialog
// made under a parent outside the skin and moved into it later.
TEST_P(LibrarySkinTest, TheExportDialogTakesTheSheetThatCameAfterIt) {
    const QString sheet = m_skin.styleSheet();
    m_skin.setStyleSheet(QString());
    QApplication::processEvents();
    auto* pEarly = new DlgDeviceExport(m_pLibrary, config(), trackCollectionManager());
    pEarly->resize(600, 700);
    pEarly->show();
    QApplication::processEvents();
    pEarly->hide();
    m_skin.setStyleSheet(sheet);
    QApplication::processEvents();
    pEarly->show();
    QApplication::processEvents();
    expectDarkGroupBoxes(pEarly, "made before the sheet");
    delete pEarly;

    QWidget outside;
    auto* pMoved = new DlgDeviceExport(&outside, config(), trackCollectionManager());
    pMoved->resize(600, 700);
    pMoved->show();
    QApplication::processEvents();
    pMoved->hide();
    pMoved->setParent(m_pLibrary, pMoved->windowFlags());
    pMoved->show();
    QApplication::processEvents();
    expectDarkGroupBoxes(pMoved, "moved into the skin");
    delete pMoved;
}

// The lines that the dialog logs with --developer when it shows.
TEST_P(LibrarySkinTest, TheExportDialogReportsTheLookOfEachGroupBox) {
    auto* pDialog = new DlgDeviceExport(m_pLibrary, config(), trackCollectionManager());
    pDialog->show();
    QApplication::processEvents();
    const QStringList lines = pDialog->groupBoxStyleReport();
    ASSERT_EQ(3, lines.size());
    const QString skinSheet =
            QStringLiteral("(Mixxx):%1").arg(m_skin.styleSheet().size());
    for (const QString& line : lines) {
        std::cout << line.toStdString() << std::endl;
        EXPECT_TRUE(line.startsWith(QStringLiteral("group box DeviceExportGroup style ")))
                << line.toStdString();
        EXPECT_TRUE(line.contains(QStringLiteral(" text #dddddd "))) << line.toStdString();
        EXPECT_TRUE(line.contains(QStringLiteral(" styled yes "))) << line.toStdString();
        EXPECT_TRUE(line.contains(QStringLiteral(" dialog #dddddd on "))) << line.toStdString();
        // The dialog's own sheet for its group boxes.
        EXPECT_TRUE(line.contains(QStringLiteral("mixxx::DlgDeviceExport(DlgDeviceExport):")))
                << line.toStdString();
        EXPECT_FALSE(line.contains(QStringLiteral("mixxx::DlgDeviceExport(DlgDeviceExport):0 ")))
                << line.toStdString();
        EXPECT_TRUE(line.contains(skinSheet)) << line.toStdString();
    }
    delete pDialog;
}

// As in the app: the main window holds the default sheet (default.qss) and
// its dark palette, the skin root below it holds the skin's sheet, and the
// dialog's parent is the library widget, 12 levels below the skin root.
TEST_P(LibrarySkinTest, TheExportDialogUnderTheMainWindowSheetHasTheDarkFrameAndLightTitles) {
    const QString skinSheet = m_skin.styleSheet();
    m_skin.hide();
    QMainWindow window;
    QPalette palette(window.palette());
    palette.setColor(QPalette::Window, QColor(0x202020));
    window.setAutoFillBackground(true);
    window.setPalette(palette);
    window.setStyleSheet(
            readFile(config()->getResourcePath() + QStringLiteral("skins/default.qss")));
    auto* pRoot = new QWidget(&window);
    pRoot->setObjectName(QStringLiteral("Mixxx"));
    // The skin parser makes the image urls absolute.
    pRoot->setStyleSheet(LegacySkinParser::absoluteStyleUrls(skinSheet,
            config()->getResourcePath(),
            config()->getResourcePath() + QStringLiteral("skins/LateNight/")));
    QWidget* pParent = pRoot;
    for (int level = 0; level < 11; ++level) {
        pParent = new QWidget(pParent);
    }
    auto* pLibrary = new QStackedWidget(pParent);
    window.setCentralWidget(pRoot);
    window.resize(900, 700);
    window.show();
    QApplication::processEvents();

    auto* pDialog = new DlgDeviceExport(pLibrary, config(), trackCollectionManager());
    pDialog->resize(600, 700);
    pDialog->show();
    QApplication::processEvents();
    for (const QString& line : pDialog->groupBoxStyleReport()) {
        std::cout << line.toStdString() << std::endl;
    }
    expectDarkGroupBoxes(pDialog, "under the main window sheet");
    delete pDialog;
}

// The look that the app showed: the rule of the dialog reaches it, the
// rules of its group boxes do not. The dialog gives its group boxes their
// frame and title colours from its own colours.
TEST_P(LibrarySkinTest, TheExportDialogGroupBoxesTakeTheColoursOfTheDialog) {
    QString sheet = m_skin.styleSheet();
    sheet.remove(QRegularExpression(QStringLiteral("[^{}]*QGroupBox[^{}]*\\{[^}]*\\}")));
    ASSERT_FALSE(sheet.contains(QStringLiteral("QGroupBox")));
    ASSERT_TRUE(sheet.contains(QStringLiteral("#DlgDeviceExport")));
    m_skin.setStyleSheet(sheet);
    QApplication::processEvents();
    auto* pDialog = new DlgDeviceExport(m_pLibrary, config(), trackCollectionManager());
    pDialog->resize(600, 700);
    pDialog->show();
    QApplication::processEvents();
    for (const QString& line : pDialog->groupBoxStyleReport()) {
        std::cout << line.toStdString() << std::endl;
    }
    expectDarkGroupBoxes(pDialog, "without the group box rules");
    delete pDialog;
}

TEST_P(LibrarySkinTest, ALibraryMessageBoxHasDarkButtonsWithLightText) {
    for (const QString& name :
            {librarydialogs::kObjectName,
                    QStringLiteral("ConfirmDeletion")}) {
        const auto pBox = librarydialogs::makeMessageBox(QMessageBox::Question,
                QStringLiteral("Delete from stick"),
                QStringLiteral("Delete?"),
                QMessageBox::Yes | QMessageBox::No,
                m_pLibrary,
                name);
        EXPECT_EQ(m_pLibrary, pBox->parentWidget());
        pBox->ensurePolished();
        EXPECT_LT(pBox->palette().color(QPalette::Window).lightness(), 64)
                << name.toStdString();
        QAbstractButton* pYes = pBox->button(QMessageBox::Yes);
        ASSERT_NE(nullptr, pYes);
        pYes->ensurePolished();
        EXPECT_GT(pYes->palette().color(QPalette::ButtonText).lightness(), 128)
                << name.toStdString();
        EXPECT_LT(pYes->palette().color(QPalette::Button).lightness(), 80)
                << name.toStdString();
    }
}

TEST_P(LibrarySkinTest, ALibraryInputDialogIsDark) {
    const auto pDialog = librarydialogs::makeInputDialog(m_pLibrary);
    pDialog->setWindowTitle(QStringLiteral("Duplicate Playlist"));
    pDialog->setLabelText(QStringLiteral("Enter name for new playlist:"));
    pDialog->setTextValue(QStringLiteral("List_copy"));
    pDialog->show();
    QApplication::processEvents();
    EXPECT_LT(pDialog->palette().color(QPalette::Window).lightness(), 64);
    auto* pEdit = pDialog->findChild<QLineEdit*>();
    ASSERT_NE(nullptr, pEdit);
    EXPECT_LT(pEdit->palette().color(QPalette::Base).lightness(), 64);
    EXPECT_GT(pEdit->palette().color(QPalette::Text).lightness(), 128);
    const auto buttons = pDialog->findChildren<QPushButton*>();
    ASSERT_FALSE(buttons.isEmpty());
    for (QPushButton* pButton : buttons) {
        EXPECT_GT(pButton->palette().color(QPalette::ButtonText).lightness(), 128)
                << pButton->text().toStdString();
    }
    pDialog->hide();
}

TEST_P(LibrarySkinTest, TheTagLevelsEditorHasDarkPanelsAndALightTitle) {
    auto* pEditor = new WTagEditor(m_pLibrary, internalCollection());
    pEditor->resize(800, 500);
    pEditor->show();
    QApplication::processEvents();

    QLabel* pTitle = nullptr;
    for (QLabel* pLabel : pEditor->findChildren<QLabel*>()) {
        if (pLabel->text() == QStringLiteral("Tag levels")) {
            pTitle = pLabel;
        }
    }
    ASSERT_NE(nullptr, pTitle);
    EXPECT_GT(pTitle->palette().color(QPalette::WindowText).lightness(), 128);

    auto* pScroll = pEditor->findChild<QScrollArea*>();
    ASSERT_NE(nullptr, pScroll);
    ASSERT_NE(nullptr, pScroll->widget());
    const QImage host = pScroll->widget()->grab().toImage();
    EXPECT_LT(host.pixelColor(host.width() - 2, host.height() - 2).lightness(), 64);
    const QImage viewport = pScroll->viewport()->grab().toImage();
    EXPECT_LT(viewport.pixelColor(viewport.width() - 2, viewport.height() - 2).lightness(), 64);

    for (QListWidget* pList : pEditor->findChildren<QListWidget*>()) {
        EXPECT_LT(pList->palette().color(QPalette::Base).lightness(), 64);
        EXPECT_GT(pList->palette().color(QPalette::Text).lightness(), 128);
    }
    for (QAbstractButton* pButton : pEditor->findChildren<QAbstractButton*>()) {
        if (!pButton->isEnabled()) {
            continue; // grey on purpose
        }
        EXPECT_GT(pButton->palette().color(QPalette::ButtonText).lightness(), 128)
                << pButton->text().toStdString();
    }
    delete pEditor;
}

// The tick box of a "By Tag (Classic)" row, unticked: dark, not the light
// system box.
TEST_P(LibrarySkinTest, AnUntickedBoxOfALevelListIsDark) {
    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    // The images of the style sheet, as the app finds them.
    addSkinSearchPath(config()->getResourcePath());
    // End of AI-generated text.
    auto* pList = new QListView(m_pLibrary);
    pList->setObjectName(QStringLiteral("SidebarLevelList"));
    auto* pModel = new QStandardItemModel(pList);
    auto* pItem = new QStandardItem(QString());
    pItem->setCheckable(true);
    pItem->setCheckState(Qt::Unchecked);
    pModel->appendRow(pItem);
    pList->setModel(pModel);
    pList->resize(200, 100);
    pList->show();
    QApplication::processEvents();

    // The row has no text: only the box is drawn on the list's dark colour.
    const QRect row = pList->visualRect(pModel->index(0, 0));
    ASSERT_FALSE(row.isEmpty());
    const QImage image = pList->viewport()->grab().toImage();
    const qreal ratio = image.devicePixelRatio();
    const QRect area(static_cast<int>(row.left() * ratio),
            static_cast<int>(row.top() * ratio),
            static_cast<int>(row.width() * ratio),
            static_cast<int>(row.height() * ratio));
    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    // The colour of the list: the right end of the row (the box is at the
    // left end).
    const QRgb background = image.pixel(static_cast<int>((row.right() - 2) * ratio),
            static_cast<int>(row.center().y() * ratio));
    expectADarkBoxIsDrawn(image, area, background);
    // End of AI-generated text.
    delete pList;
}

// The Update from stick dialog: the rows of tracks in the library have the
// light text of the dialog; only the tracks that are not in the library are
// grey, and they stay readable (the DJ can tick them).
TEST_P(LibrarySkinTest, TheStickUpdateRowsInTheLibraryHaveLightText) {
    using namespace mixxx::rekordbox;
    StickTrackDiff diff;
    StickTrackChange change;
    change.stickTrack.title = QStringLiteral("Changed track");
    change.libraryTrackId = 7;
    change.hotCuesChanged = true;
    diff.changes = {change};
    StickTrackRef missing;
    missing.title = QStringLiteral("Missing track");
    diff.notInLibrary = {missing};
    diff.tracksNotInLibrary = 1;
    StickHistory history;
    history.name = QStringLiteral("HISTORY 001");
    history.tracks = {
            StickHistoryTrack{QStringLiteral("A"), {}, QStringLiteral("/a.mp3"), 7}};
    const QList<StickHistory> histories{history};
    // The dim grey of a disabled item in the app (seen live: #787878).
    const QPalette appPalette = QApplication::palette();
    QPalette dim = appPalette;
    dim.setColor(QPalette::Disabled, QPalette::Text, QColor(0x78, 0x78, 0x78));
    QApplication::setPalette(dim);
    auto* pDialog = new DlgStickUpdate(m_pLibrary,
            QStringLiteral("STICK"),
            diff,
            histories,
            stickUpdateItems(diff, histories));
    pDialog->show();
    for (int i = 0; i < 3; ++i) {
        QApplication::processEvents();
    }
    auto* pTree = pDialog->findChild<QTreeWidget*>();
    ASSERT_NE(nullptr, pTree);
    const QImage image = pTree->viewport()->grab().toImage();
    const qreal ratio = image.devicePixelRatio();
    // The text of a row: right of the tick box.
    const auto textLightness = [&](const QTreeWidgetItem* pItem) {
        const QRect row = pTree->visualItemRect(pItem);
        const QRect text(row.left() + 30, row.top(), std::min(row.width() - 30, 150), row.height());
        return maxLightness(image,
                QRect(static_cast<int>(text.left() * ratio),
                        static_cast<int>(text.top() * ratio),
                        static_cast<int>(text.width() * ratio),
                        static_cast<int>(text.height() * ratio)));
    };
    int inLibrary = 0;
    int notInLibrary = 0;
    int inLibraryLightness = 255;
    int notInLibraryLightness = 0;
    for (QTreeWidgetItemIterator it(pTree); *it; ++it) {
        const QTreeWidgetItem* pItem = *it;
        const std::string text = pItem->text(0).toStdString();
        const int lightness = textLightness(pItem);
        // The rows with a tick box.
        if (!pItem->data(0, Qt::CheckStateRole).isValid()) {
            continue;
        }
        EXPECT_TRUE(pItem->flags() & Qt::ItemIsEnabled) << text;
        if (pItem->parent() && pItem->parent()->text(0) == QObject::tr("Not in your library")) {
            ++notInLibrary;
            notInLibraryLightness = lightness;
        } else {
            ++inLibrary;
            inLibraryLightness = std::min(inLibraryLightness, lightness);
            EXPECT_FALSE(pItem->data(0, Qt::ForegroundRole).isValid()) << text;
        }
    }
    // The hot cue row and the history row; the add row.
    EXPECT_EQ(2, inLibrary);
    EXPECT_EQ(1, notInLibrary);
    // The light text of the dialog (#ddd).
    EXPECT_GT(inLibraryLightness, 200);
    // Grey, but lighter than a disabled item: the DJ can tick it.
    EXPECT_LT(notInLibraryLightness, inLibraryLightness - 20);
    EXPECT_GT(notInLibraryLightness, 140);
    delete pDialog;
    QApplication::setPalette(appPalette);
}

// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
// The Update from stick dialog: an unticked box of a row is dark, as in a
// "By Tag (Classic)" level, not the light system box.
TEST_P(LibrarySkinTest, AnUntickedBoxOfTheStickUpdateListIsDark) {
    using namespace mixxx::rekordbox;
    // The images of the style sheet, as the app finds them.
    addSkinSearchPath(config()->getResourcePath());
    StickTrackDiff diff;
    StickTrackChange change;
    change.stickTrack.title = QStringLiteral("Changed track");
    change.libraryTrackId = 7;
    change.hotCuesChanged = true;
    diff.changes = {change};
    auto* pDialog = new DlgStickUpdate(m_pLibrary,
            QStringLiteral("STICK"),
            diff,
            {},
            stickUpdateItems(diff, {}));
    pDialog->show();
    auto* pTree = pDialog->findChild<QTreeWidget*>();
    ASSERT_NE(nullptr, pTree);
    // The rows with a tick box: unticked, no text (only the box is drawn on
    // the dark colour of the list), not selected.
    QList<QTreeWidgetItem*> boxes;
    for (QTreeWidgetItemIterator it(pTree); *it; ++it) {
        if ((*it)->data(0, Qt::CheckStateRole).isValid()) {
            boxes.append(*it);
        }
    }
    ASSERT_FALSE(boxes.isEmpty());
    pTree->clearSelection();
    pTree->setCurrentItem(nullptr);
    for (QTreeWidgetItem* pItem : std::as_const(boxes)) {
        pItem->setCheckState(0, Qt::Unchecked);
        for (int column = 0; column < pTree->columnCount(); ++column) {
            pItem->setText(column, QString());
        }
    }
    for (int i = 0; i < 3; ++i) {
        QApplication::processEvents();
    }
    const QImage image = pTree->viewport()->grab().toImage();
    const qreal ratio = image.devicePixelRatio();
    for (const QTreeWidgetItem* pItem : std::as_const(boxes)) {
        const QRect row = pTree->visualItemRect(pItem);
        ASSERT_FALSE(row.isEmpty());
        // The box: the left part of the first column.
        const QRect box(row.left(), row.top(), std::min(row.width(), 30), row.height());
        const QRect area(static_cast<int>(box.left() * ratio),
                static_cast<int>(box.top() * ratio),
                static_cast<int>(box.width() * ratio),
                static_cast<int>(box.height() * ratio));
        // A box is drawn (not only the colour of the list) and it is dark.
        const QRgb background = image.pixel(static_cast<int>((row.right() - 2) * ratio),
                static_cast<int>(row.center().y() * ratio));
        expectADarkBoxIsDrawn(image, area, background);
    }
    delete pDialog;
}
// End of AI-generated text.

// The buttons of a level column show their whole text.
TEST_P(LibrarySkinTest, NoButtonOfTheTagLevelsEditorCutsItsText) {
    {
        TagEditorModel model(&internalCollection()->tagDao());
        model.addLevel(QStringLiteral("Genre"), true);
        ASSERT_FALSE(model.levels().isEmpty());
    }
    auto* pEditor = new WTagEditor(m_pLibrary, internalCollection());
    pEditor->resize(800, 500);
    pEditor->show();
    // The skin's padding comes with the polish on show; the layouts follow
    // on the next passes of the event loop.
    for (int i = 0; i < 5; ++i) {
        QApplication::processEvents();
    }

    int count = 0;
    for (QToolButton* pButton : pEditor->findChildren<QToolButton*>()) {
        if (!pButton->isVisible() || pButton->text().isEmpty()) {
            continue;
        }
        ++count;
        EXPECT_GE(pButton->width(), pButton->sizeHint().width())
                << pButton->text().toStdString();
    }
    // The level row (<, >, Rename, Delete) and the tag rows (Add tag,
    // Rename, Delete, Up, Down).
    EXPECT_GE(count, 9);
    delete pEditor;
}

INSTANTIATE_TEST_SUITE_P(Library,
        LibrarySkinTest,
        ::testing::Values("palemoon", "classic"));

} // namespace
// End of AI-generated text.
