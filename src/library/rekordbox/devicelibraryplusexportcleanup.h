#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QtGlobal>
#include <functional>

#include "library/rekordbox/devicelibraryplusdb.h"

namespace mixxx {
namespace rekordbox {

/// Mix Two: the files on a stick that an export replaced for the rows of Mix
/// Two (Rulings R17 and R18). The exporter records them while it works; after
/// a good save() it removes those that no row uses now
/// (dlpRemoveReplacedFiles()). All paths are stick paths, from the root of
/// the stick.
struct DlpReplacedFiles {
    /// The old ANLZ folders of re-exported tracks that got a new folder (no
    /// file name).
    QStringList anlzFolders;
    /// The old `bN.jpg` files of re-exported tracks.
    QStringList imagePaths;
    /// The old audio copies in `/Contents` of tracks whose file changed.
    QStringList audioPaths;
};

/// Mix Two: removes the replaced files that no content row uses now. Call it
/// only after save() wrote the library to the stick: `rows` are all content
/// rows of that library, and `imagePaths` has the path of each image row.
/// `stickRoot` is the stick root without a `/` at the end. It removes only:
/// - ANLZ0000.DAT, ANLZ0000.EXT and ANLZ0000.2EX in a folder below
///   `/PIONEER/USBANLZ` that no row uses, then that folder and its parent
///   below `/PIONEER/USBANLZ` (the `P###` folder) when they are empty;
/// - `bN.jpg` and `bN_m.jpg` below `/PIONEER/Artwork` when no row has an
///   image with that path (the image rows stay);
/// - an audio file below `/Contents` whose path no row has.
/// Every path must pass dlpIsSafeStickPath(). The function removes no
/// folder that has files and no symbolic link. It never fails: a file that it
/// cannot remove stays, with a log line. Returns the number of removed files.
// AI-generated (Claude Code). Start of AI-generated text.
/// When `pNotRemoved` is not null, the function adds to it the stick path of
/// each file that exists and that it did not remove (a file that is not
/// there is not an error).
// End of AI-generated text.
// AI-generated (Hermes implementer subagent). Start of AI-generated text.
/// Each stick path goes through the folders of the stick without letter case
/// (dlpStickPathNoCase()). When `diskPathObserver` is set, the function
/// calls it with the path on the disk of each file that it tries to remove
/// (for tests).
// End of AI-generated text.
int dlpRemoveReplacedFiles(const QString& stickRoot,
        const DlpReplacedFiles& replaced,
        const QList<DlpContentRef>& rows,
        const QHash<qint64, QString>& imagePaths,
        QStringList* pNotRemoved = nullptr,
        const std::function<void(const QString&)>& diskPathObserver = {});

// AI-generated (Hermes implementer subagent). Start of AI-generated text.
/// Mix Two: the record of kept files on the stick,
/// `PIONEER/rekordbox/mixtwo-kept.txt` (with the letter case of the folders
/// on the stick). An export that replaced files but must keep them (the
/// Device Library on the stick still uses the old files) adds them to the
/// record. The next export that can remove replaced files also removes the
/// files of the record and then deletes the record. The record goes with the
/// stick to another computer.
QString dlpKeptFilesPath(const QString& stickRoot);

/// The files of the record. A line that is not valid, or whose path fails
/// dlpIsSafeStickPath(), is ignored. No record gives no files.
DlpReplacedFiles dlpReadKeptFiles(const QString& stickRoot);

/// Writes the record with these files (each path once). With no file, it
/// deletes the record. Returns false when it cannot write or delete it.
bool dlpWriteKeptFiles(const QString& stickRoot, const DlpReplacedFiles& kept);

/// The replaced files for the file paths that dlpRemoveReplacedFiles() did
/// not remove: the folder of an ANLZ file, the small image of an artwork file
/// and the audio file.
DlpReplacedFiles dlpKeptFilesOf(const QStringList& stickPaths);
// End of AI-generated text.

} // namespace rekordbox
} // namespace mixxx
