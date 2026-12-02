#pragma once
// AI-generated (Hermes implementer subagent). Start of AI-generated text.

#include <QList>

#include "library/rekordbox/devicelibraryplusexporter.h"
#include "track/trackid.h"

class TagDao;

namespace mixxx {

/// Mix Two: the tags of the library for the My Tag tables of a stick. The
/// first four levels become the four My Tag categories, with all their tags in
/// their order (also tags that no track of the export has); levels 5 and up
/// are not exported. `trackTags` holds the tags of the given tracks in the
/// first four levels, level by level and tag by tag; tracks without such tags
/// are not in it. Call it on the thread of the library database.
rekordbox::DlpExportMyTags myTagsForExport(const TagDao& dao, const QList<TrackId>& trackIds);

} // namespace mixxx

// End of AI-generated text.
