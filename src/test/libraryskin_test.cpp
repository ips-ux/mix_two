// AI-generated (Claude Code). Start of AI-generated text.
// The look of the library's dialogs in the LateNight skin, with the style
// sheet the skin parser builds (style.qss, the Windows menu styles, then the
// scheme's sheet) on a parent as in the app: the export dialog's group
// boxes, the message boxes and input dialogs of the library, and the tag
// levels editor.
#include <gtest/gtest.h>

#include <QAbstractButton>
#include <QApplication>
#include <QFile>
#include <QGroupBox>
#include <QImage>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>

#include "library/export/dlgdeviceexport.h"
#include "library/librarydialogs.h"
#include "library/tags/wtageditor.h"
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

    const auto groups = pDialog->findChildren<QGroupBox*>();
    ASSERT_EQ(3, groups.size());
    for (QGroupBox* pGroup : groups) {
        const std::string title = pGroup->title().toStdString();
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
    delete pDialog;
}

TEST_P(LibrarySkinTest, ALibraryMessageBoxHasDarkButtonsWithLightText) {
    for (const QString& name :
            {librarydialogs::kObjectName,
                    QStringLiteral("RekordboxInfo"),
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

INSTANTIATE_TEST_SUITE_P(Library,
        LibrarySkinTest,
        ::testing::Values("palemoon", "classic"));

} // namespace
// End of AI-generated text.
