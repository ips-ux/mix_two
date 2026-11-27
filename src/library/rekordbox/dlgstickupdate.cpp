// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/dlgstickupdate.h"

#include <QDialogButtonBox>
#include <QHash>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "moc_dlgstickupdate.cpp"

namespace mixxx {
namespace rekordbox {

namespace {

QString trackName(const QString& artist, const QString& title) {
    return artist.isEmpty() ? title : artist + QStringLiteral(" - ") + title;
}

QTreeWidgetItem* tickRow(QTreeWidgetItem* pParent, const StickUpdateItem& item) {
    auto* pRow = new QTreeWidgetItem(pParent, QStringList{item.text});
    pRow->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
    pRow->setCheckState(0, item.tickedAtStart ? Qt::Checked : Qt::Unchecked);
    return pRow;
}

} // namespace

DlgStickUpdate::DlgStickUpdate(QWidget* pParent,
        const QString& stickLabel,
        const StickTrackDiff& diff,
        const QList<StickHistory>& histories,
        const QList<StickUpdateItem>& items)
        : QDialog(pParent),
          m_pTree(new QTreeWidget(this)) {
    setWindowTitle(tr("Update from stick"));
    auto* pLayout = new QVBoxLayout(this);
    QString intro = tr("Mix Two found these changes on the stick \"%1\". "
                       "Select the changes to put into your library.")
                            .arg(stickLabel);
    if (!diff.unreadable.isEmpty()) {
        intro += QLatin1Char('\n') +
                tr("Mix Two cannot read the analysis of %n track(s) on the stick.",
                        nullptr,
                        static_cast<int>(diff.unreadable.size()));
    }
    auto* pIntro = new QLabel(intro, this);
    pIntro->setWordWrap(true);
    pLayout->addWidget(pIntro);

    m_pTree->setHeaderHidden(true);
    m_pTree->setColumnCount(1);
    pLayout->addWidget(m_pTree);

    QTreeWidgetItem* pTracks = nullptr;
    QTreeWidgetItem* pHistories = nullptr;
    QHash<int, QTreeWidgetItem*> trackRows;
    QHash<int, QTreeWidgetItem*> historyRows;
    m_rows.reserve(items.size());
    for (const StickUpdateItem& item : items) {
        const bool isHistory = item.kind == StickUpdateItemKind::History ||
                item.kind == StickUpdateItemKind::AddHistoryTracks;
        if (!isHistory) {
            if (!pTracks) {
                pTracks = new QTreeWidgetItem(m_pTree, QStringList{tr("Tracks")});
            }
            QTreeWidgetItem*& pTrack = trackRows[item.index];
            if (!pTrack) {
                const StickTrackRef& ref = diff.changes.at(item.index).stickTrack;
                pTrack = new QTreeWidgetItem(pTracks, QStringList{trackName(ref.artist, ref.title)});
            }
            m_rows.append(tickRow(pTrack, item));
            continue;
        }
        if (!pHistories) {
            pHistories = new QTreeWidgetItem(m_pTree, QStringList{tr("Histories")});
        }
        if (item.kind == StickUpdateItemKind::History) {
            QTreeWidgetItem* pHistory = tickRow(pHistories, item);
            historyRows.insert(item.index, pHistory);
            m_rows.append(pHistory);
            // The tracks that are not in the library, in grey.
            for (const StickHistoryTrack& track : histories.at(item.index).tracks) {
                if (track.libraryTrackId) {
                    continue;
                }
                auto* pMissing = new QTreeWidgetItem(pHistory,
                        QStringList{tr("Not in your library: %1")
                                            .arg(trackName(track.artist, track.title))});
                pMissing->setFlags(Qt::NoItemFlags);
            }
        } else {
            QTreeWidgetItem* pHistory = historyRows.value(item.index, pHistories);
            m_rows.append(tickRow(pHistory, item));
        }
    }
    m_pTree->expandAll();

    auto* pButtons = new QDialogButtonBox(this);
    QPushButton* pTake =
            pButtons->addButton(tr("Take the selected changes"), QDialogButtonBox::AcceptRole);
    pButtons->addButton(QDialogButtonBox::Cancel);
    pTake->setDefault(true);
    connect(pButtons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    pLayout->addWidget(pButtons);
    resize(560, 480);
}

QList<bool> DlgStickUpdate::ticks() const {
    QList<bool> result;
    result.reserve(m_rows.size());
    for (const QTreeWidgetItem* pRow : m_rows) {
        result.append(pRow->checkState(0) == Qt::Checked);
    }
    return result;
}

} // namespace rekordbox
} // namespace mixxx
// End of AI-generated text.
