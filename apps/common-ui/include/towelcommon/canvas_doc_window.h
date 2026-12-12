#pragma once

#include "towelcommon/app_window.h"
#include "towelcommon/ribbon.h"
#include "toweloffice.h"

#include <QAction>
#include <QApplication>
#include <QBrush>
#include <QCloseEvent>
#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGraphicsEllipseItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsTextItem>
#include <QGraphicsView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPen>
#include <QPrinter>
#include <QPrintDialog>
#include <QSettings>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>

#include <functional>

namespace towel::ui {

namespace canvas_detail {
inline QString lastErr() {
    char* msg = towel_last_error_message();
    QString s = msg ? QString::fromUtf8(msg) : QStringLiteral("Unknown error");
    if (msg) towel_string_free(msg);
    return s;
}

class ClickView : public QGraphicsView {
public:
    explicit ClickView(QGraphicsScene* scene, QWidget* parent = nullptr)
        : QGraphicsView(scene, parent) {
        setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        setDragMode(QGraphicsView::RubberBandDrag);
        setBackgroundBrush(QColor("#FFFFFF"));
    }
    std::function<void(const QPointF&)> onClick;
    std::function<void(const QPointF&)> onDrag;

protected:
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton && onClick) onClick(mapToScene(e->pos()));
        QGraphicsView::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent* e) override {
        if (e->buttons() & Qt::LeftButton && onDrag) onDrag(mapToScene(e->pos()));
        QGraphicsView::mouseMoveEvent(e);
    }
};
} // namespace canvas_detail

/// A simple object-based drawing surface used by the Vector and Desktop
/// Publishing foundation editors. Objects are stored as JSON in the TowelOffice
/// container; the editor supports rectangles, ellipses, and text, selection,
/// moving, deletion, PDF export, and printing.
class CanvasDocWindow : public AppWindow {
public:
    CanvasDocWindow(const QString& app, const QString& kind, const QString& ext,
                    const QString& filter, double pageWidth = 800.0, double pageHeight = 600.0)
        : AppWindow(app), m_kind(kind), m_ext(ext), m_filter(filter),
          m_pageWidth(pageWidth), m_pageHeight(pageHeight) {
        buildUi();
        newDoc();
    }

    ~CanvasDocWindow() override { clearPkg(); }
    void openPath(const QString& path) { openDocPath(path); }

protected:
    void closeEvent(QCloseEvent* e) override {
        if (!maybeSave()) { e->ignore(); return; }
        clearAutosave();
        e->accept();
    }

private:
    enum class Tool { Select, Rect, Ellipse, Text };

    QString m_kind;
    QString m_ext;
    QString m_filter;
    QString m_path;
    double m_pageWidth;
    double m_pageHeight;
    QGraphicsScene* m_scene = nullptr;
    canvas_detail::ClickView* m_view = nullptr;
    TowelPackage* m_pkg = nullptr;
    QTimer m_autosave;
    bool m_dirty = false;
    bool m_loading = false;
    Tool m_tool = Tool::Select;
    QAction* m_actSelect = nullptr;
    QAction* m_actRect = nullptr;
    QAction* m_actEllipse = nullptr;
    QAction* m_actText = nullptr;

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
        connect(aPrint, &QAction::triggered, this, [this]() { printDoc(); });

        auto* insert = ribbon->addPage(QStringLiteral("Insert"));
        auto* toolsGroup = insert->addGroup(QStringLiteral("Tools"));
        m_actSelect = toolsGroup->addAction(QStringLiteral("Select"));
        m_actRect = toolsGroup->addAction(QStringLiteral("Rectangle"));
        m_actEllipse = toolsGroup->addAction(QStringLiteral("Ellipse"));
        m_actText = toolsGroup->addAction(QStringLiteral("Text"));
        m_actSelect->setCheckable(true);
        m_actRect->setCheckable(true);
        m_actEllipse->setCheckable(true);
        m_actText->setCheckable(true);
        m_actSelect->setChecked(true);
        connect(m_actSelect, &QAction::triggered, this, [this]() { setTool(Tool::Select); });
        connect(m_actRect, &QAction::triggered, this, [this]() { setTool(Tool::Rect); });
        connect(m_actEllipse, &QAction::triggered, this, [this]() { setTool(Tool::Ellipse); });
        connect(m_actText, &QAction::triggered, this, [this]() { setTool(Tool::Text); });

        auto* editGroup = insert->addGroup(QStringLiteral("Edit"));
        auto* aDelete = editGroup->addAction(QStringLiteral("Delete"));
        connect(aDelete, &QAction::triggered, this, [this]() { deleteSelected(); });

        setMenuWidget(ribbon);

        auto* central = new QWidget(this);
        auto* layout = new QVBoxLayout(central);
        layout->setContentsMargins(0, 0, 0, 0);
        m_scene = new QGraphicsScene(this);
        m_scene->setSceneRect(0, 0, m_pageWidth, m_pageHeight);
        m_view = new canvas_detail::ClickView(m_scene, central);
        m_view->setSceneRect(m_scene->sceneRect());
        m_view->onClick = [this](const QPointF& p) { canvasClick(p); };
        layout->addWidget(m_view, 1);
        setCentralWidget(central);

        m_autosave.setInterval(30000);
        connect(&m_autosave, &QTimer::timeout, this, [this]() { autosave(); });
        m_autosave.start();
    }

    void setTool(Tool tool) {
        m_tool = tool;
        m_actSelect->setChecked(tool == Tool::Select);
        m_actRect->setChecked(tool == Tool::Rect);
        m_actEllipse->setChecked(tool == Tool::Ellipse);
        m_actText->setChecked(tool == Tool::Text);
        m_view->setDragMode(tool == Tool::Select ? QGraphicsView::RubberBandDrag : QGraphicsView::NoDrag);
    }

    void canvasClick(const QPointF& p) {
        if (m_loading) return;
        if (m_tool == Tool::Select) return;
        QPen pen(QColor("#2B579A"), 2);
        QBrush brush(QColor("#D6E4F5"));
        if (m_tool == Tool::Rect) {
            auto* item = m_scene->addRect(QRectF(p, QSizeF(140, 90)), pen, brush);
            item->setData(0, QStringLiteral("rect"));
            item->setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable);
            finishAdd();
        } else if (m_tool == Tool::Ellipse) {
            auto* item = m_scene->addEllipse(QRectF(p, QSizeF(120, 90)), pen, brush);
            item->setData(0, QStringLiteral("ellipse"));
            item->setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable);
            finishAdd();
        } else if (m_tool == Tool::Text) {
            auto* item = m_scene->addText(QStringLiteral("Text"), QFont(QStringLiteral("Liberation Sans"), 16));
            item->setDefaultTextColor(QColor("#222222"));
            item->setPos(p);
            item->setData(0, QStringLiteral("text"));
            item->setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable | QGraphicsItem::ItemIsFocusable);
            item->setTextInteractionFlags(Qt::TextEditorInteraction);
            finishAdd();
        }
    }

    void finishAdd() {
        m_dirty = true;
        setTool(Tool::Select);
        statusBar()->showMessage(QStringLiteral("Object added"));
    }

    void deleteSelected() {
        const auto items = m_scene->selectedItems();
        if (items.isEmpty()) return;
        for (auto* item : items) { m_scene->removeItem(item); delete item; }
        m_dirty = true;
    }

    void clearScene() {
        m_loading = true;
        m_scene->clear();
        m_loading = false;
    }

    QString autosavePath() const {
        const QString base = m_path.isEmpty() ? QStringLiteral("untitled") : QFileInfo(m_path).completeBaseName();
        return QDir(QDir::tempPath()).filePath(QStringLiteral("toweloffice-autosave-%1.%2").arg(base, m_ext));
    }
    void clearAutosave() { const QString p = autosavePath(); if (QFileInfo::exists(p)) QFile::remove(p); }
    void autosave() {
        if (!m_dirty || !m_pkg) return;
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
        QJsonArray objects;
        for (QGraphicsItem* item : m_scene->items()) {
            const QString kind = item->data(0).toString();
            if (kind.isEmpty()) continue;
            QJsonObject o;
            if (kind == QStringLiteral("rect")) {
                auto* r = dynamic_cast<QGraphicsRectItem*>(item);
                if (!r) continue;
                const QRectF bounds = r->rect().translated(r->pos());
                o["type"] = "rect";
                o["x"] = bounds.x(); o["y"] = bounds.y(); o["w"] = bounds.width(); o["h"] = bounds.height();
                o["fill"] = r->brush().color().name(QColor::HexArgb);
                o["stroke"] = r->pen().color().name(QColor::HexArgb);
            } else if (kind == QStringLiteral("ellipse")) {
                auto* e = dynamic_cast<QGraphicsEllipseItem*>(item);
                if (!e) continue;
                const QRectF bounds = e->rect().translated(e->pos());
                o["type"] = "ellipse";
                o["cx"] = bounds.center().x(); o["cy"] = bounds.center().y();
                o["rx"] = bounds.width() / 2.0; o["ry"] = bounds.height() / 2.0;
                o["fill"] = e->brush().color().name(QColor::HexArgb);
                o["stroke"] = e->pen().color().name(QColor::HexArgb);
            } else if (kind == QStringLiteral("text")) {
                auto* t = dynamic_cast<QGraphicsTextItem*>(item);
                if (!t) continue;
                o["type"] = "text";
                o["x"] = t->pos().x(); o["y"] = t->pos().y();
                o["text"] = t->toPlainText();
                o["font_family"] = t->font().family();
                o["font_size"] = t->font().pointSizeF();
            }
            objects.append(o);
        }
        QJsonObject layer;
        layer["name"] = QStringLiteral("Layer 1");
        layer["visible"] = true;
        layer["objects"] = objects;
        QJsonArray layers;
        layers.append(layer);

        QJsonObject root;
        root["version"] = 1;
        root["type"] = m_kind;
        root["width"] = m_pageWidth;
        root["height"] = m_pageHeight;
        // Flat list for the canvas plus a core-compatible layer structure.
        root["objects"] = objects;
        root["layers"] = layers;
        return QJsonDocument(root);
    }

    void loadContentJson(const QJsonDocument& doc) {
        clearScene();
        m_loading = true;
        const QJsonArray objects = doc.object().value("objects").toArray();
        for (const auto& ov : objects) {
            const QJsonObject o = ov.toObject();
            const QString type = o.value("type").toString();
            QPen pen(QColor(o.value("stroke").toString("#FF2B579A")), 2);
            QBrush brush(QColor(o.value("fill").toString("#FFD6E4F5")));
            if (type == QStringLiteral("rect")) {
                auto* item = m_scene->addRect(QRectF(o.value("x").toDouble(), o.value("y").toDouble(), o.value("w").toDouble(), o.value("h").toDouble()), pen, brush);
                item->setData(0, QStringLiteral("rect"));
                item->setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable);
            } else if (type == QStringLiteral("ellipse")) {
                const double cx = o.value("cx").toDouble();
                const double cy = o.value("cy").toDouble();
                const double rx = o.value("rx").toDouble();
                const double ry = o.value("ry").toDouble();
                auto* item = m_scene->addEllipse(QRectF(cx - rx, cy - ry, rx * 2, ry * 2), pen, brush);
                item->setData(0, QStringLiteral("ellipse"));
                item->setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable);
            } else if (type == QStringLiteral("text")) {
                auto* item = m_scene->addText(o.value("text").toString(), QFont(o.value("font_family").toString(QStringLiteral("Liberation Sans")), static_cast<int>(o.value("font_size").toDouble(16))));
                item->setDefaultTextColor(QColor("#222222"));
                item->setPos(o.value("x").toDouble(), o.value("y").toDouble());
                item->setData(0, QStringLiteral("text"));
                item->setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable | QGraphicsItem::ItemIsFocusable);
                item->setTextInteractionFlags(Qt::TextEditorInteraction);
            }
        }
        m_loading = false;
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
        if (towel_package_new(m_kind.toUtf8().constData(), &m_pkg) != TOWEL_OK) {
            QMessageBox::critical(this, QStringLiteral("Error"), canvas_detail::lastErr());
            return;
        }
        m_path.clear();
        clearScene();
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
        if (towel_package_open(path.toUtf8().constData(), &pkg) != TOWEL_OK) {
            QMessageBox::critical(this, QStringLiteral("Open failed"), canvas_detail::lastErr());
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
        setWindowTitle(windowTitle().split(" - ").first() + QStringLiteral(" - TowelOffice (%1)").arg(path));
        statusBar()->showMessage(QStringLiteral("Opened %1").arg(path));
        QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice"));
        QStringList rf = s.value("recentFiles").toStringList();
        rf.removeAll(path); rf.prepend(path); while (rf.size() > 15) rf.removeLast();
        s.setValue("recentFiles", rf);
    }

    bool saveDoc(bool saveAs) {
        if (!m_pkg) newDoc();
        QString path = m_path;
        if (saveAs || path.isEmpty()) {
            path = QFileDialog::getSaveFileName(this, QStringLiteral("Save document"),
                path.isEmpty() ? QStringLiteral("document.%1").arg(m_ext) : path, m_filter);
            if (path.isEmpty()) return false;
        }
        if (!writePackageToPath(path)) {
            QMessageBox::critical(this, QStringLiteral("Save failed"), canvas_detail::lastErr());
            return false;
        }
        m_path = path;
        m_dirty = false;
        clearAutosave();
        setWindowTitle(windowTitle().split(" - ").first() + QStringLiteral(" - TowelOffice (%1)").arg(path));
        statusBar()->showMessage(QStringLiteral("Saved %1").arg(path));
        QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice"));
        QStringList rf = s.value("recentFiles").toStringList();
        rf.removeAll(path); rf.prepend(path); while (rf.size() > 15) rf.removeLast();
        s.setValue("recentFiles", rf);
        return true;
    }

    void exportPdf() {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export PDF"), QStringLiteral("document.pdf"), QStringLiteral("PDF (*.pdf)"));
        if (path.isEmpty()) return;
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setResolution(96);
        QPainter painter(&writer);
        m_scene->render(&painter, QRectF(0, 0, m_pageWidth, m_pageHeight), m_scene->sceneRect());
        painter.end();
        statusBar()->showMessage(QStringLiteral("Exported PDF: %1").arg(path));
    }

    void printDoc() {
        QPrinter printer(QPrinter::HighResolution);
        QPrintDialog dlg(&printer, this);
        if (dlg.exec() != QDialog::Accepted) return;
        QPainter painter(&printer);
        m_scene->render(&painter);
        painter.end();
        statusBar()->showMessage(QStringLiteral("Print job sent."));
    }

    void clearPkg() { if (m_pkg) { towel_package_free(m_pkg); m_pkg = nullptr; } }
};

} // namespace towel::ui
