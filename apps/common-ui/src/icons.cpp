#include "towelcommon/icons.h"

#include <QColor>
#include <QFont>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPolygonF>

#include <functional>

namespace towel::ui {

namespace {

const QColor kAccent(QStringLiteral("#0F6CBD"));
const QColor kMuted(QStringLiteral("#8A8A8A"));

enum class Glyph {
    New,
    Open,
    Save,
    SaveAs,
    Print,
    Pdf,
    Docx,
    Odt,
    Import,
    Export,
    Grid,
    Bold,
    Italic,
    Underline,
    AlignLeft,
    AlignCenter,
    AlignRight,
    Bullets,
    Table,
    Image,
    Find,
    Spell,
    Run,
    Schema,
    Delete,
    Add,
    Text,
    Select,
    Rectangle,
    Ellipse,
    Undo,
    Redo,
    Cut,
    Copy,
    Paste,
    Strike,
    Subscript,
    Superscript,
    Justify,
    Numbering,
    Indent,
    Outdent,
    LineSpacing,
    FontColor,
    FontGrow,
    FontShrink,
    Highlight,
    ClearFormat,
    Link,
    Calendar,
    ZoomIn,
    ZoomOut,
    WordCount,
    Style,
    PageBreak,
    Symbol,
    FullScreen,
    Document,
};

Glyph glyphFor(const QString& label) {
    const QString t = label.toLower();
    if (t.contains(QStringLiteral("save as"))) return Glyph::SaveAs;
    if (t.contains(QStringLiteral("save"))) return Glyph::Save;
    if (t.contains(QStringLiteral("new"))) return Glyph::New;
    if (t.contains(QStringLiteral("open"))) return Glyph::Open;
    if (t.contains(QStringLiteral("print"))) return Glyph::Print;
    if (t.contains(QStringLiteral("pdf"))) return Glyph::Pdf;
    if (t.contains(QStringLiteral("docx"))) return Glyph::Docx;
    if (t.contains(QStringLiteral("odt"))) return Glyph::Odt;
    if (t.contains(QStringLiteral("import"))) return Glyph::Import;
    if (t.contains(QStringLiteral("export"))) return Glyph::Export;
    if (t.contains(QStringLiteral("csv"))) return Glyph::Grid;
    if (t.contains(QStringLiteral("xlsx")) || t.contains(QStringLiteral("ods")))
        return Glyph::Grid;
    if (t.contains(QStringLiteral("undo"))) return Glyph::Undo;
    if (t.contains(QStringLiteral("redo"))) return Glyph::Redo;
    if (t.contains(QStringLiteral("cut"))) return Glyph::Cut;
    if (t.contains(QStringLiteral("copy"))) return Glyph::Copy;
    if (t.contains(QStringLiteral("paste"))) return Glyph::Paste;
    if (t.contains(QStringLiteral("strike"))) return Glyph::Strike;
    if (t.contains(QStringLiteral("superscript"))) return Glyph::Superscript;
    if (t.contains(QStringLiteral("subscript"))) return Glyph::Subscript;
    if (t.contains(QStringLiteral("justify"))) return Glyph::Justify;
    if (t.contains(QStringLiteral("numbering"))) return Glyph::Numbering;
    if (t.contains(QStringLiteral("outdent"))) return Glyph::Outdent;
    if (t.contains(QStringLiteral("indent"))) return Glyph::Indent;
    if (t.contains(QStringLiteral("spacing"))) return Glyph::LineSpacing;
    if (t.contains(QStringLiteral("font color")) || t.contains(QStringLiteral("text color")))
        return Glyph::FontColor;
    if (t.contains(QStringLiteral("grow font"))) return Glyph::FontGrow;
    if (t.contains(QStringLiteral("shrink font"))) return Glyph::FontShrink;
    if (t.contains(QStringLiteral("highlight"))) return Glyph::Highlight;
    if (t.contains(QStringLiteral("clear"))) return Glyph::ClearFormat;
    if (t.contains(QStringLiteral("link"))) return Glyph::Link;
    if (t.contains(QStringLiteral("date")) || t.contains(QStringLiteral("time")))
        return Glyph::Calendar;
    if (t.contains(QStringLiteral("zoom in"))) return Glyph::ZoomIn;
    if (t.contains(QStringLiteral("zoom out"))) return Glyph::ZoomOut;
    if (t.contains(QStringLiteral("word count"))) return Glyph::WordCount;
    if (t.contains(QStringLiteral("style")) || t.contains(QStringLiteral("heading")) ||
        t.contains(QStringLiteral("title")) || t.contains(QStringLiteral("quote")))
        return Glyph::Style;
    if (t.contains(QStringLiteral("page break"))) return Glyph::PageBreak;
    if (t.contains(QStringLiteral("symbol"))) return Glyph::Symbol;
    if (t.contains(QStringLiteral("full screen")) || t.contains(QStringLiteral("fullscreen")))
        return Glyph::FullScreen;
    if (t == QStringLiteral("b") || t.contains(QStringLiteral("bold"))) return Glyph::Bold;
    if (t == QStringLiteral("i") || t.contains(QStringLiteral("italic"))) return Glyph::Italic;
    if (t == QStringLiteral("u") || t.contains(QStringLiteral("underline")))
        return Glyph::Underline;
    if (t.contains(QStringLiteral("left"))) return Glyph::AlignLeft;
    if (t.contains(QStringLiteral("center"))) return Glyph::AlignCenter;
    if (t.contains(QStringLiteral("right"))) return Glyph::AlignRight;
    if (t.contains(QStringLiteral("bullet"))) return Glyph::Bullets;
    if (t.contains(QStringLiteral("table"))) return Glyph::Table;
    if (t.contains(QStringLiteral("image"))) return Glyph::Image;
    if (t.contains(QStringLiteral("find")) || t.contains(QStringLiteral("replace")))
        return Glyph::Find;
    if (t.contains(QStringLiteral("spell"))) return Glyph::Spell;
    if (t.contains(QStringLiteral("run"))) return Glyph::Run;
    if (t.contains(QStringLiteral("schema")) || t.contains(QStringLiteral("refresh")))
        return Glyph::Schema;
    if (t.contains(QStringLiteral("delete"))) return Glyph::Delete;
    if (t.contains(QStringLiteral("add"))) return Glyph::Add;
    if (t.contains(QStringLiteral("text"))) return Glyph::Text;
    if (t.contains(QStringLiteral("select"))) return Glyph::Select;
    if (t.contains(QStringLiteral("rect"))) return Glyph::Rectangle;
    if (t.contains(QStringLiteral("ellipse"))) return Glyph::Ellipse;
    return Glyph::Document;
}

QPen pen(const QColor& color, qreal width = 1.6) {
    QPen p(color, width);
    p.setCapStyle(Qt::RoundCap);
    p.setJoinStyle(Qt::RoundJoin);
    return p;
}

void pageOutline(QPainter& p, const QColor& color) {
    QPainterPath path;
    path.moveTo(5.0, 3.0);
    path.lineTo(12.0, 3.0);
    path.lineTo(15.0, 6.0);
    path.lineTo(15.0, 17.0);
    path.lineTo(5.0, 17.0);
    path.closeSubpath();
    p.setPen(pen(color));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
    p.drawLine(QPointF(12.0, 3.0), QPointF(12.0, 6.0));
    p.drawLine(QPointF(12.0, 6.0), QPointF(15.0, 6.0));
}

void drawLabel(QPainter& p, const QString& text, const QFont& font, const QColor& color,
               const QRectF& rect = QRectF(0, 0, 20, 20)) {
    p.setPen(color);
    p.setFont(font);
    p.drawText(rect, Qt::AlignCenter, text);
}

void drawGlyph(QPainter& p, Glyph glyph) {
    p.setPen(pen(kAccent));
    switch (glyph) {
    case Glyph::New:
        pageOutline(p, kAccent);
        p.drawLine(QPointF(15.0, 13.5), QPointF(15.0, 18.0));
        p.drawLine(QPointF(12.75, 15.75), QPointF(17.25, 15.75));
        break;
    case Glyph::Open: {
        QPainterPath folder;
        folder.moveTo(3.0, 6.0);
        folder.lineTo(8.0, 6.0);
        folder.lineTo(9.5, 8.0);
        folder.lineTo(17.0, 8.0);
        folder.lineTo(17.0, 16.0);
        folder.lineTo(3.0, 16.0);
        folder.closeSubpath();
        p.setBrush(Qt::NoBrush);
        p.drawPath(folder);
        p.drawLine(QPointF(3.0, 9.5), QPointF(17.0, 9.5));
        break;
    }
    case Glyph::Save:
    case Glyph::SaveAs: {
        p.drawRoundedRect(QRectF(3.5, 3.5, 13.0, 13.0), 1.5, 1.5);
        p.drawRect(QRectF(6.5, 3.8, 7.0, 4.2));
        p.drawRect(QRectF(6.5, 11.5, 7.0, 5.0));
        if (glyph == Glyph::SaveAs) {
            p.setPen(pen(kMuted, 1.4));
            p.drawLine(QPointF(12.0, 17.0), QPointF(18.0, 11.0));
            p.drawLine(QPointF(18.0, 11.0), QPointF(19.0, 12.0));
        }
        break;
    }
    case Glyph::Print:
        p.drawRect(QRectF(5.5, 2.5, 9.0, 5.0));
        p.drawRoundedRect(QRectF(3.0, 7.0, 14.0, 7.0), 1.5, 1.5);
        p.drawRect(QRectF(6.0, 11.0, 8.0, 6.0));
        break;
    case Glyph::Pdf:
    case Glyph::Docx:
    case Glyph::Odt: {
        pageOutline(p, kAccent);
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(5);
        f.setBold(true);
        drawLabel(p, glyph == Glyph::Pdf ? QStringLiteral("PDF")
                    : glyph == Glyph::Docx ? QStringLiteral("W") : QStringLiteral("T"),
                  f, kAccent, QRectF(5.5, 9.0, 9.0, 6.0));
        break;
    }
    case Glyph::Import:
    case Glyph::Export: {
        const bool down = glyph == Glyph::Import;
        const qreal y1 = down ? 4.0 : 12.0;
        const qreal y2 = down ? 12.0 : 4.0;
        p.drawLine(QPointF(10.0, y1), QPointF(10.0, y2));
        p.drawLine(QPointF(6.5, down ? 8.5 : 7.5), QPointF(10.0, down ? 12.0 : 4.0));
        p.drawLine(QPointF(13.5, down ? 8.5 : 7.5), QPointF(10.0, down ? 12.0 : 4.0));
        p.setPen(pen(kMuted));
        p.drawLine(QPointF(4.0, 16.0), QPointF(16.0, 16.0));
        break;
    }
    case Glyph::Grid:
    case Glyph::Table:
        p.drawRect(QRectF(3.0, 4.0, 14.0, 12.0));
        p.drawLine(QPointF(3.0, 8.0), QPointF(17.0, 8.0));
        p.drawLine(QPointF(3.0, 12.0), QPointF(17.0, 12.0));
        p.drawLine(QPointF(8.0, 4.0), QPointF(8.0, 16.0));
        p.drawLine(QPointF(12.5, 4.0), QPointF(12.5, 16.0));
        break;
    case Glyph::Bold: {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(12);
        f.setBold(true);
        drawLabel(p, QStringLiteral("B"), f, kAccent);
        break;
    }
    case Glyph::Italic: {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(12);
        f.setItalic(true);
        drawLabel(p, QStringLiteral("I"), f, kAccent);
        break;
    }
    case Glyph::Underline: {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(12);
        drawLabel(p, QStringLiteral("U"), f, kAccent, QRectF(0, -1, 20, 20));
        p.drawLine(QPointF(6.0, 16.0), QPointF(14.0, 16.0));
        break;
    }
    case Glyph::AlignLeft:
    case Glyph::AlignCenter:
    case Glyph::AlignRight: {
        const qreal start = glyph == Glyph::AlignLeft ? 3.5
                            : glyph == Glyph::AlignRight ? 6.5 : 4.5;
        const qreal end = glyph == Glyph::AlignLeft ? 16.5
                          : glyph == Glyph::AlignRight ? 13.5 : 15.5;
        for (int i = 0; i < 4; ++i) {
            const qreal y = 5.0 + i * 3.4;
            const qreal s = (i % 2 == 0) ? start : start + 1.5;
            const qreal e = (i % 2 == 0) ? end : end - 1.5;
            p.drawLine(QPointF(s, y), QPointF(e, y));
        }
        break;
    }
    case Glyph::Bullets:
        for (int i = 0; i < 3; ++i) {
            const qreal y = 6.0 + i * 4.0;
            p.setBrush(kAccent);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(4.5, y), 1.0, 1.0);
            p.setPen(pen(kAccent));
            p.drawLine(QPointF(7.5, y), QPointF(17.0, y));
        }
        break;
    case Glyph::Image:
        p.drawRect(QRectF(3.0, 4.0, 14.0, 12.0));
        p.setBrush(kAccent);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(7.0, 8.0), 1.4, 1.4);
        p.setPen(pen(kAccent));
        p.drawPolyline(QPolygonF({QPointF(4.5, 14.5), QPointF(8.5, 10.0),
                                  QPointF(11.5, 13.0), QPointF(13.5, 11.0),
                                  QPointF(16.0, 14.5)}));
        break;
    case Glyph::Find:
        p.drawEllipse(QPointF(9.0, 9.0), 5.0, 5.0);
        p.drawLine(QPointF(12.8, 12.8), QPointF(17.0, 17.0));
        break;
    case Glyph::Spell: {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(7);
        f.setBold(true);
        drawLabel(p, QStringLiteral("ABC"), f, kAccent, QRectF(1, 0, 18, 14));
        p.drawLine(QPointF(7.0, 15.5), QPointF(9.0, 17.5));
        p.drawLine(QPointF(9.0, 17.5), QPointF(13.5, 12.5));
        break;
    }
    case Glyph::Run: {
        QPolygonF triangle({QPointF(6.0, 4.0), QPointF(16.0, 10.0), QPointF(6.0, 16.0)});
        p.setBrush(kAccent);
        p.drawPolygon(triangle);
        break;
    }
    case Glyph::Schema:
        p.drawRect(QRectF(3.0, 4.0, 14.0, 3.0));
        p.drawRect(QRectF(3.0, 9.0, 14.0, 3.0));
        p.drawRect(QRectF(3.0, 14.0, 14.0, 3.0));
        break;
    case Glyph::Delete:
        p.drawLine(QPointF(4.0, 6.0), QPointF(16.0, 6.0));
        p.drawLine(QPointF(8.0, 4.0), QPointF(12.0, 4.0));
        p.drawLine(QPointF(6.0, 6.0), QPointF(7.0, 17.0));
        p.drawLine(QPointF(14.0, 6.0), QPointF(13.0, 17.0));
        p.drawLine(QPointF(7.0, 17.0), QPointF(13.0, 17.0));
        p.drawLine(QPointF(9.5, 9.0), QPointF(9.5, 14.0));
        p.drawLine(QPointF(12.0, 9.0), QPointF(12.0, 14.0));
        break;
    case Glyph::Add:
        p.drawLine(QPointF(10.0, 4.0), QPointF(10.0, 16.0));
        p.drawLine(QPointF(4.0, 10.0), QPointF(16.0, 10.0));
        break;
    case Glyph::Text: {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(12);
        f.setBold(true);
        drawLabel(p, QStringLiteral("T"), f, kAccent);
        break;
    }
    case Glyph::Select: {
        QPainterPath cursor;
        cursor.moveTo(5.0, 3.5);
        cursor.lineTo(5.0, 16.0);
        cursor.lineTo(8.5, 12.5);
        cursor.lineTo(11.0, 17.0);
        cursor.lineTo(13.0, 16.0);
        cursor.lineTo(10.5, 11.5);
        cursor.lineTo(15.0, 11.0);
        cursor.closeSubpath();
        p.setBrush(kAccent);
        p.drawPath(cursor);
        break;
    }
    case Glyph::Rectangle:
        p.drawRect(QRectF(3.5, 5.0, 13.0, 10.0));
        break;
    case Glyph::Ellipse:
        p.drawEllipse(QRectF(3.5, 5.0, 13.0, 10.0));
        break;
    case Glyph::Undo:
    case Glyph::Redo: {
        const bool redo = glyph == Glyph::Redo;
        const qreal y = 12.0;
        QPainterPath arc;
        if (redo) {
            arc.moveTo(6.0, y);
            arc.cubicTo(7.0, 6.5, 14.0, 6.0, 16.0, 9.0);
        } else {
            arc.moveTo(14.0, y);
            arc.cubicTo(13.0, 6.5, 6.0, 6.0, 4.0, 9.0);
        }
        p.drawPath(arc);
        const qreal ax = redo ? 16.0 : 4.0;
        p.drawLine(QPointF(ax, 9.0), QPointF(ax + (redo ? -3.0 : 3.0), 6.5));
        p.drawLine(QPointF(ax, 9.0), QPointF(ax + (redo ? -3.5 : 3.5), 11.5));
        break;
    }
    case Glyph::Cut:
        p.drawEllipse(QPointF(5.5, 6.5), 1.8, 1.8);
        p.drawEllipse(QPointF(5.5, 13.5), 1.8, 1.8);
        p.drawLine(QPointF(7.0, 7.8), QPointF(16.0, 15.5));
        p.drawLine(QPointF(7.0, 12.2), QPointF(16.0, 4.5));
        break;
    case Glyph::Copy:
        p.drawRect(QRectF(4.0, 5.5, 9.0, 11.0));
        p.drawRect(QRectF(7.5, 3.0, 9.0, 11.0));
        break;
    case Glyph::Paste:
        p.drawRect(QRectF(5.0, 5.0, 10.0, 12.0));
        p.drawRect(QRectF(7.5, 3.0, 5.0, 3.0));
        p.setPen(pen(kMuted, 1.3));
        p.drawLine(QPointF(7.0, 9.0), QPointF(13.0, 9.0));
        p.drawLine(QPointF(7.0, 12.0), QPointF(13.0, 12.0));
        p.drawLine(QPointF(7.0, 15.0), QPointF(11.0, 15.0));
        break;
    case Glyph::Strike: {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(12);
        f.setBold(true);
        drawLabel(p, QStringLiteral("S"), f, kAccent);
        p.setPen(pen(kMuted, 1.2));
        p.drawLine(QPointF(4.0, 10.0), QPointF(16.0, 10.0));
        break;
    }
    case Glyph::Subscript:
    case Glyph::Superscript: {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(11);
        f.setBold(true);
        drawLabel(p, QStringLiteral("A"), f, kAccent, QRectF(3.0, 1.0, 10.0, 18.0));
        QFont small(QStringLiteral("Segoe UI"));
        small.setPixelSize(7);
        small.setBold(true);
        const bool sup = glyph == Glyph::Superscript;
        drawLabel(p, QStringLiteral("2"), small, kAccent,
                  QRectF(11.5, sup ? 1.5 : 11.0, 7.0, 8.0));
        break;
    }
    case Glyph::Justify:
        for (int i = 0; i < 4; ++i) {
            const qreal y = 5.0 + i * 3.4;
            p.drawLine(QPointF(3.5, y), QPointF(16.5, y));
        }
        break;
    case Glyph::Numbering:
        for (int i = 0; i < 3; ++i) {
            const qreal y = 6.0 + i * 4.0;
            QFont f(QStringLiteral("Segoe UI"));
            f.setPixelSize(5);
            drawLabel(p, QString::number(i + 1), f, kAccent, QRectF(2.0, y - 3.0, 4.0, 6.0));
            p.drawLine(QPointF(7.0, y), QPointF(17.0, y));
        }
        break;
    case Glyph::Indent:
    case Glyph::Outdent: {
        const bool out = glyph == Glyph::Outdent;
        for (int i = 0; i < 3; ++i) {
            const qreal y = 6.0 + i * 4.0;
            const qreal x = out ? 3.0 : 6.5;
            p.drawLine(QPointF(x, y), QPointF(17.0, y));
        }
        const qreal ax = out ? 5.0 : 10.5;
        p.drawLine(QPointF(ax, 15.0), QPointF(ax, 18.0));
        p.drawLine(QPointF(ax, 15.0), QPointF(ax + (out ? -2.0 : 2.0), 16.5));
        p.drawLine(QPointF(ax, 15.0), QPointF(ax + (out ? 2.0 : -2.0), 16.5));
        break;
    }
    case Glyph::LineSpacing:
        p.drawLine(QPointF(3.5, 6.0), QPointF(13.0, 6.0));
        p.drawLine(QPointF(3.5, 10.0), QPointF(13.0, 10.0));
        p.drawLine(QPointF(3.5, 14.0), QPointF(13.0, 14.0));
        p.drawLine(QPointF(16.0, 5.0), QPointF(16.0, 17.0));
        p.drawLine(QPointF(16.0, 5.0), QPointF(14.2, 7.0));
        p.drawLine(QPointF(16.0, 17.0), QPointF(17.8, 15.0));
        break;
    case Glyph::FontColor: {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(11);
        f.setBold(true);
        drawLabel(p, QStringLiteral("A"), f, kAccent, QRectF(4.0, 0.0, 12.0, 15.0));
        p.fillRect(QRectF(4.0, 15.5, 12.0, 2.5), QColor(QStringLiteral("#C43E1C")));
        break;
    }
    case Glyph::FontGrow:
    case Glyph::FontShrink: {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(10);
        f.setBold(true);
        drawLabel(p, QStringLiteral("A"), f, kAccent, QRectF(1.0, 2.0, 11.0, 16.0));
        p.setPen(pen(kMuted, 1.3));
        p.drawLine(QPointF(14.0, 8.0), QPointF(18.0, 8.0));
        if (glyph == Glyph::FontGrow) p.drawLine(QPointF(16.0, 6.0), QPointF(16.0, 10.0));
        break;
    }
    case Glyph::Highlight:
        p.setPen(pen(kMuted, 1.3));
        p.drawLine(QPointF(5.0, 16.0), QPointF(15.0, 16.0));
        p.setPen(pen(kAccent, 1.5));
        p.drawLine(QPointF(7.0, 15.0), QPointF(12.5, 4.0));
        p.drawLine(QPointF(12.5, 4.0), QPointF(16.0, 5.5));
        p.drawLine(QPointF(10.5, 13.0), QPointF(14.0, 14.5));
        break;
    case Glyph::ClearFormat: {
        QPolygonF eraser({QPointF(5.0, 14.0), QPointF(12.0, 4.0),
                          QPointF(16.0, 7.0), QPointF(9.0, 17.0)});
        p.save();
        p.setBrush(Qt::NoBrush);
        p.drawPolygon(eraser);
        p.drawLine(QPointF(8.0, 15.5), QPointF(13.0, 15.5));
        p.restore();
        break;
    }
    case Glyph::Link: {
        QPainterPath chainA;
        chainA.addRoundedRect(QRectF(3.0, 7.5, 8.0, 5.0), 2.5, 2.5);
        QPainterPath chainB;
        chainB.addRoundedRect(QRectF(9.0, 7.5, 8.0, 5.0), 2.5, 2.5);
        p.save();
        p.setBrush(Qt::NoBrush);
        p.drawPath(chainA);
        p.drawPath(chainB);
        p.restore();
        break;
    }
    case Glyph::Calendar:
        p.drawRect(QRectF(3.5, 5.0, 13.0, 12.0));
        p.drawLine(QPointF(3.5, 8.5), QPointF(16.5, 8.5));
        p.drawLine(QPointF(7.0, 3.0), QPointF(7.0, 6.0));
        p.drawLine(QPointF(13.0, 3.0), QPointF(13.0, 6.0));
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 3; ++j)
                p.drawPoint(QPointF(6.5 + j * 3.5, 11.5 + i * 2.5));
        break;
    case Glyph::ZoomIn:
    case Glyph::ZoomOut:
        p.drawEllipse(QPointF(8.5, 8.5), 4.8, 4.8);
        p.drawLine(QPointF(12.0, 12.0), QPointF(17.0, 17.0));
        p.drawLine(QPointF(6.0, 8.5), QPointF(11.0, 8.5));
        if (glyph == Glyph::ZoomIn) p.drawLine(QPointF(8.5, 6.0), QPointF(8.5, 11.0));
        break;
    case Glyph::WordCount: {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(7);
        f.setBold(true);
        drawLabel(p, QStringLiteral("123"), f, kAccent, QRectF(1.0, 3.0, 18.0, 7.0));
        drawLabel(p, QStringLiteral("ABC"), f, kAccent, QRectF(1.0, 10.0, 18.0, 7.0));
        break;
    }
    case Glyph::Style: {
        QFont f(QStringLiteral("Segoe UI"));
        f.setPixelSize(11);
        f.setBold(true);
        drawLabel(p, QStringLiteral("Aa"), f, kAccent, QRectF(0.0, 1.0, 19.0, 17.0));
        break;
    }
    case Glyph::PageBreak:
        p.drawLine(QPointF(3.0, 4.0), QPointF(17.0, 4.0));
        p.drawLine(QPointF(3.0, 16.0), QPointF(17.0, 16.0));
        for (int i = 0; i < 4; ++i)
            p.drawLine(QPointF(3.0 + i * 4.0, 10.0), QPointF(5.5 + i * 4.0, 10.0));
        break;
    case Glyph::Symbol: {
        QFont f(QStringLiteral("Segoe UI Symbol"));
        f.setPixelSize(13);
        drawLabel(p, QStringLiteral("\u03A9"), f, kAccent);
        break;
    }
    case Glyph::FullScreen:
        p.drawLine(QPointF(3.5, 8.0), QPointF(3.5, 4.0));
        p.drawLine(QPointF(3.5, 4.0), QPointF(7.5, 4.0));
        p.drawLine(QPointF(12.5, 4.0), QPointF(16.5, 4.0));
        p.drawLine(QPointF(16.5, 4.0), QPointF(16.5, 8.0));
        p.drawLine(QPointF(3.5, 12.0), QPointF(3.5, 16.0));
        p.drawLine(QPointF(3.5, 16.0), QPointF(7.5, 16.0));
        p.drawLine(QPointF(12.5, 16.0), QPointF(16.5, 16.0));
        p.drawLine(QPointF(16.5, 16.0), QPointF(16.5, 12.0));
        break;
    case Glyph::Document:
        pageOutline(p, kAccent);
        p.setPen(pen(kMuted, 1.3));
        p.drawLine(QPointF(7.5, 9.0), QPointF(13.0, 9.0));
        p.drawLine(QPointF(7.5, 12.0), QPointF(13.0, 12.0));
        p.drawLine(QPointF(7.5, 15.0), QPointF(11.0, 15.0));
        break;
    }
}

QIcon buildIcon(Glyph glyph) {
    QPixmap pm(40, 40);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(2.0, 2.0);
    p.setBrush(Qt::NoBrush);
    drawGlyph(p, glyph);
    p.end();
    pm.setDevicePixelRatio(2.0);
    return QIcon(pm);
}

} // namespace

QIcon commandIcon(const QString& label) {
    static QHash<int, QIcon> cache;
    const int key = static_cast<int>(glyphFor(label));
    const auto it = cache.constFind(key);
    if (it != cache.constEnd()) return it.value();
    const QIcon icon = buildIcon(static_cast<Glyph>(key));
    cache.insert(key, icon);
    return icon;
}

} // namespace towel::ui
