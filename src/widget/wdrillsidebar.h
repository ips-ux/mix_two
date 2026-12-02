#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The drill-in library sidebar: it shows one level of the sidebar model at a
// time. A breadcrumb row above the list shows the steps from "Library" down
// to the open level; each earlier step is a link back. A click on an item
// shows its tracks; an item with children also opens its level. Backspace or
// Esc goes up one level. The skin shows it in place of the tree when the
// preference [Library],sidebar_style is "drillin".

#include <QModelIndex>
#include <QPointer>
#include <QWidget>

#include "library/library_decl.h"
#include "widget/wbasewidget.h"

class QHBoxLayout;
class QListView;
class SidebarBreadcrumb;
class SidebarLevelModel;
class SidebarModel;

class WDrillSidebar : public QWidget, public WBaseWidget {
    Q_OBJECT
  public:
    explicit WDrillSidebar(QWidget* pParent = nullptr);
    ~WDrillSidebar() override;

    void setSidebarModel(SidebarModel* pModel);

    // The key that finds a sidebar item again after a feature rebuilds its
    // tree: the icon name of a feature root, the item data of a child (a
    // playlist or crate ID), else the label.
    static QString keyOfIndex(const QModelIndex& index);

    // Used by the library controls (keyboard and controller).
    // Moves the cursor in the open level by `steps` rows.
    void moveCursor(int steps);
    // Activates the item at the cursor, as a click does.
    void activateCursor();
    // Goes up one level. Returns false at the top level.
    bool goBack();
    // Asks the feature to rename the item at the cursor.
    void renameCursorItem();
    // True when the item at the cursor has no children.
    bool isLeafAtCursor() const;

    QListView* listView() const {
        return m_pListView;
    }
    const SidebarBreadcrumb* breadcrumb() const {
        return m_pBreadcrumb;
    }

  public slots:
    void selectIndex(const QModelIndex& index, bool scrollToIndex = true);
    void slotSetFont(const QFont& font);

  signals:
    void pressed(const QModelIndex& index);
    void clicked(const QModelIndex& index);
    // An item with children opens for the first time (lazy children).
    void expanded(const QModelIndex& index);
    void rightClicked(const QPoint& globalPos, const QModelIndex& index);
    void renameItem(const QModelIndex& index);
    void deleteItem(const QModelIndex& index);
    FocusWidget setLibraryFocus(FocusWidget newFocus,
            Qt::FocusReason focusReason = Qt::OtherFocusReason);

  protected:
    bool event(QEvent* pEvent) override;

  private:
    friend class WDrillSidebarListView;

    QModelIndex sourceIndexAtRow(int row) const;
    QModelIndex cursorSourceIndex() const;
    void activateRow(int row);
    void selectSourceIndex(const QModelIndex& sourceIndex);
    void rebuildBreadcrumbBar();
    void slotLevelChanged();

    QPointer<SidebarModel> m_pModel;
    SidebarBreadcrumb* m_pBreadcrumb = nullptr;
    SidebarLevelModel* m_pLevel = nullptr;
    QWidget* m_pBreadcrumbBar;
    QHBoxLayout* m_pBreadcrumbLayout;
    QListView* m_pListView;
};

// End of AI-generated text.
