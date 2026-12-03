// AI-generated (Claude Code). Start of AI-generated text.
#include "widget/wdrillsidebar.h"

#include <QAbstractButton>
#include <QApplication>
#include <QButtonGroup>
#include <QContextMenuEvent>
#include <QDragMoveEvent>
#include <QDrag>
#include <QDropEvent>
#include <QMimeData>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QParallelAnimationGroup>
#include <QPushButton>
#include <QPropertyAnimation>
#include <QStackedWidget>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

#include "control/controlproxy.h"
#include "library/sidebar/pinnedplaylistmodel.h"
#include "library/sidebar/pinnedplaylists.h"
#include "library/sidebar/sidebarbreadcrumb.h"
#include "library/sidebar/sidebarknob.h"
#include "library/sidebar/sidebarlevelmodel.h"
#include "library/sidebar/sidebarpages.h"
#include "library/sidebar/sidebarpath.h"
#include "library/sidebar/sidebarsearch.h"
#include "library/sidebar/sidebarsections.h"
#include "library/sidebar/sidebarstate.h"
#include "library/sidebarmodel.h"
#include "library/treeitemmodel.h"
#include "moc_wdrillsidebar.cpp"
#include "util/assert.h"

namespace {

// The feature roots of the first Library level, in display order:
// Collection, Playlists, Queued, History. The other roots are behind "More".
const QStringList kPrimaryFeatureKeys = {
        QStringLiteral("tracks"),
        QStringLiteral("playlist"),
        QStringLiteral("autodj"),
        QStringLiteral("history")};

// The feature root whose children are the connected sticks. It is not shown:
// each stick is a section.
const QString kStickParentKey = QStringLiteral("rekordbox");

// The second entry of the data of a stick row that the app did not read yet.
const QString kStickNotReadMarker = QStringLiteral("::isRecordboxDevice::");

// The widget key of the Library section (a stick key is its root path).
const QString kLibrarySectionKey = QStringLiteral("::library");

// The feature root of the playlists (only its playlists can be pinned).
const QString kPlaylistRootKey = QStringLiteral("playlist");

// The jump box does not search this feature: its children are a file system
// that loads when it opens.
const QString kComputerKey = QStringLiteral("computer");

// Sets a QSS property and polishes the widget again when it changes.
void setStyleProperty(QWidget* pWidget, const char* pName, bool value) {
    if (pWidget->property(pName).toBool() == value) {
        return;
    }
    pWidget->setProperty(pName, value);
    pWidget->style()->unpolish(pWidget);
    pWidget->style()->polish(pWidget);
}

} // namespace

// AI-generated (Claude Code). Start of AI-generated text.
// The breadcrumb row: the steps go on as many lines as the width needs, so no
// step is cut. A line breaks before a step, never before its ">".
class BreadcrumbFlowLayout : public QLayout {
  public:
    explicit BreadcrumbFlowLayout(QWidget* pParent)
            : QLayout(pParent) {
    }
    ~BreadcrumbFlowLayout() override {
        while (QLayoutItem* pItem = takeAt(0)) {
            delete pItem;
        }
    }

    void addItem(QLayoutItem* pItem) override {
        m_items.append(pItem);
    }
    int count() const override {
        return static_cast<int>(m_items.size());
    }
    QLayoutItem* itemAt(int index) const override {
        return m_items.value(index);
    }
    QLayoutItem* takeAt(int index) override {
        return index >= 0 && index < m_items.size() ? m_items.takeAt(index) : nullptr;
    }
    Qt::Orientations expandingDirections() const override {
        return {};
    }
    bool hasHeightForWidth() const override {
        return true;
    }
    int heightForWidth(int width) const override {
        return arrange(QRect(0, 0, width, 0), false);
    }
    void setGeometry(const QRect& rect) override {
        QLayout::setGeometry(rect);
        arrange(rect, true);
    }
    QSize sizeHint() const override {
        // One line.
        QSize size;
        for (const QLayoutItem* pItem : m_items) {
            if (!pItem->isEmpty()) {
                const QSize hint = pItem->sizeHint();
                size.setWidth(size.width() + hint.width() + spacing());
                size.setHeight(std::max(size.height(), hint.height()));
            }
        }
        return size;
    }
    QSize minimumSize() const override {
        QSize size;
        for (const QLayoutItem* pItem : m_items) {
            if (!pItem->isEmpty()) {
                size = size.expandedTo(pItem->minimumSize());
            }
        }
        return size;
    }

  private:
    static bool isSeparator(const QLayoutItem* pItem) {
        return pItem && pItem->widget() &&
                pItem->widget()->objectName() == QStringLiteral("SidebarBreadcrumbSeparator");
    }

    /// Places the items in `rect` (when `apply`) and returns the height.
    int arrange(const QRect& rect, bool apply) const {
        const int gap = std::max(0, spacing());
        const int right = rect.x() + rect.width();
        int x = rect.x();
        int y = rect.y();
        int lineHeight = 0;
        for (int i = 0; i < m_items.size(); ++i) {
            QLayoutItem* pItem = m_items[i];
            if (pItem->isEmpty()) {
                continue;
            }
            const QSize hint = pItem->sizeHint();
            const int width = std::min(hint.width(), std::max(0, rect.width()));
            // The step and the ">" after it stay on one line.
            int needed = width;
            if (i + 1 < m_items.size() && isSeparator(m_items[i + 1])) {
                needed += gap + m_items[i + 1]->sizeHint().width();
            }
            if (x > rect.x() && !isSeparator(pItem) && x + needed > right) {
                x = rect.x();
                y += lineHeight + gap;
                lineHeight = 0;
            }
            if (apply) {
                pItem->setGeometry(QRect(QPoint(x, y), QSize(width, hint.height())));
            }
            x += width + gap;
            lineHeight = std::max(lineHeight, hint.height());
        }
        return y + lineHeight - rect.y();
    }

    QList<QLayoutItem*> m_items;
};
// End of AI-generated text.

class WDrillSidebarListView;

// One section: the header line and the body (breadcrumb row and list).
class WSidebarSection {
  public:
    QString key;
    bool isLibrary = false;
    SidebarBreadcrumb* pBreadcrumb = nullptr;
    QToolButton* pHeader = nullptr;
    QWidget* pBody = nullptr;
    QWidget* pBar = nullptr;
    QLayout* pBarLayout = nullptr;
    WDrillSidebarListView* pList = nullptr;
    SidebarLevelModel* pLevel = nullptr;
    QLabel* pReading = nullptr;
};

// Paints a row as usual, then the knob highlight (an outline and a light
// fill in the knob colour) on the row of the knob cursor.
class WDrillSidebarItemDelegate : public QStyledItemDelegate {
  public:
    // True for the row of the knob cursor.
    using IsKnobFunction = std::function<bool(const QModelIndex&)>;

    WDrillSidebarItemDelegate(WDrillSidebar* pSidebar,
            QObject* pParent,
            IsKnobFunction isKnob = IsKnobFunction())
            : QStyledItemDelegate(pParent),
              m_pSidebar(pSidebar),
              m_isKnob(std::move(isKnob)) {
    }

    void paint(QPainter* pPainter,
            const QStyleOptionViewItem& option,
            const QModelIndex& index) const override {
        QStyledItemDelegate::paint(pPainter, option, index);
        const bool isKnob = m_isKnob
                ? m_isKnob(index)
                : index.data(SidebarLevelModel::IsKnobRole).toBool();
        if (!isKnob) {
            return;
        }
        QColor color = m_pSidebar->knobColor();
        pPainter->save();
        QColor fill = color;
        fill.setAlpha(48);
        pPainter->fillRect(option.rect, fill);
        QPen pen(color);
        pen.setWidth(2);
        pPainter->setPen(pen);
        pPainter->setBrush(Qt::NoBrush);
        pPainter->drawRect(option.rect.adjusted(1, 1, -1, -1));
        pPainter->restore();
    }

  private:
    WDrillSidebar* m_pSidebar;
    IsKnobFunction m_isKnob;
};

// A jump box result: the list name, and below it in a dim line the path
// ("Library > Playlists > Folder A", or the stick name first).
class WDrillSidebarJumpDelegate : public QStyledItemDelegate {
  public:
    WDrillSidebarJumpDelegate(WDrillSidebar* pSidebar, QObject* pParent)
            : QStyledItemDelegate(pParent),
              m_pSidebar(pSidebar) {
    }

    QSize sizeHint(const QStyleOptionViewItem& option,
            const QModelIndex& index) const override {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        size.setHeight(size.height() + option.fontMetrics.height());
        return size;
    }

    void paint(QPainter* pPainter,
            const QStyleOptionViewItem& option,
            const QModelIndex& index) const override {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const QString label = opt.text;
        opt.text.clear();
        QStyle* pStyle = opt.widget ? opt.widget->style() : QApplication::style();
        pStyle->drawControl(QStyle::CE_ItemViewItem, &opt, pPainter, opt.widget);
        const QRect textRect =
                pStyle->subElementRect(QStyle::SE_ItemViewItemText, &opt, opt.widget);
        const int lineHeight = opt.fontMetrics.height();
        const QRect labelRect(textRect.left(), textRect.top(), textRect.width(), lineHeight);
        const QRect pathRect(textRect.left(),
                textRect.top() + lineHeight,
                textRect.width(),
                lineHeight);
        pPainter->save();
        const bool selected = opt.state.testFlag(QStyle::State_Selected);
        pPainter->setPen(opt.palette.color(
                selected ? QPalette::HighlightedText : QPalette::Text));
        pPainter->drawText(labelRect,
                Qt::AlignLeft | Qt::AlignVCenter,
                opt.fontMetrics.elidedText(label, Qt::ElideRight, labelRect.width()));
        pPainter->setPen(m_pSidebar->jumpPathColor());
        const QString path = index.data(SidebarJumpModel::PathTextRole).toString();
        pPainter->drawText(pathRect,
                Qt::AlignLeft | Qt::AlignVCenter,
                opt.fontMetrics.elidedText(path, Qt::ElideMiddle, pathRect.width()));
        pPainter->restore();
    }

  private:
    WDrillSidebar* m_pSidebar;
};

// The list of the open level of one section. It turns keys, the context menu
// and drops into calls of the sidebar.
class WDrillSidebarListView : public QListView {
  public:
    WDrillSidebarListView(WDrillSidebar* pSidebar, WSidebarSection* pSection, QWidget* pParent)
            : QListView(pParent),
              m_pSidebar(pSidebar),
              m_pSection(pSection) {
        setObjectName(QStringLiteral("SidebarLevelList"));
        // Shift / Ctrl select several playlists for a drag to a stick.
        setSelectionMode(QAbstractItemView::ExtendedSelection);
        setEditTriggers(QAbstractItemView::NoEditTriggers);
        setUniformItemSizes(true);
        setDragEnabled(true);
        setAcceptDrops(true);
        setDragDropMode(QAbstractItemView::DragDrop);
        setDefaultDropAction(Qt::MoveAction);
        setDropIndicatorShown(true);
        setMinimumHeight(0);
    }

  protected:
    // AI-generated (Claude Code). Start of AI-generated text.
    // A single click drills in or picks (on release). The second click of a
    // double click lands on what shows then, often the next level: it does
    // nothing, so it never picks the row under the pointer there.
    void mouseDoubleClickEvent(QMouseEvent* pEvent) override {
        m_ignoreRelease = true;
        pEvent->accept();
    }

    void mouseReleaseEvent(QMouseEvent* pEvent) override {
        if (m_ignoreRelease) {
            m_ignoreRelease = false;
            pEvent->accept();
            return;
        }
        QListView::mouseReleaseEvent(pEvent);
    }
    // End of AI-generated text.

    void keyPressEvent(QKeyEvent* pEvent) override {
        const QModelIndex source = m_pSidebar->cursorSourceIndex(m_pSection);
        switch (pEvent->key()) {
        case Qt::Key_Backspace:
        case Qt::Key_Left:
            m_pSidebar->goBack();
            return;
        case Qt::Key_Escape:
            if (!m_pSidebar->goBack()) {
                emit m_pSidebar->setLibraryFocus(FocusWidget::TracksTable);
            }
            return;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            m_pSidebar->activateListRow(m_pSection);
            return;
        case Qt::Key_Right:
            if (m_pSidebar->isLeafAtCursor()) {
                emit m_pSidebar->setLibraryFocus(FocusWidget::TracksTable);
            } else {
                m_pSidebar->activateListRow(m_pSection);
            }
            return;
        case Qt::Key_F2:
            m_pSidebar->renameCursorItem();
            return;
        case Qt::Key_Delete:
            if (source.isValid()) {
                emit m_pSidebar->deleteItem(source);
            }
            return;
        case Qt::Key_Up:
        case Qt::Key_Down:
        case Qt::Key_PageUp:
        case Qt::Key_PageDown:
        case Qt::Key_Home:
        case Qt::Key_End: {
            QListView::keyPressEvent(pEvent);
            // As in the tree: the track list follows the cursor.
            const QModelIndex moved = m_pSidebar->cursorSourceIndex(m_pSection);
            if (moved.isValid()) {
                selectionModel()->select(currentIndex(), QItemSelectionModel::ClearAndSelect);
                // The next knob turn goes on from here.
                if (m_pSidebar->m_pKnob) {
                    m_pSidebar->m_pKnob->syncToMouse(moved);
                }
                emit m_pSidebar->pressed(moved);
            }
            return;
        }
        default:
            QListView::keyPressEvent(pEvent);
        }
    }

    void contextMenuEvent(QContextMenuEvent* pEvent) override {
        const QModelIndex source = sourceAt(pEvent->pos());
        if (!source.isValid()) {
            return;
        }
        selectionModel()->setCurrentIndex(indexAt(pEvent->pos()), QItemSelectionModel::NoUpdate);
        // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
        // A list picked for its menu shows its tracks and is the selected
        // item, as after a left click (and as in the tree sidebar): the saved
        // place follows it. A folder shows its content but does not open. The
        // index stays valid if the feature changes the model when it shows
        // the tracks.
        const QPersistentModelIndex menuSource(source);
        m_pSidebar->selectForMenu(menuSource);
        // End of AI-generated text.
        pEvent->accept();
        emit m_pSidebar->rightClicked(pEvent->globalPos(), menuSource);
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    // The drag of the selected playlists and folders: into a folder of a
    // list, or onto a stick header (export).
    void startDrag(Qt::DropActions supportedActions) override {
        Q_UNUSED(supportedActions);
        QMimeData* pData = model() ? model()->mimeData(selectedIndexes()) : nullptr;
        if (!pData) {
            return;
        }
        m_pSidebar->beginNodeDrag(sidebarexport::decodeNodeIds(pData->data(nodeFormat())));
        auto* pDrag = new QDrag(this);
        pDrag->setMimeData(pData);
        // The level model moves the items itself: the view removes no row.
        pDrag->exec(Qt::MoveAction | Qt::CopyAction, Qt::MoveAction);
        m_pSidebar->endNodeDrag();
    }

    static QString nodeFormat() {
        return QString::fromLatin1(SidebarModel::kNodeMimeType);
    }

    bool isNodeDrag(const QDropEvent* pEvent) const {
        const auto* pSourceWidget = qobject_cast<const QWidget*>(pEvent->source());
        return pEvent->mimeData()->hasFormat(nodeFormat()) && pSourceWidget &&
                m_pSidebar->isAncestorOf(pSourceWidget);
    }

    bool acceptsNodes(const QDropEvent* pEvent) const {
        return model() &&
                model()->canDropMimeData(pEvent->mimeData(),
                        Qt::MoveAction,
                        -1,
                        -1,
                        indexAt(pEvent->position().toPoint()));
    }
    // End of AI-generated text.

    void dragEnterEvent(QDragEnterEvent* pEvent) override {
        if (pEvent->mimeData()->hasUrls() || isNodeDrag(pEvent)) {
            pEvent->acceptProposedAction();
        } else {
            pEvent->ignore();
        }
    }

    void dragMoveEvent(QDragMoveEvent* pEvent) override {
        if (isNodeDrag(pEvent)) {
            if (acceptsNodes(pEvent)) {
                pEvent->setDropAction(Qt::MoveAction);
                pEvent->accept();
            } else {
                pEvent->ignore();
            }
            return;
        }
        const QModelIndex source = sourceAt(pEvent->position().toPoint());
        if (m_pSidebar->m_pModel && source.isValid() &&
                m_pSidebar->m_pModel->dragMoveAccept(source, pEvent->mimeData()->urls())) {
            pEvent->acceptProposedAction();
        } else {
            pEvent->ignore();
        }
    }

    void dropEvent(QDropEvent* pEvent) override {
        if (isNodeDrag(pEvent)) {
            if (model() &&
                    model()->dropMimeData(pEvent->mimeData(),
                            Qt::MoveAction,
                            -1,
                            -1,
                            indexAt(pEvent->position().toPoint()))) {
                // Accepted as a copy: the drag source must not remove rows.
                pEvent->setDropAction(Qt::CopyAction);
                pEvent->accept();
            } else {
                pEvent->ignore();
            }
            return;
        }
        const QModelIndex source = sourceAt(pEvent->position().toPoint());
        if (m_pSidebar->m_pModel && source.isValid() &&
                m_pSidebar->m_pModel->dropAccept(
                        source, pEvent->mimeData()->urls(), pEvent->source())) {
            pEvent->acceptProposedAction();
        } else {
            pEvent->ignore();
        }
    }

  private:
    QModelIndex sourceAt(const QPoint& pos) const {
        return m_pSidebar->sourceIndexAtRow(m_pSection, indexAt(pos).row());
    }

    WDrillSidebar* m_pSidebar;
    WSidebarSection* m_pSection;
    // The release of a double click does not click.
    bool m_ignoreRelease = false;
};

// The pinned playlists. A drag moves a pin; the context menu unpins it (also
// a greyed pin whose playlist is gone).
class WDrillSidebarPinList : public QListView {
  public:
    explicit WDrillSidebarPinList(WDrillSidebar* pSidebar)
            : QListView(pSidebar),
              m_pSidebar(pSidebar) {
        setObjectName(QStringLiteral("SidebarPinnedList"));
        setSelectionMode(QAbstractItemView::SingleSelection);
        setEditTriggers(QAbstractItemView::NoEditTriggers);
        setUniformItemSizes(true);
        setDragEnabled(true);
        setAcceptDrops(true);
        setDragDropMode(QAbstractItemView::InternalMove);
        setDefaultDropAction(Qt::MoveAction);
        setDropIndicatorShown(true);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }

    // The height of all rows: the list does not scroll.
    void fitToRows() {
        const int rows = model() ? model()->rowCount() : 0;
        const int rowHeight = rows > 0 ? sizeHintForRow(0) : 0;
        setFixedHeight(rows * rowHeight + 2 * frameWidth());
        setVisible(rows > 0);
    }

  protected:
    void contextMenuEvent(QContextMenuEvent* pEvent) override {
        const QModelIndex index = indexAt(pEvent->pos());
        if (!index.isValid() || !m_pSidebar->m_pPins) {
            return;
        }
        pEvent->accept();
        QMenu menu(this);
        QAction* pUnpin = menu.addAction(WDrillSidebar::tr("Unpin playlist"));
        if (menu.exec(pEvent->globalPos()) == pUnpin && m_pSidebar->m_pPins) {
            m_pSidebar->m_pPins->unpinAt(index.row());
        }
    }

    void dragEnterEvent(QDragEnterEvent* pEvent) override {
        if (pEvent->source() == this) {
            QListView::dragEnterEvent(pEvent);
        } else if (pEvent->mimeData()->hasUrls()) {
            // Tracks for the playlist of a pin.
            pEvent->acceptProposedAction();
        } else {
            pEvent->ignore();
        }
    }

    void dragMoveEvent(QDragMoveEvent* pEvent) override {
        if (pEvent->source() == this) {
            QListView::dragMoveEvent(pEvent);
        } else if (model() && pEvent->mimeData()->hasUrls() &&
                model()->canDropMimeData(pEvent->mimeData(),
                        Qt::CopyAction,
                        -1,
                        -1,
                        indexAt(pEvent->position().toPoint()))) {
            pEvent->setDropAction(Qt::CopyAction);
            pEvent->accept();
        } else {
            pEvent->ignore();
        }
    }

    void dropEvent(QDropEvent* pEvent) override {
        if (pEvent->source() != this && model() && pEvent->mimeData()->hasUrls()) {
            m_pSidebar->m_pPinDropSource = pEvent->source();
            const bool dropped = model()->dropMimeData(pEvent->mimeData(),
                    Qt::CopyAction,
                    -1,
                    -1,
                    indexAt(pEvent->position().toPoint()));
            m_pSidebar->m_pPinDropSource = nullptr;
            if (dropped) {
                pEvent->setDropAction(Qt::CopyAction);
                pEvent->accept();
            } else {
                pEvent->ignore();
            }
            return;
        }
        if (pEvent->source() != this || !model()) {
            pEvent->ignore();
            return;
        }
        const int from = currentIndex().row();
        const QPoint pos = pEvent->position().toPoint();
        const QModelIndex target = indexAt(pos);
        int to = model()->rowCount();
        if (target.isValid()) {
            const QRect rect = visualRect(target);
            to = pos.y() < rect.center().y() ? target.row() : target.row() + 1;
        }
        if (from >= 0) {
            model()->moveRows(QModelIndex(), from, 1, QModelIndex(), to);
        }
        // The pins model moved the row: the view must not remove a row.
        pEvent->setDropAction(Qt::IgnoreAction);
        pEvent->accept();
        stopAutoScroll();
        setState(QAbstractItemView::NoState);
        viewport()->update();
    }

  private:
    WDrillSidebar* m_pSidebar;
};

WDrillSidebar::WDrillSidebar(QWidget* pParent)
        : QWidget(pParent),
          WBaseWidget(this),
          m_pSectionsHost(new QWidget(this)),
          m_pLayout(new QVBoxLayout(m_pSectionsHost)) {
    setObjectName(QStringLiteral("DrillSidebar"));
    m_pSectionsHost->setObjectName(QStringLiteral("SidebarSections"));
    m_pLayout->setContentsMargins(0, 0, 0, 0);
    m_pLayout->setSpacing(0);
    buildTop();
}

void WDrillSidebar::buildTop() {
    auto* pOuter = new QVBoxLayout(this);
    pOuter->setContentsMargins(0, 0, 0, 0);
    pOuter->setSpacing(0);

    // Library | Categories.
    auto* pPageRow = new QWidget(this);
    pPageRow->setObjectName(QStringLiteral("SidebarPages"));
    auto* pPageRowLayout = new QHBoxLayout(pPageRow);
    pPageRowLayout->setContentsMargins(0, 0, 0, 0);
    pPageRowLayout->setSpacing(0);
    m_pPageButtons = new QButtonGroup(this);
    m_pPageButtons->setExclusive(true);
    for (int page = 0; page < 2; ++page) {
        auto* pButton = new QToolButton(pPageRow);
        pButton->setObjectName(QStringLiteral("SidebarPageButton"));
        pButton->setCheckable(true);
        pButton->setChecked(page == 0);
        pButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        pButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
        pButton->setFocusPolicy(Qt::NoFocus);
        pButton->setCursor(Qt::PointingHandCursor);
        pButton->setText(page == 0 ? tr("Library") : tr("Categories"));
        m_pPageButtons->addButton(pButton, page);
        pPageRowLayout->addWidget(pButton);
    }
    connect(m_pPageButtons, &QButtonGroup::idClicked, this, [this](int page) {
        if (m_pKnob) {
            m_pKnob->syncToMouse(QModelIndex());
        }
        if (m_pPages) {
            m_pPages->activate(page);
        }
    });
    pOuter->addWidget(pPageRow);

    m_pPageStack = new QStackedWidget(this);
    m_pPageStack->setObjectName(QStringLiteral("SidebarPageStack"));
    pOuter->addWidget(m_pPageStack, 1);

    // AI-generated (Claude Code). Start of AI-generated text.
    // The Hot Cue Banks button: below the page stack, so it shows on both
    // pages. It is the last item of the knob order.
    m_pHotCueBanksButton = new QPushButton(tr("Hot Cue Banks"), this);
    m_pHotCueBanksButton->setObjectName(QStringLiteral("SidebarHotCueBanksButton"));
    m_pHotCueBanksButton->setFocusPolicy(Qt::NoFocus);
    m_pHotCueBanksButton->setCursor(Qt::PointingHandCursor);
    connect(m_pHotCueBanksButton, &QPushButton::clicked, this, [this]() {
        if (m_pKnob) {
            m_pKnob->syncToMouse(QModelIndex());
        }
        triggerHotCueBanks();
    });
    pOuter->addWidget(m_pHotCueBanksButton);
    // End of AI-generated text.

    // The Library page.
    auto* pLibraryPage = new QWidget(m_pPageStack);
    pLibraryPage->setObjectName(QStringLiteral("SidebarLibraryPage"));
    auto* pLibraryLayout = new QVBoxLayout(pLibraryPage);
    pLibraryLayout->setContentsMargins(0, 0, 0, 0);
    pLibraryLayout->setSpacing(0);
    m_pJumpBox = new QLineEdit(pLibraryPage);
    m_pJumpBox->setObjectName(QStringLiteral("SidebarJumpBox"));
    m_pJumpBox->setPlaceholderText(tr("Jump to any list"));
    m_pJumpBox->setClearButtonEnabled(true);
    m_pJumpBox->installEventFilter(this);
    pLibraryLayout->addWidget(m_pJumpBox);
    m_pJumpResults = new QListView(pLibraryPage);
    m_pJumpResults->setObjectName(QStringLiteral("SidebarJumpResults"));
    m_pJumpResults->setSelectionMode(QAbstractItemView::SingleSelection);
    m_pJumpResults->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_pJumpResults->setItemDelegate(new WDrillSidebarJumpDelegate(this, m_pJumpResults));
    m_pJumpResults->installEventFilter(this);
    m_pJumpResults->hide();
    pLibraryLayout->addWidget(m_pJumpResults, 1);
    auto* pPinList = new WDrillSidebarPinList(this);
    pPinList->setParent(pLibraryPage);
    pPinList->setItemDelegate(new WDrillSidebarItemDelegate(this,
            pPinList,
            [this](const QModelIndex& index) {
                if (!m_pKnob) {
                    return false;
                }
                const SidebarKnobItem item = m_pKnob->highlighted();
                return item.kind == SidebarKnobItem::Kind::Pin && item.row == index.row();
            }));
    pPinList->hide();
    m_pPinList = pPinList;
    pLibraryLayout->addWidget(m_pPinList);
    m_pSectionsHost->setParent(pLibraryPage);
    pLibraryLayout->addWidget(m_pSectionsHost, 1);
    m_pPageStack->addWidget(pLibraryPage);
    m_pLibraryPageLayout = pLibraryLayout;

    // The Categories page.
    // AI-generated (Claude Code). Start of AI-generated text.
    // It shows the sections of the Categories model (see setCategoriesModel);
    // without that model it is empty.
    m_pCategoriesPage = new QWidget(m_pPageStack);
    m_pCategoriesPage->setObjectName(QStringLiteral("SidebarCategoriesPage"));
    m_pCategoriesPageLayout = new QVBoxLayout(m_pCategoriesPage);
    m_pCategoriesPageLayout->setContentsMargins(0, 0, 0, 0);
    m_pCategoriesPageLayout->setSpacing(0);
    // End of AI-generated text.
    m_pPageStack->addWidget(m_pCategoriesPage);
}

void WDrillSidebar::setPinnedPlaylists(PinnedPlaylists* pPins, UserSettingsPointer pConfig) {
    VERIFY_OR_DEBUG_ASSERT(!m_pModel) {
        return;
    }
    m_pPins = pPins;
    m_pConfig = std::move(pConfig);
}

void WDrillSidebar::setJumpPathColor(const QColor& color) {
    m_jumpPathColor = color;
    m_pJumpResults->viewport()->update();
}

void WDrillSidebar::openSourceItem(const QModelIndex& source) {
    if (!m_pModel || !m_pSections || !source.isValid()) {
        return;
    }
    const QPersistentModelIndex item(source);
    // The feature shows the tracks (and reads a stick the first time).
    emit clicked(item);
    if (!item.isValid()) {
        return;
    }
    if (m_pModel->hasChildren(item) && m_pModel->rowCount(item) == 0) {
        // Lazy children load when the item opens.
        emit expanded(item);
    }
    if (!item.isValid() || !m_pSections->openItem(item)) {
        return;
    }
    if (m_pKnob) {
        m_pKnob->syncToMouse(item);
    }
    WSidebarSection* pSection = activeSection();
    if (pSection) {
        pSection->pList->setFocus(Qt::OtherFocusReason);
    }
}

void WDrillSidebar::openJumpResult(int row) {
    if (!m_pJumpModel || row < 0 || row >= m_pJumpModel->rowCount()) {
        return;
    }
    const QPersistentModelIndex source(m_pJumpModel->sourceIndex(row));
    // The results close; the sections show the opened item.
    m_pJumpBox->clear();
    openSourceItem(source);
}

void WDrillSidebar::openPin(int row) {
    if (!m_pPinModel || m_pPinModel->isMissing(row)) {
        return;
    }
    openSourceItem(m_pPinModel->sourceIndex(row));
}

void WDrillSidebar::slotPageChanged(int page) {
    m_pPageStack->setCurrentIndex(page);
    // AI-generated (Claude Code). Start of AI-generated text.
    showPageSections(page == static_cast<int>(SidebarPages::Page::Categories));
    // End of AI-generated text.
    if (QAbstractButton* pButton = m_pPageButtons->button(page)) {
        pButton->setChecked(true);
    }
}

void WDrillSidebar::slotJumpActiveChanged(bool active) {
    m_pJumpResults->setVisible(active);
    m_pSectionsHost->setVisible(!active);
    if (active) {
        m_pPinList->hide();
        if (m_pJumpModel->rowCount() > 0) {
            m_pJumpResults->setCurrentIndex(m_pJumpModel->index(0, 0));
        }
    } else {
        updatePins();
        slideSections();
    }
}

void WDrillSidebar::updatePins() {
    if (!m_pPinModel) {
        return;
    }
    if (m_pKnob) {
        m_pKnob->setPins(m_pPinModel->labels());
    }
    static_cast<WDrillSidebarPinList*>(m_pPinList)->fitToRows();
    if (m_pJumpModel && m_pJumpModel->isActive()) {
        m_pPinList->hide();
    }
}

bool WDrillSidebar::eventFilter(QObject* pObject, QEvent* pEvent) {
    // AI-generated (Claude Code). Start of AI-generated text.
    switch (pEvent->type()) {
    case QEvent::DragEnter:
    case QEvent::DragMove:
    case QEvent::DragLeave:
    case QEvent::Drop: {
        const int section = sectionOfHeader(pObject);
        if (section >= 0) {
            return headerDragEvent(section, pEvent);
        }
        break;
    }
    default:
        break;
    }
    // End of AI-generated text.
    if (pEvent->type() != QEvent::KeyPress ||
            (pObject != m_pJumpBox && pObject != m_pJumpResults)) {
        return QWidget::eventFilter(pObject, pEvent);
    }
    auto* pKeyEvent = static_cast<QKeyEvent*>(pEvent);
    const int rows = m_pJumpModel ? m_pJumpModel->rowCount() : 0;
    const int current = m_pJumpResults->currentIndex().row();
    switch (pKeyEvent->key()) {
    case Qt::Key_Up:
    case Qt::Key_Down: {
        if (rows == 0) {
            return true;
        }
        const int step = pKeyEvent->key() == Qt::Key_Up ? -1 : 1;
        const int row = std::clamp(current < 0 ? 0 : current + step, 0, rows - 1);
        m_pJumpResults->setCurrentIndex(m_pJumpModel->index(row, 0));
        return true;
    }
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (rows > 0) {
            openJumpResult(current < 0 ? 0 : current);
        }
        return true;
    case Qt::Key_Escape:
        if (!m_pJumpBox->text().isEmpty()) {
            m_pJumpBox->clear();
            return true;
        }
        break;
    default:
        if (pObject == m_pJumpResults && !pKeyEvent->text().isEmpty()) {
            // Typing in the results goes on in the box.
            m_pJumpBox->setFocus(Qt::OtherFocusReason);
            QApplication::sendEvent(m_pJumpBox, pEvent);
            return true;
        }
        break;
    }
    return QWidget::eventFilter(pObject, pEvent);
}

// AI-generated (Claude Code). Start of AI-generated text.
void WDrillSidebar::setFolderPlaylistsFunction(
        sidebarexport::FolderPlaylistsFunction folderPlaylists) {
    m_folderPlaylists = std::move(folderPlaylists);
    if (m_pDragState) {
        m_pDragState->setFolderPlaylistsFunction(m_folderPlaylists);
    }
}

void WDrillSidebar::beginNodeDrag(const QStringList& nodeIds) {
    if (m_pDragState) {
        m_pDragState->begin(nodeIds);
    }
}

void WDrillSidebar::endNodeDrag() {
    if (m_pDragState && m_pDragState->isActive()) {
        m_pDragState->cancel();
    }
}

int WDrillSidebar::sectionOfHeader(const QObject* pObject) const {
    for (int i = 0; i < m_sectionWidgets.size(); ++i) {
        if (m_sectionWidgets[i]->pHeader == pObject) {
            return i;
        }
    }
    return -1;
}

bool WDrillSidebar::headerDragEvent(int section, QEvent* pEvent) {
    if (!m_pDragState) {
        return false;
    }
    switch (pEvent->type()) {
    case QEvent::DragEnter:
    case QEvent::DragMove: {
        // QDragEnterEvent is a QDragMoveEvent.
        auto* pMoveEvent = static_cast<QDragMoveEvent*>(pEvent);
        if (m_pDragState->isDropTarget(section)) {
            m_pDragState->hover(section);
            pMoveEvent->setDropAction(Qt::CopyAction);
            pMoveEvent->accept();
        } else {
            m_pDragState->hover(-1);
            pMoveEvent->ignore();
        }
        return true;
    }
    case QEvent::DragLeave:
        m_pDragState->hover(-1);
        return true;
    case QEvent::Drop: {
        auto* pDropEvent = static_cast<QDropEvent*>(pEvent);
        if (m_pDragState->drop(section)) {
            pDropEvent->setDropAction(Qt::CopyAction);
            pDropEvent->accept();
        } else {
            pDropEvent->ignore();
        }
        return true;
    }
    default:
        return false;
    }
}

void WDrillSidebar::slotSticksShownChanged(bool shown) {
    if (!m_pSections) {
        return;
    }
    // Every stick header grows by a line "Drop to export"; the bodies stay.
    for (int i = 0; i < m_sectionWidgets.size() && i < m_pSections->count(); ++i) {
        WSidebarSection* pSection = m_sectionWidgets[i];
        if (pSection->isLibrary) {
            continue;
        }
        const QString label = m_pSections->label(i);
        pSection->pHeader->setText(
                shown ? label + QLatin1Char('\n') + tr("Drop to export") : label);
        setStyleProperty(pSection->pHeader, "dropTarget", shown);
        if (!shown) {
            setStyleProperty(pSection->pHeader, "dropHighlight", false);
        }
    }
}

void WDrillSidebar::slotDropHighlightChanged(int section) {
    for (int i = 0; i < m_sectionWidgets.size(); ++i) {
        setStyleProperty(m_sectionWidgets[i]->pHeader, "dropHighlight", i == section);
    }
}
// End of AI-generated text.

WDrillSidebar::~WDrillSidebar() {
    qDeleteAll(m_sectionWidgets);
}

QString WDrillSidebar::keyOfIndex(const QModelIndex& index) {
    if (!index.isValid()) {
        return QString();
    }
    if (!index.parent().isValid()) {
        const QString iconName = index.data(SidebarModel::IconNameRole).toString();
        if (!iconName.isEmpty()) {
            return iconName;
        }
    } else {
        // A stick row has {root, kind}: its key is the root, which does not
        // change when the volume label arrives.
        const QString data = SidebarPath::keyFromItemData(index.data(SidebarModel::DataRole));
        if (!data.isEmpty()) {
            return data;
        }
    }
    return index.data(Qt::DisplayRole).toString();
}

void WDrillSidebar::setSidebarModel(SidebarModel* pModel) {
    VERIFY_OR_DEBUG_ASSERT(!m_pModel && pModel) {
        return;
    }
    m_pModel = pModel;
    m_pSections = new SidebarSections(pModel, keyOfIndex, this);
    m_pSections->setStickParentKey(kStickParentKey);
    m_pSections->setLibrary(tr("Library"), kPrimaryFeatureKeys, tr("More"));
    // AI-generated (Claude Code). Start of AI-generated text.
    // A drag of playlists opens the stick headers as drop targets.
    m_pDragState = new SidebarDragState(m_pSections, this);
    m_pDragState->setFolderPlaylistsFunction(m_folderPlaylists);
    connect(m_pDragState,
            &SidebarDragState::sticksShownChanged,
            this,
            &WDrillSidebar::slotSticksShownChanged);
    connect(m_pDragState,
            &SidebarDragState::highlightChanged,
            this,
            &WDrillSidebar::slotDropHighlightChanged);
    connect(m_pDragState,
            &SidebarDragState::exportToStickRequested,
            this,
            &WDrillSidebar::exportToStickRequested);
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    m_pLibraryModel = pModel;
    m_pLibrarySections = m_pSections;
    connectSections(m_pSections);
    m_pKnob = makeKnob(m_pSections);
    m_pLibraryKnob = m_pKnob;
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    // The track list takes the focus (a press, Enter, a click, Tab): the
    // knob highlight hides at once. BACK from the tracks shows it again.
    connect(this, &WDrillSidebar::setLibraryFocus, this, [this](FocusWidget newFocus) {
        if (m_pKnob && newFocus == FocusWidget::TracksTable) {
            m_pKnob->hideHighlight();
        }
    });
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget* pOld, QWidget* pNow) {
        // A popup (a context menu) or another window keeps it.
        if (!m_pKnob || !pNow || pNow->window() != window() ||
                pNow->windowType() == Qt::Popup) {
            return;
        }
        const bool wasInside = pOld && (pOld == this || isAncestorOf(pOld));
        const bool isInside = pNow == this || isAncestorOf(pNow);
        if (wasInside && !isInside) {
            m_pKnob->hideHighlight();
        }
    });
    // End of AI-generated text.
    m_pKnobTimer = new QTimer(this);
    m_pKnobTimer->setSingleShot(true);
    connect(m_pKnobTimer, &QTimer::timeout, this, &WDrillSidebar::updateKnobHighlight);

    // Library / Categories (the choice is saved with a configuration).
    m_pPages = new SidebarPages(m_pConfig, this);
    const QStringList pageLabels = m_pPages->labels();
    for (int page = 0; page < pageLabels.size(); ++page) {
        if (QAbstractButton* pButton = m_pPageButtons->button(page)) {
            pButton->setText(pageLabels[page]);
        }
    }
    m_pKnob->setTopSelections(pageLabels);
    connect(m_pPages, &SidebarPages::pageChanged, this, &WDrillSidebar::slotPageChanged);
    slotPageChanged(static_cast<int>(m_pPages->page()));

    // The jump box.
    SidebarSearchOptions options;
    options.libraryLabel = tr("Library");
    options.stickParentKey = kStickParentKey;
    options.skipKeys = {kComputerKey};
    options.keyFunction = keyOfIndex;
    m_pJumpModel = new SidebarJumpModel(pModel, options, this);
    m_pJumpResults->setModel(m_pJumpModel);
    connect(m_pJumpBox, &QLineEdit::textChanged, m_pJumpModel, &SidebarJumpModel::setText);
    connect(m_pJumpModel,
            &SidebarJumpModel::activeChanged,
            this,
            &WDrillSidebar::slotJumpActiveChanged);
    connect(m_pJumpModel, &QAbstractItemModel::modelReset, this, [this]() {
        if (m_pJumpModel->rowCount() > 0 && !m_pJumpResults->currentIndex().isValid()) {
            m_pJumpResults->setCurrentIndex(m_pJumpModel->index(0, 0));
        }
    });
    connect(m_pJumpResults, &QListView::clicked, this, [this](const QModelIndex& index) {
        openJumpResult(index.row());
    });

    // The pins.
    if (m_pPins) {
        m_pPinModel = new PinnedPlaylistModel(m_pPins, pModel, keyOfIndex, this);
        // AI-generated (Claude Code). Start of AI-generated text.
        // Tracks dropped on a pin go into its playlist, as on the list.
        m_pPinModel->setUrlDropFunction([this](const QModelIndex& source,
                                                const QList<QUrl>& urls) {
            return m_pModel && m_pModel->dropAccept(source, urls, m_pPinDropSource.data());
        });
        // End of AI-generated text.
        m_pPinList->setModel(m_pPinModel);
        connect(m_pPinModel, &QAbstractItemModel::modelReset, this, &WDrillSidebar::updatePins);
        connect(m_pPinModel, &QAbstractItemModel::dataChanged, this, &WDrillSidebar::updatePins);
        connect(m_pPinList, &QListView::clicked, this, [this](const QModelIndex& index) {
            if (m_pKnob) {
                m_pKnob->syncToMouse(m_pPinModel->sourceIndex(index.row()));
            }
            openPin(index.row());
        });
        updatePins();
    }

    slotSectionsChanged();
    slotOpenSectionChanged();
    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    connectStateSave(); // when setStateConfig came first
    // End of AI-generated text.
}

// AI-generated (Claude Code). Start of AI-generated text.
void WDrillSidebar::connectSections(SidebarSections* pSections) {
    connect(pSections,
            &SidebarSections::sectionsChanged,
            this,
            &WDrillSidebar::slotSectionsChanged);
    connect(pSections,
            &SidebarSections::openSectionChanged,
            this,
            &WDrillSidebar::slotOpenSectionChanged);
    connect(pSections,
            &SidebarSections::selectionChanged,
            this,
            [this]() {
                WSidebarSection* pSection = activeSection();
                if (pSection) {
                    slotLevelChanged(pSection);
                }
            });
}

SidebarKnob* WDrillSidebar::makeKnob(SidebarSections* pSections) {
    auto* pKnob = new SidebarKnob(pSections, SidebarKnob::Clock(), this);
    // AI-generated (Claude Code): the Hot Cue Banks button ends the order.
    pKnob->setBottomButton(tr("Hot Cue Banks"));
    pKnob->setActivateHook([this](const QModelIndex& index) {
        activateSource(index);
    });
    connect(pKnob, &SidebarKnob::changed, this, [this, pKnob]() {
        if (pKnob != m_pKnob) {
            return;
        }
        moveListCursorToKnob();
        updateKnobHighlight();
    });
    return pKnob;
}

void WDrillSidebar::setCategoriesModel(SidebarModel* pModel) {
    VERIFY_OR_DEBUG_ASSERT(!m_pCategoriesModel && pModel && m_pLibrarySections) {
        return;
    }
    m_pCategoriesModel = pModel;
    // One section below the feature item, no header line, no sticks.
    m_pCategoriesSections = new SidebarSections(pModel, keyOfIndex, this);
    m_pCategoriesSections->setLibrary(tr("Categories"), QStringList(), QString());
    m_pCategoriesSections->setLibraryRootKey(QStringLiteral("categories"));
    m_pCategoriesSections->setLibraryHeaderShown(false);
    m_pCategoriesKnob = makeKnob(m_pCategoriesSections);
    m_pCategoriesKnob->setTopSelections(m_pPages ? m_pPages->labels() : QStringList());
    if (m_pPages && m_pPages->page() == SidebarPages::Page::Categories) {
        showPageSections(true);
    }
}

void WDrillSidebar::showPageSections(bool categories) {
    if (!m_pCategoriesSections || categories == m_onCategoriesPage) {
        return;
    }
    m_onCategoriesPage = categories;
    // The section widgets belong to one model: make them again.
    disconnect(m_pSections, nullptr, this, nullptr);
    for (auto* pGone : std::as_const(m_sectionWidgets)) {
        pGone->pHeader->hide();
        pGone->pHeader->deleteLater();
        delete pGone->pBody;
        delete pGone;
    }
    m_sectionWidgets.clear();
    m_pModel = categories ? m_pCategoriesModel : m_pLibraryModel;
    m_pSections = categories ? m_pCategoriesSections : m_pLibrarySections;
    m_pKnob = categories ? m_pCategoriesKnob : m_pLibraryKnob;
    connectSections(m_pSections);
    QVBoxLayout* pPageLayout = categories ? m_pCategoriesPageLayout : m_pLibraryPageLayout;
    m_pSectionsHost->setParent(pPageLayout->parentWidget());
    pPageLayout->addWidget(m_pSectionsHost, 1);
    m_pSectionsHost->setVisible(categories || !m_pJumpResults->isVisible());
    slotSectionsChanged();
    // The knob cursor stays on the page selection.
    m_pKnob->setCursorOnTopSelection(categories ? 1 : 0);
    updateKnobHighlight();
    // The track list shows what the page shows: the open item of the page,
    // or the categories editor at the Categories root.
    const SidebarBreadcrumb* pBreadcrumb = m_pSections->breadcrumb(0);
    if (categories && pBreadcrumb) {
        const QModelIndex open = pBreadcrumb->depth() > 0
                ? pBreadcrumb->levelParent()
                : pBreadcrumb->rootIndex();
        if (open.isValid()) {
            emit clicked(open);
        }
    } else if (!categories) {
        // The last selected list shows again (found by its path when the
        // feature made its rows again); without one, the Tracks item.
        QModelIndex selected = m_pSections->selectedIndex();
        // No list is selected in an open level (the saved list is gone, and
        // the place was restored behind the Categories page): the level
        // stays, and the track list shows its item, not the Tracks item.
        const int openSection = m_pSections->openSection();
        const SidebarBreadcrumb* pOpenLevel =
                openSection >= 0 ? m_pSections->breadcrumb(openSection) : nullptr;
        if (!selected.isValid() && pOpenLevel && pOpenLevel->depth() > 0) {
            const QModelIndex open = pOpenLevel->levelParent();
            if (open.isValid()) {
                emit clicked(open);
            }
            return;
        }
        if (!selected.isValid() && m_pModel) {
            for (int row = 0; row < m_pModel->rowCount(); ++row) {
                const QModelIndex top = m_pModel->index(row, 0);
                if (keyOfIndex(top) == kPrimaryFeatureKeys.first()) {
                    selected = top;
                    break;
                }
            }
        }
        if (selected.isValid()) {
            const QPersistentModelIndex item(selected);
            m_pSections->selectIndex(item);
            if (item.isValid()) {
                emit clicked(item);
            }
        }
    }
}
// End of AI-generated text.

void WDrillSidebar::setKnobColor(const QColor& color) {
    m_knobColor = color;
    for (auto* pSection : std::as_const(m_sectionWidgets)) {
        pSection->pList->viewport()->update();
    }
    m_pPinList->viewport()->update();
}

void WDrillSidebar::setSlideDurationMs(int durationMs) {
    m_slideDurationMs = std::max(0, durationMs);
}

// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
// Slice 7b: the saved place of the Library page.
void WDrillSidebar::setStateConfig(UserSettingsPointer pConfig) {
    m_pStateConfig = std::move(pConfig);
    if (!m_pStateSaveTimer) {
        m_pStateSaveTimer = new QTimer(this);
        m_pStateSaveTimer->setSingleShot(true);
        m_pStateSaveTimer->setInterval(kSidebarStateSaveDelayMs);
        connect(m_pStateSaveTimer, &QTimer::timeout, this, &WDrillSidebar::saveState);
    }
    connectStateSave();
}

void WDrillSidebar::connectStateSave() {
    // The Library page only: the Categories path is not saved.
    if (!m_pLibrarySections || !m_pStateSaveTimer) {
        return;
    }
    connect(m_pLibrarySections,
            &SidebarSections::selectionChanged,
            this,
            &WDrillSidebar::scheduleStateSave,
            Qt::UniqueConnection);
    connect(m_pLibrarySections,
            &SidebarSections::openSectionChanged,
            this,
            &WDrillSidebar::scheduleStateSave,
            Qt::UniqueConnection);
    connect(m_pLibrarySections,
            &SidebarSections::sectionsChanged,
            this,
            &WDrillSidebar::connectStateSave,
            Qt::UniqueConnection);
    // A level change (drill-in, BACK) of each section; a new stick section
    // is connected when sectionsChanged comes.
    for (int section = 0; section < m_pLibrarySections->count(); ++section) {
        if (SidebarBreadcrumb* pBreadcrumb = m_pLibrarySections->breadcrumb(section)) {
            connect(pBreadcrumb,
                    &SidebarBreadcrumb::changed,
                    this,
                    &WDrillSidebar::scheduleStateSave,
                    Qt::UniqueConnection);
        }
    }
}

void WDrillSidebar::scheduleStateSave() {
    if (m_restoringState || !m_pStateSaveTimer) {
        return;
    }
    m_pStateSaveTimer->start(); // restarts: kSidebarStateSaveDelayMs after the last move
}

void WDrillSidebar::saveState() {
    if (!m_pStateConfig || !m_pLibrarySections) {
        return;
    }
    // In memory; the file is written at exit.
    m_pStateConfig->setValue(kSidebarPathConfigKey,
            encodeSidebarState(m_pLibrarySections->state()));
}

void WDrillSidebar::restoreSavedState() {
    if (m_stateRestored || !m_pStateConfig || !m_pLibrarySections) {
        return;
    }
    m_stateRestored = true;
    const SidebarState state =
            decodeSidebarState(m_pStateConfig->getValueString(kSidebarPathConfigKey));
    m_restoringState = true;
    // Computer: its root opens, no folder is read at start.
    const QPersistentModelIndex restored(
            m_pLibrarySections->restoreState(state, {kComputerKey}));
    m_restoringState = false;
    // The restore does not overwrite the saved place (also not a start
    // selection that came before it).
    if (m_pStateSaveTimer) {
        m_pStateSaveTimer->stop();
    }
    if (m_onCategoriesPage) {
        // The Library place is restored behind the Categories page; its
        // tracks show when the DJ goes to the Library page.
        return;
    }
    WSidebarSection* pSection = activeSection();
    if (pSection) {
        slotLevelChanged(pSection);
    }
    if (restored.isValid()) {
        emit clicked(restored);
        return;
    }
    // AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
    // The saved list is gone: the track list shows the open level (as the
    // switch from the Categories page does), not the start selection. The
    // Computer level is not clicked: no folder is read at start.
    const SidebarBreadcrumb* pLevel = m_pLibrarySections->breadcrumb(0);
    if (m_pLibrarySections->openSection() == 0 && pLevel && pLevel->depth() > 0 &&
            m_pLibrarySections->selectedRow() < 0) {
        const QModelIndex open = pLevel->levelParent();
        if (open.isValid() && keyOfIndex(open) != kComputerKey) {
            emit clicked(open);
        }
    }
    // End of AI-generated text.
}
// End of AI-generated text.

void WDrillSidebar::installListEventFilter(QObject* pFilter) {
    m_listEventFilters.append(QPointer<QObject>(pFilter));
    for (auto* pSection : std::as_const(m_sectionWidgets)) {
        pSection->pList->installEventFilter(pFilter);
    }
}

WSidebarSection* WDrillSidebar::sectionOfKey(const QString& key) const {
    for (auto* pSection : m_sectionWidgets) {
        if (pSection->key == key) {
            return pSection;
        }
    }
    return nullptr;
}

int WDrillSidebar::indexOfSection(const WSidebarSection* pSection) const {
    return static_cast<int>(m_sectionWidgets.indexOf(const_cast<WSidebarSection*>(pSection)));
}

WSidebarSection* WDrillSidebar::activeSection() const {
    if (m_sectionWidgets.isEmpty()) {
        return nullptr;
    }
    const int open = m_pSections ? m_pSections->openSection() : -1;
    if (open >= 0 && open < m_sectionWidgets.size()) {
        return m_sectionWidgets[open];
    }
    return m_sectionWidgets.first();
}

QListView* WDrillSidebar::listView() const {
    WSidebarSection* pSection = activeSection();
    return pSection ? pSection->pList : nullptr;
}

const SidebarBreadcrumb* WDrillSidebar::breadcrumb() const {
    WSidebarSection* pSection = activeSection();
    return pSection ? pSection->pBreadcrumb : nullptr;
}

void WDrillSidebar::slotSectionsChanged() {
    if (!m_pSections) {
        return;
    }
    // Keep the widgets of sections that are still there (same key and
    // breadcrumb); make new ones; delete the others.
    QList<WSidebarSection*> sections;
    for (int i = 0; i < m_pSections->count(); ++i) {
        const QString key = m_pSections->isLibrary(i) ? kLibrarySectionKey : m_pSections->key(i);
        SidebarBreadcrumb* pBreadcrumb = m_pSections->breadcrumb(i);
        WSidebarSection* pSection = sectionOfKey(key);
        if (pSection && pSection->pBreadcrumb != pBreadcrumb) {
            pSection = nullptr;
        }
        if (pSection) {
            m_sectionWidgets.removeOne(pSection);
        } else {
            pSection = new WSidebarSection;
            pSection->key = key;
            pSection->isLibrary = m_pSections->isLibrary(i);
            pSection->pBreadcrumb = pBreadcrumb;
            pSection->pHeader = new QToolButton(this);
            pSection->pHeader->setObjectName(QStringLiteral("SidebarSectionHeader"));
            pSection->pHeader->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            pSection->pHeader->setToolButtonStyle(Qt::ToolButtonTextOnly);
            pSection->pHeader->setFocusPolicy(Qt::NoFocus);
            pSection->pHeader->setCursor(Qt::PointingHandCursor);
            // AI-generated (Claude Code). Start of AI-generated text.
            // A right-click on a stick header gives the feature the stick
            // item, as the tree sidebar does: the feature shows its menu
            // (Update from stick). The Library header has none.
            pSection->pHeader->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(pSection->pHeader,
                    &QToolButton::customContextMenuRequested,
                    this,
                    [this, pSection](const QPoint& pos) {
                        if (pSection->isLibrary || !m_pSections) {
                            return;
                        }
                        const QModelIndex root =
                                m_pSections->rootIndex(indexOfSection(pSection));
                        if (root.isValid()) {
                            emit rightClicked(pSection->pHeader->mapToGlobal(pos), root);
                        }
                    });
            // End of AI-generated text.
            pSection->pBody = new QWidget(this);
            pSection->pBody->setObjectName(QStringLiteral("SidebarSectionBody"));
            pSection->pBody->setMinimumHeight(0);
            auto* pBodyLayout = new QVBoxLayout(pSection->pBody);
            pBodyLayout->setContentsMargins(0, 0, 0, 0);
            pBodyLayout->setSpacing(0);
            pSection->pBar = new QWidget(pSection->pBody);
            pSection->pBar->setObjectName(QStringLiteral("SidebarBreadcrumb"));
            // AI-generated (Claude Code). Start of AI-generated text.
            // Preferred: the row grows to the lines that its width needs.
            pSection->pBar->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            // End of AI-generated text.
            pSection->pBarLayout = new BreadcrumbFlowLayout(pSection->pBar);
            pSection->pBarLayout->setContentsMargins(0, 0, 0, 0);
            pSection->pBarLayout->setSpacing(2);
            pSection->pList = new WDrillSidebarListView(this, pSection, pSection->pBody);
            for (const auto& pFilter : std::as_const(m_listEventFilters)) {
                if (pFilter) {
                    pSection->pList->installEventFilter(pFilter);
                }
            }
            pSection->pLevel = new SidebarLevelModel(m_pModel, pSection->pList);
            // AI-generated (Claude Code). Start of AI-generated text.
            // Playlists and folders drag (several at once) and go into a
            // folder with the rules of the tree.
            pSection->pLevel->setNodeDragFunctions(
                    [this](const QModelIndex& source) {
                        return m_pModel ? m_pModel->dragIdOf(source) : QString();
                    },
                    [this](const QModelIndex& target, const QString& dragId, bool commit) {
                        if (!m_pModel) {
                            return false;
                        }
                        return commit ? m_pModel->dropAcceptNode(target, dragId)
                                      : m_pModel->dragMoveAcceptNode(target, dragId);
                    });
            if (!pSection->isLibrary) {
                // A stick header takes playlists dropped on it (export).
                pSection->pHeader->setAcceptDrops(true);
                pSection->pHeader->installEventFilter(this);
            }
            // End of AI-generated text.
            pSection->pList->setModel(pSection->pLevel);
            pSection->pList->setItemDelegate(
                    new WDrillSidebarItemDelegate(this, pSection->pList));
            pSection->pReading = new QLabel(tr("Reading the stick..."), pSection->pBody);
            pSection->pReading->setObjectName(QStringLiteral("SidebarSectionReading"));
            pSection->pReading->setAlignment(Qt::AlignLeft | Qt::AlignTop);
            pSection->pReading->setEnabled(false);
            pSection->pReading->hide();
            pBodyLayout->addWidget(pSection->pBar);
            pBodyLayout->addWidget(pSection->pReading);
            pBodyLayout->addWidget(pSection->pList, 1);
            pSection->pBody->setMaximumHeight(0);
            pSection->pBody->hide();

            connect(pSection->pHeader, &QToolButton::clicked, this, [this, pSection]() {
                // A mouse click hides the knob highlight; the next turn
                // starts from the clicked item.
                if (m_pKnob) {
                    m_pKnob->syncToMouse(pSection->isLibrary
                                    ? QModelIndex()
                                    : pSection->pBreadcrumb->rootIndex());
                }
                activateHeader(pSection);
            });
            connect(pSection->pList,
                    &QListView::clicked,
                    this,
                    [this, pSection](const QModelIndex& index) {
                        if (m_pKnob) {
                            m_pKnob->syncToMouse(sourceIndexAtRow(pSection, index.row()));
                        }
                        activateRow(pSection, index.row());
                    });
            connect(pBreadcrumb, &SidebarBreadcrumb::changed, pSection->pBody, [this, pSection]() {
                slotLevelChanged(pSection);
            });
            connect(pSection->pLevel,
                    &SidebarLevelModel::levelLost,
                    pSection->pBody,
                    [this, pSection]() {
                        slotLevelChanged(pSection);
                    });
            // The rows of a stick arrive after it is read.
            connect(pSection->pLevel,
                    &QAbstractItemModel::rowsInserted,
                    pSection->pBody,
                    [this, pSection]() {
                        updateReadingLine(pSection);
                        updateKnobHighlight();
                    });
            connect(pSection->pLevel,
                    &QAbstractItemModel::rowsRemoved,
                    pSection->pBody,
                    [this, pSection]() {
                        updateReadingLine(pSection);
                        updateKnobHighlight();
                    });
            connect(m_pModel,
                    &QAbstractItemModel::dataChanged,
                    pSection->pBody,
                    [this, pSection]() {
                        updateReadingLine(pSection);
                    });
            slotLevelChanged(pSection);
        }
        pSection->pHeader->setText(m_pSections->label(i));
        // AI-generated (Claude Code). Start of AI-generated text.
        // The Categories page has no header line.
        pSection->pHeader->setVisible(
                !pSection->isLibrary || m_pSections->libraryHeaderShown());
        // End of AI-generated text.
        pSection->pHeader->setToolTip(m_pSections->isLibrary(i)
                        ? QString()
                        : m_pSections->key(i));
        sections.append(pSection);
    }
    // Sections that are gone.
    for (auto* pGone : std::as_const(m_sectionWidgets)) {
        // The body goes at once: its lambdas know the section.
        pGone->pHeader->hide();
        pGone->pHeader->deleteLater();
        delete pGone->pBody;
        delete pGone;
    }
    m_sectionWidgets = sections;
    // The layout in section order.
    while (QLayoutItem* pItem = m_pLayout->takeAt(0)) {
        delete pItem;
    }
    for (auto* pSection : std::as_const(m_sectionWidgets)) {
        m_pLayout->addWidget(pSection->pHeader);
        m_pLayout->addWidget(pSection->pBody, 1);
    }
    m_pLayout->addStretch(0);
    slotOpenSectionChanged();
}

void WDrillSidebar::slotOpenSectionChanged() {
    WSidebarSection* pActive = activeSection();
    if (!pActive) {
        return;
    }
    const int open = m_pSections->openSection();
    for (int i = 0; i < m_sectionWidgets.size(); ++i) {
        QToolButton* pHeader = m_sectionWidgets[i]->pHeader;
        const bool isOpen = i == open;
        if (pHeader->property("open").toBool() != isOpen) {
            pHeader->setProperty("open", isOpen);
            pHeader->style()->unpolish(pHeader);
            pHeader->style()->polish(pHeader);
        }
    }
    // The list of the section that closes hides: the focus goes to the new
    // list, so that the knob and the keys stay in the sidebar (also in the
    // overview).
    const bool hadFocus = hasFocusInside();
    setFocusProxy(pActive->pList);
    slideSections();
    if (hadFocus) {
        keepFocusIn(pActive);
    }
    updateKnobHighlight();
}

bool WDrillSidebar::hasFocusInside() const {
    // The focus child of the window: it stays set when the window is not
    // the active window.
    const QWidget* pFocus = window()->focusWidget();
    return pFocus && (pFocus == this || isAncestorOf(pFocus));
}

void WDrillSidebar::keepFocusIn(WSidebarSection* pSection) {
    if (pSection && pSection->pList->isVisible() && window()->focusWidget() != pSection->pList) {
        pSection->pList->setFocus(Qt::OtherFocusReason);
    }
}

void WDrillSidebar::slideSections() {
    WSidebarSection* pActive = activeSection();
    if (!pActive) {
        return;
    }
    if (m_pSlide) {
        m_pSlide->stop();
        m_pSlide->deleteLater();
        m_pSlide = nullptr;
    }
    int headersHeight = 0;
    for (auto* pSection : std::as_const(m_sectionWidgets)) {
        if (!pSection->pHeader->isHidden()) {
            headersHeight += pSection->pHeader->sizeHint().height();
        }
    }
    const int available = std::max(0, m_pSectionsHost->height() - headersHeight);
    const bool animate = m_slideDurationMs > 0 && m_pSectionsHost->isVisible() && available > 0;
    if (!animate) {
        for (auto* pSection : std::as_const(m_sectionWidgets)) {
            const bool isActive = pSection == pActive;
            pSection->pBody->setMaximumHeight(isActive ? QWIDGETSIZE_MAX : 0);
            pSection->pBody->setVisible(isActive);
        }
        return;
    }
    m_pSlide = new QParallelAnimationGroup(this);
    for (auto* pSection : std::as_const(m_sectionWidgets)) {
        QWidget* pBody = pSection->pBody;
        const bool isActive = pSection == pActive;
        const int from = pBody->isVisible() ? pBody->height() : 0;
        const int to = isActive ? available : 0;
        if (from == to && pBody->isVisible() == isActive) {
            continue;
        }
        pBody->setMaximumHeight(from);
        pBody->setVisible(true);
        auto* pAnimation = new QPropertyAnimation(pBody, "maximumHeight", m_pSlide);
        pAnimation->setDuration(m_slideDurationMs);
        pAnimation->setEasingCurve(QEasingCurve::OutCubic);
        pAnimation->setStartValue(from);
        pAnimation->setEndValue(to);
        m_pSlide->addAnimation(pAnimation);
    }
    connect(m_pSlide, &QAbstractAnimation::finished, this, [this]() {
        // At the end the open body follows resizes; the others hide.
        WSidebarSection* pOpen = activeSection();
        const bool hadFocus = hasFocusInside();
        for (auto* pSection : std::as_const(m_sectionWidgets)) {
            const bool isActive = pSection == pOpen;
            pSection->pBody->setMaximumHeight(isActive ? QWIDGETSIZE_MAX : 0);
            pSection->pBody->setVisible(isActive);
        }
        if (hadFocus) {
            keepFocusIn(pOpen);
        }
    });
    m_pSlide->start();
}

QModelIndex WDrillSidebar::sourceIndexAtRow(const WSidebarSection* pSection, int row) const {
    if (!pSection || !pSection->pLevel || row < 0) {
        return QModelIndex();
    }
    return pSection->pLevel->sourceIndex(row);
}

QModelIndex WDrillSidebar::cursorSourceIndex(const WSidebarSection* pSection) const {
    if (!pSection) {
        return QModelIndex();
    }
    return sourceIndexAtRow(pSection, pSection->pList->currentIndex().row());
}

void WDrillSidebar::activateHeader(WSidebarSection* pSection) {
    if (!m_pSections || !pSection) {
        return;
    }
    const int section = indexOfSection(pSection);
    if (!pSection->isLibrary) {
        // The feature reads the stick (the first time) and shows its view.
        const QModelIndex root = m_pSections->rootIndex(section);
        if (root.isValid()) {
            emit clicked(root);
        }
    }
    m_pSections->activateHeader(section);
    pSection->pList->setFocus(Qt::MouseFocusReason);
}

// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
void WDrillSidebar::selectForMenu(const QModelIndex& source) {
    if (!m_pModel || !m_pSections || !source.isValid()) {
        return;
    }
    if (m_pModel->hasChildren(source)) {
        // A folder shows its content (the tracks of all its lists, as in the
        // tree sidebar). It does not open and does not become the selected
        // item, so the saved place does not change.
        emit clicked(source);
        return;
    }
    const QPersistentModelIndex list(source);
    // The feature shows the tracks of the list, as after a left click.
    emit clicked(list);
    if (list.isValid()) {
        m_pSections->selectIndex(list);
    }
}
// End of AI-generated text.

void WDrillSidebar::activateRow(WSidebarSection* pSection, int row) {
    if (!m_pModel || !pSection || row < 0 || row >= pSection->pLevel->rowCount()) {
        return;
    }
    const int section = indexOfSection(pSection);
    if (pSection->pLevel->isMoreRow(row)) {
        m_pSections->open(section);
        if (pSection->pBreadcrumb->pushMore() && m_pKnob) {
            // AI-generated (Claude Code): the next knob press acts on the
            // opened level, not on the item that was clicked.
            m_pKnob->syncToOpenedLevel(section);
        }
        return;
    }
    const QPersistentModelIndex source(pSection->pLevel->sourceIndex(row));
    // The feature shows the tracks of the item, as in the tree.
    emit clicked(source);
    if (!source.isValid()) {
        return;
    }
    if (!m_pModel->hasChildren(source)) {
        // A leaf stays in its level; it is the selected item.
        m_pSections->selectIndex(source);
        return;
    }
    if (m_pModel->rowCount(source) == 0) {
        // Lazy children (for example Computer) load when the item opens.
        emit expanded(source);
    }
    if (source.isValid()) {
        m_pSections->open(section);
        if (pSection->pBreadcrumb->push(source) && m_pKnob) {
            // AI-generated (Claude Code): the clicked item is not in the
            // opened level; without this the cursor fell back to the first
            // item of the order (the Library page selection), and a knob
            // press opened the Library page.
            m_pKnob->syncToOpenedLevel(section);
        }
    }
}

void WDrillSidebar::moveCursor(int steps) {
    if (steps == 0 || !m_pKnob) {
        return;
    }
    m_pKnob->move(steps);
}

void WDrillSidebar::activateCursor() {
    if (!m_pKnob || !m_pModel) {
        return;
    }
    const SidebarKnobItem pressed = m_pKnob->press();
    // AI-generated (Claude Code): the Hot Cue Banks button. The focus stays
    // in the sidebar; Library shows the Hot Cue Banks view.
    if (pressed.kind == SidebarKnobItem::Kind::BottomButton) {
        triggerHotCueBanks();
        return;
    }
    if (pressed.kind == SidebarKnobItem::Kind::TopSelection) {
        if (m_pPages) {
            m_pPages->activate(pressed.row);
        }
        return;
    }
    if (pressed.kind == SidebarKnobItem::Kind::Pin) {
        if (m_pPinModel && !m_pPinModel->isMissing(pressed.row)) {
            const QModelIndex source = m_pPinModel->sourceIndex(pressed.row);
            openPin(pressed.row);
            if (source.isValid() && !m_pModel->hasChildren(source)) {
                emit setLibraryFocus(FocusWidget::TracksTable);
            }
        }
        return;
    }
    if (pressed.kind == SidebarKnobItem::Kind::Row && pressed.source.isValid() &&
            !m_pModel->hasChildren(pressed.source) &&
            // AI-generated (Claude Code): a press on a tick item (a By Tag
            // (Classic) tag) only ticks it, and Match / Clear act in place;
            // the cursor stays in the list.
            !(m_pModel->flags(pressed.source) & Qt::ItemIsUserCheckable) &&
            !pressed.source.data(TreeItemModel::kStaysInSidebarRole).toBool()) {
        // A list: its tracks get the focus, as a double click does.
        emit setLibraryFocus(FocusWidget::TracksTable);
    }
}

void WDrillSidebar::activateListRow(WSidebarSection* pSection) {
    if (!pSection) {
        return;
    }
    const QModelIndex current = pSection->pList->currentIndex();
    if (!current.isValid()) {
        return;
    }
    // AI-generated (Claude Code): a tick item (a By Tag (Classic) tag) and
    // Match / Clear are not lists: the focus stays in the sidebar.
    const bool leaf = !current.data(SidebarLevelModel::HasChildrenRole).toBool() &&
            !(current.flags() & Qt::ItemIsUserCheckable) &&
            !current.data(TreeItemModel::kStaysInSidebarRole).toBool();
    if (m_pKnob) {
        m_pKnob->syncToMouse(sourceIndexAtRow(pSection, current.row()));
    }
    activateRow(pSection, current.row());
    if (leaf) {
        emit setLibraryFocus(FocusWidget::TracksTable);
    }
}

void WDrillSidebar::activateSource(const QModelIndex& source) {
    if (!m_pModel || !m_pSections || !source.isValid()) {
        return;
    }
    // The feature shows the tracks of the item, as a click does.
    emit clicked(source);
    for (int i = 0; i < m_pSections->count(); ++i) {
        if (m_pSections->rootIndex(i) == source) {
            // A stick header: the knob opens the section.
            return;
        }
    }
    if (!m_pModel->hasChildren(source)) {
        // A leaf stays in its level; it is the selected item.
        m_pSections->selectIndex(source);
        return;
    }
    if (m_pModel->rowCount(source) == 0) {
        // Lazy children (for example Computer) load when the item opens.
        emit expanded(source);
    }
}

bool WDrillSidebar::goBack() {
    // AI-generated (Claude Code). Start of AI-generated text.
    if (!m_pKnob) {
        return false;
    }
    const SidebarBreadcrumb* pBreadcrumb =
            m_onCategoriesPage && m_pSections ? m_pSections->breadcrumb(0) : nullptr;
    const int depthBefore = pBreadcrumb ? pBreadcrumb->depth() : 0;
    if (!m_pKnob->back()) {
        return false;
    }
    // Up to the Categories root: the categories editor shows again, as the
    // breadcrumb link "Categories" does.
    if (pBreadcrumb && depthBefore > 0 && pBreadcrumb->depth() == 0 &&
            pBreadcrumb->rootIndex().isValid()) {
        emit clicked(pBreadcrumb->rootIndex());
    }
    return true;
    // End of AI-generated text.
}

void WDrillSidebar::enterFromTracks() {
    if (m_pKnob) {
        m_pKnob->enterFromTracks();
    }
}

void WDrillSidebar::moveListCursorToKnob() {
    if (!m_pKnob) {
        return;
    }
    const SidebarKnobItem cursor = m_pKnob->cursor();
    if (cursor.section < 0 || cursor.section >= m_sectionWidgets.size()) {
        return;
    }
    WSidebarSection* pSection = m_sectionWidgets[cursor.section];
    int row = -1;
    if (cursor.kind == SidebarKnobItem::Kind::Row) {
        row = pSection->pLevel->rowOfSource(cursor.source);
    } else if (cursor.kind == SidebarKnobItem::Kind::MoreRow) {
        row = pSection->pLevel->rowCount() - 1;
    }
    if (row >= 0 && pSection->pList->currentIndex().row() != row) {
        // Keyboard keys go on from the knob cursor; the mouse selection
        // stays.
        pSection->pList->selectionModel()->setCurrentIndex(
                pSection->pLevel->index(row, 0), QItemSelectionModel::NoUpdate);
    }
}

void WDrillSidebar::updateKnobHighlight() {
    if (!m_pKnob) {
        return;
    }
    const SidebarKnobItem item = m_pKnob->highlighted();
    for (int i = 0; i < m_sectionWidgets.size(); ++i) {
        WSidebarSection* pSection = m_sectionWidgets[i];
        int row = -1;
        if (item.section == i) {
            if (item.kind == SidebarKnobItem::Kind::Row) {
                row = pSection->pLevel->rowOfSource(item.source);
            } else if (item.kind == SidebarKnobItem::Kind::MoreRow) {
                const int last = pSection->pLevel->rowCount() - 1;
                row = pSection->pLevel->isMoreRow(last) ? last : -1;
            }
        }
        pSection->pLevel->setKnobRow(row);
        if (row >= 0) {
            pSection->pList->scrollTo(pSection->pLevel->index(row, 0));
        }
        const bool knobHeader =
                item.kind == SidebarKnobItem::Kind::SectionHeader && item.section == i;
        QToolButton* pHeader = pSection->pHeader;
        if (pHeader->property("knob").toBool() != knobHeader) {
            pHeader->setProperty("knob", knobHeader);
            pHeader->style()->unpolish(pHeader);
            pHeader->style()->polish(pHeader);
        }
    }
    // The top selections and the pins.
    const QList<QAbstractButton*> pageButtons = m_pPageButtons->buttons();
    for (QAbstractButton* pButton : pageButtons) {
        setStyleProperty(pButton,
                "knob",
                item.kind == SidebarKnobItem::Kind::TopSelection &&
                        item.row == m_pPageButtons->id(pButton));
    }
    // AI-generated (Claude Code): the Hot Cue Banks button.
    if (m_pHotCueBanksButton) {
        setStyleProperty(m_pHotCueBanksButton,
                "knob",
                item.kind == SidebarKnobItem::Kind::BottomButton);
    }
    m_pPinList->viewport()->update();
    m_pKnobTimer->stop();
    const int msUntilHide = m_pKnob->msUntilHide();
    if (msUntilHide > 0) {
        m_pKnobTimer->start(msUntilHide);
    }
}

// AI-generated (Claude Code). Start of AI-generated text.
void WDrillSidebar::triggerHotCueBanks() {
    // The control of the skin button; Library::showHotCueBanks reacts on a
    // value above 0. A push: 1, then 0.
    if (!m_pShowHotCueBanks) {
        m_pShowHotCueBanks = new ControlProxy(QStringLiteral("[Library]"),
                QStringLiteral("show_hot_cue_banks"),
                this,
                ControlFlag::AllowMissingOrInvalid);
    }
    if (!m_pShowHotCueBanks->valid()) {
        // Not made yet: try again at the next press.
        delete m_pShowHotCueBanks;
        m_pShowHotCueBanks = nullptr;
        return;
    }
    m_pShowHotCueBanks->set(1.0);
    m_pShowHotCueBanks->set(0.0);
}
// End of AI-generated text.

void WDrillSidebar::renameCursorItem() {
    const QModelIndex source = cursorSourceIndex(activeSection());
    if (source.isValid()) {
        emit renameItem(source);
    }
}

bool WDrillSidebar::isLeafAtCursor() const {
    WSidebarSection* pSection = activeSection();
    if (!pSection) {
        return false;
    }
    const QModelIndex current = pSection->pList->currentIndex();
    return current.isValid() &&
            !current.data(SidebarLevelModel::HasChildrenRole).toBool();
}

void WDrillSidebar::selectIndex(const QModelIndex& index, bool scrollToIndex) {
    Q_UNUSED(scrollToIndex);
    if (!index.isValid() || !m_pSections) {
        return;
    }
    // A feature selects an item from code (a new playlist, the start): the
    // section and the level that show it open, and the item is selected.
    // AI-generated (Claude Code). Start of AI-generated text.
    // An item of the Library model goes to the Library page also while the
    // Categories page shows.
    if (m_pLibrarySections && index.model() == m_pLibraryModel) {
        m_pLibrarySections->selectIndex(index);
        return;
    }
    // End of AI-generated text.
    m_pSections->selectIndex(index);
}

void WDrillSidebar::slotSetFont(const QFont& font) {
    setFont(font);
    for (auto* pSection : std::as_const(m_sectionWidgets)) {
        pSection->pList->setFont(font);
    }
}

void WDrillSidebar::slotLevelChanged(WSidebarSection* pSection) {
    if (!pSection || !pSection->pLevel || !pSection->pBreadcrumb) {
        return;
    }
    pSection->pLevel->showLevel(*pSection->pBreadcrumb);
    const bool isOpen = m_pSections &&
            m_pSections->openSection() == indexOfSection(pSection);
    const int selectedRow = isOpen ? m_pSections->selectedRow() : -1;
    if (selectedRow >= 0) {
        // The selected item stays selected, also after the feature rebuilt
        // its tree.
        const QModelIndex index = pSection->pLevel->index(selectedRow, 0);
        pSection->pList->setCurrentIndex(index);
        pSection->pList->scrollTo(index);
    } else if (pSection->pLevel->rowCount() > 0 &&
            !pSection->pList->currentIndex().isValid()) {
        pSection->pList->selectionModel()->setCurrentIndex(
                pSection->pLevel->index(0, 0), QItemSelectionModel::NoUpdate);
    }
    updateReadingLine(pSection);
    rebuildBreadcrumbBar(pSection);
    updateKnobHighlight();
}

void WDrillSidebar::updateReadingLine(WSidebarSection* pSection) {
    // A stick with no lists at its root: it is not read yet, or it has none.
    const bool empty = !pSection->isLibrary && pSection->pLevel->rowCount() == 0 &&
            pSection->pBreadcrumb->depth() == 0;
    if (empty) {
        const QStringList data = pSection->pBreadcrumb->rootIndex()
                                         .data(SidebarModel::DataRole)
                                         .toStringList();
        const bool notRead = data.size() > 1 && data[1] == kStickNotReadMarker;
        pSection->pReading->setText(notRead
                        ? tr("Reading the stick...")
                        : tr("The stick has no playlists."));
    }
    pSection->pReading->setVisible(empty);
    pSection->pList->setVisible(!empty);
}

void WDrillSidebar::rebuildBreadcrumbBar(WSidebarSection* pSection) {
    QLayout* pLayout = pSection->pBarLayout;
    while (QLayoutItem* pItem = pLayout->takeAt(0)) {
        if (pItem->widget()) {
            pItem->widget()->deleteLater();
        }
        delete pItem;
    }
    SidebarBreadcrumb* pBreadcrumb = pSection->pBreadcrumb;
    const QStringList labels = pBreadcrumb->labels();
    // The header is step 0; the row shows the steps below it.
    // AI-generated (Claude Code). Start of AI-generated text.
    // The Categories page (no header line) always shows its breadcrumb.
    const bool headerless = pSection->isLibrary && m_pSections &&
            !m_pSections->libraryHeaderShown();
    pSection->pBar->setVisible(labels.size() > 1 || headerless);
    // End of AI-generated text.
    for (int step = 0; step < labels.size(); ++step) {
        if (step > 0) {
            auto* pSeparator = new QLabel(QStringLiteral(">"), pSection->pBar);
            pSeparator->setObjectName(QStringLiteral("SidebarBreadcrumbSeparator"));
            pLayout->addWidget(pSeparator);
        }
        if (step + 1 < labels.size()) {
            auto* pLink = new QToolButton(pSection->pBar);
            pLink->setObjectName(QStringLiteral("SidebarBreadcrumbLink"));
            pLink->setText(labels[step]);
            pLink->setAutoRaise(true);
            pLink->setCursor(Qt::PointingHandCursor);
            pLink->setFocusPolicy(Qt::NoFocus);
            connect(pLink,
                    &QToolButton::clicked,
                    pSection->pBar,
                    [this, pBreadcrumb, step, headerless]() {
                        pBreadcrumb->popTo(step);
                        // AI-generated (Claude Code). Start of AI-generated text.
                        // "Categories": the categories editor shows again.
                        if (headerless && step == 0 && pBreadcrumb->rootIndex().isValid()) {
                            emit clicked(pBreadcrumb->rootIndex());
                        }
                        // End of AI-generated text.
                    });
            pLayout->addWidget(pLink);
        } else {
            auto* pCurrent = new QLabel(labels[step], pSection->pBar);
            pCurrent->setObjectName(QStringLiteral("SidebarBreadcrumbCurrent"));
            pLayout->addWidget(pCurrent);
        }
    }
}

bool WDrillSidebar::event(QEvent* pEvent) {
    if (pEvent->type() == QEvent::ToolTip) {
        updateTooltip();
    }
    return QWidget::event(pEvent);
}

// End of AI-generated text.
