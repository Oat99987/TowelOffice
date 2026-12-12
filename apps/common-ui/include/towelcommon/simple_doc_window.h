#include "towelcommon/app_window.h"
#include "towelcommon/ribbon.h"
#include "toweloffice.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPrinter>
#include <QPrintDialog>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>
#include <QSettings>

namespace {
static QString lastErr() {
    char* msg = towel_last_error_message();
    QString s = msg ? QString::fromUtf8(msg) : QStringLiteral("Unknown error");
    if (msg) towel_string_free(msg);
    return s;
}
class SimpleDocWindow : public towel::ui::AppWindow {
public:
    SimpleDocWindow(const QString& app, const QString& kind, const QString& ext, const QString& filter)
        : towel::ui::AppWindow(app), m_kind(kind), m_ext(ext), m_filter(filter) {
        auto* ribbon = new towel::ui::Ribbon(this);
        auto* home = ribbon->addPage(QStringLiteral("Home"));
        auto* fileGroup = home->addGroup(QStringLiteral("File"));
        auto* aNew = fileGroup->addAction(QStringLiteral("New"));
        auto* aOpen = fileGroup->addAction(QStringLiteral("Open"));
        auto* aSave = fileGroup->addAction(QStringLiteral("Save"));
        auto* aSaveAs = fileGroup->addAction(QStringLiteral("Save As"));
        connect(aNew, &QAction::triggered, this, [this]() { newDoc(); });
        connect(aOpen, &QAction::triggered, this, [this]() { openDoc(); });
        connect(aSave, &QAction::triggered, this, [this]() { saveDoc(false); });
        connect(aSaveAs, &QAction::triggered, this, [this]() { saveDoc(true); });

        auto* outputGroup = home->addGroup(QStringLiteral("Output"));
        auto* aExportPdf = outputGroup->addAction(QStringLiteral("Export PDF"));
        auto* aPrint = outputGroup->addAction(QStringLiteral("Print"));
        connect(aExportPdf, &QAction::triggered, this, [this]() { exportPdf(); });
        connect(aPrint, &QAction::triggered, this, [this]() { printDoc(); });

        setMenuWidget(ribbon);
        auto* central = new QWidget(this);
        auto* layout = new QVBoxLayout(central);
        auto* hint = new QLabel(QStringLiteral("Foundation editor: content is stored as JSON in the TowelOffice container. Full visual editing is built on this core."), central);
        hint->setWordWrap(true); hint->setObjectName("muted");
        m_edit = new QPlainTextEdit(central);
        m_edit->setAccessibleName(app + QStringLiteral(" content editor"));
        layout->addWidget(hint); layout->addWidget(m_edit, 1);
        setCentralWidget(central);

        m_autosave.setInterval(30000);
        connect(&m_autosave, &QTimer::timeout, this, [this]() { autosave(); });
        connect(m_edit, &QPlainTextEdit::textChanged, this, [this]() { if (!m_loading) m_dirty = true; });
        m_autosave.start();
        newDoc();
    }
    ~SimpleDocWindow() override { clearPkg(); }
    void openPath(const QString& path) { openDocPath(path); }

protected:
    void closeEvent(QCloseEvent* e) override {
        if (!maybeSave()) { e->ignore(); return; }
        clearAutosave();
        e->accept();
    }

    QString m_kind, m_ext, m_filter, m_path;
    QPlainTextEdit* m_edit = nullptr;
    TowelPackage* m_pkg = nullptr;
    QTimer m_autosave;
    bool m_dirty = false;
    bool m_loading = false;

    void clearPkg() { if (m_pkg) { towel_package_free(m_pkg); m_pkg = nullptr; } }
    QString autosavePath() const {
        const QString base = m_path.isEmpty() ? QStringLiteral("untitled") : QFileInfo(m_path).completeBaseName();
        return QDir(QDir::tempPath()).filePath(QStringLiteral("toweloffice-autosave-%1.%2").arg(base, m_ext));
    }
    void clearAutosave() { const QString p = autosavePath(); if (QFileInfo::exists(p)) QFile::remove(p); }
    bool maybeSave() {
        if (!m_dirty) return true;
        const auto r = QMessageBox::question(this, QStringLiteral("Unsaved changes"), QStringLiteral("Save changes before closing?"), QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (r == QMessageBox::Save) return saveDoc(false);
        return r == QMessageBox::Discard;
    }

    QByteArray normalizedJson() const {
        const QByteArray json = m_edit->toPlainText().toUtf8();
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(json, &err);
        if (err.error != QJsonParseError::NoError) {
            QJsonObject root; root["version"] = 1; root["type"] = m_kind; root["text"] = m_edit->toPlainText();
            return QJsonDocument(root).toJson(QJsonDocument::Compact);
        }
        return doc.toJson(QJsonDocument::Compact);
    }

    bool writePackageToPath(const QString& path) {
        if (!m_pkg) return false;
        const QByteArray out = normalizedJson();
        if (towel_package_set_content_json(m_pkg, out.constData()) != TOWEL_OK) return false;
        towel_package_set_title(m_pkg, QFileInfo(path).completeBaseName().toUtf8().constData());
        if (towel_package_save(m_pkg, path.toUtf8().constData()) != TOWEL_OK) return false;
        return true;
    }

    void autosave() {
        if (!m_dirty || !m_pkg) return;
        if (writePackageToPath(autosavePath())) statusBar()->showMessage(QStringLiteral("Autosaved recovery copy at %1").arg(QDateTime::currentDateTime().toString("HH:mm:ss")), 3000);
    }

    void newDoc() {
        if (!maybeSave()) return;
        clearPkg();
        if (towel_package_new(m_kind.toUtf8().constData(), &m_pkg) != TOWEL_OK) { QMessageBox::critical(this, QStringLiteral("Error"), lastErr()); return; }
        m_path.clear();
        QJsonObject root; root["version"] = 1; root["type"] = m_kind; root["content"] = QJsonObject();
        m_loading = true;
        m_edit->setPlainText(QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented)));
        m_loading = false;
        m_dirty = false;
        setWindowTitle(windowTitle().split(" - ").first() + QStringLiteral(" - TowelOffice (new)"));
        statusBar()->showMessage(QStringLiteral("New document"));
    }
    void openDoc() {
        if (!maybeSave()) return;
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Open document"), QString(), m_filter);
        if (path.isEmpty()) return;
        openDocPath(path);
    }
    void openDocPath(const QString& path) {
        TowelPackage* pkg = nullptr;
        if (towel_package_open(path.toUtf8().constData(), &pkg) != TOWEL_OK) { QMessageBox::critical(this, QStringLiteral("Open failed"), lastErr()); return; }
        char* json = towel_package_get_content_json(pkg);
        QString text = json ? QString::fromUtf8(json) : QString();
        if (json) towel_string_free(json);
        clearPkg(); m_pkg = pkg; m_path = path;
        m_loading = true; m_edit->setPlainText(text); m_loading = false; m_dirty = false;
        setWindowTitle(windowTitle().split(" - ").first() + QStringLiteral(" - TowelOffice (%1)").arg(path));
        statusBar()->showMessage(QStringLiteral("Opened %1").arg(path));
        { QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice")); QStringList rf = s.value("recentFiles").toStringList(); rf.removeAll(path); rf.prepend(path); while (rf.size()>15) rf.removeLast(); s.setValue("recentFiles", rf); }
    }
    bool saveDoc(bool saveAs) {
        if (!m_pkg) newDoc();
        QString path = m_path;
        if (saveAs || path.isEmpty()) {
            path = QFileDialog::getSaveFileName(this, QStringLiteral("Save document"), path.isEmpty() ? QStringLiteral("document.%1").arg(m_ext) : path, m_filter);
            if (path.isEmpty()) return false;
        }
        if (!writePackageToPath(path)) { QMessageBox::critical(this, QStringLiteral("Save failed"), lastErr()); return false; }
        m_path = path;
        m_dirty = false;
        clearAutosave();
        setWindowTitle(windowTitle().split(" - ").first() + QStringLiteral(" - TowelOffice (%1)").arg(path));
        statusBar()->showMessage(QStringLiteral("Saved %1").arg(path));
        { QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice")); QStringList rf = s.value("recentFiles").toStringList(); rf.removeAll(path); rf.prepend(path); while (rf.size()>15) rf.removeLast(); s.setValue("recentFiles", rf); }
        return true;
    }
    void exportPdf() {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export PDF"), QStringLiteral("document.pdf"), QStringLiteral("PDF (*.pdf)"));
        if (path.isEmpty()) return;
        const QString title = m_path.isEmpty() ? windowTitle().split(" - ").first() : QFileInfo(m_path).completeBaseName();
        const int rc = towel_pdf_write_simple(path.toUtf8().constData(), title.toUtf8().constData(), m_edit->toPlainText().toUtf8().constData());
        if (rc != TOWEL_OK) { QMessageBox::critical(this, QStringLiteral("Export failed"), lastErr()); return; }
        statusBar()->showMessage(QStringLiteral("Exported PDF: %1").arg(path));
    }
    void printDoc() {
        QPrinter printer(QPrinter::HighResolution);
        QPrintDialog dlg(&printer, this);
        if (dlg.exec() != QDialog::Accepted) return;
        m_edit->print(&printer);
        statusBar()->showMessage(QStringLiteral("Print job sent."));
    }
};
}

