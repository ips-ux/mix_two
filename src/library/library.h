#pragma once

#include <QFont>
#include <QList>
#include <QObject>
#include <QPointer>
#include <chrono>
#include <memory>

#include "analyzer/trackanalysisscheduler.h"
#include "library/library_decl.h"
#ifdef __ENGINEPRIME__
#include "library/trackset/crate/crateid.h"
#endif
#include "preferences/usersettings.h"
#include "track/track_decl.h"
#include "util/db/dbconnectionpool.h"
#include "util/parented_ptr.h"

class AnalysisFeature;
class AutoDJFeature;
class BrowseFeature;
class ControlObject;
class ControlPushButton;
class CrateFeature;
class LibraryControl;
class LibraryFeature;
class LibraryTableModel;
class KeyboardEventFilter;
class MixxxLibraryFeature;
class PlayerManager;
class PinnedPlaylists;
class PlaylistExportControls;
class SetlogFeature;
class PlaylistFeature;
class RecordingManager;
class SidebarModel;
class TrackCollectionManager;
class WSearchLineEdit;
class WLibrarySidebar;
class WDrillSidebar;
class CategoriesFeature;
class WLibrary;
class QAbstractItemModel;

namespace mixxx {
namespace library {
class ImportIndex;
} // namespace library
class DeviceExporter;
} // namespace mixxx

#ifdef __ENGINEPRIME__
namespace mixxx {
class LibraryExporter;
} // namespace mixxx
#endif

// A Library class is a container for all the model-side aspects of the library.
// A library widget can be attached to the Library object by calling bindLibraryWidget.
class Library: public QObject {
    Q_OBJECT

  public:
    Library(QObject* parent,
            UserSettingsPointer pConfig,
            mixxx::DbConnectionPoolPtr pDbConnectionPool,
            TrackCollectionManager* pTrackCollectionManager,
            PlayerManager* pPlayerManager,
            RecordingManager* pRecordingManager);
    ~Library() override;

    void stopPendingTasks();

    const mixxx::DbConnectionPoolPtr& dbConnectionPool() const {
        return m_pDbConnectionPool;
    }

    TrackCollectionManager* trackCollectionManager() const;

    TrackAnalysisScheduler::Pointer createTrackAnalysisScheduler(
            int numWorkerThreads,
            AnalyzerModeFlags modeFlags) const;

    void bindSearchboxWidget(WSearchLineEdit* pSearchboxWidget);
    void bindSidebarWidget(WLibrarySidebar* sidebarWidget);
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The drill-in sidebar: the same connections as the tree. The features
    /// do not get this widget; they select items through the sidebar model.
    void bindSidebarWidget(WDrillSidebar* pSidebarWidget);
    // End of AI-generated text.
    void bindLibraryWidget(WLibrary* libraryWidget,
                    KeyboardEventFilter* pKeyboard);

    void addFeature(LibraryFeature* feature);
    // AI-generated (Claude Code). Start of AI-generated text.
    // Connects the signals of a feature to the library (addFeature does it
    // too); for a feature that is not in the Library sidebar model.
    void wireFeature(LibraryFeature* feature);
    // End of AI-generated text.

    /// Needed for exposing models to QML
    LibraryTableModel* trackTableModel() const;

    bool isTrackIdInCurrentLibraryView(const TrackId& trackId);

    int getTrackTableRowHeight() const {
        return m_iTrackTableRowHeight;
    }

    const QFont& getTrackTableFont() const {
        return m_trackTableFont;
    }

    bool selectedClickEnabled() const {
        return m_editMetadataSelectedClick;
    }

    //static Library* buildDefaultLibrary();

    static const int kDefaultRowHeightPx;

    void setFont(const QFont& font);
    void setRowHeight(int rowHeight);
    void setEditMetadataSelectedClick(bool enable);

    /// Switches to the internal track collection view
    /// and focuses the search box.
    void searchTracksInCollection();

    /// Triggers a new search in the internal track collection
    /// and shows the results by switching the view.
    void searchTracksInCollection(const QString& query);
    void showAutoDJ();

    static const QString kAutoDJViewName;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Mix Two: the name of the Hot Cue Banks view in the library pane.
    static const QString kHotCueBanksViewName;
    /// Mix Two: shows the Hot Cue Banks view.
    void showHotCueBanks();
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    /// Mix Two: how long one step of an import may run. Between two steps the
    /// event loop runs, so the window stays responsive.
    static constexpr std::chrono::milliseconds kImportStepBudget{50};
    // End of AI-generated text.

    bool requestAddDir(const QString& directory);
    bool requestRemoveDir(const QString& directory, LibraryRemovalType removalType);
    bool requestRelocateDir(const QString& previousDirectory, const QString& newDirectory);

#ifdef __ENGINEPRIME__
    std::unique_ptr<mixxx::LibraryExporter> makeLibraryExporter(QWidget* parent);
#endif

    /// Mix Two: makes the exporter of the Device Library Plus (the export to a
    /// stick). It exists in every build.
    std::unique_ptr<mixxx::DeviceExporter> makeDeviceExporter(QWidget* parent);

  public slots:
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Adds the files to the library, in steps, in the main thread (the
    /// database connection of the library belongs to that thread). It adds no
    /// watched folder and does not touch the files. importFinished() follows.
    void importFiles(const QStringList& locations);
    /// Looks for the sound files of the folder and below it in a worker
    /// thread, then imports them as importFiles() does.
    void importFolder(const QString& folder);
    // End of AI-generated text.
    void slotShowTrackModel(QAbstractItemModel* model);
    void slotSwitchToView(const QString& view);
    void slotLoadTrack(TrackPointer pTrack);
#ifdef __STEM__
    void slotLoadTrackToPlayer(TrackPointer pTrack,
            const QString& group,
            mixxx::StemChannelSelection stemMask,
            bool play);
#else
    void slotLoadTrackToPlayer(TrackPointer pTrack, const QString& group, bool play);
#endif
    void slotLoadLocationToPlayer(const QString& location, const QString& group, bool play);
    void slotRefreshLibraryModels();
    void slotCreatePlaylist();
    void slotCreateCrate();
    void slotSearchInCurrentView();
    void slotSearchInAllTracks();
    void onSkinLoadFinished();
    void slotSaveCurrentViewState() const;
    void slotRestoreCurrentViewState() const;

  signals:
    void showTrackModel(QAbstractItemModel* model, bool restoreState = true);
    void switchToView(const QString& view);
    void loadTrack(TrackPointer pTrack);
#ifdef __STEM__
    void loadTrackToPlayer(TrackPointer pTrack,
            const QString& group,
            mixxx::StemChannelSelection stemMask,
            bool play = false);
#else
    void loadTrackToPlayer(TrackPointer pTrack,
            const QString& group,
            bool play = false);
#endif
    void restoreSearch(const QString&);
    void search(const QString& text);
    void disableSearch();
    void pasteFromSidebar();
    // emit this signal to enable/disable the cover art widget
    void enableCoverArtDisplay(bool);
    void selectTrack(const TrackId&);
    void trackSelected(TrackPointer pTrack);
    void analyzeTracks(const QList<AnalyzerScheduledTrack>& tracks);
#ifdef __ENGINEPRIME__
    void exportLibrary();
    void exportCrate(CrateId crateId);
    void exportPlaylist(int playlistId);
#endif
    // Mix Two: the export to a stick (Device Library Plus).
    void exportLibraryToDevice();
    void exportCrateToDevice(CrateId crateId);
    void exportPlaylistToDevice(int playlistId);
    void exportTracksToDevice(const QList<TrackId>& trackIds);
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The export dialog with the stick at `stickRoot` and the playlists
    /// chosen (a drop on a stick header, "Export to device > <stick>").
    void exportPlaylistsToStick(const QList<int>& playlistIds, const QString& stickRoot);
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Mix Two wrote the library of the stick at `root` (an export or the
    /// update to Device Library Plus). The stick view reads it again.
    void stickLibraryChanged(const QString& root);
    /// The DJ pushed "Update from stick..." in the warning before an export.
    void updateFromStickRequested(const QString& stickRoot);
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    /// An import is done. All files of the import are counted.
    void importFinished(int added, int alreadyInLibrary, int shownAgain, int skipped);
    // End of AI-generated text.
    void saveModelState();
    void restoreModelState();

    void setTrackTableFont(const QFont& font);
    void setTrackTableRowHeight(int rowHeight);
    void setSelectedClick(bool enable);

    void setSidebarHoverExpandDelay(int delay);

    void onTrackAnalyzerProgress(TrackId trackId, AnalyzerProgress analyzerProgress);

  private slots:
      // AI-generated (Claude Code). Start of AI-generated text.
      void slotImportNextChunk();
      // Pin or unpin a playlist of the Playlists feature (its child model
      // index) in the drill-in sidebar.
      void slotPinPlaylistRequested(const QModelIndex& index, bool pin);
      // End of AI-generated text.
      void onPlayerManagerTrackAnalyzerProgress(TrackId trackId, AnalyzerProgress analyzerProgress);
      void onPlayerManagerTrackAnalyzerIdle();

  private:
    // The drill-in sidebar whose saved place onSkinLoadFinished restores.
    QPointer<WDrillSidebar> m_pDrillSidebarToRestore;

    const UserSettingsPointer m_pConfig;

    // The Mixxx database connection pool
    const mixxx::DbConnectionPoolPtr m_pDbConnectionPool;

    const QPointer<TrackCollectionManager> m_pTrackCollectionManager;

    // AI-generated (Claude Code). Start of AI-generated text.
    QStringList m_importQueue;
    int m_importPos = 0;
    int m_importAdded = 0;
    int m_importAlreadyInLibrary = 0;
    int m_importShownAgain = 0;
    std::unique_ptr<mixxx::library::ImportIndex> m_pImportIndex;
    int m_importSkipped = 0;
    bool m_importRunning = false;
    // The pinned playlists of the drill-in sidebar (made with it).
    QPointer<PinnedPlaylists> m_pPinnedPlaylists;
    // End of AI-generated text.

    parented_ptr<SidebarModel> m_pSidebarModel;
    // AI-generated (Claude Code). Start of AI-generated text.
    // The model of the Categories page (the drill-in sidebar only).
    parented_ptr<SidebarModel> m_pCategoriesSidebarModel;
    CategoriesFeature* m_pCategoriesFeature = nullptr;
    // End of AI-generated text.
    parented_ptr<LibraryControl> m_pLibraryControl;

    QList<LibraryFeature*> m_features;
    const static QString m_sTrackViewName;
    WLibrary* m_pLibraryWidget;
    parented_ptr<MixxxLibraryFeature> m_pMixxxLibraryFeature;
    parented_ptr<AutoDJFeature> m_pAutoDJFeature;
    parented_ptr<PlaylistFeature> m_pPlaylistFeature;
    parented_ptr<CrateFeature> m_pCrateFeature;
    parented_ptr<BrowseFeature> m_pBrowseFeature;
    parented_ptr<AnalysisFeature> m_pAnalysisFeature;
    QFont m_trackTableFont;
    int m_iTrackTableRowHeight;
    bool m_editMetadataSelectedClick;
    std::unique_ptr<ControlObject> m_pKeyNotation;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Mix Two: the Hot Cue Banks button at the bottom of the sidebar.
    std::unique_ptr<ControlPushButton> m_pShowHotCueBanks;
    /// Mix Two: the button "Export playlist to device" above the track list.
    std::unique_ptr<PlaylistExportControls> m_pPlaylistExportControls;
    QPointer<SetlogFeature> m_pSetlogFeature;
    // End of AI-generated text.
};
