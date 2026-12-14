// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QWidget>

class QHBoxLayout;

/// A row of buttons that open websites, hidden if there are none
class LinkButtons : public QWidget {
    Q_OBJECT

   public:
    explicit LinkButtons(QWidget* parent = nullptr);

    /// Pairs of names and addresses. Those without an address are left out
    void setLinks(const QList<QPair<QString, QString>>& links);

   private:
    QHBoxLayout* m_layout;
    QList<QPair<QString, QString>> m_links;
};
