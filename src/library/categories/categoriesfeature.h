#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The Categories page of the drill-in sidebar: one feature with its own
// sidebar model (it is not in the Library sidebar). Selecting Categories shows
// the categories editor in the track list area; a category shows its values
// as a level; a value filters the library tracks (the drill filter).

#include <QHash>
#include <QList>
#include <QSet>
#include <QSqlDatabase>
#include <QString>
#include <functional>

#include "library/categories/drillfilter.h"
#include "library/dao/tagdao.h"
#include "library/libraryfeature.h"
#include "library/treeitemmodel.h"
#include "preferences/usersettings.h"
#include "util/parented_ptr.h"

class LibraryTableModel;

class ControlProxy;

/// The sidebar model of the Categories feature: a category that comes in a
/// later update is shown but not enabled; a tick item (a By Tag (Classic)
/// tag) has a check box.
class CategoriesTreeModel : public TreeItemModel {
    Q_OBJECT
  public:
    /// The check state of an item; an invalid value for an item that is not
    /// a tick item.
    using CheckStateFunction = std::function<QVariant(const QModelIndex&)>;
    /// Sets the tick of a tick item; false for another item.
    using SetCheckFunction = std::function<bool(const QModelIndex&, bool)>;

    explicit CategoriesTreeModel(QObject* pParent = nullptr);
    QVariant data(const QModelIndex& index, int role) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    bool setData(const QModelIndex& index,
            const QVariant& value,
            int role = Qt::EditRole) override;
    void setDisabledKeys(const QStringList& keys);
    void setCheckFunctions(CheckStateFunction checkState, SetCheckFunction setCheck);

  private:
    QStringList m_disabledKeys;
    CheckStateFunction m_checkState;
    SetCheckFunction m_setCheck;
};

class CategoriesFeature final : public LibraryFeature {
    Q_OBJECT
  public:
    /// The name of the categories editor view in the track list area.
    static const QString kEditorViewName;

    struct Entry {
        QString key;
        QString label;
        bool enabled = false;
    };
    /// The categories of the first level, in their order.
    static QList<Entry> entries();

    CategoriesFeature(Library* pLibrary,
            UserSettingsPointer pConfig,
            const QSqlDatabase& database);
    ~CategoriesFeature() override = default;

    QVariant title() override;
    TreeItemModel* sidebarModel() const override;

    /// The drill filter of an item of the sidebar model: one step per value
    /// from the category down to the item (empty for a category). The index
    /// can be of the feature model or of the SidebarModel that shows it.
    DrillFilter drillFilterOf(const QModelIndex& index) const;
    /// The index of the feature model for an index of the feature model or
    /// of a SidebarModel that shows this feature (invalid for another item).
    QModelIndex sourceIndexOf(const QModelIndex& index) const;
    /// The drill filter of the item that was activated last.
    DrillFilter currentDrillFilter() const {
        return m_currentFilter;
    }

    // By Tag (Classic): the ticks and the And/Or switch of each category
    // (tag level). They are kept for the session only (not saved). A tick
    // filters the tracks at once.
    bool isTagTicked(int tagId) const;
    void setTagTicked(int tagId, bool ticked);
    TagMatch levelMatch(int levelId) const;
    void setLevelMatch(int levelId, TagMatch match);
    /// Removes every tick of every category (rekordbox [RST]).
    void clearTicks();
    /// The ticks as a filter: one tag group per category, level order.
    DrillFilter tickFilter() const;

  public slots:
    void activate() override;
    void activateChild(const QModelIndex& index) override;
    /// Makes the first level again from the DJ's categories list
    /// ([Library],categories_order / categories_hidden): the shown
    /// categories in the saved order. The editor's list calls it.
    void reloadCategoriesList();

  signals:
    void drillFilterChanged(const DrillFilter& filter);

  private:
    /// Shows the library tracks that match the current drill filter (only
    /// with a library: the tests have none).
    void showTracks();
    /// By Tag: makes the tags of the next level with tags below `index`.
    void activateByTag(const QModelIndex& index, int depth);
    /// By Tag (Classic): the categories, a category's rows, or a press on
    /// the switch, Clear or a tag.
    void activateByTagClassic(const QModelIndex& index, int depth);
    /// Replaces the children of `parent`.
    void setChildren(const QModelIndex& parent, std::vector<std::unique_ptr<TreeItem>> rows);
    /// The ticks as the current filter: the tracks update at once.
    void applyTicks();
    /// Shows the ticks and the switch labels in the open Classic rows.
    void refreshClassicRows();
    /// The tag of a By Tag (Classic) tag item; -1 for another item.
    int classicTagIdOf(const QModelIndex& index) const;

    /// The DJ's key notation (`[Library],key_notation`); OpenKey when the
    /// control has no valid value.
    KeyUtils::KeyNotation keyNotation() const;

    QSqlDatabase m_database;
    parented_ptr<CategoriesTreeModel> m_pSidebarModel;
    parented_ptr<ControlProxy> m_pKeyNotation;
    DrillFilter m_currentFilter;
    TagDao m_tagDao;
    /// By Tag (Classic): the ticked tags and the switch of each category
    /// (default And). Kept for the session only.
    QSet<int> m_tickedTags;
    QHash<int, TagMatch> m_levelMatch;
    /// The track list of a pick (child of this feature), made on first use.
    LibraryTableModel* m_pTrackModel = nullptr;
};

// End of AI-generated text.
