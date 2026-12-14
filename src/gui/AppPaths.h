#pragma once
// ---------------------------------------------------------------------------
// AppPaths : Portable project-root / deployment-root data path resolution.
// All persistent records, backups, invoices, reports, exports and images live
// under <ProjectRoot>/data/ (or <ExeDir>/data/ for standalone builds).
// ---------------------------------------------------------------------------
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QString>

namespace gui {
namespace paths {

inline QString findProjectRootFromExe() {
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 6; ++i) {
        if (QFileInfo::exists(dir.filePath("CMakeLists.txt")) &&
            QDir(dir.filePath("src")).exists()) {
            return dir.absolutePath();
        }
        if (!dir.cdUp()) break;
    }
    return QString();
}

inline QString dataDir() {
    if (QStandardPaths::isTestModeEnabled()) {
        return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }
    const QByteArray env = qgetenv("CAFENOIR_DATA_DIR");
    if (!env.isEmpty()) {
        return QDir(QString::fromUtf8(env)).absolutePath();
    }
    const QString exeDir = QCoreApplication::applicationDirPath();
    if (!exeDir.isEmpty()) {
        const QString localData = QDir(exeDir).filePath("data");
        if (QDir(localData).exists()) {
            return localData;
        }
        const QString projectRoot = findProjectRootFromExe();
        if (!projectRoot.isEmpty()) {
            return QDir(projectRoot).filePath("data");
        }
#ifdef CAFENOIR_SOURCE_DATA_DIR
        const QString srcData = QString::fromUtf8(CAFENOIR_SOURCE_DATA_DIR);
        if (QDir(srcData).exists()) {
            return srcData;
        }
#endif
        return localData;
    }
    return QDir::current().filePath("data");
}

inline QString databaseFile()   { return QDir(dataDir()).filePath("cafenoir_data.cn"); }
inline QString backupsDir()     { return QDir(dataDir()).filePath("backups"); }
inline QString invoicesDir()    { return QDir(dataDir()).filePath("invoices"); }
inline QString reportsDir()     { return QDir(dataDir()).filePath("reports"); }
inline QString exportsDir()     { return QDir(dataDir()).filePath("exports"); }
inline QString menuImagesDir()  { return QDir(dataDir()).filePath("menu_images"); }
inline QString adminPhotoFile() { return QDir(dataDir()).filePath("admin_photo.png"); }

inline QString legacyAppDataDir() {
    if (QStandardPaths::isTestModeEnabled()) return QString();
    const QString roaming = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!roaming.isEmpty() && QFileInfo::exists(QDir(roaming).filePath("cafenoir_data.cn"))) {
        return roaming;
    }
    const QString generic = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!generic.isEmpty()) {
        const QString localDir = QDir(generic).filePath("Cafe Noir");
        if (QFileInfo::exists(QDir(localDir).filePath("cafenoir_data.cn"))) return localDir;
    }
    return roaming;
}

inline bool ensureDataDirectories(QString* errorOut = nullptr) {
    const QString dirs[] = {
        dataDir(), backupsDir(), invoicesDir(), reportsDir(), exportsDir(), menuImagesDir()
    };
    for (const QString& d : dirs) {
        if (!QDir().mkpath(d)) {
            if (errorOut) {
                *errorOut = QString("Could not create required data directory:\n%1").arg(d);
            }
            return false;
        }
    }
    // Verify write permission in dataDir()
    const QString probe = QDir(dataDir()).filePath(".write_probe");
    QFile f(probe);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorOut) {
            *errorOut = QString("Data directory is not writable:\n%1").arg(dataDir());
        }
        return false;
    }
    f.close();
    QFile::remove(probe);
    return true;
}

inline QString resolveMenuImagePath(const QString& storedPath) {
    const QString trimmed = storedPath.trimmed();
    if (trimmed.isEmpty()) return QString();

    // 1) Relative to dataDir() (portable format: "menu_images/item_....png")
    const QString rel = QDir(dataDir()).filePath(trimmed);
    if (QFileInfo::exists(rel)) return rel;

    // 2) Exact path if it exists on this machine
    if (QFileInfo::exists(trimmed)) return trimmed;

    // 3) Filename fallback inside menuImagesDir() (recovers moved/migrated images)
    const QString byName = QDir(menuImagesDir()).filePath(QFileInfo(trimmed).fileName());
    if (QFileInfo::exists(byName)) return byName;

    // 4) Project-root data/ fallback (useful in test mode or custom data dirs)
    const QString projectRoot = findProjectRootFromExe();
    if (!projectRoot.isEmpty()) {
        const QDir projData(QDir(projectRoot).filePath("data"));
        const QString projRel = projData.filePath(trimmed);
        if (QFileInfo::exists(projRel)) return projRel;
        const QString projByName = QDir(projData.filePath("menu_images")).filePath(QFileInfo(trimmed).fileName());
        if (QFileInfo::exists(projByName)) return projByName;
    }
#ifdef CAFENOIR_SOURCE_DATA_DIR
    {
        const QDir srcData(QString::fromUtf8(CAFENOIR_SOURCE_DATA_DIR));
        const QString srcRel = srcData.filePath(trimmed);
        if (QFileInfo::exists(srcRel)) return srcRel;
        const QString srcByName = QDir(srcData.filePath("menu_images")).filePath(QFileInfo(trimmed).fileName());
        if (QFileInfo::exists(srcByName)) return srcByName;
    }
#endif

    return trimmed;
}

} // namespace paths
} // namespace gui
