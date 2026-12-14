// SPDX-License-Identifier: GPL-3.0-only

#include "WindowFrame.h"

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QWindow>
#include <QWizard>

#include <array>
#include <utility>

namespace {
constexpr int s_gripSize = 5;
constexpr auto s_frameName = "graphiteWindowFrame";

enum class Glyph { Minimize, Maximize, Restore, Close };

class CaptionButton : public QToolButton {
   public:
    CaptionButton(Glyph glyph, QWidget* parent) : QToolButton(parent), m_glyph(glyph)
    {
        setObjectName(glyph == Glyph::Close ? QStringLiteral("captionClose") : QStringLiteral("captionButton"));
        setFocusPolicy(Qt::NoFocus);
        setFixedSize(30, 30);
    }
    void setGlyph(Glyph glyph)
    {
        // This gets called while painting, so it must not cause another round if nothing changed
        if (m_glyph != glyph) {
            m_glyph = glyph;
            update();
        }
    }

   protected:
    void paintEvent(QPaintEvent* event) override
    {
        // background, from the stylesheet
        QToolButton::paintEvent(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::WindowText), 1.4, Qt::SolidLine,
                            Qt::RoundCap, Qt::RoundJoin));
        painter.translate(rect().toRectF().center());
        constexpr qreal s = 4.5;
        switch (m_glyph) {
            case Glyph::Minimize:
                painter.drawLine(QPointF(-s, 0), QPointF(s, 0));
                break;
            case Glyph::Maximize:
                painter.drawRoundedRect(QRectF(-s, -s, 2 * s, 2 * s), 2, 2);
                break;
            case Glyph::Restore:
                painter.drawRoundedRect(QRectF(-s, -s + 2, 2 * s - 2, 2 * s - 2), 1.5, 1.5);
                painter.drawPolyline(QPolygonF({ QPointF(-s + 3, -s), QPointF(s, -s), QPointF(s, s - 3) }));
                break;
            case Glyph::Close:
                painter.drawLine(QPointF(-s, -s), QPointF(s, s));
                painter.drawLine(QPointF(-s, s), QPointF(s, -s));
                break;
        }
    }

   private:
    Glyph m_glyph;
};

/// Invisible strip along the border of a window
class ResizeGrip : public QWidget {
   public:
    ResizeGrip(Qt::Edges edges, QWidget* window) : QWidget(window), m_edges(edges)
    {
        if (edges == (Qt::TopEdge | Qt::LeftEdge) || edges == (Qt::BottomEdge | Qt::RightEdge)) {
            setCursor(Qt::SizeFDiagCursor);
        } else if (edges == (Qt::TopEdge | Qt::RightEdge) || edges == (Qt::BottomEdge | Qt::LeftEdge)) {
            setCursor(Qt::SizeBDiagCursor);
        } else {
            setCursor(edges & (Qt::LeftEdge | Qt::RightEdge) ? Qt::SizeHorCursor : Qt::SizeVerCursor);
        }
    }

    void place(const QSize& size)
    {
        constexpr int corner = 2 * s_gripSize;
        const bool horizontal = m_edges & (Qt::LeftEdge | Qt::RightEdge);
        const bool vertical = m_edges & (Qt::TopEdge | Qt::BottomEdge);
        QRect area(corner, corner, size.width() - 2 * corner, size.height() - 2 * corner);
        const int thickness = horizontal && vertical ? corner : s_gripSize;
        if (horizontal) {
            area.setLeft(m_edges & Qt::LeftEdge ? 0 : size.width() - thickness);
            area.setWidth(thickness);
        }
        if (vertical) {
            area.setTop(m_edges & Qt::TopEdge ? 0 : size.height() - thickness);
            area.setHeight(thickness);
        }
        setGeometry(area);
    }

   protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && window()->windowHandle() != nullptr) {
            window()->windowHandle()->startSystemResize(m_edges);
        }
    }

   private:
    Qt::Edges m_edges;
};

class DragFilter : public QObject {
   public:
    using QObject::QObject;

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        auto* window = static_cast<QWidget*>(watched)->window();
        // Windows that still have the title bar of the desktop don't need a second one
        if (WindowFrame::of(window) == nullptr || window->windowHandle() == nullptr) {
            return false;
        }
        switch (event->type()) {
            case QEvent::MouseButtonPress:
                m_armed = static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton;
                m_pressPosition = static_cast<QMouseEvent*>(event)->globalPosition().toPoint();
                return m_armed;
            case QEvent::MouseMove: {
                const auto* mouse = static_cast<QMouseEvent*>(event);
                if (m_armed && (mouse->buttons() & Qt::LeftButton) &&
                    (mouse->globalPosition().toPoint() - m_pressPosition).manhattanLength() >= QApplication::startDragDistance()) {
                    // Starting only now leaves double clicks alone
                    m_armed = false;
                    window->windowHandle()->startSystemMove();
                    return true;
                }
                return false;
            }
            case QEvent::MouseButtonRelease:
                m_armed = false;
                return false;
            case QEvent::MouseButtonDblClick:
                m_armed = false;
                if (static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton && qobject_cast<QMainWindow*>(window) != nullptr) {
                    window->setWindowState(window->windowState() ^ Qt::WindowMaximized);
                    return true;
                }
                return false;
            default:
                return false;
        }
    }

   private:
    bool m_armed = false;
    QPoint m_pressPosition;
};
}  // namespace

CaptionButtons::CaptionButtons(bool withSizeButtons, QWidget* parent) : QWidget(parent)
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    if (withSizeButtons) {
        m_minimize = new CaptionButton(Glyph::Minimize, this);
        connect(m_minimize, &QToolButton::clicked, this, [this] { window()->showMinimized(); });
        layout->addWidget(m_minimize);
        m_maximize = new CaptionButton(Glyph::Maximize, this);
        connect(m_maximize, &QToolButton::clicked, this,
                [this] { window()->setWindowState(window()->windowState() ^ Qt::WindowMaximized); });
        layout->addWidget(m_maximize);
    }
    m_close = new CaptionButton(Glyph::Close, this);
    connect(m_close, &QToolButton::clicked, this, [this] { window()->close(); });
    layout->addWidget(m_close);
    updateIcons();
}

bool CaptionButtons::event(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        updateIcons();
    } else if (event->type() == QEvent::Polish || event->type() == QEvent::UpdateLater || event->type() == QEvent::Paint) {
        updateMaximizeButton();
    }
    return QWidget::event(event);
}

void CaptionButtons::updateIcons()
{
    m_close->setToolTip(tr("Close"));
    m_close->setAccessibleName(tr("Close"));
    if (m_minimize != nullptr) {
        m_minimize->setToolTip(tr("Minimize"));
        m_minimize->setAccessibleName(tr("Minimize"));
        m_maximize->setToolTip(tr("Maximize"));
        m_maximize->setAccessibleName(tr("Maximize"));
    }
}

void CaptionButtons::updateMaximizeButton()
{
    if (m_maximize != nullptr) {
        static_cast<CaptionButton*>(m_maximize)->setGlyph(window()->isMaximized() ? Glyph::Restore : Glyph::Maximize);
    }
}

void WindowFrame::install(QWidget* window)
{
    if (!window->isWindow() || window->testAttribute(Qt::WA_WState_Created) || of(window) != nullptr) {
        return;
    }
    const bool suitable = (qobject_cast<QDialog*>(window) != nullptr || qobject_cast<QMainWindow*>(window) != nullptr) &&
                          qobject_cast<QFileDialog*>(window) == nullptr;
    const auto type = window->windowType();
    if (!suitable || (type != Qt::Window && type != Qt::Dialog) || window->windowFlags().testFlag(Qt::FramelessWindowHint)) {
        return;
    }
    new WindowFrame(window);
}

WindowFrame* WindowFrame::of(const QWidget* window)
{
    return window->findChild<WindowFrame*>(QLatin1StringView(s_frameName), Qt::FindDirectChildrenOnly);
}

WindowFrame::WindowFrame(QWidget* window) : QObject(window), m_window(window), m_titleBar(new QWidget(window))
{
    setObjectName(QLatin1StringView(s_frameName));
    window->setWindowFlag(Qt::FramelessWindowHint);
    // The corners have to show what is behind the window
    window->setAttribute(Qt::WA_TranslucentBackground);

    m_titleBar->setObjectName(QStringLiteral("windowTitleBar"));
    auto* layout = new QHBoxLayout(m_titleBar);
    layout->setContentsMargins(20, 0, 10, 0);
    m_title = new QLabel(m_titleBar);
    m_title->setObjectName(QStringLiteral("windowTitle"));
    m_title->setTextFormat(Qt::PlainText);
    m_title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(m_title, 1);
    layout->addWidget(new CaptionButtons(qobject_cast<QMainWindow*>(window) != nullptr, m_titleBar));
    makeDragHandle(m_titleBar);

    for (const Qt::Edges edges : std::to_array<Qt::Edges>({ Qt::LeftEdge, Qt::RightEdge, Qt::TopEdge, Qt::BottomEdge,
                                                            Qt::TopEdge | Qt::LeftEdge, Qt::TopEdge | Qt::RightEdge,
                                                            Qt::BottomEdge | Qt::LeftEdge, Qt::BottomEdge | Qt::RightEdge })) {
        m_grips.append(new ResizeGrip(edges, window));
    }

    window->installEventFilter(this);
    updateGeometry();
}

void WindowFrame::setTitleBarVisible(bool visible)
{
    if (m_titleBarVisible != visible) {
        m_titleBarVisible = visible;
        updateGeometry();
    }
}

bool WindowFrame::isRounded() const
{
    // The main window has square corners, just like any window that fills the screen
    return !m_window->property("squareCorners").toBool() && !(m_window->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen));
}

QPainterPath WindowFrame::outline() const
{
    QPainterPath path;
    if (isRounded()) {
        path.addRoundedRect(m_window->rect().toRectF().adjusted(0.5, 0.5, -0.5, -0.5), cornerRadius, cornerRadius);
    } else {
        path.addRect(m_window->rect());
    }
    return path;
}

void WindowFrame::makeDragHandle(QWidget* handle)
{
    handle->installEventFilter(new DragFilter(handle));
}

void WindowFrame::updateGeometry()
{
    const int top = m_titleBarVisible ? titleBarHeight : 0;
    if (m_window->contentsMargins().top() != top) {
        m_window->setContentsMargins(0, top, 0, 0);
    }
    if (qobject_cast<QWizard*>(m_window) != nullptr) {
        // It puts everything on a widget of the size of the whole window
        for (auto* child : m_window->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
            if (child != m_titleBar && qobject_cast<QGridLayout*>(child->layout()) != nullptr) {
                child->setContentsMargins(0, top, 0, 0);
            }
        }
    }
    m_titleBar->setVisible(m_titleBarVisible);
    m_titleBar->setGeometry(0, 0, m_window->width(), titleBarHeight);
    m_titleBar->raise();

    const bool resizable = m_window->minimumSize() != m_window->maximumSize() &&
                           !(m_window->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen));
    for (auto* grip : std::as_const(m_grips)) {
        grip->setVisible(resizable);
        static_cast<ResizeGrip*>(grip)->place(m_window->size());
        grip->raise();
    }
}

bool WindowFrame::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != m_window) {
        return false;
    }
    switch (event->type()) {
        case QEvent::WindowTitleChange:
            m_title->setText(m_window->windowTitle());
            break;
        case QEvent::Show:
            m_title->setText(m_window->windowTitle());
            updateGeometry();
            break;
        case QEvent::Resize:
        case QEvent::WindowStateChange:
            updateGeometry();
            m_window->update();
            break;
        default:
            break;
    }
    return false;
}
