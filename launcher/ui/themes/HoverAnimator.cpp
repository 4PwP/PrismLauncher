// SPDX-License-Identifier: GPL-3.0-only

#include "HoverAnimator.h"

#include <QAbstractButton>
#include <QCoreApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPushButton>
#include <QStyle>
#include <QToolBar>
#include <QVariantAnimation>

#include "Graphite.h"

namespace {
constexpr int s_duration = 170;

bool isLaunchButton(const QAbstractButton* button)
{
    return button->objectName() == QLatin1StringView("heroLaunch") || button->objectName() == QLatin1StringView("heroMenu");
}

/// Whether it consists of nothing but icon and text, so that the highlight can go below these
bool isFlat(const QAbstractButton* button)
{
    return qobject_cast<const QToolBar*>(button->parentWidget()) != nullptr ||
           button->objectName().startsWith(QLatin1StringView("caption"));
}
}  // namespace

void HoverAnimator::attach(QAbstractButton* button)
{
    if (m_states.contains(button)) {
        return;
    }
    m_states.insert(button, {});
    button->installEventFilter(this);
    connect(button, &QObject::destroyed, this, [this](QObject* object) { m_states.remove(object); });
}

void HoverAnimator::detach(QAbstractButton* button)
{
    if (const auto state = m_states.take(button); state.animation != nullptr) {
        delete state.animation;
    }
    button->removeEventFilter(this);
    disconnect(button, nullptr, this, nullptr);
}

bool HoverAnimator::eventFilter(QObject* watched, QEvent* event)
{
    if (!m_states.contains(watched)) {
        return false;
    }
    auto* button = static_cast<QAbstractButton*>(watched);
    switch (event->type()) {
        case QEvent::Enter:
            animate(button, button->isEnabled() ? 1 : 0);
            return false;
        case QEvent::Leave:
        case QEvent::Hide:
            animate(button, 0);
            return false;
        case QEvent::EnabledChange:
            animate(button, button->isEnabled() && button->underMouse() ? 1 : 0);
            return false;
        case QEvent::Paint:
            if (m_painting == watched || m_states.value(watched).progress <= 0 || Graphite::active() == nullptr) {
                return false;
            }
            paint(button, static_cast<QPaintEvent*>(event));
            return true;
        default:
            return false;
    }
}

void HoverAnimator::animate(QAbstractButton* button, qreal target)
{
    auto& state = m_states[button];
    if (state.animation == nullptr) {
        if (state.progress == target) {
            return;
        }
        state.animation = new QVariantAnimation(button);
        state.animation->setEasingCurve(QEasingCurve::OutCubic);
        connect(state.animation, &QVariantAnimation::valueChanged, this, [this, button](const QVariant& value) {
            m_states[button].progress = value.toReal();
            button->update();
        });
    }
    state.animation->stop();
    // Zero if the user doesn't want any animations
    const bool animated = button->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, button) > 0 && button->isVisible();
    state.animation->setDuration(animated ? (isLaunchButton(button) ? 2 * s_duration : s_duration) : 0);
    state.animation->setStartValue(state.progress);
    state.animation->setEndValue(target);
    state.animation->start();
}

void HoverAnimator::paint(QAbstractButton* button, QPaintEvent* event)
{
    const qreal progress = m_states.value(button).progress;
    const auto& tokens = *Graphite::active();
    const QRectF rect = button->rect().toRectF();

    const auto highlight = [&] {
        QPainter painter(button);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        if (isLaunchButton(button)) {
            // Light that moves across the surface
            QPainterPath path;
            // Both halves are only round on the outside
            const bool right = button->objectName() == QLatin1StringView("heroMenu");
            const bool split = right || button->property("split").toBool();
            path.addRoundedRect(rect.adjusted(split && right ? -14 : 0, 0, split && !right ? 14 : 0, 0), 14, 14);
            painter.setClipPath(path);
            QColor shine = tokens.accent;
            shine.setAlphaF(static_cast<float>(0.22 * progress));
            painter.fillRect(rect, shine);
            const qreal x = -0.4 * rect.width() + progress * 1.8 * rect.width();
            QLinearGradient sheen(x - 50, 0, x + 50, 24);
            sheen.setColorAt(0, Qt::transparent);
            sheen.setColorAt(0.5, QColor(255, 255, 255, 70));
            sheen.setColorAt(1, Qt::transparent);
            painter.fillRect(rect, sheen);
            return;
        }
        // The pill grows out of the center
        const qreal inset = (1 - progress) * 3;
        QColor color = button->objectName() == QLatin1StringView("captionClose") ? tokens.danger : tokens.ink;
        color.setAlphaF(static_cast<float>((button->objectName() == QLatin1StringView("captionClose") ? 0.28 : 0.09) * progress));
        painter.setBrush(color);
        const qreal radius = button->objectName().startsWith(QLatin1StringView("caption")) ? 15 : 10;
        painter.drawRoundedRect(rect.adjusted(inset, inset, -inset, -inset), radius, radius);
    };

    m_painting = button;
    if (isFlat(button)) {
        highlight();
        QCoreApplication::sendEvent(button, event);
    } else {
        QCoreApplication::sendEvent(button, event);
        highlight();
    }
    m_painting = nullptr;
}
