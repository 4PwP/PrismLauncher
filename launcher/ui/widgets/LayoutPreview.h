// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QWidget>

/// A small drawing of the main window. Its parts can be dragged to the places where they should be.
class LayoutPreview : public QWidget {
    Q_OBJECT
   public:
    explicit LayoutPreview(QWidget* parent = nullptr);

    QSize sizeHint() const override { return { 420, 250 }; }
    QSize minimumSizeHint() const override { return { 260, 170 }; }

   signals:
    /// The user moved something, and the settings have been changed accordingly
    void edited();

   protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

   private:
    enum class Part { None, Player, Launch, Panel, Playtime };

    struct Places {
        QRectF window;
        QRectF instances;
        QRectF player;
        QRectF launch;
        QRectF panel;
        QRectF playtime;
    };
    /// Parts that are hidden don't have a place
    Places places() const;
    Part partAt(const QPointF& position) const;
    void moveTo(const QPointF& position);

    Part m_hovered = Part::None;
    Part m_dragged = Part::None;
};
