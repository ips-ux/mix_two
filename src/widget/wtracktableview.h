#pragma once

#include <QAbstractItemModel>
#include <QElapsedTimer>
#include <QPersistentModelIndex>
#include <QPoint>
#include <optional>
#include <QSortFilterProxyModel>

#include "control/controlproxy.h"
#include "control/pollingcontrolproxy.h"
#include "library/dao/playlistdao.h"
#include "library/trackmodel.h" // Can't forward declare enums
#include "preferences/usersettings.h"
#include "library/tabledelegates/previewclickcontroller.h"
#include "track/track_decl.h"
#include "util/duration.h"
#include "util/parented_ptr.h"
#include "widget/prefixsearch.h"
#include "widget/wlibrarytableview.h"
#ifdef __STEM__
#include "engine/engine.h"
#endif

class ControlProxy;
class DlgTagFetcher;
class DlgTrackInfo;
class ExternalTrackCollection;
class Library;
class WTrackMenu;

class WTrackTableView : public WLibraryTableView {
    Q_OBJECT
  public:
    WTrackTableView(
            QWidget* pParent,
            UserSettingsPointer pConfig,
            Library* pLibrary,
            double backgroundColorOpacity);
    ~WTrackTableView() override;
    void currentChanged(const QModelIndex& current, const QModelIndex& previous) override;
    // AI-generated (Claude Code). Start of AI-generated text.
    // When on, a change of the current row scrolls that row to the middle of
    // the view. Set from the library preferences.
    static void setCenterSelectedTrack(bool center);
    // End of AI-generated text.
    void contextMenuEvent(QContextMenuEvent * event) override;
    QString columnNameOfIndex(const QModelIndex& index) const;
    void onSearch(const QString& text) override;
    void onShow() override;
    bool hasFocus() const override;
    void setFocus() override;
    void pasteFromSidebar() override;
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void editSelectedItem();
    void activateSelectedTrack();
#ifdef __STEM__
    void loadSelectedTrackToGroup(const QString& group,
            mixxx::StemChannelSelection stemMask,
            bool play);
#else
    void loadSelectedTrackToGroup(const QString& group,
            bool play);
#endif
    void toggleBpmLock(bool locked);
    void assignNextTrackColor() override;
    void assignPreviousTrackColor() override;
    void trackRatingChangeRequestRelative(int change);
    TrackModel::SortColumnId getColumnIdFromCurrentIndex() override;
    // AI-generated (Claude Code). Start of AI-generated text.
    // `selectionOnly`: the IDs only keep the selection (after a search or a
    // sort); a row that is not in the library has none, and nothing is
    // added to the library. See TrackModel::getTrackForSelection().
    // End of AI-generated text.
    QList<TrackId> getSelectedTrackIds(bool selectionOnly = false) const;
    bool isTrackInCurrentView(const TrackId& trackId);
    void setSelectedTracks(const QList<TrackId>& tracks);
    // AI-generated (Claude Code). Start of AI-generated text.
    // The ID of the current row for a selection only (see
    // getSelectedTrackIds()).
    // End of AI-generated text.
    TrackId getCurrentTrackId() const;
    bool setCurrentTrackId(const TrackId& trackId, int column = 0, bool scrollToTrack = false);

    void addToAutoDJBottom();
    void addToAutoDJTop();
    void addToAutoDJReplace();
    void selectTrack(const TrackId&);

    void removeSelectedTracks();
    void cutSelectedTracks();
    void copySelectedTracks();
    void pasteTracks(const QModelIndex& index);

    void moveSelection(int delta);
    void moveRows(QList<int> selectedRows, int destRow);
    void moveSelectedTracks(QKeyEvent* event);
    void selectTracksById(const QList<TrackId>& tracks, int prevColumn);
    void selectTracksByPosition(const QList<int>& positions, int prevColum);

    double getBackgroundColorOpacity() const {
        return m_backgroundColorOpacity;
    }

    // Color for the table items' focus border. Default: white
    // Used by table delegates.
    static constexpr QColor kDefaultFocusBorderColor = QColor(0xff, 0xff, 0xff);
    Q_PROPERTY(QColor focusBorderColor
                    MEMBER m_focusBorderColor
                            NOTIFY focusBorderColorChanged
                                    DESIGNABLE true);
    QColor getFocusBorderColor() const {
        return m_focusBorderColor;
    }

    // Color for played tracks' text color. Default: a bit darker than Qt::darkgray
    // BaseTrackTableModel uses this for the ForegroundRole of played tracks.
    static constexpr QColor kDefaultTrackPlayedColor = QColor(0x55, 0x55, 0x55);
    Q_PROPERTY(QColor trackPlayedColor
                    MEMBER m_trackPlayedColor
                            NOTIFY trackPlayedColorChanged
                                    DESIGNABLE true);
    QColor getTrackPlayedColor() const {
        return m_trackPlayedColor;
    }
    // Color for missing tracks' text color.  Default: red
    // BaseTrackTableModel uses this for the ForegroundRole of missing tracks.
    static constexpr QColor kDefaultTrackMissingColor = QColor(0xff, 0x00, 0x00);
    Q_PROPERTY(QColor trackMissingColor
                    MEMBER m_trackMissingColor
                            NOTIFY trackMissingColorChanged
                                    DESIGNABLE true);
    QColor getTrackMissingColor() const {
        return m_trackMissingColor;
    }
    // Color for the track drop indicator line. Default: red
    static constexpr QColor kDefaultDropIndicatorColor = QColor(0xff, 0x00, 0x00);
    Q_PROPERTY(QColor dropIndicatorColor
                    MEMBER m_dropIndicatorColor
                            NOTIFY dropIndicatorColorChanged
                                    DESIGNABLE true);

  signals:
    void trackMenuVisible(bool visible);
    void focusBorderColorChanged(QColor col);
    void trackPlayedColorChanged(QColor col);
    void trackMissingColorChanged(QColor col);
    void dropIndicatorColorChanged(QColor col);

  public slots:
    void loadTrackModel(QAbstractItemModel* model, bool restoreState = false);
    void slotMouseDoubleClicked(const QModelIndex &);
    void slotUnhide();
    void slotPurge();
    void slotDeleteTracksFromDisk();
    void slotShowHideTrackMenu(bool show);

    void slotSaveCurrentViewState() {
        saveCurrentViewState();
    };
    bool slotRestoreCurrentViewState() {
        return restoreCurrentViewState();
    };
    void slotrestoreCurrentIndex() {
        restoreCurrentIndex();
    }

  private slots:
    void doSortByColumn(int headerSection, Qt::SortOrder sortOrder);
    void applySortingIfVisible();
    void applySorting();

    // Signalled 20 times per second (every 50ms) by GuiTick.
    void slotGuiTick50ms(double);
    void slotScrollValueChanged(int);

    void slotSortingChanged(int headerSection, Qt::SortOrder order);
    void slotRandomSorting();
    void keyNotationChanged();

  protected:
    QString getModelStateKey() const override;

  private:
    void addToAutoDJ(PlaylistDAO::AutoDJSendLoc loc);
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

    void paintEvent(QPaintEvent* e) override;

    void enableCachedOnly();
    void selectionChanged(const QItemSelection &selected,
                          const QItemSelection &deselected) override;

    void mousePressEvent(QMouseEvent* pEvent) override;
    void mouseReleaseEvent(QMouseEvent* pEvent) override;
    // AI-generated (Claude Code). Start of AI-generated text.
    // The pointer leaves the list: a preview that a click started stops.
    bool viewportEvent(QEvent* pEvent) override;
    void mouseDoubleClickEvent(QMouseEvent* pEvent) override;
    void hideEvent(QHideEvent* pEvent) override;
    // End of AI-generated text.
    // Mouse move event, implemented to hide the text and show an icon instead
    // when dragging.
    void mouseMoveEvent(QMouseEvent *pEvent) override;

    // Returns the list of selected row indices, or an empty list if none are selected.
    QModelIndexList getSelectedRows() const;
    // Returns the list of selected row numbers, or an empty list if none are selected.
    QList<int> getSelectedRowNumbers() const;

    // Returns the current TrackModel, or returns NULL if none is set.
    TrackModel* getTrackModel() const;

    void initTrackMenu();
    void showTrackMenu(const QPoint pos, const QModelIndex& index);

    void hideOrRemoveSelectedTracks();

    // AI-generated (Claude Code). Start of AI-generated text.
    // Alphabet search: selects the first row whose sorted column starts with
    // the typed text. Returns true when the key event was used.
    bool alphabetSearch(const QKeyEvent* pEvent);
    // Hold to open the track menu (preference "Drop-down menu").
    void startHoldTimer(const QMouseEvent* pEvent);
    void cancelHoldTimer();
    void slotHoldTimeout();
    // Preview by click: a click on the artwork starts the preview from the
    // start and a click during the preview skips ahead; a click on the overview
    // column starts the preview at the clicked position or at a cue mark near
    // it. The decisions are in PreviewClickController.
    struct PreviewClick {
        TrackPointer pTrack;
        PreviewClickController::Origin origin;
        double startSeconds;
        double lengthSeconds;
    };
    std::optional<PreviewClick> previewClickAt(const QPoint& pos);
    void ensurePreviewControls();
    void slotStopClickPreview();
    // The model changes or the view hides: only an artwork preview stops.
    void slotViewChangedForPreview();
    void slotClickLoadTimeout();
    void slotClickStartTimeout();
    // End of AI-generated text.

    const UserSettingsPointer m_pConfig;
    Library* const m_pLibrary;

    // Context menu container
    parented_ptr<WTrackMenu> m_pTrackMenu;

    const double m_backgroundColorOpacity;
    QColor m_focusBorderColor;
    QColor m_trackPlayedColor;
    QColor m_trackMissingColor;
    QColor m_dropIndicatorColor;
    bool m_sorting;

    // Control the delay to load a cover art.
    mixxx::Duration m_lastUserAction;
    bool m_selectionChangedSinceLastGuiTick;
    bool m_loadCachedOnly;

    ControlProxy* m_pCOTGuiTick;
    ControlProxy* m_pKeyNotation;
    ControlProxy* m_pSortColumn;
    ControlProxy* m_pSortOrder;

    int m_dropRow;

    // AI-generated (Claude Code). Start of AI-generated text.
    PrefixSearchBuffer m_prefixSearch;
    QElapsedTimer m_prefixClock;
    QTimer* m_pHoldTimer;
    QPoint m_holdPressPos;
    // The preview deck and the click logic (see ensurePreviewControls()).
    ControlProxy* m_pPreviewPlay;
    ControlProxy* m_pPreviewPosition;
    PreviewPlayerPort* m_pPreviewPort;
    PreviewClickController* m_pPreviewClick;
    QTimer* m_pClickStartTimer;
    QTimer* m_pClickLoadTimer;
    // The cell that the left button went down on, and the cell of the preview.
    QPersistentModelIndex m_pressCell;
    QPersistentModelIndex m_previewCell;
    // The release after a double click that the preview used is not a click.
    bool m_ignoreRelease;
    // End of AI-generated text.
};
