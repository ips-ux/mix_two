// AI-generated (Claude Code). Start of AI-generated text.
#include "library/export/stickcheckjob.h"

#include <QtConcurrentRun>

#include "moc_stickcheckjob.cpp"

namespace mixxx {

StickCheckJob::StickCheckJob(QObject* parent, Decide decide)
        : QObject(parent),
          m_decide(std::move(decide)) {
    connect(&m_watcher,
            &QFutureWatcherBase::finished,
            this,
            &StickCheckJob::slotFinished);
}

void StickCheckJob::start(
        const QString& stickRoot, const QHash<QString, StickRecord>& recordsByDeviceName) {
    m_ended = false;
    m_watcher.setFuture(QtConcurrent::run([stickRoot, recordsByDeviceName] {
        return rekordbox::checkStickBeforeExport(stickRoot, recordsByDeviceName);
    }));
}

void StickCheckJob::cancel() {
    if (m_ended) {
        return;
    }
    m_ended = true;
    emit exportStopped(StickCheckDecision::Cancel);
}

void StickCheckJob::slotFinished() {
    if (m_ended) {
        return;
    }
    const rekordbox::StickCheckBeforeExport result = m_watcher.result();
    if (!result.changes.isEmpty()) {
        emit aboutToAsk();
        const StickCheckDecision decision =
                m_decide ? m_decide(result.changes) : StickCheckDecision::Cancel;
        if (m_ended) {
            // cancel() while the warning showed.
            return;
        }
        if (decision != StickCheckDecision::Export) {
            m_ended = true;
            emit exportStopped(decision);
            return;
        }
    }
    m_ended = true;
    emit exportAllowed(result.historiesNow);
}

} // namespace mixxx
// End of AI-generated text.
