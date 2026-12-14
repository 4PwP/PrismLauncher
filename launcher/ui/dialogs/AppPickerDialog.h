// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QDialog>
#include <QString>
#include <optional>

class QLineEdit;
class QListWidget;
class QPushButton;

/// Lists the installed applications
class AppPickerDialog : public QDialog {
    Q_OBJECT

   public:
    struct App {
        QString name;
        /// Can be passed to Commandline::splitArgs(). The file to open goes at the end
        QString command;
    };

    /// Lets the user pick one. Those that can open the given type of file come first
    static std::optional<App> pick(QWidget* parent, const QString& title, const QString& mimeType = {}, const QString& search = {});

   private:
    AppPickerDialog(QWidget* parent, const QString& title, const QString& mimeType, const QString& search);

    void addApps(const QString& mimeType);
    void filter(const QString& text);
    void browse();

    QLineEdit* m_search;
    QListWidget* m_list;
    QPushButton* m_choose;
    std::optional<App> m_result;
};
