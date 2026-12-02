#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The breadcrumb of one drill-in sidebar section: the steps from the section
// root down to the open level. Step 0 is the section root; each later step is
// an item with children (or the "More" line of the Library section). The
// breadcrumb also tells which rows the open level shows.

#include <QList>
#include <QObject>
#include <QPersistentModelIndex>
#include <QStringList>

#include "library/sidebar/sidebarpath.h"

class QAbstractItemModel;

class SidebarBreadcrumb : public QObject {
    Q_OBJECT
  public:
    SidebarBreadcrumb(
            QAbstractItemModel* pModel,
            const QString& rootLabel,
            SidebarPath::KeyFunction keyFunction = SidebarPath::defaultKey,
            QObject* pParent = nullptr);

    // The section root. Invalid (the default) = the top level of the model.
    // An item root is found again by its key path after a model reset.
    void setRootIndex(const QModelIndex& rootIndex);
    QModelIndex rootIndex() const {
        return m_rootIndex;
    }
    // The label of step 0 (a stick section shows the stick name).
    void setRootLabel(const QString& rootLabel);

    // Library section only: the first level shows the top-level items with
    // these keys, in this order, then one "More" line that opens a level with
    // the other top-level items in model order.
    void setFirstLevel(const QStringList& primaryKeys, const QString& moreLabel);
    // Library section only: top-level items with these keys are not shown
    // behind "More" (the stick parent: its children are sections).
    void setHiddenKeys(const QStringList& hiddenKeys);

    // Number of steps below the section root (0 = at the root).
    int depth() const;
    // The section root label, then one label per step.
    QStringList labels() const;
    // The item whose children the open level shows (the section root at
    // depth 0). Invalid on the "More" level and at an invalid root.
    QModelIndex levelParent() const;
    bool isInMore() const;
    // The items of the open level, in display order (without the "More" line).
    QList<QPersistentModelIndex> levelRows() const;
    // True when the open level ends with the "More" line.
    bool levelHasMoreLine() const;
    QString moreLabel() const;

    // Opens `index` when it is an item of the open level with children.
    // Returns false (and changes nothing) for a leaf or a foreign index.
    bool push(const QModelIndex& index);
    // Opens the "More" level when the open level has the "More" line.
    bool pushMore();
    // Goes up one step. Returns false at the root.
    bool pop();
    // Goes to step `depth` (a link of the breadcrumb bar). Returns false when
    // `depth` is not an earlier step.
    bool popTo(int depth);
    // Opens the level that shows `index`: the steps are its ancestors below
    // the root (and `index` itself when it has children). Used when a feature
    // selects an item from code.
    void setPath(const QModelIndex& index);

    SidebarPath path() const;

  signals:
    // The steps or the open level changed.
    void changed();
    // The item root is gone (removed, or not found after a model reset).
    void rootLost();

  private:
    struct Step {
        QPersistentModelIndex index;
        SidebarPathStep pathStep;
        bool isMore = false;
    };

    bool hasFirstLevel() const;
    bool isPrimary(const QModelIndex& index) const;
    bool isHidden(const QModelIndex& index) const;
    QList<QPersistentModelIndex> childrenOf(const QModelIndex& parent) const;
    Step stepOf(const QModelIndex& index) const;
    Step moreStep() const;
    // Rebuilds the steps from `path`; keeps the deepest step found.
    void restorePath(const SidebarPath& path);

    void slotModelAboutToBeReset();
    void slotModelReset();
    void slotRowsInserted(const QModelIndex& parent);
    void slotRowsRemoved(const QModelIndex& parent);
    void slotLayoutChanged();

    QAbstractItemModel* m_pModel;
    QString m_rootLabel;
    SidebarPath::KeyFunction m_keyFunction;
    QPersistentModelIndex m_rootIndex;
    QStringList m_primaryKeys;
    QString m_moreLabel;
    QStringList m_hiddenKeys;
    // The path of an item root from the top level of the model.
    SidebarPath m_rootPath;
    QList<Step> m_steps;
    SidebarPath m_pathBeforeReset;
};

// End of AI-generated text.
