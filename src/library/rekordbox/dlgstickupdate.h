#pragma once

// AI-generated (Claude Code). Start of AI-generated text.

#include <QDialog>
#include <QList>
#include <QStringList>

#include "library/rekordbox/stickupdate.h"

class QTreeWidget;
class QTreeWidgetItem;

namespace mixxx {
namespace rekordbox {

/// Mix Two: the dialog of "Update from stick". It shows the rows of
/// stickUpdateItems() with tick boxes, below one row for each track and
/// one row for each history. The tracks of a history that are not in the
/// library show in grey. The dialog does not change the library; the
/// caller reads ticks() after exec().
class DlgStickUpdate : public QDialog {
    Q_OBJECT
  public:
    DlgStickUpdate(QWidget* pParent,
            const QString& stickLabel,
            const StickTrackDiff& diff,
            const QList<StickHistory>& histories,
            const QList<StickUpdateItem>& items);

    /// One value for each item, in the order of the items.
    QList<bool> ticks() const;

  private:
    QTreeWidget* m_pTree;
    /// The row of each item.
    QList<QTreeWidgetItem*> m_rows;
};

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
