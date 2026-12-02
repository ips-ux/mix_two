// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/sidebarpath.h"

#include <QAbstractItemModel>
#include <QStringList>
#include <QUrl>

namespace {

const QChar kStepSeparator = QLatin1Char('/');
const QChar kFieldSeparator = QLatin1Char('|');

QString encodeField(const QString& text) {
    // Percent-encoding also encodes '/', '|' and '%', so the separators
    // cannot occur in an encoded field.
    return QString::fromLatin1(QUrl::toPercentEncoding(text));
}

QString decodeField(const QString& text) {
    return QUrl::fromPercentEncoding(text.toLatin1());
}

} // namespace

QString SidebarPath::moreKey() {
    return QStringLiteral("::more");
}

QModelIndex SidebarPath::parentOf(const QModelIndex& index) {
    if (!index.isValid()) {
        return QModelIndex();
    }
    const QAbstractItemModel* pModel = index.model();
    if (pModel->index(index.row(), index.column(), QModelIndex()) == index) {
        return QModelIndex();
    }
    return index.parent();
}

QString SidebarPath::defaultKey(const QModelIndex& index) {
    return index.data(Qt::DisplayRole).toString();
}

SidebarPath::SidebarPath(QList<SidebarPathStep> steps)
        : m_steps(std::move(steps)) {
}

SidebarPath SidebarPath::fromIndex(
        const QModelIndex& index,
        const QModelIndex& sectionRoot,
        const KeyFunction& keyFunction) {
    if (!index.isValid() || index == sectionRoot) {
        return SidebarPath();
    }
    QList<SidebarPathStep> steps;
    QModelIndex current = index;
    while (current.isValid() && current != sectionRoot) {
        steps.prepend(SidebarPathStep{
                keyFunction(current),
                current.data(Qt::DisplayRole).toString(),
                current.row()});
        current = parentOf(current);
    }
    if (current != sectionRoot) {
        // The top of the model came before the section root: `index` is not
        // below the section root.
        return SidebarPath();
    }
    return SidebarPath(std::move(steps));
}

QModelIndex SidebarPath::findChild(
        const QAbstractItemModel& model,
        const QModelIndex& parent,
        const SidebarPathStep& step,
        const KeyFunction& keyFunction) {
    const int rowCount = model.rowCount(parent);
    // The item at the saved row wins when its key is the same.
    if (step.row >= 0 && step.row < rowCount) {
        const QModelIndex atRow = model.index(step.row, 0, parent);
        if (keyFunction(atRow) == step.key) {
            return atRow;
        }
    }
    for (int row = 0; row < rowCount; ++row) {
        const QModelIndex child = model.index(row, 0, parent);
        if (keyFunction(child) == step.key) {
            return child;
        }
    }
    return QModelIndex();
}

QModelIndex SidebarPath::resolve(
        const QAbstractItemModel& model,
        const QModelIndex& sectionRoot,
        const KeyFunction& keyFunction,
        int* pResolvedDepth) const {
    QModelIndex current = sectionRoot;
    int depth = 0;
    for (const auto& step : m_steps) {
        if (step.key == moreKey()) {
            // The "More" level shows the children of the same parent.
            ++depth;
            continue;
        }
        const QModelIndex child = findChild(model, current, step, keyFunction);
        if (!child.isValid()) {
            break;
        }
        current = child;
        ++depth;
    }
    if (pResolvedDepth) {
        *pResolvedDepth = depth;
    }
    return current;
}

QString SidebarPath::toString() const {
    QStringList steps;
    steps.reserve(m_steps.size());
    for (const auto& step : m_steps) {
        steps.append(encodeField(step.key) + kFieldSeparator +
                encodeField(step.label) + kFieldSeparator +
                QString::number(step.row));
    }
    return steps.join(kStepSeparator);
}

SidebarPath SidebarPath::fromString(const QString& text) {
    if (text.isEmpty()) {
        return SidebarPath();
    }
    QList<SidebarPathStep> steps;
    const QStringList parts = text.split(kStepSeparator);
    for (const QString& part : parts) {
        const QStringList fields = part.split(kFieldSeparator);
        if (fields.size() != 3) {
            return SidebarPath();
        }
        bool ok = false;
        const int row = fields[2].toInt(&ok);
        if (!ok) {
            return SidebarPath();
        }
        steps.append(SidebarPathStep{decodeField(fields[0]), decodeField(fields[1]), row});
    }
    return SidebarPath(std::move(steps));
}

QString SidebarPath::keyFromItemData(const QVariant& data) {
    if (!data.isValid()) {
        return QString();
    }
    if (data.typeId() == QMetaType::QStringList) {
        const QStringList list = data.toStringList();
        return list.isEmpty() ? QString() : list.first();
    }
    if (data.typeId() == QMetaType::QVariantList) {
        const QVariantList list = data.toList();
        return list.isEmpty() ? QString() : list.first().toString();
    }
    return data.toString();
}

// End of AI-generated text.
