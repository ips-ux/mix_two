#pragma once

#include <QList>
#include <QPointer>
#include <QSharedPointer>
#include <QWidget>

#include "library/trackset/crate/crateid.h"
#include "preferences/usersettings.h"
#include "track/trackid.h"
#include "util/optional.h"
#include "util/parented_ptr.h"

class TrackCollectionManager;

namespace mixxx {

class DlgDeviceExport;
class DeviceLibraryPlusExportJob;
struct DeviceLibraryPlusExportRequest;
// AI-generated (Claude Code). Start of AI-generated text.
class StickCheckJob;
enum class StickCheckDecision;
namespace rekordbox {
struct StickChangesNotTaken;
} // namespace rekordbox
// End of AI-generated text.

/// Mix Two: starts the export of Mix Two tracks to a stick (the Device Library
/// Plus of rekordbox). It shows the dialog, runs the job in a background
/// thread, shows the progress and shows the result. It is the counterpart of
/// LibraryExporter (the Engine DJ export), and it exists in every build.
class DeviceExporter : public QWidget {
    Q_OBJECT
  public:
    DeviceExporter(QWidget* parent,
            UserSettingsPointer pConfig,
            TrackCollectionManager* pTrackCollectionManager);

    /// Stops a job that still runs. The destructor asks the job to stop and
    /// then runs a local event loop until the job has finished, for 10 seconds
    /// at most (the job needs the event loop of this thread for its blocking
    /// calls). It never calls QThread::wait(). The job deletes itself after
    /// `finished`.
    ~DeviceExporter() override;

  public slots:
    /// Shows the dialog of the export.
    void slotRequestExport() {
        requestExportWithOptionalInitialSelection(std::nullopt, std::nullopt);
    }

    /// Shows the dialog of the export with a crate selected.
    void slotRequestExportWithInitialCrate(CrateId initialSelectedCrateId) {
        requestExportWithOptionalInitialSelection(
                std::make_optional(initialSelectedCrateId), std::nullopt);
    }

    /// Shows the dialog of the export with a playlist selected.
    void slotRequestExportWithInitialPlaylist(int initialSelectedPlaylistId) {
        requestExportWithOptionalInitialSelection(
                std::nullopt, std::make_optional(initialSelectedPlaylistId));
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    /// Shows the dialog of the export with these tracks selected (the "Export
    /// Track" item of the track menu).
    void slotRequestExportWithInitialTracks(const QList<TrackId>& trackIds);
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    /// Shows the dialog of the export with the stick at `stickRoot` and these
    /// playlists chosen (a drop on a stick in the sidebar, or the menu
    /// "Export to device > <stick>"). An empty root chooses no stick.
    void slotRequestExportToStick(const QList<int>& playlistIds, const QString& stickRoot);
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
  signals:
    /// The export or the update to Device Library Plus wrote the library of
    /// the stick at `root`.
    void stickLibraryChanged(const QString& root);
    /// The DJ pushed "Update from stick..." in the warning before an export.
    void updateFromStickRequested(const QString& stickRoot);
    // End of AI-generated text.

  protected:
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Starts the export job, after the check of the stick.
    /// `historiesNow` goes into the record of the stick after the export.
    /// The result box opens after the slot of the result has returned: no
    /// event loop runs inside that slot, so nothing that the end of the job
    /// deletes is in use when the user closes the box.
    void startExportJob(const QSharedPointer<DeviceLibraryPlusExportRequest>& pRequest,
            const QString& exportedVolumeRoot,
            const QString& exportedIdentity,
            const QStringList& historiesNow);

    /// Makes the job of an export. A test gives a job of its own.
    virtual DeviceLibraryPlusExportJob* makeExportJob(
            const DeviceLibraryPlusExportRequest& request);
    // End of AI-generated text.

  private slots:
    void beginExport(QSharedPointer<mixxx::DeviceLibraryPlusExportRequest> pRequest);

  private:
    void requestExportWithOptionalInitialSelection(
            std::optional<CrateId> initialSelectedCrateId,
            std::optional<int> initialSelectedPlaylistId,
            const QList<TrackId>& initialTrackIds = {});

    /// The library ID of Mix Two for the rows on the stick. The function makes
    /// it at the first export and keeps it in the settings.
    qint64 masterDbId();

    // AI-generated (Claude Code). Start of AI-generated text.
    /// The safe removal of the stick at the end of an export. It ejects only
    /// the volume that is at `stickRoot` now, and only when this is the
    /// volume (`exportedVolumeRoot`) and the stick (`exportedIdentity`) that
    /// the export began with, and no track of this volume is loaded in a deck.
    /// It shows the result.
    void offerEject(const QString& stickRoot,
            const QString& exportedVolumeRoot,
            const QString& exportedIdentity);

    /// Before an export: the stick has changes that the DJ did not take into
    /// the library since the last export. Asks what to do.
    StickCheckDecision askAboutStickChanges(const rekordbox::StickChangesNotTaken& changes);

    // End of AI-generated text.

    UserSettingsPointer m_pConfig;
    TrackCollectionManager* m_pTrackCollectionManager;
    // Mix Two: the parent is the library widget of the skin, if any, so the
    // skin's style sheet applies. A new skin deletes it with that widget.
    QPointer<DlgDeviceExport> m_pDialog;
    /// The running job, else null. The job has no parent: it deletes itself
    /// after its `finished` signal.
    QPointer<DeviceLibraryPlusExportJob> m_pJob;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The check of the stick before an export, while it runs.
    QPointer<StickCheckJob> m_pCheck;
    // End of AI-generated text.
    /// True in the destructor. The result boxes are not shown then.
    bool m_isClosing = false;
};

} // namespace mixxx
