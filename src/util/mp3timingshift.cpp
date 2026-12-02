#include "util/mp3timingshift.h"

#include <mp3guessenc.h>

#include <QFile>
#include <QMutex>
#include <QMutexLocker>

namespace mixxx {

int mp3guessencTimingShiftCase(const QString& filePath) {
    // Protects the global variables of mp3guessenc during one call.
    static QMutex s_mutex;
    const QMutexLocker locker(&s_mutex);
    // AI-generated (Claude Code). Start of AI-generated text.
    // On Windows the library takes UTF-8 and opens the file with the wide
    // functions. On other systems it uses the narrow functions, which take
    // the encoding of the file system.
#ifdef Q_OS_WIN
    const QByteArray fileName = filePath.toUtf8();
#else
    const QByteArray fileName = QFile::encodeName(filePath);
#endif
    // End of AI-generated text.
    return mp3guessenc_timing_shift_case(fileName.constData());
}

} // namespace mixxx
