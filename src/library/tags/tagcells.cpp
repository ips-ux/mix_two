// AI-generated (Claude Code). Start of AI-generated text.
#include "library/tags/tagcells.h"

#include <QCoreApplication>
#include <algorithm>

namespace mixxx::tagcells {

QString cellText(const QList<Tag>& tagsOfLevel) {
    QList<Tag> ordered = tagsOfLevel;
    std::stable_sort(ordered.begin(), ordered.end(), [](const Tag& a, const Tag& b) {
        return a.position < b.position;
    });
    QStringList names;
    names.reserve(ordered.size());
    for (const auto& tag : ordered) {
        names.append(tag.name);
    }
    return names.join(QStringLiteral(", "));
}

namespace {

/// The first empty level (1 is the first) above a level, or 0.
int firstEmptyLevelAbove(const QStringList& cells, int level) {
    for (int i = 0; i < level - 1 && i < cells.size(); ++i) {
        if (cells[i].isEmpty()) {
            return i + 1;
        }
    }
    return 0;
}

} // namespace

QList<int> warningLevels(const QStringList& cells) {
    QList<int> result;
    for (int level = 1; level <= cells.size(); ++level) {
        if (!cells[level - 1].isEmpty() && firstEmptyLevelAbove(cells, level) > 0) {
            result.append(level);
        }
    }
    return result;
}

QString warningToolTip(const QStringList& cells, int level) {
    if (level < 1 || level > cells.size() || cells[level - 1].isEmpty()) {
        return QString();
    }
    const int emptyLevel = firstEmptyLevelAbove(cells, level);
    if (emptyLevel == 0) {
        return QString();
    }
    return QCoreApplication::translate("TagCells", "Set a tag in level %1 first")
            .arg(emptyLevel);
}

} // namespace mixxx::tagcells

// End of AI-generated text.
