#pragma once
// AI-generated (Claude Code). Start of AI-generated text.

#include <QList>
#include <QString>
#include <QStringList>

#include "library/dao/tagdao.h"

/// Mix Two: the text and the warning of the Tag 1..Tag 4 cells of the
/// library track table. Pure functions: no database, no widgets.
namespace mixxx::tagcells {

/// The text of a tag cell: the names of the tags (all of one level) in
/// their order in the level, joined with ", ". Empty for no tags.
QString cellText(const QList<Tag>& tagsOfLevel);

/// The levels (1 is the first) whose cell shows the warning triangle.
/// `cells` holds the cell texts of one track, level 1 first. A cell shows
/// the warning when it has text and a cell of a level above it is empty.
QList<int> warningLevels(const QStringList& cells);

/// The tooltip of the cell of a level (1 is the first): "Set a tag in
/// level N first", where N is the first empty level above it. Empty when
/// the cell shows no warning.
QString warningToolTip(const QStringList& cells, int level);

} // namespace mixxx::tagcells

// End of AI-generated text.
