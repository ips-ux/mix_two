// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/sticklabel.h"

#include <QDir>
#include <QFileInfo>
#include <QStorageInfo>

namespace mixxx {
namespace rekordbox {

QString stickLabel(const QString& root, const QString& volumeName) {
    const QString name = volumeName.trimmed();
    if (!name.isEmpty()) {
        return name;
    }
    const QString fileName = QFileInfo(root).fileName();
    if (!fileName.isEmpty()) {
        return fileName;
    }
    QString label = root;
    while (label.size() > 1 &&
            (label.endsWith(QLatin1Char('/')) || label.endsWith(QLatin1Char('\\')))) {
        label.chop(1);
    }
    return label;
}

QString stickLabel(const QString& root) {
    // The volume name belongs to the stick only when the root is the root of
    // the volume. A folder deeper on a disk (a test stick, or a folder that
    // the DJ picked) keeps its own name.
    const QStorageInfo storage(root);
    const bool isVolumeRoot = QDir(storage.rootPath()) == QDir(root);
    return stickLabel(root, isVolumeRoot ? storage.name() : QString());
}

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
