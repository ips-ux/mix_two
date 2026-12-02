#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QByteArray>
#include <QList>
#include <QString>
#include <optional>

#include "library/dao/dao.h"
#include "track/trackid.h"

/// Mix Two: one bank of a hot cue bank list: the pad A-H that plays one hot
/// cue of one track, as in rekordbox.
struct HotCueBank {
    /// 0-7 for the pads A-H.
    int slot = 0;
    TrackId trackId;
    /// The Mix Two hot cue number of the track (0 is hot cue A).
    int hotCueIndex = 0;
};

/// Mix Two: a hot cue bank list or a folder of lists.
struct HotCueBankList {
    int id = -1;
    QString name;
    /// The ID of the folder; kTopLevel for the top level.
    int parentId = -1;
    /// The place in the folder, 0 first.
    int position = 0;
    bool isFolder = false;
    /// The artwork as PNG bytes; empty for no artwork.
    QByteArray image;
    /// Ascending slot. A folder has no banks.
    QList<HotCueBank> banks;
};

/// Mix Two: reads and writes the hot cue bank lists of the Mix Two library
/// (tables `hot_cue_bank_lists` and `hot_cue_banks`).
class HotCueBankDao : public DAO {
  public:
    static constexpr int kTopLevel = -1;
    static constexpr int kSlotCount = 8;

    ~HotCueBankDao() override = default;

    /// Adds an empty list (or folder) at the end of the folder. Returns its
    /// ID, or -1 when the name is empty, the parent is not a folder, or the
    /// database refuses it.
    int createList(const QString& name, int parentId = kTopLevel);
    int createFolder(const QString& name, int parentId = kTopLevel);

    /// False when the name is empty or the list does not exist.
    bool renameList(int id, const QString& name);
    /// Removes a list with its banks; a folder with everything in it. The
    /// lists after it in the folder move up.
    bool deleteList(int id);
    /// Moves a list or folder to the end of a folder (or of the top level).
    /// The lists after it in the old folder move up. False when the target
    /// is not a folder, is the item itself or is in it.
    bool moveList(int id, int folderId);
    /// PNG bytes; empty bytes remove the artwork.
    bool setImage(int id, const QByteArray& png);

    /// Puts a hot cue of a track on a pad. It replaces the bank of the slot.
    /// False when the slot is not 0-7, the list is a folder or does not
    /// exist, or another slot of the list has the same track.
    bool setBank(int listId, int slot, TrackId trackId, int hotCueIndex);
    bool clearBank(int listId, int slot);

    std::optional<HotCueBankList> list(int id) const;
    /// The lists and folders in a folder, in their order, with their banks.
    QList<HotCueBankList> children(int parentId = kTopLevel) const;

  private:
    /// The row of a list with no banks.
    std::optional<HotCueBankList> listRow(int id) const;
    QList<HotCueBank> banks(int listId) const;
    int insertList(const QString& name, int parentId, bool isFolder);
    /// Removes the list, its banks and everything in it. The caller holds
    /// the transaction.
    bool deleteTree(int id);
};

// End of AI-generated text.
