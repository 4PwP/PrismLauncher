// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (C) 2024 TheKodeToad <TheKodeToad@proton.me>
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

#include "LogPage.h"
#include "ui_LogPage.h"

#include "Application.h"

#include <QAction>
#include <QComboBox>
#include <QMenu>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QToolButton>
#include <QIdentityProxyModel>
#include <QScrollBar>
#include <QShortcut>

#include "launch/LaunchTask.h"
#include "settings/Setting.h"

#include "ui/GuiUtil.h"
#include "ui/themes/ThemeManager.h"

#include <BuildConfig.h>

QVariant LogFormatProxyModel::data(const QModelIndex& index, int role) const
{
    const LogColors& colors = APPLICATION->themeManager()->getLogColors();

    switch (role) {
        case Qt::FontRole:
            return m_font;
        case Qt::ForegroundRole: {
            MessageLevel level = static_cast<MessageLevel::Enum>(QIdentityProxyModel::data(index, LogModel::LevelRole).toInt());
            QColor result = colors.foreground.value(level);

            if (result.isValid())
                return result;

            break;
        }
        case Qt::BackgroundRole: {
            MessageLevel level = static_cast<MessageLevel::Enum>(QIdentityProxyModel::data(index, LogModel::LevelRole).toInt());
            QColor result = colors.background.value(level);

            if (result.isValid())
                return result;

            break;
        }
    }

    return QIdentityProxyModel::data(index, role);
}

QModelIndex LogFormatProxyModel::find(const QModelIndex& start, const QString& value, bool reverse) const
{
    QModelIndex parentIndex = parent(start);
    auto compare = [this, start, parentIndex, value](int r) -> QModelIndex {
        QModelIndex idx = index(r, start.column(), parentIndex);
        if (!idx.isValid() || idx == start) {
            return QModelIndex();
        }
        QVariant v = data(idx, Qt::DisplayRole);
        QString t = v.toString();
        if (t.contains(value, Qt::CaseInsensitive))
            return idx;
        return QModelIndex();
    };
    if (reverse) {
        int from = start.row();
        int to = 0;

        for (int i = 0; i < 2; ++i) {
            for (int r = from; (r >= to); --r) {
                auto idx = compare(r);
                if (idx.isValid())
                    return idx;
            }
            // prepare for the next iteration
            from = rowCount() - 1;
            to = start.row();
        }
    } else {
        int from = start.row();
        int to = rowCount(parentIndex);

        for (int i = 0; i < 2; ++i) {
            for (int r = from; (r < to); ++r) {
                auto idx = compare(r);
                if (idx.isValid())
                    return idx;
            }
            // prepare for the next iteration
            from = 0;
            to = start.row();
        }
    }
    return QModelIndex();
}

LogPage::LogPage(BaseInstance* instance, QWidget* parent)
    : QWidget(parent), ui(new Ui::LogPage), m_instance(instance), m_toBottom(new QToolButton(this))
{
    ui->setupUi(this);

    auto* menu = new QMenu(this);
    m_follow = menu->addAction(QString());
    m_wrap = menu->addAction(QString());
    m_color = menu->addAction(QString());
    for (auto* action : { m_follow, m_wrap, m_color }) {
        action->setCheckable(true);
        action->setChecked(true);
    }
    menu->addSeparator();
    m_clear = menu->addAction({}, this, &LogPage::clear);
    ui->moreButton->setMenu(menu);
    connect(m_follow, &QAction::toggled, this, &LogPage::UIToModelState);
    connect(m_wrap, &QAction::toggled, this, [this](bool checked) {
        ui->text->setWordWrap(checked);
        UIToModelState();
    });
    connect(m_color, &QAction::toggled, this, [this](bool checked) {
        ui->text->setColorLines(checked);
        UIToModelState();
    });

    // Only there while it's of use, on top of the text
    m_toBottom->setObjectName(QStringLiteral("toBottomButton"));
    m_toBottom->setArrowType(Qt::NoArrow);
    m_toBottom->setCursor(Qt::ArrowCursor);
    m_toBottom->hide();
    connect(m_toBottom, &QToolButton::clicked, ui->text, &LogView::scrollToBottom);
    auto* bar = ui->text->verticalScrollBar();
    connect(bar, &QScrollBar::valueChanged, this, &LogPage::placeToBottomButton);
    connect(bar, &QScrollBar::rangeChanged, this, &LogPage::placeToBottomButton);
    ui->text->installEventFilter(this);

    connect(ui->gameBox, &QComboBox::activated, this, [this](int index) {
        if (auto* task = m_instance->launchTasks().value(index)) {
            setInstanceLaunchTaskChanged(task, true);
        }
    });

    m_proxy = new LogFormatProxyModel(this);

    // set up fonts in the log proxy
    {
        QString fontFamily = APPLICATION->settings()->get("ConsoleFont").toString();
        bool conversionOk = false;
        int fontSize = APPLICATION->settings()->get("ConsoleFontSize").toInt(&conversionOk);
        if (!conversionOk) {
            fontSize = 11;
        }
        m_proxy->setFont(QFont(fontFamily, fontSize));
    }

    ui->text->setModel(m_proxy);

    // set up instance and launch process recognition
    {
        auto launchTask = m_instance->getLaunchTask();
        if (launchTask) {
            setInstanceLaunchTaskChanged(launchTask, true);
        }
        connect(m_instance, &BaseInstance::launchTaskChanged, this, &LogPage::onInstanceLaunchTaskChanged);
    }

    auto findShortcut = new QShortcut(QKeySequence(QKeySequence::Find), this);
    connect(findShortcut, &QShortcut::activated, this, &LogPage::findActivated);
    auto findNextShortcut = new QShortcut(QKeySequence(QKeySequence::FindNext), this);
    connect(findNextShortcut, &QShortcut::activated, this, &LogPage::findNextActivated);
    connect(ui->searchBar, &QLineEdit::returnPressed, this, &LogPage::find);
    auto findPreviousShortcut = new QShortcut(QKeySequence(QKeySequence::FindPrevious), this);
    connect(findPreviousShortcut, &QShortcut::activated, this, &LogPage::findPreviousActivated);

    updateGames();
    retranslate();
}

LogPage::~LogPage()
{
    delete ui;
}

bool LogPage::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == ui->text && (event->type() == QEvent::Resize || event->type() == QEvent::Move)) {
        placeToBottomButton();
    }
    return QWidget::eventFilter(watched, event);
}

void LogPage::placeToBottomButton()
{
    const auto* bar = ui->text->verticalScrollBar();
    m_toBottom->setVisible(bar->maximum() - bar->value() > 1);
    const QSize size = m_toBottom->sizeHint();
    const QRect area = ui->text->geometry();
    m_toBottom->setGeometry(QRect(QPoint(area.center().x() - size.width() / 2, area.bottom() - size.height() - 10), size));
    m_toBottom->raise();
}

void LogPage::updateGames()
{
    const auto tasks = m_instance->launchTasks();
    ui->gameBox->clear();
    for (const auto* task : tasks) {
        ui->gameBox->addItem(tr("Game %1").arg(task->number()));
    }
    ui->gameBox->setCurrentIndex(static_cast<int>(tasks.indexOf(m_process)));
    ui->gameBox->setVisible(tasks.size() > 1);
}

void LogPage::modelStateToUI()
{
    // Changing one of them writes all of them back
    const bool follow = !m_model->suspended();
    const bool wrap = m_model->wrapLines();
    const bool color = m_model->colorLines();
    const QSignalBlocker followBlocker(m_follow);
    const QSignalBlocker wrapBlocker(m_wrap);
    const QSignalBlocker colorBlocker(m_color);
    m_follow->setChecked(follow);
    m_wrap->setChecked(wrap);
    m_color->setChecked(color);
    ui->text->setWordWrap(wrap);
    ui->text->setColorLines(color);
}

void LogPage::UIToModelState()
{
    if (!m_model) {
        return;
    }
    m_model->setLineWrap(m_wrap->isChecked());
    m_model->setColorLines(m_color->isChecked());
    m_model->suspend(!m_follow->isChecked());
}

void LogPage::setInstanceLaunchTaskChanged(LaunchTask* proc, bool initial)
{
    m_process = proc;
    if (m_process) {
        m_model = proc->getLogModel();
        m_proxy->setSourceModel(m_model.get());
        if (initial) {
            modelStateToUI();
        } else {
            UIToModelState();
        }
    } else {
        m_proxy->setSourceModel(nullptr);
        m_model.reset();
    }
}

void LogPage::onInstanceLaunchTaskChanged(LaunchTask* proc)
{
    setInstanceLaunchTaskChanged(proc, false);
    updateGames();
}

bool LogPage::apply()
{
    return true;
}

bool LogPage::shouldDisplay() const
{
    return true;
}

void LogPage::on_btnPaste_clicked()
{
    if (!m_model) {
        return;
    }

    // FIXME: turn this into a proper task and move the upload logic out of GuiUtil!
    m_model->append(MessageLevel::Launcher,
                    QString("Log upload triggered at: %1").arg(QDateTime::currentDateTime().toString(Qt::RFC2822Date)));
    auto url = GuiUtil::uploadPaste(tr("Minecraft Log"), m_model->toPlainText(), this);
    if (!url) {
        m_model->append(MessageLevel::Error, QString("Log upload failed: %1").arg(url.error()));
    } else if (!url->has_value()) {
        m_model->append(MessageLevel::Error, QString("Log upload canceled"));
    } else {
        m_model->append(MessageLevel::Launcher, QString("Log uploaded to: %1").arg(url->value()));
    }
}

void LogPage::on_btnCopy_clicked()
{
    if (!m_model)
        return;
    m_model->append(MessageLevel::Launcher, QString("Clipboard copy at: %1").arg(QDateTime::currentDateTime().toString(Qt::RFC2822Date)));
    GuiUtil::setClipboardText(m_model->toPlainText());
}

void LogPage::clear()
{
    if (!m_model)
        return;
    m_model->clear();
    m_container->refreshContainer();
}

void LogPage::find()
{
    auto modifiers = QApplication::keyboardModifiers();
    bool reverse = modifiers & Qt::ShiftModifier;
    ui->text->findNext(ui->searchBar->text(), reverse);
}

void LogPage::findNextActivated()
{
    ui->text->findNext(ui->searchBar->text(), false);
}

void LogPage::findPreviousActivated()
{
    ui->text->findNext(ui->searchBar->text(), true);
}

void LogPage::findActivated()
{
    // focus the search bar if it doesn't have focus
    if (!ui->searchBar->hasFocus()) {
        ui->searchBar->setFocus();
        ui->searchBar->selectAll();
    }
}

void LogPage::retranslate()
{
    ui->retranslateUi(this);
    ui->moreButton->setToolTip(tr("Options"));
    ui->moreButton->setAccessibleName(tr("Options"));
    m_follow->setText(tr("&Keep Updating"));
    m_wrap->setText(tr("&Wrap Lines"));
    m_color->setText(tr("Color &Lines"));
    m_clear->setText(tr("Cl&ear"));
    m_toBottom->setText(tr("Jump to Newest"));
    updateGames();
}
