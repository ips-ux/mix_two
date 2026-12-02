#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QFutureWatcher>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

#include "library/dao/stickstatedao.h"
#include "library/rekordbox/stickupdate.h"

namespace mixxx {

/// What the DJ chose in the warning before an export, or with the cancel
/// button of the check.
enum class StickCheckDecision {
    Export,
    Cancel,
    UpdateFromStick,
};

/// Mix Two: the check before an export, on a worker thread. It reads the
/// stick (rekordbox::checkStickBeforeExport()) while the GUI stays usable.
/// When the stick has changes that the DJ did not take, it asks `decide`
/// (on the GUI thread). It ends with exactly one of `exportAllowed` and
/// `exportStopped`.
class StickCheckJob : public QObject {
    Q_OBJECT
  public:
    using Decide = std::function<StickCheckDecision(const rekordbox::StickChangesNotTaken&)>;

    StickCheckJob(QObject* parent, Decide decide);

    /// Starts the read of the stick at `stickRoot` on a worker thread.
    /// `recordsByDeviceName` is the record of the volume of the stick
    /// (StickStateDao::recordsOfVolume(), read on the GUI thread).
    void start(const QString& stickRoot, const QHash<QString, StickRecord>& recordsByDeviceName);

    /// Stops the check: `exportStopped(Cancel)` at once, and the result of
    /// the worker is ignored. The worker only reads; it ends on its own.
    void cancel();

    /// True while the worker reads the stick (also after cancel()).
    bool isRunning() const {
        return m_watcher.isRunning();
    }

  signals:
    /// The export can start. `historiesNow` holds the history names on the
    /// stick now, for the record after the export.
    void exportAllowed(const QStringList& historiesNow);
    /// No export.
    void exportStopped(mixxx::StickCheckDecision decision);
    /// The stick has changes: `decide` is called next.
    void aboutToAsk();

  private:
    void slotFinished();

    const Decide m_decide;
    QFutureWatcher<rekordbox::StickCheckBeforeExport> m_watcher;
    bool m_ended = false;
};

} // namespace mixxx
// End of AI-generated text.
