// AI-generated (Claude Code). Start of AI-generated text.
// The end of an export: the result box ("Export completed", "Export failed")
// and the clean-up of the job and the progress dialog. A fake job sends the
// signals of a real one. The exporter has the parents of the app: a window
// with the library widget of the skin.
#include <gtest/gtest.h>

#include <QAbstractButton>
#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QMessageBox>
#include <QPointer>
#include <QProgressDialog>
#include <QSharedPointer>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>

#include "library/export/deviceexporter.h"
#include "library/export/devicelibraryplusexportjob.h"
#include "library/export/devicelibraryplusexportrequest.h"
#include "test/librarytest.h"
#include "widget/wlibrary.h"

using namespace mixxx;

namespace {

/// Sends what a job sends: the maximum, some progress, then the result. It
/// does no export.
class FakeExportJob : public DeviceLibraryPlusExportJob {
  public:
    FakeExportJob(TrackCollectionManager* pTrackCollectionManager,
            const DeviceLibraryPlusExportRequest& request,
            bool fail)
            : DeviceLibraryPlusExportJob(nullptr, pTrackCollectionManager, request),
              m_fail(fail) {
    }

    void run() override {
        emit jobMaximum(10);
        for (int progress = 1; progress <= 4; ++progress) {
            emit jobProgress(progress);
        }
        if (m_fail) {
            emit failed(QStringLiteral("No track was exported. The stick did not change."));
            return;
        }
        DeviceLibraryPlusExportSummary summary;
        summary.tracksExported = 2;
        summary.playlistsExported = 1;
        summary.audioFilesCopied = 2;
        summary.bytesCopied = 255816;
        summary.anlzWritten = 2;
        emit completed(summary);
    }

  private:
    const bool m_fail;
};

class FakeJobExporter : public DeviceExporter {
  public:
    FakeJobExporter(QWidget* pParent,
            UserSettingsPointer pConfig,
            TrackCollectionManager* pTrackCollectionManager,
            bool fail)
            : DeviceExporter(pParent, pConfig, pTrackCollectionManager),
              m_pTrackCollectionManager(pTrackCollectionManager),
              m_fail(fail) {
    }

    void startExport(const QString& stickRoot) {
        auto pRequest = QSharedPointer<DeviceLibraryPlusExportRequest>::create();
        pRequest->stickRoot = stickRoot;
        // No identity: no record of the stick.
        startExportJob(pRequest, QString(), QString(), QStringList());
    }

    QPointer<DeviceLibraryPlusExportJob> m_pFakeJob;

  protected:
    DeviceLibraryPlusExportJob* makeExportJob(
            const DeviceLibraryPlusExportRequest& request) override {
        auto* pJob = new FakeExportJob(m_pTrackCollectionManager, request, m_fail);
        m_pFakeJob = pJob;
        return pJob;
    }

  private:
    TrackCollectionManager* const m_pTrackCollectionManager;
    const bool m_fail;
};

QMessageBox* openMessageBox(const QWidget& window) {
    if (auto* pBox = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
        return pBox;
    }
    const auto boxes = window.findChildren<QMessageBox*>();
    for (QMessageBox* pBox : boxes) {
        if (pBox->isVisible()) {
            return pBox;
        }
    }
    return nullptr;
}

class DeviceExporterResultTest : public LibraryTest {
  protected:
    struct Result {
        QString boxTitle;
        int boxLoopLevel = -1;
        int baseLoopLevel = -1;
        bool okClicked = false;
        bool jobDeleted = false;
        int progressDialogsLeft = -1;
        int visibleBoxesLeft = -1;
    };

    /// Runs one export with the fake job. A timer pushes OK on the result
    /// box while it is open, as the user does.
    Result runExport(bool fail) {
        Result result;
        QWidget window;
        window.resize(640, 480);
        // The library widget of the skin: the parent of the dialogs.
        new WLibrary(&window);
        window.show();
        auto* pExporter = new FakeJobExporter(&window, config(), trackCollectionManager(), fail);

        pExporter->startExport(m_stick.path());
        const QPointer<DeviceLibraryPlusExportJob> pJob = pExporter->m_pFakeJob;
        EXPECT_FALSE(pJob.isNull());
        if (pJob.isNull()) {
            return result;
        }
        // All signals of the job wait in the event queue: the progress, the
        // result and `finished`, as when an export ends fast.
        EXPECT_TRUE(pJob->wait(10000));

        QEventLoop loop;
        QTimer clicker;
        clicker.setInterval(10);
        QObject::connect(&clicker, &QTimer::timeout, &window, [&]() {
            if (!result.okClicked) {
                QMessageBox* pBox = openMessageBox(window);
                if (!pBox) {
                    return;
                }
                result.boxTitle = pBox->windowTitle();
                result.boxLoopLevel = QThread::currentThread()->loopLevel();
                result.okClicked = true;
                QAbstractButton* pOk = pBox->button(QMessageBox::Ok);
                EXPECT_NE(pOk, nullptr);
                if (pOk) {
                    pOk->click();
                } else {
                    pBox->accept();
                }
                return;
            }
            if (pJob.isNull() && pExporter->findChildren<QProgressDialog*>().isEmpty() &&
                    !openMessageBox(window)) {
                loop.quit();
            }
        });
        QTimer::singleShot(10000, &loop, &QEventLoop::quit);
        clicker.start();
        result.baseLoopLevel = QThread::currentThread()->loopLevel() + 1;
        loop.exec();
        clicker.stop();
        // The deferred deletes of the last pass.
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

        result.jobDeleted = pJob.isNull();
        result.progressDialogsLeft =
                static_cast<int>(pExporter->findChildren<QProgressDialog*>().size());
        result.visibleBoxesLeft = openMessageBox(window) ? 1 : 0;
        delete pExporter;
        return result;
    }

    QTemporaryDir m_stick;
};

TEST_F(DeviceExporterResultTest, TheCompletedBoxClosesAfterTheCleanUpOfTheJob) {
    ASSERT_TRUE(m_stick.isValid());
    const Result result = runExport(false);

    EXPECT_EQ(QStringLiteral("Export completed"), result.boxTitle);
    EXPECT_TRUE(result.okClicked);
    // No event loop runs inside the slot of the result while the box is
    // open: the end of the job cannot delete the progress dialog or the job
    // under a function that still uses them.
    EXPECT_EQ(result.baseLoopLevel, result.boxLoopLevel);
    EXPECT_TRUE(result.jobDeleted);
    EXPECT_EQ(0, result.progressDialogsLeft);
    EXPECT_EQ(0, result.visibleBoxesLeft);
}

TEST_F(DeviceExporterResultTest, TheFailedBoxClosesAfterTheCleanUpOfTheJob) {
    ASSERT_TRUE(m_stick.isValid());
    const Result result = runExport(true);

    EXPECT_EQ(QStringLiteral("Export failed"), result.boxTitle);
    EXPECT_TRUE(result.okClicked);
    EXPECT_EQ(result.baseLoopLevel, result.boxLoopLevel);
    EXPECT_TRUE(result.jobDeleted);
    EXPECT_EQ(0, result.progressDialogsLeft);
    EXPECT_EQ(0, result.visibleBoxesLeft);
}

} // namespace
// End of AI-generated text.
