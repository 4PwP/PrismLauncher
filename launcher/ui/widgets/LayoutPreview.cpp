// SPDX-License-Identifier: GPL-3.0-only

#include "LayoutPreview.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

#include "Application.h"
#include "settings/SettingsObject.h"
#include "ui/themes/Graphite.h"

LayoutPreview::LayoutPreview(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setSizePolicy(policy);
    setToolTip(tr("Drag the parts to where you want them"));
}

LayoutPreview::Places LayoutPreview::places() const
{
    auto* settings = APPLICATION->settings();
    Places result;

    QRectF area = rect().toRectF().adjusted(1, 1, -1, -1);
    const qreal windowWidth = std::min(area.width(), area.height() * 1.7);
    area = QRectF(area.center().x() - windowWidth / 2, area.y(), windowWidth, area.height());
    result.window = area;

    // toolbar
    area.adjust(10, 34, -10, -8);

    // The status bar is always as wide as the window
    if (settings->get("StatusBarVisible").toBool()) {
        const QString side = settings->get("PlaytimeSide").toString();
        if (settings->get("ShowGlobalGameTime").toBool()) {
            const QSizeF size(76, 12);
            const qreal x = side == "left" ? area.left() : side == "center" ? area.center().x() - size.width() / 2 : area.right() - size.width();
            result.playtime = QRectF({ x, area.bottom() - size.height() }, size);
        }
        area.adjust(0, 0, 0, -20);
    }

    const qreal panelWidth = area.width() * 0.16;
    if (settings->get("InstancePanelSide").toString() == "left") {
        result.panel = QRectF(area.left(), area.top(), panelWidth, area.height());
        area.setLeft(result.panel.right() + 10);
    } else {
        result.panel = QRectF(area.right() - panelWidth, area.top(), panelWidth, area.height());
        area.setRight(result.panel.left() - 10);
    }

    if (const QString side = settings->get("PlayerSide").toString(); side != "hidden") {
        const qreal scale = std::clamp(settings->get("PlayerScale").toInt(), 50, 150) / 100.0;
        const QSizeF size = QSizeF(286, 420).scaled(1000, std::min(area.height(), area.height() * 0.66 * scale), Qt::KeepAspectRatio);
        result.player = QRectF({ side == "left" ? area.left() : area.right() - size.width(), area.bottom() - size.height() }, size);
        if (side == "left") {
            area.setLeft(result.player.right() + 6);
        } else {
            area.setRight(result.player.left() - 6);
        }
    }

    if (settings->get("LaunchPanelVisible").toBool()) {
        const qreal height = area.height() * 0.28;
        if (settings->get("LaunchPanelSide").toString() == "top") {
            result.launch = QRectF(area.left(), area.top(), area.width(), height);
            area.setTop(result.launch.bottom() + 8);
        } else {
            result.launch = QRectF(area.left(), area.bottom() - height, area.width(), height);
            area.setBottom(result.launch.top() - 8);
        }
    }
    result.instances = area;
    return result;
}

LayoutPreview::Part LayoutPreview::partAt(const QPointF& position) const
{
    const Places all = places();
    if (all.player.contains(position)) {
        return Part::Player;
    }
    if (all.launch.contains(position)) {
        return Part::Launch;
    }
    if (all.panel.contains(position)) {
        return Part::Panel;
    }
    if (all.playtime.adjusted(-4, -4, 4, 4).contains(position) && !all.playtime.isEmpty()) {
        return Part::Playtime;
    }
    return Part::None;
}

void LayoutPreview::paintEvent(QPaintEvent* /*event*/)
{
    const auto* tokens = Graphite::active();
    if (tokens == nullptr) {
        return;
    }
    const Places all = places();
    const auto shade = [tokens](float alpha) {
        QColor color = tokens->ink;
        color.setAlphaF(alpha);
        return color;
    };
    const Part marked = m_dragged != Part::None ? m_dragged : m_hovered;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const auto box = [&painter](const QRectF& rect, qreal radius, const QBrush& brush, const QPen& pen = Qt::NoPen) {
        painter.setPen(pen);
        painter.setBrush(brush);
        painter.drawRoundedRect(rect, radius, radius);
    };
    const auto surface = [&](const QRectF& rect, Part part, qreal radius) {
        QColor fill = marked == part ? tokens->accent : tokens->ink;
        fill.setAlphaF(marked == part ? 0.24F : 0.07F);
        box(rect, radius, fill, QPen(marked == part ? tokens->accent : shade(0.16F), 1));
    };

    // window and toolbar
    box(all.window.adjusted(0.5, 0.5, -0.5, -0.5), 8, tokens->backdropTop, QPen(shade(0.2F), 1));
    const QRectF bar(all.window.left() + 10, all.window.top() + 9, all.window.width() - 20, 16);
    box(QRectF(bar.left(), bar.top(), bar.width() * 0.45, bar.height()), 6, shade(0.07F));
    box(QRectF(bar.right() - bar.width() * 0.25, bar.top(), bar.width() * 0.25, bar.height()), 6, shade(0.07F));

    // instances
    const qreal iconSize = std::clamp(APPLICATION->settings()->get("InstanceIconSize").toInt(), 32, 96) * 0.36;
    const qreal step = iconSize + 14;
    for (qreal y = all.instances.top(); y + iconSize <= all.instances.bottom(); y += step + 4) {
        for (qreal x = all.instances.left() + 4; x + iconSize <= all.instances.right(); x += step) {
            box({ x, y, iconSize, iconSize }, 4, shade(0.13F));
        }
    }

    surface(all.panel, Part::Panel, 7);
    const qreal panelIcon = all.panel.width() * 0.5;
    box({ all.panel.center().x() - panelIcon / 2, all.panel.top() + 8, panelIcon, panelIcon }, 4, shade(0.16F));
    for (qreal y = all.panel.top() + panelIcon + 20; y + 4 < all.panel.bottom() - 6; y += 12) {
        box({ all.panel.left() + 8, y, all.panel.width() - 16, 4 }, 2, shade(0.13F));
    }

    if (!all.launch.isEmpty()) {
        if (marked == Part::Launch) {
            surface(all.launch, Part::Launch, 7);
        }
        const QRectF inner = all.launch.adjusted(6, 4, -6, -4);
        box({ inner.left(), inner.top(), inner.width() * 0.6, 7 }, 3, shade(0.55F));
        const qreal height = std::min(16.0, inner.height() - 14);
        box({ inner.left(), inner.bottom() - height, std::min(84.0, inner.width() * 0.6), height }, 5, tokens->cta);
    }

    if (!all.player.isEmpty()) {
        if (marked == Part::Player) {
            surface(all.player, Part::Player, 7);
        }
        const qreal unit = all.player.height() / 41;
        const QPointF feet(all.player.center().x(), all.player.bottom() - 5 * unit);
        QColor ring = tokens->accent;
        painter.setPen(QPen(ring, 1));
        ring.setAlphaF(0.12F);
        painter.setBrush(ring);
        painter.drawEllipse(feet, 12 * unit, 3 * unit);
        const auto body = [&](qreal x, qreal y, qreal width, qreal height, float alpha) {
            QColor color = tokens->accent;
            color.setAlphaF(alpha);
            painter.fillRect(QRectF(feet.x() + x * unit, feet.y() - y * unit, width * unit, height * unit), color);
        };
        body(-4, 32, 8, 8, 0.95F);
        body(-4, 24, 8, 12, 0.75F);
        body(-8, 24, 4, 12, 0.6F);
        body(4, 24, 4, 12, 0.6F);
        body(-4, 12, 8, 12, 0.5F);
    }

    if (!all.playtime.isEmpty()) {
        if (marked == Part::Playtime) {
            surface(all.playtime.adjusted(-3, -3, 3, 3), Part::Playtime, 6);
        }
        box(all.playtime.adjusted(2, 3, -2, -3), 3, shade(0.35F));
    }
}

void LayoutPreview::moveTo(const QPointF& position)
{
    const QRectF window = places().window;
    const qreal x = (position.x() - window.left()) / window.width();
    const qreal y = (position.y() - window.top()) / window.height();

    const char* setting = nullptr;
    QString place;
    switch (m_dragged) {
        case Part::None:
            return;
        case Part::Player:
            setting = "PlayerSide";
            place = x < 0.5 ? "left" : "right";
            break;
        case Part::Panel:
            setting = "InstancePanelSide";
            place = x < 0.5 ? "left" : "right";
            break;
        case Part::Launch:
            setting = "LaunchPanelSide";
            place = y < 0.5 ? "top" : "bottom";
            break;
        case Part::Playtime:
            setting = "PlaytimeSide";
            place = x < 0.33 ? "left" : x < 0.67 ? "center" : "right";
            break;
    }
    if (APPLICATION->settings()->get(setting).toString() != place) {
        APPLICATION->settings()->set(setting, place);
        update();
        emit edited();
    }
}

void LayoutPreview::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragged = partAt(event->position());
        if (m_dragged != Part::None) {
            setCursor(Qt::ClosedHandCursor);
        }
        update();
    }
}

void LayoutPreview::mouseMoveEvent(QMouseEvent* event)
{
    if (m_dragged != Part::None) {
        moveTo(event->position());
        return;
    }
    const Part hovered = partAt(event->position());
    if (hovered != m_hovered) {
        m_hovered = hovered;
        setCursor(hovered != Part::None ? Qt::OpenHandCursor : Qt::ArrowCursor);
        update();
    }
}

void LayoutPreview::mouseReleaseEvent(QMouseEvent* event)
{
    m_dragged = Part::None;
    m_hovered = partAt(event->position());
    setCursor(m_hovered != Part::None ? Qt::OpenHandCursor : Qt::ArrowCursor);
    update();
}

void LayoutPreview::leaveEvent(QEvent* event)
{
    m_hovered = Part::None;
    update();
    QWidget::leaveEvent(event);
}
