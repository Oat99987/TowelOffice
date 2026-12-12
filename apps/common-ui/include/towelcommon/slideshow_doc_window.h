#pragma once

#include "towelcommon/app_window.h"
#include "towelcommon/ribbon.h"
#include "toweloffice.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsTextItem>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPrinter>
#include <QPrintDialog>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>
#include <QTextDocument>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>

namespace towel::ui {

namespace slideshow_detail {
inline QString lastErr() {
    char* msg = towel_last_error_message();
    QString s = msg ? QString::fromUtf8(msg) : QStringLiteral("Unknown error");
    if (msg) towel_string_free(msg);
    return s;
}
} // namespace slideshow_detail

/// Slideshow editor: a slide list with a 16:9 canvas per slide, speaker notes,
/// and add/delete/move text objects. Slides are stored as JSON in the
/// TowelOffice container; the editor is deterministic and fully offline.
class SlideshowDocWindow : public AppWindow {
public:
    SlideshowDocWindow()
        : AppWindow(QStringLiteral("Slideshow")) {
        buildUi();
        newDoc();
    }

    ~SlideshowDocWindow() override { clearPkg(); }
    void openPath(const QString& path) { openDocPath(path); }

protected:
    void closeEvent(QCloseEvent* e) override {
        if (!maybeSave()) { e->ignore(); return; }
        clearAutosave();
        e->accept();
    }

private:
    static constexpr double kSlideWidth = 960.0;
    static constexpr double kSlideHeight = 540.0;

    QString m_path;
    TowelPackage* m_pkg = nullptr;
    QTimer m_autosave;
    bool m_dirty = false;
    bool m_loading = false;
    int m_currentRow = -1;
    QListWidget* m_slides = nullptr;
    QLineEdit* m_title = nullptr;
    QPlainTextEdit* m_notes = nullptr;
    QGraphicsScene* m_scene = nullptr;
    QGraphicsView* m_view = nullptr;

    void buildUi() {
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
        auto* aPdf = outputGroup->addAction(QStringLiteral("Export PDF"));
        auto* aPrint = outputGroup->addAction(QStringLiteral("Print"));
        connect(aPdf, &QAction::triggered, this, [this]() { exportPdf(); });
        connect(aPrint, &QAction::triggered, this, [this]() { printDeck(); });

        auto* slidePage = ribbon->addPage(QStringLiteral("Slide"));
        auto* slideGroup = slidePage->addGroup(QStringLiteral("Slides"));
        auto* aAdd = slideGroup->addAction(QStringLiteral("Add Slide"));
        auto* aDel = slideGroup->addAction(QStringLiteral("Delete Slide"));
        connect(aAdd, &QAction::triggered, this, [this]() { addSlide(); });
        connect(aDel, &QAction::triggered, this, [this]() { deleteSlide(); });

        auto* objectGroup = slidePage->addGroup(QStringLiteral("Objects"));
        auto* aText = objectGroup->addAction(QStringLiteral("Add Text Box"));
        auto* aDelElement = objectGroup->addAction(QStringLiteral("Delete Object"));
        connect(aText, &QAction::triggered, this, [this]() { addTextBox(); });
        connect(aDelElement, &QAction::triggered, this, [this]() { deleteSelectedElement(); });

        setMenuWidget(ribbon);

        auto* central = new QWidget(this);
        auto* root = new QHBoxLayout(central);
        root->setContentsMargins(12, 12, 12, 12);
        root->setSpacing(12);

        auto* left = new QWidget(central);
        auto* leftL = new QVBoxLayout(left);
        leftL->setContentsMargins(0, 0, 0, 0);
        auto* listLabel = new QLabel(QStringLiteral("Slides"), left);
        listLabel->setObjectName("muted");
        m_slides = new QListWidget(left);
        m_slides->setAlternatingRowColors(true);
        auto* addBtn = new QPushButton(QStringLiteral("Add slide"), left);
        auto* delBtn = new QPushButton(QStringLiteral("Delete slide"), left);
        auto* btnRow = new QHBoxLayout();
        btnRow->addWidget(addBtn);
        btnRow->addWidget(delBtn);
        leftL->addWidget(listLabel);
        leftL->addWidget(m_slides, 1);
        leftL->addLayout(btnRow);
        connect(addBtn, &QPushButton::clicked, this, [this]() { addSlide(); });
        connect(delBtn, &QPushButton::clicked, this, [this]() { deleteSlide(); });

        auto* right = new QWidget(central);
        auto* rightL = new QVBoxLayout(right);
        rightL->setContentsMargins(0, 0, 0, 0);
        auto* titleLabel = new QLabel(QStringLiteral("Slide title"), right);
        titleLabel->setObjectName("muted");
        m_title = new QLineEdit(right);
        m_title->setPlaceholderText(QStringLiteral("Untitled slide"));
        auto* notesLabel = new QLabel(QStringLiteral("Speaker notes"), right);
        notesLabel->setObjectName("muted");
        m_notes = new QPlainTextEdit(right);
        m_notes->setPlaceholderText(QStringLiteral("Notes for the presenter..."));
        m_notes->setMaximumHeight(120);

        auto* canvasLabel = new QLabel(QStringLiteral("Slide canvas"), right);
        canvasLabel->setObjectName("muted");
        m_scene = new QGraphicsScene(this);
        m_scene->setSceneRect(0, 0, kSlideWidth, kSlideHeight);
        m_view = new QGraphicsView(m_scene, right);
        m_view->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        m_view->setBackgroundBrush(QColor("#FFFFFF"));
        m_view->setAlignment(Qt::AlignCenter);
        m_view->setAccessibleName(QStringLiteral("Slide canvas"));
        m_view->setAccessibleDescription(QStringLiteral("Editable slide objects. Drag text boxes to reposition; double-click to edit text."));

        rightL->addWidget(titleLabel);
        rightL->addWidget(m_title);
        rightL->addWidget(notesLabel);
        rightL->addWidget(m_notes);
        rightL->addWidget(canvasLabel);
        rightL->addWidget(m_view, 1);

        root->addWidget(left, 1);
        root->addWidget(right, 3);
        setCentralWidget(central);

        connect(m_slides, &QListWidget::currentRowChanged, this, [this](int row) { showSlide(row); });
        connect(m_title, &QLineEdit::textChanged, this, [this](const QString& text) {
            if (m_loading) return;
            auto* item = m_slides->currentItem();
            if (!item) return;
            item->setText(text.isEmpty() ? QStringLiteral("Untitled slide") : text);
            item->setData(Qt::UserRole, text);
            m_dirty = true;
        });
        connect(m_notes, &QPlainTextEdit::textChanged, this, [this]() {
            if (m_loading) return;
            auto* item = m_slides->currentItem();
            if (!item) return;
            item->setData(Qt::UserRole + 1, m_notes->toPlainText());
            m_dirty = true;
        });

        m_autosave.setInterval(30000);
        connect(&m_autosave, &QTimer::timeout, this, [this]() { autosave(); });
        m_autosave.start();
    }

    void addTextBox() {
        if (!m_scene) return;
        const int count = static_cast<int>(m_scene->items().size());
        auto* item = m_scene->addText(QStringLiteral("Text"), QFont(QStringLiteral("Liberation Sans"), 20));
        item->setDefaultTextColor(QColor("#222222"));
        item->setPos(80 + (count % 4) * 24, 80 + (count % 4) * 24);
        item->setData(Qt::UserRole, QStringLiteral("text_box"));
        item->setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable | QGraphicsItem::ItemIsFocusable);
        item->setTextInteractionFlags(Qt::TextEditorInteraction);
        connect(item->document(), &QTextDocument::contentsChanged, this, [this]() {
            if (!m_loading) m_dirty = true;
        });
        m_scene->clearSelection();
        item->setSelected(true);
        item->setFocus();
        m_dirty = true;
        statusBar()->showMessage(QStringLiteral("Text box added"));
    }

    void deleteSelectedElement() {
        if (!m_scene) return;
        const auto items = m_scene->selectedItems();
        if (items.isEmpty()) return;
        for (auto* item : items) { m_scene->removeItem(item); delete item; }
        m_dirty = true;
    }

    QJsonArray sceneElements() const {
        QJsonArray arr;
        if (!m_scene) return arr;
        for (QGraphicsItem* item : m_scene->items()) {
            if (item->data(Qt::UserRole).toString() != QStringLiteral("text_box")) continue;
            auto* text = dynamic_cast<QGraphicsTextItem*>(item);
            if (!text) continue;
            const QRectF bounds = text->boundingRect();
            QJsonObject o;
            o["type"] = "text_box";
            o["x"] = text->pos().x();
            o["y"] = text->pos().y();
            o["w"] = bounds.width();
            o["h"] = bounds.height();
            o["text"] = text->toPlainText();
            arr.append(o);
        }
        return arr;
    }

    void loadSceneElements(const QJsonArray& elements) {
        if (!m_scene) return;
        m_scene->clear();
        for (const auto& value : elements) {
            const QJsonObject o = value.toObject();
            if (o.value("type").toString() != QStringLiteral("text_box")) continue;
            auto* item = m_scene->addText(o.value("text").toString(),
                QFont(QStringLiteral("Liberation Sans"), 20));
            item->setDefaultTextColor(QColor("#222222"));
            item->setPos(o.value("x").toDouble(), o.value("y").toDouble());
            item->setData(Qt::UserRole, QStringLiteral("text_box"));
            item->setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable | QGraphicsItem::ItemIsFocusable);
            item->setTextInteractionFlags(Qt::TextEditorInteraction);
            connect(item->document(), &QTextDocument::contentsChanged, this, [this]() {
                if (!m_loading) m_dirty = true;
            });
        }
    }

    void persistCurrent() {
        if (m_currentRow < 0) return;
        auto* item = m_slides->item(m_currentRow);
        if (!item) return;
        const QByteArray json = QJsonDocument(sceneElements()).toJson(QJsonDocument::Compact);
        item->setData(Qt::UserRole + 2, QString::fromUtf8(json));
    }

    void showSlide(int row) {
        if (m_loading) return;
        if (m_currentRow >= 0 && m_currentRow != row) persistCurrent();
        m_currentRow = row;
        m_loading = true;
        if (row < 0) {
            m_title->clear();
            m_notes->clear();
            if (m_scene) m_scene->clear();
            m_loading = false;
            return;
        }
        auto* item = m_slides->item(row);
        if (!item) { m_loading = false; return; }
        m_title->setText(item->data(Qt::UserRole).toString());
        m_notes->setPlainText(item->data(Qt::UserRole + 1).toString());
        const QJsonArray elements = QJsonDocument::fromJson(
            item->data(Qt::UserRole + 2).toString().toUtf8()).array();
        loadSceneElements(elements);
        m_loading = false;
    }

    void addSlide() {
        persistCurrent();
        auto* item = new QListWidgetItem(QStringLiteral("Untitled slide"), m_slides);
        item->setData(Qt::UserRole, QString());
        item->setData(Qt::UserRole + 1, QString());
        item->setData(Qt::UserRole + 2, QStringLiteral("[]"));
        m_loading = true;
        m_slides->setCurrentItem(item);
        m_loading = false;
        m_currentRow = m_slides->currentRow();
        m_title->clear();
        m_notes->clear();
        if (m_scene) m_scene->clear();
        m_title->setFocus();
        m_title->selectAll();
        m_dirty = true;
    }

    void deleteSlide() {
        const int row = m_slides->currentRow();
        if (row < 0) return;
        m_currentRow = -1;
        m_loading = true;
        delete m_slides->takeItem(row);
        m_loading = false;
        m_dirty = true;
        const int next = m_slides->count() == 0 ? -1 : qMin(row, m_slides->count() - 1);
        if (next >= 0) m_slides->setCurrentRow(next);
        else { m_currentRow = -1; m_title->clear(); m_notes->clear(); if (m_scene) m_scene->clear(); }
    }

    QString autosavePath() const {
        const QString base = m_path.isEmpty() ? QStringLiteral("untitled") : QFileInfo(m_path).completeBaseName();
        return QDir(QDir::tempPath()).filePath(QStringLiteral("toweloffice-autosave-%1.twl").arg(base));
    }
    void clearAutosave() { const QString p = autosavePath(); if (QFileInfo::exists(p)) QFile::remove(p); }
    void autosave() {
        if (!m_dirty || !m_pkg) return;
        persistCurrent();
        if (writePackageToPath(autosavePath())) {
            statusBar()->showMessage(QStringLiteral("Autosaved recovery copy at %1").arg(QDateTime::currentDateTime().toString("HH:mm:ss")), 3000);
        }
    }
    bool maybeSave() {
        if (!m_dirty) return true;
        const auto r = QMessageBox::question(this, QStringLiteral("Unsaved changes"), QStringLiteral("Save changes before closing?"), QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (r == QMessageBox::Save) return saveDoc(false);
        return r == QMessageBox::Discard;
    }

    QJsonDocument buildContentJson() const {
        QJsonArray slides;
        for (int i = 0; i < m_slides->count(); ++i) {
            auto* item = m_slides->item(i);
            QJsonObject s;
            const QString title = item->data(Qt::UserRole).toString();
            s["title"] = title.isEmpty() ? QStringLiteral("Untitled slide") : title;
            s["notes"] = item->data(Qt::UserRole + 1).toString();
            const QJsonArray elements = QJsonDocument::fromJson(
                item->data(Qt::UserRole + 2).toString().toUtf8()).array();
            s["elements"] = elements;
            slides.append(s);
        }
        QJsonObject root;
        root["version"] = 1;
        root["type"] = "presentation";
        root["slides"] = slides;
        return QJsonDocument(root);
    }

    void loadContentJson(const QJsonDocument& doc) {
        m_loading = true;
        m_currentRow = -1;
        m_slides->clear();
        const QJsonArray slides = doc.object().value("slides").toArray();
        for (const auto& sv : slides) {
            const QJsonObject s = sv.toObject();
            const QString title = s.value("title").toString();
            auto* item = new QListWidgetItem(title.isEmpty() ? QStringLiteral("Untitled slide") : title, m_slides);
            item->setData(Qt::UserRole, title);
            item->setData(Qt::UserRole + 1, s.value("notes").toString());
            const QByteArray elements = QJsonDocument(s.value("elements").toArray()).toJson(QJsonDocument::Compact);
            item->setData(Qt::UserRole + 2, QString::fromUtf8(elements));
        }
        if (m_slides->count() == 0) {
            auto* item = new QListWidgetItem(QStringLiteral("Untitled slide"), m_slides);
            item->setData(Qt::UserRole, QString());
            item->setData(Qt::UserRole + 1, QString());
            item->setData(Qt::UserRole + 2, QStringLiteral("[]"));
        }
        m_slides->setCurrentRow(0);
        m_loading = false;
        showSlide(0);
    }

    bool writePackageToPath(const QString& path) {
        if (!m_pkg) return false;
        const QByteArray json = buildContentJson().toJson(QJsonDocument::Compact);
        if (towel_package_set_content_json(m_pkg, json.constData()) != TOWEL_OK) return false;
        towel_package_set_title(m_pkg, QFileInfo(path).completeBaseName().toUtf8().constData());
        return towel_package_save(m_pkg, path.toUtf8().constData()) == TOWEL_OK;
    }

    void newDoc() {
        if (!maybeSave()) return;
        clearPkg();
        if (towel_package_new("slideshow", &m_pkg) != TOWEL_OK) {
            QMessageBox::critical(this, QStringLiteral("Error"), slideshow_detail::lastErr());
            return;
        }
        m_path.clear();
        loadContentJson(QJsonDocument());
        m_dirty = false;
        setWindowTitle(QStringLiteral("Slideshow - TowelOffice (new)"));
        statusBar()->showMessage(QStringLiteral("New presentation"));
    }

    void openDoc() {
        if (!maybeSave()) return;
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Open presentation"), QString(), QStringLiteral("TowelOffice Slideshow (*.twl);;All files (*.*)"));
        if (path.isEmpty()) return;
        openDocPath(path);
    }

    void openDocPath(const QString& path) {
        TowelPackage* pkg = nullptr;
        if (towel_package_open(path.toUtf8().constData(), &pkg) != TOWEL_OK) {
            QMessageBox::critical(this, QStringLiteral("Open failed"), slideshow_detail::lastErr());
            return;
        }
        char* json = towel_package_get_content_json(pkg);
        const QByteArray bytes = json ? QByteArray(json) : QByteArray();
        if (json) towel_string_free(json);
        clearPkg();
        m_pkg = pkg;
        m_path = path;
        loadContentJson(QJsonDocument::fromJson(bytes));
        m_dirty = false;
        setWindowTitle(QStringLiteral("Slideshow - TowelOffice (%1)").arg(path));
        statusBar()->showMessage(QStringLiteral("Opened %1").arg(path));
        QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice"));
        QStringList rf = s.value("recentFiles").toStringList();
        rf.removeAll(path); rf.prepend(path); while (rf.size() > 15) rf.removeLast();
        s.setValue("recentFiles", rf);
    }

    bool saveDoc(bool saveAs) {
        if (!m_pkg) newDoc();
        persistCurrent();
        QString path = m_path;
        if (saveAs || path.isEmpty()) {
            path = QFileDialog::getSaveFileName(this, QStringLiteral("Save presentation"), path.isEmpty() ? QStringLiteral("presentation.twl") : path, QStringLiteral("TowelOffice Slideshow (*.twl)"));
            if (path.isEmpty()) return false;
        }
        if (!writePackageToPath(path)) {
            QMessageBox::critical(this, QStringLiteral("Save failed"), QStringLiteral("Could not save the presentation."));
            return false;
        }
        m_path = path;
        m_dirty = false;
        clearAutosave();
        setWindowTitle(QStringLiteral("Slideshow - TowelOffice (%1)").arg(path));
        statusBar()->showMessage(QStringLiteral("Saved %1").arg(path));
        QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice"));
        QStringList rf = s.value("recentFiles").toStringList();
        rf.removeAll(path); rf.prepend(path); while (rf.size() > 15) rf.removeLast();
        s.setValue("recentFiles", rf);
        return true;
    }

    QTextDocument* buildPrintDocument() const {
        auto* doc = new QTextDocument;
        QString html = QStringLiteral("<html><body style='font-family: Liberation Sans;'>");
        for (int i = 0; i < m_slides->count(); ++i) {
            auto* item = m_slides->item(i);
            const QString title = item->data(Qt::UserRole).toString();
            const QString notes = item->data(Qt::UserRole + 1).toString();
            if (i > 0) html += QStringLiteral("<div style='page-break-before: always;'></div>");
            html += QStringLiteral("<h1>%1</h1>")
                        .arg(title.isEmpty() ? QStringLiteral("Untitled slide") : title.toHtmlEscaped());
            const QJsonArray elements = QJsonDocument::fromJson(
                item->data(Qt::UserRole + 2).toString().toUtf8()).array();
            for (const auto& value : elements) {
                const QJsonObject o = value.toObject();
                const QString text = o.value("text").toString();
                if (!text.isEmpty()) {
                    html += QStringLiteral("<p>%1</p>").arg(text.toHtmlEscaped().replace("\n", "<br/>"));
                }
            }
            if (!notes.isEmpty()) {
                html += QStringLiteral("<p style='color:#555'>%1</p>")
                            .arg(notes.toHtmlEscaped().replace("\n", "<br/>"));
            }
        }
        html += QStringLiteral("</body></html>");
        doc->setHtml(html);
        return doc;
    }

    void exportPdf() {
        persistCurrent();
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export PDF"), QStringLiteral("presentation.pdf"), QStringLiteral("PDF (*.pdf)"));
        if (path.isEmpty()) return;
        QPrinter printer(QPrinter::HighResolution);
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(path);
        QTextDocument* doc = buildPrintDocument();
        doc->print(&printer);
        delete doc;
        statusBar()->showMessage(QStringLiteral("Exported PDF: %1").arg(path));
    }

    void printDeck() {
        persistCurrent();
        QPrinter printer(QPrinter::HighResolution);
        QPrintDialog dlg(&printer, this);
        if (dlg.exec() != QDialog::Accepted) return;
        QTextDocument* doc = buildPrintDocument();
        doc->print(&printer);
        delete doc;
        statusBar()->showMessage(QStringLiteral("Print job sent."));
    }

    void clearPkg() { if (m_pkg) { towel_package_free(m_pkg); m_pkg = nullptr; } }
};

} // namespace towel::ui
