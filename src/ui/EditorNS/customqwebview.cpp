#include "include/EditorNS/customqwebview.h"

#include <QInputMethodEvent>
#include <QMenu>
#include <QMimeData>

namespace EditorNS {

CustomQWebView::CustomQWebView(QWidget* parent)
    : QWebEngineView(parent)
{
}

void CustomQWebView::wheelEvent(QWheelEvent* ev)
{
    emit mouseWheel(ev);

    if (ev->modifiers() & Qt::ShiftModifier) {
        QWheelEvent hScroll(ev->position(),
            ev->globalPosition(),
            ev->pixelDelta().transposed(),
            ev->angleDelta().transposed(),
            ev->buttons(),
            ev->modifiers(),
            ev->phase(),
            ev->inverted(),
            Qt::MouseEventNotSynthesized);
        QWebEngineView::wheelEvent(&hScroll);
    } else {
        QWebEngineView::wheelEvent(ev);
    }
}

void CustomQWebView::keyPressEvent(QKeyEvent* ev)
{
    switch (ev->key()) {
    case Qt::Key_Insert:
        ev->ignore();
        break;
    default:
        QWebEngineView::keyPressEvent(ev);
    }
}

void CustomQWebView::dropEvent(QDropEvent* ev)
{
    if (ev->mimeData()->hasUrls()) {
        ev->ignore();
        emit urlsDropped(ev->mimeData()->urls());
    } else {
        QWebEngineView::dropEvent(ev);
    }
}

void CustomQWebView::focusInEvent(QFocusEvent* event)
{
    QWebEngineView::focusInEvent(event);
    emit gotFocus();
}

QMenu* CustomQWebView::createStandardContextMenu()
{
    QMenu* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);

    menu->insertAction(nullptr, page()->action(QWebEnginePage::Cut));
    menu->insertAction(nullptr, page()->action(QWebEnginePage::Copy));
    menu->insertAction(nullptr, page()->action(QWebEnginePage::Paste));
    menu->insertAction(nullptr, page()->action(QWebEnginePage::SelectAll));
    return menu;
}

void CustomQWebView::contextMenuEvent(QContextMenuEvent* event)
{ emit contextMenuRequested(event->globalPos(), event->pos()); }

bool EditorNS::CustomQWebView::eventFilter(QObject* obj, QEvent* ev)
{
    if (obj != childObj)
        return QWebEngineView::eventFilter(obj, ev);

    switch (ev->type()) {
    case QEvent::FocusIn:
        focusInEvent(static_cast<QFocusEvent*>(ev));
        break;
    case QEvent::KeyPress: {
        auto* keyEvent = static_cast<QKeyEvent*>(ev);
        emit keyPressed(keyEvent->key(), keyEvent->modifiers(), keyEvent->text());
        keyPressEvent(keyEvent);
        break;
    }
    case QEvent::InputMethod: {
        const QString committed = static_cast<QInputMethodEvent*>(ev)->commitString();
        if (!committed.isEmpty())
            emit textCommitted(committed);
        break;
    }
    default:
        break;
    }

    return QWebEngineView::eventFilter(obj, ev);
}

bool EditorNS::CustomQWebView::event(QEvent* evt)
{
    if (evt->type() == QEvent::ChildPolished) {
        QChildEvent* child_ev = static_cast<QChildEvent*>(evt);
        childObj = child_ev->child();

        if (childObj) {
            childObj->installEventFilter(this);
        }
    }

    return QWebEngineView::event(evt);
}
} // namespace EditorNS
