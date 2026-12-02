#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The knob cursor of the drill-in sidebar: what a controller's browse knob
// (and BACK) moves through. It is separate from the mouse selection.
//
// The knob order is one flat list: the top selections (Library,
// Categories), the pinned playlists, then per section its header, and for
// the open section (the Library section in the overview) the rows of its
// open level, the "More" line included. A shrunk section has only its header
// in the order. A turn stops at both ends (no wrap).
//
// A press opens what the cursor points to: a header opens its section, a
// folder or "More" goes one level in, a list stays (the caller moves the
// focus to the tracks). BACK goes up one breadcrumb step; at the root of a
// section it goes to the overview; in the overview it does nothing.
//
// The highlight shows after a turn, a press or BACK, and hides
// `kHighlightMs` after the last one or at once after a mouse click. The
// clock is injected so tests can move time.

#include <QList>
#include <QObject>
#include <QPersistentModelIndex>
#include <QString>
#include <QStringList>
#include <functional>

class SidebarSections;

struct SidebarKnobItem {
    enum class Kind {
        None,
        TopSelection,
        Pin,
        SectionHeader,
        Row,
        MoreRow,
        // AI-generated (Claude Code): the button at the bottom of the
        // sidebar (Hot Cue Banks), last in the order on both pages.
        BottomButton,
    };
    Kind kind = Kind::None;
    // Section index for SectionHeader, Row and MoreRow; -1 otherwise.
    int section = -1;
    // Row in the open level for Row and MoreRow; the index in the list of
    // top selections or pins for those.
    int row = -1;
    // The sidebar model item of a header (invalid for the Library header)
    // or a row (invalid for the "More" line).
    QPersistentModelIndex source;
    // The shown text.
    QString label;

    bool isValid() const {
        return kind != Kind::None;
    }
};

class SidebarKnob : public QObject {
    Q_OBJECT
  public:
    // The highlight hides this long after the last knob action.
    static constexpr int kHighlightMs = 10000;

    using Clock = std::function<qint64()>;
    // Called for a row or a stick header before a press opens it, with its
    // model item: the widget emits clicked (and expanded for lazy children),
    // so the feature shows the tracks and fills the children first.
    using ActivateHook = std::function<void(const QModelIndex&)>;

    // `clock` gives a time in ms; the default is a monotonic clock.
    explicit SidebarKnob(SidebarSections* pSections,
            Clock clock = Clock(),
            QObject* pParent = nullptr);
    ~SidebarKnob() override;

    // The top selections and pinned playlists (empty until those exist).
    void setTopSelections(const QStringList& labels);
    void setPins(const QStringList& labels);
    // AI-generated (Claude Code). Start of AI-generated text.
    // The label of the button at the bottom of the sidebar; empty = none.
    // It is the last item of the order. A press returns it; the caller
    // clicks the button.
    void setBottomButton(const QString& label);
    // End of AI-generated text.
    void setActivateHook(ActivateHook hook);

    // The knob order of the current sidebar state.
    QList<SidebarKnobItem> order() const;
    // The item the cursor is on (also while the highlight is hidden).
    SidebarKnobItem cursor() const;
    // The position of the cursor in order(); -1 when the order is empty.
    int position() const;

    // Moves the cursor by `steps` items and shows the highlight. Stops at
    // the first and last item. Returns the new position.
    int move(int steps);
    // BROWSE press. Returns the item that was pressed (None when nothing).
    // After a header or a drill-in the cursor is on the first row of the
    // opened level (on the header when the level is empty); after a list
    // it stays on the list.
    SidebarKnobItem press();
    // BACK in the sidebar. Returns false when there is nothing to go back
    // to (the overview). After going up, the cursor is on the item that was
    // opened (the folder, the "More" line, or the section header).
    bool back();
    // BACK while the track list has focus: the focus goes to the sidebar
    // and the cursor goes to the selected item (the open list), shown.
    void enterFromTracks();
    // A mouse click on `source` (a row, or a section root for a header; an
    // invalid index is the Library header): the highlight hides and the next
    // turn starts from the clicked item.
    void syncToMouse(const QModelIndex& source);
    // AI-generated (Claude Code). Start of AI-generated text.
    // A mouse click (or Enter) opened a level of `section`: the cursor goes
    // to its first row, as after a press; the highlight stays hidden.
    void syncToOpenedLevel(int section);
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    // The track list (or another widget outside the sidebar) takes the
    // focus: the highlight hides at once. The cursor stays.
    void hideHighlight();
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    // Puts the cursor on the top selection number `index` (after a page
    // switch the cursor stays on the page selection). No highlight change.
    void setCursorOnTopSelection(int index);
    // End of AI-generated text.

    // True while the highlight shows.
    bool isHighlightVisible() const;
    // The highlighted item; None while the highlight is hidden.
    SidebarKnobItem highlighted() const;
    // Ms until the highlight hides (0 when hidden). The widget sets a timer.
    int msUntilHide() const;

  signals:
    // The cursor or the highlight changed (the widget repaints).
    void changed();

  private:
    // The identity of a section: stays the same when sections are added or
    // removed before it.
    QString sectionId(int section) const;
    // The identity of an item: kind, section and the key chain of its model
    // item, so the cursor finds its item again after a model reset.
    QString identityOf(const SidebarKnobItem& item) const;
    // AI-generated (Claude Code): adds the section headers, rows and "More"
    // lines of order() to `pItems`.
    void appendSectionItems(QList<SidebarKnobItem>* pItems) const;
    int positionIn(const QList<SidebarKnobItem>& order) const;
    int headerPosition(const QList<SidebarKnobItem>& order, int section) const;
    void setCursor(const SidebarKnobItem& item);
    // Puts the cursor on the first row of the open level of `section` (on
    // its header when the level is empty).
    void setCursorOnFirstRow(int section);
    void markAction();
    void runHook(const QModelIndex& index);

    SidebarSections* m_pSections;
    Clock m_clock;
    ActivateHook m_activateHook;
    QStringList m_topSelections;
    QStringList m_pins;
    // AI-generated (Claude Code): the bottom button label; empty = none.
    QString m_bottomButton;
    // The cursor; empty = not set yet (the selected item or the Library
    // header).
    QString m_cursorId;
    // The section of the cursor (for the fallback to its header).
    QString m_cursorSectionId;
    bool m_hasAction = false;
    qint64 m_lastAction = 0;
};

// End of AI-generated text.
