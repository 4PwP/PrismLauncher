/// SPDX-License-Identifier: GPL-3.0-only
/*
 *  PrismLaucher - Minecraft Launcher
 *  Copyright (C) 2023 Rachel Powers <508861+Ryex@users.noreply.github.com>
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

#include "ProgressDialog.h"
#include <QPoint>
#include "ui_ProgressDialog.h"

#include <QDebug>
#include <QKeyEvent>
#include <limits>

#include "tasks/Task.h"

#include "ui/widgets/SubTaskProgressBar.h"

// map a value in a numeric range of an arbitrary type to between 0 and INT_MAX
// for getting the best precision out of the qt progress bar
template <typename T>
std::tuple<int, int> map_int_zero_max(T current, T range_max, T range_min)
    requires(std::is_arithmetic_v<T>)
{
    int int_max = std::numeric_limits<int>::max();

    auto type_range = range_max - range_min;
    if (type_range == 0) {
        return { 0, int_max };
    }
    double percentage = static_cast<double>(current - range_min) / static_cast<double>(type_range);
    int mapped_current = percentage * int_max;

    return { mapped_current, int_max };
}

ProgressDialog::ProgressDialog(QWidget* parent) : QDialog(parent), ui(new Ui::ProgressDialog)
{
    ui->setupUi(this);
    ui->taskProgressContainer->setHidden(true);
    this->setWindowFlags(this->windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setAttribute(Qt::WidgetAttribute::WA_QuitOnClose, true);
    changeProgress(0, 100);
    updateSize(true);
    hideSkipButton();
}

void ProgressDialog::hideSkipButton()
{
    ui->skipButton->setEnabled(false);
    ui->skipButton->setVisible(false);
    updateSize();
}

void ProgressDialog::showSkipButton(const QString& label)
{
    ui->skipButton->setAutoDefault(false);
    ui->skipButton->setDefault(false);
    ui->skipButton->setFocusPolicy(Qt::ClickFocus);
    ui->skipButton->setEnabled(true);
    ui->skipButton->setVisible(true);
    ui->skipButton->setText(label);
    updateSize();
}

void ProgressDialog::on_skipButton_clicked(bool checked)
{
    Q_UNUSED(checked);
    requestAbort();
}

void ProgressDialog::requestAbort()
{
    if (m_task == nullptr || !m_task->isRunning()) {
        return;
    }
    if (!m_abortTimer.isActive()) {
        // Some steps can't be interrupted. Try again until it gets to one where that's possible
        connect(&m_abortTimer, &QTimer::timeout, this, &ProgressDialog::requestAbort, Qt::UniqueConnection);
        m_abortTimer.start(200);
        ui->skipButton->setText(tr("Stopping..."));
        ui->skipButton->setEnabled(false);
    }
    m_task->abort();
    Task::stopWaiting();
}

ProgressDialog::~ProgressDialog()
{
    for (const auto& conn : this->m_taskConnections) {
        disconnect(conn);
    }
    delete ui;
}

void ProgressDialog::updateSize(bool recenterParent)
{
    constexpr int width = 520;
    auto* layout = this->layout();
    layout->activate();
    const int wanted = layout->hasHeightForWidth() ? layout->totalHeightForWidth(width) : layout->totalSizeHint().height();
    // Shrinking whenever something is done would make it jump around all the time
    const QSize newSize(width, std::max({ wanted, minimumHeight(), 60 }));
    const QSize lastSize = size();
    const QPoint lastPos = pos();
    if (newSize != minimumSize()) {
        setFixedSize(newSize);
    } else if (!recenterParent) {
        return;
    }

    const auto* parent = parentWidget();
    if (recenterParent && parent != nullptr) {
        move(std::max(0, parent->x() + ((parent->width() - newSize.width()) / 2)),
             std::max(0, parent->y() + ((parent->height() - newSize.height()) / 2)));
    } else if (lastSize != newSize) {
        // center on old position after resize
        move(std::max(0, lastPos.x() + ((lastSize.width() - newSize.width()) / 2)),
             std::max(0, lastPos.y() + ((lastSize.height() - newSize.height()) / 2)));
    }
}

bool ProgressDialog::event(QEvent* event)
{
    const bool handled = QDialog::event(event);
    // The title bar needs some space as well, and is added right before it gets shown
    if (event->type() == QEvent::ContentsRectChange) {
        updateSize();
    }
    return handled;
}

void ProgressDialog::updateVisibleSteps()
{
    // Everything else waits for its turn instead of needing a scroll bar
    constexpr int maximum = 4;
    for (int i = 0; i < ui->taskProgressLayout->count(); ++i) {
        ui->taskProgressLayout->itemAt(i)->widget()->setVisible(i < maximum);
    }
    updateSize();
}

int ProgressDialog::execWithTask(Task* task)
{
    this->m_task = task;

    if (!task) {
        qDebug() << "Programmer error: Progress dialog created with null task.";
        return QDialog::DialogCode::Accepted;
    }

    QDialog::DialogCode result{};
    if (handleImmediateResult(result)) {
        return result;
    }

    // Connect signals.
    this->m_taskConnections.push_back(connect(task, &Task::started, this, &ProgressDialog::onTaskStarted));
    this->m_taskConnections.push_back(connect(task, &Task::failed, this, &ProgressDialog::onTaskFailed));
    this->m_taskConnections.push_back(connect(task, &Task::succeeded, this, &ProgressDialog::onTaskSucceeded));
    this->m_taskConnections.push_back(connect(task, &Task::status, this, &ProgressDialog::changeStatus));
    this->m_taskConnections.push_back(connect(task, &Task::details, this, &ProgressDialog::changeStatus));
    this->m_taskConnections.push_back(connect(task, &Task::stepProgress, this, &ProgressDialog::changeStepProgress));
    this->m_taskConnections.push_back(connect(task, &Task::progress, this, &ProgressDialog::changeProgress));
    this->m_taskConnections.push_back(connect(task, &Task::aborted, this, &ProgressDialog::hide));
    this->m_taskConnections.push_back(connect(task, &Task::abortStatusChanged, this,
                                                 [this](bool abortable) { ui->skipButton->setEnabled(abortable && !m_abortTimer.isActive()); }));
    this->m_taskConnections.push_back(connect(task, &Task::abortButtonTextChanged, this, [this](const QString& text) {
        if (!m_abortTimer.isActive()) {
            ui->skipButton->setText(text);
        }
    }));

    m_is_multi_step = task->isMultiStep();
    ui->taskProgressContainer->setHidden(!m_is_multi_step);
    updateSize();

    // It's a good idea to start the task after we entered the dialog's event loop :^)
    if (!task->isRunning()) {
        QMetaObject::invokeMethod(task, &Task::start, Qt::QueuedConnection);
    } else {
        changeStatus(task->getStatus());
        changeProgress(task->getProgress(), task->getTotalProgress());
    }

    const int code = QDialog::exec();
    m_abortTimer.stop();
    return code;
}

// TODO: only provide the unique_ptr overloads
int ProgressDialog::execWithTask(std::unique_ptr<Task>&& task)
{
    connect(this, &ProgressDialog::destroyed, task.get(), &Task::deleteLater);
    return execWithTask(task.release());
}
int ProgressDialog::execWithTask(std::unique_ptr<Task>& task)
{
    connect(this, &ProgressDialog::destroyed, task.get(), &Task::deleteLater);
    return execWithTask(task.release());
}

bool ProgressDialog::handleImmediateResult(QDialog::DialogCode& result)
{
    if (m_task->isFinished()) {
        if (m_task->wasSuccessful()) {
            result = QDialog::Accepted;
        } else {
            result = QDialog::Rejected;
        }
        return true;
    }
    return false;
}

Task* ProgressDialog::getTask()
{
    return m_task;
}

void ProgressDialog::onTaskStarted() {}

void ProgressDialog::onTaskFailed([[maybe_unused]] QString failure)
{
    m_abortTimer.stop();
    reject();
    hide();
}

void ProgressDialog::onTaskSucceeded()
{
    m_abortTimer.stop();
    accept();
    hide();
}

void ProgressDialog::changeStatus([[maybe_unused]] const QString& status)
{
    ui->globalStatusLabel->setText(m_task->getStatus());
    ui->globalStatusLabel->adjustSize();
    ui->mutedLabel->setText(SubTaskProgressBar::singleLine(m_task->getDetails()));
    ui->mutedLabel->adjustSize();

    updateSize();
}

void ProgressDialog::addTaskProgress(const TaskStepProgress& progress)
{
    SubTaskProgressBar* task_bar = new SubTaskProgressBar(this);
    taskProgress.insert(progress.uid, task_bar);
    ui->taskProgressLayout->addWidget(task_bar);
    updateVisibleSteps();
}

void ProgressDialog::changeStepProgress(const TaskStepProgress& task_progress)
{
    m_is_multi_step = true;
    if (task_progress.isDone()) {
        if (auto* finished = taskProgress.take(task_progress.uid)) {
            ui->taskProgressLayout->removeWidget(finished);
            finished->hide();
            finished->deleteLater();
            updateVisibleSteps();
        }
        return;
    }
    if (ui->taskProgressContainer->isHidden()) {
        ui->taskProgressContainer->setHidden(false);
        updateSize();
    }

    if (!taskProgress.contains(task_progress.uid))
        addTaskProgress(task_progress);
    auto task_bar = taskProgress.value(task_progress.uid);

    const auto [mapped_current, mapped_total] = map_int_zero_max<qint64>(task_progress.current, task_progress.total, 0);
    if (task_progress.total <= 0) {
        task_bar->setRange(0, 0);
    } else {
        task_bar->setRange(0, mapped_total);
    }

    task_bar->setValue(mapped_current);
    task_bar->setStatus(task_progress.status);
    task_bar->setDetails(task_progress.details);
}

void ProgressDialog::changeProgress(qint64 current, qint64 total)
{
    ui->thinProgressBar->setMaximum(total);
    ui->thinProgressBar->setValue(current);
}

void ProgressDialog::keyPressEvent(QKeyEvent* e)
{
    if (ui->skipButton->isVisible()) {
        if (e->key() == Qt::Key_Escape) {
            on_skipButton_clicked(true);
            return;
        } else if (e->key() == Qt::Key_Tab) {
            ui->skipButton->setFocusPolicy(Qt::StrongFocus);
            ui->skipButton->setFocus();
            ui->skipButton->setAutoDefault(true);
            ui->skipButton->setDefault(true);
            return;
        }
    }
    QDialog::keyPressEvent(e);
}

void ProgressDialog::closeEvent(QCloseEvent* e)
{
    if (m_task && m_task->isRunning()) {
        // Closes by itself once it stopped
        e->ignore();
        requestAbort();
    } else {
        QDialog::closeEvent(e);
    }
}
