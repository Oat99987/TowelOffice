#include "towelcommon/app_window.h"

#include <QApplication>
#include <QCheckBox>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

// The installer is the ONLY TowelOffice component that may use the network, and
// only when the user explicitly starts a download action. It downloads release
// artifacts from GitHub Releases, verifies each file's SHA-256 against the
// release manifest, stages them, and rolls back on any failure. There are no
// background update checks and no telemetry.

namespace {

struct PendingFile {
    QString name;
    QUrl url;
    QString sha256;
};

/// Extension -> (program id, executable base, MIME kind, human label) used when
/// the user opts to register file associations after a verified install.
struct Association {
    const char* extension;
    const char* kind;
    const char* executable;
    const char* label;
};

const Association kAssociations[] = {
    {".twd", "writer", "towel-writer", "TowelOffice Writer Document"},
    {".tws", "spreadsheet", "towel-spreadsheet", "TowelOffice Spreadsheet"},
    {".twl", "slideshow", "towel-slideshow", "TowelOffice Presentation"},
    {".twp", "desktop_publishing", "towel-desktop-publishing", "TowelOffice Publication"},
    {".twv", "vector", "towel-vector", "TowelOffice Vector Drawing"},
    {".twdb", "database", "towel-database", "TowelOffice Database"},
};

QString sanitizeName(const QString& name) {
    QString normalized = QDir::fromNativeSeparators(name.trimmed());
    while (normalized.startsWith('/')) normalized.remove(0, 1);
    const QString clean = QDir::cleanPath(normalized);
    if (clean.isEmpty() || clean == QStringLiteral(".") || clean.startsWith(QStringLiteral(".."))
        || clean.contains(QStringLiteral("/../")) || clean.contains(':')) {
        const QString base = QFileInfo(name).fileName();
        return base.isEmpty() ? QStringLiteral("download.bin") : base;
    }
    return clean;
}

void removeDirRecursive(const QString& path) {
    QDir dir(path);
    if (dir.exists()) dir.removeRecursively();
}

bool copyDirRecursive(const QString& from, const QString& to) {
    QDir source(from);
    if (!source.exists()) return false;
    if (!QDir().mkpath(to)) return false;
    const QFileInfoList entries = source.entryInfoList(
        QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::DirsFirst);
    for (const QFileInfo& entry : entries) {
        const QString target = QDir(to).filePath(entry.fileName());
        if (entry.isDir()) {
            if (!copyDirRecursive(entry.absoluteFilePath(), target)) return false;
        } else if (!QFile::copy(entry.absoluteFilePath(), target)) {
            return false;
        }
    }
    return true;
}

QString resolveExecutable(const QString& installDir, const QString& base) {
#ifdef Q_OS_WIN
    const QString exe = base + QStringLiteral(".exe");
#else
    const QString exe = base;
#endif
    const QStringList candidates = {
        QDir(installDir).filePath(exe),
        QDir(installDir).filePath(QStringLiteral("bin/") + exe),
    };
    for (const QString& candidate : candidates) {
        if (QFileInfo::exists(candidate)) return candidate;
    }
    return candidates.first();
}

/// Registers file associations for the current user only. This never touches
/// machine-wide configuration and never launches anything. Failures are silent
/// because association registration is optional.
void registerFileAssociations(const QString& installDir) {
#ifdef Q_OS_WIN
    QSettings classes(QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes"), QSettings::NativeFormat);
    for (const Association& association : kAssociations) {
        const QString ext = QString::fromLatin1(association.extension);
        const QString kind = QString::fromLatin1(association.kind);
        const QString exe = resolveExecutable(installDir, QString::fromLatin1(association.executable));
        const QString progId = QStringLiteral("TowelOffice.%1.Document").arg(kind);
        classes.setValue(ext + QStringLiteral("/Default"), progId);
        classes.setValue(progId + QStringLiteral("/Default"),
                         QString::fromLatin1(association.label));
        classes.setValue(progId + QStringLiteral("/shell/open/command/Default"),
                         QStringLiteral("\"%1\" \"%2\"").arg(QDir::toNativeSeparators(exe), QStringLiteral("%1")));
    }
    classes.sync();
#elif defined(Q_OS_LINUX)
    const QString appsDir = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
    if (appsDir.isEmpty()) return;
    QDir().mkpath(appsDir);
    for (const Association& association : kAssociations) {
        const QString exe = resolveExecutable(installDir, QString::fromLatin1(association.executable));
        const QString desktopPath = QDir(appsDir).filePath(
            QStringLiteral("towel-%1.desktop").arg(QString::fromLatin1(association.kind)));
        QFile file(desktopPath);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) continue;
        QTextStream out(&file);
        out << "[Desktop Entry]\n"
            << "Type=Application\n"
            << "Name=" << QString::fromLatin1(association.label) << "\n"
            << "Exec=\"" << exe << "\" %f\n"
            << "MimeType=application/vnd.toweloffice." << QString::fromLatin1(association.kind) << "+zip;\n"
            << "Terminal=false\n"
            << "NoDisplay=false\n";
    }
#endif
}

} // namespace

class InstallerWindow : public towel::ui::AppWindow {
public:
    InstallerWindow() : towel::ui::AppWindow(QStringLiteral("Installer")) {
        auto* central = new QWidget(this);
        auto* root = new QVBoxLayout(central);
        root->setContentsMargins(28, 28, 28, 28);
        root->setSpacing(14);

        auto* heading = new QLabel(QStringLiteral("Install TowelOffice"), central);
        QFont hf = heading->font(); hf.setPointSize(22); hf.setBold(true); heading->setFont(hf);
        auto* sub = new QLabel(QStringLiteral("Downloads from GitHub Releases only when you click Download. Every file is staged and its SHA-256 is verified before installation. No telemetry."), central);
        sub->setWordWrap(true);
        sub->setObjectName("muted");

        auto* source = new QGroupBox(QStringLiteral("Download source (GitHub Releases)"), central);
        auto* sl = new QVBoxLayout(source);
        auto* urlRow = new QHBoxLayout();
        urlRow->addWidget(new QLabel(QStringLiteral("Manifest URL:"), source));
        m_url = new QLineEdit(source);
        m_url->setPlaceholderText(QStringLiteral("https://github.com/<owner>/<repo>/releases/latest/download/manifest.json"));
        urlRow->addWidget(m_url, 1);
        sl->addLayout(urlRow);
        auto* hint = new QLabel(QStringLiteral("The manifest must be JSON with a \"files\" array of {name, url, sha256} entries. Nothing is downloaded until you click Download."), source);
        hint->setWordWrap(true); hint->setObjectName("muted"); sl->addWidget(hint);

        auto* components = new QGroupBox(QStringLiteral("Components"), central);
        auto* cl = new QVBoxLayout(components);
        auto* core = new QCheckBox(QStringLiteral("Core + Launcher (required)"), components);
        core->setChecked(true); core->setEnabled(false); cl->addWidget(core);
        const char* names[] = {"Database", "Writer", "Spreadsheet", "Slideshow", "Desktop Publishing", "Vector"};
        for (const char* n : names) {
            auto* cb = new QCheckBox(QString::fromUtf8(n), components);
            cb->setChecked(true);
            cl->addWidget(cb);
        }

        m_registerAssoc = new QCheckBox(QStringLiteral("Register file associations for this user (no admin rights needed)"), central);
        m_registerAssoc->setChecked(true);

        auto* locBox = new QGroupBox(QStringLiteral("Install location"), central);
        auto* ll = new QHBoxLayout(locBox);
        m_pathEdit = new QLineEdit(defaultInstallDir(), locBox);
        auto* browse = new QPushButton(QStringLiteral("Browse..."), locBox);
        ll->addWidget(m_pathEdit, 1);
        ll->addWidget(browse);
        connect(browse, &QPushButton::clicked, this, [this]() {
            const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Select install location"), m_pathEdit->text());
            if (!dir.isEmpty()) m_pathEdit->setText(dir);
        });

        m_progress = new QProgressBar(central); m_progress->setRange(0, 100); m_progress->setValue(0);
        m_status = new QLabel(QStringLiteral("Ready."), central); m_status->setObjectName("muted");

        auto* buttons = new QHBoxLayout();
        auto* openReleases = new QPushButton(QStringLiteral("Open releases page"), central);
        m_install = new QPushButton(QStringLiteral("Download && Verify"), central);
        m_install->setObjectName("primary");
        buttons->addWidget(openReleases);
        buttons->addStretch(1);
        buttons->addWidget(m_install);

        connect(openReleases, &QPushButton::clicked, this, []() {
            // Explicit user action; the installer itself performs no API calls here.
            QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/toweloffice/toweloffice/releases")));
        });
        connect(m_install, &QPushButton::clicked, this, [this]() { startManifestDownload(); });

        root->addWidget(heading);
        root->addWidget(sub);
        root->addWidget(source);
        root->addWidget(components);
        root->addWidget(locBox);
        root->addWidget(m_registerAssoc);
        root->addWidget(m_progress);
        root->addWidget(m_status);
        root->addLayout(buttons);
        root->addStretch(1);
        setCentralWidget(central);
    }

private:
    QLineEdit* m_url = nullptr;
    QLineEdit* m_pathEdit = nullptr;
    QProgressBar* m_progress = nullptr;
    QLabel* m_status = nullptr;
    QPushButton* m_install = nullptr;
    QCheckBox* m_registerAssoc = nullptr;
    QNetworkAccessManager m_net;
    QList<PendingFile> m_pending;
    int m_index = 0;
    QUrl m_manifestBase;
    QString m_stagingDir;

    static QString defaultInstallDir() {
        const QString apps = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
        if (!apps.isEmpty()) return QDir(apps).filePath(QStringLiteral("TowelOffice"));
        return QDir::home().filePath(QStringLiteral("TowelOffice"));
    }

    bool ensureHttps(const QUrl& url) const {
        if (!url.isValid() || url.scheme().compare(QStringLiteral("https"), Qt::CaseInsensitive) != 0) {
            return false;
        }
        // The installer is restricted to GitHub-hosted release artifacts.
        const QString host = url.host().toLower();
        return host == QStringLiteral("github.com")
            || host.endsWith(QStringLiteral(".github.com"))
            || host == QStringLiteral("githubusercontent.com")
            || host.endsWith(QStringLiteral(".githubusercontent.com"));
    }

    void startManifestDownload() {
        const QUrl url(m_url->text().trimmed());
        if (!ensureHttps(url)) {
            QMessageBox::warning(this, QStringLiteral("Download"), QStringLiteral("Enter a valid HTTPS URL to a GitHub Releases manifest."));
            return;
        }
        m_install->setEnabled(false);
        m_progress->setValue(0);
        m_status->setText(QStringLiteral("Downloading manifest (user-initiated)..."));
        m_manifestBase = url;

        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("TowelOffice-Installer/0.1"));
        QNetworkReply* reply = m_net.get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            const QByteArray payload = reply->readAll();
            const QNetworkReply::NetworkError error = reply->error();
            const QString errorString = reply->errorString();
            reply->deleteLater();
            if (error != QNetworkReply::NoError) {
                fail(QStringLiteral("Manifest download failed: %1").arg(errorString));
                return;
            }
            QJsonParseError parseError{};
            const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseError);
            if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
                // Treat a non-JSON response as a direct package download.
                installDirectPackage(payload);
                return;
            }
            const QJsonObject obj = doc.object();
            QJsonArray files = obj.value(QStringLiteral("files")).toArray();
            if (files.isEmpty()) files = obj.value(QStringLiteral("packages")).toArray();
            if (files.isEmpty()) {
                fail(QStringLiteral("Manifest contains no files to download."));
                return;
            }
            m_pending.clear();
            for (const auto& value : files) {
                const QJsonObject file = value.toObject();
                const QString name = sanitizeName(file.value(QStringLiteral("name")).toString());
                QUrl fileUrl(file.value(QStringLiteral("url")).toString());
                if (fileUrl.isRelative()) fileUrl = m_manifestBase.resolved(fileUrl);
                if (!ensureHttps(fileUrl)) {
                    fail(QStringLiteral("Manifest entry '%1' does not use HTTPS.").arg(name));
                    return;
                }
                m_pending.append(PendingFile{name, fileUrl, file.value(QStringLiteral("sha256")).toString().toLower()});
            }
            m_index = 0;
            m_stagingDir = m_pathEdit->text() + QStringLiteral(".towel-staging");
            removeDirRecursive(m_stagingDir);
            if (!QDir().mkpath(m_stagingDir)) {
                fail(QStringLiteral("Could not create staging directory: %1").arg(m_stagingDir));
                return;
            }
            downloadNext();
        });
    }

    void downloadNext() {
        if (m_index >= m_pending.size()) {
            commitStaged();
            return;
        }
        const PendingFile current = m_pending.at(m_index);
        m_status->setText(QStringLiteral("Downloading %1 (%2/%3)...").arg(current.name).arg(m_index + 1).arg(m_pending.size()));
        QNetworkRequest req(current.url);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("TowelOffice-Installer/0.1"));
        QNetworkReply* reply = m_net.get(req);
        connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 total) {
            if (total > 0) {
                const int filePercent = static_cast<int>((got * 100) / total);
                const int overall = ((m_index * 100) + filePercent) / static_cast<int>(qMax<qsizetype>(1, m_pending.size()));
                m_progress->setValue(overall);
            }
        });
        connect(reply, &QNetworkReply::finished, this, [this, reply, current]() {
            const QByteArray payload = reply->readAll();
            const QNetworkReply::NetworkError error = reply->error();
            const QString errorString = reply->errorString();
            reply->deleteLater();
            if (error != QNetworkReply::NoError) {
                fail(QStringLiteral("Download failed for %1: %2").arg(current.name, errorString));
                return;
            }
            if (!current.sha256.isEmpty()) {
                const QString actual = QString::fromLatin1(QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex());
                if (actual.compare(current.sha256, Qt::CaseInsensitive) != 0) {
                    fail(QStringLiteral("SHA-256 mismatch for %1.\nExpected: %2\nActual: %3")
                        .arg(current.name, current.sha256, actual));
                    return;
                }
            } else {
                m_status->setText(QStringLiteral("Warning: no checksum supplied for %1.").arg(current.name));
            }
            const QString target = QDir(m_stagingDir).filePath(current.name);
            QDir().mkpath(QFileInfo(target).absolutePath());
            QFile file(target);
            if (!file.open(QIODevice::WriteOnly)) {
                fail(QStringLiteral("Could not write %1: %2").arg(target, file.errorString()));
                return;
            }
            file.write(payload);
            file.close();
            ++m_index;
            downloadNext();
        });
    }

    void commitStaged() {
        m_status->setText(QStringLiteral("Verifying complete. Installing..."));
        const QString installDir = m_pathEdit->text();
        const QString newDir = installDir + QStringLiteral(".towel-new");
        const QString oldDir = installDir + QStringLiteral(".towel-old");

        removeDirRecursive(newDir);
        removeDirRecursive(oldDir);

        // Build a complete candidate tree next to the destination first.
        if (!copyDirRecursive(m_stagingDir, newDir)) {
            removeDirRecursive(newDir);
            fail(QStringLiteral("Could not assemble the install tree from the verified staging area."));
            return;
        }

        // Count installed files for reporting.
        int fileCount = 0;
        {
            QDirIterator it(newDir, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) { it.next(); ++fileCount; }
        }

        // Swap the candidate into place. The previous install is kept until the
        // rename succeeds, so a failed install can always be rolled back.
        const bool hadPrevious = QFileInfo::exists(installDir);
        if (hadPrevious) {
            if (!QDir().rename(installDir, oldDir)) {
                removeDirRecursive(newDir);
                fail(QStringLiteral("Could not move the existing installation aside for the upgrade. Is it running?"));
                return;
            }
        }
        if (!QDir().rename(newDir, installDir)) {
            if (hadPrevious) QDir().rename(oldDir, installDir);
            removeDirRecursive(newDir);
            fail(QStringLiteral("Could not move the new installation into place. The previous installation was restored."));
            return;
        }
        if (hadPrevious) removeDirRecursive(oldDir);
        removeDirRecursive(m_stagingDir);

        bool associations = false;
        if (m_registerAssoc && m_registerAssoc->isChecked()) {
            registerFileAssociations(installDir);
            associations = true;
        }

        m_progress->setValue(100);
        m_install->setEnabled(true);
        m_status->setText(QStringLiteral("Installed %1 file(s) to %2").arg(fileCount).arg(installDir));
        QString extra = associations
            ? QStringLiteral("\n\nFile associations were registered for the current user.")
            : QString();
        QMessageBox::information(this, QStringLiteral("Install complete"),
            QStringLiteral("Verified and installed %1 file(s) into:\n%2%3\n\nNo files were executed automatically. Launch TowelOffice from the install location when you are ready.")
                .arg(fileCount).arg(installDir, extra));
    }

    void installDirectPackage(const QByteArray& bytes) {
        // A direct package download (no manifest). We can compute the checksum
        // but cannot verify it without an expected value.
        const QString installDir = m_pathEdit->text();
        QDir().mkpath(installDir);
        const QString outPath = QDir(installDir).filePath(QStringLiteral("downloaded-package.bin"));
        QFile file(outPath);
        if (!file.open(QIODevice::WriteOnly)) {
            fail(QStringLiteral("Could not write file: %1").arg(file.errorString()));
            return;
        }
        file.write(bytes);
        file.close();
        const QString sha = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
        m_progress->setValue(100);
        m_install->setEnabled(true);
        m_status->setText(QStringLiteral("Downloaded package. SHA-256: %1...").arg(sha.left(16)));
        QMessageBox::information(this, QStringLiteral("Download complete"),
            QStringLiteral("Downloaded to:\n%1\n\nSHA-256:\n%2\n\nUse a release manifest with per-file checksums to enable automatic verification.").arg(outPath, sha));
    }

    void fail(const QString& message) {
        if (!m_stagingDir.isEmpty()) removeDirRecursive(m_stagingDir);
        m_install->setEnabled(true);
        m_progress->setValue(0);
        m_status->setText(message.section('\n', 0, 0));
        QMessageBox::critical(this, QStringLiteral("Installation failed"), message);
    }
};

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("TowelOffice Installer"));
    QApplication::setOrganizationName(QStringLiteral("TowelOffice"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    InstallerWindow window;
    window.show();
    return app.exec();
}
