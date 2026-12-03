#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The drill-in library sidebar. It has sections: the Library section first,
// then one section per connected stick (named with its volume label). Each
// section has a header line and a body with a breadcrumb row and the list of
// its open level; the header is the first breadcrumb step. When the DJ goes
// into a section, its body slides open and the other bodies shrink to their
// header line. A click on an item shows its tracks; an item with children
// also opens its level. Backspace or Esc goes up one level. The skin shows it
// in place of the tree when the preference [Library],sidebar_style is
// "drillin".
//
// A controller's browse knob moves a knob cursor through the headers and
// the rows (see SidebarKnob); the cursor shows as an outline in the colour
// of the property knobColor (QSS: qproperty-knobColor).
//
// At the top: the selections Library and Categories (the choice is saved).
// The Library page has the jump box ("Jump to any list": while it has text,
// a results list replaces the sections), the pinned playlists, then the
// sections. The Categories page shows a placeholder line for now.

#include <QColor>
#include <QList>
#include <QModelIndex>
#include <QPointer>
#include <QWidget>

#include "library/sidebar/sidebarexport.h"
#include "library/library_decl.h"
#include "preferences/usersettings.h"
#include "widget/wbasewidget.h"

class ControlProxy;
class PinnedPlaylistModel;
class PinnedPlaylists;
class QButtonGroup;
class QLineEdit;
class QListView;
class QStackedWidget;
class SidebarJumpModel;
class SidebarPages;
class QParallelAnimationGroup;
class QPushButton;
class QVBoxLayout;
class QTimer;
class SidebarBreadcrumb;
class SidebarKnob;
class SidebarModel;
class SidebarSections;
class WSidebarSection;

class WDrillSidebar : public QWidget, public WBaseWidget {
    Q_OBJECT
    Q_PROPERTY(QColor knobColor READ knobColor WRITE setKnobColor)
    // The colour of the path line of a jump box result.
    Q_PROPERTY(QColor jumpPathColor READ jumpPathColor WRITE setJumpPathColor)
  public:
    explicit WDrillSidebar(QWidget* pParent = nullptr);
    ~WDrillSidebar() override;

    // The pins and the configuration (the saved Library / Categories
    // choice). Call before setSidebarModel; without it there are no pins
    // and the sidebar starts on Library.
    void setPinnedPlaylists(PinnedPlaylists* pPins, UserSettingsPointer pConfig);
    void setSidebarModel(SidebarModel* pModel);
    // AI-generated (Claude Code). Start of AI-generated text.
    // The model of the Categories page (its one feature item). Call after
    // setSidebarModel; without it the page shows a placeholder line.
    void setCategoriesModel(SidebarModel* pModel);
    // End of AI-generated text.
    // The slide time of the sections in ms (0 = no slide).
    void setSlideDurationMs(int durationMs);
    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    // Slice 7b: the place of the Library page is written to
    // [Library],sidebar_path (in memory; the file is written at exit) after
    // each navigation, kSidebarStateSaveDelayMs after the last one. The
    // Categories page is not saved. Before or after setSidebarModel.
    void setStateConfig(UserSettingsPointer pConfig);
    // Opens the saved place once (later calls do nothing); Library calls it
    // deferred after bind, so it comes after the start selection. A restored
    // list emits `clicked` (its tracks show); a folder, Computer or the
    // overview emit nothing.
    void restoreSavedState();
    // End of AI-generated text.
    // Installs `pFilter` on the list of every section (also later ones).
    void installListEventFilter(QObject* pFilter);
    // AI-generated (Claude Code). Start of AI-generated text.
    // Lets a dragged folder export its playlists to a stick.
    void setFolderPlaylistsFunction(sidebarexport::FolderPlaylistsFunction folderPlaylists);
    // End of AI-generated text.

    // The key that finds a sidebar item again after a feature rebuilds its
    // tree: the icon name of a feature root, the item data of a child (a
    // playlist or crate ID, the root of a stick), else the label.
    static QString keyOfIndex(const QModelIndex& index);

    // Used by the library controls (keyboard and controller). They act on
    // the knob cursor (see SidebarKnob).
    // Moves the knob cursor by `steps` items; it stops at both ends.
    void moveCursor(int steps);
    // Activates the item at the knob cursor, as a click does. A list moves
    // the focus to the tracks.
    void activateCursor();
    // Goes up one breadcrumb step; at a section root to the overview.
    // Returns false in the overview.
    bool goBack();
    // BACK from the track list: the knob cursor goes to the open list.
    void enterFromTracks();
    SidebarKnob* knob() const {
        return m_pKnob;
    }
    QColor knobColor() const {
        return m_knobColor;
    }
    void setKnobColor(const QColor& color);
    QColor jumpPathColor() const {
        return m_jumpPathColor;
    }
    void setJumpPathColor(const QColor& color);
    // Asks the feature to rename the item at the cursor.
    void renameCursorItem();
    // True when the item at the cursor has no children.
    bool isLeafAtCursor() const;

    // The list of the open section (of the Library section in the overview).
    QListView* listView() const;
    const SidebarBreadcrumb* breadcrumb() const;
    const SidebarSections* sections() const {
        return m_pSections;
    }

  public slots:
    void selectIndex(const QModelIndex& index, bool scrollToIndex = true);
    void slotSetFont(const QFont& font);

  signals:
    void pressed(const QModelIndex& index);
    void clicked(const QModelIndex& index);
    // An item with children opens for the first time (lazy children).
    void expanded(const QModelIndex& index);
    void rightClicked(const QPoint& globalPos, const QModelIndex& index);
    void renameItem(const QModelIndex& index);
    void deleteItem(const QModelIndex& index);
    // AI-generated (Claude Code). Start of AI-generated text.
    // Playlists were dropped on the header of the stick at `stickRoot`.
    void exportToStickRequested(const QList<int>& playlistIds, const QString& stickRoot);
    // End of AI-generated text.
    FocusWidget setLibraryFocus(FocusWidget newFocus,
            Qt::FocusReason focusReason = Qt::OtherFocusReason);

  protected:
    bool event(QEvent* pEvent) override;
    bool eventFilter(QObject* pObject, QEvent* pEvent) override;

  private:
    friend class WDrillSidebarListView;
    friend class WDrillSidebarPinList;

    // The top part: the page row, the jump box, the results, the pins.
    void buildTop();
    // AI-generated (Claude Code): sets [Library],show_hot_cue_banks (a
    // push), as the skin's Hot Cue Banks button does.
    void triggerHotCueBanks();
    // Opens a jump box result or a pin: the feature shows the item, its
    // section and level open, and it is selected.
    void openSourceItem(const QModelIndex& source);
    void openJumpResult(int row);
    void openPin(int row);
    void slotPageChanged(int page);
    // AI-generated (Claude Code). Start of AI-generated text.
    // Each page has its own sections and knob; the section widgets are made
    // again for the page that shows.
    void connectSections(SidebarSections* pSections);
    SidebarKnob* makeKnob(SidebarSections* pSections);
    void showPageSections(bool categories);
    // End of AI-generated text.
    void slotJumpActiveChanged(bool active);
    // Shows the pins list (hidden when empty) and gives the labels to the
    // knob.
    void updatePins();

    WSidebarSection* activeSection() const;
    WSidebarSection* sectionOfKey(const QString& key) const;
    int indexOfSection(const WSidebarSection* pSection) const;
    QModelIndex sourceIndexAtRow(const WSidebarSection* pSection, int row) const;
    QModelIndex cursorSourceIndex(const WSidebarSection* pSection) const;
    void activateRow(WSidebarSection* pSection, int row);
    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    // A right-click on a list: it shows its tracks and becomes the selected
    // item, as after a left click (a folder does not open).
    void selectForMenu(const QModelIndex& source);
    // End of AI-generated text.
    // Enter / Right on the list: activates the row of the list cursor.
    void activateListRow(WSidebarSection* pSection);
    // The knob's activate hook: the feature shows the item (and loads lazy
    // children) before the knob opens it.
    void activateSource(const QModelIndex& source);
    // Shows the knob highlight on the item of the knob cursor (or none).
    void updateKnobHighlight();
    // Moves the list cursor of the knob's section to the knob cursor.
    void moveListCursorToKnob();
    void activateHeader(WSidebarSection* pSection);
    void rebuildBreadcrumbBar(WSidebarSection* pSection);
    void slotLevelChanged(WSidebarSection* pSection);
    void updateReadingLine(WSidebarSection* pSection);
    void slotSectionsChanged();
    void slotOpenSectionChanged();
    void slideSections();
    // True when the focus child of the window is this sidebar or below it.
    bool hasFocusInside() const;
    // Gives the focus to the list of `pSection` when it shows.
    void keepFocusIn(WSidebarSection* pSection);
    // AI-generated (Claude Code). Start of AI-generated text.
    // A drag of sidebar items starts in a list / ends.
    void beginNodeDrag(const QStringList& nodeIds);
    void endNodeDrag();
    // The section whose header is `pObject`, else -1.
    int sectionOfHeader(const QObject* pObject) const;
    bool headerDragEvent(int section, QEvent* pEvent);
    void slotSticksShownChanged(bool shown);
    void slotDropHighlightChanged(int section);
    // End of AI-generated text.

    QPointer<SidebarModel> m_pModel;
    SidebarSections* m_pSections = nullptr;
    QList<WSidebarSection*> m_sectionWidgets;
    // The top part and the pages.
    QPointer<PinnedPlaylists> m_pPins;
    UserSettingsPointer m_pConfig;
    SidebarPages* m_pPages = nullptr;
    QButtonGroup* m_pPageButtons = nullptr;
    QStackedWidget* m_pPageStack = nullptr;
    QLineEdit* m_pJumpBox = nullptr;
    QListView* m_pJumpResults = nullptr;
    SidebarJumpModel* m_pJumpModel = nullptr;
    QListView* m_pPinList = nullptr;
    PinnedPlaylistModel* m_pPinModel = nullptr;
    // AI-generated (Claude Code). Start of AI-generated text.
    QWidget* m_pCategoriesPage = nullptr;
    QVBoxLayout* m_pCategoriesPageLayout = nullptr;
    QVBoxLayout* m_pLibraryPageLayout = nullptr;
    QPointer<SidebarModel> m_pLibraryModel;
    QPointer<SidebarModel> m_pCategoriesModel;
    SidebarSections* m_pLibrarySections = nullptr;
    SidebarSections* m_pCategoriesSections = nullptr;
    SidebarKnob* m_pLibraryKnob = nullptr;
    SidebarKnob* m_pCategoriesKnob = nullptr;
    bool m_onCategoriesPage = false;
    // End of AI-generated text.
    QColor m_jumpPathColor = QColor(0x9e, 0x9e, 0x9e);
    // The section headers and bodies.
    QWidget* m_pSectionsHost;
    QVBoxLayout* m_pLayout;
    QParallelAnimationGroup* m_pSlide = nullptr;
    int m_slideDurationMs = 150;
    QList<QPointer<QObject>> m_listEventFilters;
    SidebarKnob* m_pKnob = nullptr;
    QTimer* m_pKnobTimer = nullptr;
    // AI-generated (Claude Code). Start of AI-generated text.
    QPushButton* m_pHotCueBanksButton = nullptr;
    // Made at the first press: the control can be made after the widget.
    ControlProxy* m_pShowHotCueBanks = nullptr;
    // End of AI-generated text.
    QColor m_knobColor = QColor(0x4f, 0xc3, 0xf7);
    // AI-generated (Claude Code). Start of AI-generated text.
    SidebarDragState* m_pDragState = nullptr;
    // Slice 7b: the config of the saved place and the save delay.
    UserSettingsPointer m_pStateConfig;
    QTimer* m_pStateSaveTimer = nullptr;
    bool m_stateRestored = false;
    bool m_restoringState = false;
    // Connects the save delay to the Library page's sections and breadcrumbs.
    void connectStateSave();
    // Starts (or restarts) the save delay; not while the restore runs.
    void scheduleStateSave();
    // Writes the Library page's place to [Library],sidebar_path.
    void saveState();
    sidebarexport::FolderPlaylistsFunction m_folderPlaylists;
    // The source of a track drag that is dropped on a pin.
    QPointer<QObject> m_pPinDropSource;
    // End of AI-generated text.
};

// End of AI-generated text.
