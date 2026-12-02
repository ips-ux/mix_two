#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The Categories page of the drill-in sidebar: one feature with its own
// sidebar model (it is not in the Library sidebar). Selecting Categories shows
// the categories editor in the track list area; a category shows its values
// as a level; a value filters the library tracks (the drill filter).

#include <QList>
#include <QSqlDatabase>
#include <QString>

#include "library/categories/drillfilter.h"
#include "library/libraryfeature.h"
#include "library/treeitemmodel.h"
#include "preferences/usersettings.h"
#include "util/parented_ptr.h"

/// The sidebar model of the Categories feature: a category that comes in a
/// later update is shown but not enabled.
class LibraryTableModel;

class ControlProxy;

class CategoriesTreeModel : public TreeItemModel {
    Q_OBJECT
  public:
    explicit CategoriesTreeModel(QObject* pParent = nullptr);
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    void setDisabledKeys(const QStringList& keys);

  private:
    QStringList m_disabledKeys;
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

  public slots:
    void activate() override;
    void activateChild(const QModelIndex& index) override;

  signals:
    void drillFilterChanged(const DrillFilter& filter);

  private:
    /// Shows the library tracks that match the current drill filter (only
    /// with a library: the tests have none).
    void showTracks();
    /// The DJ's key notation (`[Library],key_notation`); OpenKey when the
    /// control has no valid value.
    KeyUtils::KeyNotation keyNotation() const;

    QSqlDatabase m_database;
    parented_ptr<CategoriesTreeModel> m_pSidebarModel;
    parented_ptr<ControlProxy> m_pKeyNotation;
    DrillFilter m_currentFilter;
    /// The track list of a pick (child of this feature), made on first use.
    LibraryTableModel* m_pTrackModel = nullptr;
};

// End of AI-generated text.
