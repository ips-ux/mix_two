// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/sidebarsections.h"

#include <QAbstractItemModel>

#include "library/sidebar/sidebarbreadcrumb.h"
#include "moc_sidebarsections.cpp"

namespace {

// The open-section key of the Library section. A stick key is a path, so it
// cannot be this text.
const QString kLibraryKey = QStringLiteral("::library");

} // namespace

SidebarSections::SidebarSections(
        QAbstractItemModel* pModel,
        SidebarPath::KeyFunction keyFunction,
        QObject* pParent)
        : QObject(pParent),
          m_pModel(pModel),
          m_keyFunction(std::move(keyFunction)) {
    if (!m_pModel) {
        return;
    }
    // Connected before any breadcrumb is made, so these slots run before the
    // slots of the breadcrumbs.
    connect(m_pModel,
            &QAbstractItemModel::modelAboutToBeReset,
            this,
            &SidebarSections::slotModelAboutToBeReset);
    connect(m_pModel,
            &QAbstractItemModel::modelReset,
            this,
            &SidebarSections::slotModelReset);
    connect(m_pModel,
            &QAbstractItemModel::rowsInserted,
            this,
            &SidebarSections::slotRowsInserted);
    connect(m_pModel,
            &QAbstractItemModel::rowsRemoved,
            this,
            &SidebarSections::slotRowsRemoved);
    connect(m_pModel,
            &QAbstractItemModel::dataChanged,
            this,
            &SidebarSections::slotDataChanged);
}

SidebarSections::~SidebarSections() = default;

void SidebarSections::setLibrary(const QString& label,
        const QStringList& primaryKeys,
        const QString& moreLabel) {
    m_libraryLabel = label;
    if (!m_pLibraryBreadcrumb) {
        m_pLibraryBreadcrumb = new SidebarBreadcrumb(m_pModel, label, m_keyFunction, this);
    } else {
        m_pLibraryBreadcrumb->setRootLabel(label);
    }
    m_pLibraryBreadcrumb->setFirstLevel(primaryKeys, moreLabel);
    m_pLibraryBreadcrumb->setHiddenKeys(
            m_stickParentKey.isEmpty() ? QStringList() : QStringList{m_stickParentKey});
    emit sectionsChanged();
}

// AI-generated (Claude Code). Start of AI-generated text.
void SidebarSections::setLibraryRootKey(const QString& key) {
    m_libraryRootKey = key;
    findLibraryRoot();
}

void SidebarSections::findLibraryRoot() {
    if (!m_pModel || m_libraryRootKey.isEmpty() || !m_pLibraryBreadcrumb) {
        return;
    }
    if (m_pLibraryBreadcrumb->rootIndex().isValid()) {
        return;
    }
    for (int row = 0; row < m_pModel->rowCount(); ++row) {
        const QModelIndex index = m_pModel->index(row, 0);
        if (m_keyFunction(index) == m_libraryRootKey) {
            m_pLibraryBreadcrumb->setRootIndex(index);
            emit sectionsChanged();
            return;
        }
    }
}

void SidebarSections::setLibraryHeaderShown(bool shown) {
    m_libraryHeaderShown = shown;
}

bool SidebarSections::libraryHeaderShown() const {
    return m_libraryHeaderShown;
}
// End of AI-generated text.

void SidebarSections::setStickParentKey(const QString& key) {
    m_stickParentKey = key;
    if (m_pLibraryBreadcrumb) {
        m_pLibraryBreadcrumb->setHiddenKeys(key.isEmpty() ? QStringList() : QStringList{key});
    }
    m_stickParent = findStickParent();
    rebuildSticks();
}

QModelIndex SidebarSections::findStickParent() const {
    if (!m_pModel || m_stickParentKey.isEmpty()) {
        return QModelIndex();
    }
    for (int row = 0; row < m_pModel->rowCount(); ++row) {
        const QModelIndex index = m_pModel->index(row, 0);
        if (m_keyFunction(index) == m_stickParentKey) {
            return index;
        }
    }
    return QModelIndex();
}

int SidebarSections::stickIndexOfKey(const QString& key) const {
    for (int i = 0; i < m_sticks.size(); ++i) {
        if (m_sticks[i].key == key) {
            return i;
        }
    }
    return -1;
}

void SidebarSections::rebuildSticks() {
    QList<StickSection> sticks;
    if (m_pModel && m_stickParent.isValid()) {
        const int rowCount = m_pModel->rowCount(m_stickParent);
        for (int row = 0; row < rowCount; ++row) {
            const QModelIndex stickRow = m_pModel->index(row, 0, m_stickParent);
            StickSection section;
            section.key = m_keyFunction(stickRow);
            section.label = stickRow.data(Qt::DisplayRole).toString();
            section.root = stickRow;
            const int old = stickIndexOfKey(section.key);
            if (old >= 0) {
                section.pBreadcrumb = m_sticks[old].pBreadcrumb;
                m_sticks[old].pBreadcrumb = nullptr;
                section.pBreadcrumb->setRootLabel(section.label);
                if (section.pBreadcrumb->rootIndex() != stickRow &&
                        section.pBreadcrumb->rootIndex().isValid()) {
                    section.pBreadcrumb->setRootIndex(stickRow);
                }
            }
            sticks.append(section);
        }
    }
    // The breadcrumbs of sticks that are gone.
    for (const auto& gone : std::as_const(m_sticks)) {
        if (gone.pBreadcrumb) {
            gone.pBreadcrumb->disconnect(this);
            gone.pBreadcrumb->deleteLater();
        }
    }
    m_sticks = sticks;
    // A new stick: its breadcrumb is made after the list is set, so that its
    // signals see the new list.
    for (auto& section : m_sticks) {
        if (!section.pBreadcrumb) {
            section.pBreadcrumb = new SidebarBreadcrumb(
                    m_pModel, section.label, m_keyFunction, this);
            section.pBreadcrumb->setRootIndex(section.root);
        }
    }
    emit sectionsChanged();
    checkOpenSection();
}

void SidebarSections::checkOpenSection() {
    const int section = openSection();
    if (section < 0) {
        m_openKey.clear();
    }
    if (section != m_lastOpenSection) {
        m_lastOpenSection = section;
        emit openSectionChanged(section);
    }
}

int SidebarSections::count() const {
    return 1 + static_cast<int>(m_sticks.size());
}

bool SidebarSections::isLibrary(int section) const {
    return section == 0;
}

QString SidebarSections::label(int section) const {
    if (section == 0) {
        return m_libraryLabel;
    }
    if (section > 0 && section <= m_sticks.size()) {
        return m_sticks[section - 1].label;
    }
    return QString();
}

QString SidebarSections::key(int section) const {
    if (section > 0 && section <= m_sticks.size()) {
        return m_sticks[section - 1].key;
    }
    return QString();
}

QModelIndex SidebarSections::rootIndex(int section) const {
    if (section > 0 && section <= m_sticks.size()) {
        return m_sticks[section - 1].root;
    }
    return QModelIndex();
}

SidebarBreadcrumb* SidebarSections::breadcrumb(int section) const {
    if (section == 0) {
        return m_pLibraryBreadcrumb;
    }
    if (section > 0 && section <= m_sticks.size()) {
        return m_sticks[section - 1].pBreadcrumb;
    }
    return nullptr;
}

int SidebarSections::sectionOf(const QModelIndex& index) const {
    if (!index.isValid() || index.model() != m_pModel) {
        return -1;
    }
    if (m_stickParent.isValid()) {
        if (index == m_stickParent) {
            return -1;
        }
        QModelIndex child = index;
        QModelIndex parent = SidebarPath::parentOf(child);
        while (parent.isValid()) {
            if (parent == m_stickParent) {
                for (int i = 0; i < m_sticks.size(); ++i) {
                    if (m_sticks[i].root == child) {
                        return i + 1;
                    }
                }
                return -1;
            }
            child = parent;
            parent = SidebarPath::parentOf(child);
        }
    }
    return m_pLibraryBreadcrumb ? 0 : -1;
}

int SidebarSections::openSection() const {
    if (m_openKey.isEmpty()) {
        return -1;
    }
    if (m_openKey == kLibraryKey) {
        return 0;
    }
    const int stick = stickIndexOfKey(m_openKey);
    return stick < 0 ? -1 : stick + 1;
}

void SidebarSections::open(int section) {
    if (section < 0 || section >= count()) {
        return;
    }
    m_openKey = section == 0 ? kLibraryKey : m_sticks[section - 1].key;
    checkOpenSection();
}

void SidebarSections::closeToOverview() {
    m_openKey.clear();
    checkOpenSection();
}

void SidebarSections::activateHeader(int section) {
    if (section < 0 || section >= count()) {
        return;
    }
    if (section == openSection()) {
        breadcrumb(section)->popTo(0);
    } else {
        open(section);
    }
}

bool SidebarSections::selectIndex(const QModelIndex& index) {
    const int section = sectionOf(index);
    if (section < 0) {
        return false;
    }
    open(section);
    SidebarBreadcrumb* pBreadcrumb = breadcrumb(section);
    // An item of the open level stays in its level (a feature that selects
    // its own root at the start does not drill in).
    if (!pBreadcrumb->levelRows().contains(QPersistentModelIndex(index))) {
        pBreadcrumb->setPath(index);
    }
    m_selected = index;
    m_selectedPath = SidebarPath::fromIndex(index, QModelIndex(), m_keyFunction);
    emit selectionChanged();
    return true;
}

QModelIndex SidebarSections::selectedIndex() const {
    // AI-generated (Claude Code). Start of AI-generated text.
    // A feature that makes its rows again (a playlist deleted) drops the
    // persistent index: find the item again by its path.
    if (!m_selected.isValid() && !m_selectedPath.isEmpty()) {
        int depth = 0;
        const QModelIndex found =
                m_selectedPath.resolve(*m_pModel, QModelIndex(), m_keyFunction, &depth);
        if (depth == m_selectedPath.depth() && found.isValid()) {
            return found;
        }
        return QModelIndex();
    }
    // End of AI-generated text.
    return m_selected;
}

// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
// Slice 7b: the saved place of the sidebar.
QString SidebarSections::libraryKey() {
    return kLibraryKey;
}

SidebarState SidebarSections::state() const {
    SidebarState state;
    const int section = openSection();
    SidebarBreadcrumb* pBreadcrumb = breadcrumb(section);
    if (section < 0 || !pBreadcrumb) {
        return state; // the overview
    }
    state.sectionKey = section == 0 ? kLibraryKey : key(section);
    const QModelIndex sectionRoot = section == 0 ? QModelIndex() : rootIndex(section);
    if (selectedRow() >= 0) {
        state.path = SidebarPath::fromIndex(selectedIndex(), sectionRoot, m_keyFunction);
    } else if (pBreadcrumb->depth() > 0 && pBreadcrumb->levelParent().isValid()) {
        // The open level itself (on the "More" level: the section root).
        state.path = SidebarPath::fromIndex(
                pBreadcrumb->levelParent(), sectionRoot, m_keyFunction);
    }
    return state;
}

QModelIndex SidebarSections::restoreState(const SidebarState& state, const QStringList& stopKeys) {
    if (state.sectionKey != kLibraryKey || !m_pModel || !m_pLibraryBreadcrumb) {
        // A stick or an unknown key: the overview. A stick is not opened at
        // start, also when its row is there, so nothing reads it.
        closeToOverview();
        return QModelIndex();
    }
    // A step with a stop key ends the path: nothing below it is opened.
    QList<SidebarPathStep> steps;
    bool stopped = false;
    for (const auto& step : state.path.steps()) {
        steps.append(step);
        if (stopKeys.contains(step.key)) {
            stopped = true;
            break;
        }
    }
    const SidebarPath path(steps);
    int depth = 0;
    const QModelIndex found = path.resolve(*m_pModel, QModelIndex(), m_keyFunction, &depth);
    open(0);
    if (depth > 0 && found.isValid()) {
        const bool hasChildren = m_pModel->hasChildren(found);
        if (depth == path.depth() && !stopped && !hasChildren) {
            // The saved list: its level opens and it is selected.
            selectIndex(found);
            return found;
        }
        if (hasChildren) {
            // A folder or a stop item opens as the level.
            m_pLibraryBreadcrumb->setPath(found);
        } else {
            // A list short of the saved depth: its parent level.
            const QModelIndex parent = SidebarPath::parentOf(found);
            if (parent.isValid()) {
                m_pLibraryBreadcrumb->setPath(parent);
            } else {
                m_pLibraryBreadcrumb->popTo(0);
            }
        }
    } else {
        m_pLibraryBreadcrumb->popTo(0);
    }
    // Nothing is selected in the restored level.
    const bool hadSelection = m_selected.isValid() || !m_selectedPath.isEmpty();
    m_selected = QPersistentModelIndex();
    m_selectedPath = SidebarPath();
    if (hadSelection) {
        emit selectionChanged();
    }
    return QModelIndex();
}
// End of AI-generated text.

int SidebarSections::selectedRow() const {
    const int section = openSection();
    if (section < 0 || !m_selected.isValid()) {
        return -1;
    }
    const auto rows = breadcrumb(section)->levelRows();
    return static_cast<int>(rows.indexOf(m_selected));
}

void SidebarSections::slotModelAboutToBeReset() {
    if (m_selected.isValid()) {
        m_selectedPath = SidebarPath::fromIndex(m_selected, QModelIndex(), m_keyFunction);
    }
}

void SidebarSections::slotModelReset() {
    m_stickParent = findStickParent();
    // The stick rows are found by key; each breadcrumb finds its own root.
    QList<StickSection> sticks;
    if (m_stickParent.isValid()) {
        const int rowCount = m_pModel->rowCount(m_stickParent);
        for (int row = 0; row < rowCount; ++row) {
            const QModelIndex stickRow = m_pModel->index(row, 0, m_stickParent);
            StickSection section;
            section.key = m_keyFunction(stickRow);
            section.label = stickRow.data(Qt::DisplayRole).toString();
            section.root = stickRow;
            const int old = stickIndexOfKey(section.key);
            if (old >= 0) {
                section.pBreadcrumb = m_sticks[old].pBreadcrumb;
                m_sticks[old].pBreadcrumb = nullptr;
            }
            sticks.append(section);
        }
    }
    for (const auto& gone : std::as_const(m_sticks)) {
        if (gone.pBreadcrumb) {
            gone.pBreadcrumb->disconnect(this);
            gone.pBreadcrumb->deleteLater();
        }
    }
    m_sticks = sticks;
    for (auto& section : m_sticks) {
        if (!section.pBreadcrumb) {
            section.pBreadcrumb = new SidebarBreadcrumb(
                    m_pModel, section.label, m_keyFunction, this);
            section.pBreadcrumb->setRootIndex(section.root);
        } else {
            section.pBreadcrumb->setRootLabel(section.label);
        }
    }
    // The selection.
    m_selected = QPersistentModelIndex();
    if (!m_selectedPath.isEmpty()) {
        int depth = 0;
        const QModelIndex found = m_selectedPath.resolve(
                *m_pModel, QModelIndex(), m_keyFunction, &depth);
        if (depth == m_selectedPath.depth() && found.isValid()) {
            m_selected = found;
        } else {
            m_selectedPath = SidebarPath();
        }
    }
    findLibraryRoot();
    emit sectionsChanged();
    checkOpenSection();
    emit selectionChanged();
}

void SidebarSections::slotRowsInserted(const QModelIndex& parent) {
    // The feature item of a page root can come after the start.
    findLibraryRoot();
    if (!m_stickParent.isValid()) {
        // The stick parent can come later (a feature added after the start).
        const QModelIndex stickParent = findStickParent();
        if (stickParent.isValid()) {
            m_stickParent = stickParent;
            rebuildSticks();
        }
        return;
    }
    if (parent == m_stickParent) {
        rebuildSticks();
    }
}

void SidebarSections::slotRowsRemoved(const QModelIndex& parent) {
    if (!m_stickParent.isValid()) {
        if (!m_sticks.isEmpty()) {
            rebuildSticks();
        }
        return;
    }
    if (parent == m_stickParent) {
        rebuildSticks();
    }
}

void SidebarSections::slotDataChanged(
        const QModelIndex& topLeft, const QModelIndex& bottomRight) {
    if (!m_stickParent.isValid() || topLeft.parent() != m_stickParent) {
        return;
    }
    bool changed = false;
    for (auto& section : m_sticks) {
        const int row = section.root.row();
        if (row < topLeft.row() || row > bottomRight.row()) {
            continue;
        }
        const QString label = section.root.data(Qt::DisplayRole).toString();
        if (label != section.label) {
            section.label = label;
            section.pBreadcrumb->setRootLabel(label);
            changed = true;
        }
    }
    if (changed) {
        emit sectionsChanged();
    }
}

bool SidebarSections::openItem(const QModelIndex& index) {
    const int section = sectionOf(index);
    if (section < 0) {
        return false;
    }
    open(section);
    SidebarBreadcrumb* pBreadcrumb = breadcrumb(section);
    if (index == rootIndex(section)) {
        // A stick row: the root level of its section.
        pBreadcrumb->popTo(0);
    } else {
        // A folder opens as a level; a list opens the level that shows it.
        pBreadcrumb->setPath(index);
    }
    m_selected = index;
    m_selectedPath = SidebarPath::fromIndex(index, QModelIndex(), m_keyFunction);
    emit selectionChanged();
    return true;
}

// End of AI-generated text.
