// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/sidebarbreadcrumb.h"

#include <QAbstractItemModel>

#include "moc_sidebarbreadcrumb.cpp"

SidebarBreadcrumb::SidebarBreadcrumb(
        QAbstractItemModel* pModel,
        const QString& rootLabel,
        SidebarPath::KeyFunction keyFunction,
        QObject* pParent)
        : QObject(pParent),
          m_pModel(pModel),
          m_rootLabel(rootLabel),
          m_keyFunction(std::move(keyFunction)) {
    if (!m_pModel) {
        return;
    }
    connect(m_pModel,
            &QAbstractItemModel::modelAboutToBeReset,
            this,
            &SidebarBreadcrumb::slotModelAboutToBeReset);
    connect(m_pModel,
            &QAbstractItemModel::modelReset,
            this,
            &SidebarBreadcrumb::slotModelReset);
    connect(m_pModel,
            &QAbstractItemModel::rowsInserted,
            this,
            &SidebarBreadcrumb::slotRowsInserted);
    connect(m_pModel,
            &QAbstractItemModel::rowsRemoved,
            this,
            &SidebarBreadcrumb::slotRowsRemoved);
    connect(m_pModel,
            &QAbstractItemModel::layoutChanged,
            this,
            &SidebarBreadcrumb::slotLayoutChanged);
}

void SidebarBreadcrumb::setRootIndex(const QModelIndex& rootIndex) {
    m_rootIndex = rootIndex;
    m_rootPath = SidebarPath::fromIndex(rootIndex, QModelIndex(), m_keyFunction);
    m_steps.clear();
    emit changed();
}

void SidebarBreadcrumb::setRootLabel(const QString& rootLabel) {
    if (m_rootLabel == rootLabel) {
        return;
    }
    m_rootLabel = rootLabel;
    emit changed();
}

void SidebarBreadcrumb::setFirstLevel(
        const QStringList& primaryKeys, const QString& moreLabel) {
    m_primaryKeys = primaryKeys;
    m_moreLabel = moreLabel;
    m_steps.clear();
    emit changed();
}

void SidebarBreadcrumb::setHiddenKeys(const QStringList& hiddenKeys) {
    m_hiddenKeys = hiddenKeys;
    emit changed();
}

bool SidebarBreadcrumb::isHidden(const QModelIndex& index) const {
    return !m_hiddenKeys.isEmpty() && m_hiddenKeys.contains(m_keyFunction(index));
}

bool SidebarBreadcrumb::hasFirstLevel() const {
    return !m_primaryKeys.isEmpty();
}

bool SidebarBreadcrumb::isPrimary(const QModelIndex& index) const {
    return m_primaryKeys.contains(m_keyFunction(index));
}

QList<QPersistentModelIndex> SidebarBreadcrumb::childrenOf(const QModelIndex& parent) const {
    QList<QPersistentModelIndex> rows;
    if (!m_pModel) {
        return rows;
    }
    const int rowCount = m_pModel->rowCount(parent);
    rows.reserve(rowCount);
    for (int row = 0; row < rowCount; ++row) {
        rows.append(QPersistentModelIndex(m_pModel->index(row, 0, parent)));
    }
    return rows;
}

SidebarBreadcrumb::Step SidebarBreadcrumb::stepOf(const QModelIndex& index) const {
    return Step{QPersistentModelIndex(index),
            SidebarPathStep{m_keyFunction(index),
                    index.data(Qt::DisplayRole).toString(),
                    index.row()},
            false};
}

SidebarBreadcrumb::Step SidebarBreadcrumb::moreStep() const {
    return Step{QPersistentModelIndex(),
            SidebarPathStep{SidebarPath::moreKey(), m_moreLabel, -1},
            true};
}

int SidebarBreadcrumb::depth() const {
    return static_cast<int>(m_steps.size());
}

QStringList SidebarBreadcrumb::labels() const {
    QStringList labels{m_rootLabel};
    for (const auto& step : m_steps) {
        if (step.isMore) {
            labels.append(m_moreLabel);
        } else if (step.index.isValid()) {
            // The live label, so that a renamed folder shows its new name.
            labels.append(step.index.data(Qt::DisplayRole).toString());
        } else {
            labels.append(step.pathStep.label);
        }
    }
    return labels;
}

QModelIndex SidebarBreadcrumb::levelParent() const {
    if (m_steps.isEmpty()) {
        return m_rootIndex;
    }
    if (m_steps.last().isMore) {
        return QModelIndex();
    }
    return m_steps.last().index;
}

bool SidebarBreadcrumb::isInMore() const {
    return !m_steps.isEmpty() && m_steps.last().isMore;
}

QList<QPersistentModelIndex> SidebarBreadcrumb::levelRows() const {
    if (!m_pModel) {
        return {};
    }
    if (hasFirstLevel() && m_steps.isEmpty()) {
        // The primary items in the order of the keys.
        const QList<QPersistentModelIndex> children = childrenOf(m_rootIndex);
        QList<QPersistentModelIndex> rows;
        for (const QString& key : m_primaryKeys) {
            for (const auto& child : children) {
                if (m_keyFunction(child) == key) {
                    rows.append(child);
                    break;
                }
            }
        }
        return rows;
    }
    if (isInMore()) {
        // The other items in model order.
        QList<QPersistentModelIndex> rows;
        const QList<QPersistentModelIndex> children = childrenOf(m_rootIndex);
        for (const auto& child : children) {
            if (!isPrimary(child) && !isHidden(child)) {
                rows.append(child);
            }
        }
        return rows;
    }
    return childrenOf(levelParent());
}

bool SidebarBreadcrumb::levelHasMoreLine() const {
    return hasFirstLevel() && m_steps.isEmpty() && !m_moreLabel.isEmpty();
}

QString SidebarBreadcrumb::moreLabel() const {
    return m_moreLabel;
}

bool SidebarBreadcrumb::push(const QModelIndex& index) {
    if (!m_pModel || !index.isValid() || index.model() != m_pModel ||
            !m_pModel->hasChildren(index)) {
        return false;
    }
    if (!levelRows().contains(QPersistentModelIndex(index))) {
        return false;
    }
    m_steps.append(stepOf(index));
    emit changed();
    return true;
}

bool SidebarBreadcrumb::pushMore() {
    if (!levelHasMoreLine()) {
        return false;
    }
    m_steps.append(moreStep());
    emit changed();
    return true;
}

bool SidebarBreadcrumb::pop() {
    if (m_steps.isEmpty()) {
        return false;
    }
    m_steps.removeLast();
    emit changed();
    return true;
}

bool SidebarBreadcrumb::popTo(int depth) {
    if (depth < 0 || depth >= m_steps.size()) {
        return false;
    }
    m_steps.resize(depth);
    emit changed();
    return true;
}

void SidebarBreadcrumb::setPath(const QModelIndex& index) {
    if (!m_pModel || !index.isValid() || index.model() != m_pModel) {
        return;
    }
    // The ancestors of `index` below the root, from the top down.
    QList<QModelIndex> chain;
    QModelIndex item = index;
    while (item.isValid() && item != m_rootIndex) {
        chain.prepend(item);
        item = SidebarPath::parentOf(item);
    }
    if (item != m_rootIndex || chain.isEmpty() || isHidden(chain.first())) {
        return;
    }
    const bool topIsBehindMore = hasFirstLevel() && !isPrimary(chain.first());
    if (!m_pModel->hasChildren(index)) {
        // A leaf: open the level that shows it.
        chain.removeLast();
    }
    QList<Step> steps;
    if (topIsBehindMore) {
        steps.append(moreStep());
    }
    for (const auto& step : std::as_const(chain)) {
        steps.append(stepOf(step));
    }
    m_steps = steps;
    emit changed();
}

SidebarPath SidebarBreadcrumb::path() const {
    QList<SidebarPathStep> steps;
    steps.reserve(m_steps.size());
    for (const auto& step : m_steps) {
        steps.append(step.pathStep);
    }
    return SidebarPath(std::move(steps));
}

void SidebarBreadcrumb::restorePath(const SidebarPath& path) {
    m_steps.clear();
    QModelIndex parent = m_rootIndex;
    for (const auto& pathStep : path.steps()) {
        if (pathStep.key == SidebarPath::moreKey()) {
            if (!m_steps.isEmpty() || !levelHasMoreLine()) {
                break;
            }
            m_steps.append(moreStep());
            continue;
        }
        const QModelIndex child =
                SidebarPath::findChild(*m_pModel, parent, pathStep, m_keyFunction);
        if (!child.isValid() || !m_pModel->hasChildren(child)) {
            break;
        }
        m_steps.append(stepOf(child));
        parent = child;
    }
}

void SidebarBreadcrumb::slotModelAboutToBeReset() {
    if (!m_rootPath.isEmpty() && m_rootIndex.isValid()) {
        // Rows above the root can have moved since setRootIndex().
        m_rootPath = SidebarPath::fromIndex(m_rootIndex, QModelIndex(), m_keyFunction);
    }
    m_pathBeforeReset = path();
}

void SidebarBreadcrumb::slotModelReset() {
    if (!m_rootPath.isEmpty()) {
        // An item root: find it again; all of its path must exist.
        int depth = 0;
        const QModelIndex root = m_rootPath.resolve(
                *m_pModel, QModelIndex(), m_keyFunction, &depth);
        if (depth != m_rootPath.depth() || !root.isValid()) {
            m_rootIndex = QPersistentModelIndex();
            m_steps.clear();
            m_pathBeforeReset = SidebarPath();
            emit changed();
            emit rootLost();
            return;
        }
        m_rootIndex = root;
        m_rootPath = SidebarPath::fromIndex(root, QModelIndex(), m_keyFunction);
    }
    restorePath(m_pathBeforeReset);
    m_pathBeforeReset = SidebarPath();
    emit changed();
}

void SidebarBreadcrumb::slotRowsInserted(const QModelIndex& parent) {
    // A live level follows its rows itself; a fixed level (the Library first
    // level and "More") is built again.
    if ((levelHasMoreLine() || isInMore()) && parent == m_rootIndex) {
        emit changed();
    }
}

void SidebarBreadcrumb::slotRowsRemoved(const QModelIndex& parent) {
    if (!m_rootPath.isEmpty() && !m_rootIndex.isValid()) {
        // The item root itself was removed.
        m_rootPath = SidebarPath();
        m_steps.clear();
        emit changed();
        emit rootLost();
        return;
    }
    // Keep the steps before the first step whose item is gone.
    for (int i = 0; i < m_steps.size(); ++i) {
        if (!m_steps[i].isMore && !m_steps[i].index.isValid()) {
            m_steps.resize(i);
            emit changed();
            return;
        }
    }
    if ((levelHasMoreLine() || isInMore()) && parent == m_rootIndex) {
        emit changed();
    }
}

void SidebarBreadcrumb::slotLayoutChanged() {
    if (levelHasMoreLine() || isInMore()) {
        emit changed();
    }
}

// End of AI-generated text.
