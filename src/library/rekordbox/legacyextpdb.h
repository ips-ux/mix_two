#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QByteArray>
#include <QList>
#include <QString>
#include <optional>

#include "library/rekordbox/legacylibrary.h"

namespace mixxx::rekordbox {

/// Mix Two: the My Tag rows of a legacy `exportExt.pdb`.
struct LegacyExtTags {
    /// In the order of the file: each category, then its tags.
    QList<LegacyTag> tags;
    QList<LegacyTagLink> tagLinks;
};

/// Reads the tags table (type 3) and the tag_tracks table (type 4) of the
/// bytes of `exportExt.pdb`. The layout comes from Deep Symmetry's public
/// analysis and from rekordbox-made files. Returns no value and sets
/// *pError (if not null) when the bytes are not a readable file.
std::optional<LegacyExtTags> legacyExtTagsFromPdb(const QByteArray& bytes, QString* pError);

/// Reads `exportExt.pdb` (any letter case) in the folder of `pdbPath`, the
/// path of `export.pdb`. It only reads the file. No value and an empty
/// *pError when there is no such file; no value and a reason when the file
/// cannot be read.
std::optional<LegacyExtTags> legacyExtTagsBesidePdb(const QString& pdbPath, QString* pError);

} // namespace mixxx::rekordbox

// End of AI-generated text.
