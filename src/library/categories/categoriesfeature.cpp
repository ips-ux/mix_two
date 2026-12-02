// AI-generated (Claude Code). Start of AI-generated text.
#include "library/categories/categoriesfeature.h"

#include <QIcon>
#include <QPixmap>

#include "control/controlproxy.h"
#include "library/categories/categorieslist.h"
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
    // Label > tracks.
    if (categoryKey == QLatin1String("label")) {
        return {CategoryField::Label};
    }
    return {};
}

const QString kByTagKey = QStringLiteral("bytag");
const QString kByTagClassicKey = QStringLiteral("bytagclassic");
const QString kTagPrefix = QStringLiteral("tag:");
const QString kLevelPrefix = QStringLiteral("level:");
const QString kMatchPrefix = QStringLiteral("match:");
const QString kClearKey = QStringLiteral("clear");

/// The ID after `prefix` in an item key ("tag:12" -> 12); -1 for another key.
int idOf(const QString& key, const QString& prefix) {
    if (!key.startsWith(prefix)) {
        return -1;
    }
    bool ok = false;
    const int id = key.mid(prefix.size()).toInt(&ok);
    return ok ? id : -1;
}

/// An item key with an ID ("tag:12").
QString itemKey(const QString& prefix, int id) {
    return prefix + QString::number(id);
}

QString matchLabel(TagMatch match) {
    return match == TagMatch::Any ? QObject::tr("Match: OR") : QObject::tr("Match: AND");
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

QVariant CategoriesTreeModel::data(const QModelIndex& index, int role) const {
    if (role == Qt::CheckStateRole) {
        return m_checkState ? m_checkState(index) : QVariant();
    }
    if (role == kStaysInSidebarRole) {
        // By Tag (Classic): Match and Clear act in place, as the tags do.
        if (!index.isValid()) {
            return false;
        }
        const QList<const TreeItem*> chain = chainOf(getItem(index));
        if (chain.size() != 3 || chain.first()->getData().toString() != kByTagClassicKey) {
            return false;
        }
        const QString key = chain.last()->getData().toString();
        return key == kClearKey || key.startsWith(kMatchPrefix);
    }
    return TreeItemModel::data(index, role);
}

bool CategoriesTreeModel::setData(const QModelIndex& index, const QVariant& value, int role) {
    if (role == Qt::CheckStateRole) {
        return m_setCheck &&
                m_setCheck(index, value.toInt() == static_cast<int>(Qt::Checked));
    }
    return TreeItemModel::setData(index, value, role);
}

void CategoriesTreeModel::setCheckFunctions(
        CheckStateFunction checkState, SetCheckFunction setCheck) {
    m_checkState = std::move(checkState);
    m_setCheck = std::move(setCheck);
}

Qt::ItemFlags CategoriesTreeModel::flags(const QModelIndex& index) const {
    Qt::ItemFlags itemFlags = TreeItemModel::flags(index);
    if (index.isValid() && m_checkState && m_checkState(index).isValid()) {
        itemFlags |= Qt::ItemIsUserCheckable;
    }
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
            {kByTagClassicKey, tr("By Tag (Classic)"), true},
            {kByTagKey, tr("By Tag"), true},
            {QStringLiteral("artist"), tr("Artist"), true},
            {QStringLiteral("album"), tr("Album"), true},
            {QStringLiteral("genre"), tr("Genre"), true},
            {QStringLiteral("key"), tr("Key"), true},
            {QStringLiteral("bpm"), tr("BPM"), true},
            {QStringLiteral("rating"), tr("Rating"), true},
            {QStringLiteral("colour"), tr("Colour"), true},
            {QStringLiteral("year"), tr("Year"), true},
            {QStringLiteral("label"), tr("Label"), true},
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
    reloadCategoriesList();
    m_tagDao.initialize(database);
    m_pSidebarModel->setCheckFunctions(
            [this](const QModelIndex& index) -> QVariant {
                const int tagId = classicTagIdOf(index);
                if (tagId < 0) {
                    return QVariant();
                }
                return static_cast<int>(isTagTicked(tagId) ? Qt::Checked : Qt::Unchecked);
            },
            [this](const QModelIndex& index, bool ticked) {
                const int tagId = classicTagIdOf(index);
                if (tagId < 0) {
                    return false;
                }
                setTagTicked(tagId, ticked);
                return true;
            });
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
    if (!chain.isEmpty() && chain.first()->getData().toString() == kByTagClassicKey) {
        return tickFilter();
    }
    if (chain.size() < 2) {
        return filter;
    }
    if (chain.first()->getData().toString() == kByTagKey) {
        // One step per tag from level 1 down to the item.
        for (int i = 1; i < chain.size(); ++i) {
            const int tagId = idOf(chain[i]->getData().toString(), kTagPrefix);
            if (tagId >= 0) {
                filter.appendTag(tagId);
            }
        }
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
    const int depth = static_cast<int>(chain.size()) - 1; // 0 = the category
    const QString categoryKey = chain.first()->getData().toString();
    if (categoryKey == kByTagKey) {
        activateByTag(index, depth);
        return;
    }
    if (categoryKey == kByTagClassicKey) {
        activateByTagClassic(index, depth);
        return;
    }
    const QList<CategoryField> fields = levelFieldsOf(categoryKey);
    const DrillFilter filter = drillFilterOf(index);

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

void CategoriesFeature::reloadCategoriesList() {
    // The shown categories in the DJ's order. A new root item resets the
    // model, so the drill-in list and the knob order follow.
    std::unique_ptr<TreeItem> pRoot = TreeItem::newRoot(this);
    QStringList disabledKeys;
    for (const auto& entry : entries()) {
        if (!entry.enabled) {
            disabledKeys.append(entry.key);
        }
    }
    for (const auto& item : mixxx::categories::loadList(m_pConfig)) {
        if (item.shown) {
            pRoot->appendChild(item.label, item.key);
        }
    }
    m_pSidebarModel->setDisabledKeys(disabledKeys);
    m_pSidebarModel->setRootItem(std::move(pRoot));
}

KeyUtils::KeyNotation CategoriesFeature::keyNotation() const {
    // The notation of the Key column, read at each pick so that a change in
    // the preferences shows on the next one.
    const KeyUtils::KeyNotation notation =
            KeyUtils::keyNotationFromNumericValue(m_pKeyNotation->get());
    return notation == KeyUtils::KeyNotation::Invalid ? KeyUtils::KeyNotation::OpenKey
                                                      : notation;
}

void CategoriesFeature::setChildren(
        const QModelIndex& parent, std::vector<std::unique_ptr<TreeItem>> rows) {
    if (m_pSidebarModel->rowCount(parent) > 0) {
        m_pSidebarModel->removeRows(0, m_pSidebarModel->rowCount(parent), parent);
    }
    if (!rows.empty()) {
        m_pSidebarModel->insertTreeItemRows(std::move(rows), 0, parent);
    }
}

void CategoriesFeature::activateByTag(const QModelIndex& index, int depth) {
    const DrillFilter filter = drillFilterOf(index);
    // The next level is the one after the level of the picked tag; a level
    // with no tag in these tracks is skipped. No "(no tag)" item.
    int nextPosition = 0;
    if (depth > 0) {
        nextPosition = -1;
        const int tagId = idOf(m_pSidebarModel->getItem(index)->getData().toString(), kTagPrefix);
        const std::optional<Tag> tag = m_tagDao.tag(tagId);
        if (tag) {
            const std::optional<TagLevel> level = m_tagDao.level(tag->levelId);
            if (level) {
                nextPosition = level->position + 1;
            }
        }
    }
    std::vector<std::unique_ptr<TreeItem>> rows;
    if (nextPosition >= 0) {
        const TagLevelValues values = nextTagLevel(m_database, nextPosition, filter);
        rows.reserve(values.tags.size());
        for (const auto& tag : values.tags) {
            rows.push_back(std::make_unique<TreeItem>(
                    tag.name, itemKey(kTagPrefix, tag.id)));
        }
    }
    const QPersistentModelIndex parent(index);
    setChildren(parent, std::move(rows));

    m_currentFilter = filter;
    emit drillFilterChanged(m_currentFilter);
    showTracks();
}

void CategoriesFeature::activateByTagClassic(const QModelIndex& index, int depth) {
    const QPersistentModelIndex parent(index);
    const QString key = m_pSidebarModel->getItem(index)->getData().toString();
    if (depth == 0) {
        // The categories that have one or more tags in the editor.
        std::vector<std::unique_ptr<TreeItem>> rows;
        QSet<int> tagIds;
        for (const auto& level : m_tagDao.levels()) {
            const QList<Tag> tags = m_tagDao.tags(level.id);
            for (const auto& tag : tags) {
                tagIds.insert(tag.id);
            }
            if (!tags.isEmpty()) {
                rows.push_back(std::make_unique<TreeItem>(
                        level.name, itemKey(kLevelPrefix, level.id)));
            }
        }
        // A tick of a tag that the editor deleted goes.
        m_tickedTags.intersect(tagIds);
        setChildren(parent, std::move(rows));
    } else if (depth == 1) {
        // The switch, Clear, then every tag of the category in the editor's
        // order (as the My Tag list of rekordbox).
        const int levelId = idOf(key, kLevelPrefix);
        std::vector<std::unique_ptr<TreeItem>> rows;
        rows.push_back(std::make_unique<TreeItem>(
                matchLabel(levelMatch(levelId)), itemKey(kMatchPrefix, levelId)));
        rows.push_back(std::make_unique<TreeItem>(tr("Clear"), kClearKey));
        for (const auto& tag : m_tagDao.tags(levelId)) {
            rows.push_back(std::make_unique<TreeItem>(
                    tag.name, itemKey(kTagPrefix, tag.id)));
        }
        setChildren(parent, std::move(rows));
    } else {
        // A press on a row of a category: it changes the ticks or the
        // switch; the rows stay.
        const int matchLevelId = idOf(key, kMatchPrefix);
        const int tagId = idOf(key, kTagPrefix);
        if (matchLevelId >= 0) {
            setLevelMatch(matchLevelId,
                    levelMatch(matchLevelId) == TagMatch::All ? TagMatch::Any : TagMatch::All);
        } else if (key == kClearKey) {
            clearTicks();
        } else if (tagId >= 0) {
            setTagTicked(tagId, !isTagTicked(tagId));
        }
        return; // the setters show the tracks
    }
    applyTicks();
}

int CategoriesFeature::classicTagIdOf(const QModelIndex& index) const {
    if (!index.isValid() || index.model() != m_pSidebarModel) {
        return -1;
    }
    const QList<const TreeItem*> chain = chainOf(m_pSidebarModel->getItem(index));
    if (chain.size() != 3 || chain.first()->getData().toString() != kByTagClassicKey) {
        return -1;
    }
    return idOf(chain.last()->getData().toString(), kTagPrefix);
}

bool CategoriesFeature::isTagTicked(int tagId) const {
    return m_tickedTags.contains(tagId);
}

void CategoriesFeature::setTagTicked(int tagId, bool ticked) {
    if (ticked) {
        m_tickedTags.insert(tagId);
    } else {
        m_tickedTags.remove(tagId);
    }
    refreshClassicRows();
    applyTicks();
}

TagMatch CategoriesFeature::levelMatch(int levelId) const {
    return m_levelMatch.value(levelId, TagMatch::All);
}

void CategoriesFeature::setLevelMatch(int levelId, TagMatch match) {
    m_levelMatch.insert(levelId, match);
    refreshClassicRows();
    applyTicks();
}

void CategoriesFeature::clearTicks() {
    // Every category, as the reset of rekordbox; the switches stay.
    m_tickedTags.clear();
    refreshClassicRows();
    applyTicks();
}

DrillFilter CategoriesFeature::tickFilter() const {
    DrillFilter filter;
    if (m_tickedTags.isEmpty()) {
        // No tick: no tag filter, every track shows.
        return filter;
    }
    for (const auto& level : m_tagDao.levels()) {
        QList<int> tagIds;
        for (const auto& tag : m_tagDao.tags(level.id)) {
            if (m_tickedTags.contains(tag.id)) {
                tagIds.append(tag.id);
            }
        }
        filter.addTagGroup(tagIds, levelMatch(level.id));
    }
    return filter;
}

void CategoriesFeature::applyTicks() {
    m_currentFilter = tickFilter();
    emit drillFilterChanged(m_currentFilter);
    showTracks();
}

void CategoriesFeature::refreshClassicRows() {
    // The Classic item, its categories, and their rows.
    QModelIndex classic;
    for (int row = 0; row < m_pSidebarModel->rowCount(); ++row) {
        const QModelIndex top = m_pSidebarModel->index(row, 0);
        if (m_pSidebarModel->getItem(top)->getData().toString() == kByTagClassicKey) {
            classic = top;
            break;
        }
    }
    if (!classic.isValid()) {
        return;
    }
    for (int row = 0; row < m_pSidebarModel->rowCount(classic); ++row) {
        const QModelIndex category = m_pSidebarModel->index(row, 0, classic);
        for (int childRow = 0; childRow < m_pSidebarModel->rowCount(category); ++childRow) {
            const QModelIndex item = m_pSidebarModel->index(childRow, 0, category);
            TreeItem* pItem = m_pSidebarModel->getItem(item);
            const int levelId = idOf(pItem->getData().toString(), kMatchPrefix);
            if (levelId >= 0) {
                pItem->setLabel(matchLabel(levelMatch(levelId)));
            }
            m_pSidebarModel->triggerRepaint(item);
        }
    }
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
