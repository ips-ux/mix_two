// AI-generated (Claude Code). Start of AI-generated text.
#include "widget/wdrillsidebar.h"

#include <QContextMenuEvent>
#include <QDragMoveEvent>
#include <QApplication>
#include <QDropEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListView>
#include <QMimeData>
#include <QToolButton>
#include <QVBoxLayout>

#include "library/sidebar/sidebarbreadcrumb.h"
#include "library/sidebar/sidebarlevelmodel.h"
#include "library/sidebarmodel.h"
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

} // namespace

// The list of the open level. It turns keys, the context menu and drops into
// calls of the sidebar.
class WDrillSidebarListView : public QListView {
  public:
    explicit WDrillSidebarListView(WDrillSidebar* pSidebar)
            : QListView(pSidebar),
              m_pSidebar(pSidebar) {
        setObjectName(QStringLiteral("SidebarLevelList"));
        setSelectionMode(QAbstractItemView::SingleSelection);
        setEditTriggers(QAbstractItemView::NoEditTriggers);
        setUniformItemSizes(true);
        setAcceptDrops(true);
        setDragDropMode(QAbstractItemView::DropOnly);
        setDropIndicatorShown(true);
    }

  protected:
    void keyPressEvent(QKeyEvent* pEvent) override {
        const QModelIndex source = m_pSidebar->cursorSourceIndex();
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
            m_pSidebar->activateCursor();
            return;
        case Qt::Key_Right:
            if (m_pSidebar->isLeafAtCursor()) {
                emit m_pSidebar->setLibraryFocus(FocusWidget::TracksTable);
            } else {
                m_pSidebar->activateCursor();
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
            const QModelIndex moved = m_pSidebar->cursorSourceIndex();
            if (moved.isValid()) {
                selectionModel()->select(currentIndex(), QItemSelectionModel::ClearAndSelect);
                emit m_pSidebar->pressed(moved);
            }
            return;
        }
        default:
            QListView::keyPressEvent(pEvent);
        }
    }

    void contextMenuEvent(QContextMenuEvent* pEvent) override {
        const QModelIndex source = m_pSidebar->sourceIndexAtRow(indexAt(pEvent->pos()).row());
        if (!source.isValid()) {
            return;
        }
        selectionModel()->setCurrentIndex(indexAt(pEvent->pos()), QItemSelectionModel::NoUpdate);
        pEvent->accept();
        emit m_pSidebar->rightClicked(pEvent->globalPos(), source);
    }

    void dragEnterEvent(QDragEnterEvent* pEvent) override {
        if (pEvent->mimeData()->hasUrls()) {
            pEvent->acceptProposedAction();
        } else {
            pEvent->ignore();
        }
    }

    void dragMoveEvent(QDragMoveEvent* pEvent) override {
        const QModelIndex source = sourceAt(pEvent->position().toPoint());
        if (m_pSidebar->m_pModel && source.isValid() &&
                m_pSidebar->m_pModel->dragMoveAccept(source, pEvent->mimeData()->urls())) {
            pEvent->acceptProposedAction();
        } else {
            pEvent->ignore();
        }
    }

    void dropEvent(QDropEvent* pEvent) override {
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
        return m_pSidebar->sourceIndexAtRow(indexAt(pos).row());
    }

    WDrillSidebar* m_pSidebar;
};

WDrillSidebar::WDrillSidebar(QWidget* pParent)
        : QWidget(pParent),
          WBaseWidget(this),
          m_pBreadcrumbBar(new QWidget(this)),
          m_pBreadcrumbLayout(new QHBoxLayout(m_pBreadcrumbBar)),
          m_pListView(new WDrillSidebarListView(this)) {
    setObjectName(QStringLiteral("DrillSidebar"));
    m_pBreadcrumbBar->setObjectName(QStringLiteral("SidebarBreadcrumb"));
    m_pBreadcrumbBar->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_pBreadcrumbLayout->setContentsMargins(0, 0, 0, 0);
    m_pBreadcrumbLayout->setSpacing(2);

    auto* pLayout = new QVBoxLayout(this);
    pLayout->setContentsMargins(0, 0, 0, 0);
    pLayout->setSpacing(0);
    pLayout->addWidget(m_pBreadcrumbBar);
    pLayout->addWidget(m_pListView, 1);
    setFocusProxy(m_pListView);

    connect(m_pListView,
            &QListView::clicked,
            this,
            [this](const QModelIndex& index) {
                activateRow(index.row());
            });
}

WDrillSidebar::~WDrillSidebar() = default;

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
        const QString data = index.data(SidebarModel::DataRole).toString();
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
    m_pBreadcrumb = new SidebarBreadcrumb(pModel, tr("Library"), keyOfIndex, this);
    m_pBreadcrumb->setFirstLevel(kPrimaryFeatureKeys, tr("More"));
    m_pLevel = new SidebarLevelModel(pModel, this);
    m_pListView->setModel(m_pLevel);
    connect(m_pBreadcrumb,
            &SidebarBreadcrumb::changed,
            this,
            &WDrillSidebar::slotLevelChanged);
    connect(m_pLevel,
            &SidebarLevelModel::levelLost,
            this,
            &WDrillSidebar::slotLevelChanged);
    slotLevelChanged();
}

QModelIndex WDrillSidebar::sourceIndexAtRow(int row) const {
    if (!m_pLevel || row < 0) {
        return QModelIndex();
    }
    return m_pLevel->sourceIndex(row);
}

QModelIndex WDrillSidebar::cursorSourceIndex() const {
    return sourceIndexAtRow(m_pListView->currentIndex().row());
}

void WDrillSidebar::activateRow(int row) {
    if (!m_pModel || !m_pLevel || row < 0 || row >= m_pLevel->rowCount()) {
        return;
    }
    if (m_pLevel->isMoreRow(row)) {
        m_pBreadcrumb->pushMore();
        return;
    }
    const QPersistentModelIndex source(m_pLevel->sourceIndex(row));
    // The feature shows the tracks of the item, as in the tree.
    emit clicked(source);
    if (!source.isValid() || !m_pModel->hasChildren(source)) {
        return;
    }
    if (m_pModel->rowCount(source) == 0) {
        // Lazy children (for example Computer) load when the item opens.
        emit expanded(source);
    }
    if (source.isValid()) {
        m_pBreadcrumb->push(source);
    }
}

void WDrillSidebar::moveCursor(int steps) {
    if (steps == 0) {
        return;
    }
    const auto key = steps < 0 ? Qt::Key_Up : Qt::Key_Down;
    for (int i = 0; i < std::abs(steps); ++i) {
        QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
        QApplication::sendEvent(m_pListView, &event);
    }
}

void WDrillSidebar::activateCursor() {
    const QModelIndex current = m_pListView->currentIndex();
    if (!current.isValid()) {
        return;
    }
    const bool leaf = isLeafAtCursor();
    activateRow(current.row());
    if (leaf) {
        emit setLibraryFocus(FocusWidget::TracksTable);
    }
}

bool WDrillSidebar::goBack() {
    if (!m_pBreadcrumb) {
        return false;
    }
    const QPersistentModelIndex from(m_pBreadcrumb->levelParent());
    const bool wasInMore = m_pBreadcrumb->isInMore();
    if (!m_pBreadcrumb->pop()) {
        return false;
    }
    if (wasInMore) {
        const int moreRow = m_pLevel->rowCount() - 1;
        m_pListView->setCurrentIndex(m_pLevel->index(moreRow, 0));
    } else {
        selectSourceIndex(from);
    }
    return true;
}

void WDrillSidebar::renameCursorItem() {
    const QModelIndex source = cursorSourceIndex();
    if (source.isValid()) {
        emit renameItem(source);
    }
}

bool WDrillSidebar::isLeafAtCursor() const {
    const QModelIndex current = m_pListView->currentIndex();
    return current.isValid() &&
            !current.data(SidebarLevelModel::HasChildrenRole).toBool();
}

void WDrillSidebar::selectIndex(const QModelIndex& index, bool scrollToIndex) {
    Q_UNUSED(scrollToIndex);
    if (!index.isValid() || !m_pLevel || !m_pBreadcrumb) {
        return;
    }
    // An item of the open level stays in its level (no drill-in at start or
    // when a feature selects its own root); another item opens its level.
    if (m_pLevel->rowOfSource(index) < 0) {
        m_pBreadcrumb->setPath(index);
    }
    selectSourceIndex(index);
}

void WDrillSidebar::selectSourceIndex(const QModelIndex& sourceIndex) {
    const int row = m_pLevel ? m_pLevel->rowOfSource(sourceIndex) : -1;
    if (row < 0) {
        return;
    }
    const QModelIndex index = m_pLevel->index(row, 0);
    m_pListView->setCurrentIndex(index);
    m_pListView->scrollTo(index);
}

void WDrillSidebar::slotSetFont(const QFont& font) {
    setFont(font);
    m_pListView->setFont(font);
}

void WDrillSidebar::slotLevelChanged() {
    if (!m_pLevel || !m_pBreadcrumb) {
        return;
    }
    m_pLevel->showLevel(*m_pBreadcrumb);
    if (m_pLevel->rowCount() > 0 && !m_pListView->currentIndex().isValid()) {
        m_pListView->selectionModel()->setCurrentIndex(
                m_pLevel->index(0, 0), QItemSelectionModel::NoUpdate);
    }
    rebuildBreadcrumbBar();
}

void WDrillSidebar::rebuildBreadcrumbBar() {
    while (QLayoutItem* pItem = m_pBreadcrumbLayout->takeAt(0)) {
        if (pItem->widget()) {
            pItem->widget()->deleteLater();
        }
        delete pItem;
    }
    const QStringList labels = m_pBreadcrumb->labels();
    for (int step = 0; step < labels.size(); ++step) {
        if (step > 0) {
            auto* pSeparator = new QLabel(QStringLiteral(">"), m_pBreadcrumbBar);
            pSeparator->setObjectName(QStringLiteral("SidebarBreadcrumbSeparator"));
            m_pBreadcrumbLayout->addWidget(pSeparator);
        }
        if (step + 1 < labels.size()) {
            auto* pLink = new QToolButton(m_pBreadcrumbBar);
            pLink->setObjectName(QStringLiteral("SidebarBreadcrumbLink"));
            pLink->setText(labels[step]);
            pLink->setAutoRaise(true);
            pLink->setCursor(Qt::PointingHandCursor);
            pLink->setFocusPolicy(Qt::NoFocus);
            connect(pLink, &QToolButton::clicked, this, [this, step]() {
                m_pBreadcrumb->popTo(step);
            });
            m_pBreadcrumbLayout->addWidget(pLink);
        } else {
            auto* pCurrent = new QLabel(labels[step], m_pBreadcrumbBar);
            pCurrent->setObjectName(QStringLiteral("SidebarBreadcrumbCurrent"));
            m_pBreadcrumbLayout->addWidget(pCurrent);
        }
    }
    m_pBreadcrumbLayout->addStretch(1);
}

bool WDrillSidebar::event(QEvent* pEvent) {
    if (pEvent->type() == QEvent::ToolTip) {
        updateTooltip();
    }
    return QWidget::event(pEvent);
}

// End of AI-generated text.
