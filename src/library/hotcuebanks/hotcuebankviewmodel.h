#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QChar>
#include <QColor>
#include <QImage>
#include <QList>
#include <QSqlDatabase>
#include <QString>

#include "library/dao/hotcuebankdao.h"
#include "track/trackid.h"

/// Mix Two: one hot cue of a track, as the pad menu shows it.
struct HotCueBankTrackCue {
    /// The Mix Two hot cue number (0 is hot cue A).
    int index = 0;
    /// The label of the hot cue; empty when it has none.
    QString label;
    /// Not valid when the hot cue has no colour.
    QColor color;
};

/// Mix Two: one of the 8 pads A-H of a hot cue bank list, as the view shows
/// it. An empty pad has no track.
struct HotCueBankPad {
    /// 0-7 for the pads A-H.
    int slot = 0;
    QChar letter;
    TrackId trackId;
    QString title;
    /// -1 when the pad is empty.
    int hotCueIndex = -1;
    /// The label of the hot cue, or "Hot Cue A" when it has no label.
    QString hotCueName;
    /// Not valid when the pad is empty or the track does not have the hot
    /// cue now.
    QColor color;

    bool isEmpty() const {
        return !trackId.isValid();
    }
};

/// Mix Two: the data of the Hot Cue Banks view, as rekordbox shows hot cue
/// bank lists: the lists and folders, and the 8 pads of a list. It reads and
/// writes the Mix Two library through HotCueBankDao, and has no widget, so
/// tests use it with a scratch database.
///
/// A bank of a track that the DJ deleted from the library (or that is not in
/// the library) does not show: its pad is empty, and the lists do not give
/// it. The row stays until the pad gets a new track or the list is deleted.
class HotCueBankViewModel {
  public:
    explicit HotCueBankViewModel(const QSqlDatabase& database);

    /// The lists and folders in a folder, in their order, with their visible
    /// banks.
    QList<HotCueBankList> lists(int parentId = HotCueBankDao::kTopLevel) const;

    int createList(const QString& name, int parentId = HotCueBankDao::kTopLevel);
    int createFolder(const QString& name, int parentId = HotCueBankDao::kTopLevel);
    bool rename(int id, const QString& name);
    /// Removes a list; a folder with everything in it.
    bool remove(int id);
    /// Moves a list or a folder to the end of a folder, or to the top level
    /// (HotCueBankDao::kTopLevel).
    bool moveToFolder(int id, int folderId);
    /// The folders that a list or folder can move into, depth first. The
    /// folder that holds it now, a folder itself and the folders in it are
    /// not targets.
    QList<HotCueBankList> moveTargets(int id) const;

    /// Reads an image file and stores it as the artwork of the list. False
    /// when the file is not an image.
    bool setArtworkFromFile(int id, const QString& path);
    bool clearArtwork(int id);
    /// A null image when the list has no artwork.
    QImage artwork(int id) const;

    /// The 8 pads of a list; empty for a folder or an unknown list.
    QList<HotCueBankPad> pads(int listId) const;
    /// The hot cues of a library track, by number.
    QList<HotCueBankTrackCue> hotCuesOf(TrackId trackId) const;

    /// Puts the first hot cue of a library track on a pad. False when the
    /// track is not in the library, has no hot cue, or is on another pad of
    /// the list.
    bool assignTrack(int listId, int slot, TrackId trackId);
    /// The pad plays another hot cue of its track. False when the pad is
    /// empty or the track does not have this hot cue.
    bool pickHotCue(int listId, int slot, int hotCueIndex);
    bool clearPad(int listId, int slot);

  private:
    /// True when the track is in the library and not deleted.
    bool isVisible(TrackId trackId) const;
    QString titleOf(TrackId trackId) const;
    QList<HotCueBank> visibleBanks(const QList<HotCueBank>& banks) const;
    void addMoveTargets(int parentId, int id, QList<HotCueBankList>* pTargets) const;

    QSqlDatabase m_database;
    HotCueBankDao m_dao;
};

// End of AI-generated text.
