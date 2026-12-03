// AI-generated (Claude Code). Start of AI-generated text.
#include "library/rekordbox/stickupdate.h"

#include <rekordbox_anlz.h>

#include <QRegularExpression>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <algorithm>
#include <cstdlib>
#include <exception>
#include <memory>
#include <sstream>

#include "library/rekordbox/anlzwriter.h"
#include "library/rekordbox/devicelibraryplusdb.h"
#include "library/rekordbox/devicelibraryplusmapping.h"
#include "library/rekordbox/legacyextpdb.h"
#include "library/rekordbox/legacyfromdlp.h"
#include "library/rekordbox/legacylibrary.h"
#include "library/rekordbox/legacytodlp.h"
#include "library/rekordbox/rekordboxbeats.h"
#include "library/rekordbox/rekordboxconstants.h"
#include "track/beats.h"
#include "track/cue.h"
#include "track/track.h"

namespace mixxx {
namespace rekordbox {

namespace {

const QString kPlusFile = QStringLiteral("/PIONEER/rekordbox/exportLibrary.db");
const QString kLegacyFile = QStringLiteral("/PIONEER/rekordbox/export.pdb");

QString text(const char* source) {
    return QCoreApplication::translate("StickUpdate", source);
}

QString text(const char* source, int n) {
    return QCoreApplication::translate("StickUpdate", source, nullptr, n);
}

QString cleanRoot(const QString& stickRoot) {
    QString root = QDir::fromNativeSeparators(QDir::cleanPath(stickRoot));
    while (root.endsWith(QLatin1Char('/'))) {
        root.chop(1);
    }
    return root;
}

bool isSameTime(quint32 a, quint32 b) {
    return std::abs(static_cast<qint64>(a) - static_cast<qint64>(b)) <=
            static_cast<qint64>(kStickUpdateToleranceMs);
}

bool isSameEnd(const std::optional<quint32>& a, const std::optional<quint32>& b) {
    if (a.has_value() != b.has_value()) {
        return false;
    }
    return !a.has_value() || isSameTime(*a, *b);
}

bool isSameRgb(const std::optional<QRgb>& a, const std::optional<QRgb>& b) {
    if (a.has_value() != b.has_value()) {
        return false;
    }
    return !a.has_value() || (*a & 0xffffff) == (*b & 0xffffff);
}

bool isSameHotCue(const AnlzCue& a, const AnlzCue& b) {
    return a.hotCue == b.hotCue && isSameTime(a.timeMs, b.timeMs) &&
            isSameEnd(a.loopEndMs, b.loopEndMs) && a.comment == b.comment &&
            isSameRgb(a.color, b.color);
}

/// A memory cue keeps one of the 8 colour IDs on the stick, so the IDs are
/// compared.
bool isSameMemoryCue(const AnlzCue& a, const AnlzCue& b) {
    return isSameTime(a.timeMs, b.timeMs) && isSameEnd(a.loopEndMs, b.loopEndMs) &&
            a.comment == b.comment && dlpColorId(a.color) == dlpColorId(b.color);
}

template<typename Same>
bool isSameList(const QList<AnlzCue>& a, const QList<AnlzCue>& b, Same same) {
    if (a.size() != b.size()) {
        return false;
    }
    for (int i = 0; i < a.size(); ++i) {
        if (!same(a[i], b[i])) {
            return false;
        }
    }
    return true;
}

QList<AnlzCue> sortedHotCues(QList<AnlzCue> cues) {
    std::stable_sort(cues.begin(), cues.end(), [](const AnlzCue& a, const AnlzCue& b) {
        return a.hotCue < b.hotCue;
    });
    return cues;
}

/// The memory cues without an end (`loops` false) or with an end (`loops`
/// true), by time.
QList<AnlzCue> memoryCuesOf(const QList<AnlzCue>& cues, bool loops) {
    QList<AnlzCue> result;
    for (const AnlzCue& cue : cues) {
        if (cue.loopEndMs.has_value() == loops) {
            result.append(cue);
        }
    }
    std::stable_sort(result.begin(), result.end(), [](const AnlzCue& a, const AnlzCue& b) {
        return a.timeMs < b.timeMs;
    });
    return result;
}

bool isSameGrid(const QVector<StickBeat>& a, const QVector<StickBeat>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (int i = 0; i < a.size(); ++i) {
        if (!isSameTime(a[i].timeMs, b[i].timeMs) || a[i].bpmx100 != b[i].bpmx100) {
            return false;
        }
    }
    return true;
}

/// The ms of a stick value without the MP3 offset; never below 0.
quint32 withoutOffset(quint32 stickMs, int timingOffsetMs) {
    const qint64 ms = static_cast<qint64>(stickMs) - timingOffsetMs;
    return ms < 0 ? 0 : static_cast<quint32>(ms);
}

QString fromUtf16Be(const std::string& bytes) {
    QString result;
    for (size_t i = 0; i + 1 < bytes.size(); i += 2) {
        const auto unit = static_cast<char16_t>(
                (static_cast<unsigned char>(bytes[i]) << 8) |
                static_cast<unsigned char>(bytes[i + 1]));
        if (unit == 0) {
            break;
        }
        result.append(QChar(unit));
    }
    return result;
}

QByteArray readFile(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return file.readAll();
}

/// Reads one ANLZ file into `pAnalysis`: the grid when `readGrid`, the cues
/// when `readCues`. False when the file cannot be parsed.
bool readAnlzFile(const QByteArray& bytes,
        int timingOffsetMs,
        bool readGrid,
        bool readCues,
        StickTrackAnalysis* pAnalysis) {
    try {
        std::istringstream stream(std::string(bytes.constData(), bytes.size()));
        kaitai::kstream ks(&stream);
        rekordbox_anlz_t anlz(&ks);
        QList<AnlzCue> hotCues;
        QList<AnlzCue> memoryCues;
        bool hasExtendedCues = false;
        for (const auto& section : *anlz.sections()) {
            switch (section->fourcc()) {
            case rekordbox_anlz_t::SECTION_TAGS_BEAT_GRID: {
                if (!readGrid) {
                    break;
                }
                auto* pTag = static_cast<rekordbox_anlz_t::beat_grid_tag_t*>(section->body());
                for (const auto& beat : *pTag->beats()) {
                    pAnalysis->beats.append(StickBeat{
                            withoutOffset(beat->time(), timingOffsetMs),
                            static_cast<int>(beat->tempo())});
                }
            } break;
            case rekordbox_anlz_t::SECTION_TAGS_CUES: {
                if (!readCues || hasExtendedCues) {
                    break;
                }
                auto* pTag = static_cast<rekordbox_anlz_t::cue_tag_t*>(section->body());
                const bool isHotCueList =
                        pTag->type() == rekordbox_anlz_t::CUE_LIST_TYPE_HOT_CUES;
                for (const auto& entry : *pTag->cues()) {
                    AnlzCue cue;
                    cue.hotCue = isHotCueList ? static_cast<int>(entry->hot_cue()) : 0;
                    cue.timeMs = withoutOffset(entry->time(), timingOffsetMs);
                    if (entry->type() == rekordbox_anlz_t::CUE_ENTRY_TYPE_LOOP) {
                        cue.loopEndMs = withoutOffset(entry->loop_time(), timingOffsetMs);
                    }
                    (isHotCueList ? hotCues : memoryCues).append(cue);
                }
            } break;
            case rekordbox_anlz_t::SECTION_TAGS_CUES_2: {
                if (!readCues) {
                    break;
                }
                if (!hasExtendedCues) {
                    // The extended list has the comments and colours: it
                    // replaces the plain list.
                    hasExtendedCues = true;
                    hotCues.clear();
                    memoryCues.clear();
                }
                auto* pTag = static_cast<rekordbox_anlz_t::cue_extended_tag_t*>(section->body());
                const bool isHotCueList =
                        pTag->type() == rekordbox_anlz_t::CUE_LIST_TYPE_HOT_CUES;
                for (const auto& entry : *pTag->cues()) {
                    AnlzCue cue;
                    cue.hotCue = isHotCueList ? static_cast<int>(entry->hot_cue()) : 0;
                    cue.timeMs = withoutOffset(entry->time(), timingOffsetMs);
                    if (entry->type() == rekordbox_anlz_t::CUE_ENTRY_TYPE_LOOP) {
                        cue.loopEndMs = withoutOffset(entry->loop_time(), timingOffsetMs);
                    }
                    cue.comment = fromUtf16Be(entry->comment());
                    if (isHotCueList) {
                        cue.color = qRgb(static_cast<int>(entry->color_red()),
                                static_cast<int>(entry->color_green()),
                                static_cast<int>(entry->color_blue()));
                    } else {
                        cue.color = dlpColorRgb(static_cast<int>(entry->color_id()));
                    }
                    (isHotCueList ? hotCues : memoryCues).append(cue);
                }
            } break;
            default:
                break;
            }
        }
        if (readCues) {
            pAnalysis->hotCues = sortedHotCues(hotCues);
            pAnalysis->memoryCues = memoryCues;
            std::stable_sort(pAnalysis->memoryCues.begin(),
                    pAnalysis->memoryCues.end(),
                    [](const AnlzCue& a, const AnlzCue& b) { return a.timeMs < b.timeMs; });
        }
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

/// The libraries of a stick, read once.
struct StickLibraries {
    std::optional<LegacyLibrary> plus;
    /// The rows of the Device Library Plus by path, for the library IDs.
    QHash<QString, DlpContentRef> plusRows;
    // AI-generated (Hermes implementer subagent). Start of AI-generated text.
    /// The My Tags of the Device Library Plus by content ID.
    QHash<qint64, QList<StickTag>> plusMyTags;
    // End of AI-generated text.
    std::optional<LegacyLibrary> legacy;
    // AI-generated (Claude Code). Start of AI-generated text.
    /// True when `exportExt.pdb` was read; then legacyMyTags has the My Tags
    /// by the track ID of `export.pdb`.
    bool legacyHasMyTags = false;
    QHash<qint64, QList<StickTag>> legacyMyTags;
    // End of AI-generated text.
};

/// The same as readStickLibraries(), with the Device Library Plus that the
/// caller opened (`pPlusDb`, may be null: then the stick has none, or it
/// cannot be read and `plusError` tells why). Each open copies the
/// database, so a caller that has it open gives it here.
StickLibraries readStickLibrariesWith(const QString& root,
        DeviceLibraryPlusDb* pPlusDb,
        const QString& plusError,
        bool readLegacyToo,
        QString* pError) {
    StickLibraries result;
    QStringList errors;
    if (pPlusDb) {
        QString error;
        result.plus = legacyFromDlp(*pPlusDb, &error);
        const QList<DlpContentRef> rows = pPlusDb->listContents();
        for (const DlpContentRef& row : rows) {
            result.plusRows.insert(row.path, row);
        }
        // AI-generated (Hermes implementer subagent). Start of AI-generated text.
        result.plusMyTags = stickMyTagsOf(*pPlusDb);
        // End of AI-generated text.
        if (!result.plus) {
            errors.append(error);
        }
    } else if (!plusError.isEmpty()) {
        errors.append(plusError);
    }
    if ((readLegacyToo || !result.plus) && QFileInfo(root + kLegacyFile).isFile()) {
        QString error;
        const QByteArray bytes = readFile(root + kLegacyFile);
        if (!bytes.isEmpty()) {
            result.legacy = legacyLibraryFromPdb(bytes, &error);
        }
        if (!result.legacy) {
            errors.append(error.isEmpty() ? text("Cannot read export.pdb.") : error);
        }
        // AI-generated (Claude Code). Start of AI-generated text.
        // My Tag of the legacy library. Without a readable `exportExt.pdb`
        // the tracks have no My Tag, and the stick still reads.
        if (result.legacy) {
            QString extError;
            const auto ext = legacyExtTagsBesidePdb(root + kLegacyFile, &extError);
            if (ext) {
                result.legacyHasMyTags = true;
                result.legacyMyTags = stickMyTagsOfLegacy(ext->tags, ext->tagLinks);
            } else if (!extError.isEmpty()) {
                qWarning() << "Update from stick: cannot read exportExt.pdb:" << extError;
            }
        }
        // End of AI-generated text.
    }
    if (!result.plus && !result.legacy && pError) {
        *pError = errors.isEmpty()
                ? text("The stick has no rekordbox library.")
                : errors.join(QLatin1Char('\n'));
    }
    return result;
}

StickLibraries readStickLibraries(const QString& root, bool readLegacyToo, QString* pError) {
    std::unique_ptr<DeviceLibraryPlusDb> pDb;
    QString error;
    if (QFileInfo(root + kPlusFile).isFile()) {
        pDb = DeviceLibraryPlusDb::open(stickRootForOpen(root), &error);
        if (!pDb && error.isEmpty()) {
            error = text("Cannot read exportLibrary.db.");
        }
    }
    return readStickLibrariesWith(root, pDb.get(), error, readLegacyToo, pError);
}

QHash<quint32, QString> artistNames(const LegacyLibrary& library) {
    QHash<quint32, QString> names;
    for (const LegacyNamedRow& row : library.artists) {
        names.insert(row.id, row.name);
    }
    return names;
}

StickTrackRef refOf(const LegacyTrack& track,
        const QHash<quint32, QString>& artists,
        const QHash<QString, DlpContentRef>& plusRows) {
    StickTrackRef ref;
    ref.contentId = track.id;
    ref.title = track.title;
    ref.artist = artists.value(track.artistId);
    ref.stickPath = track.filePath;
    ref.analyzePath = track.analyzePath;
    ref.fileSize = track.fileSize;
    ref.colorId = static_cast<int>(track.colorId);
    ref.rating = static_cast<int>(track.rating);
    ref.comment = track.comment;
    const auto row = plusRows.constFind(track.filePath);
    if (row != plusRows.constEnd()) {
        ref.contentId = row->id;
        ref.masterDbId = row->masterDbId;
        ref.masterContentId = row->masterContentId;
    }
    return ref;
}

QList<StickHistory> historiesOf(const LegacyLibrary& library,
        StickHistorySource source,
        const QHash<QString, DlpContentRef>& plusRows,
        const std::function<std::optional<qint64>(const StickTrackRef&)>& findLibraryTrack) {
    const QHash<quint32, QString> artists = artistNames(library);
    QHash<quint32, const LegacyTrack*> tracks;
    for (const LegacyTrack& track : library.tracks) {
        tracks.insert(track.id, &track);
    }
    QList<LegacyHistoryEntry> entries = library.historyEntries;
    std::stable_sort(entries.begin(),
            entries.end(),
            [](const LegacyHistoryEntry& a, const LegacyHistoryEntry& b) {
                return a.entryIndex < b.entryIndex;
            });
    QList<StickHistory> result;
    for (const LegacyHistoryPlaylist& playlist : library.historyPlaylists) {
        StickHistory history;
        history.name = playlist.name;
        history.source = source;
        for (const LegacyHistoryEntry& entry : std::as_const(entries)) {
            if (entry.playlistId != playlist.id) {
                continue;
            }
            const LegacyTrack* pTrack = tracks.value(entry.trackId);
            if (!pTrack) {
                continue;
            }
            const StickTrackRef ref = refOf(*pTrack, artists, plusRows);
            StickHistoryTrack track;
            track.title = ref.title;
            track.artist = ref.artist;
            track.stickPath = ref.stickPath;
            if (findLibraryTrack) {
                track.libraryTrackId = findLibraryTrack(ref);
            }
            history.tracks.append(track);
        }
        result.append(history);
    }
    return result;
}

QStringList pathsOf(const StickHistory& history) {
    QStringList paths;
    for (const StickHistoryTrack& track : history.tracks) {
        paths.append(track.stickPath);
    }
    return paths;
}

audio::FramePos framesAt(audio::SampleRate sampleRate, quint32 ms) {
    return audio::FramePos(sampleRate.value() * static_cast<double>(ms) / 1000.0);
}

audio::FramePos endFramesOf(audio::SampleRate sampleRate, const AnlzCue& cue) {
    return cue.loopEndMs ? framesAt(sampleRate, *cue.loopEndMs) : audio::kInvalidFramePos;
}

void setLabelAndColor(const CuePointer& pCue, const AnlzCue& cue) {
    if (!pCue) {
        return;
    }
    pCue->setLabel(cue.comment);
    if (cue.color) {
        pCue->setColor(RgbColor(*cue.color & 0xffffff));
    }
}

/// Removes the cues for which `matches` gives true.
template<typename Matches>
void removeCues(Track* pTrack, Matches matches) {
    const QList<CuePointer> cues = pTrack->getCuePoints();
    for (const CuePointer& pCue : cues) {
        if (pCue && matches(*pCue)) {
            pTrack->removeCue(pCue);
        }
    }
}

QString colorName(int colorId) {
    switch (colorId) {
    case 1:
        return text("pink");
    case 2:
        return text("red");
    case 3:
        return text("orange");
    case 4:
        return text("yellow");
    case 5:
        return text("green");
    case 6:
        return text("aqua");
    case 7:
        return text("blue");
    case 8:
        return text("purple");
    default:
        return text("no colour");
    }
}

QString onStickAndInLibrary(const QString& label, int onStick, int inLibrary) {
    return text("%1: %2 on the stick, %3 in the library")
            .arg(label, QString::number(onStick), QString::number(inLibrary));
}

int sizeOf(const QList<AnlzCue>& cues) {
    return static_cast<int>(cues.size());
}

} // namespace

// AI-generated (Claude Code). Start of AI-generated text.
QString stickRootForOpen(const QString& stickRoot) {
    const QString root = cleanRoot(stickRoot);
    // cleanRoot() removes the last '/': "E:/" becomes "E:", which is the
    // current folder of the drive, not its root; "/" becomes "".
    static const QRegularExpression kDriveOnly(QStringLiteral("^[A-Za-z]:$"));
    if (root.isEmpty() || kDriveOnly.match(root).hasMatch()) {
        return root + QLatin1Char('/');
    }
    return root;
}
// End of AI-generated text.

// AI-generated (Hermes implementer subagent). Start of AI-generated text.
namespace {

/// A tag of a stick with the place that orders it in its category.
struct StickTagPlace {
    StickTag tag;
    int sequenceNo = 0;
};

/// The folded tag names of each level 1-4, to compare without case and
/// order.
QList<QSet<QString>> foldedTagSets(const QList<StickTag>& tags) {
    QList<QSet<QString>> sets(kStickTagLevelCount);
    for (const StickTag& item : tags) {
        if (item.level >= 0 && item.level < kStickTagLevelCount) {
            sets[item.level].insert(item.name.toCaseFolded());
        }
    }
    return sets;
}

/// The tags of `onStick` that the library level does not have.
QList<StickTag> newTagsOf(const QList<StickTag>& onStick, const QList<StickTagLevel>& levels) {
    QList<StickTag> result;
    for (const StickTag& item : onStick) {
        if (item.level < 0 || item.level >= kStickTagLevelCount) {
            continue;
        }
        bool found = false;
        if (item.level < levels.size()) {
            const QString folded = item.name.toCaseFolded();
            for (const QString& name : levels[item.level].tags) {
                if (name.toCaseFolded() == folded) {
                    found = true;
                    break;
                }
            }
        }
        if (!found) {
            result.append(item);
        }
    }
    return result;
}

} // namespace

QHash<qint64, QList<StickTag>> stickMyTagsByContent(
        const QList<StickMyTagRow>& rows, const QList<QPair<qint64, qint64>>& links) {
    // The categories: parent 0, in their order; only the first four count.
    QList<StickMyTagRow> categories;
    for (const StickMyTagRow& row : rows) {
        if (row.parentId == 0) {
            categories.append(row);
        }
    }
    std::stable_sort(categories.begin(),
            categories.end(),
            [](const StickMyTagRow& a, const StickMyTagRow& b) {
                return a.sequenceNo < b.sequenceNo;
            });
    QHash<qint64, int> levelOfCategory;
    for (int i = 0; i < categories.size() && i < kStickTagLevelCount; ++i) {
        levelOfCategory.insert(categories[i].id, i);
    }
    QHash<qint64, StickTagPlace> tagsById;
    for (const StickMyTagRow& row : rows) {
        const auto level = levelOfCategory.constFind(row.parentId);
        if (row.parentId == 0 || level == levelOfCategory.constEnd()) {
            continue;
        }
        tagsById.insert(row.id,
                StickTagPlace{StickTag{*level, categories[*level].name, row.name},
                        row.sequenceNo});
    }
    QHash<qint64, QList<StickTagPlace>> placesByContent;
    for (const auto& link : links) {
        const auto place = tagsById.constFind(link.first);
        if (place != tagsById.constEnd()) {
            placesByContent[link.second].append(*place);
        }
    }
    QHash<qint64, QList<StickTag>> result;
    for (auto it = placesByContent.begin(); it != placesByContent.end(); ++it) {
        QList<StickTagPlace>& places = it.value();
        std::stable_sort(places.begin(),
                places.end(),
                [](const StickTagPlace& a, const StickTagPlace& b) {
                    return a.tag.level != b.tag.level ? a.tag.level < b.tag.level
                                                      : a.sequenceNo < b.sequenceNo;
                });
        QList<StickTag> tags;
        tags.reserve(places.size());
        for (const StickTagPlace& place : places) {
            tags.append(place.tag);
        }
        result.insert(it.key(), tags);
    }
    return result;
}

QHash<qint64, QList<StickTag>> stickMyTagsOf(DeviceLibraryPlusDb& db) {
    QList<StickMyTagRow> rows;
    const QList<DlpMyTag> myTags = db.listMyTags();
    rows.reserve(myTags.size());
    for (const DlpMyTag& myTag : myTags) {
        rows.append(StickMyTagRow{myTag.id, myTag.parentId, myTag.sequenceNo, myTag.name});
    }
    return stickMyTagsByContent(rows, db.listMyTagContents());
}

// AI-generated (Claude Code). Start of AI-generated text.
QHash<qint64, QList<StickTag>> stickMyTagsOfLegacy(
        const QList<LegacyTag>& tags, const QList<LegacyTagLink>& links) {
    QList<StickMyTagRow> rows;
    rows.reserve(tags.size());
    for (const LegacyTag& tag : tags) {
        rows.append(StickMyTagRow{tag.id, tag.categoryId, static_cast<int>(tag.position), tag.name});
    }
    QList<QPair<qint64, qint64>> pairs;
    pairs.reserve(links.size());
    for (const LegacyTagLink& link : links) {
        pairs.append({link.tagId, link.trackId});
    }
    return stickMyTagsByContent(rows, pairs);
}
// End of AI-generated text.

QStringList stickTagCells(const QList<StickTag>& tags) {
    QList<QStringList> names(kStickTagLevelCount);
    for (const StickTag& item : tags) {
        if (item.level >= 0 && item.level < kStickTagLevelCount) {
            names[item.level].append(item.name);
        }
    }
    QStringList cells;
    for (const QStringList& level : names) {
        cells.append(level.join(QStringLiteral(", ")));
    }
    return cells;
}

QString stickTagsText(const QList<StickTag>& tags) {
    if (tags.isEmpty()) {
        return text("no tags");
    }
    QList<QStringList> names(kStickTagLevelCount);
    QStringList levelNames(kStickTagLevelCount);
    for (const StickTag& item : tags) {
        if (item.level >= 0 && item.level < kStickTagLevelCount) {
            names[item.level].append(item.name);
            if (levelNames[item.level].isEmpty()) {
                levelNames[item.level] = item.levelName;
            }
        }
    }
    QStringList parts;
    for (int i = 0; i < kStickTagLevelCount; ++i) {
        if (!names[i].isEmpty()) {
            parts.append(levelNames[i] + QStringLiteral(": ") +
                    names[i].join(QStringLiteral(", ")));
        }
    }
    return parts.isEmpty() ? text("no tags") : parts.join(QStringLiteral("; "));
}
// End of AI-generated text.

// AI-generated (Claude Code). Start of AI-generated text.
namespace {

/// The same phrases on the same grid (each beat 1 ms or less apart).
bool isSamePhrases(const AnlzStickPhrases& a, const AnlzStickPhrases& b) {
    if (a.phrases != b.phrases || a.gridMs.size() != b.gridMs.size()) {
        return false;
    }
    for (int i = 0; i < a.gridMs.size(); ++i) {
        if (std::abs(static_cast<qint64>(a.gridMs.at(i)) - static_cast<qint64>(b.gridMs.at(i))) >
                1) {
            return false;
        }
    }
    return true;
}

QString moodName(quint16 mood) {
    switch (mood) {
    case 1:
        return QCoreApplication::translate("StickUpdate", "High");
    case 2:
        return QCoreApplication::translate("StickUpdate", "Mid");
    case 3:
        return QCoreApplication::translate("StickUpdate", "Low");
    default:
        return QCoreApplication::translate("StickUpdate", "unknown mood");
    }
}

} // namespace
// End of AI-generated text.

StickTrackDiff compareStickWithLibrary(const QList<StickTrackRef>& stickTracks,
        qint64 mixTwoMasterDbId,
        const StickUpdateReaders& readers) {
    StickTrackDiff diff;
    for (const StickTrackRef& track : stickTracks) {
        std::optional<qint64> libraryTrackId;
        // A new profile has the library ID 0, and rows of another program
        // can have 0 too: 0 is not an ID of this library.
        if (mixTwoMasterDbId > 0 && track.masterDbId == mixTwoMasterDbId &&
                track.masterContentId > 0) {
            libraryTrackId = track.masterContentId;
        } else if (readers.findLibraryTrack) {
            libraryTrackId = readers.findLibraryTrack(track);
        }
        if (!libraryTrackId) {
            ++diff.tracksNotInLibrary;
            diff.notInLibrary.append(track);
            continue;
        }
        // The library first: its file gives the MP3 timing offset that the
        // reader of the stick removes.
        std::optional<StickTrackAnalysis> inLibrary;
        if (readers.readLibraryAnalysis) {
            inLibrary = readers.readLibraryAnalysis(*libraryTrackId);
        }
        std::optional<StickTrackAnalysis> onStick;
        if (inLibrary && readers.readStickAnalysis) {
            onStick = readers.readStickAnalysis(track, inLibrary->timingOffsetMs);
        }
        if (!onStick || !inLibrary) {
            diff.unreadable.append(track.stickPath);
            continue;
        }
        ++diff.tracksCompared;
        if (inLibrary->hasTrackFields && !onStick->hasTrackFields) {
            // The fields of the stick come from its row.
            onStick->hasTrackFields = true;
            onStick->colorId = track.colorId;
            onStick->rating = track.rating;
            onStick->comment = track.comment;
        }
        StickTrackChange change;
        change.stickTrack = track;
        change.libraryTrackId = *libraryTrackId;
        change.hotCuesChanged = !isSameList(sortedHotCues(onStick->hotCues),
                sortedHotCues(inLibrary->hotCues),
                isSameHotCue);
        change.memoryCuesChanged = !isSameList(memoryCuesOf(onStick->memoryCues, false),
                memoryCuesOf(inLibrary->memoryCues, false),
                isSameMemoryCue);
        change.loopsChanged = !isSameList(memoryCuesOf(onStick->memoryCues, true),
                memoryCuesOf(inLibrary->memoryCues, true),
                isSameMemoryCue);
        change.beatGridChanged = !isSameGrid(onStick->beats, inLibrary->beats);
        if (onStick->hasTrackFields && inLibrary->hasTrackFields) {
            change.colorChanged = onStick->colorId != inLibrary->colorId;
            change.ratingChanged = onStick->rating != inLibrary->rating;
            change.commentChanged = onStick->comment != inLibrary->comment;
        }
        // AI-generated (Hermes implementer subagent). Start of AI-generated text.
        // My Tag: only a stick format that has it; names without case or
        // order.
        if (track.hasMyTags && readers.readLibraryTags) {
            const QList<StickTag> libraryTags = readers.readLibraryTags(*libraryTrackId);
            if (foldedTagSets(track.myTags) != foldedTagSets(libraryTags)) {
                change.tagsChanged = true;
                change.tagsOnStick = track.myTags;
                change.tagsInLibrary = libraryTags;
                change.newTags = newTagsOf(track.myTags, readers.libraryTagLevels);
            }
        }
        // End of AI-generated text.
        // AI-generated (Claude Code). Start of AI-generated text.
        // Phrases: only when the stick has them. A stick without phrases
        // (rekordbox did not analyse them) is no change: the library keeps
        // its phrases.
        change.phrasesChanged = onStick->phrases &&
                (!inLibrary->phrases || !isSamePhrases(*onStick->phrases, *inLibrary->phrases));
        // End of AI-generated text.
        if (change.hotCuesChanged || change.memoryCuesChanged || change.loopsChanged ||
                change.beatGridChanged || change.colorChanged || change.ratingChanged ||
                change.commentChanged || change.tagsChanged || change.phrasesChanged) {
            change.onStick = *onStick;
            change.inLibrary = *inLibrary;
            diff.changes.append(change);
        }
    }
    return diff;
}

StickTrackAnalysis stickAnalysisFromAnlzData(const AnlzTrackData& data) {
    StickTrackAnalysis analysis;
    analysis.hotCues = sortedHotCues(data.hotCues);
    analysis.memoryCues = data.memoryCues;
    for (const GridBeat& beat : data.beats) {
        analysis.beats.append(
                StickBeat{anlz::msFromFrames(beat.position, data.sampleRate, 0), beat.tempo});
    }
    return analysis;
}

std::optional<StickTrackAnalysis> libraryAnalysisOf(const Track& track) {
    const auto data = anlzCuesAndGridFrom(track, nullptr, nullptr);
    if (!data) {
        return std::nullopt;
    }
    StickTrackAnalysis analysis = stickAnalysisFromAnlzData(*data);
    analysis.hasTrackFields = true;
    const RgbColor::optional_t color = track.getColor();
    analysis.colorId = dlpColorId(
            color ? std::optional<QRgb>(static_cast<RgbColor::code_t>(*color)) : std::nullopt);
    analysis.rating = std::clamp(track.getRating(), 0, 5);
    analysis.comment = track.getComment();
    // AI-generated (Claude Code). Start of AI-generated text.
    if (const auto pPhrases = track.getStickPhrases()) {
        analysis.phrases = *pPhrases;
    }
    // End of AI-generated text.
    return analysis;
}

std::optional<StickTrackAnalysis> readStickAnalysisFiles(
        const QString& stickRoot, const QString& analyzePath, int timingOffsetMs) {
    if (analyzePath.isEmpty() || !dlpIsSafeStickPath(analyzePath)) {
        return std::nullopt;
    }
    const QString datPath = cleanRoot(stickRoot) + analyzePath;
    const QByteArray dat = readFile(datPath);
    if (dat.isEmpty()) {
        return std::nullopt;
    }
    StickTrackAnalysis analysis;
    const QString extPath = datPath.left(datPath.size() - 3) + QStringLiteral("EXT");
    const QByteArray ext = QFileInfo(extPath).isFile() ? readFile(extPath) : QByteArray();
    if (ext.isEmpty()) {
        // Only the legacy file: it has both the grid and the cues.
        if (!readAnlzFile(dat, timingOffsetMs, true, true, &analysis)) {
            return std::nullopt;
        }
        return analysis;
    }
    if (!readAnlzFile(dat, timingOffsetMs, true, false, &analysis) ||
            !readAnlzFile(ext, timingOffsetMs, false, true, &analysis)) {
        return std::nullopt;
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // The phrases are in the .EXT file only.
    analysis.phrases = readAnlzStickPhrases(datPath, timingOffsetMs);
    // End of AI-generated text.
    return analysis;
}

std::optional<QList<StickTrackRef>> readStickTracks(const QString& stickRoot, QString* pError) {
    const QString root = cleanRoot(stickRoot);
    const StickLibraries libraries = readStickLibraries(root, false, pError);
    const std::optional<LegacyLibrary>& library = libraries.plus ? libraries.plus : libraries.legacy;
    if (!library) {
        return std::nullopt;
    }
    const QHash<quint32, QString> artists = artistNames(*library);
    QList<StickTrackRef> tracks;
    for (const LegacyTrack& track : library->tracks) {
        StickTrackRef ref = refOf(track, artists, libraries.plusRows);
        // AI-generated (Hermes implementer subagent). Start of AI-generated text.
        if (libraries.plus) {
            ref.hasMyTags = true;
            const auto row = libraries.plusRows.constFind(track.filePath);
            if (row != libraries.plusRows.constEnd()) {
                ref.myTags = libraries.plusMyTags.value(row->id);
            }
        } else if (libraries.legacyHasMyTags) {
            ref.hasMyTags = true;
            ref.myTags = libraries.legacyMyTags.value(track.id);
        }
        // End of AI-generated text.
        if (ref.fileSize <= 0) {
            ref.fileSize = QFileInfo(root + ref.stickPath).size();
        }
        tracks.append(ref);
    }
    return tracks;
}

StickTakeResult applyStickAnalysis(
        Track* pTrack, const StickTrackAnalysis& onStick, const StickTakePicks& picks) {
    StickTakeResult result;
    if (!pTrack) {
        return result;
    }
    const audio::SampleRate sampleRate = pTrack->getSampleRate();
    if (sampleRate.isValid()) {
        if (picks.hotCues) {
            removeCues(pTrack, [](const Cue& cue) {
                return cue.getHotCue() != Cue::kNoHotCue &&
                        (cue.getType() == CueType::HotCue || cue.getType() == CueType::Loop);
            });
            for (const AnlzCue& cue : onStick.hotCues) {
                if (cue.hotCue < 1) {
                    continue;
                }
                const CuePointer pCue = pTrack->createAndAddCue(
                        cue.loopEndMs ? CueType::Loop : CueType::HotCue,
                        cue.hotCue - 1,
                        framesAt(sampleRate, cue.timeMs),
                        endFramesOf(sampleRate, cue));
                setLabelAndColor(pCue, cue);
            }
        }
        const auto takeMemoryCues = [&](bool loops) {
            removeCues(pTrack, [loops](const Cue& cue) {
                return cue.getType() == CueType::MemoryCue &&
                        cue.getStartAndEndPosition().endPosition.isValid() == loops;
            });
            const QList<AnlzCue> cues = memoryCuesOf(onStick.memoryCues, loops);
            for (const AnlzCue& cue : cues) {
                const CuePointer pCue = pTrack->createAndAddCue(CueType::MemoryCue,
                        Cue::kNoHotCue,
                        framesAt(sampleRate, cue.timeMs),
                        endFramesOf(sampleRate, cue));
                setLabelAndColor(pCue, cue);
            }
            return cues;
        };
        if (picks.memoryCues) {
            const QList<AnlzCue> memoryCues = takeMemoryCues(false);
            if (!memoryCues.isEmpty()) {
                // The first memory cue is the cue point, where the players
                // stop when they load the track.
                pTrack->setMainCuePosition(framesAt(sampleRate, memoryCues.first().timeMs));
            }
        }
        if (picks.loops) {
            takeMemoryCues(true);
        }
        if (picks.beatGrid && !onStick.beats.isEmpty()) {
            QVector<GridBeat> grid;
            for (const StickBeat& beat : onStick.beats) {
                grid.append(GridBeat{framesAt(sampleRate, beat.timeMs), beat.bpmx100});
            }
            const auto pBeats = beatsFromGrid(
                    sampleRate, grid, mixxx::rekordboxconstants::beatsSubversion);
            if (!pBeats || !pTrack->trySetBeats(pBeats)) {
                result.beatGridRefused = true;
            }
        }
    } else if (picks.beatGrid) {
        result.beatGridRefused = true;
    }
    if (picks.color) {
        const auto rgb = dlpColorRgb(onStick.colorId);
        pTrack->setColor(rgb ? RgbColor::optional_t(RgbColor(*rgb & 0xffffff))
                             : RgbColor::nullopt());
    }
    if (picks.rating) {
        pTrack->setRating(onStick.rating);
    }
    if (picks.comment) {
        pTrack->setComment(onStick.comment);
    }
    // AI-generated (Claude Code). Start of AI-generated text.
    // The phrases with the grid of the stick that they index; the track
    // save writes them to the library.
    if (picks.phrases && onStick.phrases) {
        pTrack->setStickPhrases(std::make_shared<const AnlzStickPhrases>(*onStick.phrases));
    }
    // End of AI-generated text.
    return result;
}

namespace {

/// The histories of the libraries of a stick, read once (see
/// readStickHistories()).
QList<StickHistory> historiesOfLibraries(const StickLibraries& libraries,
        const std::function<std::optional<qint64>(const StickTrackRef&)>& findLibraryTrack) {
    QList<StickHistory> result;
    if (libraries.plus) {
        result = historiesOf(*libraries.plus,
                StickHistorySource::DeviceLibraryPlus,
                libraries.plusRows,
                findLibraryTrack);
    }
    if (libraries.legacy) {
        const QList<StickHistory> legacy = historiesOf(*libraries.legacy,
                StickHistorySource::Legacy,
                libraries.plusRows,
                findLibraryTrack);
        for (const StickHistory& history : legacy) {
            const QStringList paths = pathsOf(history);
            bool inBoth = false;
            for (StickHistory& plus : result) {
                if (plus.source == StickHistorySource::DeviceLibraryPlus &&
                        plus.name == history.name && pathsOf(plus) == paths) {
                    plus.source = StickHistorySource::Both;
                    inBoth = true;
                    break;
                }
            }
            if (!inBoth) {
                // An older player writes history only to the legacy library.
                result.append(history);
            }
        }
    }
    return result;
}

} // namespace

std::optional<QList<StickHistory>> readStickHistories(const QString& stickRoot,
        const std::function<std::optional<qint64>(const StickTrackRef&)>& findLibraryTrack,
        QString* pError) {
    const QString root = cleanRoot(stickRoot);
    const StickLibraries libraries = readStickLibraries(root, true, pError);
    if (!libraries.plus && !libraries.legacy) {
        return std::nullopt;
    }
    return historiesOfLibraries(libraries, findLibraryTrack);
}

QList<StickUpdateItem> stickUpdateItems(
        const StickTrackDiff& diff, const QList<StickHistory>& histories) {
    QList<StickUpdateItem> items;
    for (int i = 0; i < diff.changes.size(); ++i) {
        const StickTrackChange& change = diff.changes[i];
        const StickTrackAnalysis& onStick = change.onStick;
        const StickTrackAnalysis& inLibrary = change.inLibrary;
        const auto add = [&](StickUpdateItemKind kind, const QString& itemText) {
            items.append(StickUpdateItem{kind, i, itemText, true});
        };
        if (change.hotCuesChanged) {
            add(StickUpdateItemKind::HotCues,
                    onStickAndInLibrary(text("Hot cues"),
                            sizeOf(onStick.hotCues),
                            sizeOf(inLibrary.hotCues)));
        }
        if (change.memoryCuesChanged) {
            add(StickUpdateItemKind::MemoryCues,
                    onStickAndInLibrary(text("Memory cues"),
                            sizeOf(memoryCuesOf(onStick.memoryCues, false)),
                            sizeOf(memoryCuesOf(inLibrary.memoryCues, false))));
        }
        if (change.loopsChanged) {
            add(StickUpdateItemKind::Loops,
                    onStickAndInLibrary(text("Memory loops"),
                            sizeOf(memoryCuesOf(onStick.memoryCues, true)),
                            sizeOf(memoryCuesOf(inLibrary.memoryCues, true))));
        }
        if (change.beatGridChanged) {
            add(StickUpdateItemKind::BeatGrid,
                    text("Beat grid: the grid on the stick is different"));
        }
        if (change.colorChanged) {
            add(StickUpdateItemKind::Color,
                    text("Track colour: %1 on the stick, %2 in the library")
                            .arg(colorName(onStick.colorId), colorName(inLibrary.colorId)));
        }
        if (change.ratingChanged) {
            add(StickUpdateItemKind::Rating,
                    onStickAndInLibrary(text("Rating"), onStick.rating, inLibrary.rating));
        }
        if (change.commentChanged) {
            add(StickUpdateItemKind::Comment,
                    text("Comment on the stick: \"%1\"").arg(onStick.comment));
        }
        // AI-generated (Hermes implementer subagent). Start of AI-generated text.
        if (change.tagsChanged) {
            QString itemText = text("Tags: %1 on the stick, %2 in the library")
                                       .arg(stickTagsText(change.tagsOnStick),
                                               stickTagsText(change.tagsInLibrary));
            if (!change.newTags.isEmpty()) {
                itemText += (change.newTags.size() == 1 ? text(" (new tag: %1)")
                                                        : text(" (new tags: %1)"))
                                    .arg(stickTagsText(change.newTags));
            }
            add(StickUpdateItemKind::Tags, itemText);
        }
        // End of AI-generated text.
        // AI-generated (Claude Code). Start of AI-generated text.
        if (change.phrasesChanged && onStick.phrases) {
            const AnlzPhrases& stick = onStick.phrases->phrases;
            const QString inLibraryText = inLibrary.phrases
                    ? text("%1 in the library (%2)")
                              .arg(inLibrary.phrases->phrases.phrases.size())
                              .arg(moodName(inLibrary.phrases->phrases.mood))
                    : text("none in the library");
            add(StickUpdateItemKind::Phrases,
                    text("Phrases: %1 on the stick (%2), %3")
                            .arg(QString::number(stick.phrases.size()),
                                    moodName(stick.mood),
                                    inLibraryText));
        }
        // End of AI-generated text.
    }
    // The tracks that are not in the library: the DJ can add each one, as
    // the tracks of a history.
    for (int i = 0; i < diff.notInLibrary.size(); ++i) {
        const StickTrackRef& track = diff.notInLibrary[i];
        const QString name = track.artist.isEmpty()
                ? track.title
                : track.artist + QStringLiteral(" - ") + track.title;
        items.append(StickUpdateItem{StickUpdateItemKind::AddStickTrack,
                i,
                text("Add to your library: %1").arg(name),
                false});
    }
    for (int i = 0; i < histories.size(); ++i) {
        const StickHistory& history = histories[i];
        const int count = static_cast<int>(history.tracks.size());
        const int missing = static_cast<int>(std::count_if(history.tracks.cbegin(),
                history.tracks.cend(),
                [](const StickHistoryTrack& track) { return !track.libraryTrackId; }));
        QString itemText = text("%1: %n track(s)", count).arg(history.name);
        if (missing > 0) {
            itemText += text(", %n not in your library", missing);
        }
        items.append(StickUpdateItem{StickUpdateItemKind::History, i, itemText, true});
        if (missing > 0) {
            items.append(StickUpdateItem{StickUpdateItemKind::AddHistoryTracks,
                    i,
                    text("Add the %n track(s) that are not in your library", missing),
                    false});
        }
    }
    return items;
}

QString stickUpdateSummaryText(const QString& stickLabel,
        const StickTrackDiff& diff,
        const QList<StickHistory>& histories) {
    const int notInLibrary = static_cast<int>(diff.notInLibrary.size());
    QString summary;
    if (!diff.changes.isEmpty() || !histories.isEmpty()) {
        summary = text("Mix Two found these changes on the stick \"%1\". "
                       "Select the changes to put into your library.")
                          .arg(stickLabel);
    } else if (notInLibrary > 0) {
        summary = diff.tracksCompared > 0
                ? text("The tracks of your library on the stick \"%1\" are the "
                       "same as in your library.")
                          .arg(stickLabel)
                : text("No track on the stick \"%1\" is in your library.").arg(stickLabel);
    } else {
        summary = text("The stick has no changes that are not in your library.");
    }
    if (notInLibrary > 0) {
        summary += QLatin1Char('\n') +
                text("%n track(s) on the stick are not in your library. Mix Two does "
                     "not compare them. Select a track to copy it into your library.",
                        notInLibrary);
    }
    if (!diff.unreadable.isEmpty()) {
        summary += QLatin1Char('\n') +
                text("Mix Two cannot read the analysis of %n track(s) on the stick.",
                        static_cast<int>(diff.unreadable.size()));
    }
    return summary;
}

StickUpdateChoice stickUpdateChoice(
        const QList<StickUpdateItem>& items, const QList<bool>& ticked) {
    StickUpdateChoice choice;
    QMap<int, StickTakePicks> picks;
    QSet<int> histories;
    QList<int> addTracks;
    for (int i = 0; i < items.size(); ++i) {
        if (!ticked.value(i, false)) {
            continue;
        }
        const StickUpdateItem& item = items[i];
        switch (item.kind) {
        case StickUpdateItemKind::HotCues:
            picks[item.index].hotCues = true;
            break;
        case StickUpdateItemKind::MemoryCues:
            picks[item.index].memoryCues = true;
            break;
        case StickUpdateItemKind::Loops:
            picks[item.index].loops = true;
            break;
        case StickUpdateItemKind::BeatGrid:
            picks[item.index].beatGrid = true;
            break;
        case StickUpdateItemKind::Color:
            picks[item.index].color = true;
            break;
        case StickUpdateItemKind::Rating:
            picks[item.index].rating = true;
            break;
        case StickUpdateItemKind::Comment:
            picks[item.index].comment = true;
            break;
        case StickUpdateItemKind::Tags:
            picks[item.index].tags = true;
            break;
        case StickUpdateItemKind::Phrases:
            // AI-generated (Claude Code).
            picks[item.index].phrases = true;
            break;
        case StickUpdateItemKind::History:
            if (!histories.contains(item.index)) {
                histories.insert(item.index);
                choice.histories.append(item.index);
            }
            break;
        case StickUpdateItemKind::AddHistoryTracks:
            addTracks.append(item.index);
            break;
        case StickUpdateItemKind::AddStickTrack:
            if (!choice.addStickTracks.contains(item.index)) {
                choice.addStickTracks.append(item.index);
            }
            break;
        }
    }
    for (auto it = picks.cbegin(); it != picks.cend(); ++it) {
        if (it.value().any()) {
            choice.tracks.append({it.key(), it.value()});
        }
    }
    for (int index : std::as_const(addTracks)) {
        if (histories.contains(index) && !choice.addTracksOfHistories.contains(index)) {
            choice.addTracksOfHistories.append(index);
        }
    }
    return choice;
}

QString stickHistoryPlaylistName(const QString& stickLabel,
        const QString& historyName,
        const std::function<bool(const QString&)>& nameIsUsed) {
    const QString base = stickLabel.isEmpty()
            ? historyName
            : stickLabel + QLatin1Char(' ') + historyName;
    QString name = base;
    for (int n = 2; nameIsUsed && nameIsUsed(name); ++n) {
        name = QStringLiteral("%1 (%2)").arg(base, QString::number(n));
    }
    return name;
}

StickChangesNotTaken findStickChangesNotTaken(const QHash<QString, QByteArray>& exportedHashes,
        const std::function<QByteArray(const QString& stickPath)>& currentHash,
        const QSet<QString>& seenHistories,
        const QStringList& historiesNow) {
    StickChangesNotTaken changes;
    QStringList paths = exportedHashes.keys();
    paths.sort();
    for (const QString& path : std::as_const(paths)) {
        const QByteArray now = currentHash ? currentHash(path) : QByteArray();
        // A file that is gone is not a change that the library can take.
        if (!now.isEmpty() && now != exportedHashes.value(path)) {
            changes.changedTracks.append(path);
        }
    }
    for (const QString& name : historiesNow) {
        if (!seenHistories.contains(name) && !changes.newHistories.contains(name)) {
            changes.newHistories.append(name);
        }
    }
    return changes;
}

QByteArray stickAnlzSetHash(const AnlzFileSet& set) {
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (const QByteArray* pBytes : {&set.dat, &set.ext, &set.twoEx}) {
        // The size first: bytes cannot move from one file to the next.
        const QByteArray size = QByteArray::number(static_cast<qint64>(pBytes->size()));
        hash.addData(size);
        hash.addData(QByteArray(1, ':'));
        hash.addData(*pBytes);
    }
    return hash.result();
}

QByteArray stickAnlzHash(const QString& stickRoot, const QString& analyzePath) {
    if (analyzePath.isEmpty() || !dlpIsSafeStickPath(analyzePath)) {
        return {};
    }
    const QString datPath = cleanRoot(stickRoot) + analyzePath;
    if (!QFileInfo(datPath).isFile()) {
        return {};
    }
    const QString base = datPath.left(datPath.size() - 3);
    const auto readIfThere = [](const QString& path) {
        return QFileInfo(path).isFile() ? readFile(path) : QByteArray();
    };
    AnlzFileSet set;
    set.dat = readFile(datPath);
    set.ext = readIfThere(base + QStringLiteral("EXT"));
    set.twoEx = readIfThere(base + QStringLiteral("2EX"));
    return stickAnlzSetHash(set);
}

QByteArray stickCueHash(const QHash<qint64, QByteArray>& cueRowHashes, qint64 contentId) {
    const auto it = cueRowHashes.constFind(contentId);
    if (it != cueRowHashes.constEnd()) {
        return it.value();
    }
    // The hash of no rows.
    return QCryptographicHash::hash(QByteArray(), QCryptographicHash::Sha256);
}

// AI-generated (Claude Code). Start of AI-generated text.
QByteArray stickTagHash(const QList<StickTag>& tags) {
    // Each name with its size, so that a join cannot make two lists the
    // same; each level with its number.
    QCryptographicHash hash(QCryptographicHash::Sha256);
    const QList<QSet<QString>> sets = foldedTagSets(tags);
    for (int level = 0; level < sets.size(); ++level) {
        QStringList names(sets[level].cbegin(), sets[level].cend());
        names.sort();
        hash.addData(QByteArray(
                QByteArray::number(level) + ':' + QByteArray::number(names.size()) + ':'));
        for (const QString& name : std::as_const(names)) {
            const QByteArray bytes = name.toUtf8();
            hash.addData(QByteArray(QByteArray::number(bytes.size()) + ':' + bytes));
        }
    }
    return hash.result();
}
// End of AI-generated text.

namespace {

/// Adds the names of `histories` to `pNow`, each name once.
void addHistoryNames(StickStateNow* pNow, const QList<StickHistory>& histories) {
    for (const StickHistory& history : histories) {
        if (!pNow->historyNames.contains(history.name)) {
            pNow->historyNames.append(history.name);
        }
    }
}

} // namespace

std::optional<StickStateNow> readStickStateNow(const QString& stickRoot,
        const std::function<QSet<QString>(const QString& deviceName)>& pathsToHash,
        QString* pError) {
    const QString root = cleanRoot(stickRoot);
    StickStateNow now;
    if (QFileInfo(root + kPlusFile).isFile()) {
        QString error;
        auto pDb = DeviceLibraryPlusDb::open(stickRootForOpen(root), &error);
        if (!pDb) {
            if (pError) {
                *pError = error;
            }
            return std::nullopt;
        }
        now.deviceName = pDb->deviceName();
        const QSet<QString> paths = pathsToHash ? pathsToHash(now.deviceName) : QSet<QString>();
        const QList<DlpContentRef> rows = pDb->listContents();
        const QHash<qint64, QByteArray> cues =
                paths.isEmpty() ? QHash<qint64, QByteArray>() : pDb->cueRowHashes();
        // AI-generated (Claude Code). Start of AI-generated text.
        const QHash<qint64, QList<StickTag>> myTags =
                paths.isEmpty() ? QHash<qint64, QList<StickTag>>() : stickMyTagsOf(*pDb);
        // End of AI-generated text.
        for (const DlpContentRef& row : rows) {
            if (!paths.contains(row.path)) {
                continue;
            }
            StickTrackState state;
            state.stickPath = row.path;
            state.anlzHash = stickAnlzHash(root, row.analysisDataFilePath);
            state.cueHash = stickCueHash(cues, row.id);
            state.tagHash = stickTagHash(myTags.value(row.id));
            now.tracks.insert(row.path, state);
        }
        // The histories come from the same copy of the database: a second
        // open copies the file from the stick again.
        QString historyError;
        const StickLibraries libraries =
                readStickLibrariesWith(root, pDb.get(), QString(), true, &historyError);
        if (libraries.plus || libraries.legacy) {
            addHistoryNames(&now, historiesOfLibraries(libraries, {}));
        }
        return now;
    } else {
        // Only the legacy library: it has no device name and no cue table.
        const auto tracks = readStickTracks(root, pError);
        if (!tracks) {
            return std::nullopt;
        }
        const QSet<QString> paths = pathsToHash ? pathsToHash(now.deviceName) : QSet<QString>();
        for (const StickTrackRef& track : *tracks) {
            if (!paths.contains(track.stickPath)) {
                continue;
            }
            StickTrackState state;
            state.stickPath = track.stickPath;
            state.anlzHash = stickAnlzHash(root, track.analyzePath);
            state.cueHash = stickCueHash({}, track.contentId);
            state.tagHash = stickTagHash(track.myTags);
            now.tracks.insert(track.stickPath, state);
        }
    }
    QString historyError;
    const auto histories = readStickHistories(
            root, [](const StickTrackRef&) { return std::optional<qint64>(); }, &historyError);
    if (histories) {
        addHistoryNames(&now, *histories);
    }
    return now;
}

StickCheckBeforeExport checkStickBeforeExport(
        const QString& stickRoot, const QHash<QString, StickRecord>& recordsByDeviceName) {
    StickCheckBeforeExport result;
    StickRecord record;
    QString error;
    const auto now = readStickStateNow(
            stickRoot,
            [&](const QString& deviceName) {
                record = recordsByDeviceName.value(deviceName);
                QSet<QString> paths;
                for (const StickTrackState& state : std::as_const(record.tracks)) {
                    paths.insert(state.stickPath);
                }
                return paths;
            },
            &error);
    if (!now) {
        // No library on the stick: nothing to lose.
        return result;
    }
    result.hasLibrary = true;
    result.historiesNow = now->historyNames;
    if (record.tracks.isEmpty() && record.seenHistories.isEmpty()) {
        // Mix Two never exported to this stick: it knows of no change.
        return result;
    }
    result.changes = stickChangesBeforeExport(record.tracks, record.seenHistories, *now);
    return result;
}

StickChangesNotTaken stickChangesBeforeExport(const QList<StickTrackState>& recorded,
        const QSet<QString>& seenHistories,
        const StickStateNow& now) {
    QHash<QString, QByteArray> exportedHashes;
    // A record from before the tag hash has none: then the tags of the
    // stick now do not count for that track.
    QSet<QString> withoutTagHash;
    for (const StickTrackState& state : recorded) {
        exportedHashes.insert(state.stickPath, state.combinedHash());
        if (state.tagHash.isEmpty()) {
            withoutTagHash.insert(state.stickPath);
        }
    }
    return findStickChangesNotTaken(
            exportedHashes,
            [&now, &withoutTagHash](const QString& stickPath) {
                const auto it = now.tracks.constFind(stickPath);
                if (it == now.tracks.constEnd() || it.value().anlzHash.isEmpty()) {
                    return QByteArray();
                }
                StickTrackState state = it.value();
                if (withoutTagHash.contains(stickPath)) {
                    state.tagHash.clear();
                }
                return state.combinedHash();
            },
            seenHistories,
            now.historyNames);
}

StickStateRecord stickStateAfterUpdate(const StickTrackDiff& diff,
        const QList<StickHistory>& histories,
        const StickUpdateChoice& choice,
        const QHash<QString, StickTrackState>& hashesNow) {
    QSet<int> takenChanges;
    for (const auto& pick : choice.tracks) {
        if (pick.second.any()) {
            takenChanges.insert(pick.first);
        }
    }
    QSet<QString> declined;
    for (int i = 0; i < diff.changes.size(); ++i) {
        if (!takenChanges.contains(i)) {
            declined.insert(diff.changes.at(i).stickTrack.stickPath);
        }
    }
    StickStateRecord record;
    QStringList paths = hashesNow.keys();
    paths.sort();
    for (const QString& path : std::as_const(paths)) {
        StickTrackState state = hashesNow.value(path);
        state.stickPath = path;
        state.mark = declined.contains(path) ? StickStateMark::Declined : StickStateMark::Taken;
        record.tracks.append(state);
    }
    for (const StickHistory& history : histories) {
        if (!record.historyNames.contains(history.name)) {
            record.historyNames.append(history.name);
        }
    }
    return record;
}

QString stickChangesNotTakenText(const StickChangesNotTaken& changes) {
    if (changes.isEmpty()) {
        return {};
    }
    QStringList parts;
    if (!changes.changedTracks.isEmpty()) {
        parts.append(text("%n track(s) with changed cues, beat grids, My Tags or phrases",
                static_cast<int>(changes.changedTracks.size())));
    }
    if (!changes.newHistories.isEmpty()) {
        parts.append(text("%n new history list(s)", static_cast<int>(changes.newHistories.size())));
    }
    return text("This stick has changes that are not in your library: %1. "
                "The export writes over these changes. "
                "To keep them, use Update from stick first.")
            .arg(parts.join(text(" and ")));
}

} // namespace rekordbox
} // namespace mixxx
// End of AI-generated text.
