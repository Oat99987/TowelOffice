#include "towelcommon/app_window.h"
#include "towelcommon/ribbon.h"
#include "toweloffice.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontComboBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPrinter>
#include <QPrintDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QStatusBar>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFragment>
#include <QTextList>
#include <QTextTable>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>

namespace {
static QString lastErr() {
    char* msg = towel_last_error_message();
    QString s = msg ? QString::fromUtf8(msg) : QStringLiteral("Unknown error");
    if (msg) towel_string_free(msg);
    return s;
}

class WriterWindow : public towel::ui::AppWindow {
public:
    WriterWindow() : towel::ui::AppWindow(QStringLiteral("Writer")) {
        buildToolbar();

        m_edit = new QTextEdit(this);
        m_edit->setAcceptRichText(true);
        m_edit->setPlaceholderText(QStringLiteral("Start writing..."));
        m_edit->setAccessibleName(QStringLiteral("Writer document editor"));
        setCentralWidget(m_edit);

        m_autosave.setInterval(30000);
        connect(&m_autosave, &QTimer::timeout, this, [this]() { autosave(); });
        connect(m_edit, &QTextEdit::textChanged, this, [this]() {
            m_dirty = true;
            updateCounts();
        });
        connect(m_edit, &QTextEdit::cursorPositionChanged, this, [this]() { syncFormatButtons(); });
        m_autosave.start();

        updateCounts();
        newDoc();
    }

    void openPath(const QString& path) { openDocPath(path); }

protected:
    void closeEvent(QCloseEvent* e) override {
        if (!maybeSave()) { e->ignore(); return; }
        clearAutosave();
        e->accept();
    }

private:
    QTextEdit* m_edit = nullptr;
    QString m_path;
    TowelPackage* m_pkg = nullptr;
    QTimer m_autosave;
    bool m_dirty = false;
    bool m_loading = false;
    TowelSpell* m_spell = nullptr;

    QAction* m_bold = nullptr;
    QAction* m_italic = nullptr;
    QAction* m_underline = nullptr;
    QAction* m_alignLeft = nullptr;
    QAction* m_alignCenter = nullptr;
    QAction* m_alignRight = nullptr;
    QAction* m_bullets = nullptr;
    QComboBox* m_size = nullptr;

    // ---------------------------------------------------------------- toolbar
    void buildToolbar() {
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

        auto* fontGroup = home->addGroup(QStringLiteral("Font"));
        m_bold = fontGroup->addAction(QStringLiteral("B"));
        m_bold->setCheckable(true);
        m_bold->setToolTip(QStringLiteral("Bold (Ctrl+B)"));
        m_italic = fontGroup->addAction(QStringLiteral("I"));
        m_italic->setCheckable(true);
        m_italic->setToolTip(QStringLiteral("Italic (Ctrl+I)"));
        m_underline = fontGroup->addAction(QStringLiteral("U"));
        m_underline->setCheckable(true);
        m_underline->setToolTip(QStringLiteral("Underline (Ctrl+U)"));
        connect(m_bold, &QAction::triggered, this, [this](bool on) { setBold(on); });
        connect(m_italic, &QAction::triggered, this, [this](bool on) { setItalic(on); });
        connect(m_underline, &QAction::triggered, this, [this](bool on) { setUnderline(on); });

        m_size = new QComboBox(fontGroup);
        for (int s : {8, 9, 10, 11, 12, 14, 16, 18, 22, 26, 32, 48}) m_size->addItem(QString::number(s), s);
        m_size->setCurrentText(QStringLiteral("11"));
        m_size->setToolTip(QStringLiteral("Font size"));
        m_size->setMinimumWidth(64);
        fontGroup->addWidget(m_size);
        connect(m_size, &QComboBox::textActivated, this, [this](const QString& text) {
            bool ok = false; const int pt = text.toInt(&ok);
            if (ok && m_edit) { QTextCharFormat fmt; fmt.setFontPointSize(pt); mergeFormat(fmt); }
        });

        auto* paragraphGroup = home->addGroup(QStringLiteral("Paragraph"));
        m_alignLeft = paragraphGroup->addAction(QStringLiteral("Left"));
        m_alignCenter = paragraphGroup->addAction(QStringLiteral("Center"));
        m_alignRight = paragraphGroup->addAction(QStringLiteral("Right"));
        m_alignLeft->setCheckable(true);
        m_alignCenter->setCheckable(true);
        m_alignRight->setCheckable(true);
        m_bullets = paragraphGroup->addAction(QStringLiteral("Bullets"));
        m_bullets->setCheckable(true);
        connect(m_alignLeft, &QAction::triggered, this, [this]() { align(Qt::AlignLeft); });
        connect(m_alignCenter, &QAction::triggered, this, [this]() { align(Qt::AlignHCenter); });
        connect(m_alignRight, &QAction::triggered, this, [this]() { align(Qt::AlignRight); });
        connect(m_bullets, &QAction::triggered, this, [this](bool on) { toggleBullets(on); });

        auto* editingGroup = home->addGroup(QStringLiteral("Editing"));
        auto* aFind = editingGroup->addAction(QStringLiteral("Find/Replace"));
        auto* aSpell = editingGroup->addAction(QStringLiteral("Spell Check"));
        connect(aFind, &QAction::triggered, this, [this]() { showFindReplace(); });
        connect(aSpell, &QAction::triggered, this, [this]() { spellCheck(); });

        auto* insert = ribbon->addPage(QStringLiteral("Insert"));
        auto* insertGroup = insert->addGroup(QStringLiteral("Objects"));
        auto* aTable = insertGroup->addAction(QStringLiteral("Table"));
        auto* aImage = insertGroup->addAction(QStringLiteral("Image"));
        connect(aTable, &QAction::triggered, this, [this]() { insertTable(); });
        connect(aImage, &QAction::triggered, this, [this]() { insertImage(); });

        auto* exporter = ribbon->addPage(QStringLiteral("Export"));
        auto* importGroup = exporter->addGroup(QStringLiteral("Import"));
        auto* aImportDocx = importGroup->addAction(QStringLiteral("Import DOCX"));
        auto* aImportOdt = importGroup->addAction(QStringLiteral("Import ODT"));
        connect(aImportDocx, &QAction::triggered, this, [this]() { importDocx(); });
        connect(aImportOdt, &QAction::triggered, this, [this]() { importOdt(); });

        auto* exportGroup = exporter->addGroup(QStringLiteral("Export"));
        auto* aExportDocx = exportGroup->addAction(QStringLiteral("Export DOCX"));
        auto* aExportOdt = exportGroup->addAction(QStringLiteral("Export ODT"));
        auto* aExportPdf = exportGroup->addAction(QStringLiteral("Export PDF"));
        connect(aExportDocx, &QAction::triggered, this, [this]() { exportDocx(); });
        connect(aExportOdt, &QAction::triggered, this, [this]() { exportOdt(); });
        connect(aExportPdf, &QAction::triggered, this, [this]() { exportPdf(); });

        auto* outputGroup = exporter->addGroup(QStringLiteral("Output"));
        auto* aPrint = outputGroup->addAction(QStringLiteral("Print"));
        connect(aPrint, &QAction::triggered, this, [this]() { printDoc(); });

        setMenuWidget(ribbon);
    }

    void mergeFormat(const QTextCharFormat& fmt) {
        if (!m_edit) return;
        QTextCursor c = m_edit->textCursor();
        c.mergeCharFormat(fmt);
        m_edit->mergeCurrentCharFormat(fmt);
        m_edit->setFocus();
    }

    void setBold(bool on) { QTextCharFormat f; f.setFontWeight(on ? QFont::Bold : QFont::Normal); mergeFormat(f); }
    void setItalic(bool on) { QTextCharFormat f; f.setFontItalic(on); mergeFormat(f); }
    void setUnderline(bool on) { QTextCharFormat f; f.setFontUnderline(on); mergeFormat(f); }
    void align(Qt::Alignment a) { if (m_edit) m_edit->setAlignment(a); }

    void toggleBullets(bool on) {
        if (!m_edit) return;
        QTextCursor c = m_edit->textCursor();
        if (on) c.createList(QTextListFormat::ListDisc);
        else {
            QTextBlockFormat bf = c.blockFormat();
            bf.setObjectIndex(-1);
            c.setBlockFormat(bf);
        }
        m_edit->setFocus();
    }

    void insertTable() {
        bool ok = false;
        const int rows = QInputDialog::getInt(this, QStringLiteral("Insert table"), QStringLiteral("Rows:"), 3, 1, 100, 1, &ok);
        if (!ok) return;
        const int cols = QInputDialog::getInt(this, QStringLiteral("Insert table"), QStringLiteral("Columns:"), 3, 1, 30, 1, &ok);
        if (!ok) return;
        QTextCursor c = m_edit->textCursor();
        QTextTableFormat fmt;
        fmt.setCellPadding(3);
        fmt.setCellSpacing(0);
        fmt.setBorder(1);
        c.insertTable(rows, cols, fmt);
        m_edit->setFocus();
    }

    void insertImage() {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Insert image"), QString(), QStringLiteral("Images (*.png *.jpg *.jpeg);;All files (*.*)"));
        if (path.isEmpty()) return;
        const QImage img(path);
        if (img.isNull()) { QMessageBox::warning(this, QStringLiteral("Insert image"), QStringLiteral("Could not load image.")); return; }
        QTextCursor c = m_edit->textCursor();
        m_edit->document()->addResource(QTextDocument::ImageResource, QUrl(QFileInfo(path).fileName()), img);
        QTextImageFormat f;
        f.setName(QFileInfo(path).fileName());
        if (img.width() > 600) f.setWidth(600);
        c.insertImage(f);
        m_edit->setFocus();
    }

    void syncFormatButtons() {
        if (!m_edit) return;
        const QTextCharFormat f = m_edit->currentCharFormat();
        m_bold->setChecked(f.fontWeight() >= QFont::Bold);
        m_italic->setChecked(f.fontItalic());
        m_underline->setChecked(f.fontUnderline());
        if (f.fontPointSize() > 0) m_size->setCurrentText(QString::number(static_cast<int>(f.fontPointSize())));
        const Qt::Alignment a = m_edit->alignment();
        m_alignLeft->setChecked(a & Qt::AlignLeft);
        m_alignCenter->setChecked(a & Qt::AlignHCenter);
        m_alignRight->setChecked(a & Qt::AlignRight);
        m_bullets->setChecked(m_edit->textCursor().currentList() != nullptr);
    }

    // ------------------------------------------------------------- find dialog
    void showFindReplace() {
        QDialog dlg(this);
        dlg.setWindowTitle(QStringLiteral("Find and Replace"));
        auto* l = new QVBoxLayout(&dlg);
        auto* find = new QLineEdit(&dlg);
        auto* repl = new QLineEdit(&dlg);
        auto* rowA = new QHBoxLayout();
        rowA->addWidget(new QLabel(QStringLiteral("Find:"), &dlg));
        rowA->addWidget(find, 1);
        auto* rowB = new QHBoxLayout();
        rowB->addWidget(new QLabel(QStringLiteral("Replace:"), &dlg));
        rowB->addWidget(repl, 1);
        auto* buttons = new QHBoxLayout();
        auto* findNext = new QPushButton(QStringLiteral("Find Next"), &dlg);
        auto* replace = new QPushButton(QStringLiteral("Replace"), &dlg);
        auto* replaceAll = new QPushButton(QStringLiteral("Replace All"), &dlg);
        buttons->addWidget(findNext);
        buttons->addWidget(replace);
        buttons->addWidget(replaceAll);
        buttons->addStretch(1);
        l->addLayout(rowA);
        l->addLayout(rowB);
        l->addLayout(buttons);

        auto doFind = [this, find]() {
            const QString text = find->text();
            if (text.isEmpty()) return;
            if (!m_edit->find(text)) {
                QTextCursor c = m_edit->textCursor();
                c.movePosition(QTextCursor::Start);
                m_edit->setTextCursor(c);
                if (!m_edit->find(text)) {
                    m_edit->moveCursor(QTextCursor::End);
                }
            }
        };
        connect(findNext, &QPushButton::clicked, &dlg, doFind);
        connect(replace, &QPushButton::clicked, &dlg, [this, find, repl, doFind]() {
            if (m_edit->textCursor().selectedText() == find->text()) {
                m_edit->textCursor().insertText(repl->text());
            }
            doFind();
        });
        connect(replaceAll, &QPushButton::clicked, &dlg, [this, find, repl]() {
            const QString target = find->text();
            if (target.isEmpty()) return;
            QString html = m_edit->toHtml();
            QTextDocument doc;
            doc.setHtml(html);
            QTextCursor c(&doc);
            c.beginEditBlock();
            int count = 0;
            while (!c.isNull()) {
                c = doc.find(target, c);
                if (c.isNull()) break;
                c.insertText(repl->text());
                count++;
            }
            c.endEditBlock();
            m_edit->setHtml(doc.toHtml());
            statusBar()->showMessage(QStringLiteral("Replaced %1 occurrence(s).").arg(count), 3000);
        });
        find->setFocus();
        dlg.exec();
    }

    // -------------------------------------------------------------- spell check
    QStringList dictionaryCandidates() const {
        const QString appDir = QCoreApplication::applicationDirPath();
        return {
            appDir + QStringLiteral("/dictionaries/en_US.txt"),
            appDir + QStringLiteral("/resources/dictionaries/en_US.txt"),
            appDir + QStringLiteral("/../share/toweloffice/dictionaries/en_US.txt"),
            appDir + QStringLiteral("/../Resources/dictionaries/en_US.txt"),
        };
    }

    bool ensureSpellLoaded() {
        if (m_spell) return true;
        if (towel_spell_new(&m_spell) != TOWEL_OK) return false;
        for (const QString& p : dictionaryCandidates()) {
            if (QFileInfo::exists(p)) {
                towel_spell_load_wordlist(m_spell, p.toUtf8().constData());
                return true;
            }
        }
        return false;
    }

    void spellCheck() {
        if (!ensureSpellLoaded()) {
            QMessageBox::information(this, QStringLiteral("Spell check"),
                QStringLiteral("No offline word list was found.\n\nPlace a word list at resources/dictionaries/en_US.txt (one word per line). Spell checking is deterministic and never uses the network."));
            return;
        }
        QList<QTextEdit::ExtraSelection> selections;
        QRegularExpression re(QStringLiteral("[A-Za-z][A-Za-z']{2,}"));
        const QString text = m_edit->toPlainText();
        auto it = re.globalMatch(text);
        int unknown = 0;
        while (it.hasNext()) {
            const auto m = it.next();
            const QString word = m.captured();
            const int rc = towel_spell_is_correct(m_spell, word.toUtf8().constData());
            if (rc == 0) {
                QTextEdit::ExtraSelection sel;
                QTextCursor c = m_edit->textCursor();
                c.setPosition(static_cast<int>(m.capturedStart()));
                c.setPosition(static_cast<int>(m.capturedEnd()), QTextCursor::KeepAnchor);
                QTextCharFormat f;
                f.setUnderlineStyle(QTextCharFormat::WaveUnderline);
                f.setUnderlineColor(QColor("#C00000"));
                sel.format = f;
                sel.cursor = c;
                selections << sel;
                unknown++;
            }
        }
        m_edit->setExtraSelections(selections);
        statusBar()->showMessage(unknown == 0 ? QStringLiteral("Spell check: no unknown words.") : QStringLiteral("Spell check: %1 unknown word(s) highlighted.").arg(unknown), 4000);
    }

    // ------------------------------------------------------------- counts/state
    void updateCounts() {
        const QString text = m_edit ? m_edit->toPlainText() : QString();
        const int chars = static_cast<int>(text.size());
        const int words = static_cast<int>(text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts).size());
        statusBar()->showMessage(QStringLiteral("%1 words, %2 characters").arg(words).arg(chars));
    }

    QString autosavePath() const {
        const QString base = m_path.isEmpty() ? QStringLiteral("untitled") : QFileInfo(m_path).completeBaseName();
        return QDir(QDir::tempPath()).filePath(QStringLiteral("toweloffice-autosave-%1.twd").arg(base));
    }

    void autosave() {
        if (!m_dirty || !m_pkg) return;
        if (writePackageToPath(autosavePath())) {
            statusBar()->showMessage(QStringLiteral("Autosaved recovery copy at %1").arg(QDateTime::currentDateTime().toString("HH:mm:ss")), 3000);
        }
    }

    void clearAutosave() { const QString p = autosavePath(); if (QFileInfo::exists(p)) QFile::remove(p); }

    bool maybeSave() {
        if (!m_dirty) return true;
        const auto r = QMessageBox::question(this, QStringLiteral("Unsaved changes"), QStringLiteral("Save changes before closing?"), QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (r == QMessageBox::Save) return saveDoc(false);
        return r == QMessageBox::Discard;
    }

    // ------------------------------------------------------------------- saving
    QJsonDocument buildContentJson() const {
        QJsonObject root;
        root["version"] = 1;
        root["type"] = "writer";
        root["html"] = m_edit->toHtml();
        QJsonArray paras;
        for (const QString& line : m_edit->toPlainText().split('\n')) {
            QJsonObject p; p["style"] = "Normal";
            QJsonArray runs; QJsonObject run; run["text"] = line; run["bold"] = false; run["italic"] = false; run["underline"] = false; runs.append(run);
            p["runs"] = runs; paras.append(p);
        }
        QJsonObject body; body["paragraphs"] = paras; root["body"] = body;
        return QJsonDocument(root);
    }

    bool writePackageToPath(const QString& path) {
        if (!m_pkg) return false;
        const QByteArray json = buildContentJson().toJson(QJsonDocument::Compact);
        if (towel_package_set_content_json(m_pkg, json.constData()) != TOWEL_OK) return false;
        towel_package_set_title(m_pkg, QFileInfo(path).completeBaseName().toUtf8().constData());
        if (towel_package_save(m_pkg, path.toUtf8().constData()) != TOWEL_OK) return false;
        return true;
    }

    void rememberRecent(const QString& path) {
        QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice"));
        QStringList rf = s.value("recentFiles").toStringList();
        rf.removeAll(path); rf.prepend(path); while (rf.size() > 15) rf.removeLast();
        s.setValue("recentFiles", rf);
    }

    void newDoc() {
        if (!maybeSave()) return;
        clearPkg();
        if (towel_package_new("writer", &m_pkg) != TOWEL_OK) {
            QMessageBox::critical(this, QStringLiteral("Error"), lastErr());
            return;
        }
        m_path.clear();
        m_loading = true;
        m_edit->clear();
        m_loading = false;
        m_dirty = false;
        setWindowTitle(QStringLiteral("Writer - TowelOffice (new)"));
        statusBar()->showMessage(QStringLiteral("New document"));
    }

    void openDoc() {
        if (!maybeSave()) return;
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Open document"), QString(), QStringLiteral("TowelOffice Writer (*.twd);;All files (*.*)"));
        if (path.isEmpty()) return;
        openDocPath(path);
    }

    void openDocPath(const QString& path) {
        TowelPackage* pkg = nullptr;
        if (towel_package_open(path.toUtf8().constData(), &pkg) != TOWEL_OK) {
            QMessageBox::critical(this, QStringLiteral("Open failed"), lastErr());
            return;
        }
        char* json = towel_package_get_content_json(pkg);
        QString html;
        QString plain;
        if (json) {
            const QJsonDocument doc = QJsonDocument::fromJson(QByteArray(json));
            towel_string_free(json);
            const QJsonObject root = doc.object();
            html = root.value("html").toString();
            const QJsonArray paras = root.value("body").toObject().value("paragraphs").toArray();
            QStringList lines;
            for (const auto& p : paras) {
                const QJsonArray runs = p.toObject().value("runs").toArray();
                QString line;
                for (const auto& r : runs) line += r.toObject().value("text").toString();
                lines << line;
            }
            plain = lines.join(QStringLiteral("\n"));
        }
        clearPkg();
        m_pkg = pkg;
        m_path = path;
        m_loading = true;
        if (!html.isEmpty()) m_edit->setHtml(html);
        else m_edit->setPlainText(plain);
        m_loading = false;
        m_dirty = false;
        setWindowTitle(QStringLiteral("Writer - TowelOffice (%1)").arg(path));
        statusBar()->showMessage(QStringLiteral("Opened %1").arg(path));
        rememberRecent(path);
    }

    bool saveDoc(bool saveAs) {
        if (!m_pkg) newDoc();
        QString path = m_path;
        if (saveAs || path.isEmpty()) {
            path = QFileDialog::getSaveFileName(this, QStringLiteral("Save document"), path.isEmpty() ? QStringLiteral("document.twd") : path, QStringLiteral("TowelOffice Writer (*.twd)"));
            if (path.isEmpty()) return false;
        }
        if (!writePackageToPath(path)) {
            QMessageBox::critical(this, QStringLiteral("Save failed"), lastErr());
            return false;
        }
        m_path = path;
        m_dirty = false;
        clearAutosave();
        setWindowTitle(QStringLiteral("Writer - TowelOffice (%1)").arg(path));
        statusBar()->showMessage(QStringLiteral("Saved %1").arg(path));
        rememberRecent(path);
        return true;
    }

    // ---------------------------------------------------------------- interop
    QByteArray buildModelJson() const {
        QJsonArray paras;
        for (QTextBlock block = m_edit->document()->begin(); block.isValid(); block = block.next()) {
            QJsonObject p; p["style"] = block.blockFormat().headingLevel() > 0 ? QStringLiteral("Heading%1").arg(block.blockFormat().headingLevel()) : QStringLiteral("Normal");
            QJsonArray runs;
            for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
                const QTextFragment frag = it.fragment();
                if (!frag.isValid()) continue;
                const QTextCharFormat f = frag.charFormat();
                QJsonObject run;
                run["text"] = frag.text();
                run["bold"] = f.fontWeight() >= QFont::Bold;
                run["italic"] = f.fontItalic();
                run["underline"] = f.fontUnderline();
                runs.append(run);
            }
            if (runs.isEmpty()) { QJsonObject run; run["text"] = QString(); runs.append(run); }
            p["runs"] = runs;
            paras.append(p);
        }
        QJsonObject root; root["type"] = "writer"; root["paragraphs"] = paras;
        return QJsonDocument(root).toJson(QJsonDocument::Compact);
    }

    void loadImportedJson(const QString& json) {
        const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
        QJsonObject obj = doc.object();
        QJsonArray paras;
        if (obj.value("type").toString() == "writer") paras = obj.value("paragraphs").toArray();
        else paras = obj.value("body").toObject().value("paragraphs").toArray();
        QStringList lines;
        for (const auto& p : paras) {
            const QJsonArray runs = p.toObject().value("runs").toArray();
            QString line;
            for (const auto& r : runs) line += r.toObject().value("text").toString();
            lines << line;
        }
        m_loading = true;
        m_edit->setPlainText(lines.join(QStringLiteral("\n")));
        m_loading = false;
        setWindowTitle(QStringLiteral("Writer - TowelOffice (imported)"));
    }

    void importDocx() {
        if (!maybeSave()) return;
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Import DOCX"), QString(), QStringLiteral("Word document (*.docx);;All files (*.*)"));
        if (path.isEmpty()) return;
        char* json = towel_writer_import_docx_json(path.toUtf8().constData());
        if (!json) { QMessageBox::critical(this, QStringLiteral("Import failed"), lastErr()); return; }
        loadImportedJson(QString::fromUtf8(json));
        towel_string_free(json);
        m_dirty = true;
        statusBar()->showMessage(QStringLiteral("Imported %1").arg(path));
    }

    void importOdt() {
        if (!maybeSave()) return;
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Import ODT"), QString(), QStringLiteral("OpenDocument Text (*.odt);;All files (*.*)"));
        if (path.isEmpty()) return;
        char* json = towel_writer_import_odt_json(path.toUtf8().constData());
        if (!json) { QMessageBox::critical(this, QStringLiteral("Import failed"), lastErr()); return; }
        loadImportedJson(QString::fromUtf8(json));
        towel_string_free(json);
        m_dirty = true;
        statusBar()->showMessage(QStringLiteral("Imported %1").arg(path));
    }

    void exportDocx() {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export DOCX"), QStringLiteral("document.docx"), QStringLiteral("Word document (*.docx)"));
        if (path.isEmpty()) return;
        const QByteArray model = buildModelJson();
        if (towel_writer_export_docx(path.toUtf8().constData(), model.constData()) != TOWEL_OK) { QMessageBox::critical(this, QStringLiteral("Export failed"), lastErr()); return; }
        statusBar()->showMessage(QStringLiteral("Exported DOCX: %1").arg(path));
    }

    void exportOdt() {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export ODT"), QStringLiteral("document.odt"), QStringLiteral("OpenDocument Text (*.odt)"));
        if (path.isEmpty()) return;
        const QByteArray model = buildModelJson();
        if (towel_writer_export_odt(path.toUtf8().constData(), model.constData()) != TOWEL_OK) { QMessageBox::critical(this, QStringLiteral("Export failed"), lastErr()); return; }
        statusBar()->showMessage(QStringLiteral("Exported ODT: %1").arg(path));
    }

    void exportPdf() {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export PDF"), QStringLiteral("document.pdf"), QStringLiteral("PDF (*.pdf)"));
        if (path.isEmpty()) return;
        const QString title = m_path.isEmpty() ? QStringLiteral("Document") : QFileInfo(m_path).completeBaseName();
        const int rc = towel_pdf_write_simple(path.toUtf8().constData(), title.toUtf8().constData(), m_edit->toPlainText().toUtf8().constData());
        if (rc != TOWEL_OK) { QMessageBox::critical(this, QStringLiteral("Export failed"), lastErr()); return; }
        statusBar()->showMessage(QStringLiteral("Exported PDF: %1").arg(path));
    }

    void printDoc() {
        QPrinter printer(QPrinter::HighResolution);
        QPrintDialog dlg(&printer, this);
        dlg.setWindowTitle(QStringLiteral("Print"));
        if (dlg.exec() != QDialog::Accepted) return;
        m_edit->print(&printer);
        statusBar()->showMessage(QStringLiteral("Print job sent."));
    }

    void clearPkg() { if (m_pkg) { towel_package_free(m_pkg); m_pkg = nullptr; } }

public:
    ~WriterWindow() override {
        clearPkg();
        if (m_spell) towel_spell_free(m_spell);
    }
};
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("TowelOffice Writer"));
    QApplication::setOrganizationName(QStringLiteral("TowelOffice"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    WriterWindow w;
    if (app.arguments().size() > 1) w.openPath(app.arguments().at(1));
    w.show();
    return app.exec();
}
