#pragma once

#include <QAction>
#include <QMap>
#include <QMenu>
#include <QToolBar>

class WideBar : public QToolBar {
    Q_OBJECT
    // Why: so we can enable / disable alt shortcuts in toolbuttons
    // with toolbuttons using setDefaultAction, theres no alt shortcuts
    Q_PROPERTY(bool useDefaultAction MEMBER m_use_default_action)

   public:
    explicit WideBar(const QString& title, QWidget* parent = nullptr);
    explicit WideBar(QWidget* parent = nullptr);
    ~WideBar() override = default;

    void addAction(QAction* action);
    void addSeparator();

    void insertSpacer(QAction* action);
    QAction* insertSeparator(QAction* before);
    void insertActionBefore(QAction* before, QAction* action);
    void insertActionAfter(QAction* after, QAction* action);
    QAction* insertWidgetBefore(QAction* before, QWidget* widget);

    QMenu* createContextMenu(QWidget* parent = nullptr, const QString& title = QString());

    void removeAction(QAction* action);

    /// Height of the buttons in a vertical bar, or 0 for the usual one
    int buttonHeight() const { return m_buttonHeight; }

   protected:
    bool event(QEvent* event) override;

   private:
    struct BarEntry {
        enum class Type { None, Action, Separator, Spacer } type = Type::None;
        QAction* bar_action = nullptr;
        QAction* menu_action = nullptr;
    };

    auto getMatching(QAction* act) -> QList<BarEntry>::iterator;
    /// Moves the buttons closer together if there isn't enough space, as the menu for the remaining ones is of no use in a vertical bar
    void fitButtons();
    static QAction* followVisibility(QAction* barAction, QAction* action);

   private:
    QList<BarEntry> m_entries;

    bool m_use_default_action = false;
    int m_buttonHeight = 0;
};
