// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Graphite - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "HeroPanel.h"

#include "ui/themes/Graphite.h"

#include <QPainter>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include "BuildConfig.h"
#include "minecraft/MinecraftInstance.h"

namespace {
constexpr int s_fullHeight = 232;
constexpr int s_compactHeight = 92;
}  // namespace

namespace {
class MenuArrow : public QToolButton {
   public:
    using QToolButton::QToolButton;

   protected:
    void paintEvent(QPaintEvent* event) override
    {
        QToolButton::paintEvent(event);
        const auto* tokens = Graphite::active();
        if (tokens == nullptr) {
            return;  // styles have their own indicator
        }
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QColor color = property("running").toBool() ? tokens->accentText : tokens->ctaText;
        painter.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPointF center = rect().toRectF().center();
        painter.drawPolyline(QPolygonF{ center + QPointF(-4, -2), center + QPointF(0, 2), center + QPointF(4, -2) });
    }
};
}  // namespace

HeroPanel::HeroPanel(QWidget* parent)
    : QWidget(parent)
    , m_title(new QLabel(this))
    , m_subtitle(new QLabel(this))
    , m_button(new QPushButton(this))
    , m_arrow(new MenuArrow(this))
{
    setObjectName(QStringLiteral("heroPanel"));
    m_title->setObjectName(QStringLiteral("heroTitle"));
    m_subtitle->setObjectName(QStringLiteral("heroSubtitle"));
    m_button->setObjectName(QStringLiteral("heroLaunch"));
    m_arrow->setObjectName(QStringLiteral("heroMenu"));

    // Names are up to the user: never interpret them, and never let them dictate the size of the window
    for (auto* label : { m_title, m_subtitle }) {
        label->setTextFormat(Qt::PlainText);
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }

    m_button->setCursor(Qt::PointingHandCursor);
    connect(m_button, &QPushButton::clicked, this, &HeroPanel::buttonClicked);

    auto* menu = new QMenu(this);
    m_arrow->setMenu(menu);
    m_arrow->setPopupMode(QToolButton::InstantPopup);
    m_arrow->setCursor(Qt::PointingHandCursor);
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        // QMenu::clear() leaves submenus behind
        menu->clear();
        qDeleteAll(menu->findChildren<QObject*>(Qt::FindDirectChildrenOnly));
        emit aboutToShowMenu(menu);
    });

    auto* buttons = new QHBoxLayout;
    // Two parts of one button
    buttons->setSpacing(0);
    buttons->addWidget(m_button);
    buttons->addWidget(m_arrow);
    buttons->addStretch(1);

    auto* texts = new QVBoxLayout;
    texts->setSpacing(2);
    texts->addStretch(1);
    texts->addWidget(m_title);
    texts->addWidget(m_subtitle);
    texts->addSpacing(14);
    texts->addLayout(buttons);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(28, 6, 20, 22);
    layout->setSpacing(16);
    layout->addLayout(texts, 1);

    updateMetrics();
    updateTexts();
}

void HeroPanel::showInstance(MinecraftInstance* instance, bool hasInstances)
{
    if (instance == nullptr) {
        m_mode = hasInstances ? Mode::Select : Mode::Create;
        m_name.clear();
        m_description.clear();
        m_canLaunch = false;
    } else {
        m_mode = instance->isRunning() ? Mode::Kill : Mode::Launch;
        m_name = instance->name();
        m_description = instance->getStatusbarDescription();
        m_canLaunch = instance->canLaunch();
    }
    updateTexts();
}

void HeroPanel::setCompact(bool compact)
{
    if (m_compact == compact) {
        return;
    }
    m_compact = compact;
    updateMetrics();
    updateTexts();
}

void HeroPanel::buttonClicked()
{
    switch (m_mode) {
        case Mode::Create:
            emit createRequested();
            break;
        case Mode::Kill:
            emit killRequested();
            break;
        case Mode::Launch:
        case Mode::Select:
            emit launchRequested();
            break;
    }
}

void HeroPanel::updateMetrics()
{
    setFixedHeight(m_compact ? s_compactHeight : s_fullHeight);
    m_button->setMinimumWidth(m_compact ? 130 : 210);
    m_subtitle->setVisible(!m_compact);

    // Relative to what the user configured for the system
    QFont titleFont = font();
    titleFont.setWeight(QFont::DemiBold);
    if (titleFont.pointSizeF() > 0) {
        titleFont.setPointSizeF(titleFont.pointSizeF() * (m_compact ? 1.2 : 2.7));
    }
    m_title->setFont(titleFont);

    QFont buttonFont = font();
    buttonFont.setWeight(QFont::DemiBold);
    if (!m_compact && buttonFont.pointSizeF() > 0) {
        buttonFont.setPointSizeF(buttonFont.pointSizeF() * 1.15);
    }
    m_button->setFont(buttonFont);
    layout()->setContentsMargins(28, m_compact ? 0 : 6, 20, m_compact ? 10 : 22);
}

void HeroPanel::updateTexts()
{
    QString title = m_name;
    QString subtitle = m_description;
    switch (m_mode) {
        case Mode::Create:
            title = tr("Welcome to %1").arg(BuildConfig.LAUNCHER_DISPLAYNAME);
            subtitle = tr("Add an instance to start playing.");
            m_button->setText(tr("Add Instance"));
            break;
        case Mode::Select:
            title = tr("Pick an instance");
            subtitle = tr("Select one above or from the list.");
            m_button->setText(tr("Launch"));
            break;
        case Mode::Launch:
            m_button->setText(tr("Launch"));
            break;
        case Mode::Kill:
            m_button->setText(tr("Kill"));
            break;
    }
    m_button->setEnabled(m_mode == Mode::Create || m_mode == Mode::Kill || (m_mode == Mode::Launch && m_canLaunch));
    if (const bool running = m_mode == Mode::Kill; m_button->property("running").toBool() != running) {
        m_button->setProperty("running", running);
        m_arrow->setProperty("running", running);
        m_arrow->style()->unpolish(m_arrow);
        m_arrow->style()->polish(m_arrow);
        m_button->style()->unpolish(m_button);
        m_button->style()->polish(m_button);
    }

    const bool hasMenu = m_mode != Mode::Create;
    m_arrow->setVisible(hasMenu);
    m_arrow->setToolTip(tr("Launch options and other instances"));
    m_arrow->setAccessibleName(m_arrow->toolTip());
    if (m_button->property("split").toBool() != hasMenu) {
        m_button->setProperty("split", hasMenu);
        m_button->style()->unpolish(m_button);
        m_button->style()->polish(m_button);
    }

    // Only now, as a change of the style resets it
    const int height = m_compact ? 40 : 52;
    m_button->setFixedHeight(height);
    m_arrow->setFixedSize(m_compact ? 38 : 46, height);

    const int available = std::max(0, m_title->width());
    m_title->setText(m_title->fontMetrics().elidedText(title, Qt::ElideRight, available));
    m_title->setToolTip(m_title->text() == title ? QString() : title);
    m_subtitle->setText(m_subtitle->fontMetrics().elidedText(subtitle, Qt::ElideRight, std::max(0, m_subtitle->width())));
    m_subtitle->setToolTip(m_subtitle->text() == subtitle ? QString() : subtitle);
    update();
}

void HeroPanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    // the labels only have their new size after the layout ran
    layout()->activate();
    updateTexts();
}

void HeroPanel::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    switch (event->type()) {
        case QEvent::FontChange:
        case QEvent::StyleChange:
            updateMetrics();
            updateTexts();
            break;
        case QEvent::LanguageChange:
            updateTexts();
            break;
        default:
            break;
    }
}
