#include "towelcommon/app_window.h"
#include "towelcommon/ribbon.h"
#include "toweloffice.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QDateTime>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFontComboBox>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPageSetupDialog>
#include <QPlainTextEdit>
#include <QPrinter>
#include <QPrintDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFragment>
#include <QTextImageFormat>
#include <QTextList>
#include <QTextListFormat>
#include <QTextTable>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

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

        auto* canvas = new QWidget(this);
        canvas->setObjectName(QStringLiteral("writerCanvas"));
        auto* canvasLayout = new QVBoxLayout(canvas);
        canvasLayout->setContentsMargins(26, 18, 26, 18);

        auto* page = new QFrame(canvas);
        page->setObjectName(QStringLiteral("writerPage"));
        page->setMaximumWidth(940);
        auto* pageLayout = new QVBoxLayout(page);
        pageLayout->setContentsMargins(0, 0, 0, 0);
        pageLayout->setSpacing(0);

        auto* shadow = new QGraphicsDropShadowEffect(page);
        shadow->setBlurRadius(22);
        shadow->setOffset(0, 3);
        shadow->setColor(QColor(0, 0, 0, 45));
        page->setGraphicsEffect(shadow);

        m_edit = new QTextEdit(page);
        m_edit->setObjectName(QStringLiteral("writerEditor"));
        m_edit->setFrameShape(QFrame::NoFrame);
        m_edit->setAcceptRichText(true);
        m_edit->setPlaceholderText(QStringLiteral("Start writing..."));
        m_edit->setAccessibleName(QStringLiteral("Writer document editor"));
        pageLayout->addWidget(m_edit);
        canvasLayout->addWidget(page, 1, Qt::AlignHCenter);
        setCentralWidget(canvas);

        m_statusInfo = new QLabel(this);
        m_statusInfo->setObjectName(QStringLiteral("muted"));
        m_statusZoom = new QLabel(QStringLiteral("100%"), this);
        m_statusZoom->setObjectName(QStringLiteral("muted"));
        m_statusZoom->setMinimumWidth(44);
        m_statusZoom->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        statusBar()->addPermanentWidget(m_statusInfo);
        statusBar()->addPermanentWidget(m_statusZoom);

        m_autosave.setInterval(30000);
        connect(&m_autosave, &QTimer::timeout, this, [this]() { autosave(); });
        connect(m_edit, &QTextEdit::textChanged, this, [this]() {
            m_dirty = true;
            updateCounts();
        });
        connect(m_edit, &QTextEdit::cursorPositionChanged, this, [this]() { syncFormatButtons(); });
        connect(m_edit, &QTextEdit::undoAvailable, this, [this](bool available) {
            if (m_undo) m_undo->setEnabled(available);
        });
        connect(m_edit, &QTextEdit::redoAvailable, this, [this](bool available) {
            if (m_redo) m_redo->setEnabled(available);
        });
        connect(m_edit, &QTextEdit::copyAvailable, this, [this](bool available) {
            if (m_cut) m_cut->setEnabled(available);
            if (m_copy) m_copy->setEnabled(available);
        });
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
    QAction* m_strike = nullptr;
    QAction* m_subscript = nullptr;
    QAction* m_superscript = nullptr;
    QAction* m_alignLeft = nullptr;
    QAction* m_alignCenter = nullptr;
    QAction* m_alignRight = nullptr;
    QAction* m_alignJustify = nullptr;
    QAction* m_bullets = nullptr;
    QAction* m_numbering = nullptr;
    QAction* m_undo = nullptr;
    QAction* m_redo = nullptr;
    QAction* m_cut = nullptr;
    QAction* m_copy = nullptr;
    QAction* m_fullScreen = nullptr;
    QComboBox* m_size = nullptr;
    QFontComboBox* m_font = nullptr;
    QComboBox* m_style = nullptr;
    QComboBox* m_lineSpacing = nullptr;
    QLabel* m_statusInfo = nullptr;
    QLabel* m_statusZoom = nullptr;
    int m_zoomSteps = 0;
    int m_zoomPoints = 0;
    QPrinter m_printer{QPrinter::HighResolution};

    // ---------------------------------------------------------------- ribbon
    void buildToolbar() {
        auto* ribbon = new towel::ui::Ribbon(this);

        // ------------------------------------------------------------- File
        auto* filePage = ribbon->addPage(QStringLiteral("File"));
        auto* fileGroup = filePage->addGroup(QStringLiteral("File"));
        auto* aNew = fileGroup->addLargeAction(QStringLiteral("New"));
        auto* aOpen = fileGroup->addLargeAction(QStringLiteral("Open"));
        auto* aSave = fileGroup->addLargeAction(QStringLiteral("Save"));
        auto* aSaveAs = fileGroup->addLargeAction(QStringLiteral("Save As"));
        connect(aNew, &QAction::triggered, this, [this]() { newDoc(); });
        connect(aOpen, &QAction::triggered, this, [this]() { openDoc(); });
        connect(aSave, &QAction::triggered, this, [this]() { saveDoc(false); });
        connect(aSaveAs, &QAction::triggered, this, [this]() { saveDoc(true); });

        auto* transferGroup = filePage->addGroup(QStringLiteral("Import & Export"));
        auto* aImportDocx = transferGroup->addSmallAction(QStringLiteral("Import DOCX"));
        auto* aImportOdt = transferGroup->addSmallAction(QStringLiteral("Import ODT"));
        auto* aExportDocx = transferGroup->addSmallAction(QStringLiteral("Export DOCX"));
        auto* aExportOdt = transferGroup->addSmallAction(QStringLiteral("Export ODT"));
        auto* aExportPdf = transferGroup->addSmallAction(QStringLiteral("Export PDF"));
        connect(aImportDocx, &QAction::triggered, this, [this]() { importDocx(); });
        connect(aImportOdt, &QAction::triggered, this, [this]() { importOdt(); });
        connect(aExportDocx, &QAction::triggered, this, [this]() { exportDocx(); });
        connect(aExportOdt, &QAction::triggered, this, [this]() { exportOdt(); });
        connect(aExportPdf, &QAction::triggered, this, [this]() { exportPdf(); });

        auto* printGroup = filePage->addGroup(QStringLiteral("Print"));
        auto* aPrint = printGroup->addLargeAction(QStringLiteral("Print"));
        auto* aPageSetup = printGroup->addSmallAction(QStringLiteral("Page Setup"));
        connect(aPrint, &QAction::triggered, this, [this]() { printDoc(); });
        connect(aPageSetup, &QAction::triggered, this, [this]() { pageSetup(); });

        // ------------------------------------------------------------- Home
        auto* home = ribbon->addPage(QStringLiteral("Home"));

        auto* clipboard = home->addGroup(QStringLiteral("Clipboard"));
        auto* aPaste = clipboard->addLargeAction(QStringLiteral("Paste"));
        m_cut = clipboard->addSmallAction(QStringLiteral("Cut"));
        m_copy = clipboard->addSmallAction(QStringLiteral("Copy"));
        m_undo = clipboard->addSmallAction(QStringLiteral("Undo"));
        m_redo = clipboard->addSmallAction(QStringLiteral("Redo"));
        connect(aPaste, &QAction::triggered, this, [this]() { m_edit->paste(); });
        connect(m_cut, &QAction::triggered, this, [this]() { m_edit->cut(); });
        connect(m_copy, &QAction::triggered, this, [this]() { m_edit->copy(); });
        connect(m_undo, &QAction::triggered, this, [this]() { m_edit->undo(); });
        connect(m_redo, &QAction::triggered, this, [this]() { m_edit->redo(); });

        auto* fontGroup = home->addGroup(QStringLiteral("Font"));
        m_font = new QFontComboBox(fontGroup);
        m_font->setMinimumWidth(150);
        m_font->setMaximumWidth(200);
        m_font->setToolTip(QStringLiteral("Font family"));
        fontGroup->addWidget(m_font);

        m_size = new QComboBox(fontGroup);
        m_size->setEditable(true);
        m_size->setFixedWidth(64);
        for (int s : {8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 32, 36, 48, 60, 72})
            m_size->addItem(QString::number(s), s);
        m_size->setCurrentText(QStringLiteral("11"));
        m_size->setToolTip(QStringLiteral("Font size"));
        fontGroup->addWidget(m_size);

        auto applySize = [this]() {
            bool ok = false;
            const int pt = m_size->currentText().toInt(&ok);
            if (ok && pt >= 4 && pt <= 200) {
                QTextCharFormat fmt;
                fmt.setFontPointSize(pt);
                mergeFormat(fmt);
            }
        };
        connect(m_font, &QFontComboBox::currentFontChanged, this, [this](const QFont& f) {
            if (!m_edit) return;
            QTextCharFormat fmt;
            fmt.setFontFamilies(QStringList{f.family()});
            mergeFormat(fmt);
        });
        connect(m_size, &QComboBox::textActivated, this, [applySize](const QString&) { applySize(); });
        connect(m_size->lineEdit(), &QLineEdit::editingFinished, this, applySize);

        m_bold = fontGroup->addSmallAction(QStringLiteral("Bold"));
        m_bold->setCheckable(true);
        m_bold->setShortcut(QKeySequence::Bold);
        m_bold->setToolTip(QStringLiteral("Bold (Ctrl+B)"));
        m_italic = fontGroup->addSmallAction(QStringLiteral("Italic"));
        m_italic->setCheckable(true);
        m_italic->setShortcut(QKeySequence::Italic);
        m_italic->setToolTip(QStringLiteral("Italic (Ctrl+I)"));
        m_underline = fontGroup->addSmallAction(QStringLiteral("Underline"));
        m_underline->setCheckable(true);
        m_underline->setShortcut(QKeySequence::Underline);
        m_underline->setToolTip(QStringLiteral("Underline (Ctrl+U)"));
        m_strike = fontGroup->addSmallAction(QStringLiteral("Strikethrough"));
        m_strike->setCheckable(true);
        m_subscript = fontGroup->addSmallAction(QStringLiteral("Subscript"));
        m_subscript->setCheckable(true);
        m_superscript = fontGroup->addSmallAction(QStringLiteral("Superscript"));
        m_superscript->setCheckable(true);
        auto* aTextColor = fontGroup->addSmallAction(QStringLiteral("Text Color"));
        auto* aHighlight = fontGroup->addSmallAction(QStringLiteral("Highlight"));
        auto* aClearFormat = fontGroup->addSmallAction(QStringLiteral("Clear Formatting"));
        auto* aGrowFont = fontGroup->addSmallAction(QStringLiteral("Grow Font"));
        auto* aShrinkFont = fontGroup->addSmallAction(QStringLiteral("Shrink Font"));
        connect(m_bold, &QAction::triggered, this, [this](bool on) { setBold(on); });
        connect(m_italic, &QAction::triggered, this, [this](bool on) { setItalic(on); });
        connect(m_underline, &QAction::triggered, this, [this](bool on) { setUnderline(on); });
        connect(m_strike, &QAction::triggered, this, [this](bool on) { setStrike(on); });
        connect(m_subscript, &QAction::triggered, this, [this](bool on) { setScript(on, false); });
        connect(m_superscript, &QAction::triggered, this, [this](bool on) { setScript(on, true); });
        connect(aTextColor, &QAction::triggered, this, [this]() { setTextColor(); });
        connect(aHighlight, &QAction::triggered, this, [this]() { setHighlight(); });
        connect(aClearFormat, &QAction::triggered, this, [this]() { clearFormat(); });
        connect(aGrowFont, &QAction::triggered, this, [this]() { adjustFontSize(1); });
        connect(aShrinkFont, &QAction::triggered, this, [this]() { adjustFontSize(-1); });

        auto* paragraphGroup = home->addGroup(QStringLiteral("Paragraph"));
        m_lineSpacing = new QComboBox(paragraphGroup);
        m_lineSpacing->setFixedWidth(70);
        m_lineSpacing->addItem(QStringLiteral("1.0"), 1.0);
        m_lineSpacing->addItem(QStringLiteral("1.15"), 1.15);
        m_lineSpacing->addItem(QStringLiteral("1.5"), 1.5);
        m_lineSpacing->addItem(QStringLiteral("2.0"), 2.0);
        m_lineSpacing->setToolTip(QStringLiteral("Line spacing"));
        paragraphGroup->addWidget(m_lineSpacing);
        auto applySpacing = [this]() {
            bool ok = false;
            const double factor = m_lineSpacing->currentData().toDouble(&ok);
            if (ok) setLineSpacing(factor);
        };
        connect(m_lineSpacing, &QComboBox::textActivated,
                this, [applySpacing](const QString&) { applySpacing(); });

        m_bullets = paragraphGroup->addSmallAction(QStringLiteral("Bullets"));
        m_bullets->setCheckable(true);
        m_numbering = paragraphGroup->addSmallAction(QStringLiteral("Numbering"));
        m_numbering->setCheckable(true);
        m_alignLeft = paragraphGroup->addSmallAction(QStringLiteral("Align Left"));
        m_alignCenter = paragraphGroup->addSmallAction(QStringLiteral("Center"));
        m_alignRight = paragraphGroup->addSmallAction(QStringLiteral("Align Right"));
        m_alignJustify = paragraphGroup->addSmallAction(QStringLiteral("Justify"));
        m_alignLeft->setCheckable(true);
        m_alignCenter->setCheckable(true);
        m_alignRight->setCheckable(true);
        m_alignJustify->setCheckable(true);
        auto* aIndent = paragraphGroup->addSmallAction(QStringLiteral("Indent"));
        auto* aOutdent = paragraphGroup->addSmallAction(QStringLiteral("Outdent"));
        connect(m_bullets, &QAction::triggered, this, [this](bool on) {
            toggleList(QTextListFormat::ListDisc, on);
        });
        connect(m_numbering, &QAction::triggered, this, [this](bool on) {
            toggleList(QTextListFormat::ListDecimal, on);
        });
        connect(m_alignLeft, &QAction::triggered, this, [this]() { align(Qt::AlignLeft); });
        connect(m_alignCenter, &QAction::triggered, this, [this]() { align(Qt::AlignHCenter); });
        connect(m_alignRight, &QAction::triggered, this, [this]() { align(Qt::AlignRight); });
        connect(m_alignJustify, &QAction::triggered, this, [this]() { align(Qt::AlignJustify); });
        connect(aIndent, &QAction::triggered, this, [this]() { changeIndent(36); });
        connect(aOutdent, &QAction::triggered, this, [this]() { changeIndent(-36); });

        auto* styleGroup = home->addGroup(QStringLiteral("Styles"));
        m_style = new QComboBox(styleGroup);
        m_style->setMinimumWidth(132);
        m_style->addItems({QStringLiteral("Normal"), QStringLiteral("Title"),
                           QStringLiteral("Heading 1"), QStringLiteral("Heading 2"),
                           QStringLiteral("Quote")});
        m_style->setToolTip(QStringLiteral("Paragraph style"));
        styleGroup->addWidget(m_style);
        connect(m_style, &QComboBox::textActivated, this, [this](const QString& name) {
            applyStyle(name);
        });

        auto* editingGroup = home->addGroup(QStringLiteral("Editing"));
        auto* aFind = editingGroup->addSmallAction(QStringLiteral("Find/Replace"));
        auto* aSpell = editingGroup->addSmallAction(QStringLiteral("Spell Check"));
        auto* aWordCount = editingGroup->addSmallAction(QStringLiteral("Word Count"));
        auto* aSelectAll = editingGroup->addSmallAction(QStringLiteral("Select All"));
        connect(aFind, &QAction::triggered, this, [this]() { showFindReplace(); });
        connect(aSpell, &QAction::triggered, this, [this]() { spellCheck(); });
        connect(aWordCount, &QAction::triggered, this, [this]() { showWordCount(); });
        connect(aSelectAll, &QAction::triggered, this, [this]() { m_edit->selectAll(); });

        // ----------------------------------------------------------- Insert
        auto* insertPage = ribbon->addPage(QStringLiteral("Insert"));
        auto* objectGroup = insertPage->addGroup(QStringLiteral("Tables & Images"));
        auto* aTable = objectGroup->addLargeAction(QStringLiteral("Table"));
        auto* aImage = objectGroup->addLargeAction(QStringLiteral("Image"));
        connect(aTable, &QAction::triggered, this, [this]() { insertTable(); });
        connect(aImage, &QAction::triggered, this, [this]() { insertImage(); });

        auto* itemGroup = insertPage->addGroup(QStringLiteral("Text"));
        auto* aLink = itemGroup->addSmallAction(QStringLiteral("Link"));
        auto* aDate = itemGroup->addSmallAction(QStringLiteral("Date & Time"));
        auto* aSymbol = itemGroup->addSmallAction(QStringLiteral("Symbol"));
        auto* aBreak = itemGroup->addSmallAction(QStringLiteral("Page Break"));
        auto* aRule = itemGroup->addSmallAction(QStringLiteral("Horizontal Rule"));
        connect(aLink, &QAction::triggered, this, [this]() { insertLink(); });
        connect(aDate, &QAction::triggered, this, [this]() { insertDateTime(); });
        connect(aSymbol, &QAction::triggered, this, [this]() { insertSymbol(); });
        connect(aBreak, &QAction::triggered, this, [this]() { insertPageBreak(); });
        connect(aRule, &QAction::triggered, this, [this]() { insertHorizontalRule(); });

        // ----------------------------------------------------------- Layout
        auto* layoutPage = ribbon->addPage(QStringLiteral("Layout"));
        auto* pageGroup = layoutPage->addGroup(QStringLiteral("Page"));
        auto* aSetup = pageGroup->addLargeAction(QStringLiteral("Page Setup"));
        connect(aSetup, &QAction::triggered, this, [this]() { pageSetup(); });

        auto* spacingGroup = layoutPage->addGroup(QStringLiteral("Spacing"));
        auto* aSingle = spacingGroup->addSmallAction(QStringLiteral("Single Spacing"));
        auto* aOneHalf = spacingGroup->addSmallAction(QStringLiteral("1.5 Spacing"));
        auto* aDouble = spacingGroup->addSmallAction(QStringLiteral("Double Spacing"));
        connect(aSingle, &QAction::triggered, this, [this]() { setLineSpacing(1.0); });
        connect(aOneHalf, &QAction::triggered, this, [this]() { setLineSpacing(1.5); });
        connect(aDouble, &QAction::triggered, this, [this]() { setLineSpacing(2.0); });

        auto* indentGroup = layoutPage->addGroup(QStringLiteral("Indent"));
        auto* aLayoutIndent = indentGroup->addSmallAction(QStringLiteral("Indent"));
        auto* aLayoutOutdent = indentGroup->addSmallAction(QStringLiteral("Outdent"));
        connect(aLayoutIndent, &QAction::triggered, this, [this]() { changeIndent(36); });
        connect(aLayoutOutdent, &QAction::triggered, this, [this]() { changeIndent(-36); });

        // ----------------------------------------------------------- Review
        auto* reviewPage = ribbon->addPage(QStringLiteral("Review"));
        auto* proofGroup = reviewPage->addGroup(QStringLiteral("Proofing"));
        auto* aReviewSpell = proofGroup->addLargeAction(QStringLiteral("Spell Check"));
        auto* aReviewFind = proofGroup->addLargeAction(QStringLiteral("Find/Replace"));
        connect(aReviewSpell, &QAction::triggered, this, [this]() { spellCheck(); });
        connect(aReviewFind, &QAction::triggered, this, [this]() { showFindReplace(); });

        auto* countGroup = reviewPage->addGroup(QStringLiteral("Statistics"));
        auto* aReviewCount = countGroup->addSmallAction(QStringLiteral("Word Count"));
        auto* aReviewSelect = countGroup->addSmallAction(QStringLiteral("Select All"));
        connect(aReviewCount, &QAction::triggered, this, [this]() { showWordCount(); });
        connect(aReviewSelect, &QAction::triggered, this, [this]() { m_edit->selectAll(); });

        // ------------------------------------------------------------- View
        auto* viewPage = ribbon->addPage(QStringLiteral("View"));
        auto* zoomGroup = viewPage->addGroup(QStringLiteral("Zoom"));
        auto* aZoomIn = zoomGroup->addLargeAction(QStringLiteral("Zoom In"));
        auto* aZoomOut = zoomGroup->addLargeAction(QStringLiteral("Zoom Out"));
        auto* aZoomReset = zoomGroup->addSmallAction(QStringLiteral("Reset Zoom"));
        connect(aZoomIn, &QAction::triggered, this, [this]() { zoomBy(1); });
        connect(aZoomOut, &QAction::triggered, this, [this]() { zoomBy(-1); });
        connect(aZoomReset, &QAction::triggered, this, [this]() { zoomReset(); });

        auto* windowGroup = viewPage->addGroup(QStringLiteral("Window"));
        m_fullScreen = windowGroup->addSmallAction(QStringLiteral("Full Screen"));
        m_fullScreen->setCheckable(true);
        connect(m_fullScreen, &QAction::toggled, this, [this](bool on) {
            if (on) showFullScreen();
            else showNormal();
        });

        // ------------------------------------------------------ Quick access
        ribbon->addQuickAction(aSave);
        ribbon->addQuickSeparator();
        ribbon->addQuickAction(m_undo);
        ribbon->addQuickAction(m_redo);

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

    void setStrike(bool on) {
        QTextCharFormat f;
        f.setFontStrikeOut(on);
        mergeFormat(f);
    }

    void setScript(bool on, bool superscript) {
        QTextCharFormat f;
        f.setVerticalAlignment(on ? (superscript ? QTextCharFormat::AlignSuperScript
                                                 : QTextCharFormat::AlignSubScript)
                                  : QTextCharFormat::AlignNormal);
        mergeFormat(f);
    }

    void setTextColor() {
        if (!m_edit) return;
        const QColor initial = m_edit->currentCharFormat().foreground().color();
        const QColor color = QColorDialog::getColor(initial, this, QStringLiteral("Text color"));
        if (!color.isValid()) return;
        QTextCharFormat f;
        f.setForeground(color);
        mergeFormat(f);
    }

    void setHighlight() {
        if (!m_edit) return;
        const QColor color = QColorDialog::getColor(QColor(QStringLiteral("#FFF2A8")), this,
                                                    QStringLiteral("Highlight color"));
        if (!color.isValid()) return;
        QTextCharFormat f;
        f.setBackground(color);
        mergeFormat(f);
    }

    void clearFormat() {
        if (!m_edit) return;
        QTextCharFormat f;
        f.setFontWeight(QFont::Normal);
        f.setFontItalic(false);
        f.setFontUnderline(false);
        f.setFontStrikeOut(false);
        f.setVerticalAlignment(QTextCharFormat::AlignNormal);
        f.setForeground(QBrush());
        f.setBackground(QBrush());
        f.setFontPointSize(11);
        mergeFormat(f);
        m_edit->setAlignment(Qt::AlignLeft);
        syncFormatButtons();
    }

    void adjustFontSize(int delta) {
        if (!m_edit) return;
        const QTextCharFormat f = m_edit->currentCharFormat();
        const qreal current = f.fontPointSize() > 0 ? f.fontPointSize() : 11.0;
        qreal next = current + (delta > 0 ? (current < 12 ? 1 : 2) : (current <= 12 ? 1 : 2));
        next = qBound<qreal>(4.0, next, 200.0);
        QTextCharFormat nf;
        nf.setFontPointSize(next);
        mergeFormat(nf);
        m_size->setCurrentText(QString::number(static_cast<int>(next)));
    }

    void setLineSpacing(double factor) {
        if (!m_edit) return;
        QTextCursor c = m_edit->textCursor();
        QTextBlockFormat bf = c.blockFormat();
        bf.setLineHeight(factor * 100.0, QTextBlockFormat::ProportionalHeight);
        c.mergeBlockFormat(bf);
        m_edit->setFocus();
    }

    void changeIndent(int delta) {
        if (!m_edit) return;
        QTextCursor c = m_edit->textCursor();
        QTextBlockFormat bf = c.blockFormat();
        bf.setLeftMargin(qMax<qreal>(0.0, bf.leftMargin() + delta));
        c.mergeBlockFormat(bf);
        m_edit->setFocus();
    }

    void toggleList(QTextListFormat::Style style, bool on) {
        if (!m_edit) return;
        QTextCursor c = m_edit->textCursor();
        if (on) {
            QTextListFormat lf;
            lf.setStyle(style);
            lf.setIndent(1);
            c.createList(lf);
        } else {
            QTextBlockFormat bf = c.blockFormat();
            bf.setObjectIndex(-1);
            bf.setIndent(0);
            c.setBlockFormat(bf);
        }
        m_edit->setFocus();
    }

    void applyStyle(const QString& name) {
        if (!m_edit) return;
        QTextCursor c = m_edit->textCursor();
        c.beginEditBlock();

        QTextBlockFormat block;
        QTextCharFormat chars;
        const QFont baseFont = m_edit->font();

        if (name == QStringLiteral("Title")) {
            chars.setFontFamilies(QStringList{baseFont.family()});
            chars.setFontPointSize(28);
            chars.setFontWeight(QFont::Bold);
            block.setAlignment(Qt::AlignHCenter);
            block.setTopMargin(6);
            block.setBottomMargin(10);
        } else if (name == QStringLiteral("Heading 1")) {
            chars.setFontPointSize(20);
            chars.setFontWeight(QFont::Bold);
            block.setTopMargin(12);
            block.setBottomMargin(6);
        } else if (name == QStringLiteral("Heading 2")) {
            chars.setFontPointSize(15);
            chars.setFontWeight(QFont::Bold);
            block.setTopMargin(10);
            block.setBottomMargin(4);
        } else if (name == QStringLiteral("Quote")) {
            chars.setFontItalic(true);
            block.setLeftMargin(36);
            block.setRightMargin(24);
            block.setTopMargin(6);
            block.setBottomMargin(6);
        } else {
            chars.setFontPointSize(11);
            chars.setFontWeight(QFont::Normal);
            chars.setFontItalic(false);
            block.setAlignment(Qt::AlignLeft);
            block.setLeftMargin(0);
            block.setRightMargin(0);
            block.setTopMargin(0);
            block.setBottomMargin(0);
        }

        c.select(QTextCursor::BlockUnderCursor);
        c.mergeBlockFormat(block);
        c.mergeCharFormat(chars);
        c.endEditBlock();
        m_edit->setFocus();
        syncFormatButtons();
    }

    void insertLink() {
        if (!m_edit) return;
        bool ok = false;
        const QString url = QInputDialog::getText(this, QStringLiteral("Insert link"),
                                                  QStringLiteral("Address:"), QLineEdit::Normal,
                                                  QStringLiteral("https://"), &ok);
        if (!ok || url.trimmed().isEmpty()) return;
        bool textOk = false;
        const QString label = QInputDialog::getText(this, QStringLiteral("Insert link"),
                                                    QStringLiteral("Text:"), QLineEdit::Normal,
                                                    url, &textOk);
        if (!textOk) return;
        QTextCursor c = m_edit->textCursor();
        QTextCharFormat f;
        f.setAnchor(true);
        f.setAnchorHref(url.trimmed());
        f.setForeground(QColor(QStringLiteral("#0F6CBD")));
        f.setFontUnderline(true);
        c.insertText(label.isEmpty() ? url : label, f);
        m_edit->setFocus();
    }

    void insertDateTime() {
        if (!m_edit) return;
        const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
        m_edit->textCursor().insertText(stamp);
        m_edit->setFocus();
    }

    void insertSymbol() {
        if (!m_edit) return;
        const QStringList symbols = {
            QStringLiteral("\u00A9"), QStringLiteral("\u00AE"), QStringLiteral("\u2122"),
            QStringLiteral("\u2022"), QStringLiteral("\u2013"), QStringLiteral("\u2014"),
            QStringLiteral("\u201C"), QStringLiteral("\u201D"), QStringLiteral("\u20AC"),
            QStringLiteral("\u00B0"), QStringLiteral("\u00B1"), QStringLiteral("\u03A9"),
            QStringLiteral("\u2192"), QStringLiteral("\u2713"), QStringLiteral("\u221E")};
        bool ok = false;
        const QString choice = QInputDialog::getItem(this, QStringLiteral("Insert symbol"),
                                                     QStringLiteral("Symbol:"), symbols, 0, false, &ok);
        if (!ok || choice.isEmpty()) return;
        m_edit->textCursor().insertText(choice);
        m_edit->setFocus();
    }

    void insertPageBreak() {
        if (!m_edit) return;
        QTextCursor c = m_edit->textCursor();
        QTextBlockFormat bf;
        bf.setPageBreakPolicy(QTextFormat::PageBreak_AlwaysBefore);
        c.insertBlock(bf);
        m_edit->setFocus();
    }

    void insertHorizontalRule() {
        if (!m_edit) return;
        QTextCursor c = m_edit->textCursor();
        c.insertHtml(QStringLiteral("<hr/>"));
        m_edit->setFocus();
    }

    void pageSetup() {
        QPageSetupDialog dlg(&m_printer, this);
        if (dlg.exec() == QDialog::Accepted)
            statusBar()->showMessage(QStringLiteral("Page settings updated."), 3000);
    }

    void zoomBy(int direction) {
        if (!m_edit) return;
        m_zoomPoints += direction;
        m_edit->zoomIn(direction);
        if (m_statusZoom) {
            const double base = 11.0;
            const int percent = qRound((base + m_zoomPoints) / base * 100.0);
            m_statusZoom->setText(QStringLiteral("%1%").arg(percent));
        }
    }

    void zoomReset() {
        if (m_edit && m_zoomPoints != 0) m_edit->zoomIn(-m_zoomPoints);
        m_zoomPoints = 0;
        if (m_statusZoom) m_statusZoom->setText(QStringLiteral("100%"));
    }

    void showWordCount() {
        QString text = m_edit ? m_edit->toPlainText() : QString();
        const int chars = static_cast<int>(text.size());
        const int charsNoSpaces = static_cast<int>(text.remove(QRegularExpression(QStringLiteral("\\s"))).size());
        const int words = static_cast<int>(text.split(QRegularExpression(QStringLiteral("\\s+")),
                                                     Qt::SkipEmptyParts).size());
        const int paragraphs = m_edit ? m_edit->document()->blockCount() : 0;
        QMessageBox::information(this, QStringLiteral("Word Count"),
            QStringLiteral("Words: %1\nCharacters (no spaces): %2\nCharacters: %3\nParagraphs: %4")
                .arg(words).arg(charsNoSpaces).arg(chars).arg(paragraphs));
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
        if (m_bold) m_bold->setChecked(f.fontWeight() >= QFont::Bold);
        if (m_italic) m_italic->setChecked(f.fontItalic());
        if (m_underline) m_underline->setChecked(f.fontUnderline());
        if (m_strike) m_strike->setChecked(f.fontStrikeOut());
        if (m_subscript) m_subscript->setChecked(f.verticalAlignment() == QTextCharFormat::AlignSubScript);
        if (m_superscript) m_superscript->setChecked(f.verticalAlignment() == QTextCharFormat::AlignSuperScript);
        if (f.fontPointSize() > 0 && m_size)
            m_size->setCurrentText(QString::number(static_cast<int>(f.fontPointSize())));
        const QStringList families = f.fontFamilies().toStringList();
        if (!families.isEmpty() && m_font)
            m_font->setCurrentFont(QFont(families.first()));
        const Qt::Alignment a = m_edit->alignment();
        if (m_alignLeft) m_alignLeft->setChecked(a & Qt::AlignLeft);
        if (m_alignCenter) m_alignCenter->setChecked(a & Qt::AlignHCenter);
        if (m_alignRight) m_alignRight->setChecked(a & Qt::AlignRight);
        if (m_alignJustify) m_alignJustify->setChecked(a & Qt::AlignJustify);
        const QTextList* list = m_edit->textCursor().currentList();
        if (m_bullets) m_bullets->setChecked(list != nullptr);
        if (m_numbering) m_numbering->setChecked(list != nullptr);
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
        const QString summary = QStringLiteral("%1 words, %2 characters").arg(words).arg(chars);
        if (m_statusInfo) m_statusInfo->setText(summary);
        statusBar()->showMessage(summary);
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
