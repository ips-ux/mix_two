#pragma once

#include <QDialog>
#include <QList>
#include <QSharedPointer>
#include <QString>
#include <QStringList>

#include "preferences/usersettings.h"
#include "track/trackid.h"
#include "util/optional.h"
#include "util/parented_ptr.h"

class TrackCollectionManager;
class CrateId;
class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QRadioButton;

namespace mixxx {

struct DeviceLibraryPlusExportRequest;

/// Mix Two: the dialog that asks the user what to export to a stick (the
/// rekordbox USB export): the stick, the tracks (the whole library or crates
/// and playlists) and the format. It is the Device Library Plus counterpart of
/// DlgLibraryExport (the Engine DJ dialog).
class DlgDeviceExport : public QDialog {
    Q_OBJECT

  public:
    DlgDeviceExport(
            QWidget* parent,
            UserSettingsPointer pConfig,
            TrackCollectionManager* pTrackCollectionManager);

    /// Selects the crate or the playlist in the lists and the mode "Selected
    /// crates and playlists". With neither, it selects the mode "Whole
    /// library". An unknown crate or playlist is ignored.
    void setInitialSelection(std::optional<CrateId> crateId, std::optional<int> playlistId);

    // AI-generated (Claude Code). Start of AI-generated text.
    /// Selects the mode "Selected tracks" for these tracks (the "Export
    /// Track" item of the track menu). An empty list selects the mode "Whole
    /// library". A call of setInitialSelection() replaces the tracks.
    void setInitialTracks(const QList<TrackId>& trackIds);

    /// The request for the stick at `stickRoot`, with the choice of tracks
    /// that the dialog shows now. The dialog sends it with `startExport`.
    QSharedPointer<DeviceLibraryPlusExportRequest> makeRequest(const QString& stickRoot) const;
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    /// Chooses the stick at `stickRoot` (added to the list when it is not in
    /// it, as a folder from "Browse..." is) and selects these playlists with
    /// the mode "Selected crates and playlists" (a drop on a stick in the
    /// sidebar, the menu "Export to device"). Unknown playlists are ignored.
    void setInitialStickAndPlaylists(const QString& stickRoot, const QList<int>& playlistIds);

    /// The root of the stick that the dialog shows now, else empty.
    QString selectedStickRoot() const;
    // End of AI-generated text.

    /// Reads the sticks, the crates and the playlists again.
    void refresh();

    // AI-generated (Claude Code). Start of AI-generated text.
    /// One line per group box: its object name, the class of its style, its
    /// title, its text colour, the text and background colours of the
    /// dialog, and the length of the style sheet of the box and of each
    /// widget above it up to the top. With --developer the dialog logs these
    /// lines when it shows (the look of the group boxes).
    QStringList groupBoxStyleReport() const;

  protected:
    void showEvent(QShowEvent* pEvent) override;
    // End of AI-generated text.

  private:
    // AI-generated (Claude Code). Start of AI-generated text.
    /// When a style sheet gave the dialog its colours, the group boxes get
    /// a style sheet of the dialog with the same colours: text and title in
    /// the dialog's text colour, a frame between the two colours. In the app
    /// the skin's group box rules did not reach the boxes; the dialog's own
    /// sheet comes nearest to them, so it applies.
    void applyGroupBoxColours();
    // End of AI-generated text.

  signals:
    /// The user wants the export. The request has the stick, the crates and
    /// the playlists. The exporter that receives it adds the other fields.
    void startExport(QSharedPointer<mixxx::DeviceLibraryPlusExportRequest> pRequest);
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The update to Device Library Plus wrote the stick at `root`.
    void stickLibraryChanged(const QString& root);
    // End of AI-generated text.

  private slots:
    void stickComboActivated(int index);
    void updateStickInfo();
    void updateModeAndFormat();
    void exportRequested();

  private:
    /// Fills the stick combo and selects `wantedRoot` when it is in the list,
    /// else the first stick.
    void fillStickCombo(const QString& wantedRoot);
    QString currentStickRoot() const;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Shows the radio button "Selected tracks" when the dialog has tracks.
    void updateSelectedTracksRadio();
    void clearCratesAndPlaylistsSelection();
    // End of AI-generated text.
    void browseForStick();

    UserSettingsPointer m_pConfig;
    TrackCollectionManager* m_pTrackCollectionManager;

    /// The folder that the user chose with "Browse...", else empty.
    QString m_browsedFolder;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The tracks of the "Export Track" item of the track menu, else empty.
    QList<TrackId> m_trackIds;
    // End of AI-generated text.
    /// The index in the stick combo before the user chose "Browse...".
    int m_previousStickIndex;

    parented_ptr<QComboBox> m_pStickCombo;
    parented_ptr<QLabel> m_pStickWarningIcon;
    parented_ptr<QLabel> m_pStickInfoLabel;
    parented_ptr<QRadioButton> m_pWholeLibraryRadio;
    parented_ptr<QRadioButton> m_pCratesAndPlaylistsRadio;
    parented_ptr<QRadioButton> m_pSelectedTracksRadio;
    parented_ptr<QListWidget> m_pCratesList;
    parented_ptr<QListWidget> m_pPlaylistsList;
    parented_ptr<QCheckBox> m_pPlusCheckBox;
    parented_ptr<QCheckBox> m_pLegacyCheckBox;
    parented_ptr<QPushButton> m_pExportButton;
};

} // namespace mixxx
