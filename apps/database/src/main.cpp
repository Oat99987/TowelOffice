#include "towelcommon/app_window.h"
#include "towelcommon/ffi.h"
#include "towelcommon/ribbon.h"
#include "toweloffice.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QTextStream>

#include <memory>

namespace {

static QString lastErr() {
    char* msg = towel_last_error_message();
    QString s = msg ? QString::fromUtf8(msg) : QStringLiteral("Unknown error");
    if (msg) towel_string_free(msg);
    return s;
}

class DatabaseWindow : public towel::ui::AppWindow {
public:
    DatabaseWindow() : towel::ui::AppWindow(QStringLiteral("Database")) {
        buildUi();
        newDatabase();
    }

protected:
    void closeEvent(QCloseEvent* e) override {
        if (m_dirty && !m_path.isEmpty()) {
            // For on-disk SQLite the DB is already persisted by SQL execution; just clear temp marker.
            m_dirty = false;
        }
        e->accept();
    }

public:
    void openPath(const QString& path) { openDatabasePath(path); }

private:
    towel::ui::StorageHandle m_db;
    QString m_path;
    QTableWidget* m_table = nullptr;
    QPlainTextEdit* m_sql = nullptr;
    QTableWidget* m_results = nullptr;
    QLabel* m_status = nullptr;
    bool m_dirty = false;

    void buildUi() {
        auto* ribbon = new towel::ui::Ribbon(this);
        auto* home = ribbon->addPage(QStringLiteral("Home"));
        auto* fileGroup = home->addGroup(QStringLiteral("File"));
        auto* actNew = fileGroup->addAction(QStringLiteral("New"));
        auto* actOpen = fileGroup->addAction(QStringLiteral("Open"));
        auto* actSave = fileGroup->addAction(QStringLiteral("Save"));
        auto* actSaveAs = fileGroup->addAction(QStringLiteral("Save As"));
        connect(actNew, &QAction::triggered, this, [this]() { newDatabase(); });
        connect(actOpen, &QAction::triggered, this, [this]() { openDatabase(); });
        connect(actSave, &QAction::triggered, this, [this]() { saveDatabase(); });
        connect(actSaveAs, &QAction::triggered, this, [this]() { saveDatabaseAs(); });

        auto* data = ribbon->addPage(QStringLiteral("Data"));
        auto* queryGroup = data->addGroup(QStringLiteral("Query"));
        auto* actRun = queryGroup->addAction(QStringLiteral("Run SQL"));
        auto* actSchema = queryGroup->addAction(QStringLiteral("Refresh Schema"));
        connect(actRun, &QAction::triggered, this, [this]() { runSql(); });
        connect(actSchema, &QAction::triggered, this, [this]() { refreshSchema(); });

        auto* csvGroup = data->addGroup(QStringLiteral("CSV"));
        auto* actExportCsv = csvGroup->addAction(QStringLiteral("Export CSV"));
        auto* actImportCsv = csvGroup->addAction(QStringLiteral("Import CSV"));
        connect(actExportCsv, &QAction::triggered, this, [this]() { exportCsv(); });
        connect(actImportCsv, &QAction::triggered, this, [this]() { importCsv(); });

        setMenuWidget(ribbon);

        auto* central = new QWidget(this);
        auto* root = new QVBoxLayout(central);
        root->setContentsMargins(12, 12, 12, 12);
        root->setSpacing(8);

        auto* splitter = new QSplitter(Qt::Horizontal, central);

        auto* left = new QWidget(splitter);
        auto* leftL = new QVBoxLayout(left);
        leftL->setContentsMargins(0,0,0,0);
        auto* schemaLabel = new QLabel(QStringLiteral("Schema (tables)"), left);
        schemaLabel->setObjectName("muted");
        m_table = new QTableWidget(left);
        m_table->setColumnCount(2);
        m_table->setHorizontalHeaderLabels({QStringLiteral("Table"), QStringLiteral("Columns")});
        m_table->horizontalHeader()->setStretchLastSection(true);
        m_table->verticalHeader()->setVisible(false);
        m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        leftL->addWidget(schemaLabel);
        leftL->addWidget(m_table, 1);

        auto* right = new QWidget(splitter);
        auto* rightL = new QVBoxLayout(right);
        rightL->setContentsMargins(0,0,0,0);
        auto* sqlLabel = new QLabel(QStringLiteral("SQL (deterministic, offline). Schema completion comes from the live schema."), right);
        sqlLabel->setObjectName("muted");
        m_sql = new QPlainTextEdit(right);
        m_sql->setPlaceholderText(QStringLiteral("SELECT * FROM ..."));
        m_sql->setPlainText(QStringLiteral("CREATE TABLE IF NOT EXISTS notes (id INTEGER PRIMARY KEY, title TEXT NOT NULL, body TEXT);\n"
                                           "INSERT INTO notes(title, body) VALUES ('Welcome', 'This is TowelOffice Database.');\n"
                                           "SELECT * FROM notes;"));
        auto* runRow = new QHBoxLayout();
        auto* runBtn = new QPushButton(QStringLiteral("Run SQL"), right);
        runBtn->setObjectName("primary");
        connect(runBtn, &QPushButton::clicked, this, [this]() { runSql(); });
        runRow->addStretch(1);
        runRow->addWidget(runBtn);

        auto* resLabel = new QLabel(QStringLiteral("Results"), right);
        resLabel->setObjectName("muted");
        m_results = new QTableWidget(right);
        m_results->horizontalHeader()->setStretchLastSection(true);
        m_results->verticalHeader()->setVisible(false);
        m_results->setEditTriggers(QAbstractItemView::NoEditTriggers);

        rightL->addWidget(sqlLabel);
        rightL->addWidget(m_sql, 1);
        rightL->addLayout(runRow);
        rightL->addWidget(resLabel);
        rightL->addWidget(m_results, 2);

        splitter->addWidget(left);
        splitter->addWidget(right);
        splitter->setSizes({300, 800});

        m_status = new QLabel(QStringLiteral("Ready."), central);
        m_status->setObjectName("muted");
        root->addWidget(splitter, 1);
        root->addWidget(m_status);
        setCentralWidget(central);
    }

    void newDatabase() {
        try {
            m_db = towel::ui::openSqliteMemory();
            m_path.clear();
            m_dirty = false;
            setWindowTitle(QStringLiteral("Database - TowelOffice (new, in-memory)"));
            m_status->setText(QStringLiteral("New in-memory SQLite database. Use Save As to persist to a .db file."));
            refreshSchema();
        } catch (const std::exception& e) {
            QMessageBox::critical(this, QStringLiteral("Error"), QString::fromUtf8(e.what()));
        }
    }

    void openDatabase() {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Open database"), QString(), QStringLiteral("SQLite/Database (*.db *.sqlite *.twdb);;All files (*.*)"));
        if (path.isEmpty()) return;
        openDatabasePath(path);
    }

    void openDatabasePath(const QString& path) {
        try {
            TowelStorage* db = nullptr;
            towel::ui::throwIfError(towel_storage_open_sqlite(path.toUtf8().constData(), &db));
            m_db = towel::ui::StorageHandle(db);
            m_path = path;
            m_dirty = false;
            setWindowTitle(QStringLiteral("Database - TowelOffice (%1)").arg(path));
            m_status->setText(QStringLiteral("Opened %1").arg(path));
            { QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice")); QStringList rf = s.value("recentFiles").toStringList(); rf.removeAll(path); rf.prepend(path); while (rf.size()>15) rf.removeLast(); s.setValue("recentFiles", rf); }
            refreshSchema();
        } catch (const std::exception& e) {
            QMessageBox::critical(this, QStringLiteral("Open failed"), QString::fromUtf8(e.what()));
        }
    }

    void saveDatabase() {
        if (m_path.isEmpty()) { saveDatabaseAs(); return; }
        // On-disk SQLite persists writes automatically; checkpoint best-effort.
        towel_storage_execute(m_db.get(), "PRAGMA wal_checkpoint(FULL);");
        m_dirty = false;
        m_status->setText(QStringLiteral("Saved %1").arg(m_path));
        QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice"));
        QStringList rf = s.value("recentFiles").toStringList(); rf.removeAll(m_path); rf.prepend(m_path); while (rf.size()>15) rf.removeLast(); s.setValue("recentFiles", rf);
    }

    void saveDatabaseAs() {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save database as"), m_path.isEmpty() ? QStringLiteral("database.db") : m_path, QStringLiteral("SQLite database (*.db);;All files (*.*)"));
        if (path.isEmpty()) return;
        QString escaped = path;
        escaped.replace("'", "''");
        const std::string sql = "VACUUM INTO '" + escaped.toStdString() + "';";
        const int rc = towel_storage_execute(m_db.get(), sql.c_str());
        if (rc == TOWEL_OK) {
            m_path = path;
            m_dirty = false;
            setWindowTitle(QStringLiteral("Database - TowelOffice (%1)").arg(path));
            m_status->setText(QStringLiteral("Saved to %1").arg(path));
            QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice"));
            QStringList rf = s.value("recentFiles").toStringList(); rf.removeAll(path); rf.prepend(path); while (rf.size()>15) rf.removeLast(); s.setValue("recentFiles", rf);
            return;
        }
        char* msg = towel_last_error_message();
        QString err = msg ? QString::fromUtf8(msg) : QStringLiteral("unknown error");
        if (msg) towel_string_free(msg);
        QMessageBox::information(this, QStringLiteral("Save As"),
            QStringLiteral("Direct save is available when using VACUUM INTO (SQLite). Error: %1\n\nFor in-memory work, you can copy results or use an on-disk database opened via Open.").arg(err));
    }

    void exportCsv() {
        if (!m_db) return;
        QString table;
        if (m_table->currentRow() >= 0 && m_table->item(m_table->currentRow(), 0)) table = m_table->item(m_table->currentRow(), 0)->text();
        if (table.isEmpty()) { QMessageBox::information(this, QStringLiteral("Export CSV"), QStringLiteral("Select a table in the schema panel first.")); return; }
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export CSV"), table + ".csv", QStringLiteral("CSV (*.csv)"));
        if (path.isEmpty()) return;
        QString safeTable = table; safeTable.replace("\"", "\"\"");
        char* json = towel_storage_query_json(m_db.get(), ("SELECT * FROM \"" + safeTable + "\"").toUtf8().constData());
        if (!json) { QMessageBox::warning(this, QStringLiteral("Export failed"), lastErr()); return; }
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray(json));
        towel_string_free(json);
        const QJsonObject obj = doc.object();
        const QJsonArray cols = obj.value("columns").toArray();
        const QJsonArray rows = obj.value("rows").toArray();
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) { QMessageBox::warning(this, QStringLiteral("Export failed"), f.errorString()); return; }
        QTextStream out(&f);
        QStringList hdr; for (const auto& c : cols) hdr << c.toString();
        out << hdr.join(',') << "\n";
        for (const auto& rv : rows) {
            const QJsonArray row = rv.toArray();
            QStringList vals;
            for (const auto& v : row) {
                const QJsonObject o = v.toObject();
                const QString kind = o.value("kind").toString();
                QString text;
                if (kind == "text") text = o.value("value").toString();
                else if (kind == "integer") text = QString::number(static_cast<qint64>(o.value("value").toDouble()));
                else if (kind == "real") text = QString::number(o.value("value").toDouble());
                else if (kind == "null") text = "";
                else text = o.value("value").toVariant().toString();
                if (text.contains(',') || text.contains('"') || text.contains('\n')) text = "\"" + QString(text).replace("\"", "\"\"") + "\"";
                vals << text;
            }
            out << vals.join(',') << "\n";
        }
        m_status->setText(QStringLiteral("Exported CSV: %1").arg(path));
    }

    void importCsv() {
        if (!m_db) return;
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Import CSV"), QString(), QStringLiteral("CSV (*.csv);;All files (*.*)"));
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) { QMessageBox::warning(this, QStringLiteral("Import failed"), f.errorString()); return; }
        QTextStream in(&f);
        if (in.atEnd()) return;
        const QString headerLine = in.readLine();
        QStringList cols = headerLine.split(',');
        for (QString& c : cols) c = c.trimmed().replace("\"", "");
        QString table = QFileInfo(path).completeBaseName();
        table.replace(QRegularExpression("[^A-Za-z0-9_]+"), "_");
        if (table.isEmpty()) table = "imported";
        QString create = "CREATE TABLE IF NOT EXISTS \"" + table + "\" (";
        for (int i = 0; i < cols.size(); ++i) { if (i) create += ", "; QString col = cols[i]; col.replace("\"","\"\""); create += "\"" + col + "\" TEXT"; }
        create += ");";
        if (towel_storage_execute(m_db.get(), create.toUtf8().constData()) != TOWEL_OK) { QMessageBox::warning(this, QStringLiteral("Import failed"), lastErr()); return; }
        int count = 0;
        while (!in.atEnd()) {
            const QString line = in.readLine();
            if (line.trimmed().isEmpty()) continue;
            const QStringList vals = line.split(','); // simple foundation parser
            QString sql = "INSERT INTO \"" + table + "\" VALUES (";
            for (int i = 0; i < cols.size(); ++i) {
                if (i) sql += ", ";
                QString v = i < vals.size() ? vals[i].trimmed() : QString();
                v.replace("'", "''");
                sql += "'" + v + "'";
            }
            sql += ");";
            if (towel_storage_execute(m_db.get(), sql.toUtf8().constData()) == TOWEL_OK) count++;
        }
        refreshSchema();
        m_status->setText(QStringLiteral("Imported %1 row(s) into %2").arg(count).arg(table));
    }

    void refreshSchema() {
        if (!m_db) return;
        char* json = towel_storage_schema_json(m_db.get());
        if (!json) {
            char* msg = towel_last_error_message();
            QString err = msg ? QString::fromUtf8(msg) : QStringLiteral("unknown error");
            if (msg) towel_string_free(msg);
            m_status->setText(QStringLiteral("Schema error: %1").arg(err));
            return;
        }
        const QByteArray bytes(json);
        towel_string_free(json);
        const QJsonDocument doc = QJsonDocument::fromJson(bytes);
        const QJsonArray tables = doc.array();
        m_table->setRowCount(static_cast<int>(tables.size()));
        for (int i = 0; i < tables.size(); ++i) {
            const QJsonObject t = tables[i].toObject();
            m_table->setItem(i, 0, new QTableWidgetItem(t.value("name").toString()));
            const QJsonArray cols = t.value("columns").toArray();
            QStringList names;
            for (const auto& c : cols) names << c.toObject().value("name").toString();
            m_table->setItem(i, 1, new QTableWidgetItem(names.join(", ")));
        }
        m_status->setText(QStringLiteral("Schema: %1 table(s).").arg(tables.size()));
    }

    void runSql() {
        if (!m_db) return;
        const QString sql = m_sql->toPlainText().trimmed();
        if (sql.isEmpty()) return;
        const QStringList statements = sql.split(';', Qt::SkipEmptyParts);
        QString lastError;
        int okCount = 0;
        for (QString stmt : statements) {
            stmt = stmt.trimmed();
            if (stmt.isEmpty()) continue;
            char* json = towel_storage_query_json(m_db.get(), stmt.toUtf8().constData());
            if (json) {
                showResultJson(QByteArray(json));
                towel_string_free(json);
                okCount++;
                continue;
            }
            char* msg = towel_last_error_message();
            QString err = msg ? QString::fromUtf8(msg) : QString();
            if (msg) towel_string_free(msg);

            const int rc = towel_storage_execute(m_db.get(), stmt.toUtf8().constData());
            if (rc == TOWEL_OK) { okCount++; m_dirty = true; continue; }
            char* msg2 = towel_last_error_message();
            QString err2 = msg2 ? QString::fromUtf8(msg2) : err;
            if (msg2) towel_string_free(msg2);
            lastError = err2;
            break;
        }
        refreshSchema();
        if (!lastError.isEmpty()) {
            m_status->setText(QStringLiteral("Error: %1").arg(lastError));
            QMessageBox::warning(this, QStringLiteral("SQL error"), lastError);
        } else {
            m_status->setText(QStringLiteral("Executed %1 statement(s).").arg(okCount));
        }
    }

    void showResultJson(const QByteArray& bytes) {
        const QJsonDocument doc = QJsonDocument::fromJson(bytes);
        const QJsonObject obj = doc.object();
        const QJsonArray cols = obj.value("columns").toArray();
        const QJsonArray rows = obj.value("rows").toArray();
        m_results->clear();
        m_results->setColumnCount(static_cast<int>(cols.size()));
        QStringList headers;
        for (const auto& c : cols) headers << c.toString();
        m_results->setHorizontalHeaderLabels(headers);
        m_results->setRowCount(static_cast<int>(rows.size()));
        for (int r = 0; r < rows.size(); ++r) {
            const QJsonArray row = rows[r].toArray();
            for (int c = 0; c < row.size(); ++c) {
                const QJsonObject v = row[c].toObject();
                const QString kind = v.value("kind").toString();
                QString text;
                if (kind == "null") text = QString();
                else if (kind == "integer") text = QString::number(static_cast<qint64>(v.value("value").toDouble()));
                else if (kind == "real") text = QString::number(v.value("value").toDouble());
                else if (kind == "text") text = v.value("value").toString();
                else if (kind == "blob") text = QStringLiteral("<blob>");
                else text = v.value("value").toVariant().toString();
                m_results->setItem(r, c, new QTableWidgetItem(text));
            }
        }
    }
};

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("TowelOffice Database"));
    QApplication::setOrganizationName(QStringLiteral("TowelOffice"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    DatabaseWindow window;
    if (app.arguments().size() > 1) window.openPath(app.arguments().at(1));
    window.show();
    return app.exec();
}





