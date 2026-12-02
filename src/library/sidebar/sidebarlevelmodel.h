#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// A flat list model that shows one level of a tree model (the sidebar model
// or a feature's tree model): the children of one parent, or a fixed list of
// items with an optional "More" line. It follows rows that the tree inserts,
// removes or changes under that parent.

#include <QAbstractListModel>
#include <QList>
#include <QPersistentModelIndex>
#include <QPointer>

class SidebarBreadcrumb;

class SidebarLevelModel : public QAbstractListModel {
    Q_OBJECT
  public:
    enum Role {
        // bool: the item has children (the sidebar drills in on a click).
        HasChildrenRole = Qt::UserRole + 64,
        // bool: the row is the "More" line.
        IsMoreRole,
        // bool: the knob cursor is on the row (the delegate draws the knob
        // highlight, a style role apart from the mouse selection).
        IsKnobRole,
    };

    explicit SidebarLevelModel(QAbstractItemModel* pSource, QObject* pParent = nullptr);

    // Shows all children of `sourceParent` (invalid = the top level).
    void setLevel(const QModelIndex& sourceParent);
    // Shows these items, then a "More" line when `moreLabel` is not empty.
    void setFixedRows(const QList<QPersistentModelIndex>& rows, const QString& moreLabel);
    // Shows the open level of `breadcrumb`.
    void showLevel(const SidebarBreadcrumb& breadcrumb);

    // The source item of `row`; invalid for the "More" line.
    QModelIndex sourceIndex(int row) const;
    // The row of `sourceIndex` in this level, or -1.
    int rowOfSource(const QModelIndex& sourceIndex) const;
    bool isMoreRow(int row) const;
    // The row that shows the knob highlight; -1 = none. Emits dataChanged
    // for the old and the new row.
    void setKnobRow(int row);
    int knobRow() const;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;

  signals:
    // The parent of the shown level was removed or the source was reset.
    // The level is empty until the next setLevel() / showLevel().
    void levelLost();

  private:
    enum class Mode {
        Empty,
        Live,
        Fixed,
    };

    bool isOpenParent(const QModelIndex& sourceParent) const;
    bool removalTakesOpenParent(const QModelIndex& sourceParent, int first, int last) const;
    void loseLevel();

    void slotRowsAboutToBeInserted(const QModelIndex& parent, int first, int last);
    void slotRowsInserted();
    void slotRowsAboutToBeRemoved(const QModelIndex& parent, int first, int last);
    void slotRowsRemoved();
    void slotDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight);
    void slotModelAboutToBeReset();
    void slotModelReset();
    void slotLayoutChanged();

    QPointer<QAbstractItemModel> m_pSource;
    Mode m_mode = Mode::Empty;
    QPersistentModelIndex m_parent;
    QList<QPersistentModelIndex> m_fixedRows;
    QString m_moreLabel;
    bool m_inserting = false;
    bool m_removing = false;
    bool m_lostByReset = false;
    int m_knobRow = -1;
};

// End of AI-generated text.
