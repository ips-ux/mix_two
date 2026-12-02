// AI-generated (Claude Code). Start of AI-generated text.
#include "library/categories/categoriesfeature.h"

#include <QIcon>
#include <QPixmap>

#include "control/controlproxy.h"
#include "library/library.h"
#include "library/library_prefs.h"
#include "library/librarytablemodel.h"
#include "library/treeitem.h"
#include "library/rekordbox/devicelibraryplusmapping.h"
#include "moc_categoriesfeature.cpp"

const QString CategoriesFeature::kEditorViewName = QStringLiteral("TAGSEDITOR");

namespace {

/// The fields of the levels below a category: the first level lists the
/// values of the first field, a value of it lists the values of the next.
QList<CategoryField> levelFieldsOf(const QString& categoryKey) {
    if (categoryKey == QLatin1String("artist")) {
        return {CategoryField::Artist, CategoryField::Album};
    }
    if (categoryKey == QLatin1String("album")) {
        return {CategoryField::Album};
    }
    if (categoryKey == QLatin1String("genre")) {
        return {CategoryField::Genre, CategoryField::Artist};
    }
    // The number categories: one value level, then the tracks.
    if (categoryKey == QLatin1String("key")) {
        return {CategoryField::Key};
    }
    if (categoryKey == QLatin1String("bpm")) {
        return {CategoryField::Bpm};
    }
    if (categoryKey == QLatin1String("rating")) {
        return {CategoryField::Rating};
    }
    if (categoryKey == QLatin1String("colour")) {
        return {CategoryField::Colour};
    }
    if (categoryKey == QLatin1String("year")) {
        return {CategoryField::Year};
    }
    return {};
}

/// The item chain from the category (level 1) down to `pItem`, without the
/// invisible root item.
QList<const TreeItem*> chainOf(const TreeItem* pItem) {
    QList<const TreeItem*> chain;
    for (; pItem && pItem->hasParent(); pItem = pItem->parent()) {
        chain.prepend(pItem);
    }
    return chain;
}

} // namespace

CategoriesTreeModel::CategoriesTreeModel(QObject* pParent)
        : TreeItemModel(pParent) {
}

Qt::ItemFlags CategoriesTreeModel::flags(const QModelIndex& index) const {
    Qt::ItemFlags itemFlags = TreeItemModel::flags(index);
    if (!index.isValid() || m_disabledKeys.isEmpty()) {
        return itemFlags;
    }
    // The category of the item (its first level ancestor).
    const QList<const TreeItem*> chain = chainOf(getItem(index));
    if (!chain.isEmpty() && m_disabledKeys.contains(chain.first()->getData().toString())) {
        itemFlags &= ~Qt::ItemIsEnabled;
    }
    return itemFlags;
}

void CategoriesTreeModel::setDisabledKeys(const QStringList& keys) {
    m_disabledKeys = keys;
}

QList<CategoriesFeature::Entry> CategoriesFeature::entries() {
    return {
            {QStringLiteral("artist"), tr("Artist"), true},
            {QStringLiteral("album"), tr("Album"), true},
            {QStringLiteral("genre"), tr("Genre"), true},
            {QStringLiteral("bytagclassic"), tr("By Tag (Classic)"), false},
            {QStringLiteral("bytag"), tr("By Tag"), false},
            {QStringLiteral("key"), tr("Key"), true},
            {QStringLiteral("bpm"), tr("BPM"), true},
            {QStringLiteral("rating"), tr("Rating"), true},
            {QStringLiteral("colour"), tr("Colour"), true},
            {QStringLiteral("year"), tr("Year"), true},
    };
}

CategoriesFeature::CategoriesFeature(Library* pLibrary,
        UserSettingsPointer pConfig,
        const QSqlDatabase& database)
        : LibraryFeature(pLibrary, pConfig, QStringLiteral("categories")),
          m_database(database),
          m_pSidebarModel(make_parented<CategoriesTreeModel>(this)),
          m_pKeyNotation(make_parented<ControlProxy>(
                  mixxx::library::prefs::kKeyNotationConfigKey,
                  this,
                  ControlFlag::NoAssertIfMissing)) {
    std::unique_ptr<TreeItem> pRoot = TreeItem::newRoot(this);
    QStringList disabledKeys;
    for (const auto& entry : entries()) {
        pRoot->appendChild(entry.label, entry.key);
        if (!entry.enabled) {
            disabledKeys.append(entry.key);
        }
    }
    m_pSidebarModel->setDisabledKeys(disabledKeys);
    m_pSidebarModel->setRootItem(std::move(pRoot));
}

QVariant CategoriesFeature::title() {
    return tr("Categories");
}

TreeItemModel* CategoriesFeature::sidebarModel() const {
    return m_pSidebarModel;
}

QModelIndex CategoriesFeature::sourceIndexOf(const QModelIndex& index) const {
    if (!index.isValid()) {
        return QModelIndex();
    }
    if (index.model() == m_pSidebarModel) {
        return index;
    }
    // An index of the SidebarModel (the widget and the knob use it): its
    // internal pointer is the tree item. The feature root of the SidebarModel
    // has the SidebarModel as its pointer.
    if (index.internalPointer() == static_cast<const void*>(index.model())) {
        return QModelIndex();
    }
    const auto* pItem = static_cast<const TreeItem*>(index.internalPointer());
    if (!pItem || pItem->feature() != this) {
        return QModelIndex();
    }
    QList<int> rows;
    for (; pItem && pItem->hasParent(); pItem = pItem->parent()) {
        rows.prepend(pItem->parentRow());
    }
    QModelIndex source;
    for (int row : std::as_const(rows)) {
        source = m_pSidebarModel->index(row, 0, source);
    }
    return source;
}

DrillFilter CategoriesFeature::drillFilterOf(const QModelIndex& anyIndex) const {
    DrillFilter filter;
    const QModelIndex index = sourceIndexOf(anyIndex);
    if (!index.isValid()) {
        return filter;
    }
    const QList<const TreeItem*> chain = chainOf(m_pSidebarModel->getItem(index));
    if (chain.size() < 2) {
        return filter;
    }
    const QList<CategoryField> fields = levelFieldsOf(chain.first()->getData().toString());
    for (int i = 1; i < chain.size() && i - 1 < fields.size(); ++i) {
        filter.append(fields[i - 1], chain[i]->getData().toString());
    }
    return filter;
}

void CategoriesFeature::activate() {
    emit switchToView(kEditorViewName);
    emit disableSearch();
    emit enableCoverArtDisplay(false);
}

void CategoriesFeature::activateChild(const QModelIndex& anyIndex) {
    // The widget gives an index of the SidebarModel, the tests one of the
    // feature model: both go to the item of the feature model.
    const QModelIndex index = sourceIndexOf(anyIndex);
    if (!index.isValid() || !(m_pSidebarModel->flags(index) & Qt::ItemIsEnabled)) {
        return;
    }
    const QList<const TreeItem*> chain = chainOf(m_pSidebarModel->getItem(index));
    if (chain.isEmpty()) {
        return;
    }
    const QList<CategoryField> fields = levelFieldsOf(chain.first()->getData().toString());
    const DrillFilter filter = drillFilterOf(index);
    const int depth = static_cast<int>(chain.size()) - 1; // 0 = the category

    // The values of the next level, made again on each pick so that a
    // library change shows.
    const QPersistentModelIndex parent(index);
    if (m_pSidebarModel->rowCount(parent) > 0) {
        m_pSidebarModel->removeRows(0, m_pSidebarModel->rowCount(parent), parent);
    }
    if (depth < fields.size()) {
        std::vector<std::unique_ptr<TreeItem>> rows;
        const CategoryField field = fields[depth];
        const KeyUtils::KeyNotation notation = keyNotation();
        const QList<CategoryValue> values =
                categoryValues(m_database, field, filter, notation);
        rows.reserve(values.size());
        for (const auto& value : values) {
            auto pItem = std::make_unique<TreeItem>(
                    categoryValueLabel(field, value.value, notation), value.value);
            if (field == CategoryField::Colour && !value.value.isEmpty()) {
                // A swatch of the rekordbox colour.
                const auto rgb = mixxx::rekordbox::dlpColorRgb(value.value.toInt());
                if (rgb) {
                    QPixmap swatch(16, 16);
                    swatch.fill(QColor::fromRgb(*rgb));
                    pItem->setIcon(QIcon(swatch));
                }
            }
            rows.push_back(std::move(pItem));
        }
        m_pSidebarModel->insertTreeItemRows(std::move(rows), 0, parent);
    }

    m_currentFilter = filter;
    emit drillFilterChanged(m_currentFilter);
    showTracks();
}

KeyUtils::KeyNotation CategoriesFeature::keyNotation() const {
    // The notation of the Key column, read at each pick so that a change in
    // the preferences shows on the next one.
    const KeyUtils::KeyNotation notation =
            KeyUtils::keyNotationFromNumericValue(m_pKeyNotation->get());
    return notation == KeyUtils::KeyNotation::Invalid ? KeyUtils::KeyNotation::OpenKey
                                                      : notation;
}

void CategoriesFeature::showTracks() {
    if (!m_pLibrary) {
        return;
    }
    if (!m_pTrackModel) {
        m_pTrackModel = new LibraryTableModel(this,
                m_pLibrary->trackCollectionManager(),
                "mixxx.db.model.categories");
        m_pTrackModel->setTableModel();
    }
    m_pTrackModel->setDrillFilter(m_currentFilter);
    m_pTrackModel->select();
    emit saveModelState();
    emit showTrackModel(m_pTrackModel);
    emit enableCoverArtDisplay(true);
    emit restoreSearch(m_pTrackModel->currentSearch());
}

// End of AI-generated text.
