#include "UiAudit.h"

#include "../Accessibility.h"
#include "../DocumentView.h"
#include "../MainWindow.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QListWidget>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QHeaderView>
#include <QScrollBar>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QSet>
#include <QTabBar>
#include <QTextEdit>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>

#include <algorithm>
#include <cstdio>
#include <functional>
#include <utility>

namespace acestudio::ui {

namespace {

struct Audit {
    QJsonArray unnamed, unreachable, windows, actions, skipped, tooTall;
    QSet<QString> seen;       // window|class|name, so repeated windows are counted once
    QSet<QString> tallSeen;   // dialogs already listed as too tall
    int controls = 0;
};

// A dialog has to fit a 1366 x 768 laptop screen: 728 px above the taskbar,
// less its title bar and frame, is 690 px. Taller, and its buttons lie under
// the taskbar. What is measured is the least height the dialog's layout
// allows, since that is what cannot be dragged smaller. The audit runs
// offscreen, where layouts come out higher than on Windows: Frames from
// Pictures and the Effect Generator measured 942 and 1031 px here when they
// were 822 and 919 px on the test PC (and did not fit its 816 px), 12 to 15%
// more. So 690 px on a screen is about 770 px here.
constexpr int kDialogHeightLimit = 770;

bool interactive(QWidget* w) {
    // Scroll bars and table headers are announced with their view, and tab
    // close buttons with their tab.
    if (qobject_cast<QScrollBar*>(w) || qobject_cast<QHeaderView*>(w) || qstrcmp(w->metaObject()->className(), "CloseButton") == 0 ||
        w->objectName().startsWith(QLatin1String("qt_")))   // Qt's own (the menu bar's overflow button)
        return false;
    return qobject_cast<QAbstractButton*>(w) || qobject_cast<QComboBox*>(w) || qobject_cast<QAbstractSpinBox*>(w) ||
           qobject_cast<QAbstractSlider*>(w) || qobject_cast<QLineEdit*>(w) || qobject_cast<QPlainTextEdit*>(w) ||
           qobject_cast<QTextEdit*>(w) || qobject_cast<QAbstractItemView*>(w) || qobject_cast<QTabBar*>(w);
}

QString windowName(QWidget* top) {
    const QString t = top->windowTitle();
    return t.isEmpty() ? QString::fromLatin1(top->metaObject()->className()) : t;
}

// `pageName` audits a page of the main window (a workspace) as if it were a
// window of its own, keyboard reachability included.
void auditWindow(QWidget* top, Audit& a, const QString& context, const QString& pageName = {}) {
    nameControls(top);   // what the app does when the window is shown
    const QString win = pageName.isEmpty() ? windowName(top) : pageName;
    a.windows.append(QJsonObject{{"window", win}, {"class", top->metaObject()->className()}, {"from", context}});
    QList<QWidget*> all = top->findChildren<QWidget*>();
    all.prepend(top);
    for (QWidget* w : all) {
        if (!w->isVisibleTo(top) || !interactive(w)) continue;
        // Spin boxes and combo boxes own an inner line edit: the outer control is what is announced.
        if (qobject_cast<QLineEdit*>(w) && (qobject_cast<QAbstractSpinBox*>(w->parentWidget()) || qobject_cast<QComboBox*>(w->parentWidget())))
            continue;
        // Inside a QTabWidget the tab bar is named by its tabs.
        ++a.controls;
        QAccessibleInterface* ai = QAccessible::queryAccessibleInterface(w);
        const QString name = ai ? ai->text(QAccessible::Name).trimmed() : QString();
        const QString cls = QString::fromLatin1(w->metaObject()->className());
        const QString key = win + "|" + cls + "|" + w->objectName() + "|" + name + "|" + QString::number(w->x()) + "," + QString::number(w->y());
        if (a.seen.contains(key)) continue;
        a.seen.insert(key);
        QJsonObject info{{"window", win}, {"class", cls}, {"objectName", w->objectName()}, {"toolTip", w->toolTip()}};
        if (auto* b = qobject_cast<QAbstractButton*>(w)) info["text"] = b->text();
        bool tabNamed = false;
        if (auto* tb = qobject_cast<QTabBar*>(w)) tabNamed = tb->count() > 0;
        if (name.isEmpty() && !tabNamed) a.unnamed.append(info);
        // Keyboard: every control in a dialog must take focus with Tab
        // (toolbar buttons are reached through menus and shortcuts instead).
        const bool inToolbar = qobject_cast<QToolBar*>(w->parentWidget()) != nullptr;
        if (!inToolbar && (qobject_cast<QDialog*>(top) || !pageName.isEmpty()) && !(w->focusPolicy() & Qt::TabFocus) && w->isEnabled()) {
            info["name"] = name;
            a.unreachable.append(info);
        }
    }
}

// Closes the topmost modal window after auditing it; returns whether one was found.
bool closeModal(Audit& a, const QString& context) {
    QWidget* m = QApplication::activeModalWidget();
    if (!m) return false;
    auditWindow(m, a, context);
    if (auto* d = qobject_cast<QDialog*>(m)) {
        // Message boxes are sized by Qt from the screen and their text (offscreen
        // they come out tall and narrow: About measured 916 px and is about 260 px on the test PC).
        const int needs = qobject_cast<QMessageBox*>(d) ? 0 : std::max(d->minimumSizeHint().height(), d->minimumHeight());
        const QString name = windowName(d);
        if (needs > kDialogHeightLimit && !a.tallSeen.contains(name)) {
            a.tallSeen.insert(name);
            a.tooTall.append(QStringLiteral("%1 (%2 px)").arg(name).arg(needs));
        }
        d->reject();
    } else {
        m->close();
    }
    return true;
}

void collectActions(QMenu* menu, QList<QAction*>& out, QSet<QMenu*>& visited) {
    if (!menu || visited.contains(menu)) return;
    visited.insert(menu);
    QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);   // menus that fill themselves when opened
    for (QAction* act : menu->actions()) {
        if (act->isSeparator()) continue;
        if (act->menu()) collectActions(act->menu(), out, visited);
        else out.append(act);
    }
}

bool skip(const QString& text) {
    // Commands that end the session or open other programs, and ones that
    // erase things straight away (commands ending in "…" only open a dialog).
    for (const char* w : {"Quit", "Exit", "Folder", "Logs", "Restart"})
        if (text.contains(QLatin1String(w), Qt::CaseInsensitive)) return true;
    if (text.endsWith(QChar(0x2026))) return false;
    for (const char* w : {"Close", "Delete", "Remove", "Clear", "Reset", "Discard", "Revert", "Apply"})
        if (text.contains(QLatin1String(w), Qt::CaseInsensitive)) return true;
    return false;
}

} // namespace

int runUiAudit(MainWindow& window, const QString& reportPath, const QString& project) {
    Audit a;
    if (!project.isEmpty()) window.openProject(project);
    QApplication::processEvents();
    // Measured with the project (and its long tag list) open, before any command changes it.
    const int minimumWidth = window.minimumSizeHint().width();
    auditWindow(&window, a, QStringLiteral("main window"));
    for (QDockWidget* d : window.findChildren<QDockWidget*>()) auditWindow(d, a, QStringLiteral("dock"));

    QList<QAction*> actions;
    QSet<QMenu*> visited;
    for (QAction* top : window.menuBar()->actions()) collectActions(top->menu(), actions, visited);
    // Commands that need the audit project open run first, before other
    // commands can close or replace it.
    for (const char* first : {"anim.sprite", "anim.motionStudio", "anim.inbetween", "anim.autoRig"})
        for (qsizetype i = 0; i < actions.size(); ++i)
            if (actions[i]->objectName() == QLatin1String(first)) {
                actions.move(i, 0);
                break;
            }

    // While a command runs (possibly inside a modal exec()), audit and close
    // whatever modal window it opens.
    QString current;
    QTimer watchdog;
    watchdog.setInterval(40);
    QObject::connect(&watchdog, &QTimer::timeout, [&] { closeModal(a, current); });
    watchdog.start();

    for (QPointer<QAction> act : actions) {
        if (!act) continue;
        const QString text = act->text().remove(QLatin1Char('&'));
        if (!act->isEnabled() || skip(text)) {
            a.skipped.append(QJsonObject{{"action", text}, {"enabled", act->isEnabled()}});
            continue;
        }
        current = text;
        std::fprintf(stderr, "ui-audit: %s\n", qPrintable(text));   // the log shows where a crash happened
        const QWidgetList tops = QApplication::topLevelWidgets();
        const QSet<QWidget*> before(tops.begin(), tops.end());
        QElapsedTimer t;
        t.start();
        act->trigger();
        QApplication::processEvents();
        while (closeModal(a, current)) QApplication::processEvents();
        // Non-modal windows it opened.
        for (QWidget* w : QApplication::topLevelWidgets())
            if (!before.contains(w) && w->isVisible() && w != &window) {
                auditWindow(w, a, current);
                w->close();
            }
        QApplication::processEvents();
        a.actions.append(QJsonObject{{"action", text}, {"ms", static_cast<double>(t.elapsed())}});
    }
    // Every workspace page, as shown from the rail; each must fit a laptop screen.
    std::pair<QString, int> widestWorkspace{QString(), 0};
    for (const WorkspaceInfo& w : workspaceInfos()) {
        current = QStringLiteral("workspace ") + QString::fromLatin1(w.key);
        std::fprintf(stderr, "ui-audit: %s\n", qPrintable(current));
        window.showWorkspace(w.id);
        // Pages fade in (motion::fadeIn, 170 ms at normal speed); let the fade
        // finish so the audit and its screenshots see the page, not a blank one.
        QElapsedTimer fade;
        fade.start();
        while (fade.elapsed() < 400) QApplication::processEvents(QEventLoop::AllEvents, 20);
        while (closeModal(a, current)) QApplication::processEvents();
        if (QWidget* page = window.m_pageFor[static_cast<std::size_t>(w.id)]) {
            auditWindow(page, a, current, QStringLiteral("Workspace: ") + QString::fromLatin1(w.key));
            // Pages with categories (Settings): audit every category, and
            // with ACESTUDIO_UI_SHOTS=<folder> keep a picture of each.
            const QString shots = qEnvironmentVariable("ACESTUDIO_UI_SHOTS");
            for (QListWidget* cats : page->findChildren<QListWidget*>())
                if (cats->accessibleName() == QLatin1String("Settings categories")) {
                    const int was = cats->currentRow();
                    for (int r = 0; r < cats->count(); ++r) {
                        cats->setCurrentRow(r);
                        QApplication::processEvents();
                        auditWindow(page, a, current + QStringLiteral(" / ") + cats->item(r)->text());
                        if (!shots.isEmpty())
                            window.grab().save(QDir(shots).filePath(QStringLiteral("%1-%2.png").arg(QString::fromLatin1(w.key)).arg(r)));
                    }
                    cats->setCurrentRow(was);
                }
            if (!qEnvironmentVariable("ACESTUDIO_UI_SHOTS").isEmpty())
                window.grab().save(QDir(qEnvironmentVariable("ACESTUDIO_UI_SHOTS")).filePath(QString::fromLatin1(w.key) + QStringLiteral(".png")));
        }
        const int mw = window.minimumSizeHint().width();
        if (mw > widestWorkspace.second) widestWorkspace = {QString::fromLatin1(w.key), mw};
    }
    watchdog.stop();
    std::fprintf(stderr, "ui-audit: autosave check\n");

    // Background autosave: the commands above changed the documents. An
    // autosave writes a recovery file for each without blocking, and
    // discarding (as Save, Close and Quit do) removes them again.
    QJsonObject autosave;
    {
        const QDir dir(QString::fromStdWString(window.m_recovery->directory().wstring()));
        const auto files = [&] { return dir.entryList({QStringLiteral("*.acestudio")}, QDir::Files).size(); };
        int modified = 0;
        for (int i = 0; i < window.m_tabs->count(); ++i)
            if (static_cast<DocumentView*>(window.m_tabs->widget(i))->needsAutosave()) ++modified;
        QElapsedTimer t;
        t.start();
        window.autosaveTick();
        const qint64 tickMs = t.elapsed();
        window.m_autosaveQueue->drain();
        QApplication::processEvents();
        int stillPending = 0;
        for (int i = 0; i < window.m_tabs->count(); ++i)
            if (static_cast<DocumentView*>(window.m_tabs->widget(i))->needsAutosave()) ++stillPending;
        const auto written = files();
        for (int i = 0; i < window.m_tabs->count(); ++i) window.discardRecovery(static_cast<DocumentView*>(window.m_tabs->widget(i)));
        window.m_autosaveQueue->drain();
        autosave = QJsonObject{{"modifiedDocuments", modified}, {"tickMs", static_cast<double>(tickMs)},
                               {"recoveryFilesWritten", static_cast<int>(written)}, {"stillNeedingAutosave", stillPending},
                               {"recoveryFilesAfterDiscard", static_cast<int>(files())}};
    }

    std::fprintf(stderr, "ui-audit: writing the report\n");
    QJsonObject report{{"actions", a.actions},       {"skipped", a.skipped},         {"windows", a.windows},
                       {"controls", a.controls},     {"unnamed", a.unnamed},         {"unreachable", a.unreachable},
                       {"autosave", autosave},       {"minimumWidth", std::max(minimumWidth, widestWorkspace.second)},
                       {"widestWorkspace", widestWorkspace.first}, {"tooTall", a.tooTall},
                       {"dialogHeightLimit", kDialogHeightLimit}};
    QFile f(reportPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return 2;
    f.write(QJsonDocument(report).toJson());
    return 0;
}

} // namespace acestudio::ui
