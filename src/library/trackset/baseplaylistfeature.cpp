#include "library/trackset/baseplaylistfeature.h"
#include "library/librarydialogs.h"

#include <QAction>
#include <QFileDialog>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QMenu>
#include <QPixmap>
#include <QInputDialog>
#include <QList>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlTableModel>
#include <QStandardPaths>
#include <QWidgetAction>

#include "library/export/trackexportwizard.h"
#include "library/library.h"
#include "library/library_prefs.h"
#include "library/libraryprotection.h"
#include "library/libraryviewprefs.h"
#include "library/parser.h"
#include "library/parsercsv.h"
#include "library/playlisttablemodel.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "library/trackset/playlistartwork.h"
#include "library/treeitem.h"
#include "library/treeitemmodel.h"
#include "moc_baseplaylistfeature.cpp"
#include "track/track.h"
#include "track/trackid.h"
#include "util/assert.h"
#include "util/defs.h"
#include "util/file.h"
#include "widget/wlibrary.h"
#include "widget/wlibrarysidebar.h"
#include "widget/wlibrarytextbrowser.h"

namespace {
constexpr QChar kUnsafeFilenameReplacement = '-';
const ConfigKey kConfigKeyLastImportExportPlaylistDirectory(
        "[Library]", "LastImportExportPlaylistDirectory");

} // anonymous namespace

using namespace mixxx::library::prefs;

BasePlaylistFeature::BasePlaylistFeature(
        Library* pLibrary,
        UserSettingsPointer pConfig,
        PlaylistTableModel* pModel,
        const QString& rootViewName,
        const QString& iconName,
        const QString& countsDurationTableName,
        bool keepHiddenTracks)
        : BaseTrackSetFeature(pLibrary, pConfig, rootViewName, iconName),
          m_playlistDao(pLibrary->trackCollectionManager()
                                ->internalCollection()
                                ->getPlaylistDAO()),
          m_pPlaylistTableModel(pModel),
          m_countsDurationTableName(countsDurationTableName),
          m_keepHiddenTracks(keepHiddenTracks) {
    pModel->setParent(this);

    initActions();
    connectPlaylistDAO();
    connect(m_pLibrary,
            &Library::trackSelected,
            this,
            [this](const TrackPointer& pTrack) {
                const auto trackId = pTrack ? pTrack->getId() : TrackId{};
                slotTrackSelected(trackId);
            });
    connect(m_pLibrary,
            &Library::switchToView,
            this,
            &BasePlaylistFeature::slotResetSelectedTrack);
}

void BasePlaylistFeature::initActions() {
    m_pCreatePlaylistAction = make_parented<QAction>(tr("Create New Playlist"), this);
    connect(m_pCreatePlaylistAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotCreatePlaylist);

    m_pRenamePlaylistAction = make_parented<QAction>(tr("Rename"), this);
    connect(m_pRenamePlaylistAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotRenamePlaylist);
    // AI-generated (Claude Code). Start of AI-generated text.
    m_pAddArtworkAction = make_parented<QAction>(tr("Add Artwork..."), this);
    connect(m_pAddArtworkAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotAddPlaylistArtwork);
    m_pRemoveArtworkAction = make_parented<QAction>(tr("Remove Artwork"), this);
    connect(m_pRemoveArtworkAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotRemovePlaylistArtwork);
    // End of AI-generated text.
    m_pDuplicatePlaylistAction = make_parented<QAction>(tr("Duplicate"), this);
    connect(m_pDuplicatePlaylistAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotDuplicatePlaylist);
    m_pDeletePlaylistAction = make_parented<QAction>(tr("Remove"), this);
    const auto removeKeySequence =
            // TODO(XXX): Qt6 replace enum | with QKeyCombination
            QKeySequence(static_cast<int>(kHideRemoveShortcutModifier) |
                    kHideRemoveShortcutKey);
    m_pDeletePlaylistAction->setShortcut(removeKeySequence);
    connect(m_pDeletePlaylistAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotDeletePlaylist);
    m_pLockPlaylistAction = make_parented<QAction>(tr("Lock"), this);
    connect(m_pLockPlaylistAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotTogglePlaylistLock);

    m_pAddToAutoDJAction = make_parented<QAction>(tr("Add to Auto DJ Queue (bottom)"), this);
    connect(m_pAddToAutoDJAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotAddToAutoDJ);
    m_pAddToAutoDJTopAction = make_parented<QAction>(tr("Add to Auto DJ Queue (top)"), this);
    connect(m_pAddToAutoDJTopAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotAddToAutoDJTop);
    m_pAddToAutoDJReplaceAction =
            make_parented<QAction>(tr("Add to Auto DJ Queue (replace)"), this);
    connect(m_pAddToAutoDJReplaceAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotAddToAutoDJReplace);

    m_pAnalyzePlaylistAction = make_parented<QAction>(tr("Analyze entire Playlist"), this);
    connect(m_pAnalyzePlaylistAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotAnalyzePlaylist);

    m_pImportPlaylistAction = make_parented<QAction>(tr("Import Playlist"), this);
    connect(m_pImportPlaylistAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotImportPlaylist);
    m_pCreateImportPlaylistAction = make_parented<QAction>(tr("Import Playlist"), this);
    connect(m_pCreateImportPlaylistAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotCreateImportPlaylist);
    m_pExportPlaylistAction = make_parented<QAction>(tr("Export Playlist"), this);
    connect(m_pExportPlaylistAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotExportPlaylist);
    m_pExportTrackFilesAction = make_parented<QAction>(tr("Export Track Files"), this);
    connect(m_pExportTrackFilesAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::slotExportTrackFiles);
#ifdef __ENGINEPRIME__
    //: "Engine DJ" is a product name and must not be translated.
    m_pExportAllPlaylistsToEngineAction = make_parented<QAction>(tr("Export to Engine DJ"), this);
    connect(m_pExportAllPlaylistsToEngineAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::exportAllPlaylists);
    //: "Engine DJ" is a product name and must not be translated.
    m_pExportPlaylistToEngineAction = make_parented<QAction>(tr("Export to Engine DJ"), this);
    connect(m_pExportPlaylistToEngineAction,
            &QAction::triggered,
            this,
            [this]() {
                int playlistId = playlistIdFromIndex(m_lastRightClickedIndex);
                if (playlistId != kInvalidPlaylistId) {
                    emit exportPlaylist(playlistId);
                }
            });
#endif

    // Mix Two: the export to a stick (Device Library Plus).
    m_pExportAllPlaylistsToDeviceAction =
            make_parented<QAction>(tr("Export to a USB stick"), this);
    connect(m_pExportAllPlaylistsToDeviceAction,
            &QAction::triggered,
            this,
            &BasePlaylistFeature::exportAllPlaylistsToDevice);
}

void BasePlaylistFeature::connectPlaylistDAO() {
    connect(&m_playlistDao,
            &PlaylistDAO::added,
            this,
            &BasePlaylistFeature::slotPlaylistTableChangedAndScrollTo);
    connect(&m_playlistDao,
            &PlaylistDAO::lockChanged,
            this,
            &BasePlaylistFeature::slotPlaylistContentOrLockChanged);
    connect(&m_playlistDao,
            &PlaylistDAO::deleted,
            this,
            &BasePlaylistFeature::slotPlaylistTableChanged);
    connect(&m_playlistDao,
            &PlaylistDAO::playlistContentChanged,
            this,
            &BasePlaylistFeature::slotPlaylistContentOrLockChanged);
    connect(&m_playlistDao,
            &PlaylistDAO::renamed,
            this,
            // In "History" just the item is renamed, while in "Playlists" the
            // entire sidebar model is rebuilt to re-sort items by name
            &BasePlaylistFeature::slotPlaylistTableRenamed);
}

int BasePlaylistFeature::playlistIdFromIndex(const QModelIndex& index) const {
    TreeItem* item = static_cast<TreeItem*>(index.internalPointer());
    if (item == nullptr) {
        return kInvalidPlaylistId;
    }

    bool ok = false;
    int playlistId = item->getData().toInt(&ok);
    if (ok) {
        return playlistId;
    } else {
        return kInvalidPlaylistId;
    }
}

// AI-generated (Claude Code). Start of AI-generated text.
int BasePlaylistFeature::folderIdOfTreeItem(const QModelIndex& index) {
    const TreeItem* pItem = static_cast<TreeItem*>(index.internalPointer());
    if (!pItem) {
        return kInvalidPlaylistFolderId;
    }
    const QString data = pItem->getData().toString();
    if (!data.startsWith(QLatin1String("folder:"))) {
        return kInvalidPlaylistFolderId;
    }
    bool ok = false;
    const int folderId = data.mid(7).toInt(&ok);
    return ok ? folderId : kInvalidPlaylistFolderId;
}
// End of AI-generated text.

void BasePlaylistFeature::selectPlaylistInSidebar(int playlistId, bool select) {
    if (playlistId == kInvalidPlaylistId) {
        return;
    }
    QModelIndex index = indexFromPlaylistId(playlistId);
    if (!index.isValid()) {
        return;
    }
    if (m_pSidebarWidget) {
        m_pSidebarWidget->selectChildIndex(index, select);
    } else {
        // AI-generated (Claude Code). Start of AI-generated text.
        // The drill-in sidebar has no tree widget: it opens the level of the
        // playlist and selects it through the sidebar model.
        emit featureSelect(this, index);
        // End of AI-generated text.
    }
}

void BasePlaylistFeature::activateChild(const QModelIndex& index) {
    //qDebug() << "BasePlaylistFeature::activateChild()" << index;
    int playlistId = playlistIdFromIndex(index);
    if (playlistId == kInvalidPlaylistId) {
        // AI-generated (Claude Code). Start of AI-generated text.
        // A folder shows the tracks of all playlists in it and below it.
        const int folderId = folderIdOfTreeItem(index);
        if (folderId != kInvalidPlaylistFolderId) {
            m_lastClickedIndex = index;
            m_lastRightClickedIndex = QModelIndex();
            emit saveModelState();
            m_pPlaylistTableModel->selectPlaylistFolder(folderId);
            emit showTrackModel(m_pPlaylistTableModel);
            emit enableCoverArtDisplay(true);
        }
        // End of AI-generated text.
        // Otherwise it may happen during initialization.
        return;
    }
    m_lastClickedIndex = index;
    m_lastRightClickedIndex = QModelIndex();
    emit saveModelState();
    m_pPlaylistTableModel->selectPlaylist(playlistId);
    emit showTrackModel(m_pPlaylistTableModel);
    emit enableCoverArtDisplay(true);
}

void BasePlaylistFeature::activatePlaylist(int playlistId) {
    // qDebug() << "BasePlaylistFeature::activatePlaylist()" << playlistId << index;
    VERIFY_OR_DEBUG_ASSERT(playlistId != kInvalidPlaylistId) {
        return;
    }
    QModelIndex index = indexFromPlaylistId(playlistId);
    VERIFY_OR_DEBUG_ASSERT(index.isValid()) {
        return;
    }
    m_lastClickedIndex = index;
    m_lastRightClickedIndex = QModelIndex();
    emit saveModelState();
    m_pPlaylistTableModel->selectPlaylist(playlistId);
    emit showTrackModel(m_pPlaylistTableModel);
    emit enableCoverArtDisplay(true);
    // Update selection
    emit featureSelect(this, m_lastClickedIndex);
}

void BasePlaylistFeature::renameItem(const QModelIndex& index) {
    m_lastRightClickedIndex = index;
    slotRenamePlaylist();
}

// AI-generated (Claude Code). Start of AI-generated text.
namespace {
// Choice: the picture in the right-click menu is at most this wide and high.
constexpr int kMenuArtworkEdge = 160;
} // namespace

void BasePlaylistFeature::setPinStateFunction(PinStateFunction pinState) {
    m_pinState = std::move(pinState);
}

void BasePlaylistFeature::addPinToMenu(QMenu* pMenu, const QModelIndex& index) {
    if (!m_pinState) {
        return;
    }
    const int state = m_pinState(index);
    if (state < 0) {
        return;
    }
    const bool pinned = state > 0;
    QAction* pAction = pMenu->addAction(
            pinned ? tr("Unpin playlist") : tr("Pin playlist"));
    const QPersistentModelIndex item(index);
    connect(pAction, &QAction::triggered, this, [this, item, pinned]() {
        if (item.isValid()) {
            emit pinPlaylistRequested(item, !pinned);
        }
    });
}

void BasePlaylistFeature::setStickListFunction(StickListFunction stickList) {
    m_stickList = std::move(stickList);
}

void BasePlaylistFeature::addExportToDeviceMenu(QMenu* pMenu, int playlistId) {
    QMenu* pExportMenu = pMenu->addMenu(tr("Export to device"));
    const QList<sidebarexport::StickTarget> sticks =
            m_stickList ? m_stickList() : QList<sidebarexport::StickTarget>();
    const QList<sidebarexport::ExportMenuEntry> entries = sidebarexport::exportMenuEntries(sticks);
    for (const auto& entry : entries) {
        QAction* pAction = pExportMenu->addAction(entry.text);
        if (entry.stickRoot.isEmpty()) {
            pAction->setToolTip(tr("Choose the stick in the export dialog."));
            connect(pAction, &QAction::triggered, this, [this, playlistId]() {
                emit exportPlaylistToDevice(playlistId);
            });
        } else {
            pAction->setToolTip(entry.stickRoot);
            const QString root = entry.stickRoot;
            connect(pAction, &QAction::triggered, this, [this, playlistId, root]() {
                emit exportPlaylistsToStick({playlistId}, root);
            });
        }
    }
}

void BasePlaylistFeature::addPlaylistArtworkToMenu(QMenu* pMenu, int playlistId) {
    // Library Protection switches off add and remove, as it does for rename.
    const bool allowed = mixxx::library::isActionAllowed(
            mixxx::library::ProtectedAction::RenameTrackSet);
    const bool hasArtwork = m_playlistDao.hasPlaylistArtwork(playlistId);
    if (hasArtwork) {
        const QImage image = mixxx::library::playlistArtworkImage(
                m_playlistDao.getPlaylistArtwork(playlistId));
        if (!image.isNull()) {
            auto* pLabel = new QLabel(pMenu);
            pLabel->setAlignment(Qt::AlignCenter);
            pLabel->setContentsMargins(4, 4, 4, 4);
            pLabel->setPixmap(QPixmap::fromImage(image).scaled(
                    kMenuArtworkEdge,
                    kMenuArtworkEdge,
                    Qt::KeepAspectRatio,
                    Qt::SmoothTransformation));
            auto* pPictureAction = new QWidgetAction(pMenu);
            pPictureAction->setDefaultWidget(pLabel);
            // The picture is the first item of the menu.
            pMenu->insertAction(pMenu->actions().value(0), pPictureAction);
        }
    }
    m_pAddArtworkAction->setText(hasArtwork ? tr("Change Artwork...") : tr("Add Artwork..."));
    m_pAddArtworkAction->setEnabled(allowed);
    m_pRemoveArtworkAction->setEnabled(allowed && hasArtwork);
    pMenu->addAction(m_pAddArtworkAction);
    pMenu->addAction(m_pRemoveArtworkAction);
}

void BasePlaylistFeature::slotAddPlaylistArtwork() {
    if (!mixxx::library::isActionAllowed(mixxx::library::ProtectedAction::RenameTrackSet)) {
        mixxx::library::showProtectionMessage(nullptr);
        return;
    }
    const int playlistId = playlistIdFromIndex(m_lastRightClickedIndex);
    if (playlistId == kInvalidPlaylistId) {
        return;
    }
    const QString filePath = QFileDialog::getOpenFileName(nullptr,
            tr("Add Artwork"),
            QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
            tr("Pictures (*.jpg *.jpeg *.png)"));
    if (filePath.isEmpty()) {
        return;
    }
    // The file of the user is only read. The library keeps its own copy.
    const QByteArray stored = mixxx::library::makePlaylistArtworkFromFile(filePath);
    if (stored.isEmpty() || !m_playlistDao.setPlaylistArtwork(playlistId, stored)) {
        librarydialogs::warning(nullptr,
                tr("Add Artwork"),
                tr("Mix Two cannot use this file. Select a JPEG or PNG picture."));
    }
}

void BasePlaylistFeature::slotRemovePlaylistArtwork() {
    if (!mixxx::library::isActionAllowed(mixxx::library::ProtectedAction::RenameTrackSet)) {
        mixxx::library::showProtectionMessage(nullptr);
        return;
    }
    const int playlistId = playlistIdFromIndex(m_lastRightClickedIndex);
    if (playlistId == kInvalidPlaylistId) {
        return;
    }
    m_playlistDao.removePlaylistArtwork(playlistId);
}
// End of AI-generated text.

void BasePlaylistFeature::slotRenamePlaylist() {
    // AI-generated (Claude Code). Start of AI-generated text.
    // Library Protection is on: nothing changes.
    if (!mixxx::library::isActionAllowed(mixxx::library::ProtectedAction::RenameTrackSet)) {
        mixxx::library::showProtectionMessage(nullptr);
        return;
    }
    // End of AI-generated text.
    int playlistId = playlistIdFromIndex(m_lastRightClickedIndex);
    if (playlistId == kInvalidPlaylistId) {
        return;
    }
    QString oldName = m_playlistDao.getPlaylistName(playlistId);
    bool locked = m_playlistDao.isPlaylistLocked(playlistId);

    if (locked) {
        qDebug() << "Skipping playlist rename because playlist" << playlistId
                 << oldName << "is locked.";
        return;
    }
    QString newName;
    bool validNameGiven = false;

    while (!validNameGiven) {
        bool ok = false;
        newName = librarydialogs::getText(menuParent(m_pSidebarWidget),
                tr("Rename Playlist"),
                tr("Enter new name for playlist:"),
                QLineEdit::Normal,
                oldName,
                &ok)
                          .trimmed();
        if (!ok || oldName == newName) {
            return;
        }

        int existingId = m_playlistDao.getPlaylistIdFromName(newName);

        if (existingId != kInvalidPlaylistId) {
            librarydialogs::warning(nullptr,
                    tr("Renaming Playlist Failed"),
                    tr("A playlist by that name already exists."));
        } else if (newName.isEmpty()) {
            librarydialogs::warning(nullptr,
                    tr("Renaming Playlist Failed"),
                    tr("A playlist cannot have a blank name."));
        } else {
            validNameGiven = true;
        }
    }

    m_playlistDao.renamePlaylist(playlistId, newName);
}

void BasePlaylistFeature::slotDuplicatePlaylist() {
    int oldPlaylistId = playlistIdFromIndex(m_lastRightClickedIndex);
    if (oldPlaylistId == kInvalidPlaylistId) {
        return;
    }

    QString oldName = m_playlistDao.getPlaylistName(oldPlaylistId);

    QString name;
    bool validNameGiven = false;

    while (!validNameGiven) {
        bool ok = false;
        name = librarydialogs::getText(menuParent(m_pSidebarWidget),
                tr("Duplicate Playlist"),
                tr("Enter name for new playlist:"),
                QLineEdit::Normal,
                //: Appendix to default name when duplicating a playlist
                oldName + tr("_copy", "//:"),
                &ok)
                       .trimmed();
        if (!ok || oldName == name) {
            return;
        }

        int existingId = m_playlistDao.getPlaylistIdFromName(name);

        if (existingId != kInvalidPlaylistId) {
            librarydialogs::warning(nullptr,
                    tr("Playlist Creation Failed"),
                    tr("A playlist by that name already exists."));
        } else if (name.isEmpty()) {
            librarydialogs::warning(nullptr,
                    tr("Playlist Creation Failed"),
                    tr("A playlist cannot have a blank name."));
        } else {
            validNameGiven = true;
        }
    }

    int newPlaylistId = m_playlistDao.createPlaylist(name);

    if (newPlaylistId != kInvalidPlaylistId) {
        m_playlistDao.copyPlaylistTracks(oldPlaylistId, newPlaylistId);
        // The copy goes into the same folder as the original.
        const int folderId = m_playlistDao.getPlaylistFolderId(oldPlaylistId);
        if (folderId != kInvalidPlaylistFolderId) {
            m_playlistDao.setPlaylistFolder(newPlaylistId, folderId);
        }
    }
}

void BasePlaylistFeature::slotTogglePlaylistLock() {
    int playlistId = playlistIdFromIndex(m_lastRightClickedIndex);
    if (playlistId == kInvalidPlaylistId) {
        return;
    }
    bool locked = !m_playlistDao.isPlaylistLocked(playlistId);

    if (!m_playlistDao.setPlaylistLocked(playlistId, locked)) {
        qDebug() << "Failed to toggle lock of playlistId " << playlistId;
    }
}

void BasePlaylistFeature::slotCreatePlaylist() {
    QString name;
    bool validNameGiven = false;

    // AI-generated (Claude Code). Start of AI-generated text.
    // The dialogs have a parent in the skin and an object name, so the skin
    // gives them its colours.
    QWidget* pParent = menuParent(m_pSidebarWidget);
    const auto warn = [pParent](const QString& text) {
        const auto pBoxOwner = librarydialogs::makeMessageBox(QMessageBox::Warning,
                tr("Playlist Creation Failed"),
                text,
                QMessageBox::Ok,
                pParent);
        QMessageBox& box = *pBoxOwner;
        box.exec();
    };
    // End of AI-generated text.
    while (!validNameGiven) {
        const auto pDialogOwner = librarydialogs::makeInputDialog(pParent);
        QInputDialog& dialog = *pDialogOwner;
        dialog.setWindowTitle(tr("Create New Playlist"));
        dialog.setLabelText(tr("Enter name for new playlist:"));
        dialog.setTextValue(tr("Untitled Playlist"));
        if (dialog.exec() != QDialog::Accepted) {
            return;
        }
        name = dialog.textValue().trimmed();

        int existingId = m_playlistDao.getPlaylistIdFromName(name);

        if (existingId != kInvalidPlaylistId) {
            warn(tr("A playlist by that name already exists."));
        } else if (name.isEmpty()) {
            warn(tr("A playlist cannot have a blank name."));
        } else {
            validNameGiven = true;
        }
    }

    // Read before creating: the sidebar rebuild that follows resets the
    // right-clicked index.
    const int folderId = folderIdForNewPlaylist();
    int playlistId = m_playlistDao.createPlaylist(name);

    if (playlistId == kInvalidPlaylistId) {
        librarydialogs::warning(nullptr,
                tr("Playlist Creation Failed"),
                tr("An unknown error occurred while creating playlist: ") + name);
        return;
    }
    if (folderId != kInvalidPlaylistFolderId) {
        m_playlistDao.setPlaylistFolder(playlistId, folderId);
    }
}

// AI-generated (Claude Code). Start of AI-generated text.
// static
std::optional<QList<TrackId>> BasePlaylistFeature::askAboutDuplicateTracks(
        const PlaylistDAO& playlistDao,
        int playlistId,
        const QList<TrackId>& trackIds,
        QWidget* pParent) {
    if (playlistDao.getHiddenType(playlistId) != PlaylistDAO::PLHT_NOT_HIDDEN) {
        return trackIds;
    }
    const QList<TrackId> newTrackIds =
            playlistDao.tracksNotInPlaylist(playlistId, trackIds);
    int duplicateCount = 0;
    for (const TrackId& trackId : trackIds) {
        if (playlistDao.isTrackInPlaylist(trackId, playlistId)) {
            ++duplicateCount;
        }
    }
    if (duplicateCount == 0) {
        return trackIds;
    }

    // Choice: the wording of this question and the button names.
    const auto pBoxOwner = librarydialogs::makeMessageBox(QMessageBox::Question,
            tr("Tracks are in the playlist"),
            //: %n is the number of tracks that the playlist holds already
            tr("Tracks in this playlist already: %n.", nullptr, duplicateCount),
            QMessageBox::NoButton,
            pParent);
    QMessageBox& box = *pBoxOwner;
    box.setInformativeText(tr("Add them again or skip them?"));
    QPushButton* pAddButton = box.addButton(tr("Add them"), QMessageBox::AcceptRole);
    QPushButton* pSkipButton = box.addButton(tr("Skip duplicates"), QMessageBox::ActionRole);
    box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(pSkipButton);
    box.exec();
    if (box.clickedButton() == pAddButton) {
        return trackIds;
    }
    if (box.clickedButton() == pSkipButton) {
        return newTrackIds;
    }
    return std::nullopt;
}
// End of AI-generated text.

/// Returns a playlist that is a sibling inside the same parent
/// as the start index
int BasePlaylistFeature::getSiblingPlaylistIdOf(QModelIndex& start) {
    QModelIndex nextIndex = start.sibling(start.row() + 1, start.column());
    if (!nextIndex.isValid() && start.row() > 0) {
        // No playlist below, looking above.
        nextIndex = start.sibling(start.row() - 1, start.column());
    }
    if (nextIndex.isValid()) {
        TreeItem* pTreeItem = m_pSidebarModel->getItem(nextIndex);
        DEBUG_ASSERT(pTreeItem != nullptr);
        if (!pTreeItem->hasChildren()) {
            return playlistIdFromIndex(nextIndex);
        }
    }
    return kInvalidPlaylistId;
}

void BasePlaylistFeature::deleteItem(const QModelIndex& index) {
    m_lastRightClickedIndex = index;
    slotDeletePlaylist();
}

void BasePlaylistFeature::slotDeletePlaylist() {
    // AI-generated (Claude Code). Start of AI-generated text.
    // Library Protection is on: nothing changes.
    if (!mixxx::library::isActionAllowed(mixxx::library::ProtectedAction::DeleteTrackSet)) {
        mixxx::library::showProtectionMessage(nullptr);
        return;
    }
    // End of AI-generated text.
    //qDebug() << "slotDeletePlaylist() row:" << m_lastRightClickedIndex.data();
    if (!m_lastRightClickedIndex.isValid()) {
        return;
    }

    int playlistId = playlistIdFromIndex(m_lastRightClickedIndex);
    if (playlistId == kInvalidPlaylistId) {
        return;
    }

    bool locked = m_playlistDao.isPlaylistLocked(playlistId);
    if (locked) {
        qDebug() << "Skipping playlist deletion because playlist" << playlistId << "is locked.";
        return;
    }

    QMessageBox::StandardButton btn = askConfirmDeletion(menuParent(m_pSidebarWidget),
            tr("Do you really want to delete playlist <b>%1</b>?")
                    .arg(m_playlistDao.getPlaylistName(playlistId)),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
    if (btn == QMessageBox::No) {
        return;
    }

    m_playlistDao.deletePlaylist(playlistId);
}

void BasePlaylistFeature::slotImportPlaylist() {
    //qDebug() << "slotImportPlaylist() row:" << m_lastRightClickedIndex.data();
    const QString playlistFile = getPlaylistFile();
    if (playlistFile.isEmpty()) {
        return;
    }
    int playlistId = playlistIdFromIndex(m_lastRightClickedIndex);
    if (playlistId == kInvalidPlaylistId) {
        return;
    }
    if (m_playlistDao.isPlaylistLocked(playlistId)) {
        qDebug() << "Can't import a playlist into locked playlist" << playlistId
                 << m_playlistDao.getPlaylistName(playlistId);
        return;
    }

    // Update the import/export playlist directory
    QFileInfo fileDirectory(playlistFile);
    m_pConfig->set(kConfigKeyLastImportExportPlaylistDirectory,
            ConfigValue(fileDirectory.absoluteDir().canonicalPath()));

    slotImportPlaylistFile(playlistFile, playlistId);
}

void BasePlaylistFeature::slotImportPlaylistFile(const QString& playlistFile,
        int playlistId) {
    if (playlistFile.isEmpty()) {
        return;
    }
    if (m_playlistDao.isPlaylistLocked(playlistId)) {
        qDebug() << "Can't import a playlist into locked playlist" << playlistId
                 << m_playlistDao.getPlaylistName(playlistId);
        return;
    }
    // The user has picked a new directory via a file dialog. This means the
    // system sandboxer (if we are sandboxed) has granted us permission to this
    // folder. We don't need access to this file on a regular basis so we do not
    // register a security bookmark.

    // Create a temporary PlaylistTableModel for the Playlist the entries shall be imported to.
    // This is used as a proxy object to write to the database.
    // We cannot use m_pPlaylistTableModel since it might have another playlist selected which
    // is not the playlist that received the right-click.
    std::unique_ptr<PlaylistTableModel> pPlaylistTableModel =
            std::make_unique<PlaylistTableModel>(this,
                    m_pLibrary->trackCollectionManager(),
                    "mixxx.db.model.playlist_export");
    pPlaylistTableModel->selectPlaylist(playlistId);
    pPlaylistTableModel->setSort(
            pPlaylistTableModel->fieldIndex(
                    ColumnCache::COLUMN_PLAYLISTTRACKSTABLE_POSITION),
            Qt::AscendingOrder);
    pPlaylistTableModel->select();

    const QList<QString> allLocations = Parser::parseAllLocations(playlistFile);
    const QString basePath = QFileInfo(playlistFile).canonicalPath();

    QList<QString> locations;
    for (const auto& rawLocation : allLocations) {
        if (rawLocation.trimmed().isEmpty()) {
            continue;
        }
        mixxx::FileInfo trackFile =
                Parser::playlistEntryToFileInfo(rawLocation, basePath);

#if defined(__APPLE__)
        if (Sandbox::enabled() && !trackFile.isReadable() &&
                !Sandbox::canAccess(&trackFile)) {
            // The file may be inaccessible due to macOS App Sandbox rather
            // than genuinely missing. Request access to the containing
            // directory to obtain a security-scoped bookmark, then retry.
            mixxx::FileInfo dirInfo(trackFile.locationPath());
            if (Sandbox::askForAccess(&dirInfo)) {
                trackFile.refresh();
            } else {
                // User cancelled — stop prompting to avoid repeated dialogs.
                qWarning() << "Sandbox access denied or cancelled for"
                           << trackFile.locationPath();
                break;
            }
        }
#endif

        if (trackFile.checkFileExists()) {
            locations.append(trackFile.location());
        } else {
            qInfo() << "File" << trackFile.location() << "from playlist"
                    << playlistFile << "does not exist.";
        }
    }
    // Iterate over the List that holds locations of playlist entries
    pPlaylistTableModel->addTracks(QModelIndex(), locations);
}

void BasePlaylistFeature::slotCreateImportPlaylist() {
    // Get file to read
    const QStringList playlistFiles = LibraryFeature::getPlaylistFiles();
    if (playlistFiles.isEmpty()) {
        return;
    }

    // Set last import directory
    QFileInfo fileDirectory(playlistFiles.first());
    m_pConfig->set(kConfigKeyLastImportExportPlaylistDirectory,
            ConfigValue(fileDirectory.absoluteDir().canonicalPath()));

    int lastPlaylistId = kInvalidPlaylistId;

    // For each selected element create a different playlist.
    for (const QString& playlistFile : playlistFiles) {
        const QFileInfo fileInfo(playlistFile);
        // Get a valid name
        const QString baseName = fileInfo.completeBaseName();
        QString name = baseName;
        // Check if there already is a playlist by that name. If yes, add
        // increasing suffix (1++) until we find an unused name.
        int i = 1;
        while (m_playlistDao.getPlaylistIdFromName(name) != kInvalidPlaylistId) {
            name = baseName + QChar(' ') + QString::number(i);
            ++i;
        }

        lastPlaylistId = m_playlistDao.createPlaylist(name);
        if (lastPlaylistId == kInvalidPlaylistId) {
            librarydialogs::warning(nullptr,
                    tr("Playlist Creation Failed"),
                    tr("An unknown error occurred while creating playlist: ") + name);
            return;
        }

        slotImportPlaylistFile(playlistFile, lastPlaylistId);
    }
    activatePlaylist(lastPlaylistId);
}

void BasePlaylistFeature::slotExportPlaylist() {
    int playlistId = playlistIdFromIndex(m_lastRightClickedIndex);
    if (playlistId == kInvalidPlaylistId) {
        return;
    }
    QString playlistName = m_playlistDao.getPlaylistName(playlistId);
    // replace separator character with something generic
    playlistName = playlistName.replace(QDir::separator(), kUnsafeFilenameReplacement);
    qDebug() << "Export playlist" << playlistName;

    QString lastPlaylistDirectory = m_pConfig->getValue(
            kConfigKeyLastImportExportPlaylistDirectory,
            QStandardPaths::writableLocation(QStandardPaths::MusicLocation));

    // Open a dialog to let the user choose the file location for playlist export.
    // The location is set to the last used directory for import/export and the file
    // name to the playlist name.
    const QString fileLocation = getFilePathWithVerifiedExtensionFromFileDialog(
            tr("Export Playlist"),
            lastPlaylistDirectory.append("/").append(playlistName).append(".m3u"),
            tr("M3U Playlist (*.m3u);;M3U8 Playlist (*.m3u8);;"
               "PLS Playlist (*.pls);;Text CSV (*.csv);;Readable Text (*.txt)"),
            tr("M3U Playlist (*.m3u)"));
    // Exit method if the file name is empty because the user cancelled the save dialog.
    if (fileLocation.isEmpty()) {
        return;
    }

    // Update the import/export playlist directory
    QFileInfo fileDirectory(fileLocation);
    m_pConfig->set(kConfigKeyLastImportExportPlaylistDirectory,
            ConfigValue(fileDirectory.absoluteDir().canonicalPath()));

    // The user has picked a new directory via a file dialog. This means the
    // system sandboxer (if we are sandboxed) has granted us permission to this
    // folder. We don't need access to this file on a regular basis so we do not
    // register a security bookmark.

    // Create a new table model since the main one might have an active search.
    // This will only export songs that we think exist on default
    std::unique_ptr<PlaylistTableModel> pPlaylistTableModel =
            std::make_unique<PlaylistTableModel>(this,
                    m_pLibrary->trackCollectionManager(),
                    "mixxx.db.model.playlist_export",
                    m_keepHiddenTracks);

    emit saveModelState();
    pPlaylistTableModel->selectPlaylist(playlistId);
    pPlaylistTableModel->setSort(
            pPlaylistTableModel->fieldIndex(
                    ColumnCache::COLUMN_PLAYLISTTRACKSTABLE_POSITION),
            Qt::AscendingOrder);
    pPlaylistTableModel->select();

    // check config if relative paths are desired
    bool useRelativePath = m_pConfig->getValue<bool>(
            kUseRelativePathOnExportConfigKey);

    if (fileLocation.endsWith(".csv", Qt::CaseInsensitive)) {
        ParserCsv::writeCSVFile(fileLocation, pPlaylistTableModel.get(), useRelativePath);
    } else if (fileLocation.endsWith(".txt", Qt::CaseInsensitive)) {
        if (m_playlistDao.getHiddenType(pPlaylistTableModel->getPlaylist()) ==
                PlaylistDAO::PLHT_SET_LOG) {
            ParserCsv::writeReadableTextFile(fileLocation, pPlaylistTableModel.get(), true);
        } else {
            ParserCsv::writeReadableTextFile(fileLocation, pPlaylistTableModel.get(), false);
        }
    } else {
        // Create and populate a list of files of the playlist
        QList<QString> playlistItems;
        int rows = pPlaylistTableModel->rowCount();
        for (int i = 0; i < rows; ++i) {
            QModelIndex index = pPlaylistTableModel->index(i, 0);
            playlistItems << pPlaylistTableModel->getTrackLocation(index);
        }
        exportPlaylistItemsIntoFile(
                fileLocation,
                playlistItems,
                useRelativePath);
    }
}

void BasePlaylistFeature::slotExportTrackFiles() {
    int playlistId = playlistIdFromIndex(m_lastRightClickedIndex);
    if (playlistId == kInvalidPlaylistId) {
        return;
    }
    std::unique_ptr<PlaylistTableModel> pPlaylistTableModel =
            std::make_unique<PlaylistTableModel>(this,
                    m_pLibrary->trackCollectionManager(),
                    "mixxx.db.model.playlist_export");

    emit saveModelState();
    pPlaylistTableModel->selectPlaylist(playlistId);
    pPlaylistTableModel->setSort(pPlaylistTableModel->fieldIndex(
                                         ColumnCache::COLUMN_PLAYLISTTRACKSTABLE_POSITION),
            Qt::AscendingOrder);
    pPlaylistTableModel->select();

    int rows = pPlaylistTableModel->rowCount();
    TrackPointerList tracks;
    for (int i = 0; i < rows; ++i) {
        QModelIndex index = pPlaylistTableModel->index(i, 0);
        auto pTrack = pPlaylistTableModel->getTrack(index);
        VERIFY_OR_DEBUG_ASSERT(pTrack != nullptr) {
            continue;
        }
        tracks.push_back(pTrack);
    }

    if (tracks.isEmpty()) {
        return;
    }

    TrackExportWizard track_export(nullptr, m_pConfig, tracks);
    track_export.exportTracks();
}

void BasePlaylistFeature::slotAddToAutoDJ() {
    //qDebug() << "slotAddToAutoDJ() row:" << m_lastRightClickedIndex.data();
    addToAutoDJ(PlaylistDAO::AutoDJSendLoc::BOTTOM);
}

void BasePlaylistFeature::slotAddToAutoDJTop() {
    //qDebug() << "slotAddToAutoDJTop() row:" << m_lastRightClickedIndex.data();
    addToAutoDJ(PlaylistDAO::AutoDJSendLoc::TOP);
}

void BasePlaylistFeature::slotAddToAutoDJReplace() {
    //qDebug() << "slotAddToAutoDJReplace() row:" << m_lastRightClickedIndex.data();
    addToAutoDJ(PlaylistDAO::AutoDJSendLoc::REPLACE);
}

void BasePlaylistFeature::addToAutoDJ(PlaylistDAO::AutoDJSendLoc loc) {
    //qDebug() << "slotAddToAutoDJ() row:" << m_lastRightClickedIndex.data();
    if (m_lastRightClickedIndex.isValid()) {
        int playlistId = playlistIdFromIndex(m_lastRightClickedIndex);
        if (playlistId >= 0) {
            // Insert this playlist
            m_playlistDao.addPlaylistToAutoDJQueue(playlistId, loc);
        }
    }
}

void BasePlaylistFeature::slotAnalyzePlaylist() {
    if (m_lastRightClickedIndex.isValid()) {
        int playlistId = playlistIdFromIndex(m_lastRightClickedIndex);
        if (playlistId >= 0) {
            const QList<TrackId> ids = m_playlistDao.getTrackIds(playlistId);
            QList<AnalyzerScheduledTrack> tracks;
            for (auto id : ids) {
                tracks.append(id);
            }
            emit analyzeTracks(tracks);
        }
    }
}

TreeItemModel* BasePlaylistFeature::sidebarModel() const {
    return m_pSidebarModel;
}

void BasePlaylistFeature::bindLibraryWidget(WLibrary* pLibraryWidget,
        KeyboardEventFilter* pKeyboard) {
    Q_UNUSED(pKeyboard);
    WLibraryTextBrowser* pEdit = new WLibraryTextBrowser(pLibraryWidget);
    pEdit->setHtml(getRootViewHtml());
    pEdit->setOpenLinks(false);
    connect(pEdit,
            &WLibraryTextBrowser::anchorClicked,
            this,
            &BasePlaylistFeature::htmlLinkClicked);
    m_pLibraryWidget = QPointer(pLibraryWidget);
    m_pLibraryWidget->registerView(m_rootViewName, pEdit);
}

void BasePlaylistFeature::bindSidebarWidget(WLibrarySidebar* pSidebarWidget) {
    // store the sidebar widget pointer for later use in onRightClickChild
    DEBUG_ASSERT(!m_pSidebarWidget);
    m_pSidebarWidget = pSidebarWidget;
}

void BasePlaylistFeature::htmlLinkClicked(const QUrl& link) {
    if (QString(link.path()) == "create") {
        // Create at the top level, not in the last right-clicked folder.
        m_lastRightClickedIndex = QModelIndex();
        slotCreatePlaylist();
    } else {
        qDebug() << "Unknown playlist link clicked" << link.path();
    }
}

QString BasePlaylistFeature::fetchPlaylistLabel(int playlistId) {
    // This queries the temporary id/count/duration table that was has been created
    // by the features' createPlaylistLabels() (updated each time playlists are added/removed)
    QSqlDatabase database =
            m_pLibrary->trackCollectionManager()->internalCollection()->database();
    VERIFY_OR_DEBUG_ASSERT(database.tables(QSql::Views).contains(m_countsDurationTableName)) {
        qWarning() << "BasePlaylistFeature: view" << m_countsDurationTableName
                   << "does not exist! Can't fetch label for playlist" << playlistId;
        return QString();
    }
    QSqlTableModel playlistTableModel(this, database);
    playlistTableModel.setTable(m_countsDurationTableName);
    const QString filter = "id=" + QString::number(playlistId);
    playlistTableModel.setFilter(filter);
    playlistTableModel.select();
    while (playlistTableModel.canFetchMore()) {
        playlistTableModel.fetchMore();
    }
    QSqlRecord record = playlistTableModel.record();
    int nameColumn = record.indexOf("name");
    int countColumn = record.indexOf("count");
    int durationColumn = record.indexOf("durationSeconds");

    DEBUG_ASSERT(playlistTableModel.rowCount() <= 1);
    if (playlistTableModel.rowCount() > 0) {
        QString name =
                playlistTableModel.data(playlistTableModel.index(0, nameColumn))
                        .toString();
        int count = playlistTableModel
                            .data(playlistTableModel.index(0, countColumn))
                            .toInt();
        int duration =
                playlistTableModel
                        .data(playlistTableModel.index(0, durationColumn))
                        .toInt();
        return createPlaylistLabel(name, count, duration);
    }
    return QString();
}

void BasePlaylistFeature::updateChildModel(const QSet<int>& playlistIds) {
    // qDebug() << "BasePlaylistFeature::updateChildModel() for"
    //          << playlistIds.count() << "playlist(s)";
    if (playlistIds.isEmpty()) {
        return;
    }

    // Playlists can be nested in folders (and history items in years), so
    // walk the whole tree.
    const auto updateItems = [&](const auto& self, const QList<TreeItem*>& items) -> void {
        for (TreeItem* pTreeItem : items) {
            DEBUG_ASSERT(pTreeItem != nullptr);
            if (pTreeItem->hasChildren()) {
                self(self, pTreeItem->children());
                continue;
            }
            bool ok = false;
            const int id = pTreeItem->getData().toInt(&ok);
            if (ok && id != kInvalidPlaylistId && playlistIds.contains(id)) {
                pTreeItem->setLabel(fetchPlaylistLabel(id));
                decorateChild(pTreeItem, id);
                markTreeItem(pTreeItem);
            }
        }
    };
    updateItems(updateItems, m_pSidebarModel->getRootItem()->children());
    m_pSidebarModel->triggerRepaint();
}

/// Clears the child model dynamically, but the invisible root item remains
void BasePlaylistFeature::clearChildModel() {
    m_lastClickedIndex = QModelIndex();
    m_lastRightClickedIndex = QModelIndex();
    m_pSidebarModel->removeRows(0, m_pSidebarModel->rowCount());
}

QModelIndex BasePlaylistFeature::indexFromPlaylistId(int playlistId) {
    QVariant variantId = QVariant(playlistId);
    QModelIndexList results = m_pSidebarModel->match(
            m_pSidebarModel->getRootIndex(),
            TreeItemModel::kDataRole,
            variantId,
            1,
            Qt::MatchWrap | Qt::MatchExactly | Qt::MatchRecursive);
    if (!results.isEmpty()) {
        return results.front();
    }
    return QModelIndex();
}

bool BasePlaylistFeature::isChildIndexSelectedInSidebar(const QModelIndex& index) {
    return m_pSidebarWidget && m_pSidebarWidget->isChildIndexSelected(index);
};

void BasePlaylistFeature::slotTrackSelected(TrackId trackId) {
    m_selectedTrackId = trackId;
    m_playlistDao.getPlaylistsTrackIsIn(m_selectedTrackId, &m_playlistIdsOfSelectedTrack);

    bool shouldRootBeBold = false;

    for (int row = 0; row < m_pSidebarModel->rowCount(); ++row) {
        QModelIndex index = m_pSidebarModel->index(row, 0);
        TreeItem* pTreeItem = m_pSidebarModel->getItem(index);
        DEBUG_ASSERT(pTreeItem != nullptr);

        // If any child item is marked bold, the root item must be, too
        if (markTreeItem(pTreeItem)) {
            shouldRootBeBold = true;
        }
    }

    m_pSidebarModel->getRootItem()->setBold(shouldRootBeBold);

    m_pSidebarModel->triggerRepaint();
}

bool BasePlaylistFeature::markTreeItem(TreeItem* pTreeItem) {
    bool ok;
    bool isBold = false;
    int playlistId = pTreeItem->getData().toInt(&ok);
    if (ok) {
        isBold = m_playlistIdsOfSelectedTrack.contains(playlistId);
    }

    if (pTreeItem->hasChildren()) {
        QList<TreeItem*> children = pTreeItem->children();
        for (int i = 0; i < children.size(); i++) {
            if (markTreeItem(children.at(i))) {
                isBold = true;
            }
        }
    }

    pTreeItem->setBold(isBold);

    return isBold;
}

QString BasePlaylistFeature::createPlaylistLabel(const QString& name,
        int count,
        int duration) const {
    // Show duration only if playlist has tracks
    const QString durationText = count > 0
            ? mixxx::Duration::formatTime(
                      duration, mixxx::Duration::Precision::SECONDS)
            : QString();
    // AI-generated (Claude Code). Start of AI-generated text.
    // The count and the duration show only when the user switches them on in
    // the library preferences.
    return mixxx::library::sidebarLabel(name,
            count,
            durationText,
            m_pConfig->getValue(
                    mixxx::library::prefs::kShowTrackCountInSidebarConfigKey,
                    mixxx::library::prefs::kShowTrackCountInSidebarDefault));
    // End of AI-generated text.
}

void BasePlaylistFeature::slotResetSelectedTrack() {
    slotTrackSelected(TrackId{});
}
