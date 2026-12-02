// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/pinnedplaylistmodel.h"

#include <QMimeData>

#include "library/sidebar/pinnedplaylists.h"
#include "moc_pinnedplaylistmodel.cpp"

namespace {

// The first item below `parent` (depth first) with the key `key`.
QModelIndex findKeyBelow(const QAbstractItemModel& model,
        const QModelIndex& parent,
        const QString& key,
        const SidebarPath::KeyFunction& keyFunction) {
    const int rowCount = model.rowCount(parent);
    for (int row = 0; row < rowCount; ++row) {
        const QModelIndex child = model.index(row, 0, parent);
        if (keyFunction(child) == key) {
            return child;
        }
        const QModelIndex found = findKeyBelow(model, child, key, keyFunction);
        if (found.isValid()) {
            return found;
        }
    }
    return QModelIndex();
}

} // namespace

PinnedPlaylistModel::PinnedPlaylistModel(PinnedPlaylists* pPins,
        QAbstractItemModel* pSource,
        SidebarPath::KeyFunction keyFunction,
        QObject* pParent)
        : QAbstractListModel(pParent),
          m_pPins(pPins),
          m_pSource(pSource),
          m_keyFunction(keyFunction ? std::move(keyFunction) : SidebarPath::defaultKey) {
    if (m_pPins) {
        connect(m_pPins, &PinnedPlaylists::changed, this, &PinnedPlaylistModel::resolveAll);
    }
    if (m_pSource) {
        connect(m_pSource,
                &QAbstractItemModel::rowsInserted,
                this,
                &PinnedPlaylistModel::resolveAll);
        connect(m_pSource,
                &QAbstractItemModel::rowsRemoved,
                this,
                &PinnedPlaylistModel::resolveAll);
        connect(m_pSource, &QAbstractItemModel::rowsMoved, this, &PinnedPlaylistModel::resolveAll);
        connect(m_pSource, &QAbstractItemModel::modelReset, this, &PinnedPlaylistModel::resolveAll);
        connect(m_pSource,
                &QAbstractItemModel::layoutChanged,
                this,
                &PinnedPlaylistModel::resolveAll);
        // A rename: the labels change, the rows stay.
        connect(m_pSource, &QAbstractItemModel::dataChanged, this, [this]() {
            if (!m_items.isEmpty()) {
                updateSavedPaths();
                emit dataChanged(index(0, 0), index(static_cast<int>(m_items.size()) - 1, 0));
            }
        });
    }
    resolveAll();
}

PinnedPlaylistModel::~PinnedPlaylistModel() = default;

QModelIndex PinnedPlaylistModel::sourceIndex(int row) const {
    if (row < 0 || row >= m_items.size()) {
        return QModelIndex();
    }
    return m_items[row];
}

bool PinnedPlaylistModel::isMissing(int row) const {
    return row >= 0 && row < m_items.size() && !m_items[row].isValid();
}

QStringList PinnedPlaylistModel::labels() const {
    QStringList labels;
    for (int row = 0; row < m_items.size(); ++row) {
        labels.append(index(row, 0).data(Qt::DisplayRole).toString());
    }
    return labels;
}

int PinnedPlaylistModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_items.size());
}

QVariant PinnedPlaylistModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= m_items.size()) {
        return QVariant();
    }
    const int row = index.row();
    switch (role) {
    case Qt::DisplayRole:
    case Qt::ToolTipRole: {
        if (m_items[row].isValid()) {
            return m_items[row].data(Qt::DisplayRole);
        }
        // The last label of a playlist that is gone.
        const QList<SidebarPath> pins = m_pPins->pins();
        if (row < pins.size() && !pins[row].isEmpty()) {
            return pins[row].steps().last().label;
        }
        return QVariant();
    }
    case MissingRole:
        return !m_items[row].isValid();
    default:
        return QVariant();
    }
}

Qt::ItemFlags PinnedPlaylistModel::flags(const QModelIndex& index) const {
    if (!index.isValid()) {
        // Pins are dropped between rows, not on a row.
        return Qt::ItemIsDropEnabled;
    }
    if (isMissing(index.row())) {
        // Greyed: the DJ can only unpin it (context menu).
        return Qt::NoItemFlags;
    }
    Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled |
            Qt::ItemNeverHasChildren;
    if (m_urlDropFunction) {
        // Tracks can be dropped on the pin.
        flags |= Qt::ItemIsDropEnabled;
    }
    return flags;
}

Qt::DropActions PinnedPlaylistModel::supportedDropActions() const {
    return Qt::MoveAction;
}

bool PinnedPlaylistModel::moveRows(const QModelIndex& sourceParent,
        int sourceRow,
        int count,
        const QModelIndex& destinationParent,
        int destinationChild) {
    if (!m_pPins || sourceParent.isValid() || destinationParent.isValid() || count != 1) {
        return false;
    }
    const int rows = static_cast<int>(m_items.size());
    if (sourceRow < 0 || sourceRow >= rows || destinationChild < 0 ||
            destinationChild > rows) {
        return false;
    }
    // `destinationChild` is the row before which the pin goes, counted
    // before the move.
    const int to = destinationChild > sourceRow ? destinationChild - 1 : destinationChild;
    if (to == sourceRow) {
        return false;
    }
    // The pins emit `changed`, and the rows are found again.
    return m_pPins->move(sourceRow, to);
}

void PinnedPlaylistModel::resolveAll() {
    beginResetModel();
    m_items.clear();
    if (m_pPins) {
        const QList<SidebarPath> pins = m_pPins->pins();
        for (int row = 0; row < pins.size(); ++row) {
            const SidebarPath& pin = pins[row];
            QModelIndex found;
            if (m_pSource && !pin.isEmpty()) {
                int depth = 0;
                const QModelIndex item =
                        pin.resolve(*m_pSource, QModelIndex(), m_keyFunction, &depth);
                if (depth == pin.depth() && item.isValid()) {
                    found = item;
                } else {
                    // The playlist moved to another folder: find its key
                    // anywhere below the Playlists root.
                    const QModelIndex playlistRoot = SidebarPath::findChild(
                            *m_pSource, QModelIndex(), pin.steps().first(), m_keyFunction);
                    if (playlistRoot.isValid()) {
                        found = findKeyBelow(*m_pSource,
                                playlistRoot,
                                pin.steps().last().key,
                                m_keyFunction);
                    }
                }
            }
            m_items.append(QPersistentModelIndex(found));
        }
    }
    updateSavedPaths();
    endResetModel();
}

void PinnedPlaylistModel::updateSavedPaths() {
    // The saved path keeps the folder and the label of today, so a pin whose
    // playlist is gone shows the last label.
    for (int row = 0; row < m_items.size(); ++row) {
        if (m_items[row].isValid()) {
            m_pPins->updatePath(row,
                    SidebarPath::fromIndex(m_items[row], QModelIndex(), m_keyFunction));
        }
    }
}


void PinnedPlaylistModel::setUrlDropFunction(UrlDropFunction drop) {
    m_urlDropFunction = std::move(drop);
}

QStringList PinnedPlaylistModel::mimeTypes() const {
    QStringList types = QAbstractListModel::mimeTypes();
    types.append(QStringLiteral("text/uri-list"));
    return types;
}

QModelIndex PinnedPlaylistModel::urlDropTarget(
        const QMimeData* pData, int row, const QModelIndex& parent) const {
    // Tracks go on a pin row, not between rows.
    if (!m_urlDropFunction || !pData || !pData->hasUrls() || pData->urls().isEmpty() ||
            row != -1 || !parent.isValid() || parent.row() >= rowCount() ||
            isMissing(parent.row())) {
        return QModelIndex();
    }
    return sourceIndex(parent.row());
}

bool PinnedPlaylistModel::canDropMimeData(const QMimeData* pData,
        Qt::DropAction action,
        int row,
        int column,
        const QModelIndex& parent) const {
    if (pData && pData->hasUrls()) {
        return urlDropTarget(pData, row, parent).isValid();
    }
    return QAbstractListModel::canDropMimeData(pData, action, row, column, parent);
}

bool PinnedPlaylistModel::dropMimeData(const QMimeData* pData,
        Qt::DropAction action,
        int row,
        int column,
        const QModelIndex& parent) {
    if (pData && pData->hasUrls()) {
        const QModelIndex target = urlDropTarget(pData, row, parent);
        return target.isValid() && m_urlDropFunction(target, pData->urls());
    }
    return QAbstractListModel::dropMimeData(pData, action, row, column, parent);
}
// End of AI-generated text.
