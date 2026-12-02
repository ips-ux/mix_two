// AI-generated (Claude Code). Start of AI-generated text.
#include "widget/wdrillsidebar.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListView>
#include <QMimeData>
#include <QPainter>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "library/sidebar/sidebarbreadcrumb.h"
#include "library/sidebar/sidebarknob.h"
#include "library/sidebar/sidebarlevelmodel.h"
#include "library/sidebar/sidebarpath.h"
#include "library/sidebar/sidebarsections.h"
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

// The feature root whose children are the connected sticks. It is not shown:
// each stick is a section.
const QString kStickParentKey = QStringLiteral("rekordbox");

// The second entry of the data of a stick row that the app did not read yet.
const QString kStickNotReadMarker = QStringLiteral("::isRecordboxDevice::");

// The widget key of the Library section (a stick key is its root path).
const QString kLibrarySectionKey = QStringLiteral("::library");

} // namespace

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
    QHBoxLayout* pBarLayout = nullptr;
    WDrillSidebarListView* pList = nullptr;
    SidebarLevelModel* pLevel = nullptr;
    QLabel* pReading = nullptr;
};

// Paints a row as usual, then the knob highlight (an outline and a light
// fill in the knob colour) on the row of the knob cursor.
class WDrillSidebarItemDelegate : public QStyledItemDelegate {
  public:
    WDrillSidebarItemDelegate(WDrillSidebar* pSidebar, QObject* pParent)
            : QStyledItemDelegate(pParent),
              m_pSidebar(pSidebar) {
    }

    void paint(QPainter* pPainter,
            const QStyleOptionViewItem& option,
            const QModelIndex& index) const override {
        QStyledItemDelegate::paint(pPainter, option, index);
        if (!index.data(SidebarLevelModel::IsKnobRole).toBool()) {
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
        setSelectionMode(QAbstractItemView::SingleSelection);
        setEditTriggers(QAbstractItemView::NoEditTriggers);
        setUniformItemSizes(true);
        setAcceptDrops(true);
        setDragDropMode(QAbstractItemView::DropOnly);
        setDropIndicatorShown(true);
        setMinimumHeight(0);
    }

  protected:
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
        return m_pSidebar->sourceIndexAtRow(m_pSection, indexAt(pos).row());
    }

    WDrillSidebar* m_pSidebar;
    WSidebarSection* m_pSection;
};

WDrillSidebar::WDrillSidebar(QWidget* pParent)
        : QWidget(pParent),
          WBaseWidget(this),
          m_pLayout(new QVBoxLayout(this)) {
    setObjectName(QStringLiteral("DrillSidebar"));
    m_pLayout->setContentsMargins(0, 0, 0, 0);
    m_pLayout->setSpacing(0);
}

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
    connect(m_pSections,
            &SidebarSections::sectionsChanged,
            this,
            &WDrillSidebar::slotSectionsChanged);
    connect(m_pSections,
            &SidebarSections::openSectionChanged,
            this,
            &WDrillSidebar::slotOpenSectionChanged);
    connect(m_pSections,
            &SidebarSections::selectionChanged,
            this,
            [this]() {
                WSidebarSection* pSection = activeSection();
                if (pSection) {
                    slotLevelChanged(pSection);
                }
            });
    m_pKnob = new SidebarKnob(m_pSections, SidebarKnob::Clock(), this);
    m_pKnob->setActivateHook([this](const QModelIndex& index) {
        activateSource(index);
    });
    m_pKnobTimer = new QTimer(this);
    m_pKnobTimer->setSingleShot(true);
    connect(m_pKnobTimer, &QTimer::timeout, this, &WDrillSidebar::updateKnobHighlight);
    connect(m_pKnob, &SidebarKnob::changed, this, [this]() {
        moveListCursorToKnob();
        updateKnobHighlight();
    });
    slotSectionsChanged();
    slotOpenSectionChanged();
}

void WDrillSidebar::setKnobColor(const QColor& color) {
    m_knobColor = color;
    for (auto* pSection : std::as_const(m_sectionWidgets)) {
        pSection->pList->viewport()->update();
    }
}

void WDrillSidebar::setSlideDurationMs(int durationMs) {
    m_slideDurationMs = std::max(0, durationMs);
}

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
            pSection->pBody = new QWidget(this);
            pSection->pBody->setObjectName(QStringLiteral("SidebarSectionBody"));
            pSection->pBody->setMinimumHeight(0);
            auto* pBodyLayout = new QVBoxLayout(pSection->pBody);
            pBodyLayout->setContentsMargins(0, 0, 0, 0);
            pBodyLayout->setSpacing(0);
            pSection->pBar = new QWidget(pSection->pBody);
            pSection->pBar->setObjectName(QStringLiteral("SidebarBreadcrumb"));
            pSection->pBar->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            pSection->pBarLayout = new QHBoxLayout(pSection->pBar);
            pSection->pBarLayout->setContentsMargins(0, 0, 0, 0);
            pSection->pBarLayout->setSpacing(2);
            pSection->pList = new WDrillSidebarListView(this, pSection, pSection->pBody);
            for (const auto& pFilter : std::as_const(m_listEventFilters)) {
                if (pFilter) {
                    pSection->pList->installEventFilter(pFilter);
                }
            }
            pSection->pLevel = new SidebarLevelModel(m_pModel, pSection->pList);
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
        headersHeight += pSection->pHeader->sizeHint().height();
    }
    const int available = std::max(0, height() - headersHeight);
    const bool animate = m_slideDurationMs > 0 && isVisible() && available > 0;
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

void WDrillSidebar::activateRow(WSidebarSection* pSection, int row) {
    if (!m_pModel || !pSection || row < 0 || row >= pSection->pLevel->rowCount()) {
        return;
    }
    const int section = indexOfSection(pSection);
    if (pSection->pLevel->isMoreRow(row)) {
        m_pSections->open(section);
        pSection->pBreadcrumb->pushMore();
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
        pSection->pBreadcrumb->push(source);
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
    if (pressed.kind == SidebarKnobItem::Kind::Row && pressed.source.isValid() &&
            !m_pModel->hasChildren(pressed.source)) {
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
    const bool leaf = !current.data(SidebarLevelModel::HasChildrenRole).toBool();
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
    return m_pKnob && m_pKnob->back();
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
    m_pKnobTimer->stop();
    const int msUntilHide = m_pKnob->msUntilHide();
    if (msUntilHide > 0) {
        m_pKnobTimer->start(msUntilHide);
    }
}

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
    QHBoxLayout* pLayout = pSection->pBarLayout;
    while (QLayoutItem* pItem = pLayout->takeAt(0)) {
        if (pItem->widget()) {
            pItem->widget()->deleteLater();
        }
        delete pItem;
    }
    SidebarBreadcrumb* pBreadcrumb = pSection->pBreadcrumb;
    const QStringList labels = pBreadcrumb->labels();
    // The header is step 0; the row shows the steps below it.
    pSection->pBar->setVisible(labels.size() > 1);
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
            connect(pLink, &QToolButton::clicked, pSection->pBar, [pBreadcrumb, step]() {
                pBreadcrumb->popTo(step);
            });
            pLayout->addWidget(pLink);
        } else {
            auto* pCurrent = new QLabel(labels[step], pSection->pBar);
            pCurrent->setObjectName(QStringLiteral("SidebarBreadcrumbCurrent"));
            pLayout->addWidget(pCurrent);
        }
    }
    pLayout->addStretch(1);
}

bool WDrillSidebar::event(QEvent* pEvent) {
    if (pEvent->type() == QEvent::ToolTip) {
        updateTooltip();
    }
    return QWidget::event(pEvent);
}

// End of AI-generated text.
