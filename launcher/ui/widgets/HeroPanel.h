// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Graphite - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#pragma once

#include <QWidget>

class MinecraftInstance;
class QLabel;
class QMenu;
class QPushButton;
class QToolButton;

/// The stage below the instance grid: what is going to be launched, the button to do so, and who is playing.
class HeroPanel : public QWidget {
    Q_OBJECT
   public:
    explicit HeroPanel(QWidget* parent = nullptr);

    /// @param instance selected instance, may be null
    /// @param hasInstances whether there is anything that could be selected
    void showInstance(MinecraftInstance* instance, bool hasInstances);

    /// Reduces the panel to a single row for windows that are not very tall
    bool isCompact() const { return m_compact; }
    void setCompact(bool compact);

   signals:
    void launchRequested();
    void killRequested();
    void createRequested();
    /// Emitted before the menu next to the launch button opens, to be filled by the receiver
    void aboutToShowMenu(QMenu* menu);

   protected:
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

   private:
    enum class Mode { Create, Select, Launch, Kill };

    void updateTexts();
    void updateMetrics();
    void buttonClicked();

    Mode m_mode = Mode::Select;
    bool m_compact = false;
    bool m_canLaunch = false;
    QString m_name;
    QString m_description;

    QLabel* m_title;
    QLabel* m_subtitle;
    QPushButton* m_button;
    QToolButton* m_arrow;
};
