#include "library/rekordbox/devicelibraryplusexportcleanup.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QtDebug>

#include "library/rekordbox/devicelibraryplusmapping.h"
#include "library/rekordbox/devicelibraryplusstick.h"

namespace mixxx {
namespace rekordbox {

namespace {

const QString kAnlzRootKey = QStringLiteral("/pioneer/usbanlz/");
const QString kArtworkRootKey = QStringLiteral("/pioneer/artwork/");
const QString kContentsRootKey = QStringLiteral("/contents/");
// AI-generated (Claude Code). Start of AI-generated text.
const QRegularExpression kAnlzFilePattern(
        QStringLiteral("^ANLZ[0-9]{4}\\.(DAT|EXT|2EX)$"),
        QRegularExpression::CaseInsensitiveOption);
// End of AI-generated text.

/// A safe stick path below the folder of `rootKey` (a dlpPathKey() that ends
/// with '/').
bool isBelow(const QString& stickPath, const QString& rootKey) {
    return dlpIsSafeStickPath(stickPath) && dlpPathKey(stickPath).startsWith(rootKey);
}

QString folderOf(const QString& stickPath) {
    return stickPath.left(stickPath.lastIndexOf(QLatin1Char('/')));
}

/// Removes one real file. A missing file is not an error; a folder or a
/// symbolic link is never removed.
bool removeFile(const QString& path, const QString& stickPath, QStringList* pNotRemoved) {
    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink()) {
        return false;
    }
    if (info.isSymLink() || !info.isFile()) {
        qWarning() << "DeviceLibraryPlus: did not remove a replaced path that is not a file";
        qDebug() << "DeviceLibraryPlus: the path is" << path;
        if (pNotRemoved) {
            pNotRemoved->append(stickPath);
        }
        return false;
    }
    QFile file(path);
    if (!file.remove()) {
        qWarning() << "DeviceLibraryPlus: cannot remove a replaced file:" << file.errorString();
        qDebug() << "DeviceLibraryPlus: the file is" << path;
        if (pNotRemoved) {
            pNotRemoved->append(stickPath);
        }
        return false;
    }
    return true;
}

/// Removes the folder when it is empty and not a symbolic link.
void removeEmptyFolder(const QString& path) {
    const QFileInfo info(path);
    if (info.isDir() && !info.isSymLink() &&
            QDir(path).isEmpty(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden |
                    QDir::System)) {
        QDir().rmdir(path);
    }
}

} // namespace

int dlpRemoveReplacedFiles(const QString& stickRoot,
        const DlpReplacedFiles& replaced,
        const QList<DlpContentRef>& rows,
        const QHash<qint64, QString>& imagePaths,
        QStringList* pNotRemoved,
        const std::function<void(const QString&)>& diskPathObserver) {
    if (stickRoot.trimmed().isEmpty()) {
        return 0;
    }
    QSet<QString> usedPaths;
    QSet<QString> usedAnlzFolders;
    QSet<QString> usedImagePaths;
    for (const DlpContentRef& row : rows) {
        usedPaths.insert(dlpPathKey(row.path));
        if (!row.analysisDataFilePath.isEmpty()) {
            usedAnlzFolders.insert(dlpPathKey(folderOf(row.analysisDataFilePath)));
        }
        if (row.imageId) {
            const QString imagePath = imagePaths.value(*row.imageId);
            usedImagePaths.insert(dlpPathKey(imagePath));
            if (imagePath.endsWith(QStringLiteral(".jpg"), Qt::CaseInsensitive)) {
                usedImagePaths.insert(dlpPathKey(imagePath.chopped(4) + QStringLiteral("_m.jpg")));
            }
        }
    }

    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    // Each path goes through the folders of the stick without letter case,
    // so that a stick with `pioneer/usbanlz` loses the files there.
    const auto diskPath = [&stickRoot](const QString& stickPath) {
        return dlpStickPathNoCase(stickRoot, stickPath);
    };
    const auto remove = [&](const QString& stickPath) {
        const QString path = diskPath(stickPath);
        if (diskPathObserver && QFileInfo::exists(path)) {
            diskPathObserver(path);
        }
        return removeFile(path, stickPath, pNotRemoved);
    };
    // End of AI-generated text.
    int removed = 0;
    QSet<QString> done;
    for (const QString& folder : replaced.anlzFolders) {
        const QString key = dlpPathKey(folder);
        if (!isBelow(folder, kAnlzRootKey) || usedAnlzFolders.contains(key) ||
                done.contains(key)) {
            continue;
        }
        done.insert(key);
        if (QFileInfo(diskPath(folder)).isSymLink()) {
            continue;
        }
        const QStringList names = QDir(diskPath(folder)).entryList(QDir::Files | QDir::Hidden | QDir::System);
        for (const QString& name : names) {
            if (!kAnlzFilePattern.match(name).hasMatch()) {
                continue;
            }
            const QString filePath = folder + QLatin1Char('/') + name;
            if (remove(filePath)) {
                ++removed;
            }
        }
        removeEmptyFolder(diskPath(folder));
        const QString parent = folderOf(folder);
        if (isBelow(parent, kAnlzRootKey)) {
            removeEmptyFolder(diskPath(parent));
        }
    }
    for (const QString& smallPath : replaced.imagePaths) {
        const QString key = dlpPathKey(smallPath);
        if (!isBelow(smallPath, kArtworkRootKey) || !key.endsWith(QStringLiteral(".jpg")) ||
                usedImagePaths.contains(key) || done.contains(key)) {
            continue;
        }
        done.insert(key);
        const QString mediumPath = smallPath.chopped(4) + QStringLiteral("_m.jpg");
        for (const QString& path : {smallPath, mediumPath}) {
            if (!usedImagePaths.contains(dlpPathKey(path)) && remove(path)) {
                ++removed;
            }
        }
    }
    for (const QString& audioPath : replaced.audioPaths) {
        const QString key = dlpPathKey(audioPath);
        if (!isBelow(audioPath, kContentsRootKey) || usedPaths.contains(key) ||
                done.contains(key)) {
            continue;
        }
        done.insert(key);
        if (remove(audioPath)) {
            ++removed;
        }
    }
    return removed;
}

// AI-generated (Hermes implementer subagent). Start of AI-generated text.
namespace {

const QString kKeptFilesName = QStringLiteral("mixtwo-kept.txt");
const QString kAnlzWord = QStringLiteral("anlz");
const QString kImageWord = QStringLiteral("image");
const QString kAudioWord = QStringLiteral("audio");

void appendOnce(QStringList* pList, QSet<QString>* pKeys, const QString& stickPath) {
    if (dlpIsSafeStickPath(stickPath) && !pKeys->contains(dlpPathKey(stickPath))) {
        pKeys->insert(dlpPathKey(stickPath));
        pList->append(stickPath);
    }
}

} // namespace

QString dlpKeptFilesPath(const QString& stickRoot) {
    return dlpStickPathNoCase(stickRoot,
            QFileInfo(DeviceLibraryPlusDb::kRelativePath).path() + QLatin1Char('/') +
                    kKeptFilesName);
}

DlpReplacedFiles dlpReadKeptFiles(const QString& stickRoot) {
    DlpReplacedFiles kept;
    if (stickRoot.trimmed().isEmpty()) {
        return kept;
    }
    QFile file(dlpKeptFilesPath(stickRoot));
    if (!file.open(QIODevice::ReadOnly)) {
        return kept;
    }
    QSet<QString> keys;
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
    for (QString line : lines) {
        if (line.endsWith(QLatin1Char('\r'))) {
            line.chop(1);
        }
        const int tab = line.indexOf(QLatin1Char('\t'));
        if (tab < 0) {
            continue;
        }
        const QString word = line.left(tab);
        const QString stickPath = line.mid(tab + 1);
        if (word == kAnlzWord) {
            appendOnce(&kept.anlzFolders, &keys, stickPath);
        } else if (word == kImageWord) {
            appendOnce(&kept.imagePaths, &keys, stickPath);
        } else if (word == kAudioWord) {
            appendOnce(&kept.audioPaths, &keys, stickPath);
        }
    }
    return kept;
}

bool dlpWriteKeptFiles(const QString& stickRoot, const DlpReplacedFiles& kept) {
    if (stickRoot.trimmed().isEmpty()) {
        return false;
    }
    const QString path = dlpKeptFilesPath(stickRoot);
    if (kept.anlzFolders.isEmpty() && kept.imagePaths.isEmpty() && kept.audioPaths.isEmpty()) {
        return !QFileInfo::exists(path) || QFile::remove(path);
    }
    QString text;
    QSet<QString> keys;
    const auto add = [&text, &keys](const QString& word, const QStringList& paths) {
        for (const QString& stickPath : paths) {
            if (dlpIsSafeStickPath(stickPath) && !keys.contains(dlpPathKey(stickPath))) {
                keys.insert(dlpPathKey(stickPath));
                text += word + QLatin1Char('\t') + stickPath + QLatin1Char('\n');
            }
        }
    };
    add(kAnlzWord, kept.anlzFolders);
    add(kImageWord, kept.imagePaths);
    add(kAudioWord, kept.audioPaths);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(text.toUtf8()) < 0 || !file.commit()) {
        qWarning() << "DeviceLibraryPlus: cannot write the list of kept files:"
                   << file.errorString();
        return false;
    }
    return true;
}

DlpReplacedFiles dlpKeptFilesOf(const QStringList& stickPaths) {
    DlpReplacedFiles kept;
    QSet<QString> keys;
    for (const QString& stickPath : stickPaths) {
        if (isBelow(stickPath, kAnlzRootKey)) {
            appendOnce(&kept.anlzFolders, &keys, folderOf(stickPath));
        } else if (isBelow(stickPath, kArtworkRootKey)) {
            QString smallPath = stickPath;
            if (dlpPathKey(smallPath).endsWith(QStringLiteral("_m.jpg"))) {
                smallPath = smallPath.chopped(6) + QStringLiteral(".jpg");
            }
            appendOnce(&kept.imagePaths, &keys, smallPath);
        } else if (isBelow(stickPath, kContentsRootKey)) {
            appendOnce(&kept.audioPaths, &keys, stickPath);
        }
    }
    return kept;
}
// End of AI-generated text.

} // namespace rekordbox
} // namespace mixxx
