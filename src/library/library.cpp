#include "library/library.h"
#include "library/librarydialogs.h"

#include <QApplication>
#include <QDir>
#include <QFutureWatcher>
#include <QMessageBox>
#include <QTimer>
#include <QtConcurrent>
#include <algorithm>

#include "control/controlobject.h"
#include "control/controlpushbutton.h"
#include "controllers/keyboard/keyboardeventfilter.h"
#include "library/analysis/analysisfeature.h"
#include "library/autodj/autodjfeature.h"
#include "library/playlistexportcontrols.h"
#include "library/playlisttablemodel.h"
#include "library/sidebar/sidebarexport.h"
#include "library/banshee/bansheefeature.h"
#include "library/browse/browsefeature.h"
#include "library/dateformatbroadcaster.h"
#include "library/export/deviceexporter.h"
#ifdef __ENGINEPRIME__
#include "library/export/libraryexporter.h"
#endif
#include "library/externaltrackcollection.h"
#include "library/itunes/itunesfeature.h"
#include "library/library_prefs.h"
#include "library/libraryprotection.h"
#include "library/libraryviewprefs.h"
#include "library/librarycontrol.h"
#include "library/libraryfeature.h"
#include "library/mixxxlibraryfeature.h"
#include "library/recording/recordingfeature.h"
#include "library/rekordbox/rekordboxfeature.h"
#include "library/rhythmbox/rhythmboxfeature.h"
#include "library/serato/seratofeature.h"
#include "library/sidebar/pinnedplaylists.h"
#include "library/sidebar/sidebarpath.h"
#include "library/sidebar/sidebarstyle.h"
#include "library/sidebarmodel.h"
// AI-generated (Claude Code). Start of AI-generated text.
#include "library/categories/categoriesfeature.h"
// End of AI-generated text.
#include "library/tags/tagsfeature.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "library/trackmodel.h"
#include "library/trackset/crate/cratefeature.h"
#include "library/trackset/playlistfeature.h"
#include "library/trackset/setlogfeature.h"
#include "library/traktor/traktorfeature.h"
#include "mixer/playermanager.h"
#include "moc_library.cpp"
#include "util/assert.h"
#include "util/logger.h"
#include "util/sandbox.h"
#include "widget/whotcuebanks.h"
#include "widget/wlibrary.h"
#include "widget/wdrillsidebar.h"
#include "widget/wlibrarysidebar.h"
#include "widget/wsearchlineedit.h"
#include "widget/wtracktableview.h"

namespace {

const mixxx::Logger kLogger("Library");

} // namespace

using namespace mixxx::library::prefs;

// This is the name which we use to register the WTrackTableView with the
// WLibrary
const QString Library::m_sTrackViewName = QStringLiteral("WTrackTableView");

const QString Library::kAutoDJViewName = QStringLiteral("Auto DJ");
// AI-generated (Claude Code). Start of AI-generated text.
const QString Library::kHotCueBanksViewName = QStringLiteral("Hot Cue Banks");
// End of AI-generated text.

// The default row height of the library.
const int Library::kDefaultRowHeightPx = 20;

Library::Library(
        QObject* parent,
        UserSettingsPointer pConfig,
        mixxx::DbConnectionPoolPtr pDbConnectionPool,
        TrackCollectionManager* pTrackCollectionManager,
        PlayerManager* pPlayerManager,
        RecordingManager* pRecordingManager)
        : QObject(parent),
          m_pConfig(pConfig),
          m_pDbConnectionPool(std::move(pDbConnectionPool)),
          m_pTrackCollectionManager(pTrackCollectionManager),
          m_pSidebarModel(make_parented<SidebarModel>(this)),
          m_pLibraryControl(make_parented<LibraryControl>(this)),
          m_pLibraryWidget(nullptr),
          m_pKeyNotation(std::make_unique<ControlObject>(
                  mixxx::library::prefs::kKeyNotationConfigKey, false)) {
    qRegisterMetaType<LibraryRemovalType>("LibraryRemovalType");

    // AI-generated (Claude Code). Start of AI-generated text.
    // Library Protection is read before any track list or sidebar item exists.
    mixxx::library::loadLibraryProtection(m_pConfig);
    // End of AI-generated text.

    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    // Once, before the skin loads: a "tree" that the old preference page wrote
    // without a choice is removed, so the skin's default sidebar shows.
    mixxx::library::migrateSidebarStyleConfig(m_pConfig);
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    // The button "Export playlist to device" shows while a playlist or a
    // history list is in the track list.
    m_pPlaylistExportControls = std::make_unique<PlaylistExportControls>();
    connect(m_pPlaylistExportControls.get(),
            &PlaylistExportControls::exportPlaylistRequested,
            this,
            &Library::exportPlaylistToDevice);
    // End of AI-generated text.

    // AI-generated (Claude Code). Start of AI-generated text.
    // The Hot Cue Banks button of the skin opens the Hot Cue Banks view.
    m_pShowHotCueBanks = std::make_unique<ControlPushButton>(
            ConfigKey(QStringLiteral("[Library]"), QStringLiteral("show_hot_cue_banks")));
    connect(m_pShowHotCueBanks.get(),
            &ControlPushButton::valueChanged,
            this,
            [this](double value) {
                if (value > 0) {
                    showHotCueBanks();
                }
            });
    // End of AI-generated text.

    DateFormatChangedBroadcaster::createInstance();

    connect(m_pTrackCollectionManager,
            &TrackCollectionManager::libraryScanFinished,
            this,
            &Library::slotRefreshLibraryModels);

    // TODO(rryan) -- turn this construction / adding of features into a static
    // method or something -- CreateDefaultLibrary
    m_pMixxxLibraryFeature = make_parented<MixxxLibraryFeature>(
            this,
            m_pConfig);
    addFeature(m_pMixxxLibraryFeature);
#ifdef __ENGINEPRIME__
    connect(m_pMixxxLibraryFeature,
            &MixxxLibraryFeature::exportLibrary,
            this,
            &Library::exportLibrary,
            Qt::DirectConnection /* signal-to-signal */);
#endif
    connect(m_pMixxxLibraryFeature,
            &MixxxLibraryFeature::exportLibraryToDevice,
            this,
            &Library::exportLibraryToDevice,
            Qt::DirectConnection /* signal-to-signal */);

    m_pAutoDJFeature = make_parented<AutoDJFeature>(this, m_pConfig, pPlayerManager);
    addFeature(m_pAutoDJFeature);

    m_pPlaylistFeature = make_parented<PlaylistFeature>(this, UserSettingsPointer(m_pConfig));
    addFeature(m_pPlaylistFeature);
#ifdef __ENGINEPRIME__
    connect(m_pPlaylistFeature,
            &PlaylistFeature::exportAllPlaylists,
            this,
            &Library::exportLibrary, // signal-to-signal
            Qt::DirectConnection);
    connect(m_pPlaylistFeature,
            &PlaylistFeature::exportPlaylist,
            this,
            &Library::exportPlaylist, // signal-to-signal
            Qt::DirectConnection);
#endif
    connect(m_pPlaylistFeature,
            &PlaylistFeature::exportAllPlaylistsToDevice,
            this,
            &Library::exportLibraryToDevice, // signal-to-signal
            Qt::DirectConnection);
    connect(m_pPlaylistFeature,
            &PlaylistFeature::exportPlaylistToDevice,
            this,
            &Library::exportPlaylistToDevice, // signal-to-signal
            Qt::DirectConnection);
    // AI-generated (Claude Code). Start of AI-generated text.
    connect(m_pPlaylistFeature,
            &PlaylistFeature::exportPlaylistsToStick,
            this,
            &Library::exportPlaylistsToStick, // signal-to-signal
            Qt::DirectConnection);
    // End of AI-generated text.

    m_pCrateFeature = make_parented<CrateFeature>(this, m_pConfig);
    addFeature(m_pCrateFeature);
    // AI-generated (Claude Code). Start of AI-generated text.
    // Mix Two: the tags editor. Temporary until the Categories page hosts it.
    auto* pTagsFeature = new TagsFeature(this, m_pConfig);
    addFeature(pTagsFeature);
    // The Categories page of the drill-in sidebar: one feature in its own
    // sidebar model (not in the Library sidebar). It opens the same editor.
    m_pCategoriesSidebarModel = make_parented<SidebarModel>(this);
    m_pCategoriesFeature = new CategoriesFeature(this,
            m_pConfig,
            m_pTrackCollectionManager->internalCollection()->database());
    m_pCategoriesSidebarModel->addLibraryFeature(m_pCategoriesFeature);
    wireFeature(m_pCategoriesFeature);
    // The editor's categories list sets the rows of the Categories page.
    connect(pTagsFeature,
            &TagsFeature::categoriesListChanged,
            m_pCategoriesFeature,
            &CategoriesFeature::reloadCategoriesList);
    // End of AI-generated text.
#ifdef __ENGINEPRIME__
    connect(m_pCrateFeature,
            &CrateFeature::exportAllCrates,
            this,
            &Library::exportLibrary, // signal-to-signal
            Qt::DirectConnection);
    connect(m_pCrateFeature,
            &CrateFeature::exportCrate,
            this,
            &Library::exportCrate, // signal-to-signal
            Qt::DirectConnection);
#endif
    connect(m_pCrateFeature,
            &CrateFeature::exportAllCratesToDevice,
            this,
            &Library::exportLibraryToDevice, // signal-to-signal
            Qt::DirectConnection);
    connect(m_pCrateFeature,
            &CrateFeature::exportCrateToDevice,
            this,
            &Library::exportCrateToDevice, // signal-to-signal
            Qt::DirectConnection);

    m_pBrowseFeature = make_parented<BrowseFeature>(
            this, m_pConfig, pRecordingManager);
    connect(m_pBrowseFeature,
            &BrowseFeature::scanLibrary,
            m_pTrackCollectionManager,
            &TrackCollectionManager::startLibraryScan);
    connect(m_pTrackCollectionManager,
            &TrackCollectionManager::libraryScanStarted,
            m_pBrowseFeature,
            &BrowseFeature::slotLibraryScanStarted);
    connect(m_pTrackCollectionManager,
            &TrackCollectionManager::libraryScanFinished,
            m_pBrowseFeature,
            &BrowseFeature::slotLibraryScanFinished);
    addFeature(m_pBrowseFeature);

    addFeature(new RecordingFeature(this, m_pConfig, pRecordingManager));

    // AI-generated (Claude Code). Start of AI-generated text.
    m_pSetlogFeature = new SetlogFeature(this, UserSettingsPointer(m_pConfig));
    addFeature(m_pSetlogFeature);
    // History lists export to a stick as playlists do.
    connect(m_pSetlogFeature,
            &BasePlaylistFeature::exportPlaylistToDevice,
            this,
            &Library::exportPlaylistToDevice, // signal-to-signal
            Qt::DirectConnection);
    connect(m_pSetlogFeature,
            &BasePlaylistFeature::exportPlaylistsToStick,
            this,
            &Library::exportPlaylistsToStick, // signal-to-signal
            Qt::DirectConnection);
    // End of AI-generated text.

    m_pAnalysisFeature = make_parented<AnalysisFeature>(this, m_pConfig);
    connect(m_pPlaylistFeature,
            &PlaylistFeature::analyzeTracks,
            m_pAnalysisFeature,
            &AnalysisFeature::analyzeTracks);
    connect(m_pCrateFeature,
            &CrateFeature::analyzeTracks,
            m_pAnalysisFeature,
            &AnalysisFeature::analyzeTracks);
    connect(this,
            &Library::analyzeTracks,
            m_pAnalysisFeature,
            &AnalysisFeature::analyzeTracks);
    addFeature(m_pAnalysisFeature);
    // Suspend a batch analysis while an ad-hoc analysis of
    // loaded tracks is in progress and resume it afterwards.
    connect(pPlayerManager,
            &PlayerManager::trackAnalyzerProgress,
            this,
            &Library::onPlayerManagerTrackAnalyzerProgress);
    connect(pPlayerManager,
            &PlayerManager::trackAnalyzerIdle,
            this,
            &Library::onPlayerManagerTrackAnalyzerIdle);
    connect(m_pAnalysisFeature,
            &AnalysisFeature::trackProgress,
            this,
            &Library::onTrackAnalyzerProgress);

    // iTunes and Rhythmbox should be last until we no longer have an obnoxious
    // messagebox popup when you select them. (This forces you to reach for your
    // mouse or keyboard if you're using MIDI control and you scroll through them...)
    if (RhythmboxFeature::isSupported() &&
            m_pConfig->getValue(
                    ConfigKey(kConfigGroup, "ShowRhythmboxLibrary"), true)) {
        addFeature(new RhythmboxFeature(this, m_pConfig));
    }
    if (m_pConfig->getValue(
                ConfigKey(kConfigGroup, "ShowBansheeLibrary"), true)) {
        BansheeFeature::prepareDbPath(m_pConfig);
        if (BansheeFeature::isSupported()) {
            addFeature(new BansheeFeature(this, m_pConfig));
        }
    }
    if (ITunesFeature::isSupported() &&
            m_pConfig->getValue(
                    ConfigKey(kConfigGroup, "ShowITunesLibrary"), true)) {
        addFeature(new ITunesFeature(this, m_pConfig));
    }
    if (TraktorFeature::isSupported() &&
            m_pConfig->getValue(
                    ConfigKey(kConfigGroup, "ShowTraktorLibrary"), true)) {
        addFeature(new TraktorFeature(this, m_pConfig));
    }

    // TODO(XXX) Rekordbox feature added persistently as the only way to enable it to
    // dynamically appear/disappear when correctly prepared removable devices
    // are mounted/unmounted would be to have some form of timed thread to check
    // periodically. Not ideal performance wise.
    if (m_pConfig->getValue(
                ConfigKey(kConfigGroup, "ShowRekordboxLibrary"), true)) {
        addFeature(new RekordboxFeature(this, m_pConfig));
    }

    if (m_pConfig->getValue(
                ConfigKey(kConfigGroup, "ShowSeratoLibrary"), true)) {
        addFeature(new SeratoFeature(this, m_pConfig));
    }

    for (const auto& externalTrackCollection : m_pTrackCollectionManager->externalCollections()) {
        auto* feature = externalTrackCollection->newLibraryFeature(this, m_pConfig);
        if (feature) {
            kLogger.info() << "Adding library feature for"
                           << externalTrackCollection->name();
            addFeature(feature);
        } else {
            kLogger.info() << "Library feature for"
                           << externalTrackCollection->name()
                           << "is not available";
        }
    }

    // On startup we need to check if all of the user's library folders are
    // accessible to us. If the user is using a database from <1.12.0 with
    // sandboxing then we will need them to give us permission.
    const auto rootDirs = m_pTrackCollectionManager->internalCollection()->loadRootDirs();
    for (mixxx::FileInfo dirInfo : rootDirs) {
        if (!dirInfo.exists() || !dirInfo.isDir()) {
            kLogger.warning()
                    << "Skipping access check for missing or invalid directory"
                    << dirInfo;
            continue;
        }
        if (Sandbox::askForAccess(&dirInfo)) {
            kLogger.info()
                    << "Access to directory"
                    << dirInfo
                    << "from sandbox granted";
        } else {
            kLogger.warning()
                    << "Access to directory"
                    << dirInfo
                    << "from sandbox denied";
        }
    }

    m_iTrackTableRowHeight = m_pConfig->getValue(
            ConfigKey(kConfigGroup, "RowHeight"), kDefaultRowHeightPx);
    QString fontStr =
            m_pConfig->getValueString(ConfigKey(kConfigGroup, "Font"));
    // AI-generated (Claude Code). Start of AI-generated text.
    // A font saved before the "Bold" option existed keeps its own weight.
    bool fontBold = mixxx::library::prefs::kLibraryFontBoldDefault;
    if (m_pConfig->exists(mixxx::library::prefs::kLibraryFontBoldConfigKey)) {
        fontBold = m_pConfig->getValue(
                mixxx::library::prefs::kLibraryFontBoldConfigKey, fontBold);
    } else {
        QFont saved;
        fontBold = !fontStr.isEmpty() && saved.fromString(fontStr) && saved.bold();
    }
    m_trackTableFont = mixxx::library::libraryFontFromConfig(
            fontStr, fontBold, QApplication::font());
    // End of AI-generated text.

    m_editMetadataSelectedClick = m_pConfig->getValue(
            kEditMetadataSelectedClickConfigKey,
            kEditMetadataSelectedClickDefault);
}

Library::~Library() {
    DateFormatChangedBroadcaster::destroy();
}

TrackCollectionManager* Library::trackCollectionManager() const {
    // Cannot be implemented inline due to forward declarations
    return m_pTrackCollectionManager;
}

namespace {
class TrackAnalysisSchedulerEnvironmentImpl final : public TrackAnalysisSchedulerEnvironment {
  public:
    explicit TrackAnalysisSchedulerEnvironmentImpl(const Library* pLibrary)
            : m_pLibrary(pLibrary) {
        DEBUG_ASSERT(m_pLibrary);
    }
    ~TrackAnalysisSchedulerEnvironmentImpl() final = default;

    TrackPointer loadTrackById(TrackId trackId) const final {
        return m_pLibrary->trackCollectionManager()->getTrackById(trackId);
    }

  private:
    // TODO: Use std::shared_ptr or std::weak_ptr instead of a plain pointer?
    const Library* const m_pLibrary;
};
} // namespace

TrackAnalysisScheduler::Pointer Library::createTrackAnalysisScheduler(
        int numWorkerThreads,
        AnalyzerModeFlags modeFlags) const {
    return TrackAnalysisScheduler::createInstance(
            std::make_unique<const TrackAnalysisSchedulerEnvironmentImpl>(this),
            numWorkerThreads,
            m_pDbConnectionPool,
            m_pConfig,
            modeFlags);
}

void Library::stopPendingTasks() {
    if (m_pAnalysisFeature) {
        m_pAnalysisFeature->stopAnalysis();
    }
    m_pBrowseFeature->releaseBrowseThread();
}

void Library::bindSearchboxWidget(WSearchLineEdit* pSearchboxWidget) {
    connect(pSearchboxWidget,
            &WSearchLineEdit::search,
            this,
            &Library::search);
    connect(this,
            &Library::disableSearch,
            pSearchboxWidget,
            &WSearchLineEdit::slotDisableSearch);
    connect(this,
            &Library::restoreSearch,
            pSearchboxWidget,
            &WSearchLineEdit::slotRestoreSearch);
    connect(this,
            &Library::setTrackTableFont,
            pSearchboxWidget,
            &WSearchLineEdit::slotSetFont);
    emit setTrackTableFont(m_trackTableFont);
    m_pLibraryControl->bindSearchboxWidget(pSearchboxWidget);
    connect(pSearchboxWidget,
            &WSearchLineEdit::setLibraryFocus,
            m_pLibraryControl,
            &LibraryControl::setLibraryFocus);
}

void Library::bindSidebarWidget(WLibrarySidebar* pSidebarWidget) {
    const auto sidebarHoverExpandDelay =
            m_pConfig->getValue(
                    kSidebarHoverExpandDelayConfigKey,
                    kSidebarHoverExpandDelayDefault);
    pSidebarWidget->slotSetExpandOnHoverDelay(sidebarHoverExpandDelay);

    m_pLibraryControl->bindSidebarWidget(pSidebarWidget);

    // Setup the sources view
    pSidebarWidget->setModel(m_pSidebarModel);
    connect(m_pSidebarModel,
            &SidebarModel::selectIndex,
            pSidebarWidget,
            &WLibrarySidebar::selectIndex);
    connect(pSidebarWidget,
            &WLibrarySidebar::pressed,
            m_pSidebarModel,
            &SidebarModel::pressed);
    connect(pSidebarWidget,
            &WLibrarySidebar::clicked,
            m_pSidebarModel,
            &SidebarModel::clicked);
    // Lazy model: Let triangle symbol increment the model
    connect(pSidebarWidget,
            &WLibrarySidebar::expanded,
            m_pSidebarModel,
            &SidebarModel::doubleClicked);

    connect(pSidebarWidget,
            &WLibrarySidebar::rightClicked,
            m_pSidebarModel,
            &SidebarModel::rightClicked);
    connect(pSidebarWidget,
            &WLibrarySidebar::renameItem,
            m_pSidebarModel,
            &SidebarModel::renameItem);
    connect(pSidebarWidget,
            &WLibrarySidebar::deleteItem,
            m_pSidebarModel,
            &SidebarModel::deleteItem);

    connect(pSidebarWidget,
            &WLibrarySidebar::setLibraryFocus,
            m_pLibraryControl,
            &LibraryControl::setLibraryFocus);

    pSidebarWidget->slotSetFont(m_trackTableFont);
    connect(this,
            &Library::setTrackTableFont,
            pSidebarWidget,
            &WLibrarySidebar::slotSetFont);

    connect(this,
            &Library::setSidebarHoverExpandDelay,
            pSidebarWidget,
            &WLibrarySidebar::slotSetExpandOnHoverDelay);

    for (const auto& feature : std::as_const(m_features)) {
        feature->bindSidebarWidget(pSidebarWidget);
    }
}

// AI-generated (Claude Code). Start of AI-generated text.
void Library::slotPinPlaylistRequested(const QModelIndex& index, bool pin) {
    if (!m_pPinnedPlaylists) {
        return;
    }
    const SidebarPath path = SidebarPath::fromIndex(
            m_pSidebarModel->translateChildIndex(index),
            QModelIndex(),
            WDrillSidebar::keyOfIndex);
    if (pin) {
        m_pPinnedPlaylists->pin(path);
    } else {
        m_pPinnedPlaylists->unpin(path);
    }
}

void Library::bindSidebarWidget(WDrillSidebar* pSidebarWidget) {
    m_pLibraryControl->bindSidebarWidget(pSidebarWidget);
    // AI-generated (Claude Code). Start of AI-generated text.
    // The context menus of the features get the skin's style.
    for (LibraryFeature* pFeature : std::as_const(m_features)) {
        pFeature->setMenuParent(pSidebarWidget);
    }
    // End of AI-generated text.

    pSidebarWidget->setSlideDurationMs(mixxx::library::sidebarSlideDurationMs(
            m_pConfig->getValue(mixxx::library::kSidebarSlideConfigKey, true)));
    // The pins and the Library / Categories choice are saved in the
    // configuration. Pin and Unpin show in the playlist menu only now that
    // the drill-in sidebar is on.
    if (!m_pPinnedPlaylists) {
        m_pPinnedPlaylists = new PinnedPlaylists(m_pConfig, QStringLiteral("playlist"), this);
        // AI-generated (Claude Code). Start of AI-generated text.
        // History lists can be pinned too.
        m_pPinnedPlaylists->setRootKeys({QStringLiteral("playlist"), QStringLiteral("history")});
        // End of AI-generated text.
    }
    pSidebarWidget->setPinnedPlaylists(m_pPinnedPlaylists, m_pConfig);
    // AI-generated (Claude Code). Start of AI-generated text.
    // Export from the sidebar: a dragged folder exports its playlists; a
    // drop on a stick header and the menu "Export to device" open the export
    // dialog with the stick and the playlists chosen.
    pSidebarWidget->setFolderPlaylistsFunction([this](int folderId) {
        return m_pTrackCollectionManager
                ? m_pTrackCollectionManager->internalCollection()
                          ->getPlaylistDAO()
                          .getPlaylistIdsInFolder(folderId)
                : QList<int>();
    });
    connect(pSidebarWidget,
            &WDrillSidebar::exportToStickRequested,
            this,
            &Library::exportPlaylistsToStick, // signal-to-signal
            Qt::UniqueConnection);
    const QPointer<WDrillSidebar> pSidebar(pSidebarWidget);
    const auto stickList = [pSidebar]() {
        return pSidebar && pSidebar->sections()
                ? sidebarexport::connectedSticks(*pSidebar->sections())
                : QList<sidebarexport::StickTarget>();
    };
    m_pPlaylistFeature->setStickListFunction(stickList);
    if (m_pSetlogFeature) {
        m_pSetlogFeature->setStickListFunction(stickList);
    }
    // End of AI-generated text.
    const auto pinState = [this](const QModelIndex& index) {
        if (!m_pPinnedPlaylists) {
            return -1;
        }
        const SidebarPath path = SidebarPath::fromIndex(
                m_pSidebarModel->translateChildIndex(index),
                QModelIndex(),
                WDrillSidebar::keyOfIndex);
        if (!m_pPinnedPlaylists->canPin(path)) {
            return -1;
        }
        return m_pPinnedPlaylists->isPinned(path) ? 1 : 0;
    };
    m_pPlaylistFeature->setPinStateFunction(pinState);
    connect(m_pPlaylistFeature.get(),
            &BasePlaylistFeature::pinPlaylistRequested,
            this,
            &Library::slotPinPlaylistRequested,
            Qt::UniqueConnection);
    // AI-generated (Claude Code). Start of AI-generated text.
    if (m_pSetlogFeature) {
        m_pSetlogFeature->setPinStateFunction(pinState);
        connect(m_pSetlogFeature.data(),
                &BasePlaylistFeature::pinPlaylistRequested,
                this,
                &Library::slotPinPlaylistRequested,
                Qt::UniqueConnection);
    }
    // End of AI-generated text.
    pSidebarWidget->setSidebarModel(m_pSidebarModel);
    // AI-generated (Claude Code). Start of AI-generated text.
    pSidebarWidget->setCategoriesModel(m_pCategoriesSidebarModel);
    // End of AI-generated text.
    connect(m_pSidebarModel,
            &SidebarModel::selectIndex,
            pSidebarWidget,
            &WDrillSidebar::selectIndex);
    // AI-generated (Claude Code). Start of AI-generated text.
    // The widget shows the Library model or the Categories model (by page):
    // each index goes to the model it belongs to. The Categories items have
    // no menu, no rename and no delete.
    const auto isCategoriesIndex = [this](const QModelIndex& index) {
        return m_pCategoriesSidebarModel && index.model() == m_pCategoriesSidebarModel.get();
    };
    connect(pSidebarWidget,
            &WDrillSidebar::pressed,
            this,
            [this, isCategoriesIndex](const QModelIndex& index) {
                (isCategoriesIndex(index) ? m_pCategoriesSidebarModel : m_pSidebarModel)
                        ->pressed(index);
            });
    connect(pSidebarWidget,
            &WDrillSidebar::clicked,
            this,
            [this, isCategoriesIndex](const QModelIndex& index) {
                (isCategoriesIndex(index) ? m_pCategoriesSidebarModel : m_pSidebarModel)
                        ->clicked(index);
            });
    // Lazy model: opening an item loads its children.
    connect(pSidebarWidget,
            &WDrillSidebar::expanded,
            this,
            [this, isCategoriesIndex](const QModelIndex& index) {
                (isCategoriesIndex(index) ? m_pCategoriesSidebarModel : m_pSidebarModel)
                        ->doubleClicked(index);
            });
    connect(pSidebarWidget,
            &WDrillSidebar::rightClicked,
            this,
            [this, isCategoriesIndex](const QPoint& globalPos, const QModelIndex& index) {
                if (!isCategoriesIndex(index)) {
                    m_pSidebarModel->rightClicked(globalPos, index);
                }
            });
    connect(pSidebarWidget,
            &WDrillSidebar::renameItem,
            this,
            [this, isCategoriesIndex](const QModelIndex& index) {
                if (!isCategoriesIndex(index)) {
                    m_pSidebarModel->renameItem(index);
                }
            });
    connect(pSidebarWidget,
            &WDrillSidebar::deleteItem,
            this,
            [this, isCategoriesIndex](const QModelIndex& index) {
                if (!isCategoriesIndex(index)) {
                    m_pSidebarModel->deleteItem(index);
                }
            });
    // End of AI-generated text.
    connect(pSidebarWidget,
            &WDrillSidebar::setLibraryFocus,
            m_pLibraryControl,
            &LibraryControl::setLibraryFocus);

    pSidebarWidget->slotSetFont(m_trackTableFont);
    connect(this,
            &Library::setTrackTableFont,
            pSidebarWidget,
            &WDrillSidebar::slotSetFont);
    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    // The sidebar opens where the DJ left it. The restore runs from
    // onSkinLoadFinished, after the start selection of Tracks, so it wins
    // over it. A deferred call did not: the skin load processes events
    // before it emits skinLoaded.
    pSidebarWidget->setStateConfig(m_pConfig);
    m_pDrillSidebarToRestore = pSidebarWidget;
    // End of AI-generated text.
}
// End of AI-generated text.

void Library::bindLibraryWidget(
        WLibrary* pLibraryWidget, KeyboardEventFilter* pKeyboard) {
    m_pLibraryWidget = pLibraryWidget;
    WTrackTableView* pTrackTableView = new WTrackTableView(m_pLibraryWidget,
            m_pConfig,
            this,
            m_pLibraryWidget->getTrackTableBackgroundColorOpacity());
    pTrackTableView->installEventFilter(pKeyboard);
    connect(this,
            &Library::showTrackModel,
            pTrackTableView,
            &WTrackTableView::loadTrackModel);
    connect(this,
            &Library::pasteFromSidebar,
            m_pLibraryWidget,
            &WLibrary::pasteFromSidebar);
    connect(pTrackTableView,
            &WTrackTableView::loadTrack,
            this,
            &Library::slotLoadTrack);
    connect(pTrackTableView,
            &WTrackTableView::loadTrackToPlayer,
            this,
            &Library::slotLoadTrackToPlayer);
    m_pLibraryWidget->registerView(m_sTrackViewName, pTrackTableView);
    // AI-generated (Claude Code). Start of AI-generated text.
    WHotCueBanks* pHotCueBanks = new WHotCueBanks(m_pLibraryWidget, this);
    pHotCueBanks->installEventFilter(pKeyboard);
    m_pLibraryWidget->registerView(kHotCueBanksViewName, pHotCueBanks);
    // End of AI-generated text.

    connect(m_pLibraryWidget,
            &WLibrary::setLibraryFocus,
            m_pLibraryControl,
            &LibraryControl::setLibraryFocus);
    connect(this,
            &Library::switchToView,
            m_pLibraryWidget,
            &WLibrary::switchToView);
    connect(this,
            &Library::saveModelState,
            pTrackTableView,
            &WTrackTableView::slotSaveCurrentViewState);
    connect(this,
            &Library::restoreModelState,
            pTrackTableView,
            &WTrackTableView::slotRestoreCurrentViewState);
    connect(this,
            &Library::selectTrack,
            m_pLibraryWidget,
            &WLibrary::slotSelectTrackInActiveTrackView);
    connect(pTrackTableView,
            &WTrackTableView::trackSelected,
            this,
            &Library::trackSelected);

    connect(this,
            &Library::setTrackTableFont,
            pTrackTableView,
            &WTrackTableView::setTrackTableFont);
    connect(this,
            &Library::setTrackTableRowHeight,
            pTrackTableView,
            &WTrackTableView::setTrackTableRowHeight);
    connect(this,
            &Library::setSelectedClick,
            pTrackTableView,
            &WTrackTableView::setSelectedClick);

    m_pLibraryControl->bindLibraryWidget(m_pLibraryWidget, pKeyboard);

    connect(m_pLibraryControl,
            &LibraryControl::showHideTrackMenu,
            pTrackTableView,
            &WTrackTableView::slotShowHideTrackMenu);
    connect(pTrackTableView,
            &WTrackTableView::trackMenuVisible,
            m_pLibraryControl,
            &LibraryControl::slotUpdateTrackMenuControl);

    for (const auto& feature : std::as_const(m_features)) {
        feature->bindLibraryWidget(m_pLibraryWidget, pKeyboard);
    }

    // Set the current font and row height on all the WTrackTableViews that were
    // just connected to us.
    emit setTrackTableFont(m_trackTableFont);
    emit setTrackTableRowHeight(m_iTrackTableRowHeight);
    emit setSelectedClick(m_editMetadataSelectedClick);
}

void Library::addFeature(LibraryFeature* feature) {
    VERIFY_OR_DEBUG_ASSERT(feature) {
        return;
    }
    m_features.push_back(feature);
    m_pSidebarModel->addLibraryFeature(feature);
    wireFeature(feature);
}

// AI-generated (Claude Code). Start of AI-generated text.
void Library::wireFeature(LibraryFeature* feature) {
    // End of AI-generated text.
    connect(feature,
            &LibraryFeature::pasteFromSidebar,
            this,
            &Library::pasteFromSidebar);
    connect(feature,
            &LibraryFeature::showTrackModel,
            this,
            &Library::slotShowTrackModel);
    connect(feature,
            &LibraryFeature::switchToView,
            this,
            &Library::slotSwitchToView);
    connect(feature,
            &LibraryFeature::loadTrack,
            this,
            &Library::slotLoadTrack);
    connect(feature,
            &LibraryFeature::loadTrackToPlayer,
            this,
            &Library::slotLoadTrackToPlayer);
    connect(feature,
            &LibraryFeature::restoreSearch,
            this,
            &Library::restoreSearch); // forward signal
    connect(feature,
            &LibraryFeature::disableSearch,
            this,
            &Library::disableSearch); // forward signal
    connect(feature,
            &LibraryFeature::enableCoverArtDisplay,
            this,
            &Library::enableCoverArtDisplay);
    connect(feature,
            &LibraryFeature::trackSelected,
            this,
            &Library::trackSelected);
    connect(feature,
            &LibraryFeature::saveModelState,
            this,
            &Library::saveModelState);
    connect(feature,
            &LibraryFeature::restoreModelState,
            this,
            &Library::restoreModelState);
}

void Library::onPlayerManagerTrackAnalyzerProgress(
        TrackId /*trackId*/, AnalyzerProgress /*analyzerProgress*/) {
    if (m_pAnalysisFeature) {
        m_pAnalysisFeature->suspendAnalysis();
    }
}

void Library::onPlayerManagerTrackAnalyzerIdle() {
    if (m_pAnalysisFeature) {
        m_pAnalysisFeature->resumeAnalysis();
    }
}

void Library::slotShowTrackModel(QAbstractItemModel* model) {
    // qDebug() << "Library::slotShowTrackModel" << model;
    TrackModel* trackModel = dynamic_cast<TrackModel*>(model);
    VERIFY_OR_DEBUG_ASSERT(trackModel) {
        return;
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // One playlist (not a folder) in the track list: the export button shows.
    if (m_pPlaylistExportControls) {
        const auto* pPlaylistModel = qobject_cast<PlaylistTableModel*>(model);
        m_pPlaylistExportControls->setSelectedPlaylist(
                pPlaylistModel && !pPlaylistModel->isFolderView()
                        ? pPlaylistModel->getPlaylist()
                        : -1);
    }
    // End of AI-generated text.
    emit showTrackModel(model);
    emit switchToView(m_sTrackViewName);
    emit restoreSearch(trackModel->currentSearch());
}

void Library::slotSwitchToView(const QString& view) {
    // qDebug() << "Library::slotSwitchToView" << view;
    // AI-generated (Claude Code). Start of AI-generated text.
    if (m_pPlaylistExportControls && view != m_sTrackViewName) {
        m_pPlaylistExportControls->setSelectedPlaylist(-1);
    }
    // End of AI-generated text.
    emit switchToView(view);
}

void Library::slotLoadTrack(TrackPointer pTrack) {
    emit loadTrack(pTrack);
}

void Library::slotLoadLocationToPlayer(const QString& location, const QString& group, bool play) {
    auto trackRef = TrackRef::fromFilePath(location);
    TrackPointer pTrack = m_pTrackCollectionManager->getOrAddTrack(trackRef);
    if (pTrack) {
#ifdef __STEM__
        emit loadTrackToPlayer(pTrack, group, mixxx::StemChannelSelection(), play);
#else
        emit loadTrackToPlayer(pTrack, group, play);
#endif
    }
}

#ifdef __STEM__
void Library::slotLoadTrackToPlayer(TrackPointer pTrack,
        const QString& group,
        mixxx::StemChannelSelection stemMask,
        bool play) {
    emit loadTrackToPlayer(pTrack, group, stemMask, play);
}
#else
void Library::slotLoadTrackToPlayer(
        TrackPointer pTrack, const QString& group, bool play) {
    emit loadTrackToPlayer(pTrack, group, play);
}
#endif

void Library::slotRefreshLibraryModels() {
    m_pMixxxLibraryFeature->refreshLibraryModels();
    m_pAnalysisFeature->refreshLibraryModels();
}

void Library::slotCreatePlaylist() {
    m_pPlaylistFeature->slotCreatePlaylist();
}

void Library::slotCreateCrate() {
    m_pCrateFeature->slotCreateCrate();
}

void Library::onSkinLoadFinished() {
    // Enable the default selection when a new skin is loaded.
    m_pSidebarModel->activateDefaultSelection();
    // AI-generated (Claude Code). Start of AI-generated text.
    if (m_pDrillSidebarToRestore) {
        m_pDrillSidebarToRestore->restoreSavedState();
        m_pDrillSidebarToRestore = nullptr;
    }
    // End of AI-generated text.
}

// AI-generated (Claude Code). Start of AI-generated text.
void Library::importFiles(const QStringList& locations) {
    if (!m_pTrackCollectionManager) {
        return;
    }
    m_importQueue.append(locations);
    if (m_importRunning) {
        // The running import picks up the new files.
        return;
    }
    m_importRunning = true;
    QTimer::singleShot(0, this, &Library::slotImportNextChunk);
}

void Library::importFolder(const QString& folder) {
    // The scan of the folder reads the file system only. It runs in a worker
    // thread, so a folder on a slow drive does not freeze the window.
    auto* pWatcher = new QFutureWatcher<QStringList>(this);
    connect(pWatcher, &QFutureWatcher<QStringList>::finished, this, [this, pWatcher]() {
        importFiles(pWatcher->result());
        pWatcher->deleteLater();
    });
    pWatcher->setFuture(QtConcurrent::run(&mixxx::library::soundFilesInFolder, folder));
}

void Library::slotImportNextChunk() {
    if (!m_pTrackCollectionManager || m_importPos >= m_importQueue.size()) {
        const int added = m_importAdded;
        const int already = m_importAlreadyInLibrary;
        const int shownAgain = m_importShownAgain;
        const int skipped = m_importSkipped;
        m_importQueue.clear();
        m_importPos = 0;
        m_importAdded = 0;
        m_importAlreadyInLibrary = 0;
        m_importShownAgain = 0;
        m_importSkipped = 0;
        m_importRunning = false;
        m_pImportIndex.reset();
        emit importFinished(added, already, shownAgain, skipped);
        return;
    }
    if (!m_pImportIndex) {
        m_pImportIndex = std::make_unique<mixxx::library::ImportIndex>(
                m_pTrackCollectionManager->makeImportIndex());
    }
    // Choice: a step is limited by time, not by a number of files, because
    // the time for one file depends on the drive and the file format.
    int processed = 0;
    const auto result = m_pTrackCollectionManager->importFiles(
            m_importQueue,
            m_pImportIndex.get(),
            kImportStepBudget,
            &processed,
            m_importPos);
    m_importPos += std::max(1, processed);
    m_importAdded += result.added;
    m_importAlreadyInLibrary += result.alreadyInLibrary;
    m_importShownAgain += result.shownAgain;
    m_importSkipped += result.skipped;
    QTimer::singleShot(0, this, &Library::slotImportNextChunk);
}
// End of AI-generated text.

bool Library::requestAddDir(const QString& dir) {
    // We only call this method if the user has picked a new directory via a
    // file dialog. This means the system sandboxer (if we are sandboxed) has
    // granted us permission to this folder. Create a security bookmark while we
    // have permission so that we can access the folder on future runs. We need
    // to canonicalize the path so we first wrap the directory string with a
    // QDir.
    QDir directory(dir);
    Sandbox::createSecurityTokenForDir(directory);

    DirectoryDAO::AddResult result =
            m_pTrackCollectionManager->addDirectory(mixxx::FileInfo(dir));
    QString error;
    switch (result) {
    case DirectoryDAO::AddResult::Ok:
        break;
    case DirectoryDAO::AddResult::AlreadyWatching:
        error = tr("This or a parent directory is already in your library.");
        break;
    case DirectoryDAO::AddResult::InvalidOrMissingDirectory:
        error = tr(
                "This or a listed directory does not exist or is inaccessible.\n"
                "Aborting the operation to avoid library inconsistencies");
        break;
    case DirectoryDAO::AddResult::UnreadableDirectory:
        error = tr(
                "This directory can not be read.");
        break;
    case DirectoryDAO::AddResult::SqlError:
        error = tr(
                "An unknown error occurred.\n"
                "Aborting the operation to avoid library inconsistencies");
        break;
    default:
        return false;
    }
    if (!error.isEmpty()) {
        librarydialogs::information(nullptr,
                tr("Can't add Directory to Library"),
                tr("Could not add <b>%1</b> to your library.\n\n%2")
                        .arg(directory.absolutePath(), error));
        return false;
    }

    return true;
}

bool Library::requestRemoveDir(const QString& dir, LibraryRemovalType removalType) {
    // AI-generated (Claude Code). Start of AI-generated text.
    // Library Protection: hide and purge take tracks out of the library. A
    // folder can still stop being watched when its tracks stay unchanged.
    if (removalType != LibraryRemovalType::KeepTracks &&
            !mixxx::library::isActionAllowed(mixxx::library::ProtectedAction::RemoveTracks)) {
        mixxx::library::showProtectionMessage(nullptr);
        return false;
    }
    // End of AI-generated text.
    // Remove the directory from the directory list.
    DirectoryDAO::RemoveResult result =
            m_pTrackCollectionManager->removeDirectory(mixxx::FileInfo(dir));
    if (result != DirectoryDAO::RemoveResult::Ok) {
        switch (result) {
        case DirectoryDAO::RemoveResult::NotFound:
        case DirectoryDAO::RemoveResult::SqlError:
            librarydialogs::information(nullptr,
                    tr("Can't remove Directory from Library"),
                    tr("An unknown error occurred."));
            break;
        default:
            DEBUG_ASSERT(!"unreachable");
        }
        return false;
    }

    switch (removalType) {
    case LibraryRemovalType::KeepTracks:
        break;
    case LibraryRemovalType::HideTracks:
        // Mark all tracks in this directory as deleted but DON'T purge them
        // in case the user re-adds them manually.
        m_pTrackCollectionManager->hideAllTracks(dir);
        break;
    case LibraryRemovalType::PurgeTracks:
        // The user requested that we purge all metadata.
        m_pTrackCollectionManager->purgeAllTracks(dir);
        break;
    default:
        DEBUG_ASSERT(!"unreachable");
    }

    return true;
}

bool Library::requestRelocateDir(const QString& oldDir, const QString& newDir) {
    // AI-generated (Claude Code). Start of AI-generated text.
    // Library Protection: the move of a folder changes the place of its tracks.
    if (!mixxx::library::isActionAllowed(mixxx::library::ProtectedAction::RelocateTracks)) {
        mixxx::library::showProtectionMessage(nullptr);
        return false;
    }
    // End of AI-generated text.
    DirectoryDAO::RelocateResult result =
            m_pTrackCollectionManager->relocateDirectory(oldDir, newDir);
    if (result == DirectoryDAO::RelocateResult::Ok) {
        return true;
    }

    QString error;
    switch (result) {
    case DirectoryDAO::RelocateResult::InvalidOrMissingDirectory:
        error = tr(
                "This directory does not exist or is inaccessible.");
        break;
    case DirectoryDAO::RelocateResult::UnreadableDirectory:
        error = tr(
                "This directory can not be read.");
        break;
    default:
        DEBUG_ASSERT(!"unreachable");
    }
    if (!error.isEmpty()) {
        librarydialogs::information(nullptr,
                tr("Relink Directory"),
                tr("Could not relink <b>%1</b> to <b>%2</b>.\n\n%3")
                        .arg(oldDir, newDir, error));
    }
    return false;
}

void Library::setFont(const QFont& font) {
    QFontMetrics currMetrics(m_trackTableFont);
    QFontMetrics newMetrics(font);
    double currFontHeight = currMetrics.height();
    double newFontHeight = newMetrics.height();

    m_trackTableFont = font;
    emit setTrackTableFont(font);

    // adapt the previous font height/row height ratio
    int scaledRowHeight = static_cast<int>(std::round(
            (newFontHeight / currFontHeight) * m_iTrackTableRowHeight));
    setRowHeight(scaledRowHeight);
}

void Library::setRowHeight(int rowHeight) {
    m_iTrackTableRowHeight = rowHeight;
    emit setTrackTableRowHeight(rowHeight);
}

void Library::setEditMetadataSelectedClick(bool enabled) {
    m_editMetadataSelectedClick = enabled;
    emit setSelectedClick(enabled);
}

void Library::slotSearchInCurrentView() {
    m_pLibraryControl->setLibraryFocus(FocusWidget::Searchbar, Qt::ShortcutFocusReason);
}

void Library::slotSearchInAllTracks() {
    searchTracksInCollection();
}

void Library::searchTracksInCollection() {
    VERIFY_OR_DEBUG_ASSERT(m_pMixxxLibraryFeature) {
        return;
    }
    m_pMixxxLibraryFeature->selectAndActivate();
    m_pLibraryControl->setLibraryFocus(FocusWidget::Searchbar, Qt::ShortcutFocusReason);
}

void Library::searchTracksInCollection(const QString& query) {
    VERIFY_OR_DEBUG_ASSERT(m_pMixxxLibraryFeature) {
        return;
    }
    m_pMixxxLibraryFeature->searchAndActivate(query);
}

// AI-generated (Claude Code). Start of AI-generated text.
void Library::showHotCueBanks() {
    emit switchToView(kHotCueBanksViewName);
}
// End of AI-generated text.

void Library::showAutoDJ() {
    m_pAutoDJFeature->activate();
    emit switchToView(kAutoDJViewName);
    // Select it but don't scroll there
    m_pSidebarModel->slotFeatureSelect(m_pAutoDJFeature, QModelIndex(), false);
}

#ifdef __ENGINEPRIME__
std::unique_ptr<mixxx::LibraryExporter> Library::makeLibraryExporter(
        QWidget* parent) {
    return std::make_unique<mixxx::LibraryExporter>(
            parent, m_pConfig, m_pTrackCollectionManager);
}
#endif

std::unique_ptr<mixxx::DeviceExporter> Library::makeDeviceExporter(
        QWidget* parent) {
    auto pExporter = std::make_unique<mixxx::DeviceExporter>(
            parent, m_pConfig, m_pTrackCollectionManager);
    // AI-generated (Claude Code). Start of AI-generated text.
    connect(pExporter.get(),
            &mixxx::DeviceExporter::stickLibraryChanged,
            this,
            &Library::stickLibraryChanged);
    connect(pExporter.get(),
            &mixxx::DeviceExporter::updateFromStickRequested,
            this,
            &Library::updateFromStickRequested);
    // End of AI-generated text.
    return pExporter;
}

bool Library::isTrackIdInCurrentLibraryView(const TrackId& trackId) {
    VERIFY_OR_DEBUG_ASSERT(trackId.isValid()) {
        return false;
    }
    if (m_pLibraryWidget) {
        return m_pLibraryWidget->isTrackInCurrentView(trackId);
    } else {
        return false;
    }
}

void Library::slotSaveCurrentViewState() const {
    if (m_pLibraryWidget) {
        return m_pLibraryWidget->saveCurrentViewState();
    }
}

void Library::slotRestoreCurrentViewState() const {
    if (m_pLibraryWidget) {
        return m_pLibraryWidget->restoreCurrentViewState();
    }
}

LibraryTableModel* Library::trackTableModel() const {
    VERIFY_OR_DEBUG_ASSERT(m_pMixxxLibraryFeature) {
        return nullptr;
    }

    return m_pMixxxLibraryFeature->trackTableModel();
}
