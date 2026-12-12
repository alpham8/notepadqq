#include "include/macrocontroller.h"

#include "include/EditorNS/editor.h"
#include "include/editortabwidget.h"
#include "include/editoruicontroller.h"
#include "include/mainwindow.h"
#include "include/nqqsettings.h"
#include "include/topeditorcontainer.h"
#include "ui_mainwindow.h"

#include <QComboBox>
#include <QDeadlineTimer>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

using EditorNS::Editor;

namespace {

/** How often waitUntilIdle() looks at the editor, and how many idle looks in a row count as done. */
constexpr int kIdlePollMs = 5;
constexpr int kIdleTurns = 3;
/** Longest wait for an editor after a step; a page that does not answer must not stop the macro forever. */
constexpr int kIdleTimeoutMs = 10000;
/** Largest number of runs the Run a Macro Multiple Times dialog offers. */
constexpr int kMaxRunsInDialog = 100000;

/** Actions of the Macro menu itself, which a recording leaves out. */
const QStringList kMacroActions = {"action_Start_Recording",
    "action_Stop_Recording",
    "action_Playback",
    "actionSave_Currently_Recorded_Macro",
    "actionRun_a_Macro_Multiple_Times",
    "actionModify_Shortcut_Delete_Macro"};

} // namespace

MacroController::MacroController(MainWindow& window,
    Ui::MainWindow& ui,
    TopEditorContainer& editorContainer,
    EditorUiController& editorUi,
    NqqSettings& settings)
    : QObject(&window)
    , m_window(window)
    , m_ui(ui)
    , m_editorContainer(editorContainer)
    , m_editorUi(editorUi)
    , m_settings(settings)
{
}

void MacroController::setup()
{
    connect(m_ui.action_Start_Recording, &QAction::triggered, this, [this] {
        if (m_isRecording)
            stopRecording();
        else
            startRecording();
    });
    connect(m_ui.action_Stop_Recording, &QAction::triggered, this, &MacroController::stopRecording);
    connect(m_ui.action_Playback, &QAction::triggered, this, [this] { play(m_recorded, 1); });
    connect(m_ui.actionSave_Currently_Recorded_Macro, &QAction::triggered, this, &MacroController::showSaveDialog);
    connect(
        m_ui.actionRun_a_Macro_Multiple_Times, &QAction::triggered, this, &MacroController::showRunMultipleTimesDialog);
    connect(m_ui.actionModify_Shortcut_Delete_Macro, &QAction::triggered, this, &MacroController::showManageDialog);

    m_editorContainer.forEachEditor([this](int, int, EditorTabWidget*, Editor* editor) {
        connectEditor(editor);
        return true;
    });
    connect(&m_editorContainer, &TopEditorContainer::editorAdded, this, [this](EditorTabWidget* tabWidget, int tab) {
        connectEditor(tabWidget->editor(tab));
    });

    rebuildMacroMenu();
    updateActions();
}

void MacroController::connectEditor(Editor* editor)
{
    connect(
        editor, &Editor::keyPressedInPage, this, [this](int key, Qt::KeyboardModifiers modifiers, const QString& text) {
            if (std::optional<MacroStep> step = MacroStep::fromKey(key, modifiers, text))
                recordStep(*step);
        });
    connect(editor, &Editor::textCommittedInPage, this, [this](const QString& text) {
        recordStep(MacroStep::fromText(text));
    });
}

void MacroController::startRecording()
{
    m_recording.clear();
    m_isRecording = true;
    for (QAction* action : m_window.getActions()) {
        if (!kMacroActions.contains(action->objectName()))
            m_actionConnections.append(
                connect(action, &QAction::triggered, this, [this, action] { recordAction(action); }));
    }
    m_window.statusBar()->showMessage(m_window.tr("Recording macro..."));
    updateActions();
}

void MacroController::stopRecording()
{
    if (!m_isRecording)
        return;

    m_isRecording = false;
    for (const QMetaObject::Connection& connection : std::as_const(m_actionConnections))
        disconnect(connection);
    m_actionConnections.clear();
    m_recorded = Macro();
    m_recorded.steps = m_recording;
    m_window.statusBar()->clearMessage();
    updateActions();
}

bool MacroController::isRecording() const
{ return m_isRecording; }

const Macro& MacroController::recordedMacro() const
{ return m_recorded; }

void MacroController::recordStep(const MacroStep& step)
{
    if (!m_isRecording || m_isPlaying)
        return;

    if (step.kind == MacroStep::Kind::Text && !m_recording.isEmpty() &&
        m_recording.last().kind == MacroStep::Kind::Text) {
        m_recording.last().text += step.text;
        return;
    }
    m_recording.append(step);
}

void MacroController::recordAction(QAction* action)
{
    // The page handed this action's key back; the key itself is recorded already.
    if (action->property(EditorUiController::kTriggeredByPageProperty).toBool() || action->objectName().isEmpty())
        return;
    recordStep(MacroStep::fromCommand(action->objectName()));
}

QtPromise::QPromise<void> MacroController::play(const Macro& macro, int times)
{
    if (m_isRecording || m_isPlaying || macro.steps.isEmpty() || times <= 0)
        return QtPromise::QPromise<void>::resolve();

    m_isPlaying = true;
    QPointer<MacroController> self = this;
    return playRuns(std::make_shared<const QList<MacroStep>>(macro.steps), times).finally([self] {
        if (MacroController* controller = self.data())
            controller->m_isPlaying = false;
    });
}

QtPromise::QPromise<int> MacroController::playUntilEndOfFile(const Macro& macro)
{
    if (m_isRecording || m_isPlaying || macro.steps.isEmpty())
        return QtPromise::QPromise<int>::resolve(0);

    m_isPlaying = true;
    QPointer<MacroController> self = this;
    return playRunsUntilEndOfFile(std::make_shared<const QList<MacroStep>>(macro.steps), 0).finally([self] {
        if (MacroController* controller = self.data())
            controller->m_isPlaying = false;
    });
}

QtPromise::QPromise<void> MacroController::playRuns(std::shared_ptr<const QList<MacroStep>> steps, int times)
{
    if (times <= 0)
        return QtPromise::QPromise<void>::resolve();

    QPointer<MacroController> self = this;
    return playSteps(steps, 0).then([self, steps, times] {
        return self ? self->playRuns(steps, times - 1) : QtPromise::QPromise<void>::resolve();
    });
}

QtPromise::QPromise<int> MacroController::playRunsUntilEndOfFile(
    std::shared_ptr<const QList<MacroStep>> steps, int runs)
{
    Editor* editor = currentEditor();
    if (editor == nullptr || runs >= kMaxRunsUntilEndOfFile)
        return QtPromise::QPromise<int>::resolve(runs);

    QPointer<MacroController> self = this;
    QPointer<Editor> guarded = editor;
    auto before = std::make_shared<QPair<int, int>>();
    auto startedOnLastLine = std::make_shared<bool>(false);
    return editor->cursorPositionP()
        .then([guarded, before](const QPair<int, int>& position) {
            *before = position;
            return guarded ? guarded->lineCount() : QtPromise::QPromise<int>::reject(0);
        })
        .then([self, steps, before, startedOnLastLine](int lines) {
            *startedOnLastLine = before->first >= lines - 1;
            return self ? self->playSteps(steps, 0) : QtPromise::QPromise<void>::reject(0);
        })
        .then([guarded] {
            return guarded ? guarded->cursorPositionP() : QtPromise::QPromise<QPair<int, int>>::reject(0);
        })
        .then([self, guarded, steps, runs, before, startedOnLastLine](const QPair<int, int>& after) {
            Editor* current = guarded.data();
            if (self.isNull() || current == nullptr || after == *before)
                return QtPromise::QPromise<int>::resolve(runs + 1);
            return current->lineCount().then([self, steps, runs, after, startedOnLastLine](int lines) {
                const bool reachedEnd = *startedOnLastLine && after.first >= lines - 1;
                if (reachedEnd || self.isNull())
                    return QtPromise::QPromise<int>::resolve(runs + 1);
                return self->playRunsUntilEndOfFile(steps, runs + 1);
            });
        })
        .fail([runs] { return runs; });
}

QtPromise::QPromise<void> MacroController::playSteps(std::shared_ptr<const QList<MacroStep>> steps, int index)
{
    if (index >= steps->size())
        return QtPromise::QPromise<void>::resolve();

    QPointer<MacroController> self = this;
    return playStep(steps->at(index)).then([self, steps, index] {
        return self ? self->playSteps(steps, index + 1) : QtPromise::QPromise<void>::resolve();
    });
}

QtPromise::QPromise<void> MacroController::playStep(const MacroStep& step)
{
    Editor* editor = currentEditor();
    if (editor == nullptr)
        return QtPromise::QPromise<void>::resolve();

    if (step.kind == MacroStep::Kind::Command) {
        if (auto* action = m_window.findChild<QAction*>(step.command); action != nullptr && action->isEnabled())
            action->trigger();
        return waitUntilIdle(currentEditor());
    }

    QPointer<MacroController> self = this;
    QPointer<Editor> guarded = editor;
    return editor->playMacroStepP(step.pagePayload()).then([self, guarded](const QString& shortcut) {
        if (shortcut.isEmpty() || self.isNull())
            return QtPromise::QPromise<void>::resolve();
        self->m_editorUi.triggerActionFor(QKeySequence::fromString(shortcut, QKeySequence::PortableText));
        return self->waitUntilIdle(guarded.data());
    });
}

QtPromise::QPromise<void> MacroController::waitUntilIdle(Editor* editor)
{
    QPointer<Editor> guarded = editor;
    QPointer<MacroController> self = this;
    return QtPromise::QPromise<void>(
        [guarded, self](const QtPromise::QPromiseResolve<void>& resolve, const QtPromise::QPromiseReject<void>&) {
            if (self.isNull()) {
                resolve();
                return;
            }
            auto* timer = new QTimer(self.data());
            auto idleTurns = std::make_shared<int>(0);
            const QDeadlineTimer deadline(kIdleTimeoutMs);
            QObject::connect(timer, &QTimer::timeout, timer, [timer, guarded, idleTurns, deadline, resolve] {
                const bool isIdle = guarded.isNull() || !guarded->hasPendingRequests();
                *idleTurns = isIdle ? *idleTurns + 1 : 0;
                if (*idleTurns < kIdleTurns && !deadline.hasExpired())
                    return;
                timer->stop();
                timer->deleteLater();
                resolve();
            });
            timer->start(kIdlePollMs);
        });
}

Editor* MacroController::currentEditor() const
{
    EditorTabWidget* tabWidget = m_editorContainer.currentTabWidget();
    return tabWidget != nullptr ? tabWidget->currentEditor() : nullptr;
}

QList<Macro> MacroController::savedMacros() const
{
    QList<Macro> macros;
    const QList<QVariant> stored = m_settings.General.getSavedMacros();
    for (const QVariant& value : stored) {
        if (std::optional<Macro> macro = Macro::fromVariant(value))
            macros.append(*macro);
    }
    return macros;
}

QString MacroController::shortcutUser(const QKeySequence& shortcut, const QString& ignoredMacro) const
{
    if (shortcut.isEmpty())
        return QString();

    for (QAction* action : m_window.getActions()) {
        if (action->shortcuts().contains(shortcut))
            return action->text().remove('&');
    }
    for (const Macro& macro : savedMacros()) {
        if (macro.name != ignoredMacro && macro.shortcut == shortcut)
            return macro.name;
    }
    return QString();
}

QString MacroController::saveMacro(const Macro& macro)
{
    if (macro.name.trimmed().isEmpty())
        return m_window.tr("The macro needs a name.");
    if (macro.steps.isEmpty())
        return m_window.tr("The macro has no steps.");
    const QString user = shortcutUser(macro.shortcut, macro.name);
    if (!user.isEmpty())
        return m_window.tr("The shortcut is already used by \"%1\".").arg(user);

    QList<Macro> macros = savedMacros();
    auto existing =
        std::find_if(macros.begin(), macros.end(), [&macro](const Macro& m) { return m.name == macro.name; });
    if (existing != macros.end())
        *existing = macro;
    else
        macros.append(macro);
    storeMacros(macros);
    return QString();
}

QString MacroController::updateMacro(const QString& name, const Macro& changed)
{
    QList<Macro> macros = savedMacros();
    auto target = std::find_if(macros.begin(), macros.end(), [&name](const Macro& m) { return m.name == name; });
    if (target == macros.end())
        return m_window.tr("There is no macro \"%1\".").arg(name);
    if (changed.name.trimmed().isEmpty())
        return m_window.tr("The macro needs a name.");
    const bool nameTaken = std::any_of(
        macros.cbegin(), macros.cend(), [&](const Macro& m) { return m.name == changed.name && m.name != name; });
    if (nameTaken)
        return m_window.tr("There is already a macro \"%1\".").arg(changed.name);
    const QString user = shortcutUser(changed.shortcut, name);
    if (!user.isEmpty())
        return m_window.tr("The shortcut is already used by \"%1\".").arg(user);

    target->name = changed.name;
    target->shortcut = changed.shortcut;
    storeMacros(macros);
    return QString();
}

void MacroController::removeMacro(const QString& name)
{
    QList<Macro> macros = savedMacros();
    macros.removeIf([&name](const Macro& macro) { return macro.name == name; });
    storeMacros(macros);
}

void MacroController::storeMacros(const QList<Macro>& macros)
{
    QList<QVariant> stored;
    for (const Macro& macro : macros)
        stored.append(macro.toVariant());
    m_settings.General.setSavedMacros(stored);
    rebuildMacroMenu();
    updateActions();
}

void MacroController::rebuildMacroMenu()
{
    qDeleteAll(m_macroMenuActions);
    m_macroMenuActions.clear();

    const QList<Macro> macros = savedMacros();
    for (const Macro& macro : macros) {
        auto* action = new QAction(QString(macro.name).replace('&', QLatin1String("&&")), &m_window);
        action->setProperty(kSavedMacroProperty, true);
        action->setShortcut(macro.shortcut);
        connect(action, &QAction::triggered, this, [this, macro] { play(macro, 1); });
        m_ui.menu_Macro->addAction(action);
        m_macroMenuActions.append(action);
    }
}

void MacroController::updateActions()
{
    const bool hasRecording = !m_recorded.steps.isEmpty();
    const bool hasSaved = !m_macroMenuActions.isEmpty();
    m_ui.action_Stop_Recording->setEnabled(m_isRecording);
    m_ui.action_Playback->setEnabled(!m_isRecording && hasRecording);
    m_ui.actionSave_Currently_Recorded_Macro->setEnabled(!m_isRecording && hasRecording);
    m_ui.actionRun_a_Macro_Multiple_Times->setEnabled(!m_isRecording && (hasRecording || hasSaved));
    m_ui.actionModify_Shortcut_Delete_Macro->setEnabled(!m_isRecording && hasSaved);
}

void MacroController::showSaveDialog()
{
    QDialog dialog(&m_window);
    dialog.setWindowTitle(m_window.tr("Save Macro"));
    auto* name = new QLineEdit(&dialog);
    auto* shortcut = new QKeySequenceEdit(&dialog);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    auto* form = new QFormLayout(&dialog);
    form->addRow(m_window.tr("&Name:"), name);
    form->addRow(m_window.tr("&Shortcut:"), shortcut);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        Macro macro = m_recorded;
        macro.name = name->text().trimmed();
        macro.shortcut = shortcut->keySequence();
        const QString error = saveMacro(macro);
        if (error.isEmpty())
            dialog.accept();
        else
            QMessageBox::warning(&dialog, dialog.windowTitle(), error);
    });
    dialog.exec();
}

void MacroController::showRunMultipleTimesDialog()
{
    QDialog dialog(&m_window);
    dialog.setWindowTitle(m_window.tr("Run a Macro Multiple Times"));
    auto* choice = new QComboBox(&dialog);
    if (!m_recorded.steps.isEmpty())
        choice->addItem(m_window.tr("Current recorded macro"));
    const QList<Macro> macros = savedMacros();
    for (const Macro& macro : macros)
        choice->addItem(macro.name);
    auto* times = new QRadioButton(m_window.tr("Run &times:"), &dialog);
    auto* count = new QSpinBox(&dialog);
    count->setRange(1, kMaxRunsInDialog);
    auto* untilEnd = new QRadioButton(m_window.tr("Run until the &end of file"), &dialog);
    times->setChecked(true);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(m_window.tr("&Run"));
    auto* timesRow = new QHBoxLayout();
    timesRow->addWidget(times);
    timesRow->addWidget(count);
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(choice);
    layout->addLayout(timesRow);
    layout->addWidget(untilEnd);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || choice->currentIndex() < 0)
        return;

    const int savedIndex = choice->currentIndex() - (m_recorded.steps.isEmpty() ? 0 : 1);
    const Macro macro = savedIndex < 0 ? m_recorded : macros.at(savedIndex);
    if (untilEnd->isChecked())
        playUntilEndOfFile(macro);
    else
        play(macro, count->value());
}

namespace {

/** The widgets of the Modify Shortcut/Delete Macro dialog. */
struct ManageDialogWidgets {
    QListWidget* list = nullptr;
    QLineEdit* name = nullptr;
    QKeySequenceEdit* shortcut = nullptr;
    QPushButton* apply = nullptr;
    QPushButton* remove = nullptr;
};

/** Lays out the Modify Shortcut/Delete Macro dialog: the list of macros, name and shortcut, and the buttons. */
ManageDialogWidgets buildManageDialog(QDialog& dialog, const QWidget& window)
{
    ManageDialogWidgets widgets;
    widgets.list = new QListWidget(&dialog);
    widgets.name = new QLineEdit(&dialog);
    widgets.shortcut = new QKeySequenceEdit(&dialog);
    widgets.apply = new QPushButton(window.tr("&Apply"), &dialog);
    widgets.remove = new QPushButton(window.tr("&Delete"), &dialog);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    auto* form = new QFormLayout();
    form->addRow(window.tr("&Name:"), widgets.name);
    form->addRow(window.tr("&Shortcut:"), widgets.shortcut);
    auto* actions = new QHBoxLayout();
    actions->addWidget(widgets.apply);
    actions->addWidget(widgets.remove);
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(widgets.list);
    layout->addLayout(form);
    layout->addLayout(actions);
    layout->addWidget(buttons);
    return widgets;
}

} // namespace

void MacroController::showManageDialog()
{
    QDialog dialog(&m_window);
    dialog.setWindowTitle(m_window.tr("Modify Shortcut/Delete Macro"));
    const ManageDialogWidgets widgets = buildManageDialog(dialog, m_window);

    const auto fill = [this, widgets] {
        widgets.list->clear();
        for (const Macro& macro : savedMacros())
            widgets.list->addItem(macro.name);
        widgets.list->setCurrentRow(0);
    };
    connect(widgets.list, &QListWidget::currentTextChanged, &dialog, [this, widgets](const QString& current) {
        widgets.name->setText(current);
        const QList<Macro> macros = savedMacros();
        auto found = std::find_if(macros.cbegin(), macros.cend(), [&](const Macro& m) { return m.name == current; });
        widgets.shortcut->setKeySequence(found != macros.cend() ? found->shortcut : QKeySequence());
    });
    connect(widgets.apply, &QPushButton::clicked, &dialog, [&] {
        if (widgets.list->currentItem() == nullptr)
            return;
        Macro changed;
        changed.name = widgets.name->text().trimmed();
        changed.shortcut = widgets.shortcut->keySequence();
        const QString error = updateMacro(widgets.list->currentItem()->text(), changed);
        if (!error.isEmpty())
            QMessageBox::warning(&dialog, dialog.windowTitle(), error);
        fill();
    });
    connect(widgets.remove, &QPushButton::clicked, &dialog, [&] {
        if (widgets.list->currentItem() != nullptr)
            removeMacro(widgets.list->currentItem()->text());
        fill();
    });
    fill();
    dialog.exec();
}
