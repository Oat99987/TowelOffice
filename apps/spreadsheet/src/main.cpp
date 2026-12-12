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
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPrinter>
#include <QPrintDialog>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStatusBar>
#include <QTableWidget>
#include <QTextStream>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>
#include <QTextDocument>
#include <QSettings>
#include <QVector>
#include <algorithm>

namespace {
static QString lastErr() {
    char* msg = towel_last_error_message();
    QString s = msg ? QString::fromUtf8(msg) : QStringLiteral("Unknown error");
    if (msg) towel_string_free(msg);
    return s;
}

class SpreadsheetWindow : public towel::ui::AppWindow {
public:
    SpreadsheetWindow() : towel::ui::AppWindow(QStringLiteral("Spreadsheet")) {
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

        auto* data = ribbon->addPage(QStringLiteral("Data"));
        auto* importGroup = data->addGroup(QStringLiteral("Import"));
        auto* aImportCsv = importGroup->addAction(QStringLiteral("Import CSV"));
        auto* aImportXlsx = importGroup->addAction(QStringLiteral("Import XLSX"));
        auto* aImportOds = importGroup->addAction(QStringLiteral("Import ODS"));
        connect(aImportCsv, &QAction::triggered, this, [this]() { importCsv(); });
        connect(aImportXlsx, &QAction::triggered, this, [this]() { importXlsx(); });
        connect(aImportOds, &QAction::triggered, this, [this]() { importOds(); });

        auto* exportGroup = data->addGroup(QStringLiteral("Export"));
        auto* aExportCsv = exportGroup->addAction(QStringLiteral("Export CSV"));
        auto* aExportXlsx = exportGroup->addAction(QStringLiteral("Export XLSX"));
        auto* aExportOds = exportGroup->addAction(QStringLiteral("Export ODS"));
        connect(aExportCsv, &QAction::triggered, this, [this]() { exportCsv(); });
        connect(aExportXlsx, &QAction::triggered, this, [this]() { exportXlsx(); });
        connect(aExportOds, &QAction::triggered, this, [this]() { exportOds(); });

        auto* output = ribbon->addPage(QStringLiteral("Output"));
        auto* outputGroup = output->addGroup(QStringLiteral("Print"));
        auto* aExportPdf = outputGroup->addAction(QStringLiteral("Export PDF"));
        auto* aPrint = outputGroup->addAction(QStringLiteral("Print"));
        connect(aExportPdf, &QAction::triggered, this, [this]() { exportPdf(); });
        connect(aPrint, &QAction::triggered, this, [this]() { printDoc(); });

        setMenuWidget(ribbon);

        auto* central = new QWidget(this);
        auto* layout = new QVBoxLayout(central);
        layout->setContentsMargins(8,8,8,8);
        auto* formulaRow = new QHBoxLayout();
        formulaRow->addWidget(new QLabel(QStringLiteral("fx"), central));
        m_formula = new QLineEdit(central);
        m_formula->setPlaceholderText(QStringLiteral("Value or formula (e.g. =SUM(1,2,3)). Cell refs like =A1+B2 are resolved from the grid."));
        formulaRow->addWidget(m_formula, 1);
        layout->addLayout(formulaRow);

        m_grid = new QTableWidget(100, 26, central);
        m_grid->setAccessibleName(QStringLiteral("Spreadsheet grid"));
        m_grid->setAccessibleDescription(QStringLiteral("Editable cells. Use the formula bar for values and formulas."));
        QStringList headers;
        for (int c = 0; c < 26; ++c) { headers << QString(QChar('A' + c)); }
        m_grid->setHorizontalHeaderLabels(headers);
        layout->addWidget(m_grid, 1);
        setCentralWidget(central);

        connect(m_grid, &QTableWidget::currentCellChanged, this, [this](int r, int c, int, int) {
            if (r < 0 || c < 0) return;
            auto* it = m_grid->item(r, c);
            m_formula->setText(it ? it->data(Qt::UserRole).toString().isEmpty() ? it->text() : it->data(Qt::UserRole).toString() : QString());
        });
        connect(m_formula, &QLineEdit::editingFinished, this, [this]() { applyFormulaToCurrentCell(); });
        connect(m_grid, &QTableWidget::cellChanged, this, [this](int, int) { if (!m_loading) m_dirty = true; });

        m_autosave.setInterval(30000);
        connect(&m_autosave, &QTimer::timeout, this, [this]() { autosave(); });
        m_autosave.start();

        newDoc();
    }

protected:
    void closeEvent(QCloseEvent* e) override {
        if (!maybeSave()) { e->ignore(); return; }
        clearAutosave();
        e->accept();
    }

public:
    void openPath(const QString& path) { openDocPath(path); }

private:
    QTableWidget* m_grid = nullptr;
    QLineEdit* m_formula = nullptr;
    QString m_path;
    TowelPackage* m_pkg = nullptr;
    QTimer m_autosave;
    bool m_dirty = false;
    bool m_loading = false;

    void clearPkg() { if (m_pkg) { towel_package_free(m_pkg); m_pkg = nullptr; } }

    QString autosavePath() const {
        const QString base = m_path.isEmpty() ? QStringLiteral("untitled") : QFileInfo(m_path).completeBaseName();
        return QDir(QDir::tempPath()).filePath(QStringLiteral("toweloffice-autosave-%1.tws").arg(base));
    }
    void clearAutosave() { const QString p = autosavePath(); if (QFileInfo::exists(p)) QFile::remove(p); }

    bool maybeSave() {
        if (!m_dirty) return true;
        const auto r = QMessageBox::question(this, QStringLiteral("Unsaved changes"), QStringLiteral("Save changes before closing?"), QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (r == QMessageBox::Save) return saveDoc(false);
        return r == QMessageBox::Discard;
    }

    QString cellText(int row, int col) const {
        auto* it = m_grid->item(row, col);
        return it ? it->text() : QString();
    }

    QString resolveCellRefs(QString formula) const {
        // Replace A1-style refs with numeric/string literals from grid.
        QRegularExpression re(QStringLiteral(R"(\b([A-Z]{1,3})([1-9][0-9]*)\b)"));
        QRegularExpressionMatchIterator it = re.globalMatch(formula);
        struct Rep { int start; int len; QString val; };
        QVector<Rep> reps;
        while (it.hasNext()) {
            const auto m = it.next();
            const QString colLetters = m.captured(1);
            int col = 0;
            for (QChar ch : colLetters) col = col * 26 + (ch.unicode() - QChar('A').unicode() + 1);
            col -= 1;
            const int row = m.captured(2).toInt() - 1;
            if (row < 0 || row >= m_grid->rowCount() || col < 0 || col >= m_grid->columnCount()) continue;
            QString v = cellText(row, col);
            bool ok = false; v.toDouble(&ok);
            QString lit = ok ? v : QStringLiteral("\"%1\"").arg(QString(v).replace("\"", "\"\""));
            reps.push_back({static_cast<int>(m.capturedStart()), static_cast<int>(m.capturedLength()), lit});
        }
        for (int i = static_cast<int>(reps.size()) - 1; i >= 0; --i) formula.replace(reps[i].start, reps[i].len, reps[i].val);
        return formula;
    }

    void applyFormulaToCurrentCell() {
        const int r = m_grid->currentRow();
        const int c = m_grid->currentColumn();
        if (r < 0 || c < 0) return;
        const QString input = m_formula->text();
        auto* it = m_grid->item(r, c);
        if (!it) { it = new QTableWidgetItem(); m_grid->setItem(r, c, it); }
        it->setData(Qt::UserRole, input); // store formula/source
        if (input.startsWith('=')) {
            const QString resolved = resolveCellRefs(input);
            char* json = towel_formula_eval_json(resolved.toUtf8().constData());
            if (json) {
                const QJsonObject obj = QJsonDocument::fromJson(QByteArray(json)).object();
                towel_string_free(json);
                const QString kind = obj.value("kind").toString();
                QString display;
                if (kind == "number") display = QString::number(obj.value("value").toDouble());
                else if (kind == "text") display = obj.value("value").toString();
                else if (kind == "bool") display = obj.value("value").toBool() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
                else display = QStringLiteral("#ERR");
                m_loading = true; it->setText(display); m_loading = false;
                statusBar()->showMessage(QStringLiteral("Evaluated formula."), 2000);
            } else {
                m_loading = true; it->setText(QStringLiteral("#ERR")); m_loading = false;
                statusBar()->showMessage(QStringLiteral("Formula error: %1").arg(lastErr()), 4000);
            }
        } else {
            m_loading = true; it->setText(input); m_loading = false;
        }
        m_dirty = true;
    }

    QJsonDocument buildContentJson() const {
        QJsonArray cells;
        for (int r = 0; r < m_grid->rowCount(); ++r) {
            for (int c = 0; c < m_grid->columnCount(); ++c) {
                auto* it = m_grid->item(r, c);
                if (!it) continue;
                const QString src = it->data(Qt::UserRole).toString();
                const QString text = it->text();
                if (text.isEmpty() && src.isEmpty()) continue;
                QJsonObject cell; cell["row"] = r; cell["col"] = c;
                QJsonObject v;
                bool isNumber = false;
                if (src.isEmpty()) {
                    const double num = text.toDouble(&isNumber);
                    if (isNumber) { v["kind"] = "number"; v["value"] = num; }
                } else {
                    // Formula cells keep their cached numeric result when it is one.
                    const double num = text.toDouble(&isNumber);
                    if (isNumber) { v["kind"] = "number"; v["value"] = num; }
                }
                if (!isNumber) { v["kind"] = "text"; v["value"] = text; }
                cell["value"] = v;
                cell["formula"] = src.isEmpty() ? QJsonValue() : QJsonValue(src);
                cell["format"] = QJsonValue();
                cells.append(cell);
            }
        }
        QJsonObject sheet; sheet["name"] = "Sheet1"; sheet["columns"] = m_grid->columnCount(); sheet["rows"] = m_grid->rowCount(); sheet["cells"] = cells;
        QJsonArray sheets; sheets.append(sheet);
        QJsonObject root; root["version"] = 1; root["type"] = "spreadsheet"; root["sheets"] = sheets;
        return QJsonDocument(root);
    }

    bool writePackageToPath(const QString& path) {
        if (!m_pkg) newDoc();
        const QByteArray json = buildContentJson().toJson(QJsonDocument::Compact);
        if (towel_package_set_content_json(m_pkg, json.constData()) != TOWEL_OK) return false;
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
        if (towel_package_new("spreadsheet", &m_pkg) != TOWEL_OK) { QMessageBox::critical(this, QStringLiteral("Error"), lastErr()); return; }
        m_path.clear();
        m_loading = true; m_grid->clearContents(); m_loading = false;
        m_dirty = false;
        setWindowTitle(QStringLiteral("Spreadsheet - TowelOffice (new)"));
        statusBar()->showMessage(QStringLiteral("New spreadsheet"));
    }

    void openDoc() {
        if (!maybeSave()) return;
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Open spreadsheet"), QString(), QStringLiteral("TowelOffice Spreadsheet (*.tws);;All files (*.*)"));
        if (path.isEmpty()) return;
        openDocPath(path);
    }

    void openDocPath(const QString& path) {
        TowelPackage* pkg = nullptr;
        if (towel_package_open(path.toUtf8().constData(), &pkg) != TOWEL_OK) { QMessageBox::critical(this, QStringLiteral("Open failed"), lastErr()); return; }
        char* json = towel_package_get_content_json(pkg);
        m_loading = true;
        m_grid->clearContents();
        if (json) {
            const QJsonDocument doc = QJsonDocument::fromJson(QByteArray(json));
            towel_string_free(json);
            const QJsonArray sheets = doc.object().value("sheets").toArray();
            if (!sheets.isEmpty()) {
                const QJsonArray cells = sheets[0].toObject().value("cells").toArray();
                for (const auto& cv : cells) {
                    const QJsonObject cell = cv.toObject();
                    const int r = cell.value("row").toInt();
                    const int c = cell.value("col").toInt();
                    const QJsonObject v = cell.value("value").toObject();
                    const QString kind = v.value("kind").toString();
                    QString text;
                    if (kind == "text") text = v.value("value").toString();
                    else if (kind == "number") text = QString::number(v.value("value").toDouble());
                    else if (kind == "bool") text = v.value("value").toBool() ? "TRUE" : "FALSE";
                    if (r >= 0 && r < m_grid->rowCount() && c >= 0 && c < m_grid->columnCount()) {
                        auto* it = new QTableWidgetItem(text);
                        if (cell.contains("formula") && cell.value("formula").isString()) it->setData(Qt::UserRole, cell.value("formula").toString());
                        m_grid->setItem(r, c, it);
                    }
                }
            }
        }
        m_loading = false;
        clearPkg(); m_pkg = pkg; m_path = path;
        m_dirty = false;
        setWindowTitle(QStringLiteral("Spreadsheet - TowelOffice (%1)").arg(path));
        statusBar()->showMessage(QStringLiteral("Opened %1").arg(path));
        { QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice")); QStringList rf = s.value("recentFiles").toStringList(); rf.removeAll(path); rf.prepend(path); while (rf.size()>15) rf.removeLast(); s.setValue("recentFiles", rf); }
    }

    void loadSheetsJson(const QJsonDocument& doc) {
        m_loading = true;
        m_grid->clearContents();
        const QJsonArray sheets = doc.object().value("sheets").toArray();
        if (!sheets.isEmpty()) {
            const QJsonArray cells = sheets[0].toObject().value("cells").toArray();
            for (const auto& cv : cells) {
                const QJsonObject cell = cv.toObject();
                const int r = cell.value("row").toInt();
                const int c = cell.value("col").toInt();
                const QJsonObject v = cell.value("value").toObject();
                const QString kind = v.value("kind").toString();
                QString text;
                if (kind == "text") text = v.value("value").toString();
                else if (kind == "number") text = QString::number(v.value("value").toDouble());
                else if (kind == "bool") text = v.value("value").toBool() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
                if (r >= 0 && r < m_grid->rowCount() && c >= 0 && c < m_grid->columnCount()) {
                    auto* it = new QTableWidgetItem(text);
                    if (cell.contains("formula") && cell.value("formula").isString()) it->setData(Qt::UserRole, cell.value("formula").toString());
                    m_grid->setItem(r, c, it);
                }
            }
        }
        m_loading = false;
    }

    void importXlsx() {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Import XLSX"), QString(), QStringLiteral("Excel workbook (*.xlsx);;All files (*.*)"));
        if (path.isEmpty()) return;
        char* json = towel_spreadsheet_import_xlsx_json(path.toUtf8().constData());
        if (!json) { QMessageBox::critical(this, QStringLiteral("Import failed"), lastErr()); return; }
        loadSheetsJson(QJsonDocument::fromJson(QByteArray(json)));
        towel_string_free(json);
        m_dirty = true;
        setWindowTitle(QStringLiteral("Spreadsheet - TowelOffice (imported %1)").arg(QFileInfo(path).fileName()));
        statusBar()->showMessage(QStringLiteral("Imported XLSX: %1").arg(path));
    }

    void importOds() {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Import ODS"), QString(), QStringLiteral("OpenDocument Spreadsheet (*.ods);;All files (*.*)"));
        if (path.isEmpty()) return;
        char* json = towel_spreadsheet_import_ods_json(path.toUtf8().constData());
        if (!json) { QMessageBox::critical(this, QStringLiteral("Import failed"), lastErr()); return; }
        loadSheetsJson(QJsonDocument::fromJson(QByteArray(json)));
        towel_string_free(json);
        m_dirty = true;
        setWindowTitle(QStringLiteral("Spreadsheet - TowelOffice (imported %1)").arg(QFileInfo(path).fileName()));
        statusBar()->showMessage(QStringLiteral("Imported ODS: %1").arg(path));
    }

    bool saveDoc(bool saveAs) {
        if (!m_pkg) newDoc();
        QString path = m_path;
        if (saveAs || path.isEmpty()) {
            path = QFileDialog::getSaveFileName(this, QStringLiteral("Save spreadsheet"), path.isEmpty() ? QStringLiteral("spreadsheet.tws") : path, QStringLiteral("TowelOffice Spreadsheet (*.tws)"));
            if (path.isEmpty()) return false;
        }
        if (!writePackageToPath(path)) { QMessageBox::critical(this, QStringLiteral("Save failed"), lastErr()); return false; }
        m_path = path;
        m_dirty = false;
        clearAutosave();
        setWindowTitle(QStringLiteral("Spreadsheet - TowelOffice (%1)").arg(path));
        statusBar()->showMessage(QStringLiteral("Saved %1").arg(path));
        { QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice")); QStringList rf = s.value("recentFiles").toStringList(); rf.removeAll(path); rf.prepend(path); while (rf.size()>15) rf.removeLast(); s.setValue("recentFiles", rf); }
        return true;
    }

    void importCsv() {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Import CSV"), QString(), QStringLiteral("CSV (*.csv);;All files (*.*)"));
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) { QMessageBox::warning(this, QStringLiteral("Import failed"), f.errorString()); return; }
        m_loading = true;
        m_grid->clearContents();
        QTextStream in(&f);
        int r = 0;
        while (!in.atEnd() && r < m_grid->rowCount()) {
            const QString line = in.readLine();
            // simple CSV split (no full RFC quoting) - foundation
            const QStringList cols = line.split(',');
            for (int c = 0; c < cols.size() && c < m_grid->columnCount(); ++c) {
                m_grid->setItem(r, c, new QTableWidgetItem(cols[c].trimmed()));
            }
            r++;
        }
        m_loading = false;
        m_dirty = true;
        statusBar()->showMessage(QStringLiteral("Imported CSV: %1").arg(path));
    }

    void exportCsv() {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export CSV"), QStringLiteral("sheet.csv"), QStringLiteral("CSV (*.csv)"));
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) { QMessageBox::warning(this, QStringLiteral("Export failed"), f.errorString()); return; }
        QTextStream out(&f);
        int lastRow = -1;
        for (int r = 0; r < m_grid->rowCount(); ++r)
            for (int c = 0; c < m_grid->columnCount(); ++c)
                if (m_grid->item(r,c) && !m_grid->item(r,c)->text().isEmpty()) lastRow = std::max(lastRow, r);
        for (int r = 0; r <= lastRow; ++r) {
            QStringList cols;
            int lastCol = -1;
            for (int c = 0; c < m_grid->columnCount(); ++c) if (m_grid->item(r,c) && !m_grid->item(r,c)->text().isEmpty()) lastCol = std::max(lastCol, c);
            for (int c = 0; c <= lastCol; ++c) {
                QString v = m_grid->item(r,c) ? m_grid->item(r,c)->text() : QString();
                if (v.contains(',') || v.contains('"') || v.contains('\n')) v = QStringLiteral("\"%1\"").arg(QString(v).replace("\"", "\"\""));
                cols << v;
            }
            out << cols.join(',') << "\n";
        }
        statusBar()->showMessage(QStringLiteral("Exported CSV: %1").arg(path));
    }

    void exportXlsx() {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export XLSX"), QStringLiteral("spreadsheet.xlsx"), QStringLiteral("Excel workbook (*.xlsx)"));
        if (path.isEmpty()) return;
        const QByteArray model = buildContentJson().toJson(QJsonDocument::Compact);
        if (towel_spreadsheet_export_xlsx(path.toUtf8().constData(), model.constData()) != TOWEL_OK) {
            QMessageBox::critical(this, QStringLiteral("Export failed"), lastErr());
            return;
        }
        statusBar()->showMessage(QStringLiteral("Exported XLSX: %1").arg(path));
    }

    void exportOds() {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export ODS"), QStringLiteral("spreadsheet.ods"), QStringLiteral("OpenDocument Spreadsheet (*.ods)"));
        if (path.isEmpty()) return;
        const QByteArray model = buildContentJson().toJson(QJsonDocument::Compact);
        if (towel_spreadsheet_export_ods(path.toUtf8().constData(), model.constData()) != TOWEL_OK) {
            QMessageBox::critical(this, QStringLiteral("Export failed"), lastErr());
            return;
        }
        statusBar()->showMessage(QStringLiteral("Exported ODS: %1").arg(path));
    }

    void exportPdf() {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export PDF"), QStringLiteral("spreadsheet.pdf"), QStringLiteral("PDF (*.pdf)"));
        if (path.isEmpty()) return;
        QString text;
        for (int r = 0; r < m_grid->rowCount(); ++r) {
            QStringList cols;
            bool any = false;
            for (int c = 0; c < m_grid->columnCount(); ++c) {
                auto* it = m_grid->item(r, c);
                const QString v = it ? it->text() : QString();
                if (!v.isEmpty()) any = true;
                cols << v;
            }
            if (any) text += cols.join('\t') + "\n";
        }
        const QString title = m_path.isEmpty() ? QStringLiteral("Spreadsheet") : QFileInfo(m_path).completeBaseName();
        const int rc = towel_pdf_write_simple(path.toUtf8().constData(), title.toUtf8().constData(), text.toUtf8().constData());
        if (rc != TOWEL_OK) { QMessageBox::critical(this, QStringLiteral("Export failed"), lastErr()); return; }
        statusBar()->showMessage(QStringLiteral("Exported PDF: %1").arg(path));
    }

    void printDoc() {
        QPrinter printer(QPrinter::HighResolution);
        QPrintDialog dlg(&printer, this);
        if (dlg.exec() != QDialog::Accepted) return;
        // Simple print via text rendering
        QTextDocument doc;
        QString html = "<html><body><table border='1' cellspacing='0' cellpadding='2'>";
        for (int r = 0; r < m_grid->rowCount(); ++r) {
            bool any = false;
            for (int c = 0; c < m_grid->columnCount(); ++c) if (m_grid->item(r,c) && !m_grid->item(r,c)->text().isEmpty()) any = true;
            if (!any) continue;
            html += "<tr>";
            for (int c = 0; c < m_grid->columnCount(); ++c) {
                QString v = m_grid->item(r,c) ? m_grid->item(r,c)->text().toHtmlEscaped() : QString();
                html += "<td>" + v + "</td>";
            }
            html += "</tr>";
        }
        html += "</table></body></html>";
        doc.setHtml(html);
        doc.print(&printer);
        statusBar()->showMessage(QStringLiteral("Print job sent."));
    }

public:
    ~SpreadsheetWindow() override { clearPkg(); }
};
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("TowelOffice Spreadsheet"));
    QApplication::setOrganizationName(QStringLiteral("TowelOffice"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    SpreadsheetWindow w;
    if (app.arguments().size() > 1) w.openPath(app.arguments().at(1));
    w.show();
    return app.exec();
}





