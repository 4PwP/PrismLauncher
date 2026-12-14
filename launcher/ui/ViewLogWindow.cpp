#include <QCloseEvent>
#include <QLayout>
#include <QScreen>

#include "ViewLogWindow.h"

#include "ui/pages/instance/OtherLogsPage.h"

ViewLogWindow::ViewLogWindow(QWidget* parent)
    : QMainWindow(parent), m_page(new OtherLogsPage("launcher-logs", tr("Launcher Logs"), "Launcher-Logs", nullptr, parent))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowIcon(QIcon::fromTheme("log"));
    setWindowTitle(tr("View Launcher Logs"));
    setCentralWidget(m_page);
    // The margins of the window itself belong to its frame
    m_page->layout()->setContentsMargins(14, 0, 14, 14);
    setMinimumSize(640, 420);
    // Wide enough for most messages to fit into a single line
    resize(QSize(1060, 720).boundedTo(screen()->availableSize() - QSize(50, 50)));
    m_page->opened();
    show();
}

void ViewLogWindow::closeEvent(QCloseEvent* event)
{
    m_page->closed();
    emit isClosing();
    event->accept();
}
