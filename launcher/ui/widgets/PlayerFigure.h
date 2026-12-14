// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Graphite - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QImage>
#include <QWidget>

class QVariantAnimation;

/// Shows a player skin as a 3D figure standing on a platform. Drag horizontally to turn it.
///
/// This is drawn with QPainter on purpose: the figure is static most of the time, so it can be cached, and it works without OpenGL.
class PlayerFigure : public QWidget {
    Q_OBJECT
   public:
    explicit PlayerFigure(QWidget* parent = nullptr);

    /// @param skin skin texture, or a null image to show a placeholder
    /// @param slim whether to use the model with 3 pixel wide arms
    void setSkin(const QImage& skin, bool slim);
    /// @param cape cape texture, or a null image for none. As it is only visible from behind, the figure turns around once to show
    /// it, and again whenever the cursor gets above it. Doing so all the time would never let the processor rest.
    void setCape(const QImage& cape);
    void setTurning(bool turning);

    /// Only a wish, so that it never keeps windows from getting smaller
    void setPreferredSize(const QSize& size);
    QSize sizeHint() const override { return m_preferredSize; }

   protected:
    void paintEvent(QPaintEvent* event) override;
    void changeEvent(QEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

    void timerEvent(QTimerEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

   private:
    void updateTurning();
    /// Squishes the figure for a moment
    void boop();
    void drawCape(QPainter& painter, const class Projection& projection) const;
    QImage renderFigure(const QSize& size) const;

    QImage m_skin;
    QImage m_cape;
    int m_turnTimer = 0;
    bool m_dragging = false;
    bool m_slim = false;
    bool m_turning = true;
    /// Degrees that are left until it faces the same way as before
    qreal m_remainingTurn = 360;
    qreal m_yaw = -28;
    int m_lastMouseX = 0;
    QPoint m_pressPosition;
    QVariantAnimation* m_boop;
    /// How much shorter the figure currently is
    qreal m_squish = 0;

    QSize m_preferredSize{ 210, 210 };

    QImage m_cache;
};
