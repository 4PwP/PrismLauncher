// SPDX-License-Identifier: GPL-3.0-only
/*
 *  PrismLaucher - Minecraft Launcher
 *  Copyright (C) 2022 Rachel Powers <508861+Ryex@users.noreply.github.com>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 */

#include "SubTaskProgressBar.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QProgressBar>
#include <QStyle>
#include <QVBoxLayout>

namespace {
/// Always a single line, which leaves out the middle if there isn't enough space
class ShortenedLabel : public QLabel {
   public:
    explicit ShortenedLabel(QWidget* parent) : QLabel(parent) { setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed); }

   protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter painter(this);
        const QRect area = contentsRect();
        style()->drawItemText(&painter, area, Qt::AlignVCenter | Qt::AlignLeading | Qt::TextSingleLine, palette(), isEnabled(),
                              fontMetrics().elidedText(text(), Qt::ElideMiddle, area.width()), foregroundRole());
    }
};
}  // namespace

SubTaskProgressBar::SubTaskProgressBar(QWidget* parent)
    : QWidget(parent), m_status(new ShortenedLabel(this)), m_details(new QLabel(this)), m_bar(new QProgressBar(this))
{
    QFont small = font();
    small.setPointSizeF(small.pointSizeF() * 0.9);
    for (auto* label : { m_status, m_details }) {
        label->setFont(small);
        label->setTextFormat(Qt::PlainText);
    }
    m_details->setObjectName("mutedLabel");
    m_bar->setObjectName("thinProgressBar");
    m_bar->setTextVisible(false);

    auto* texts = new QHBoxLayout;
    texts->setSpacing(16);
    texts->addWidget(m_status, 1);
    texts->addWidget(m_details);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(5);
    layout->addLayout(texts);
    layout->addWidget(m_bar);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void SubTaskProgressBar::setRange(int min, int max)
{
    m_bar->setRange(min, max);
}

void SubTaskProgressBar::setValue(int value)
{
    m_bar->setValue(value);
}

void SubTaskProgressBar::setStatus(const QString& status)
{
    if (m_status->text() != status) {
        m_status->setText(status);
        m_status->setToolTip(status);
    }
}

void SubTaskProgressBar::setDetails(const QString& details)
{
    m_details->setText(singleLine(details));
}

QString SubTaskProgressBar::singleLine(QString text)
{
    return text.trimmed().replace('\n', QStringLiteral("  \u00b7  "));
}
