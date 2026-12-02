// AI-generated (Hermes implementer subagent). Start of AI-generated text.
// Mix Two: the clean-up of an export on a stick whose folders have another
// letter case than the stick paths of the library. Windows does not keep the
// letter case apart, so these tests compare the paths that the clean-up uses,
// not what the file system shows.
// End of AI-generated text.

#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QTemporaryDir>

#include "library/rekordbox/devicelibraryplusexportcleanup.h"
#include "library/rekordbox/devicelibraryplusmapping.h"

namespace mixxx {
namespace rekordbox {

namespace {

void makeFile(const QDir& root, const QString& relativePath) {
    ASSERT_TRUE(root.mkpath(QFileInfo(root.filePath(relativePath)).path()));
    QFile file(root.filePath(relativePath));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly)) << qPrintable(relativePath);
    ASSERT_EQ(4, file.write("data"));
}

} // namespace

// AI-generated (Hermes implementer subagent). Start of AI-generated text.
TEST(ExportPathsTest, CleanupRemovesFromTheFoldersOfTheStick) {
    QTemporaryDir stick;
    ASSERT_TRUE(stick.isValid());
    const QDir root(stick.path());
    // The folders of a stick that another program made in lower case.
    makeFile(root, QStringLiteral("pioneer/usbanlz/p001/0000aaaa/ANLZ0000.DAT"));
    makeFile(root, QStringLiteral("pioneer/usbanlz/p001/0000aaaa/ANLZ0000.EXT"));
    makeFile(root, QStringLiteral("pioneer/artwork/00001/b1.jpg"));
    makeFile(root, QStringLiteral("contents/artist/old.mp3"));

    DlpReplacedFiles replaced;
    replaced.anlzFolders.append(QStringLiteral("/PIONEER/USBANLZ/P001/0000AAAA"));
    replaced.imagePaths.append(QStringLiteral("/PIONEER/Artwork/00001/b1.jpg"));
    replaced.audioPaths.append(QStringLiteral("/Contents/artist/old.mp3"));

    QStringList removed;
    const int count = dlpRemoveReplacedFiles(stick.path(),
            replaced,
            {},
            {},
            nullptr,
            [&removed](const QString& diskPath) { removed.append(diskPath); });
    EXPECT_EQ(4, count);
    removed.sort();
    const QString base = stick.path() + QLatin1Char('/');
    EXPECT_EQ((QStringList{base + QStringLiteral("contents/artist/old.mp3"),
                      base + QStringLiteral("pioneer/artwork/00001/b1.jpg"),
                      base + QStringLiteral("pioneer/usbanlz/p001/0000aaaa/ANLZ0000.DAT"),
                      base + QStringLiteral("pioneer/usbanlz/p001/0000aaaa/ANLZ0000.EXT")}),
            removed);
    // The empty ANLZ folders go; the root folders stay.
    EXPECT_FALSE(QFileInfo::exists(root.filePath(QStringLiteral("pioneer/usbanlz/p001"))));
    EXPECT_TRUE(QFileInfo(root.filePath(QStringLiteral("pioneer/usbanlz"))).isDir());
}

TEST(ExportPathsTest, CleanupKeepsAFileThatARowUsesInOtherLetterCase) {
    QTemporaryDir stick;
    ASSERT_TRUE(stick.isValid());
    const QDir root(stick.path());
    makeFile(root, QStringLiteral("contents/artist/used.mp3"));
    DlpReplacedFiles replaced;
    replaced.audioPaths.append(QStringLiteral("/Contents/artist/used.mp3"));
    DlpContentRef row;
    row.id = 1;
    row.path = QStringLiteral("/contents/artist/used.mp3");
    QStringList removed;
    EXPECT_EQ(0,
            dlpRemoveReplacedFiles(stick.path(),
                    replaced,
                    {row},
                    {},
                    nullptr,
                    [&removed](const QString& diskPath) { removed.append(diskPath); }));
    EXPECT_TRUE(removed.isEmpty());
    EXPECT_TRUE(QFileInfo::exists(root.filePath(QStringLiteral("contents/artist/used.mp3"))));
}

TEST(ExportPathsTest, AnlzFolderChecksTheFoldersOfTheStick) {
    QTemporaryDir stick;
    ASSERT_TRUE(stick.isValid());
    const QDir root(stick.path());
    const QString stickPath = QStringLiteral("/Contents/artist/track.mp3");
    const QString folder = dlpAnlzFolder(stickPath, {});
    // Another program has files in that folder, in lower case.
    makeFile(root, folder.mid(1).toLower() + QStringLiteral("/ANLZ0000.DAT"));
    QStringList checked;
    const QString free = dlpAnlzFolder(stickPath,
            {},
            stick.path(),
            [&checked](const QString& diskPath) { checked.append(diskPath); });
    EXPECT_NE(dlpPathKey(folder), dlpPathKey(free));
    ASSERT_EQ(2, checked.size());
    EXPECT_EQ(stick.path() + folder.toLower(), checked.first());
    // The next folder is not on the stick: the names that exist get the
    // letter case of the stick.
    EXPECT_TRUE(checked.last().startsWith(stick.path() + QStringLiteral("/pioneer/usbanlz/")))
            << qPrintable(checked.last());
}
// End of AI-generated text.

} // namespace rekordbox
} // namespace mixxx
