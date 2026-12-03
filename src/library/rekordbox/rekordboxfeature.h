// This feature reads tracks, playlists and folders from removable Recordbox
// prepared devices (USB drives, etc), by parsing the binary *.PDB files
// stored on each removable device. It does not read the locally stored
// Rekordbox database (Collection).

// It draws heavily from the hard work completed here:

//      https://github.com/Deep-Symmetry/crate-digger

// And uses the C++ Kaitai Struct binary parsing libraries:

//      http://kaitai.io
//      https://github.com/kaitai-io/kaitai_struct
//      https://github.com/kaitai-io/kaitai_struct_cpp_stl_runtime

// The *.PDB C++ files:

//      rekordbox_pdb.h
//      rekordbox_pdb.cpp

// Were generated from the following structure definition file:

//      https://github.com/Deep-Symmetry/crate-digger/blob/master/src/main/kaitai/rekordbox_pdb.ksy

#pragma once

#include <QAction>
#include <QHash>
#include <QSet>
#include <QFutureWatcher>
#include <QPointer>
#include <QWidget>
#include <atomic>

#include "library/baseexternallibraryfeature.h"
#include "library/baseexternalplaylistmodel.h"
#include "library/baseexternaltrackmodel.h"
#include "library/treeitemmodel.h"
#include "library/rekordbox/stickplaylistdelete.h"
#include "library/rekordbox/stickupdate.h"
#include "library/rekordbox/stickwatcher.h"
#include "util/parented_ptr.h"

class TrackCollectionManager;
class BaseExternalPlaylistModel;
namespace mixxx::rekordbox {
class StickWatcherFeature;
}

class RekordboxPlaylistModel : public BaseExternalPlaylistModel {
    Q_OBJECT
  public:
    RekordboxPlaylistModel(QObject* parent,
            TrackCollectionManager* pTrackCollectionManager,
            QSharedPointer<BaseTrackCache> trackSource);
    TrackPointer getTrack(const QModelIndex& index) const override;
    // AI-generated (Claude Code). Start of AI-generated text.
    // A selection of a stick row does not add the track to the library
    // and does not change a library track: only a track that the
    // library has already, unchanged, or none. A load (getTrack()) adds.
    TrackPointer getTrackForSelection(const QModelIndex& index) const override;
    TrackId getTrackIdForSelection(const QModelIndex& index) const override;
    // End of AI-generated text.
    bool isColumnHiddenByDefault(int column) override;
    bool isColumnInternal(int column) override;
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    /// Sets the tooltips of the Tag 1-4 headers to the My Tag category names
    /// of the stick that the view shows. An empty name gives the library's
    /// level name. Call it after setPlaylist().
    void setTagLevelNames(const QStringList& names);
    // End of AI-generated text.

  protected:
    void initSortColumnMapping() override;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The Phrases column comes from the .EXT file of the track.
    QVariant rawValue(const QModelIndex& index) const override;

  private:
    /// The Phrases texts by ANLZ path, read once per file. Cleared when the
    /// model reads the table again (a new list, a new stick read).
    mutable QHash<QString, QString> m_phraseTexts;
    // End of AI-generated text.
};

class RekordboxFeature : public BaseExternalLibraryFeature {
    Q_OBJECT
  public:
    RekordboxFeature(Library* pLibrary, UserSettingsPointer pConfig);
    ~RekordboxFeature() override;

    QVariant title() override;
    static bool isSupported();
    void bindLibraryWidget(WLibrary* libraryWidget,
            KeyboardEventFilter* keyboard) override;

    TreeItemModel* sidebarModel() const override;

  public slots:
    void activate() override;
    void activateChild(const QModelIndex& index) override;
    void refreshLibraryModels();

  private slots:
    void htmlLinkClicked(const QUrl& link);
    // AI-generated (Claude Code). Start of AI-generated text.
    /// "Delete from stick" of the sidebar menu.
    void slotDeleteFromStick();
    /// "Update from stick..." of the sidebar menu of a stick.
    void slotUpdateFromStick();
    /// "Update from stick..." of the export warning, for the stick at this
    /// root (or a folder of it).
    void slotUpdateFromStickRequested(const QString& stickRoot);
    // End of AI-generated text.

  protected:
    // AI-generated (Claude Code). Start of AI-generated text.
    void addMenuActions(QMenu* pMenu, const QModelIndex& index) override;
    // End of AI-generated text.

  private:
    friend class mixxx::rekordbox::StickWatcherFeature;

    QString formatRootViewHtml() const;
    std::unique_ptr<BaseSqlTableModel> createPlaylistModelForPlaylist(
            const QVariant& data) override;

    parented_ptr<TreeItemModel> m_pSidebarModel;
    parented_ptr<RekordboxPlaylistModel> m_pRekordboxPlaylistModel;

    void probeVolume(const QString& root, int retriesLeft);
    void removeVolume(const QString& root);
    QModelIndex deviceIndex(const QString& root) const;
    void removeDevice(const QString& root);
    void showDevicePlaylist(const QString& root, const QString& playlist);
    void startNextDatabaseJob();
    void onDatabaseJobFinished();
    // AI-generated (Claude Code). Start of AI-generated text.
    /// Tells the user once for each stick that its Device Library Plus cannot
    /// be read.
    void showPlusReadError(const QString& root, const QString& reason);
    /// The state of the "Delete from stick" item of the sidebar menu.
    struct DeleteFromStickMenuState {
        /// False when the item is not a playlist of a stick.
        bool visible = false;
        bool enabled = false;
        /// Tells why the item is disabled.
        QString toolTip;
    };
    DeleteFromStickMenuState deleteFromStickMenuState(const QModelIndex& index) const;
    /// The second question and the delete, after the preview of the worker.
    void continueStickDelete(const mixxx::rekordbox::StickDeleteRequest& request,
            const mixxx::rekordbox::DlpDeletePlaylistResult& preview,
            const QString& label);
    /// Reads the stick at `stickRoot` again, after it changed. A key of
    /// `m_formats` can be passed: the function copies it before it removes it.
    void reloadStick(const QString& stickRoot);
    /// Mix Two wrote the stick at `root` from the export dialog. A listed
    /// stick is read again; a stick root that is not listed is probed.
    void slotStickLibraryChanged(const QString& root);
    /// Tells the user once for each connection that a stick has only the
    /// older device library, with a button that starts the update. With
    /// "Stop asking in the future" set, it updates the stick at once.
    void offerLegacyStickUpdate(const QString& root);
    /// Registers the stick for the deck settings page. When the stick has
    /// no deck settings, it offers the global set or an own set, once for
    /// each connection.
    void offerDeckSettings(const QString& root);
    /// Runs the update questions, then reads the stick again.
    void updateLegacyStick(const QString& root);
    /// The root of the stick when the item is the item of a stick that has
    /// a library; else an empty string.
    QString updateFromStickRoot(const QModelIndex& index) const;
    /// Reads the stick and the library on a worker, then continues with
    /// continueStickUpdate().
    void startStickUpdate(const QString& root, const QString& label);
    /// Records the hashes of the stick tracks and the histories after the
    /// choice of the DJ (taken or not taken), so that the next export does
    /// not warn about them again.
    void recordStickUpdate(const mixxx::rekordbox::StickUpdateScan& scan,
            const mixxx::rekordbox::StickUpdateChoice& choice);
    /// Shows the dialog with what the worker found, then takes the chosen
    /// changes.
    void continueStickUpdate(const QString& root,
            const QString& label,
            const mixxx::rekordbox::StickUpdateScan& scan);
    /// Writes the chosen changes into the library tracks and imports the
    /// chosen histories as playlists. `copies` maps a stick path to the copy
    /// of a track that the DJ adds to the library.
    void takeStickUpdate(const QString& label,
            const mixxx::rekordbox::StickUpdateScan& scan,
            const mixxx::rekordbox::StickUpdateChoice& choice,
            const QHash<QString, QString>& copies);
    // End of AI-generated text.

    mixxx::rekordbox::StickWatcher m_stickWatcher;
    QHash<QString, QFutureWatcher<mixxx::rekordbox::StickFormats>*> m_probes;
    QHash<QString, mixxx::rekordbox::StickFormats> m_formats;
    QSet<QString> m_pendingCleanup;
    QString m_pendingOpen;
    QString m_importRoot;
    QString m_modelRoot;
    bool m_modelVisible = false;
    bool m_databaseBusy = false;
    std::shared_ptr<std::atomic_bool> m_importCanceled;
    QFutureWatcher<std::shared_ptr<TreeItem>> m_databaseJob;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// The worker writes the reason why the Device Library Plus cannot be read.
    std::shared_ptr<QString> m_importPlusError;
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    /// The My Tag category names that the running read finds.
    std::shared_ptr<QStringList> m_importTagLevelNames;
    /// The My Tag category names of each read stick, by root.
    QHash<QString, QStringList> m_stickTagLevelNames;
    // End of AI-generated text.
    /// For each connected stick: the reason that showPlusReadError() showed.
    QHash<QString, QString> m_plusReadErrors;
    /// The connected sticks that got the notice of offerLegacyStickUpdate().
    QSet<QString> m_legacyUpdateOffers;
    // AI-generated (Claude Code). Start of AI-generated text.
    QSet<QString> m_deckSettingsOffers;
    // End of AI-generated text.
    QPointer<QWidget> m_pLibraryWidget;
    parented_ptr<QAction> m_pDeleteFromStickAction;
    /// True while a delete from a stick runs. Only one runs at a time.
    bool m_stickDeleteBusy = false;
    parented_ptr<QAction> m_pUpdateFromStickAction;
    /// True while an update from a stick runs. Only one runs at a time.
    bool m_stickUpdateBusy = false;
    // End of AI-generated text.

    QSharedPointer<BaseTrackCache> m_trackSource;
};
