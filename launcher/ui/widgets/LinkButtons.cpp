// SPDX-License-Identifier: GPL-3.0-only

#include "LinkButtons.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QUrl>

#include "DesktopServices.h"

LinkButtons::LinkButtons(QWidget* parent) : QWidget(parent), m_layout(new QHBoxLayout(this))
{
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(8);
    m_layout->addStretch();
    hide();
}

void LinkButtons::setLinks(const QList<QPair<QString, QString>>& links)
{
    if (m_links == links) {
        return;
    }
    m_links = links;
    while (m_layout->count() > 1) {
        const auto* item = m_layout->takeAt(0);
        item->widget()->hide();
        item->widget()->deleteLater();
        delete item;
    }
    for (const auto& [name, address] : links) {
        const QUrl url(address);
        // They come from other people, so nothing but websites
        if (url.scheme() != "https" && url.scheme() != "http") {
            continue;
        }
        auto* button = new QPushButton(name, this);
        button->setToolTip(url.toDisplayString());
        button->setAutoDefault(false);
        connect(button, &QPushButton::clicked, this, [url] { DesktopServices::openUrl(url); });
        m_layout->insertWidget(m_layout->count() - 1, button);
    }
    setVisible(m_layout->count() > 1);
}
