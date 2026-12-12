#ifndef CUSTOMQWEBVIEW_H
#define CUSTOMQWEBVIEW_H

#include <QMenu>
#include <QWebEngineView>
#include <QWheelEvent>

namespace EditorNS {

class CustomQWebView : public QWebEngineView {
    Q_OBJECT
public:
    explicit CustomQWebView(QWidget* parent = nullptr);

    /**
     * @brief The editor's usual context menu: Cut, Copy, Paste and Select All.
     * @return A new menu that deletes itself when it closes; the caller may add actions before showing it.
     */
    QMenu* createStandardContextMenu();

signals:
    void mouseWheel(QWheelEvent* ev);
    void urlsDropped(QList<QUrl> urls);
    void gotFocus();

    /**
     * @brief The user asked for the context menu; the receiver builds and shows it.
     * @param globalPos Where to show the menu, in screen coordinates.
     * @param pos The same point in the coordinates of this view.
     */
    void contextMenuRequested(const QPoint& globalPos, const QPoint& pos);

    /**
     * @brief A key was pressed in the page, as the page gets it; for recording macros.
     * @param key Qt::Key of the event.
     * @param modifiers Its modifiers.
     * @param text The text it types; empty for keys that type nothing.
     */
    void keyPressed(int key, Qt::KeyboardModifiers modifiers, const QString& text);

    /** An input method committed text in the page; for recording macros. */
    void textCommitted(const QString& text);

protected:
    void wheelEvent(QWheelEvent* ev) override;
    void keyPressEvent(QKeyEvent* ev) override;
    void dropEvent(QDropEvent* ev) override;
    void focusInEvent(QFocusEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* ev) override;

    /*
     * QWebEngineView eats various types of events. Since we still need them
     * we'll have to install a custom event filter on the WebView's child delegate
     * QOpenGLWidget.
     */
    bool event(QEvent* evt) override;
    bool eventFilter(QObject* obj, QEvent* ev) override;

private:
    QObject* childObj = nullptr;
};

} // namespace EditorNS

#endif // CUSTOMQWEBVIEW_H
