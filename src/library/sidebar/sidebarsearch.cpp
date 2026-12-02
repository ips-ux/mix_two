// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/sidebarsearch.h"

#include <QAbstractItemModel>

#include "moc_sidebarsearch.cpp"

namespace {

const QString kPathSeparator = QStringLiteral(" > ");

class Search {
  public:
    Search(const QAbstractItemModel& model,
            const QString& text,
            const SidebarSearchOptions& options)
            : m_model(model),
              m_text(text),
              m_options(options) {
    }

    bool isFull() const {
        return m_results.size() >= m_options.maxResults;
    }

    // Searches the children of `parent`, depth first. `pathText` is the text
    // of the path down to `parent` (`parent` included).
    void searchBelow(const QModelIndex& parent,
            const QString& pathText,
            const QString& sectionLabel,
            const QString& sectionKey) {
        const int rowCount = m_model.rowCount(parent);
        for (int row = 0; row < rowCount && !isFull(); ++row) {
            const QModelIndex child = m_model.index(row, 0, parent);
            const QString label = child.data(Qt::DisplayRole).toString();
            const bool hasChildren = m_model.hasChildren(child);
            if (label.contains(m_text, Qt::CaseInsensitive)) {
                SidebarSearchResult result;
                result.label = label;
                result.pathText = pathText;
                result.sectionLabel = sectionLabel;
                result.sectionKey = sectionKey;
                result.index = QPersistentModelIndex(child);
                result.hasChildren = hasChildren;
                m_results.append(result);
            }
            if (hasChildren) {
                searchBelow(child, pathText + kPathSeparator + label, sectionLabel, sectionKey);
            }
        }
    }

    QList<SidebarSearchResult> results() const {
        return m_results;
    }

  private:
    const QAbstractItemModel& m_model;
    const QString m_text;
    const SidebarSearchOptions& m_options;
    QList<SidebarSearchResult> m_results;
};

} // namespace

QList<SidebarSearchResult> findLists(const QAbstractItemModel& model,
        const QString& text,
        const SidebarSearchOptions& options) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || options.maxResults <= 0) {
        return {};
    }
    const auto keyOf = [&options](const QModelIndex& index) {
        return options.keyFunction ? options.keyFunction(index)
                                   : SidebarPath::defaultKey(index);
    };
    Search search(model, trimmed, options);
    // The Library section: every item below a feature root. The feature
    // roots are the first level, so they are not results.
    QModelIndex stickParent;
    const int topCount = model.rowCount(QModelIndex());
    for (int row = 0; row < topCount && !search.isFull(); ++row) {
        const QModelIndex featureRoot = model.index(row, 0, QModelIndex());
        const QString key = keyOf(featureRoot);
        if (!options.stickParentKey.isEmpty() && key == options.stickParentKey) {
            stickParent = featureRoot;
            continue;
        }
        if (options.skipKeys.contains(key)) {
            continue;
        }
        search.searchBelow(featureRoot,
                options.libraryLabel + kPathSeparator +
                        featureRoot.data(Qt::DisplayRole).toString(),
                options.libraryLabel,
                QString());
    }
    // Each stick: every item below the stick row. A stick that is not read
    // has no children.
    if (stickParent.isValid()) {
        const int stickCount = model.rowCount(stickParent);
        for (int row = 0; row < stickCount && !search.isFull(); ++row) {
            const QModelIndex stick = model.index(row, 0, stickParent);
            const QString stickLabel = stick.data(Qt::DisplayRole).toString();
            search.searchBelow(stick, stickLabel, stickLabel, keyOf(stick));
        }
    }
    return search.results();
}

SidebarJumpModel::SidebarJumpModel(QAbstractItemModel* pSource,
        SidebarSearchOptions options,
        QObject* pParent)
        : QAbstractListModel(pParent),
          m_pSource(pSource),
          m_options(std::move(options)) {
    if (!m_pSource) {
        return;
    }
    const auto searchIfActive = [this]() {
        if (isActive()) {
            search();
        }
    };
    connect(m_pSource, &QAbstractItemModel::rowsInserted, this, searchIfActive);
    connect(m_pSource, &QAbstractItemModel::rowsRemoved, this, searchIfActive);
    connect(m_pSource, &QAbstractItemModel::rowsMoved, this, searchIfActive);
    connect(m_pSource, &QAbstractItemModel::dataChanged, this, searchIfActive);
    connect(m_pSource, &QAbstractItemModel::modelReset, this, searchIfActive);
    connect(m_pSource, &QAbstractItemModel::layoutChanged, this, searchIfActive);
}

SidebarJumpModel::~SidebarJumpModel() = default;

void SidebarJumpModel::setText(const QString& text) {
    if (text == m_text) {
        return;
    }
    const bool wasActive = isActive();
    m_text = text;
    search();
    if (isActive() != wasActive) {
        emit activeChanged(isActive());
    }
}

QString SidebarJumpModel::text() const {
    return m_text;
}

bool SidebarJumpModel::isActive() const {
    return !m_text.trimmed().isEmpty();
}

SidebarSearchResult SidebarJumpModel::result(int row) const {
    if (row < 0 || row >= m_results.size()) {
        return SidebarSearchResult();
    }
    return m_results[row];
}

QModelIndex SidebarJumpModel::sourceIndex(int row) const {
    return result(row).index;
}

int SidebarJumpModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_results.size());
}

QVariant SidebarJumpModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= m_results.size()) {
        return QVariant();
    }
    const SidebarSearchResult& result = m_results[index.row()];
    switch (role) {
    case Qt::DisplayRole:
    case Qt::ToolTipRole:
        return result.label;
    case PathTextRole:
        return result.pathText;
    case SectionLabelRole:
        return result.sectionLabel;
    case HasChildrenRole:
        return result.hasChildren;
    default:
        return QVariant();
    }
}

void SidebarJumpModel::search() {
    beginResetModel();
    if (m_pSource && isActive()) {
        m_results = findLists(*m_pSource, m_text, m_options);
    } else {
        m_results.clear();
    }
    endResetModel();
}

// End of AI-generated text.
