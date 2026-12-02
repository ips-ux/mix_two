#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include "library/dao/dao.h"

/// Mix Two: what Mix Two knows about one stick. A stick is the volume
/// identity (serial number, label and file system) and the device name of
/// its library: a stick that gets a new format or a new name starts with no
/// record.
struct StickStateKey {
    QString volume;
    QString deviceName;
};

/// Why the hashes of a track are recorded.
enum class StickStateMark {
    /// The export wrote the track to the stick.
    Exported = 0,
    /// "Update from stick" took the changes of the track into the library,
    /// or the track had no change.
    Taken = 1,
    /// The DJ did not take the changes of the track in "Update from stick".
    Declined = 2,
};

/// The record of one track of a stick: the hash of its ANLZ files, the
/// hash of its rows in the `cue` table of the Device Library Plus and the
/// hash of its My Tags.
struct StickTrackState {
    /// From the root of the stick, with a leading '/'.
    QString stickPath;
    QByteArray anlzHash;
    QByteArray cueHash;
    /// The hash of the My Tags of the track (stickTagHash()). Empty in a
    /// record from before the tag hash: then the compare ignores the tags.
    QByteArray tagHash;
    StickStateMark mark = StickStateMark::Exported;

    /// The hash that the compare uses: the three hashes together.
    QByteArray combinedHash() const {
        return anlzHash + cueHash + tagHash;
    }
};

/// The record of one stick (one key).
struct StickRecord {
    QList<StickTrackState> tracks;
    QSet<QString> seenHistories;
};

/// Mix Two: reads and writes the table `stick_state` of the Mix Two library.
/// The export records the tracks that it wrote; "Update from stick" records
/// the changes that the DJ took or did not take, and the histories that it
/// showed. Before an export, Mix Two compares the stick with this record.
class StickStateDao : public DAO {
  public:
    ~StickStateDao() override = default;

    /// Adds or replaces the record of these tracks. Other tracks of the
    /// stick keep their record. False when the database refuses it.
    bool recordTracks(const StickStateKey& key, const QList<StickTrackState>& tracks);

    /// Records these history names as seen. False when the database
    /// refuses it.
    bool recordHistories(const StickStateKey& key, const QStringList& names);

    /// The record of the tracks of a stick, in the order of their paths.
    QList<StickTrackState> tracks(const StickStateKey& key) const;

    /// The history names of a stick that Mix Two saw.
    QSet<QString> seenHistories(const StickStateKey& key) const;
    /// The records of every device name of a volume, by device name: the
    /// device name is known only when the stick is read.
    QHash<QString, StickRecord> recordsOfVolume(const QString& volume) const;
};

// End of AI-generated text.
