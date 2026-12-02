#pragma once
// AI-generated (Claude Code). Start of AI-generated text.
// The name of a stick in the sidebar: the volume label (as the DJ named the
// stick), else the drive letter or folder name as before.

#include <QString>

namespace mixxx {
namespace rekordbox {

// `volumeName` is the volume label of the stick (may be empty).
// "E:/" with no label gives "E:"; a folder root with no label gives the
// folder name.
QString stickLabel(const QString& root, const QString& volumeName);

// Reads the volume label with QStorageInfo(root).name().
QString stickLabel(const QString& root);

} // namespace rekordbox
} // namespace mixxx

// End of AI-generated text.
