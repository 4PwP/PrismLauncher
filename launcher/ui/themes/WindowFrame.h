// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QFrame>
#include <QObject>
#include <QPainterPath>

class QLabel;
class QToolButton;

/// Buttons to minimize, maximize and close the window they are in
class CaptionButtons : public QWidget {
    Q_OBJECT
   public:
    CaptionButtons(bool withSizeButtons, QWidget* parent = nullptr);

   protected:
    bool event(QEvent* event) override;

   private:
    void updateIcons();
    void updateMaximizeButton();

    QToolButton* m_minimize = nullptr;
    QToolButton* m_maximize = nullptr;
    QToolButton* m_close = nullptr;
};

/// Replaces the title bar and borders which the desktop would put around a window.
///
/// The bar takes the place of the top contents margin, so layouts of the window don't have to know about it.
/// Once a window has a frame it keeps it, also when another theme gets selected.
class WindowFrame : public QObject {
    Q_OBJECT
   public:
    static constexpr int titleBarHeight = 46;
    static constexpr qreal cornerRadius = 16;

    /// Has to be called before the native window is created. Does nothing for windows that can't have a frame.
    static void install(QWidget* window);
    /// @return frame of the given window, if it has any
    static WindowFrame* of(const QWidget* window);

    /// For windows that have their own place for the caption buttons
    void setTitleBarVisible(bool visible);
    /// Everything that is not covered by this gets cut off
    QPainterPath outline() const;
    bool isRounded() const;

    /// Lets the user move the window by dragging @p handle, and maximize it with a double click
    static void makeDragHandle(QWidget* handle);

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    explicit WindowFrame(QWidget* window);
    void updateGeometry();

    QWidget* m_window;
    QWidget* m_titleBar;
    QLabel* m_title;
    QList<QWidget*> m_grips;
    bool m_titleBarVisible = true;
};
