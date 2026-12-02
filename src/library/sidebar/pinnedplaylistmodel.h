#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The list of pinned playlists that the drill-in sidebar shows between the jump
// box and the Library header. Each row finds its playlist in the sidebar model
// by the pin path (first the full path, then the playlist key anywhere below
// the Playlists root, for a playlist that moved to another folder). The label
// follows a rename. A pin whose playlist is gone stays as a row with its last
// label, greyed (not enabled), so the DJ can unpin it. A drag moves a pin.

#include <QAbstractListModel>
#include <QList>
#include <QPersistentModelIndex>

#include "library/sidebar/sidebarpath.h"

class PinnedPlaylists;

class PinnedPlaylistModel : public QAbstractListModel {
    Q_OBJECT
  public:
    enum Roles {
        MissingRole = Qt::UserRole + 1,
    };

    PinnedPlaylistModel(PinnedPlaylists* pPins,
            QAbstractItemModel* pSource,
            SidebarPath::KeyFunction keyFunction = SidebarPath::defaultKey,
            QObject* pParent = nullptr);
    ~PinnedPlaylistModel() override;

    // The sidebar model item of the pin; invalid when its playlist is gone.
    QModelIndex sourceIndex(int row) const;
    bool isMissing(int row) const;
    QStringList labels() const;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    Qt::DropActions supportedDropActions() const override;
    // Moves one pin (count 1); `destinationChild` as in QAbstractItemModel.
    bool moveRows(const QModelIndex& sourceParent,
            int sourceRow,
            int count,
            const QModelIndex& destinationParent,
            int destinationChild) override;

  private:
    // Finds the item of every pin again and resets the rows.
    void resolveAll();
    // Stores the path of today of every pin that is found.
    void updateSavedPaths();

    PinnedPlaylists* m_pPins;
    QAbstractItemModel* m_pSource;
    SidebarPath::KeyFunction m_keyFunction;
    QList<QPersistentModelIndex> m_items;
};

// End of AI-generated text.
