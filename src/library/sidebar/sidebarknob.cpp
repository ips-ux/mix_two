// AI-generated (Claude Code). Start of AI-generated text.
#include "library/sidebar/sidebarknob.h"

#include <QAbstractItemModel>
#include <QElapsedTimer>
#include <algorithm>
#include <memory>

#include "library/sidebar/sidebarbreadcrumb.h"
#include "library/sidebar/sidebarpath.h"
#include "library/sidebar/sidebarsections.h"
#include "moc_sidebarknob.cpp"

namespace {

const QString kLibrarySectionId = QStringLiteral("L");

bool isEnabledRow(const QModelIndex& index) {
    return !index.isValid() || (index.flags() & Qt::ItemIsEnabled);
}

} // namespace

SidebarKnob::SidebarKnob(SidebarSections* pSections, Clock clock, QObject* pParent)
        : QObject(pParent),
          m_pSections(pSections),
          m_clock(std::move(clock)) {
    if (!m_clock) {
        auto pTimer = std::make_shared<QElapsedTimer>();
        pTimer->start();
        m_clock = [pTimer]() {
            return pTimer->elapsed();
        };
    }
}

SidebarKnob::~SidebarKnob() = default;

void SidebarKnob::setTopSelections(const QStringList& labels) {
    m_topSelections = labels;
}

void SidebarKnob::setPins(const QStringList& labels) {
    m_pins = labels;
}

// AI-generated (Claude Code). Start of AI-generated text.
void SidebarKnob::setBottomButton(const QString& label) {
    m_bottomButton = label;
}
// End of AI-generated text.

void SidebarKnob::setActivateHook(ActivateHook hook) {
    m_activateHook = std::move(hook);
}

QList<SidebarKnobItem> SidebarKnob::order() const {
    QList<SidebarKnobItem> items;
    for (int i = 0; i < m_topSelections.size(); ++i) {
        SidebarKnobItem item;
        item.kind = SidebarKnobItem::Kind::TopSelection;
        item.row = i;
        item.label = m_topSelections[i];
        items.append(item);
    }
    for (int i = 0; i < m_pins.size(); ++i) {
        SidebarKnobItem item;
        item.kind = SidebarKnobItem::Kind::Pin;
        item.row = i;
        item.label = m_pins[i];
        items.append(item);
    }
    // AI-generated (Claude Code): the sections, then the bottom button as
    // the last item on both pages.
    appendSectionItems(&items);
    if (!m_bottomButton.isEmpty()) {
        SidebarKnobItem button;
        button.kind = SidebarKnobItem::Kind::BottomButton;
        button.label = m_bottomButton;
        items.append(button);
    }
    return items;
}

// AI-generated (Claude Code). Start of AI-generated text.
void SidebarKnob::appendSectionItems(QList<SidebarKnobItem>* pItems) const {
    QList<SidebarKnobItem>& items = *pItems;
    if (!m_pSections) {
        return;
    }
    const int open = m_pSections->openSection();
    for (int section = 0; section < m_pSections->count(); ++section) {
        // The Categories page has no header line.
        if (!m_pSections->isLibrary(section) || m_pSections->libraryHeaderShown()) {
            SidebarKnobItem header;
            header.kind = SidebarKnobItem::Kind::SectionHeader;
            header.section = section;
            header.source = QPersistentModelIndex(m_pSections->rootIndex(section));
            header.label = m_pSections->label(section);
            items.append(header);
        }
        // The open section shows its level; in the overview the Library
        // section shows its level. A shrunk section shows only its header.
        const bool showsLevel = section == open || (open < 0 && m_pSections->isLibrary(section));
        SidebarBreadcrumb* pBreadcrumb = m_pSections->breadcrumb(section);
        if (!showsLevel || !pBreadcrumb) {
            continue;
        }
        const QList<QPersistentModelIndex> rows = pBreadcrumb->levelRows();
        for (int row = 0; row < rows.size(); ++row) {
            // A disabled row (a category of a later update) shows greyed;
            // the knob jumps over it.
            if (!isEnabledRow(rows[row])) {
                continue;
            }
            SidebarKnobItem item;
            item.kind = SidebarKnobItem::Kind::Row;
            item.section = section;
            item.row = row;
            item.source = rows[row];
            item.label = rows[row].data(Qt::DisplayRole).toString();
            items.append(item);
        }
        if (pBreadcrumb->levelHasMoreLine()) {
            SidebarKnobItem more;
            more.kind = SidebarKnobItem::Kind::MoreRow;
            more.section = section;
            more.row = static_cast<int>(rows.size());
            more.label = pBreadcrumb->moreLabel();
            items.append(more);
        }
    }
}
// End of AI-generated text.

QString SidebarKnob::sectionId(int section) const {
    if (!m_pSections || section < 0 || section >= m_pSections->count()) {
        return QString();
    }
    if (m_pSections->isLibrary(section)) {
        return kLibrarySectionId;
    }
    return QStringLiteral("S:") + m_pSections->key(section);
}

QString SidebarKnob::identityOf(const SidebarKnobItem& item) const {
    switch (item.kind) {
    case SidebarKnobItem::Kind::TopSelection:
        return QStringLiteral("T:%1").arg(item.row);
    case SidebarKnobItem::Kind::Pin:
        return QStringLiteral("P:%1").arg(item.row);
    case SidebarKnobItem::Kind::SectionHeader:
        return QStringLiteral("H:") + sectionId(item.section);
    case SidebarKnobItem::Kind::MoreRow:
        return QStringLiteral("M:") + sectionId(item.section);
    case SidebarKnobItem::Kind::BottomButton:
        return QStringLiteral("B:");
    case SidebarKnobItem::Kind::Row: {
        // The keys from the top of the model, not the rows: a feature that
        // rebuilds its tree can change the rows.
        QStringList keys;
        const SidebarPath path = SidebarPath::fromIndex(
                item.source, QModelIndex(), m_pSections->keyFunction());
        for (const auto& step : path.steps()) {
            keys.append(step.key);
        }
        return QStringLiteral("R:") + sectionId(item.section) + QChar('|') +
                keys.join(QChar(0x1f));
    }
    case SidebarKnobItem::Kind::None:
        break;
    }
    return QString();
}

int SidebarKnob::headerPosition(const QList<SidebarKnobItem>& order, int section) const {
    for (int i = 0; i < order.size(); ++i) {
        if (order[i].kind == SidebarKnobItem::Kind::SectionHeader && order[i].section == section) {
            return i;
        }
    }
    return -1;
}

int SidebarKnob::positionIn(const QList<SidebarKnobItem>& order) const {
    if (order.isEmpty()) {
        return -1;
    }
    if (m_cursorId.isEmpty()) {
        // No knob action yet: start on the selected item when it shows.
        const QModelIndex selected = m_pSections ? m_pSections->selectedIndex() : QModelIndex();
        if (selected.isValid()) {
            for (int i = 0; i < order.size(); ++i) {
                if (order[i].kind == SidebarKnobItem::Kind::Row && order[i].source == selected) {
                    return i;
                }
            }
        }
    } else {
        for (int i = 0; i < order.size(); ++i) {
            if (identityOf(order[i]) == m_cursorId) {
                return i;
            }
        }
        // The item is gone or hidden: the header of its section.
        if (!m_cursorSectionId.isEmpty()) {
            for (int i = 0; i < order.size(); ++i) {
                if (order[i].kind == SidebarKnobItem::Kind::SectionHeader &&
                        sectionId(order[i].section) == m_cursorSectionId) {
                    return i;
                }
            }
        }
    }
    // The Library header.
    for (int i = 0; i < order.size(); ++i) {
        if (order[i].kind == SidebarKnobItem::Kind::SectionHeader &&
                m_pSections->isLibrary(order[i].section)) {
            return i;
        }
    }
    return 0;
}

SidebarKnobItem SidebarKnob::cursor() const {
    const QList<SidebarKnobItem> items = order();
    const int pos = positionIn(items);
    return pos >= 0 ? items[pos] : SidebarKnobItem();
}

int SidebarKnob::position() const {
    return positionIn(order());
}

void SidebarKnob::setCursor(const SidebarKnobItem& item) {
    m_cursorId = identityOf(item);
    m_cursorSectionId = sectionId(item.section);
}

void SidebarKnob::setCursorOnFirstRow(int section) {
    SidebarBreadcrumb* pBreadcrumb = m_pSections->breadcrumb(section);
    SidebarKnobItem item;
    item.section = section;
    const QList<QPersistentModelIndex> rows =
            pBreadcrumb ? pBreadcrumb->levelRows() : QList<QPersistentModelIndex>();
    int firstRow = 0;
    while (firstRow < rows.size() && !isEnabledRow(rows[firstRow])) {
        ++firstRow;
    }
    if (firstRow < rows.size()) {
        item.kind = SidebarKnobItem::Kind::Row;
        item.row = firstRow;
        item.source = rows[firstRow];
    } else if (pBreadcrumb && pBreadcrumb->levelHasMoreLine()) {
        item.kind = SidebarKnobItem::Kind::MoreRow;
    } else {
        item.kind = SidebarKnobItem::Kind::SectionHeader;
        item.source = QPersistentModelIndex(m_pSections->rootIndex(section));
    }
    setCursor(item);
}

void SidebarKnob::markAction() {
    m_hasAction = true;
    m_lastAction = m_clock();
}

void SidebarKnob::runHook(const QModelIndex& index) {
    if (m_activateHook && index.isValid()) {
        m_activateHook(index);
    }
}

int SidebarKnob::move(int steps) {
    const QList<SidebarKnobItem> items = order();
    if (items.isEmpty()) {
        return -1;
    }
    const int pos = std::clamp(positionIn(items) + steps, 0, static_cast<int>(items.size()) - 1);
    setCursor(items[pos]);
    markAction();
    emit changed();
    return pos;
}

SidebarKnobItem SidebarKnob::press() {
    const QList<SidebarKnobItem> items = order();
    const int pos = positionIn(items);
    if (pos < 0) {
        return SidebarKnobItem();
    }
    const SidebarKnobItem item = items[pos];
    setCursor(item);
    markAction();
    switch (item.kind) {
    case SidebarKnobItem::Kind::SectionHeader:
        // A stick: the feature reads it (the first time) and shows its view.
        runHook(item.source);
        m_pSections->activateHeader(item.section);
        setCursorOnFirstRow(item.section);
        break;
    case SidebarKnobItem::Kind::MoreRow: {
        m_pSections->open(item.section);
        SidebarBreadcrumb* pBreadcrumb = m_pSections->breadcrumb(item.section);
        if (pBreadcrumb && pBreadcrumb->pushMore()) {
            setCursorOnFirstRow(item.section);
        }
        break;
    }
    case SidebarKnobItem::Kind::Row: {
        const QPersistentModelIndex source = item.source;
        // The hook can load lazy children: check for children after it.
        runHook(source);
        if (!source.isValid() || !source.model()->hasChildren(source)) {
            // A list: the level and the cursor stay.
            break;
        }
        m_pSections->open(item.section);
        SidebarBreadcrumb* pBreadcrumb = m_pSections->breadcrumb(item.section);
        if (pBreadcrumb && pBreadcrumb->push(source)) {
            setCursorOnFirstRow(item.section);
        }
        break;
    }
    case SidebarKnobItem::Kind::TopSelection:
    case SidebarKnobItem::Kind::Pin:
    case SidebarKnobItem::Kind::BottomButton:
    case SidebarKnobItem::Kind::None:
        // The caller handles them.
        break;
    }
    emit changed();
    return item;
}

bool SidebarKnob::back() {
    if (!m_pSections) {
        return false;
    }
    const int open = m_pSections->openSection();
    // In the overview the Library section shows its level: BACK goes up
    // there when it is not at its root.
    int section = open;
    if (section < 0) {
        for (int i = 0; i < m_pSections->count(); ++i) {
            if (m_pSections->isLibrary(i)) {
                section = i;
                break;
            }
        }
    }
    SidebarBreadcrumb* pBreadcrumb = section >= 0 ? m_pSections->breadcrumb(section) : nullptr;
    if (!pBreadcrumb) {
        return false;
    }
    SidebarKnobItem target;
    target.section = section;
    if (pBreadcrumb->depth() > 0) {
        if (pBreadcrumb->isInMore()) {
            target.kind = SidebarKnobItem::Kind::MoreRow;
        } else {
            target.kind = SidebarKnobItem::Kind::Row;
            target.source = QPersistentModelIndex(pBreadcrumb->levelParent());
        }
        pBreadcrumb->pop();
        setCursor(target);
    } else if (open >= 0 && m_pSections->isLibrary(section) &&
            !m_pSections->libraryHeaderShown()) {
        // The root of a page without a header line: nothing above it.
        return false;
    } else if (open >= 0) {
        // At the root of the open section: the overview, on its header.
        target.kind = SidebarKnobItem::Kind::SectionHeader;
        target.source = QPersistentModelIndex(m_pSections->rootIndex(section));
        setCursor(target);
        m_pSections->closeToOverview();
    } else {
        return false;
    }
    markAction();
    emit changed();
    return true;
}

void SidebarKnob::enterFromTracks() {
    const QModelIndex selected = m_pSections ? m_pSections->selectedIndex() : QModelIndex();
    const QList<SidebarKnobItem> items = order();
    if (selected.isValid()) {
        bool found = false;
        for (const auto& item : items) {
            if (item.kind == SidebarKnobItem::Kind::Row && item.source == selected) {
                setCursor(item);
                found = true;
                break;
            }
        }
        if (!found) {
            const int header = headerPosition(items, m_pSections->sectionOf(selected));
            if (header >= 0) {
                setCursor(items[header]);
            }
        }
    }
    markAction();
    emit changed();
}

void SidebarKnob::syncToMouse(const QModelIndex& source) {
    const QList<SidebarKnobItem> items = order();
    for (const auto& item : items) {
        const bool isHeader = item.kind == SidebarKnobItem::Kind::SectionHeader;
        const bool match = source.isValid()
                ? ((isHeader || item.kind == SidebarKnobItem::Kind::Row) &&
                          item.source == source)
                : (isHeader && m_pSections->isLibrary(item.section));
        if (match) {
            setCursor(item);
            break;
        }
    }
    m_hasAction = false;
    emit changed();
}

// AI-generated (Claude Code). Start of AI-generated text.
void SidebarKnob::syncToOpenedLevel(int section) {
    setCursorOnFirstRow(section);
    m_hasAction = false;
    emit changed();
}
// End of AI-generated text.

void SidebarKnob::hideHighlight() {
    if (!isHighlightVisible()) {
        return;
    }
    m_hasAction = false;
    emit changed();
}

void SidebarKnob::setCursorOnTopSelection(int index) {
    if (index < 0 || index >= m_topSelections.size()) {
        return;
    }
    SidebarKnobItem item;
    item.kind = SidebarKnobItem::Kind::TopSelection;
    item.row = index;
    setCursor(item);
    emit changed();
}

bool SidebarKnob::isHighlightVisible() const {
    return m_hasAction && m_clock() - m_lastAction < kHighlightMs;
}

SidebarKnobItem SidebarKnob::highlighted() const {
    return isHighlightVisible() ? cursor() : SidebarKnobItem();
}

int SidebarKnob::msUntilHide() const {
    if (!isHighlightVisible()) {
        return 0;
    }
    return static_cast<int>(kHighlightMs - (m_clock() - m_lastAction));
}

// End of AI-generated text.
