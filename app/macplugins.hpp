#pragma once

#include <CoreFoundation/CoreFoundation.h>
#include <copyfile.h>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QUrl>
#include <optional>

// Qt skips files with the macOS hidden flag when discovering plugins, even
// through symlinks. QApplication aborts if this happens to the Cocoa plugin.
inline bool prepareMacPlugins(std::optional<QTemporaryDir>& staging) {
    const auto bundle = CFBundleGetMainBundle();
    if (!bundle) return true;
    const auto url = CFBundleCopyBundleURL(bundle);
    if (!url) return true;
    const auto bundlePath = QUrl::fromCFURL(url).toLocalFile();
    CFRelease(url);
    if (!QDir::isAbsolutePath(bundlePath)) return false;

    // The development .app uses the Qt kit and has no deployed plugins.
    const QDir contents(bundlePath + "/Contents");
    if (!contents.exists("Resources/qt.conf") && !contents.exists("PlugIns")) return true;
    const QDir plugins(contents.filePath("PlugIns"));
    if (QFileInfo(plugins.path()).isSymLink() || QFileInfo(plugins.filePath("platforms")).isSymLink())
        return false;
    const QFileInfo cocoa(plugins.filePath("platforms/libqcocoa.dylib"));
    if (!cocoa.isFile() || !cocoa.isReadable() || cocoa.isSymLink()) return false;

    const auto groups = plugins.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks | QDir::Hidden);
    for (const auto& group : groups) {
        const QDir dir(plugins.filePath(group));
        const auto files = dir.entryInfoList({"libq*.dylib"}, QDir::Files | QDir::Hidden | QDir::NoSymLinks);
        for (const auto& file : files) {
            if (!file.isHidden()) continue;
            if (!staging) staging.emplace(QDir::temp().filePath("CoachTicketDesk-plugins-XXXXXX"));
            if (!staging->isValid() || !QDir(staging->path()).mkpath(group)) return false;
            // Copy just the signed bytes. Never change flags in the installed app.
            const auto dest = staging->filePath(group + '/' + file.fileName());
            if (copyfile(QFile::encodeName(file.filePath()), QFile::encodeName(dest), nullptr,
                         COPYFILE_DATA | COPYFILE_EXCL | COPYFILE_NOFOLLOW) != 0 ||
                QFileInfo(dest).isHidden()) return false;
        }
    }
    if (staging) QCoreApplication::addLibraryPath(staging->path());
    return true;
}

inline void showMacPluginError() {
    // The Qt window system is not available yet.
    CFUserNotificationDisplayAlert(0, kCFUserNotificationStopAlertLevel, nullptr, nullptr, nullptr,
        CFSTR("CoachTicketDesk could not start"),
        CFSTR("The macOS interface plugin is unavailable. Extract the entire app again into Applications and check for free disk space. Your tickets are stored separately."),
        CFSTR("OK"), nullptr, nullptr, nullptr);
}
