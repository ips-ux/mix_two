#pragma once

#include <QList>
#include <QModelIndex>
#include <QPointer>
#include <QSet>
#include <QString>
#include <functional>
#include <optional>

#include "library/dao/playlistdao.h"
#include "library/sidebar/sidebarexport.h"
#include "library/trackset/basetracksetfeature.h"
#include "track/trackid.h"
#include "util/parented_ptr.h"

class WLibrary;
class KeyboardEventFilter;
class PlaylistTableModel;
class TreeItem;
class WLibrarySidebar;
class QAction;
class QMenu;
class QUrl;
class QWidget;

class BasePlaylistFeature : public BaseTrackSetFeature {
    Q_OBJECT

  public:
    BasePlaylistFeature(Library* pLibrary,
            UserSettingsPointer pConfig,
            PlaylistTableModel* pModel,
            const QString& rootViewName,
            const QString& iconName,
            const QString& countsDurationTableName,
            bool keepHiddenTracks = false);
    ~BasePlaylistFeature() override = default;

    TreeItemModel* sidebarModel() const override;

    void bindLibraryWidget(WLibrary* libraryWidget,
            KeyboardEventFilter* keyboard) override;
    void bindSidebarWidget(WLibrarySidebar* pSidebarWidget) override;
    void selectPlaylistInSidebar(int playlistId, bool select = true);
    int getSiblingPlaylistIdOf(QModelIndex& start);

    // AI-generated (Claude Code). Start of AI-generated text.
    /// The folder id of a sidebar item of a folder, or kInvalidPlaylistFolderId.
    static int folderIdOfTreeItem(const QModelIndex& index);
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    /// Call it before tracks go into a normal playlist. When the playlist
    /// holds some of the tracks already, it asks the user: "Add them" (all
    /// tracks), "Skip duplicates" (new tracks only) or "Cancel". Returns the
    /// tracks to add, or no value when the user cancels. It asks nothing when
    /// no track is in the playlist already or when the playlist is a
    /// special one (history, Auto DJ).
    static std::optional<QList<TrackId>> askAboutDuplicateTracks(
            const PlaylistDAO& playlistDao,
            int playlistId,
            const QList<TrackId>& trackIds,
            QWidget* pParent = nullptr);
    // End of AI-generated text.

  public slots:
    void activateChild(const QModelIndex& index) override;
    virtual void activatePlaylist(int playlistId);
    virtual void htmlLinkClicked(const QUrl& link);

    virtual void slotPlaylistTableChanged(int playlistId) = 0;
    void slotPlaylistTableChangedAndSelect(int playlistId) {
        slotPlaylistTableChanged(playlistId);
        selectPlaylistInSidebar(playlistId);
    };
    void slotPlaylistTableChangedAndScrollTo(int playlistId) {
        slotPlaylistTableChanged(playlistId);
        selectPlaylistInSidebar(playlistId, false);
    };
    virtual void slotPlaylistContentOrLockChanged(const QSet<int>& playlistIds) = 0;
    virtual void slotPlaylistTableRenamed(int playlistId, const QString& newName) = 0;
    void slotCreatePlaylist();
    void renameItem(const QModelIndex& index) override;
    void deleteItem(const QModelIndex& index) override;

#ifdef __ENGINEPRIME__
  signals:
    void exportAllPlaylists();
    void exportPlaylist(int playlistId);
#endif

  public:
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Mix Two: the pin state of a playlist item of the child model for the
    /// drill-in sidebar: -1 = no Pin entry (the drill-in sidebar is off, or
    /// the item cannot be pinned), 0 = not pinned, 1 = pinned.
    using PinStateFunction = std::function<int(const QModelIndex&)>;
    void setPinStateFunction(PinStateFunction pinState);
    /// Mix Two: the connected sticks for the menu "Export to device".
    using StickListFunction = std::function<QList<sidebarexport::StickTarget>()>;
    void setStickListFunction(StickListFunction stickList);
    // End of AI-generated text.

  signals:
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Mix Two: "Pin playlist" (`pin` true) or "Unpin playlist" for an item
    /// of the child model.
    void pinPlaylistRequested(const QModelIndex& index, bool pin);
    // End of AI-generated text.
    /// Mix Two: the export of the whole library to a stick (Device Library
    /// Plus) was requested.
    void exportAllPlaylistsToDevice();
    /// Mix Two: the export of a playlist to a stick was requested.
    void exportPlaylistToDevice(int playlistId);
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Mix Two: "Export to device > <stick>": the export dialog with the stick
    /// and the playlists chosen.
    void exportPlaylistsToStick(const QList<int>& playlistIds, const QString& stickRoot);
    // End of AI-generated text.

  protected slots:
    virtual void slotDeletePlaylist();
    void slotDuplicatePlaylist();
    void slotAddToAutoDJ();
    void slotAddToAutoDJTop();
    void slotAddToAutoDJReplace();
    void slotRenamePlaylist();
    // AI-generated (Claude Code). Start of AI-generated text.
    void slotAddPlaylistArtwork();
    void slotRemovePlaylistArtwork();
    // End of AI-generated text.
    void slotTogglePlaylistLock();
    void slotImportPlaylist();
    void slotImportPlaylistFile(const QString& playlistFile, int playlistId);
    void slotCreateImportPlaylist();
    void slotExportPlaylist();
    // Copy all of the tracks in a playlist to a new directory.
    void slotExportTrackFiles();
    void slotAnalyzePlaylist();

  protected:
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Adds the picture of the playlist (if it has one) and the entries
    /// "Add Artwork..." and "Remove Artwork" to the right-click menu.
    void addPlaylistArtworkToMenu(QMenu* pMenu, int playlistId);
    /// Adds "Pin playlist" or "Unpin playlist" for `index` (only with the
    /// drill-in sidebar on).
    void addPinToMenu(QMenu* pMenu, const QModelIndex& index);
    PinStateFunction m_pinState;
    /// Adds the submenu "Export to device": one entry per connected stick,
    /// then "Choose..." (the export dialog with no stick chosen).
    void addExportToDeviceMenu(QMenu* pMenu, int playlistId);
    StickListFunction m_stickList;
    // End of AI-generated text.
    struct IdAndLabel {
        int id;
        QString label;
    };

    virtual void updateChildModel(const QSet<int>& playlistIds);
    virtual void clearChildModel();

    /// borrows pChild which must not be null, TODO: use gsl::not_null
    virtual void decorateChild(TreeItem* pChild, int playlistId) = 0;
    virtual void addToAutoDJ(PlaylistDAO::AutoDJSendLoc loc);
    /// The folder "Create New Playlist" puts the new playlist in.
    virtual int folderIdForNewPlaylist() const {
        return kInvalidPlaylistFolderId;
    }

    int playlistIdFromIndex(const QModelIndex& index) const;
    // Get the QModelIndex of a playlist based on its id.  Returns QModelIndex()
    // on failure.
    QModelIndex indexFromPlaylistId(int playlistId);
    bool isChildIndexSelectedInSidebar(const QModelIndex& index);

    QString createPlaylistLabel(const QString& name, int count, int duration) const;

    PlaylistDAO& m_playlistDao;
    QModelIndex m_lastClickedIndex;
    QModelIndex m_lastRightClickedIndex;
    QPointer<WLibrarySidebar> m_pSidebarWidget;
    QPointer<WLibrary> m_pLibraryWidget;

    parented_ptr<QAction> m_pCreatePlaylistAction;
    parented_ptr<QAction> m_pDeletePlaylistAction;
    parented_ptr<QAction> m_pAddToAutoDJAction;
    parented_ptr<QAction> m_pAddToAutoDJTopAction;
    parented_ptr<QAction> m_pAddToAutoDJReplaceAction;
    parented_ptr<QAction> m_pRenamePlaylistAction;
    parented_ptr<QAction> m_pLockPlaylistAction;
    // AI-generated (Claude Code). Start of AI-generated text.
    parented_ptr<QAction> m_pAddArtworkAction;
    parented_ptr<QAction> m_pRemoveArtworkAction;
    // End of AI-generated text.
    parented_ptr<QAction> m_pImportPlaylistAction;
    parented_ptr<QAction> m_pCreateImportPlaylistAction;
    parented_ptr<QAction> m_pExportPlaylistAction;
    parented_ptr<QAction> m_pExportTrackFilesAction;
    parented_ptr<QAction> m_pDuplicatePlaylistAction;
    parented_ptr<QAction> m_pAnalyzePlaylistAction;
#ifdef __ENGINEPRIME__
    parented_ptr<QAction> m_pExportAllPlaylistsToEngineAction;
    parented_ptr<QAction> m_pExportPlaylistToEngineAction;
#endif
    parented_ptr<QAction> m_pExportAllPlaylistsToDeviceAction;

    PlaylistTableModel* m_pPlaylistTableModel;
    QSet<int> m_playlistIdsOfSelectedTrack;
    const QString m_countsDurationTableName;
    TrackId m_selectedTrackId;

  private slots:
    void slotTrackSelected(TrackId trackId);
    void slotResetSelectedTrack();

  private:
    void initActions();
    void connectPlaylistDAO();
    virtual QString getRootViewHtml() const = 0;
    bool markTreeItem(TreeItem* pTreeItem);
    QString fetchPlaylistLabel(int playlistId);


    const bool m_keepHiddenTracks;
};
