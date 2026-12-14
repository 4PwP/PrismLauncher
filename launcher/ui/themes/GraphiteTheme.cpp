// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Graphite - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "GraphiteTheme.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QEvent>
#include <QFile>
#include <QFontDatabase>
#include <QInputDialog>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QPainter>
#include <QPaintEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QStyleFactory>
#include <QStyleHints>
#include <QStyleOption>
#include <QTimer>
#include <QToolButton>
#include <QWindow>

#include <algorithm>

#if defined(__GLIBC__)
#include <malloc.h>
#endif

#include "Application.h"
#include "Graphite.h"
#include "HintOverrideProxyStyle.h"
#include "HoverAnimator.h"
#include "ThemeManager.h"
#include "WindowFrame.h"
#include "settings/SettingsObject.h"

namespace {

/// Paints the backdrop of windows before the window itself gets to draw
class BackdropFilter : public QObject {
   public:
    using QObject::QObject;

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Paint) {
            auto* widget = static_cast<QWidget*>(watched);
            if (widget->isWindow()) {
                QPainter painter(widget);
                const QRect area = static_cast<QPaintEvent*>(event)->rect();
                const auto* frame = WindowFrame::of(widget);
                // Copying pixels is a lot cheaper than filling shapes, which only the border needs
                constexpr int border = WindowFrame::cornerRadius;
                const bool touchesBorder = !widget->rect().adjusted(border, border, -border, -border).contains(area);
                if (frame != nullptr && frame->isRounded() && touchesBorder) {
                    paintFramed(painter, widget, *frame);
                } else {
                    Graphite::paintBackdrop(painter, widget, area);
                }
            }
        }
        return false;
    }

   private:
    static void paintFramed(QPainter& painter, const QWidget* window, const WindowFrame& frame)
    {
        // Smooth corners need a brush, as clipping isn't antialiased
        const QPainterPath outline = frame.outline();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.fillPath(outline, Graphite::backdropBrush(window));
        painter.setPen(QPen(Graphite::active()->dark ? QColor(255, 255, 255, 34) : QColor(15, 20, 28, 46), 1));
        painter.drawPath(outline);
    }
};

/// Takes care of what applies to the application rather than to a widget. Stays around when another theme gets selected.
class ApplicationFilter : public QObject {
   public:
    explicit ApplicationFilter(QObject* parent) : QObject(parent)
    {
        // Late enough for closed windows to be deleted
        m_cleanup.setSingleShot(true);
        m_cleanup.setInterval(1500);
        connect(&m_cleanup, &QTimer::timeout, this, [] {
            Graphite::releaseUnusedBackdrops();
#if defined(__GLIBC__)
            // What windows leave behind is usually below something that is still in use, so it isn't returned automatically
            malloc_trim(0);
#endif
        });
    }

    QFont font;

    /// The desktop has fonts for some kinds of widgets, which take precedence over the one for everything
    void restoreFont()
    {
        if (Graphite::active() != nullptr && (QApplication::font() != font || QApplication::font("QLabel") != font)) {
            ITheme::setFontEverywhere(font);
        }
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (Graphite::active() == nullptr) {
            return false;
        }
        switch (event->type()) {
            case QEvent::ThemeChange:
                // The desktop replaces the font of most kinds of widgets whenever any of its settings changes
                if (!m_fontPending) {
                    m_fontPending = true;
                    QMetaObject::invokeMethod(
                        this,
                        [this] {
                            m_fontPending = false;
                            restoreFont();
                        },
                        Qt::QueuedConnection);
                }
                break;
            case QEvent::Show:
                // Without windows nobody gets told about changes, which is the case while starting
                if (watched->isWidgetType() && static_cast<QWidget*>(watched)->isWindow()) {
                    restoreFont();
                }
                if (watched->isWidgetType() && static_cast<QWidget*>(watched)->isWindow() && !event->spontaneous()) {
                    keepAboveMainWindow(static_cast<QWidget*>(watched));
                }
                break;
            case QEvent::Close:
                if (isMainWindow(watched)) {
                    // The others stay open without it
                    for (const auto* window : QApplication::topLevelWidgets()) {
                        if (window->parentWidget() == nullptr && window->windowHandle() != nullptr) {
                            window->windowHandle()->setTransientParent(nullptr);
                        }
                    }
                }
                break;
            case QEvent::WindowActivate:
                // Bring back the dialog that has to be answered first, instead of showing a window that doesn't react
                // Dialogs of the system only have an invisible placeholder here, which can't be activated
                if (auto* modal = QApplication::activeModalWidget(); modal != nullptr && modal != watched && modal->isVisible() &&
                                                                     !modal->testAttribute(Qt::WA_DontShowOnScreen) &&
                                                                     watched->isWidgetType() && static_cast<QWidget*>(watched)->isWindow()) {
                    QMetaObject::invokeMethod(
                        modal,
                        [modal] {
                            if (QApplication::activeModalWidget() == modal && !modal->isActiveWindow()) {
                                // Not possible on Wayland, but activating does the same there
                                if (!QGuiApplication::platformName().startsWith("wayland")) {
                                    modal->raise();
                                }
                                modal->activateWindow();
                            }
                        },
                        Qt::QueuedConnection);
                }
                break;
            case QEvent::Hide:
                if (watched->isWidgetType() && static_cast<QWidget*>(watched)->isWindow() && !event->spontaneous()) {
                    m_cleanup.start();
                }
                break;
            case QEvent::ApplicationDeactivate:
                m_cleanup.start();
                break;
            case QEvent::Wheel:
                // Scrolling through a page must not change whatever happens to be below the cursor
                if (qobject_cast<QComboBox*>(watched) != nullptr || qobject_cast<QAbstractSpinBox*>(watched) != nullptr ||
                    qobject_cast<QSlider*>(watched) != nullptr) {
                    for (auto* parent = static_cast<QWidget*>(watched)->parentWidget(); parent != nullptr; parent = parent->parentWidget()) {
                        if (qobject_cast<QScrollArea*>(parent) != nullptr) {
                            event->ignore();
                            return true;
                        }
                    }
                }
                break;
            case QEvent::WindowTitleChange:
            case QEvent::Polish:
                // Whatever comes first: frames have to be set up before the window is created
                if (watched->isWidgetType() && static_cast<QWidget*>(watched)->isWindow()) {
                    WindowFrame::install(static_cast<QWidget*>(watched));
                    if (event->type() == QEvent::Polish && qobject_cast<QInputDialog*>(watched) != nullptr) {
                        // As narrow as their text otherwise, which leaves little space to type
                        for (auto* child : watched->children()) {
                            if (qobject_cast<QLineEdit*>(child) != nullptr || qobject_cast<QComboBox*>(child) != nullptr) {
                                static_cast<QWidget*>(child)->setMinimumWidth(s_inputWidth);
                            }
                        }
                    }
                }
                break;
            default:
                break;
        }
        return false;
    }

   private:
    static bool isMainWindow(const QObject* object) { return object->property("squareCorners").toBool(); }

    /// Lets the desktop keep all other windows in front of the main one, in the order in which they were used
    static void keepAboveMainWindow(QWidget* shown)
    {
        const auto windows = QApplication::topLevelWidgets();
        const auto main = std::ranges::find_if(windows, [](const QWidget* window) { return isMainWindow(window) && window->isVisible(); });
        if (main == windows.end() || (*main)->windowHandle() == nullptr) {
            return;
        }
        for (auto* window : isMainWindow(shown) ? windows : QWidgetList{ shown }) {
            // Anything with a parent belongs to that one already
            const bool independent = window->parentWidget() == nullptr && (window->windowType() == Qt::Window || window->windowType() == Qt::Dialog);
            if (independent && window != *main && window->windowHandle() != nullptr && window->windowHandle()->transientParent() == nullptr) {
                window->windowHandle()->setTransientParent((*main)->windowHandle());
            }
        }
    }

    static constexpr int s_inputWidth = 380;
    bool m_fontPending = false;
    QTimer m_cleanup;
};

class GraphiteStyle : public HintOverrideProxyStyle {
   public:
    explicit GraphiteStyle(QStyle* style) : HintOverrideProxyStyle(style), m_backdropFilter(new BackdropFilter(this)), m_hoverAnimator(new HoverAnimator(this)) {}

    using HintOverrideProxyStyle::polish;
    using HintOverrideProxyStyle::unpolish;

    void polish(QWidget* widget) override
    {
        HintOverrideProxyStyle::polish(widget);
        if (hasBackdrop(widget)) {
            widget->installEventFilter(m_backdropFilter);
        } else if (isMenu(widget)) {
            // Needed for rounded corners
            widget->setAttribute(Qt::WA_TranslucentBackground);
        } else if (hasHoverAnimation(widget)) {
            m_hoverAnimator->attach(static_cast<QAbstractButton*>(widget));
        }
    }

    void unpolish(QWidget* widget) override
    {
        if (hasBackdrop(widget)) {
            widget->removeEventFilter(m_backdropFilter);
        } else if (isMenu(widget)) {
            widget->setAttribute(Qt::WA_TranslucentBackground, false);
        } else if (hasHoverAnimation(widget)) {
            m_hoverAnimator->detach(static_cast<QAbstractButton*>(widget));
        }
        HintOverrideProxyStyle::unpolish(widget);
    }

    int styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget, QStyleHintReturn* returnData) const override
    {
        if (hint == SH_DialogButtonBox_ButtonsHaveIcons || hint == SH_UnderlineShortcut) {
            return 0;
        }
        return HintOverrideProxyStyle::styleHint(hint, option, widget, returnData);
    }

   private:
    static bool hasHoverAnimation(const QWidget* widget)
    {
        return qobject_cast<const QPushButton*>(widget) != nullptr || qobject_cast<const QToolButton*>(widget) != nullptr;
    }

    /// The list of a combo box looks like a menu as well
    static bool isMenu(const QWidget* widget)
    {
        return qobject_cast<const QMenu*>(widget) != nullptr || widget->inherits("QComboBoxPrivateContainer");
    }

    static bool hasBackdrop(const QWidget* widget)
    {
        return qobject_cast<const QDialog*>(widget) != nullptr || qobject_cast<const QMainWindow*>(widget) != nullptr;
    }

    BackdropFilter* m_backdropFilter;
    HoverAnimator* m_hoverAnimator;
};

QString cssColor(const QColor& color)
{
    return QStringLiteral("rgba(%1, %2, %3, %4)").arg(color.red()).arg(color.green()).arg(color.blue()).arg(color.alpha());
}

QColor withAlpha(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}

/// Makes the bundled typeface available and returns its family name, or an empty string if that fails
QString loadFontFamily()
{
    static const QString s_family = [] {
        QString family;
        for (const auto* weight : { "Regular", "Medium", "SemiBold", "Bold" }) {
            const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/graphite/fonts/IBMPlexSans-%1.otf").arg(weight));
            if (id == -1) {
                themeWarningLog() << "Couldn't load bundled font weight" << weight;
            } else if (family.isEmpty()) {
                family = QFontDatabase::applicationFontFamilies(id).value(0);
            }
        }
        return family;
    }();
    return s_family;
}

}  // namespace

QString GraphiteTheme::name()
{
    return m_variant == Variant::Dark ? QObject::tr("Graphite Dark") : QObject::tr("Graphite Light");
}

QString GraphiteTheme::tooltip()
{
    return QObject::tr("Liquid glass");
}

void GraphiteTheme::prepare()
{
    auto* settings = APPLICATION->settings();
    m_tokens = Graphite::createTokens(m_variant == Variant::Dark, settings->get("AccentGem").toString(), settings->get("BackdropLines").toBool());
    Graphite::setActive(&m_tokens);

    // Native dialogs should match. Without this they follow the system, which is also the only way to notice when that changes.
    if (settings->get("ColorMode").toString() != "system") {
        QGuiApplication::styleHints()->setColorScheme(m_variant == Variant::Dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
    }

    if (const QString family = loadFontFamily(); !family.isEmpty()) {
        // Keep the size the user chose for their system, and their font as fallback for scripts that aren't covered
        static const QFont s_systemFont = QApplication::font();
        QFont font = s_systemFont;
        font.setFamilies(QStringList{ family } + font.families());
        QApplication::setFont(font);
    }

    static auto* s_filter = [] {
        auto* filter = new ApplicationFilter(qApp);
        qApp->installEventFilter(filter);
        return filter;
    }();
    s_filter->font = QApplication::font();
}

QStyle* GraphiteTheme::createStyle()
{
    return new GraphiteStyle(QStyleFactory::create(qtTheme()));
}

QPalette GraphiteTheme::colorScheme()
{
    const auto& t = m_tokens;
    const bool dark = t.dark;

    QPalette palette;
    palette.setColor(QPalette::Window, t.backdropBottom);
    palette.setColor(QPalette::WindowText, t.ink);
    palette.setColor(QPalette::Base, dark ? QColor(0x13, 0x14, 0x16) : QColor(0xFF, 0xFF, 0xFF));
    palette.setColor(QPalette::AlternateBase, dark ? QColor(0x19, 0x1A, 0x1D) : QColor(0xF4, 0xF6, 0xFB));
    palette.setColor(QPalette::ToolTipBase, dark ? QColor(0x2A, 0x2B, 0x2F) : QColor(0xFF, 0xFF, 0xFF));
    palette.setColor(QPalette::ToolTipText, t.ink);
    palette.setColor(QPalette::Text, t.ink);
    palette.setColor(QPalette::Button, dark ? QColor(0x1F, 0x20, 0x23) : QColor(0xF7, 0xF8, 0xFC));
    palette.setColor(QPalette::ButtonText, t.ink);
    palette.setColor(QPalette::BrightText, t.danger);
    palette.setColor(QPalette::Link, t.ink);
    palette.setColor(QPalette::LinkVisited, t.ink);
    palette.setColor(QPalette::Highlight, t.accent);
    palette.setColor(QPalette::HighlightedText, t.accentText);
    palette = fadeInactive(palette, fadeAmount(), fadeColor());
    palette.setColor(QPalette::PlaceholderText, t.inkMuted);
    return palette;
}

QColor GraphiteTheme::fadeColor()
{
    return m_tokens.backdropBottom;
}

QString GraphiteTheme::appStyleSheet()
{
    QFile file(QStringLiteral(":/graphite/graphite.qss"));
    if (!file.open(QIODevice::ReadOnly)) {
        themeWarningLog() << "Couldn't open the Graphite style sheet:" << file.errorString();
        return {};
    }
    QString sheet = QString::fromUtf8(file.readAll());

    const auto& t = m_tokens;
    const bool dark = t.dark;
    const QColor veil = dark ? QColor(0xFF, 0xFF, 0xFF) : QColor(0x1B, 0x2A, 0x6B);

    const std::initializer_list<std::pair<const char*, QString>> variables = {
        { "@variant@", dark ? QStringLiteral("dark") : QStringLiteral("light") },
        // for symbols on top of the launch button
        { "@inverse@", dark ? QStringLiteral("light") : QStringLiteral("dark") },
        { "@cta-line@", cssColor(dark ? QColor(0x0F, 0x10, 0x12, 45) : QColor(0xFF, 0xFF, 0xFF, 50)) },
        { "@ink@", cssColor(t.ink) },
        { "@ink-muted@", cssColor(t.inkMuted) },
        { "@ink-disabled@", cssColor(withAlpha(t.ink, 96)) },
        { "@accent@", cssColor(t.accent) },
        { "@accent-soft@", cssColor(withAlpha(t.accent, dark ? 58 : 34)) },
        { "@accent-text@", cssColor(t.accentText) },
        { "@cta@", cssColor(t.cta) },
        { "@cta-hover@", cssColor(dark ? QColor(0xFF, 0xFF, 0xFF) : QColor(0x26, 0x2E, 0x3D)) },
        { "@cta-text@", cssColor(t.ctaText) },
        { "@danger@", cssColor(t.danger) },
        // Surfaces that float above other content and have to be legible on their own
        { "@popup@", cssColor(dark ? QColor(0x1E, 0x1F, 0x22, 250) : QColor(0xFF, 0xFF, 0xFF, 250)) },
        // Surfaces that sit on the backdrop
        { "@card@", cssColor(dark ? QColor(0xFF, 0xFF, 0xFF, 9) : QColor(0xFF, 0xFF, 0xFF, 150)) },
        { "@field@", cssColor(dark ? QColor(0xFF, 0xFF, 0xFF, 11) : QColor(0xFF, 0xFF, 0xFF, 205)) },
        { "@button-top@", cssColor(dark ? QColor(0xFF, 0xFF, 0xFF, 24) : QColor(0xFF, 0xFF, 0xFF, 245)) },
        { "@button-bottom@", cssColor(dark ? QColor(0xFF, 0xFF, 0xFF, 16) : QColor(0xFF, 0xFF, 0xFF, 165)) },
        { "@hover@", cssColor(withAlpha(veil, dark ? 30 : 15)) },
        { "@pressed@", cssColor(withAlpha(veil, dark ? 48 : 28)) },
        { "@line@", cssColor(withAlpha(veil, dark ? 38 : 34)) },
        { "@rim@", cssColor(dark ? QColor(0xFF, 0xFF, 0xFF, 28) : QColor(0x1B, 0x2A, 0x6B, 30)) },
        { "@scroll@", cssColor(withAlpha(veil, dark ? 74 : 64)) },
        { "@scroll-hover@", cssColor(withAlpha(veil, dark ? 120 : 110)) },
    };
    for (const auto& [name, value] : variables) {
        sheet.replace(QLatin1StringView(name), value);
    }
    return sheet;
}
