#include "library/rekordbox/devicelibraryplusexporter.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QSaveFile>
#include <QtDebug>
#include <algorithm>
#include <cmath>
#include <utility>

#include "library/rekordbox/anlztrackdata.h"
#include "library/rekordbox/anlzwriter.h"
#include "library/rekordbox/devicelibraryplusexportcleanup.h"
#include "library/rekordbox/devicelibraryplusmapping.h"
#include "library/rekordbox/devicelibraryplusstick.h"
#include "track/track.h"
#include "track/trackmetadata.h"

namespace mixxx {
namespace rekordbox {

namespace {

const QString kArtworkFolder = QStringLiteral("/PIONEER/Artwork/00001");
/// The folder of the crates. It is not translated: the next export must find
/// it again.
const QString kCratesFolderName = QStringLiteral("Crates");
const QString kPartSuffix = QStringLiteral(".mixtwo-part");
constexpr int kSmallArtworkSize = 80;
constexpr int kMediumArtworkSize = 240;
constexpr int kJpegQuality = 90;
/// The fileType of MP3 (spec F13).
constexpr int kMp3FileType = 1;
constexpr int kMaxFatNameLength = 255;

QString missingFileMessage() {
    return QCoreApplication::translate("DeviceLibraryPlus", "The track file is missing.");
}

QString fileTypeMessage() {
    return QCoreApplication::translate("DeviceLibraryPlus", "Players cannot play this file type.");
}

QString largeFileMessage() {
    return QCoreApplication::translate("DeviceLibraryPlus",
            "The file is larger than 4 GB. FAT32 cannot hold it.");
}

QString invalidMasterDbIdMessage() {
    return QCoreApplication::translate("DeviceLibraryPlus",
            "The library of Mix Two has no valid ID.");
}

QString stickFolderMessage() {
    return QCoreApplication::translate("DeviceLibraryPlus", "The stick folder does not exist.");
}

QString notInLibraryMessage() {
    return QCoreApplication::translate("DeviceLibraryPlus",
            "The track is not in the Mix Two library.");
}

QString copyFailedMessage(const QString& reason) {
    return QCoreApplication::translate("DeviceLibraryPlus",
            "Mix Two cannot copy the track to the stick: %1")
            .arg(reason);
}

QString artworkFailedMessage() {
    return QCoreApplication::translate("DeviceLibraryPlus", "Mix Two cannot write the artwork.");
}

QString olderCopyMessage() {
    return QCoreApplication::translate("DeviceLibraryPlus",
            "The stick has an older copy of this track. The playlist uses it.");
}

/// The folder of a stick path: the part before the last '/'.
QString folderOf(const QString& stickPath) {
    return stickPath.left(stickPath.lastIndexOf(QLatin1Char('/')));
}

/// The file name of a stick path: the part after the last '/'.
QString fileNameOf(const QString& stickPath) {
    return stickPath.mid(stickPath.lastIndexOf(QLatin1Char('/')) + 1);
}

// AI-generated (Claude Code). Start of AI-generated text.
/// True when `anlzFile` is a .DAT file where players look for the analysis of
/// the audio file `stickPath`.
bool isAnlzFileOf(const QString& stickPath, const QString& anlzFile) {
    static const QRegularExpression kPattern(QStringLiteral("^anlz[0-9]{4}\\.dat$"));
    return !anlzFile.isEmpty() &&
            dlpPathKey(folderOf(anlzFile)) == dlpPathKey(dlpAnlzFolder(stickPath)) &&
            kPattern.match(dlpPathKey(fileNameOf(anlzFile))).hasMatch();
}
// End of AI-generated text.

/// An ID of a typed row method; -1 (an error of the database) gives none.
std::optional<qint64> idOrNone(qint64 id) {
    if (id < 0) {
        return std::nullopt;
    }
    return id;
}

/// The row of a name in the artist, genre or key table. No row for an empty
/// name.
std::optional<qint64> idOfName(DeviceLibraryPlusDb* pDb,
        qint64 (DeviceLibraryPlusDb::*findOrAdd)(const QString&),
        const QString& name) {
    if (name.isEmpty()) {
        return std::nullopt;
    }
    return idOrNone((pDb->*findOrAdd)(name));
}

/// The file name with " (2)", " (3)", ... before the extension; number 1 gives
/// the name. The name is a fatSafeName(); the base is cut so that the result
/// has at most 255 UTF-16 units and the number stays.
QString numberedFileName(const QString& safeName, int number) {
    if (number <= 1) {
        return safeName;
    }
    const QString numberText = QStringLiteral(" (%1)").arg(number);
    const int dot = safeName.lastIndexOf(QLatin1Char('.'));
    QString base = dot > 0 ? safeName.left(dot) : safeName;
    const QString extension = dot > 0 ? safeName.mid(dot) : QString();
    const int maxBase = std::max(1,
            static_cast<int>(kMaxFatNameLength - numberText.size() - extension.size()));
    if (base.size() > maxBase) {
        base.truncate(maxBase);
        if (base.back().isHighSurrogate()) {
            base.chop(1);
        }
    }
    return base + numberText + extension;
}

/// The N of the stick path "/PIONEER/Artwork/00001/bN.jpg", or 0.
int artworkNumber(const QString& stickPath) {
    static const QRegularExpression kPattern(
            QStringLiteral("^/pioneer/artwork/00001/b([0-9]{1,9})\\.jpg$"));
    const QRegularExpressionMatch match = kPattern.match(dlpPathKey(stickPath));
    return match.hasMatch() ? match.captured(1).toInt() : 0;
}

/// A safe JPEG path below /PIONEER/Artwork: the export uses artwork only
/// there.
bool isArtworkPath(const QString& stickPath) {
    const QString key = dlpPathKey(stickPath);
    return dlpIsSafeStickPath(stickPath) && key.startsWith(QStringLiteral("/pioneer/artwork/")) &&
            key.endsWith(QStringLiteral(".jpg"));
}

/// A path below /Contents: the folder of the copies that the export makes.
bool isContentsPath(const QString& stickPath) {
    return dlpPathKey(stickPath).startsWith(QStringLiteral("/contents/"));
}

/// True when a file or a symbolic link (also a broken one) is at the path.
bool isTaken(const QFileInfo& info) {
    return info.exists() || info.isSymLink();
}

/// The 240x240 file of an image: "bN_m.jpg" next to "bN.jpg".
QString mediumArtworkPath(const QString& smallPath) {
    return smallPath.chopped(4) + QStringLiteral("_m.jpg");
}

/// The JPEG bytes of the two files of an image.
struct ArtworkBytes {
    QByteArray smallJpeg;
    QByteArray mediumJpeg;
};

QByteArray jpegBytes(const QImage& square, int size) {
    const QImage scaled =
            square.scaled(size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                    .convertToFormat(QImage::Format_RGB32);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly) || !scaled.save(&buffer, "JPEG", kJpegQuality)) {
        return QByteArray();
    }
    return bytes;
}

/// bN.jpg (80x80) and bN_m.jpg (240x240) from the centre square of the cover.
/// Empty bytes when the cover cannot be encoded.
ArtworkBytes artworkBytes(const QImage& cover) {
    const int side = std::min(cover.width(), cover.height());
    if (side <= 0) {
        return ArtworkBytes();
    }
    const QImage square = cover.copy(
            (cover.width() - side) / 2, (cover.height() - side) / 2, side, side);
    return ArtworkBytes{jpegBytes(square, kSmallArtworkSize), jpegBytes(square, kMediumArtworkSize)};
}

QByteArray readAllOf(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return file.readAll();
}

bool writeBytes(const QByteArray& bytes, const QString& path) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

/// Writes the two files of a new image. `smallPath` is the absolute path of
/// bN.jpg; neither file exists. On a failure no file of the image stays.
/// The folder of the files must be there (makeFolder()).
bool writeArtwork(const ArtworkBytes& bytes, const QString& smallPath) {
    if (!writeBytes(bytes.smallJpeg, smallPath)) {
        return false;
    }
    if (!writeBytes(bytes.mediumJpeg, mediumArtworkPath(smallPath))) {
        // The export made bN.jpg a moment ago; no row uses it.
        QFile::remove(smallPath);
        return false;
    }
    return true;
}

/// Copies the file to `target` through `<target>.mixtwo-part` and a rename,
/// so that a copy that does not finish never has the name of the target.
/// Returns an empty string, or the reason of the failure. The folder of the
/// target must be there (makeFolder()).
QString copyAudio(const QString& source, const QString& target) {
    const QString part = target + kPartSuffix;
    if (QFileInfo::exists(part)) {
        QFile leftover(part);
        if (!leftover.remove()) {
            return leftover.errorString();
        }
    }
    QFile sourceFile(source);
    if (!sourceFile.copy(part)) {
        const QString reason = sourceFile.errorString();
        QFile::remove(part);
        return reason;
    }
    QFile partFile(part);
    if (!partFile.rename(target)) {
        const QString reason = partFile.errorString();
        QFile::remove(part);
        return reason;
    }
    return QString();
}

/// The stick root with '/' and without a '/' at the end.
QString normalizedRoot(const QString& stickRoot) {
    QString root = QDir::cleanPath(QDir::fromNativeSeparators(stickRoot));
    if (root.endsWith(QLatin1Char('/'))) {
        root.chop(1);
    }
    return root;
}

} // namespace

DeviceLibraryPlusExporter::DeviceLibraryPlusExporter(DeviceLibraryPlusDb* pDb, Options options)
        : m_pDb(pDb),
          m_options(std::move(options)),
          m_root(normalizedRoot(m_options.stickRoot)) {
}

bool DeviceLibraryPlusExporter::prepare(QString* pErrorMessage) {
    // Ruling R10: refuse options that would write to a wrong place.
    const auto refuse = [pErrorMessage](const QString& message) {
        if (pErrorMessage) {
            *pErrorMessage = message;
        }
        return false;
    };
    if (m_options.masterDbId <= 0) {
        return refuse(invalidMasterDbIdMessage());
    }
    if (m_options.stickRoot.trimmed().isEmpty() || !QDir::isAbsolutePath(m_options.stickRoot) ||
            !QFileInfo(m_options.stickRoot).isDir()) {
        return refuse(stickFolderMessage());
    }
    for (const DlpContentRef& row : m_pDb->listContents()) {
        remember(row);
    }
    for (const auto& [imageId, stickPath] : m_pDb->listImages()) {
        m_imagePaths.insert(imageId, stickPath);
        m_nextImageNumber = std::max(m_nextImageNumber, artworkNumber(stickPath) + 1);
    }
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    m_kept = dlpReadKeptFiles(m_root);
    // End of AI-generated text.
    if (!m_pDb->lastErrorMessage().isEmpty() || !m_pDb->beginBatch()) {
        return failWithDbError(pErrorMessage);
    }
    return true;
}

// AI-generated (Claude Code). Start of AI-generated text.
DlpTrackResult DeviceLibraryPlusExporter::exportTrack(const DlpExportTrack& item) {
    return commitTrack(item, prepareTrack(item, planTrack(item)));
}

DlpTrackPlan DeviceLibraryPlusExporter::checkTrack(
        const DlpExportTrack& item, QString* pSkipReason) const {
    DlpTrackPlan plan;
    if (!m_pDb->lastErrorMessage().isEmpty()) {
        // The export cannot finish; write nothing more to the stick.
        *pSkipReason = m_pDb->lastErrorMessage();
        return plan;
    }
    // 1. The checks of the file.
    if (!item.pTrack) {
        *pSkipReason = missingFileMessage();
        return plan;
    }
    if (!item.pTrack->getId().isValid()) {
        // The ID is the masterContentId of the row.
        *pSkipReason = notInLibraryMessage();
        return plan;
    }
    plan.location = QDir::fromNativeSeparators(item.pTrack->getLocation());
    const QFileInfo source(plan.location);
    if (plan.location.isEmpty() || !source.isFile()) {
        *pSkipReason = missingFileMessage();
        return plan;
    }
    const int fileType = dlpFileType(source.suffix());
    if (fileType == 0) {
        *pSkipReason = fileTypeMessage();
        return plan;
    }
    if (source.size() > m_options.maxFileSize) {
        *pSkipReason = largeFileMessage();
        return plan;
    }
    plan.fileType = fileType;
    pSkipReason->clear();
    return plan;
}

DlpTrackPlan DeviceLibraryPlusExporter::planTrack(
        const DlpExportTrack& item, const QSet<QString>& pendingPathKeys) const {
    QString skipReason;
    DlpTrackPlan plan = checkTrack(item, &skipReason);
    if (!skipReason.isEmpty()) {
        return DlpTrackPlan();
    }
    const Track& track = *item.pTrack;
    const Placement placement = placementOf(track.getId().toVariant().toLongLong(),
            plan.location,
            track.getArtist(),
            track.getAlbum(),
            &pendingPathKeys);
    plan.stickPath = placement.target.stickPath;
    // AI-generated (Claude Code). Start of AI-generated text.
    plan.rowAnalysisFile = rowAnalysisFileOf(placement.ownRow);
    // End of AI-generated text.
    return plan;
}

// AI-generated (Claude Code). Start of AI-generated text.
QString DeviceLibraryPlusExporter::rowAnalysisFileOf(
        const std::optional<DlpContentRef>& row) const {
    if (!row || row->analysisDataFilePath.isEmpty()) {
        return QString();
    }
    return absolutePath(row->analysisDataFilePath);
}
// End of AI-generated text.

DlpPreparedTrack DeviceLibraryPlusExporter::prepareTrack(const DlpExportTrack& item,
        const DlpTrackPlan& plan,
        const QAtomicInteger<int>* pCancel) {
    DlpPreparedTrack prepared;
    if (pCancel && pCancel->loadAcquire() != 0) {
        prepared.cancelled = true;
        return prepared;
    }
    if (plan.stickPath.isEmpty() || !item.pTrack) {
        // The checks skip the track; commitTrack() gives the reason.
        return prepared;
    }
    prepared.stickPath = plan.stickPath;
    prepared.timingOffsetMs = rekordboxTimingOffsetMs(plan.location);
    if (plan.fileType == kMp3FileType) {
        prepared.mp3PcmFrames = dlpMpegPcmFrames(plan.location).value_or(0);
    }
    std::optional<AnlzTrackData> data = anlzTrackDataFrom(*item.pTrack,
            item.pWaveform,
            plan.stickPath,
            *prepared.timingOffsetMs,
            &prepared.anlzWarnings,
            &prepared.anlzError);
    // AI-generated (Claude Code). Start of AI-generated text.
    // One device library per stick: a row that the export updates keeps the
    // phrases of its analysis files when the track has none in memory (a
    // row of rekordbox, or an earlier export after Mix Two started again).
    prepared.rowAnalysisFile = plan.rowAnalysisFile;
    if (data && !data->phrases && !item.pTrack->getStickPhrases() &&
            !plan.rowAnalysisFile.isEmpty()) {
        if (const std::optional<AnlzStickPhrases> rowPhrases =
                        readAnlzStickPhrases(plan.rowAnalysisFile, *prepared.timingOffsetMs)) {
            anlzSetPhrases(&*data, *rowPhrases, &prepared.anlzWarnings);
        }
    }
    // End of AI-generated text.
    if (data) {
        data->mp3PcmFrames = prepared.mp3PcmFrames;
        prepared.anlzFiles = anlzFileSet(*data);
        prepared.hotCues = data->hotCues;
    }
    if (!item.cover.isNull()) {
        const ArtworkBytes bytes = artworkBytes(item.cover);
        prepared.artworkJpegs = std::make_pair(bytes.smallJpeg, bytes.mediumJpeg);
    }
    return prepared;
}

DlpTrackResult DeviceLibraryPlusExporter::commitTrack(
        const DlpExportTrack& item, DlpPreparedTrack prepared) {
    ++m_offeredTrackCount;
    DlpTrackResult result;
    const auto skip = [this, &result, &item](const QString& reason) {
        qDebug() << "Device Library Plus export: skipped a track:" << reason;
        result.contentId.reset();
        result.skipReason = reason;
        // Ruling R20: the playlists keep a row that the stick has for the
        // track already.
        if (item.pTrack && item.pTrack->getId().isValid()) {
            if (const std::optional<qint64> rowId = olderRowOf(*item.pTrack)) {
                m_exportedContentIds.insert(item.pTrack->getId(), *rowId);
                m_skippedTracksWithOlderRow.insert(item.pTrack->getId());
                result.warnings.append(olderCopyMessage());
            }
        }
        return result;
    };
    // 1. The checks of the file, again: the commit decides with the stick
    // and the rows as they are now.
    QString skipReason;
    const DlpTrackPlan checked = checkTrack(item, &skipReason);
    if (!skipReason.isEmpty()) {
        return skip(skipReason);
    }
    const Track& track = *item.pTrack;
    const QString& location = checked.location;
    const QFileInfo source(location);
    const int fileType = checked.fileType;

    // 2. The place of the audio file on the stick.
    const Placement placement = placementOf(
            track.getId().toVariant().toLongLong(), location, track.getArtist(), track.getAlbum());
    // Rulings R8 and R19: when another program has a row for the file, the
    // export updates that row below, as its own row.
    const std::optional<DlpContentRef>& ownRow = placement.ownRow;
    const Target& target = placement.target;

    // 3. The analysis data. A refusal skips the track before anything is
    // written. The prepared files are good only for the same stick path (the
    // DAT file holds it); else they are built here.
    // AI-generated (Claude Code). Start of AI-generated text.
    // The phrases of the row (prepareTrack()) are good only for the row
    // found now.
    const QString rowAnalysisFile = rowAnalysisFileOf(ownRow);
    const bool otherRow =
            prepared.rowAnalysisFile != rowAnalysisFile && !track.getStickPhrases();
    // End of AI-generated text.
    if (prepared.cancelled || prepared.stickPath != target.stickPath || otherRow) {
        DlpTrackPlan plan = checked;
        plan.stickPath = target.stickPath;
        plan.rowAnalysisFile = rowAnalysisFile;
        std::optional<std::pair<QByteArray, QByteArray>> jpegs =
                std::move(prepared.artworkJpegs);
        prepared = prepareTrack(item, plan);
        if (jpegs) {
            prepared.artworkJpegs = std::move(jpegs);
        }
    }
    result.warnings.append(prepared.anlzWarnings);
    if (!prepared.anlzFiles) {
        return skip(prepared.anlzError);
    }

    // 4. The audio file. A copy never replaces a file (targetOf()).
    const QString audioFile = absolutePath(target.stickPath);
    if (target.needsCopy) {
        observe(audioFile);
        if (!makeFolder(QFileInfo(audioFile).path())) {
            return skip(copyFailedMessage(QCoreApplication::translate(
                    "DeviceLibraryPlus", "Mix Two cannot make the folder.")));
        }
        const QString reason = copyAudio(location, audioFile);
        if (!reason.isEmpty()) {
            return skip(copyFailedMessage(reason));
        }
        m_bytesCopied += source.size();
        ++m_audioFilesCopied;
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    // 5. The ANLZ files. Players calculate the folder from the audio path, so
    // the files of a path always go to the same place. A row that is there
    // keeps its files when the bytes are the same, else they are replaced.
    // A row with another folder (an older export of Mix Two) gets the correct
    // one; finish() removes the old folder after the save.
    const AnlzFileSet& anlzFiles = *prepared.anlzFiles;
    QString error;
    QString anlzFile;
    if (ownRow && isAnlzFileOf(target.stickPath, ownRow->analysisDataFilePath) &&
            !m_doneAnlzFileKeys.contains(dlpPathKey(ownRow->analysisDataFilePath))) {
        anlzFile = ownRow->analysisDataFilePath;
    } else {
        // The row gets the letter case of the folders on the stick.
        anlzFile = diskStickPath(dlpAnlzFile(target.stickPath, m_usedAnlzFileKeys));
    }
    m_doneAnlzFileKeys.insert(dlpPathKey(anlzFile));
    const QString anlzFolder = folderOf(anlzFile);
    const QString anlzBaseName = fileNameOf(anlzFile).chopped(4);
    if (anlzFolderHasFileSet(absolutePath(anlzFolder), anlzFiles, anlzBaseName)) {
        ++m_anlzKept;
    } else {
        observe(absolutePath(anlzFolder));
        // writeAnlzFileSet() makes the folder too; here the export records
        // the folders that it makes.
        makeFolder(absolutePath(anlzFolder));
        if (!writeAnlzFileSet(anlzFiles, absolutePath(anlzFolder), &error, anlzBaseName)) {
            return skip(error);
        }
        ++m_anlzWritten;
    }
    // End of AI-generated text.

    // 6. The artwork.
    const std::optional<qint64> imageId = imageOf(item,
            ownRow,
            &result.warnings,
            prepared.artworkJpegs ? &*prepared.artworkJpegs : nullptr);
    // End of AI-generated text.

    // 7. The rows.
    DlpContent content;
    content.title = track.getTitle();
    content.artistId = idOfName(m_pDb, &DeviceLibraryPlusDb::findOrAddArtist, track.getArtist());
    content.composerId =
            idOfName(m_pDb, &DeviceLibraryPlusDb::findOrAddArtist, track.getComposer());
    content.genreId = idOfName(m_pDb, &DeviceLibraryPlusDb::findOrAddGenre, track.getGenre());
    content.keyId = idOfName(m_pDb, &DeviceLibraryPlusDb::findOrAddKey, dlpKeyName(track.getKey()));
    const QString album = track.getAlbum();
    if (!album.isEmpty()) {
        const QString albumArtist = track.getAlbumArtist();
        const std::optional<qint64> albumArtistId = albumArtist.isEmpty()
                ? content.artistId
                : idOfName(m_pDb, &DeviceLibraryPlusDb::findOrAddArtist, albumArtist);
        content.albumId = idOrNone(m_pDb->findOrAddAlbum(album, albumArtistId));
    }
    content.imageId = imageId;
    const RgbColor::optional_t color = track.getColor();
    content.colorId = dlpColorId(color
                    ? std::optional<QRgb>(static_cast<RgbColor::code_t>(*color))
                    : std::nullopt);
    content.bpmx100 = dlpBpmx100(track.getBpm());
    content.lengthSeconds = static_cast<int>(std::lround(track.getDuration()));
    content.rating = std::clamp(track.getRating(), 0, 5);
    content.releaseYear = TrackMetadata::parseCalendarYear(track.getYear());
    content.playCount = track.getTimesPlayed();
    content.hotCueAutoLoad = track.isHotCueAutoLoad();
    content.djComment = track.getComment();
    content.dateAdded = dlpDate(track.getDateAdded());
    content.dateCreated = content.dateAdded;
    content.path = target.stickPath;
    content.fileName = fileNameOf(target.stickPath);
    content.fileSize = QFileInfo(audioFile).size();
    content.fileType = fileType;
    content.bitrate = track.getBitrate();
    content.bitDepth = dlpBitDepth(location, fileType);
    content.samplingRate = static_cast<int>(track.getSampleRate().value());
    // AI-generated (Claude Code). Start of AI-generated text.
    // The row of another program keeps its library IDs, so that the other
    // program can find it again. Mix Two finds it by its path.
    if (ownRow && placement.otherProgramRow) {
        content.masterDbId = ownRow->masterDbId;
        content.masterContentId = ownRow->masterContentId;
    } else {
        content.masterDbId = m_options.masterDbId;
        content.masterContentId = track.getId().toVariant().toLongLong();
    }
    // End of AI-generated text.
    content.analysisDataFilePath = anlzFile;

    qint64 contentId = -1;
    if (ownRow) {
        contentId = ownRow->id;
        m_pDb->updateContent(contentId, content);
    } else {
        contentId = m_pDb->addContent(content);
    }
    if (contentId < 0 || !m_pDb->lastErrorMessage().isEmpty()) {
        return skip(m_pDb->lastErrorMessage());
    }

    // Rulings R17 and R18: the files that the row used before. finish()
    // removes those that no row uses after a good save.
    if (ownRow) {
        if (!ownRow->analysisDataFilePath.isEmpty() &&
                dlpPathKey(folderOf(ownRow->analysisDataFilePath)) != dlpPathKey(anlzFolder)) {
            m_replaced.anlzFolders.append(folderOf(ownRow->analysisDataFilePath));
        }
        if (ownRow->imageId && ownRow->imageId != content.imageId) {
            const QString oldImage = m_imagePaths.value(*ownRow->imageId);
            if (isArtworkPath(oldImage)) {
                m_replaced.imagePaths.append(oldImage);
            }
        }
    }
    if (target.replacedPath) {
        m_replaced.audioPaths.append(*target.replacedPath);
    }

    DlpContentRef row;
    row.id = contentId;
    row.path = content.path;
    row.masterDbId = content.masterDbId;
    row.masterContentId = content.masterContentId;
    row.analysisDataFilePath = content.analysisDataFilePath;
    row.imageId = content.imageId;
    remember(row);
    m_exportedContentIds.insert(track.getId(), contentId);
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    m_skippedTracksWithOlderRow.remove(track.getId());
    // End of AI-generated text.
    // AI-generated (Claude Code). Start of AI-generated text.
    m_hotCuesOfTracks.insert(track.getId(),
            TrackHotCues{prepared.hotCues, prepared.timingOffsetMs.value_or(0)});
    // End of AI-generated text.
    qDebug() << "Device Library Plus export: wrote" << content.path;
    result.contentId = contentId;
    return result;
}

bool DeviceLibraryPlusExporter::exportPlaylists(const QList<DlpExportPlaylist>& playlists,
        const QList<DlpExportPlaylist>& crates,
        QString* pErrorMessage) {
    if (!m_pDb->lastErrorMessage().isEmpty()) {
        return failWithDbError(pErrorMessage);
    }
    for (const DlpExportPlaylist& playlist : playlists) {
        if (!writePlaylist(playlist, 0)) {
            return failWithDbError(pErrorMessage);
        }
    }
    if (crates.isEmpty()) {
        return true;
    }
    std::optional<qint64> folderId = m_pDb->findFolder(kCratesFolderName, 0);
    if (!folderId && m_pDb->lastErrorMessage().isEmpty()) {
        folderId = idOrNone(m_pDb->addPlaylist(kCratesFolderName, 0, true));
    }
    if (!folderId || !m_pDb->lastErrorMessage().isEmpty()) {
        return failWithDbError(pErrorMessage);
    }
    for (const DlpExportPlaylist& crate : crates) {
        if (!writePlaylist(crate, *folderId)) {
            return failWithDbError(pErrorMessage);
        }
    }
    return true;
}

// AI-generated (Claude Code). Start of AI-generated text.
bool DeviceLibraryPlusExporter::exportHotCueBankLists(
        const QList<DlpExportHotCueBankList>& lists, QString* pErrorMessage) {
    if (!m_pDb->lastErrorMessage().isEmpty()) {
        return failWithDbError(pErrorMessage);
    }
    for (const DlpExportHotCueBankList& list : lists) {
        if (!writeHotCueBankList(list, 0)) {
            return failWithDbError(pErrorMessage);
        }
    }
    return true;
}

// AI-generated (Hermes implementer subagent). Start of AI-generated text.
bool DeviceLibraryPlusExporter::exportMyTags(
        const DlpExportMyTags& tags, QString* pErrorMessage) {
    if (!m_pDb->lastErrorMessage().isEmpty()) {
        return failWithDbError(pErrorMessage);
    }
    // The stick has four categories, with the IDs 1-4.
    constexpr int kCategoryCount = 4;
    const QList<DlpMyTag> stickRows = m_pDb->listMyTags();
    if (!m_pDb->lastErrorMessage().isEmpty()) {
        return failWithDbError(pErrorMessage);
    }
    // A new tag gets an ID above all IDs of the stick, so it never meets a
    // category ID or a random ID of rekordbox.
    qint64 maxId = kCategoryCount;
    QSet<qint64> categoryIds;
    for (const DlpMyTag& row : stickRows) {
        maxId = std::max(maxId, row.id);
        if (row.parentId == 0) {
            categoryIds.insert(row.id);
        }
    }

    const int levelCount = std::min(static_cast<int>(tags.levels.size()), kCategoryCount);
    // The `myTag_id` of each tag of each level.
    QList<QList<qint64>> tagIds;
    for (int level = 0; level < levelCount; ++level) {
        const DlpExportTagLevel& exported = tags.levels[level];
        const qint64 categoryId = level + 1;
        // The name of the level wins.
        const DlpMyTag category{categoryId, 0, level, exported.name, 1};
        if (categoryIds.contains(categoryId)) {
            m_pDb->updateMyTag(category);
        } else if (m_pDb->addMyTag(category) != categoryId) {
            return failWithDbError(pErrorMessage);
        }
        if (!m_pDb->lastErrorMessage().isEmpty()) {
            return failWithDbError(pErrorMessage);
        }

        // The tags of the stick in this category, in their order. A name
        // matches without regard to case; the stick keeps its spelling.
        QList<DlpMyTag> stickTags;
        QHash<QString, int> stickTagByName;
        for (const DlpMyTag& row : stickRows) {
            if (row.parentId == categoryId && row.id != categoryId) {
                const QString key = row.name.toCaseFolded();
                if (!stickTagByName.contains(key)) {
                    stickTagByName.insert(key, static_cast<int>(stickTags.size()));
                }
                stickTags.append(row);
            }
        }
        QSet<qint64> matchedIds;
        QHash<QString, qint64> idsOfThisExport;
        QList<qint64> idsOfLevel;
        int sequenceNo = 0;
        for (const QString& name : exported.tagNames) {
            const QString key = name.toCaseFolded();
            // Two tags of one level with the same name share one row.
            const auto doneIt = idsOfThisExport.constFind(key);
            if (doneIt != idsOfThisExport.constEnd()) {
                idsOfLevel.append(doneIt.value());
                continue;
            }
            const auto stickIt = stickTagByName.constFind(key);
            if (stickIt != stickTagByName.constEnd()) {
                DlpMyTag row = stickTags[stickIt.value()];
                row.sequenceNo = sequenceNo++;
                row.attribute = 0;
                m_pDb->updateMyTag(row);
                matchedIds.insert(row.id);
                idsOfThisExport.insert(key, row.id);
                idsOfLevel.append(row.id);
            } else {
                const qint64 id = ++maxId;
                if (m_pDb->addMyTag(DlpMyTag{id, categoryId, sequenceNo++, name, 0}) != id) {
                    return failWithDbError(pErrorMessage);
                }
                idsOfThisExport.insert(key, id);
                idsOfLevel.append(id);
            }
            if (!m_pDb->lastErrorMessage().isEmpty()) {
                return failWithDbError(pErrorMessage);
            }
        }
        // The other tags of the stick stay, after the tags of the library.
        for (DlpMyTag row : std::as_const(stickTags)) {
            if (matchedIds.contains(row.id)) {
                continue;
            }
            row.sequenceNo = sequenceNo++;
            m_pDb->updateMyTag(row);
            if (!m_pDb->lastErrorMessage().isEmpty()) {
                return failWithDbError(pErrorMessage);
            }
        }
        tagIds.append(idsOfLevel);
    }

    // The links of the tracks that this export wrote. A skipped track keeps
    // the links of its older row.
    for (auto it = m_exportedContentIds.constBegin(); it != m_exportedContentIds.constEnd(); ++it) {
        if (m_skippedTracksWithOlderRow.contains(it.key())) {
            continue;
        }
        QList<qint64> ids;
        for (const DlpExportTagRef& ref : tags.trackTags.value(it.key())) {
            if (ref.level < 0 || ref.level >= tagIds.size() || ref.tag < 0 ||
                    ref.tag >= tagIds[ref.level].size()) {
                continue;
            }
            const qint64 id = tagIds[ref.level][ref.tag];
            if (!ids.contains(id)) {
                ids.append(id);
            }
        }
        m_pDb->setMyTagContents(it.value(), ids);
        if (!m_pDb->lastErrorMessage().isEmpty()) {
            return failWithDbError(pErrorMessage);
        }
    }
    return true;
}
// End of AI-generated text.

bool DeviceLibraryPlusExporter::writeHotCueBankList(
        const DlpExportHotCueBankList& list, qint64 parentId) {
    // A list with the same name and kind in the same folder is the same list.
    std::optional<qint64> listId = m_pDb->findHotCueBankList(list.name, parentId, list.isFolder);
    if (!listId && m_pDb->lastErrorMessage().isEmpty()) {
        listId = idOrNone(m_pDb->addHotCueBankList(list.name, parentId, list.isFolder));
    }
    if (!listId || !m_pDb->lastErrorMessage().isEmpty()) {
        return false;
    }
    const std::optional<qint64> oldImageId = m_pDb->hotCueBankListImage(*listId);
    const std::optional<qint64> imageId = bankListImageOf(list.image, oldImageId);
    if (imageId != oldImageId) {
        m_pDb->setHotCueBankListImage(*listId, imageId);
        // The old artwork files go after a good save when no row uses them.
        if (oldImageId) {
            const QString oldImage = m_imagePaths.value(*oldImageId);
            if (isArtworkPath(oldImage)) {
                m_replaced.imagePaths.append(oldImage);
            }
        }
    }
    if (!m_pDb->lastErrorMessage().isEmpty()) {
        return false;
    }
    if (list.isFolder) {
        for (const DlpExportHotCueBankList& child : list.children) {
            if (!writeHotCueBankList(child, *listId)) {
                return false;
            }
        }
        return true;
    }
    // Best guess, to check with a list that rekordbox wrote: the sequence
    // number of an entry is its pad (A is 1, H is 8), and an empty pad has
    // no entry.
    QList<QPair<int, DlpCue>> cues;
    for (const DlpExportHotCueBank& bank : list.banks) {
        if (bank.slot < 0 || bank.slot >= 8) {
            continue;
        }
        if (const std::optional<DlpCue> cue = bankCue(bank)) {
            cues.append(qMakePair(bank.slot + 1, *cue));
        }
    }
    m_pDb->setHotCueBankListCues(*listId, cues);
    if (!m_pDb->lastErrorMessage().isEmpty()) {
        return false;
    }
    ++m_hotCueBankListCount;
    return true;
}

std::optional<DlpCue> DeviceLibraryPlusExporter::bankCue(const DlpExportHotCueBank& bank) const {
    const auto contentIt = m_exportedContentIds.constFind(bank.trackId);
    const auto cuesIt = m_hotCuesOfTracks.constFind(bank.trackId);
    if (contentIt == m_exportedContentIds.constEnd() || cuesIt == m_hotCuesOfTracks.constEnd()) {
        // Not exported, or an older row of the stick whose cues are unknown.
        return std::nullopt;
    }
    for (const AnlzCue& hotCue : cuesIt->hotCues) {
        if (hotCue.hotCue != bank.hotCueIndex + 1) {
            continue;
        }
        // The same time as the hot cue of the ANLZ files: audio time plus
        // the timing offset, never below 0.
        const auto usec = [&cuesIt](quint32 ms) {
            return std::max<qint64>(0, static_cast<qint64>(ms) + cuesIt->timingOffsetMs) * 1000;
        };
        DlpCue cue;
        cue.contentId = *contentIt;
        // Best guess, to check with a list that rekordbox wrote: the kind is
        // the hot cue number of the source cue (1-8), and the colour is one
        // of the eight colour IDs, as for a memory cue.
        cue.kind = hotCue.hotCue;
        cue.colorTableIndex = dlpColorId(hotCue.color);
        cue.comment = hotCue.comment;
        cue.inUsec = usec(hotCue.timeMs);
        if (hotCue.loopEndMs) {
            cue.outUsec = usec(*hotCue.loopEndMs);
        }
        return cue;
    }
    return std::nullopt;
}

std::optional<qint64> DeviceLibraryPlusExporter::bankListImageOf(
        const QImage& image, std::optional<qint64> oldImageId) {
    if (image.isNull()) {
        return std::nullopt;
    }
    const ArtworkBytes bytes = artworkBytes(image);
    if (bytes.smallJpeg.isEmpty() || bytes.mediumJpeg.isEmpty()) {
        return oldImageId;
    }
    // The files of an image are never written again: the same bytes keep
    // the image of the list.
    if (oldImageId) {
        const QString oldPath = m_imagePaths.value(*oldImageId);
        if (isArtworkPath(oldPath) &&
                readAllOf(absolutePath(oldPath)) == bytes.smallJpeg &&
                readAllOf(absolutePath(mediumArtworkPath(oldPath))) == bytes.mediumJpeg) {
            return oldImageId;
        }
    }
    // The artwork goes to the folder of the track artwork, as bN.jpg and
    // bN_m.jpg (best guess: no rekordbox stick with list artwork was
    // examined).
    const QString stickPath = freeArtworkPath();
    observe(absolutePath(stickPath));
    if (!makeFolder(QFileInfo(absolutePath(stickPath)).path()) ||
            !writeArtwork(bytes, absolutePath(stickPath))) {
        qWarning() << "Device Library Plus export: cannot write the artwork of a hot cue bank list";
        return oldImageId;
    }
    const std::optional<qint64> imageId = idOrNone(m_pDb->addImage(stickPath));
    if (imageId) {
        m_imagePaths.insert(*imageId, stickPath);
    }
    return imageId;
}
// End of AI-generated text.

bool DeviceLibraryPlusExporter::finish(
        QString* pErrorMessage, const std::function<bool()>& allowCleanup) {
    if (m_offeredTrackCount > 0 && m_exportedContentIds.isEmpty()) {
        // Ruling R20: every track was skipped, and the stick has no row of
        // any of them. The library on the stick does not change.
        if (pErrorMessage) {
            *pErrorMessage = dlpMessageNoTrackExported();
        }
        return false;
    }
    if (m_pDb->lastErrorMessage().isEmpty()) {
        m_pDb->updateContentCount();
    }
    if (!m_pDb->lastErrorMessage().isEmpty() || !m_pDb->commitBatch()) {
        return failWithDbError(pErrorMessage);
    }
    if (!m_pDb->save(pErrorMessage)) {
        // Nothing is removed: the library on the stick uses the old files.
        return false;
    }
    if (allowCleanup && !allowCleanup()) {
        // AI-generated (Hermes implementer subagent). Start of AI-generated text.
        // The stick keeps a record of the files, so that a later export can
        // remove them.
        if (replacedFileCount() > 0) {
            DlpReplacedFiles kept = m_kept;
            kept.anlzFolders += m_replaced.anlzFolders;
            kept.imagePaths += m_replaced.imagePaths;
            kept.audioPaths += m_replaced.audioPaths;
            dlpWriteKeptFiles(m_root, kept);
        }
        // End of AI-generated text.
        return true;
    }
    // Rulings R17 and R18: the new library is on the stick. Remove the
    // replaced files that no row uses now. This never fails the export.
    const QList<DlpContentRef> rows = m_pDb->listContents();
    if (!m_pDb->lastErrorMessage().isEmpty()) {
        qWarning() << "Device Library Plus export: cannot read the rows; no old file is removed";
        return true;
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // An image that an album, a playlist or a hot cue bank list uses stays.
    const QSet<qint64> sharedImageIds = m_pDb->imageIdsOfAlbumsAndPlaylists();
    if (!m_pDb->lastErrorMessage().isEmpty()) {
        qWarning() << "Device Library Plus export: cannot read the shared images; no old file "
                      "is removed";
        return true;
    }
    QSet<QString> sharedImageKeys;
    for (const qint64 imageId : sharedImageIds) {
        sharedImageKeys.insert(dlpPathKey(m_imagePaths.value(imageId)));
    }
    // End of AI-generated text.
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    // The files that earlier exports kept go with the replaced files. The
    // record keeps only the files that are still there.
    const bool hadKeptFiles = keptFileCount() > 0;
    m_replaced.anlzFolders += m_kept.anlzFolders;
    m_replaced.imagePaths += m_kept.imagePaths;
    m_replaced.audioPaths += m_kept.audioPaths;
    // End of AI-generated text.
    m_replaced.imagePaths.removeIf([&sharedImageKeys](const QString& path) {
        return sharedImageKeys.contains(dlpPathKey(path));
    });
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    QStringList notRemoved;
    const int removed = dlpRemoveReplacedFiles(
            m_root, m_replaced, rows, m_imagePaths, &notRemoved, m_options.diskPathObserver);
    if (hadKeptFiles || !notRemoved.isEmpty()) {
        dlpWriteKeptFiles(m_root, dlpKeptFilesOf(notRemoved));
    }
    // End of AI-generated text.
    qDebug() << "Device Library Plus export: removed" << removed << "replaced files";
    return true;
}

qint64 DeviceLibraryPlusExporter::bytesToCopy(const QList<DlpCopyCandidate>& tracks) const {
    qint64 total = 0;
    for (const DlpCopyCandidate& candidate : tracks) {
        // The same checks as the start of exportTrack(): a track that it skips
        // copies nothing.
        const QString location = QDir::fromNativeSeparators(candidate.location);
        const QFileInfo source(location);
        if (!candidate.trackId.isValid() || location.isEmpty() || !source.isFile() ||
                dlpFileType(source.suffix()) == 0 || source.size() > m_options.maxFileSize) {
            continue;
        }
        const Placement placement = placementOf(candidate.trackId.toVariant().toLongLong(),
                location,
                candidate.artist,
                candidate.album);
        if (placement.target.needsCopy) {
            total += source.size();
        }
    }
    return total;
}

DeviceLibraryPlusExporter::Placement DeviceLibraryPlusExporter::placementOf(qint64 trackId,
        const QString& location,
        const QString& artist,
        const QString& album,
        const QSet<QString>* pPendingPathKeys) const {
    Placement placement;
    if (const auto it = m_ownRows.constFind(trackId); it != m_ownRows.constEnd()) {
        placement.ownRow = *it;
    }
    const std::optional<QString> ownStickPath = stickPathOf(location);
    if (ownStickPath && !placement.ownRow) {
        // Ruling R8: the file is on the stick, and another program has a row
        // for it. targetOf() keeps the path of the row.
        const auto it = m_otherRowsByPath.constFind(dlpPathKey(*ownStickPath));
        if (it != m_otherRowsByPath.constEnd()) {
            placement.ownRow = *it;
            placement.otherProgramRow = true;
        }
    }
    placement.target =
            targetOf(artist, album, location, ownStickPath, placement.ownRow, pPendingPathKeys);
    if (placement.target.otherRow) {
        placement.ownRow = placement.target.otherRow;
        placement.otherProgramRow = true;
    }
    return placement;
}

std::optional<QString> DeviceLibraryPlusExporter::stickPathOf(const QString& location) const {
    if (!dlpPathKey(location).startsWith(dlpPathKey(m_root) + QLatin1Char('/'))) {
        return std::nullopt;
    }
    return location.mid(m_root.size());
}

DeviceLibraryPlusExporter::Target DeviceLibraryPlusExporter::targetOf(const QString& artist,
        const QString& album,
        const QString& location,
        const std::optional<QString>& ownStickPath,
        const std::optional<DlpContentRef>& ownRow,
        const QSet<QString>* pPendingPathKeys) const {
    // A file that is on the stick already stays where it is. The check comes
    // first, so that such a file is never copied.
    if (ownStickPath) {
        if (ownRow && dlpPathKey(ownRow->path) == dlpPathKey(*ownStickPath)) {
            // The same file; keep the letter case of the row.
            return Target{ownRow->path, false, std::nullopt, std::nullopt};
        }
        return Target{*ownStickPath, false, std::nullopt, std::nullopt};
    }
    const qint64 size = QFileInfo(location).size();
    Target result;
    // The path of an own row passed dlpIsSafeStickPath() (remember()); a row
    // with a path that did not has no path here.
    if (ownRow && !ownRow->path.isEmpty()) {
        const QFileInfo onStick(absolutePath(ownRow->path));
        if (!isTaken(onStick)) {
            return Target{ownRow->path, true, std::nullopt, std::nullopt};
        }
        if (!isContentsPath(ownRow->path) ||
                (onStick.isFile() && !onStick.isSymLink() && onStick.size() == size)) {
            // The same size: the same file. A file outside /Contents is the
            // DJ's own file; the export never copies over it.
            return Target{ownRow->path, false, std::nullopt, std::nullopt};
        }
        // Ruling R18: the copy in /Contents is not the file of the track now.
        // The new copy gets a new name below; the old one stays until the
        // save.
        result.replacedPath = ownRow->path;
    }
    // A new file in /Contents. A file there that no row uses and that has the
    // size of the track is the track (spec 7.3).
    const QString safeName = fatSafeName(QFileInfo(location).fileName());
    for (int number = 1;; ++number) {
        // AI-generated (Hermes implementer subagent). Start of AI-generated text.
        // The row gets the letter case of the folders on the stick.
        const QString candidate = diskStickPath(
                dlpAudioStickPath(artist, album, numberedFileName(safeName, number)));
        // End of AI-generated text.
        const QString key = dlpPathKey(candidate);
        const QFileInfo onStick(absolutePath(candidate));
        // AI-generated (Claude Code). Start of AI-generated text.
        // A pending path is used as soon as the track before is exported.
        if (m_usedPathKeys.contains(key) || (pPendingPathKeys && pPendingPathKeys->contains(key))) {
            // End of AI-generated text.
            // Ruling R19: rekordbox put the track at the same place. The file
            // there has the size of the track, so it is the track: the
            // export updates the row of the other program (as Ruling R8) and
            // keeps the letter case of its path.
            const auto it = m_otherRowsByPath.constFind(key);
            if (!ownRow && it != m_otherRowsByPath.constEnd() && onStick.isFile() &&
                    !onStick.isSymLink() && onStick.size() == size) {
                result.stickPath = it->path.isEmpty() ? candidate : it->path;
                result.otherRow = *it;
                return result;
            }
            continue;
        }
        if (!isTaken(onStick)) {
            result.stickPath = candidate;
            result.needsCopy = true;
            return result;
        }
        if (onStick.isFile() && !onStick.isSymLink() && onStick.size() == size) {
            result.stickPath = candidate;
            result.needsCopy = false;
            return result;
        }
    }
}

// AI-generated (Hermes implementer subagent). Start of AI-generated text.
void DeviceLibraryPlusExporter::observe(const QString& diskPath) const {
    if (m_options.diskPathObserver) {
        m_options.diskPathObserver(diskPath);
    }
}

// AI-generated (Hermes implementer subagent, opus 5.5). Start of AI-generated text.
bool DeviceLibraryPlusExporter::makeFolder(const QString& folder) {
    // The folders of the path that are not there, from the top down.
    QStringList missing;
    QString path = QDir::cleanPath(folder);
    while (!path.isEmpty() && !QFileInfo(path).exists()) {
        missing.prepend(path);
        const QString parent = QFileInfo(path).path();
        if (parent == path) {
            break;
        }
        path = parent;
    }
    const bool made = QDir().mkpath(folder);
    for (const QString& missingFolder : std::as_const(missing)) {
        if (QFileInfo(missingFolder).isDir()) {
            m_madeFolders.append(missingFolder);
        }
    }
    return made;
}

int DeviceLibraryPlusExporter::removeEmptyMadeFolders() {
    int removed = 0;
    // The deepest folders first: a folder is empty after its sub-folders go.
    for (auto it = m_madeFolders.crbegin(); it != m_madeFolders.crend(); ++it) {
        // rmdir() removes a folder only when it is empty.
        if (QDir().rmdir(*it)) {
            ++removed;
        }
    }
    m_madeFolders.clear();
    return removed;
}
// End of AI-generated text.
// End of AI-generated text.

QString DeviceLibraryPlusExporter::absolutePath(const QString& stickPath) const {
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    return m_root + diskStickPath(stickPath);
    // End of AI-generated text.
}

// AI-generated (Hermes implementer subagent). Start of AI-generated text.
QString DeviceLibraryPlusExporter::diskStickPath(const QString& stickPath) const {
    const QStringList names = stickPath.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    QString resolved;
    bool onDisk = true;
    for (int i = 0; i < names.size(); ++i) {
        const QString& name = names.at(i);
        if (onDisk) {
            const QString key = dlpPathKey(resolved + QLatin1Char('/') + name);
            const auto it = m_diskFolders.constFind(key);
            if (it != m_diskFolders.constEnd()) {
                resolved = *it;
                continue;
            }
            const QString parent = m_root + (resolved.isEmpty() ? QStringLiteral("/") : resolved);
            const QString found = dlpFindPathNoCase(parent, name);
            if (!found.isEmpty()) {
                const QFileInfo info(found);
                resolved += QLatin1Char('/') + info.fileName();
                if (i + 1 < names.size() && info.isDir()) {
                    m_diskFolders.insert(key, resolved);
                }
                continue;
            }
            // The rest of the names are not on the stick.
            onDisk = false;
        }
        resolved += QLatin1Char('/') + name;
    }
    return resolved;
}
// End of AI-generated text.

std::optional<qint64> DeviceLibraryPlusExporter::olderRowOf(const Track& track) const {
    const auto own = m_ownRows.constFind(track.getId().toVariant().toLongLong());
    if (own != m_ownRows.constEnd()) {
        return own->id;
    }
    const std::optional<QString> stickPath =
            stickPathOf(QDir::fromNativeSeparators(track.getLocation()));
    if (stickPath) {
        const auto other = m_otherRowsByPath.constFind(dlpPathKey(*stickPath));
        if (other != m_otherRowsByPath.constEnd()) {
            return other->id;
        }
    }
    return std::nullopt;
}

QString DeviceLibraryPlusExporter::freeArtworkPath() {
    for (;; ++m_nextImageNumber) {
        // AI-generated (Hermes implementer subagent). Start of AI-generated text.
        const QString smallPath =
                diskStickPath(kArtworkFolder) + QStringLiteral("/b%1.jpg").arg(m_nextImageNumber);
        // End of AI-generated text.
        if (!isTaken(QFileInfo(absolutePath(smallPath))) &&
                !isTaken(QFileInfo(absolutePath(mediumArtworkPath(smallPath))))) {
            return smallPath;
        }
    }
}

std::optional<qint64> DeviceLibraryPlusExporter::imageOf(const DlpExportTrack& item,
        const std::optional<DlpContentRef>& ownRow,
        QStringList* pWarnings,
        const std::pair<QByteArray, QByteArray>* pJpegs) {
    if (item.cover.isNull()) {
        return std::nullopt;
    }
    if (item.coverHash) {
        // This export has an image of this cover already.
        const auto it = m_imageIdsByCoverHash.constFind(*item.coverHash);
        if (it != m_imageIdsByCoverHash.constEnd()) {
            return *it;
        }
    }
    const auto rememberCover = [this, &item](qint64 imageId) {
        if (item.coverHash) {
            m_imageIdsByCoverHash.insert(*item.coverHash, imageId);
        }
        return std::optional<qint64>(imageId);
    };
    std::optional<qint64> rowImageId;
    QString rowImagePath;
    if (ownRow && ownRow->imageId) {
        const QString path = m_imagePaths.value(*ownRow->imageId);
        if (isArtworkPath(path)) {
            rowImageId = ownRow->imageId;
            rowImagePath = path;
        }
    }

    // AI-generated (Claude Code). Start of AI-generated text.
    const ArtworkBytes bytes =
            pJpegs ? ArtworkBytes{pJpegs->first, pJpegs->second} : artworkBytes(item.cover);
    // End of AI-generated text.
    if (bytes.smallJpeg.isEmpty() || bytes.mediumJpeg.isEmpty()) {
        pWarnings->append(artworkFailedMessage());
        return rowImageId;
    }
    // Ruling R17: the files of an image are never written again. The same
    // bytes: the track keeps its image.
    if (rowImageId &&
            readAllOf(absolutePath(rowImagePath)) == bytes.smallJpeg &&
            readAllOf(absolutePath(mediumArtworkPath(rowImagePath))) == bytes.mediumJpeg) {
        return rememberCover(*rowImageId);
    }
    // Other bytes: a new image, with a number that no row and no file has.
    const QString stickPath = freeArtworkPath();
    observe(absolutePath(stickPath));
    if (!makeFolder(QFileInfo(absolutePath(stickPath)).path()) ||
            !writeArtwork(bytes, absolutePath(stickPath))) {
        pWarnings->append(artworkFailedMessage());
        // The row keeps its image; its files did not change.
        return rowImageId;
    }
    const std::optional<qint64> imageId = idOrNone(m_pDb->addImage(stickPath));
    if (!imageId) {
        return std::nullopt;
    }
    ++m_nextImageNumber;
    m_imagePaths.insert(*imageId, stickPath);
    return rememberCover(*imageId);
}

void DeviceLibraryPlusExporter::remember(const DlpContentRef& row) {
    // Important 4: a path of the database that does not pass
    // dlpIsSafeStickPath() is not used. The track gets a new place, and
    // the files of the bad path are never touched.
    DlpContentRef own = row;
    if (!dlpIsSafeStickPath(own.path)) {
        own.path.clear();
    }
    if (!dlpIsSafeStickPath(own.analysisDataFilePath)) {
        own.analysisDataFilePath.clear();
    }
    if (row.masterDbId == m_options.masterDbId) {
        // The first row of a track wins, as in findContentByMaster(); a row of
        // this export replaces the one that it updated.
        const auto it = m_ownRows.constFind(own.masterContentId);
        if (it == m_ownRows.constEnd() || it->id == own.id) {
            m_ownRows.insert(own.masterContentId, own);
        }
    } else {
        // The same rule for the rows of other programs, by path.
        const QString key = dlpPathKey(row.path);
        const auto it = m_otherRowsByPath.constFind(key);
        if (it == m_otherRowsByPath.constEnd() || it->id == own.id) {
            m_otherRowsByPath.insert(key, own);
        }
    }
    // The paths of all rows count as used, also those that are not safe.
    if (!row.path.isEmpty()) {
        m_usedPathKeys.insert(dlpPathKey(row.path));
    }
    if (!row.analysisDataFilePath.isEmpty()) {
        m_usedAnlzFileKeys.insert(dlpPathKey(row.analysisDataFilePath));
    }
}

bool DeviceLibraryPlusExporter::writePlaylist(const DlpExportPlaylist& playlist, qint64 parentId) {
    QList<qint64> contentIds;
    for (const TrackId& trackId : playlist.trackIds) {
        const auto it = m_exportedContentIds.constFind(trackId);
        if (it != m_exportedContentIds.constEnd()) {
            contentIds.append(*it);
        }
    }
    std::optional<qint64> playlistId = m_pDb->findPlaylistOnly(playlist.name, parentId);
    if (!playlistId && m_pDb->lastErrorMessage().isEmpty()) {
        playlistId = idOrNone(m_pDb->addPlaylist(playlist.name, parentId, false));
    }
    if (!playlistId || !m_pDb->lastErrorMessage().isEmpty()) {
        return false;
    }
    m_pDb->setPlaylistContents(*playlistId, contentIds);
    if (!m_pDb->lastErrorMessage().isEmpty()) {
        return false;
    }
    ++m_playlistCount;
    return true;
}

bool DeviceLibraryPlusExporter::failWithDbError(QString* pErrorMessage) const {
    if (pErrorMessage) {
        *pErrorMessage = m_pDb->lastErrorMessage();
    }
    return false;
}

} // namespace rekordbox
} // namespace mixxx
