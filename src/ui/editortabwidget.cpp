#include "include/editortabwidget.h"

#include "include/iconprovider.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QTabBar>

#ifdef QT_DEBUG
#include <QElapsedTimer>
#endif

EditorTabWidget::EditorTabWidget(QWidget* parent)
    : QTabWidget(parent)
{
    this->setContextMenuPolicy(Qt::CustomContextMenu);
    this->setDocumentMode(true);
    this->setTabsClosable(true);
    this->setMovable(true);

    this->setTabBarHidden(false);
    this->setTabBarHighlight(false);

    connect(this, &EditorTabWidget::currentChanged, this, &EditorTabWidget::on_currentTabChanged);

#ifdef Q_OS_MACOS
    this->tabBar()->setExpanding(true);
    this->setUsesScrollButtons(true);
#else
    QString style = QStringLiteral(
        "QTabBar::tab { min-width:100px; padding:5px 8px 6px 8px; border:none; }"
        "QTabBar::tear { width:0; border:none; }"
        "QTabWidget::pane { border:none; }");
    setStyleSheet(style);
#endif
}

int EditorTabWidget::addEditorTab(bool setFocus, const QString& title)
{ return this->rawAddEditorTab(setFocus, title, Editor::takeNewEditor(), nullptr); }

int EditorTabWidget::addDeferredEditorTab(const QString& title)
{ return this->rawAddEditorTab(false, title, new Editor(Editor::PageLoad::OnFirstShow), nullptr); }

void EditorTabWidget::connectEditorSignals(Editor* editor)
{
    connect(editor, &Editor::cleanChanged, this, &EditorTabWidget::on_cleanChanged);

    connect(editor, &Editor::gotFocus, this, &EditorTabWidget::gotFocus);

    connect(editor, &Editor::mouseWheel, this, &EditorTabWidget::on_editorMouseWheel);

    connect(editor, &Editor::fileNameChanged, this, &EditorTabWidget::on_fileNameChanged);
}

void EditorTabWidget::disconnectEditorSignals(Editor* editor)
{
    disconnect(editor, &Editor::cleanChanged, this, &EditorTabWidget::on_cleanChanged);
    disconnect(editor, &Editor::gotFocus, this, &EditorTabWidget::gotFocus);
    disconnect(editor, &Editor::mouseWheel, this, &EditorTabWidget::on_editorMouseWheel);
    disconnect(editor, &Editor::fileNameChanged, this, &EditorTabWidget::on_fileNameChanged);
}

int EditorTabWidget::indexOf(Editor* editor) const
{ return QTabWidget::indexOf(editor); }

int EditorTabWidget::indexOf(QWidget* widget) const
{ return QTabWidget::indexOf(widget); }

QString EditorTabWidget::tabText(Editor* editor) const
{ return editor->tabName(); }

QString EditorTabWidget::tabText(int index) const
{ return editor(index)->tabName(); }

void EditorTabWidget::setTabText(int index, const QString& text)
{
    QTabWidget::setTabText(index, text);
    editor(index)->setTabName(text);
}

void EditorTabWidget::setTabText(Editor* editor, const QString& text)
{
    int idx = indexOf(editor);

    if (idx >= 0) {
        QTabWidget::setTabText(idx, text);
        editor->setTabName(text);
    }
}

int EditorTabWidget::transferEditorTab(bool setFocus, EditorTabWidget* source, int tabIndex)
{ return this->rawAddEditorTab(setFocus, QString(), source->editor(tabIndex), source); }

void EditorTabWidget::closeEditorTab(int index)
{
    Editor* closingEditor = editor(index);
    removeTab(index);
    if (closingEditor)
        closingEditor->deleteLater();
}

/**
 * @brief Do NOT directly connect to Editor signals within this method,
 *        or they'll remain attached to this EditorTabWidget whenever the
 *        tab gets moved to another container. Use connectEditorSignals()
 *        and disconnectEditorSignals() methods instead.
 */
int EditorTabWidget::rawAddEditorTab(bool setFocus, const QString& title, Editor* editor, EditorTabWidget* source)
{
#ifdef QT_DEBUG
    QElapsedTimer __aet_timer;
    __aet_timer.start();
#endif

    const bool create = source == nullptr;
    const int sourceTabIndex = create ? -1 : source->indexOf(editor);

    this->setUpdatesEnabled(false);

    QString oldText;
    QIcon oldIcon;
    QString oldTooltip;

    if (!create) {
        oldText = source->tabText(sourceTabIndex);
        oldIcon = source->tabIcon(sourceTabIndex);
        oldTooltip = source->tabToolTip(sourceTabIndex);
    }

    // Calling adTab() triggers MainWindow::refreshEditorUiInfo. We want to set the tab title
    // before that happens so it can be displayed properly.
    const QString& tabTitle = create ? title : oldText;
    editor->setTabName(tabTitle);
    if (!create) {
        source->disconnectEditorSignals(editor);
        source->removeTab(sourceTabIndex);
    }
    int index = addTab(editor, tabTitle);

    this->connectEditorSignals(editor);

    if (setFocus) {
        this->setCurrentIndex(index);
        editor->setFocus();
    }

    if (create) {
        this->setSavedIcon(index, true);
    } else {
        this->setTabIcon(index, oldIcon);
        this->setTabToolTip(index, oldTooltip);
    }

    // Common setup
    editor->setZoomFactor(m_zoomFactor);

    this->setUpdatesEnabled(true);

    emit editorAdded(index);

#ifdef QT_DEBUG
    qint64 __aet_elapsed = __aet_timer.nsecsElapsed();
    qDebug() << QString("Tab opened in " + QString::number(__aet_elapsed / 1000 / 1000) + "msec").toStdString().c_str();
#endif

    return index;
}

namespace {

/**
 * @brief A URL as it identifies an open file: a local file by its absolute path without "." and "..".
 * @param url File URL; a URL that is no local file stays as it is.
 * @return The URL to compare.
 */
QUrl comparableFileUrl(const QUrl& url)
{
    if (!url.isLocalFile())
        return url;
    return QUrl::fromLocalFile(QDir::cleanPath(QFileInfo(url.toLocalFile()).absoluteFilePath()));
}

} // namespace

int EditorTabWidget::findOpenEditorByUrl(const QUrl& filename)
{
    const QUrl absFileName = comparableFileUrl(filename);

    for (int i = 0; i < count(); i++) {
        if (comparableFileUrl(editor(i)->filePath()) == absFileName)
            return i;
    }

    return -1;
}

Editor* EditorTabWidget::editor(int index) const
{ return qobject_cast<Editor*>(widget(index)); }

Editor* EditorTabWidget::currentEditor()
{ return editor(currentIndex()); }

QString EditorTabWidget::tabTextFromEditor(Editor* ed)
{
    for (int i = 0; i < count(); ++i)
        if (editor(i) == ed)
            return tabText(i);

    return QString();
}

qreal EditorTabWidget::zoomFactor() const
{ return m_zoomFactor; }

void EditorTabWidget::setZoomFactor(const qreal& zoomFactor)
{
    m_zoomFactor = zoomFactor;

    for (int i = 0; i < count(); i++) {
        editor(i)->setZoomFactor(zoomFactor);
    }
}

void EditorTabWidget::deleteIfEmpty()
{ EditorTabWidget::deleteIfEmpty(this); }

void EditorTabWidget::deleteIfEmpty(EditorTabWidget* tabWidget)
{
    if (tabWidget->count() == 0) {
        delete tabWidget;
    }
}

void EditorTabWidget::setSavedIcon(int index, bool saved)
{
    if (saved)
        this->setTabIcon(index, IconProvider::fromTheme("document-saved"));
    else
        this->setTabIcon(index, IconProvider::fromTheme("document-unsaved"));
}

void EditorTabWidget::setTabBarHidden(bool yes)
{ tabBar()->setHidden(yes); }

void EditorTabWidget::setTabBarHighlight(bool yes)
{
    m_isTabBarHighlighted = yes;

    // Get colors from palette so it doesn't look fugly.
    QPalette palette = tabBar()->palette();
    palette.setColor(QPalette::Highlight,
        yes ? QApplication::palette().highlight().color() : QApplication::palette().light().color());
    tabBar()->setPalette(palette);
}

void EditorTabWidget::on_cleanChanged(bool isClean)
{
    Editor* editor = dynamic_cast<Editor*>(sender());
    if (!editor)
        return;

    int index = indexOf(editor);
    if (index >= 0)
        setSavedIcon(index, isClean);
}

void EditorTabWidget::on_editorMouseWheel(QWheelEvent* ev)
{
    Editor* editor = dynamic_cast<Editor*>(sender());
    if (!editor)
        return;

    emit editorMouseWheel(indexOf(editor), ev);
}

void EditorTabWidget::mouseReleaseEvent(QMouseEvent* ev)
{
    if (ev->button() == Qt::MiddleButton) {
        int index = tabBar()->tabAt(ev->pos());

        if (index != -1) {
            emit tabCloseRequested(index);
            ev->accept();
            return;
        }
    }

    QTabWidget::mouseReleaseEvent(ev);
}

void EditorTabWidget::changeEvent(QEvent* event)
{
    QTabWidget::changeEvent(event);

    if (event->type() == QEvent::PaletteChange) {
        setTabBarHighlight(m_isTabBarHighlighted);
    }
}

QString EditorTabWidget::generateTabTitleForUrl(const QUrl& filename) const
{
    QString fileName =
        QFileInfo(filename.toDisplayString(QUrl::RemoveScheme | QUrl::RemovePassword | QUrl::RemoveUserInfo |
                                           QUrl::RemovePort | QUrl::RemoveAuthority | QUrl::RemoveQuery |
                                           QUrl::RemoveFragment | QUrl::PreferLocalFile))
            .fileName();
    return fileName;
}

void EditorTabWidget::on_fileNameChanged(const QUrl& /*oldFileName*/, const QUrl& newFileName)
{
    Editor* editor = dynamic_cast<Editor*>(sender());
    if (!editor)
        return;

    int index = indexOf(editor);

    QString fullFileName = newFileName.toDisplayString(QUrl::PreferLocalFile | QUrl::RemovePassword);

    setTabText(index, generateTabTitleForUrl(newFileName));
    setTabToolTip(index, fullFileName);
}

int EditorTabWidget::formerTabIndex()
{ return m_formerTabIndex; }

void EditorTabWidget::moveCurrentTab(int step)
{
    const int from = currentIndex();
    const int to = from + step;
    if (from == -1 || to < 0 || to >= count())
        return;

    tabBar()->moveTab(from, to);
}

void EditorTabWidget::on_currentTabChanged(int index)
{
    // Store current index to become former index on next tab change.
    if (m_mostRecentTabIndex != index) {
        m_formerTabIndex = m_mostRecentTabIndex;
        m_mostRecentTabIndex = index;
    }
}
