// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/sidebarlevelmodel.h"

#include <QMimeData>

#include "library/sidebar/sidebarbreadcrumb.h"
#include "library/sidebar/sidebarexport.h"
#include "library/sidebar/sidebarpath.h"
#include "library/sidebarmodel.h"
#include "moc_sidebarlevelmodel.cpp"

SidebarLevelModel::SidebarLevelModel(QAbstractItemModel* pSource, QObject* pParent)
        : QAbstractListModel(pParent),
          m_pSource(pSource) {
    if (!pSource) {
        return;
    }
    connect(pSource,
            &QAbstractItemModel::rowsAboutToBeInserted,
            this,
            &SidebarLevelModel::slotRowsAboutToBeInserted);
    connect(pSource,
            &QAbstractItemModel::rowsInserted,
            this,
            &SidebarLevelModel::slotRowsInserted);
    connect(pSource,
            &QAbstractItemModel::rowsAboutToBeRemoved,
            this,
            &SidebarLevelModel::slotRowsAboutToBeRemoved);
    connect(pSource,
            &QAbstractItemModel::rowsRemoved,
            this,
            &SidebarLevelModel::slotRowsRemoved);
    connect(pSource,
            &QAbstractItemModel::dataChanged,
            this,
            &SidebarLevelModel::slotDataChanged);
    connect(pSource,
            &QAbstractItemModel::modelAboutToBeReset,
            this,
            &SidebarLevelModel::slotModelAboutToBeReset);
    connect(pSource,
            &QAbstractItemModel::modelReset,
            this,
            &SidebarLevelModel::slotModelReset);
    connect(pSource,
            &QAbstractItemModel::layoutChanged,
            this,
            &SidebarLevelModel::slotLayoutChanged);
}

void SidebarLevelModel::setLevel(const QModelIndex& sourceParent) {
    beginResetModel();
    m_mode = Mode::Live;
    m_parent = sourceParent;
    m_fixedRows.clear();
    m_moreLabel.clear();
    endResetModel();
}

void SidebarLevelModel::setFixedRows(
        const QList<QPersistentModelIndex>& rows, const QString& moreLabel) {
    beginResetModel();
    m_mode = Mode::Fixed;
    m_parent = QPersistentModelIndex();
    m_fixedRows = rows;
    m_moreLabel = moreLabel;
    endResetModel();
}

void SidebarLevelModel::showLevel(const SidebarBreadcrumb& breadcrumb) {
    if (breadcrumb.levelHasMoreLine()) {
        setFixedRows(breadcrumb.levelRows(), breadcrumb.moreLabel());
    } else if (breadcrumb.isInMore()) {
        setFixedRows(breadcrumb.levelRows(), QString());
    } else {
        setLevel(breadcrumb.levelParent());
    }
}

QModelIndex SidebarLevelModel::sourceIndex(int row) const {
    if (!m_pSource || row < 0) {
        return QModelIndex();
    }
    switch (m_mode) {
    case Mode::Live:
        if (row < m_pSource->rowCount(m_parent)) {
            return m_pSource->index(row, 0, m_parent);
        }
        break;
    case Mode::Fixed:
        if (row < m_fixedRows.size()) {
            return m_fixedRows[row];
        }
        break;
    case Mode::Empty:
        break;
    }
    return QModelIndex();
}

int SidebarLevelModel::rowOfSource(const QModelIndex& sourceIndex) const {
    if (!sourceIndex.isValid()) {
        return -1;
    }
    switch (m_mode) {
    case Mode::Live:
        if (SidebarPath::parentOf(sourceIndex) == m_parent) {
            return sourceIndex.row();
        }
        break;
    case Mode::Fixed:
        for (int row = 0; row < m_fixedRows.size(); ++row) {
            if (m_fixedRows[row] == sourceIndex) {
                return row;
            }
        }
        break;
    case Mode::Empty:
        break;
    }
    return -1;
}

bool SidebarLevelModel::isMoreRow(int row) const {
    return m_mode == Mode::Fixed && !m_moreLabel.isEmpty() && row == m_fixedRows.size();
}

int SidebarLevelModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid() || !m_pSource) {
        return 0;
    }
    switch (m_mode) {
    case Mode::Live:
        return m_pSource->rowCount(m_parent);
    case Mode::Fixed:
        return static_cast<int>(m_fixedRows.size()) + (m_moreLabel.isEmpty() ? 0 : 1);
    case Mode::Empty:
        break;
    }
    return 0;
}

QVariant SidebarLevelModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= rowCount()) {
        return QVariant();
    }
    if (role == IsKnobRole) {
        return index.row() == m_knobRow;
    }
    if (isMoreRow(index.row())) {
        switch (role) {
        case Qt::DisplayRole:
        case Qt::ToolTipRole:
            return m_moreLabel;
        case IsMoreRole:
        case HasChildrenRole:
            return true;
        default:
            return QVariant();
        }
    }
    const QModelIndex source = sourceIndex(index.row());
    if (!source.isValid()) {
        return QVariant();
    }
    switch (role) {
    case HasChildrenRole:
        return m_pSource->hasChildren(source);
    case IsMoreRole:
        return false;
    default:
        return source.data(role);
    }
}

Qt::ItemFlags SidebarLevelModel::flags(const QModelIndex& index) const {
    if (!index.isValid() || index.row() >= rowCount()) {
        return Qt::NoItemFlags;
    }
    if (isMoreRow(index.row())) {
        return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    }
    const QModelIndex source = sourceIndex(index.row());
    if (!source.isValid()) {
        return Qt::NoItemFlags;
    }
    // Rename happens through the feature (F2), not by an editor in the list.
    const Qt::ItemFlags sourceFlags = m_pSource->flags(source);
    Qt::ItemFlags flags = sourceFlags & ~Qt::ItemIsEditable;
    // AI-generated (Claude Code). Start of AI-generated text.
    // An item that the source disables (a category of a later update) shows
    // greyed and the mouse cannot select it.
    if (sourceFlags & Qt::ItemIsEnabled) {
        flags |= Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    } else {
        flags &= ~(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        return flags;
    }
    // End of AI-generated text.
    if (m_dragIdFunction && !m_dragIdFunction(source).isEmpty()) {
        flags |= Qt::ItemIsDragEnabled;
    }
    if (m_nodeDropFunction) {
        // The drop function says per item whether it takes the drag.
        flags |= Qt::ItemIsDropEnabled;
    }
    return flags;
}

bool SidebarLevelModel::isOpenParent(const QModelIndex& sourceParent) const {
    return m_mode == Mode::Live && sourceParent == m_parent;
}

bool SidebarLevelModel::removalTakesOpenParent(
        const QModelIndex& sourceParent, int first, int last) const {
    if (m_mode != Mode::Live) {
        return false;
    }
    QModelIndex item = m_parent;
    while (item.isValid()) {
        const QModelIndex itemParent = SidebarPath::parentOf(item);
        if (itemParent == sourceParent && item.row() >= first && item.row() <= last) {
            return true;
        }
        item = itemParent;
    }
    return false;
}

void SidebarLevelModel::loseLevel() {
    beginResetModel();
    m_mode = Mode::Empty;
    m_parent = QPersistentModelIndex();
    m_fixedRows.clear();
    m_moreLabel.clear();
    endResetModel();
}

void SidebarLevelModel::slotRowsAboutToBeInserted(
        const QModelIndex& parent, int first, int last) {
    if (isOpenParent(parent)) {
        m_inserting = true;
        beginInsertRows(QModelIndex(), first, last);
    }
}

void SidebarLevelModel::slotRowsInserted() {
    if (m_inserting) {
        m_inserting = false;
        endInsertRows();
    }
}

void SidebarLevelModel::slotRowsAboutToBeRemoved(
        const QModelIndex& parent, int first, int last) {
    if (removalTakesOpenParent(parent, first, last)) {
        loseLevel();
        emit levelLost();
        return;
    }
    if (isOpenParent(parent)) {
        m_removing = true;
        beginRemoveRows(QModelIndex(), first, last);
    }
}

void SidebarLevelModel::slotRowsRemoved() {
    if (m_removing) {
        m_removing = false;
        endRemoveRows();
        return;
    }
    if (m_mode != Mode::Fixed) {
        return;
    }
    // A fixed row whose item was removed is dropped.
    bool anyLost = false;
    for (const auto& row : std::as_const(m_fixedRows)) {
        if (!row.isValid()) {
            anyLost = true;
            break;
        }
    }
    if (anyLost) {
        beginResetModel();
        m_fixedRows.removeIf([](const QPersistentModelIndex& row) {
            return !row.isValid();
        });
        endResetModel();
    }
}

void SidebarLevelModel::slotDataChanged(
        const QModelIndex& topLeft, const QModelIndex& bottomRight) {
    if (m_mode == Mode::Live) {
        if (SidebarPath::parentOf(topLeft) == m_parent) {
            emit dataChanged(index(topLeft.row(), 0), index(bottomRight.row(), 0));
        }
        return;
    }
    if (m_mode == Mode::Fixed) {
        for (int row = 0; row < m_fixedRows.size(); ++row) {
            const QPersistentModelIndex& item = m_fixedRows[row];
            if (SidebarPath::parentOf(item) == SidebarPath::parentOf(topLeft) &&
                    item.row() >= topLeft.row() &&
                    item.row() <= bottomRight.row()) {
                emit dataChanged(index(row, 0), index(row, 0));
            }
        }
    }
}

void SidebarLevelModel::slotModelAboutToBeReset() {
    // Persistent indexes of the source die with the reset. The level is
    // emptied at once; `levelLost()` comes after the reset, so that a
    // listener can find its level again in the new tree.
    m_lostByReset = m_mode != Mode::Empty;
    if (m_lostByReset) {
        loseLevel();
    }
}

void SidebarLevelModel::slotModelReset() {
    if (m_lostByReset) {
        m_lostByReset = false;
        emit levelLost();
    }
}

void SidebarLevelModel::slotLayoutChanged() {
    if (m_mode != Mode::Empty) {
        beginResetModel();
        endResetModel();
    }
}

void SidebarLevelModel::setKnobRow(int row) {
    if (row < 0 || row >= rowCount()) {
        row = -1;
    }
    if (row == m_knobRow) {
        return;
    }
    const int oldRow = m_knobRow;
    m_knobRow = row;
    const QList<int> roles = {IsKnobRole};
    if (oldRow >= 0 && oldRow < rowCount()) {
        emit dataChanged(index(oldRow, 0), index(oldRow, 0), roles);
    }
    if (m_knobRow >= 0) {
        emit dataChanged(index(m_knobRow, 0), index(m_knobRow, 0), roles);
    }
}

int SidebarLevelModel::knobRow() const {
    return m_knobRow;
}


void SidebarLevelModel::setNodeDragFunctions(DragIdFunction dragId, NodeDropFunction drop) {
    m_dragIdFunction = std::move(dragId);
    m_nodeDropFunction = std::move(drop);
}

QStringList SidebarLevelModel::mimeTypes() const {
    if (!m_dragIdFunction && !m_nodeDropFunction) {
        return QAbstractListModel::mimeTypes();
    }
    return {QString::fromLatin1(SidebarModel::kNodeMimeType)};
}

QMimeData* SidebarLevelModel::mimeData(const QModelIndexList& indexes) const {
    if (!m_dragIdFunction) {
        return nullptr;
    }
    QStringList nodeIds;
    for (const QModelIndex& index : indexes) {
        if (!index.isValid() || index.model() != this || isMoreRow(index.row())) {
            continue;
        }
        const QModelIndex source = sourceIndex(index.row());
        const QString dragId = source.isValid() ? m_dragIdFunction(source) : QString();
        if (!dragId.isEmpty() && !nodeIds.contains(dragId)) {
            nodeIds.append(dragId);
        }
    }
    if (nodeIds.isEmpty()) {
        return nullptr;
    }
    auto* pData = new QMimeData();
    pData->setData(QString::fromLatin1(SidebarModel::kNodeMimeType),
            sidebarexport::encodeNodeIds(nodeIds));
    return pData;
}

Qt::DropActions SidebarLevelModel::supportedDragActions() const {
    return m_dragIdFunction ? Qt::MoveAction : Qt::IgnoreAction;
}

Qt::DropActions SidebarLevelModel::supportedDropActions() const {
    return m_nodeDropFunction ? Qt::MoveAction : Qt::IgnoreAction;
}

QModelIndex SidebarLevelModel::nodeDropTarget(const QMimeData* pData,
        int row,
        const QModelIndex& parent,
        QStringList* pNodeIds) const {
    const QString format = QString::fromLatin1(SidebarModel::kNodeMimeType);
    // Items go on a row, not between rows (no drop to the top level yet).
    if (!m_nodeDropFunction || !pData || !pData->hasFormat(format) || row != -1 ||
            !parent.isValid() || parent.model() != this || isMoreRow(parent.row())) {
        return QModelIndex();
    }
    *pNodeIds = sidebarexport::decodeNodeIds(pData->data(format));
    if (pNodeIds->isEmpty()) {
        return QModelIndex();
    }
    return sourceIndex(parent.row());
}

bool SidebarLevelModel::canDropMimeData(const QMimeData* pData,
        Qt::DropAction action,
        int row,
        int column,
        const QModelIndex& parent) const {
    Q_UNUSED(action);
    Q_UNUSED(column);
    QStringList nodeIds;
    const QModelIndex target = nodeDropTarget(pData, row, parent, &nodeIds);
    if (!target.isValid()) {
        return false;
    }
    for (const QString& nodeId : std::as_const(nodeIds)) {
        if (!m_nodeDropFunction(target, nodeId, false)) {
            return false;
        }
    }
    return true;
}

bool SidebarLevelModel::dropMimeData(const QMimeData* pData,
        Qt::DropAction action,
        int row,
        int column,
        const QModelIndex& parent) {
    Q_UNUSED(action);
    Q_UNUSED(column);
    QStringList nodeIds;
    // A persistent index: each move changes the source model.
    const QPersistentModelIndex target = nodeDropTarget(pData, row, parent, &nodeIds);
    bool moved = false;
    for (const QString& nodeId : std::as_const(nodeIds)) {
        if (!target.isValid()) {
            break;
        }
        if (m_nodeDropFunction(target, nodeId, true)) {
            moved = true;
        }
    }
    return moved;
}
// End of AI-generated text.
