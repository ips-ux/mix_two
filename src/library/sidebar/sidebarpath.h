#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// A path from a sidebar section root down to one item, as a list of keys.
// The keys let the drill-in sidebar find the same item again after a feature
// rebuilds its tree (model reset), when persistent indexes are lost.

#include <QList>
#include <QModelIndex>
#include <QString>
#include <QVariant>
#include <functional>

class QAbstractItemModel;

struct SidebarPathStep {
    // Stable key of the item (a node drag ID, or the label as a fallback).
    QString key;
    // Label shown in the breadcrumb.
    QString label;
    // Row in the parent when the step was made. Picks one of several items
    // with the same key.
    int row = -1;

    bool operator==(const SidebarPathStep& other) const {
        return key == other.key && label == other.label && row == other.row;
    }
};

class SidebarPath {
  public:
    using KeyFunction = std::function<QString(const QModelIndex&)>;

    // The key of a step that is the "More" line of the Library section.
    static QString moreKey();

    // The parent of `index`, where a top-level item has an invalid parent.
    // (A tree item model gives an index of its hidden root item as the parent
    // of a top-level item.)
    static QModelIndex parentOf(const QModelIndex& index);

    // The key of the item data of a sidebar item: a text as it is; a list
    // (a stick row has {root, kind}) gives its first entry; else empty.
    static QString keyFromItemData(const QVariant& data);

    // Default key: the display label of the index.
    static QString defaultKey(const QModelIndex& index);

    SidebarPath() = default;
    explicit SidebarPath(QList<SidebarPathStep> steps);

    // Builds the path of `index` below `sectionRoot` (`sectionRoot` itself is
    // not a step; an invalid `sectionRoot` is the top level of the model).
    // Returns an empty path when `index` is not below `sectionRoot`.
    static SidebarPath fromIndex(
            const QModelIndex& index,
            const QModelIndex& sectionRoot,
            const KeyFunction& keyFunction);

    // The child of `parent` that `step` names: the item at `step.row` when it
    // has the key of the step, else the first child with that key.
    static QModelIndex findChild(
            const QAbstractItemModel& model,
            const QModelIndex& parent,
            const SidebarPathStep& step,
            const KeyFunction& keyFunction);

    // Finds the deepest item of the path that still exists below
    // `sectionRoot`. A "More" step counts as found and keeps the parent.
    // `pResolvedDepth` receives the number of steps found (0 = only the
    // section root). Returns `sectionRoot` when no step is found.
    QModelIndex resolve(
            const QAbstractItemModel& model,
            const QModelIndex& sectionRoot,
            const KeyFunction& keyFunction,
            int* pResolvedDepth = nullptr) const;

    int depth() const {
        return m_steps.size();
    }
    bool isEmpty() const {
        return m_steps.isEmpty();
    }
    const QList<SidebarPathStep>& steps() const {
        return m_steps;
    }

    // Text form for the configuration; fromString(toString()) gives the
    // same path for any key and label text.
    QString toString() const;
    static SidebarPath fromString(const QString& text);

    bool operator==(const SidebarPath& other) const {
        return m_steps == other.m_steps;
    }

  private:
    QList<SidebarPathStep> m_steps;
};

// End of AI-generated text.
