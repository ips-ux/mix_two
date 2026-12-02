// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/sticklabel.h"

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
    return stickLabel(root, QStorageInfo(root).name());
}

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
