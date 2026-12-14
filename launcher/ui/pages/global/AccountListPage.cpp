// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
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
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "AccountListPage.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QListView>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include "Application.h"
#include "ui/AccountTextures.h"
#include "ui/dialogs/ChooseOfflineNameDialog.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/MSALoginDialog.h"
#include "ui/dialogs/skins/SkinManageDialog.h"
#include "ui/widgets/PlayerFigure.h"

namespace {
QString typeName(const MinecraftAccount& account)
{
    return account.accountType() == AccountType::Offline ? AccountListPage::tr("Offline") : AccountListPage::tr("Microsoft");
}

QString statusText(const QModelIndex& index)
{
    return index.siblingAtColumn(AccountList::StatusColumn).data().toString();
}

/// One card per account: face, name, and what kind of account it is
class AccountDelegate : public QStyledItemDelegate {
   public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& /*index*/) const override
    {
        return { 200, qMax(64, 2 * option.fontMetrics.height() + 28) };
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const auto account = index.data(AccountList::PointerRole).value<MinecraftAccountPtr>();
        if (account == nullptr) {
            return;
        }
        const bool isDefault = index.data(Qt::CheckStateRole).value<Qt::CheckState>() == Qt::Checked;
        const bool selected = option.state & QStyle::State_Selected;
        const QPalette& palette = option.palette;
        const QColor text = palette.color(QPalette::Text);
        const auto faded = [](QColor color, float alpha) {
            color.setAlphaF(alpha);
            return color;
        };

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);

        const QRectF card = option.rect.toRectF().adjusted(2.5, 3.5, -2.5, -3.5);
        if (selected) {
            painter->setPen(QPen(palette.color(QPalette::Highlight), 1.2));
            painter->setBrush(faded(palette.color(QPalette::Highlight), 0.16F));
        } else {
            painter->setPen(QPen(faded(text, 0.1F), 1));
            painter->setBrush(faded(text, option.state & QStyle::State_MouseOver ? 0.08F : 0.03F));
        }
        painter->drawRoundedRect(card, 12, 12);

        constexpr qreal faceSize = 36;
        const QRectF faceRect(card.left() + 12, card.center().y() - faceSize / 2, faceSize, faceSize);
        QPixmap face = account->getFace(static_cast<int>(faceSize) * 2, static_cast<int>(faceSize) * 2);
        if (face.isNull()) {
            face = QIcon::fromTheme("noaccount").pixmap(static_cast<int>(faceSize) * 2);
        }
        QPainterPath clip;
        clip.addRoundedRect(faceRect, 8, 8);
        painter->save();
        painter->setClipPath(clip);
        painter->drawPixmap(faceRect, face, face.rect().toRectF());
        painter->restore();

        QRectF textRect = card.adjusted(faceSize + 24, 8, -12, -8);
        if (isDefault) {
            const QString label = AccountListPage::tr("Default");
            QFont small = option.font;
            small.setPointSizeF(qMax(6.0, small.pointSizeF() * 0.85));
            small.setWeight(QFont::Medium);
            painter->setFont(small);
            const QFontMetricsF metrics(small);
            const QSizeF size(metrics.horizontalAdvance(label) + 14, metrics.height() + 4);
            const QRectF badge(QPointF(textRect.right() - size.width(), card.center().y() - size.height() / 2), size);
            painter->setPen(Qt::NoPen);
            painter->setBrush(palette.color(QPalette::Highlight));
            painter->drawRoundedRect(badge, size.height() / 2, size.height() / 2);
            painter->setPen(palette.color(QPalette::HighlightedText));
            painter->drawText(badge, Qt::AlignCenter, label);
            textRect.setRight(badge.left() - 8);
        }

        const QRectF nameRect(textRect.left(), textRect.top(), textRect.width(), textRect.height() / 2);
        const QRectF typeRect(textRect.left(), nameRect.bottom(), textRect.width(), textRect.height() / 2);
        QFont nameFont = option.font;
        nameFont.setWeight(QFont::DemiBold);
        painter->setFont(nameFont);
        painter->setPen(text);
        painter->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter,
                          QFontMetricsF(nameFont).elidedText(index.data().toString(), Qt::ElideRight, nameRect.width()));
        painter->setFont(option.font);
        painter->setPen(faded(text, 0.62F));
        painter->drawText(typeRect, Qt::AlignLeft | Qt::AlignVCenter,
                          option.fontMetrics.elidedText(typeName(*account), Qt::ElideRight, static_cast<int>(typeRect.width())));
        painter->restore();
    }
};
}  // namespace

AccountListPage::AccountListPage(QWidget* parent)
    : QWidget(parent)
    , m_accounts(APPLICATION->accounts())
    , m_list(new QListView(this))
    , m_addMicrosoft(new QPushButton(this))
    , m_addOffline(new QPushButton(this))
    , m_figure(new PlayerFigure(this))
    , m_name(new QLabel(this))
    , m_status(new QLabel(this))
    , m_skins(new QPushButton(this))
    , m_delete(new QPushButton(this))
    , m_menu(new QMenu(this))
    , m_default(m_menu->addAction({}, this, &AccountListPage::toggleDefault))
    , m_refresh(m_menu->addAction({}, this, &AccountListPage::refresh))
    , m_moveUp(m_menu->addAction({}, this, [this] { move(-1); }))
    , m_moveDown(m_menu->addAction({}, this, [this] { move(1); }))
{
    m_menu->addSeparator();
    m_remove = m_menu->addAction({}, this, &AccountListPage::remove);

    m_list->setObjectName(QStringLiteral("accountList"));
    m_list->setModel(m_accounts);
    m_list->setModelColumn(AccountList::ProfileNameColumn);
    m_list->setItemDelegate(new AccountDelegate(m_list));
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    m_list->setMouseTracking(true);
    connect(m_list, &QListView::customContextMenuRequested, this, &AccountListPage::showContextMenu);
    connect(m_list, &QListView::activated, this, [this](const QModelIndex& index) { m_accounts->setDefaultAccount(m_accounts->at(index.row())); });
    connect(m_list->selectionModel(), &QItemSelectionModel::selectionChanged, this, &AccountListPage::updateDetails);

    for (const auto signal : { &AccountList::listChanged, &AccountList::listActivityChanged, &AccountList::defaultAccountChanged }) {
        connect(m_accounts, signal, this, &AccountListPage::ensureSelection);
    }

    m_addMicrosoft->setObjectName(QStringLiteral("primaryButton"));
    // Signing in doesn't work without a client identifier
    m_addMicrosoft->setVisible(APPLICATION->capabilities() & Application::SupportsMSA);
    connect(m_addMicrosoft, &QPushButton::clicked, this, &AccountListPage::addMicrosoft);
    connect(m_addOffline, &QPushButton::clicked, this, &AccountListPage::addOffline);

    auto* left = new QVBoxLayout;
    left->setSpacing(8);
    left->addWidget(m_list, 1);
    left->addWidget(m_addMicrosoft);
    left->addWidget(m_addOffline);

    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("card"));
    m_figure->setMinimumSize(200, 220);

    QFont nameFont = m_name->font();
    nameFont.setWeight(QFont::DemiBold);
    nameFont.setPointSizeF(qMax(8.0, nameFont.pointSizeF()) * 1.6);
    m_name->setFont(nameFont);
    for (auto* label : { m_name, m_status }) {
        label->setTextFormat(Qt::PlainText);
        label->setAlignment(Qt::AlignCenter);
        label->setWordWrap(true);
    }
    m_status->setObjectName(QStringLiteral("mutedLabel"));

    m_skins->setObjectName(QStringLiteral("primaryButton"));
    connect(m_skins, &QPushButton::clicked, this, &AccountListPage::manageSkins);
    m_delete->setObjectName(QStringLiteral("dangerButton"));
    connect(m_delete, &QPushButton::clicked, this, &AccountListPage::remove);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    buttons->addStretch(1);
    buttons->addWidget(m_skins);
    buttons->addWidget(m_delete);
    buttons->addStretch(1);

    auto* right = new QVBoxLayout(card);
    right->setContentsMargins(16, 12, 16, 18);
    right->setSpacing(4);
    right->addWidget(m_figure, 1);
    right->addWidget(m_name);
    right->addWidget(m_status);
    right->addSpacing(10);
    right->addLayout(buttons);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);
    layout->addLayout(left, 2);
    layout->addWidget(card, 3);

    retranslate();
}

void AccountListPage::retranslate()
{
    m_addMicrosoft->setText(tr("Add &Microsoft Account"));
    m_addOffline->setText(tr("Add &Offline Account"));
    m_skins->setText(tr("Change &Skin or Cape"));
    m_delete->setText(tr("Delete"));
    m_delete->setToolTip(tr("Remove this account from the launcher"));
    m_refresh->setText(tr("&Refresh"));
    m_refresh->setToolTip(tr("Refresh the account tokens"));
    m_moveUp->setText(tr("Move &Up"));
    m_moveDown->setText(tr("Move &Down"));
    m_remove->setText(tr("Remo&ve Account"));
    ensureSelection();
}

QModelIndex AccountListPage::selectedIndex() const
{
    return m_list->selectionModel()->selectedIndexes().value(0);
}

MinecraftAccountPtr AccountListPage::selectedAccount() const
{
    return selectedIndex().data(AccountList::PointerRole).value<MinecraftAccountPtr>();
}

void AccountListPage::ensureSelection()
{
    if (!selectedIndex().isValid() && m_accounts->count() > 0) {
        int row = 0;
        for (int i = 0; i < m_accounts->count(); ++i) {
            if (m_accounts->at(i) == m_accounts->defaultAccount()) {
                row = i;
            }
        }
        m_list->setCurrentIndex(m_accounts->index(row, AccountList::ProfileNameColumn));
    }
    updateDetails();
}

void AccountListPage::updateDetails()
{
    const QModelIndex index = selectedIndex();
    const auto account = selectedAccount();
    for (auto* widget : std::initializer_list<QWidget*>{ m_skins, m_delete }) {
        widget->setVisible(account != nullptr);
    }
    if (account == nullptr) {
        m_name->setText(tr("No accounts yet"));
        m_status->setText(tr("Add the Microsoft account you own Minecraft with to start playing."));
        m_figure->setSkin({}, false);
        m_figure->setCape({});
        m_shownAccount.clear();
        return;
    }

    const bool ready = !account->isActive();
    const bool online = account->accountType() != AccountType::Offline;
    const bool isDefault = m_accounts->defaultAccount() == account;

    m_name->setText(account->profileName());
    m_status->setText(online ? tr("%1 account, %2", "type and status").arg(typeName(*account), statusText(index))
                             : tr("Offline account, only for playing without online servers"));

    m_skins->setVisible(online);
    m_skins->setEnabled(ready);
    m_default->setText(isDefault ? tr("Stop Using by &Default") : tr("Set as &Default"));
    m_default->setEnabled(ready);
    m_refresh->setEnabled(ready && online);
    m_remove->setEnabled(ready);
    m_delete->setEnabled(ready);
    m_moveUp->setEnabled(index.row() > 0);
    m_moveDown->setEnabled(index.row() < m_accounts->count() - 1);

    const auto& profile = account->accountData()->minecraftProfile;
    if (m_shownAccount != account->internalId() || m_shownSkin != profile.skin.data || m_shownCape != profile.currentCape) {
        m_shownAccount = account->internalId();
        m_shownSkin = profile.skin.data;
        m_shownCape = profile.currentCape;
        m_figure->setSkin(AccountTextures::skin(*account), AccountTextures::isSlim(*account));
        AccountTextures::withCape(*account, this, [this, shown = m_shownAccount](const QImage& cape) {
            // Something else may have been selected in the meantime
            if (m_shownAccount == shown) {
                m_figure->setCape(cape);
            }
        });
    }
}

void AccountListPage::showContextMenu(const QPoint& pos)
{
    if (m_list->indexAt(pos).isValid()) {
        m_menu->exec(m_list->viewport()->mapToGlobal(pos));
    }
}

void AccountListPage::addMicrosoft()
{
    if (const auto account = MSALoginDialog::newAccount(this)) {
        m_accounts->addAccount(account);
        if (m_accounts->count() == 1) {
            m_accounts->setDefaultAccount(account);
        }
    }
}

void AccountListPage::addOffline()
{
    if (!m_accounts->anyAccountIsValid()) {
        QMessageBox::warning(this, tr("Error"),
                             tr("You must add a Microsoft account that owns Minecraft before you can add an offline account."
                                "<br><br>"
                                "If you have lost your account you can contact Microsoft for support."));
        return;
    }

    ChooseOfflineNameDialog dialog(tr("Please enter your desired username to add your offline account."), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    if (const MinecraftAccountPtr account = MinecraftAccount::createOffline(dialog.getUsername())) {
        account->login()->start();  // The task will complete here.
        m_accounts->addAccount(account);
        if (m_accounts->count() == 1) {
            m_accounts->setDefaultAccount(account);
        }
    }
}

void AccountListPage::remove()
{
    const auto account = selectedAccount();
    if (account == nullptr) {
        return;
    }
    const auto response = CustomMessageBox::selectable(this, tr("Remove account?"),
                                                       tr("Do you really want to remove %1?").arg(account->profileName().toHtmlEscaped()),
                                                       QMessageBox::Question, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                              ->exec();
    // The list may have changed while the question was open
    if (response == QMessageBox::Yes && selectedAccount() == account) {
        m_accounts->removeAccount(selectedIndex());
    }
}

void AccountListPage::refresh()
{
    if (const auto account = selectedAccount()) {
        m_accounts->requestRefresh(account->internalId());
    }
}

void AccountListPage::toggleDefault()
{
    const auto account = selectedAccount();
    m_accounts->setDefaultAccount(account == m_accounts->defaultAccount() ? nullptr : account);
}

void AccountListPage::manageSkins()
{
    if (const auto account = selectedAccount()) {
        SkinManageDialog(this, account).exec();
        updateDetails();
    }
}

void AccountListPage::move(int delta)
{
    if (const auto index = selectedIndex(); index.isValid()) {
        m_accounts->moveAccount(index, delta);
    }
}
