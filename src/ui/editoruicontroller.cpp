#include "include/editoruicontroller.h"

#include "include/EditorNS/bannerindentationdetected.h"
#include "include/EditorNS/editor.h"
#include "include/EditorNS/languageservice.h"
#include "include/columnrulers.h"
#include "include/docengine.h"
#include "include/documentcontroller.h"
#include "include/editortabwidget.h"
#include "include/frmencodingchooser.h"
#include "include/frmindentationmode.h"
#include "include/frmlinenumberchooser.h"
#include "include/largefileview.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"
#include "include/nqqsettings.h"
#include "include/spellchecker.h"
#include "include/topeditorcontainer.h"
#include "include/uithemepalette.h"
#include "ui_mainwindow.h"

#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QInputDialog>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QTextCodec>
#include <QWheelEvent>

#include <algorithm>
#include <climits>
#include <map>
#include <memory>

using EditorNS::Editor;

namespace {

bool isThemePaletteApplied = false;

} // namespace
using EditorNS::LanguageService;

EditorUiController::EditorUiController(MainWindow& window,
    Ui::MainWindow& ui,
    DocEngine& docEngine,
    TopEditorContainer& editorContainer,
    NqqSettings& settings)
    : QObject(&window)
    , m_window(window)
    , m_ui(ui)
    , m_docEngine(docEngine)
    , m_editorContainer(editorContainer)
    , m_settings(settings)
{
    connect(
        &m_editorContainer, &TopEditorContainer::currentEditorChanged, this, &EditorUiController::currentEditorChanged);
    connect(&m_editorContainer, &TopEditorContainer::editorAdded, this, &EditorUiController::connectEditor);
    connect(&m_editorContainer, &TopEditorContainer::editorMouseWheel, this, &EditorUiController::handleMouseWheel);

    m_forwardedShortcuts = collectForwardedShortcuts();
    for (QAction* action : m_window.getActions())
        connect(action, &QAction::changed, this, &EditorUiController::refreshForwardedShortcuts);
}

QList<QKeySequence> EditorUiController::collectForwardedShortcuts() const
{
    static const QStringList kActionsThePageCarriesOut = {
        "actionUndo", "actionRedo", "actionCut", "actionCopy", "actionPaste", "actionDelete", "actionSelect_All"};

    QList<QKeySequence> shortcuts;
    for (const QAction* action : m_window.getActions()) {
        if (!kActionsThePageCarriesOut.contains(action->objectName()))
            shortcuts.append(action->shortcuts());
    }
    return shortcuts;
}

void EditorUiController::refreshForwardedShortcuts()
{
    QList<QKeySequence> shortcuts = collectForwardedShortcuts();
    if (shortcuts == m_forwardedShortcuts)
        return;

    m_forwardedShortcuts = std::move(shortcuts);
    m_editorContainer.forEachEditor([this](const int, const int, EditorTabWidget*, Editor* editor) {
        editor->setForwardedShortcuts(m_forwardedShortcuts);
        return true;
    });
}

void EditorUiController::triggerActionFor(const QKeySequence& shortcut)
{
    // The page is not trusted to name any action: only the keys it was given come back.
    if (!m_forwardedShortcuts.contains(shortcut))
        return;

    for (QAction* action : m_window.getActions()) {
        if (action->isEnabled() && action->shortcuts().contains(shortcut)) {
            action->setProperty(kTriggeredByPageProperty, true);
            action->trigger();
            action->setProperty(kTriggeredByPageProperty, false);
            return;
        }
    }
}

void EditorUiController::configureUiFromSettings()
{
    const bool showAll = m_settings.General.getShowAllSymbols();
    m_ui.actionWord_wrap->setChecked(m_settings.General.getWordWrap());
    m_ui.actionShow_All_Characters->setChecked(showAll);
    setSymbols(showAll);

    m_ui.actionMath_Rendering->setChecked(m_settings.General.getMathRendering());
    m_ui.actionShow_Indent_Guide->setChecked(m_settings.General.getShowIndentGuides());
    m_ui.actionShow_Wrap_Symbol->setChecked(m_settings.General.getShowWrapSymbol());
    m_ui.actionShow_Column_Ruler->setChecked(m_settings.General.getShowColumnRulers());

    m_ui.actionToggle_Smart_Indent->setChecked(m_settings.General.getSmartIndentation());
    setSmartIndent(m_settings.General.getSmartIndentation());

    restoreSavedZoom();
}

void EditorUiController::setupLanguagesMenu()
{
    std::map<QChar, QMenu*> menuInitials;
    for (const auto& language : LanguageService::getInstance().languages()) {
        const QString id = language.id;
        const QChar letter = language.name.isEmpty() ? '?' : language.name.at(0).toUpper();
        QMenu* letterMenu;
        if (menuInitials.count(letter) != 0) {
            letterMenu = menuInitials[letter];
        } else {
            letterMenu = new QMenu(letter, &m_window);
            menuInitials.emplace(letter, letterMenu);
            m_ui.menu_Language->insertMenu(0, letterMenu);
        }

        QAction* action = new QAction(language.name, &m_window);
        connect(action, &QAction::triggered, this, [this, id](bool = false) { currentEditor()->setLanguage(id); });
        letterMenu->insertAction(0, action);
    }
}

void EditorUiController::setupSpellingMenu()
{
    m_spellingLanguages = new QActionGroup(&m_window);
    m_spellingLanguages->setExclusive(true);
    const QStringList languages = SpellChecker::shared().availableLanguages();
    for (const QString& language : languages) {
        auto* action = new QAction(spellingLanguageName(language), m_spellingLanguages);
        action->setObjectName(language);
        action->setCheckable(true);
        connect(action, &QAction::triggered, this, [this, language] { setSpellCheckLanguage(language); });
        m_ui.menuSpelling_Language->addAction(action);
    }

    if (languages.isEmpty()) {
        QAction* none = m_ui.menuSpelling_Language->addAction(m_window.tr("No Dictionaries Installed"));
        none->setEnabled(false);
        m_ui.actionSpell_Check->setEnabled(false);
        m_ui.actionSpell_Check->setToolTip(m_window.tr("Install Hunspell dictionaries to check spelling"));
    }
    refreshSpellCheckMenu(currentEditor());
}

void EditorUiController::setSpellCheckEnabled(bool enabled)
{
    Editor* editor = currentEditor();
    const QString language = editor->spellCheckLanguage().isEmpty()
                                 ? SpellChecker::shared().defaultLanguage(m_settings.General.getSpellCheckLanguage())
                                 : editor->spellCheckLanguage();
    editor->setSpellCheck(enabled, language);
    m_settings.General.setSpellCheck(enabled);
    refreshSpellCheckMenu(editor);
}

void EditorUiController::setSpellCheckLanguage(const QString& language)
{
    Editor* editor = currentEditor();
    editor->setSpellCheck(true, language);
    m_settings.General.setSpellCheck(true);
    m_settings.General.setSpellCheckLanguage(language);
    refreshSpellCheckMenu(editor);
}

void EditorUiController::refreshSpellCheckMenu(Editor* editor)
{
    if (m_spellingLanguages == nullptr || editor == nullptr)
        return;

    m_ui.actionSpell_Check->setChecked(editor->isSpellCheckEnabled());
    const QList<QAction*> actions = m_spellingLanguages->actions();
    for (QAction* action : actions)
        action->setChecked(action->objectName() == editor->spellCheckLanguage());
}

QString EditorUiController::spellingLanguageName(const QString& language)
{
    const QLocale locale(language);
    QString name = locale.nativeLanguageName();
    if (locale.language() == QLocale::C || name.isEmpty())
        return language;
    name[0] = name[0].toUpper();
    return QStringLiteral("%1 (%2)").arg(name, language);
}

Editor* EditorUiController::currentEditor() const
{ return m_editorContainer.currentTabWidget()->currentEditor(); }

void EditorUiController::applyThemeColors(const UiThemePalette::EditorColors& colors)
{
    if (!colors.background.isValid() || !colors.foreground.isValid()) {
        return;
    }

    if (m_settings.Appearance.getApplyThemeToUi()) {
        UiThemePalette::applyToApplication(UiThemePalette::fromEditorColors(colors));
        isThemePaletteApplied = true;
    } else if (isThemePaletteApplied) {
        UiThemePalette::restoreApplication();
        isThemePaletteApplied = false;
    }
}

void EditorUiController::connectEditor(EditorTabWidget* tabWidget, int tab)
{
    Editor* editor = tabWidget->editor(tab);

    // A transferred editor may still have the connection established in its old window.
    disconnect(editor, &Editor::bannerRemoved, nullptr, nullptr);

    connect(editor, &Editor::cursorActivity, this, [this, editor](const QMap<QString, QVariant>& data) {
        cursorActivity(editor, data);
    });
    connect(editor, &Editor::documentInfoRequested, this, &EditorUiController::refreshCursorInfo);
    connect(editor, &Editor::currentLanguageChanged, this, [this, editor](const QString&, const QString&) {
        currentLanguageChanged(editor);
    });
    connect(editor, &Editor::bannerRemoved, this, &EditorUiController::removeBanner);
    connect(editor, &Editor::cleanChanged, this, [this, editor] {
        if (currentEditor() == editor)
            refreshCurrentEditor(editor);
    });
    connect(editor, &Editor::urlsDropped, this, [this, editor](const QList<QUrl>& urls) {
        m_window.m_documentController->openDroppedUrls(urls, editor);
    });
    connect(editor, &Editor::themeColorsChanged, this, &EditorUiController::applyThemeColors);
    connect(editor, &Editor::largeFileEditingRequested, this, [this, editor] {
        m_window.m_documentController->openLargeFileForEditing(editor);
    });
    connect(editor, &Editor::shortcutPressed, this, &EditorUiController::triggerActionFor);
    connect(editor, &Editor::pageRestoredAfterCrash, this, [this, editor] {
        applyEditorSettings(editor);
        editor->setSpellCheck(editor->isSpellCheckEnabled(), editor->spellCheckLanguage());
        m_window.m_documentController->restoreDocumentAfterCrash(editor);
    });

    applyEditorSettings(editor);
    editor->setSpellCheck(m_settings.General.getSpellCheck(),
        SpellChecker::shared().defaultLanguage(m_settings.General.getSpellCheckLanguage()));
}

void EditorUiController::applyEditorSettings(Editor* editor)
{
    editor->setLineWrap(m_ui.actionWord_wrap->isChecked());
    editor->setTabsVisible(m_ui.actionShow_Tabs->isChecked());
    editor->setEOLVisible(m_ui.actionShow_End_of_Line->isChecked());
    editor->setWhitespaceVisible(m_ui.actionShow_Spaces->isChecked());
    editor->setIndentGuidesVisible(m_ui.actionShow_Indent_Guide->isChecked());
    editor->setWrapSymbolVisible(m_ui.actionShow_Wrap_Symbol->isChecked());
    editor->setColumnRulers(rulerColumnsFor(editor, m_ui.actionShow_Column_Ruler->isChecked()));
    editor->setOverwrite(m_overwrite);
    editor->setFont(m_settings.Appearance.getOverrideFontFamily(),
        m_settings.Appearance.getOverrideFontSize(),
        m_settings.Appearance.getOverrideLineHeight());
    editor->setLineNumbersVisible(m_settings.Appearance.getShowLineNumbers());
    editor->setSmartIndent(m_settings.General.getSmartIndentation());
    editor->setMathEnabled(m_ui.actionMath_Rendering->isChecked());
    editor->setForwardedShortcuts(m_forwardedShortcuts);
}

void EditorUiController::currentEditorChanged(EditorTabWidget* tabWidget, int tab)
{
    if (tab == -1)
        return;

    Editor* editor = tabWidget->editor(tab);
    refreshCurrentEditor(editor);
    editor->requestDocumentInfo();
    editor->setFocus();
}

void EditorUiController::setWindowTitle(const QString& title)
{
    const QString newTitle = title.isNull() ? QApplication::applicationName() : title;
    if (newTitle != m_window.windowTitle())
        m_window.setWindowTitle(newTitle);
}

void EditorUiController::refreshCurrentEditor(Editor* editor)
{
    m_window.m_sbFileFormatBtn->setText(editor->getLanguage()->name);

    // The title of a document with a file shows whether it has unsaved changes; it is set once the editor page has
    // answered, below.
    if (editor->filePath().isEmpty()) {
        QString newTitle;
        EditorTabWidget* tabWidget = m_editorContainer.tabWidgetFromEditor(editor);
        if (tabWidget != nullptr) {
            const int tab = tabWidget->indexOf(editor);
            if (tab != -1)
                newTitle = QString("%1 - %2").arg(tabWidget->tabText(tab)).arg(QApplication::applicationName());
        }
        setWindowTitle(newTitle);
    }

    QPointer<Editor> guardedEditor = editor;
    QPointer<EditorUiController> guardedController = this;
    editor->isCleanP().then([guardedController, guardedEditor](bool isClean) {
        if (!guardedController || !guardedEditor || guardedController->currentEditor() != guardedEditor)
            return;
        const QUrl fileName = guardedEditor->filePath();
        if (!fileName.isEmpty()) {
            const QString path = fileName.toDisplayString(
                QUrl::RemovePassword | QUrl::RemoveUserInfo | QUrl::RemovePort | QUrl::RemoveAuthority |
                QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::PreferLocalFile | QUrl::RemoveFilename |
                QUrl::NormalizePathSegments | QUrl::StripTrailingSlash);
            guardedController->setWindowTitle(QString("%1%2 (%3) - %4")
                    .arg(Notepadqq::fileNameFromUrl(fileName))
                    .arg(isClean ? "" : "*")
                    .arg(path)
                    .arg(QApplication::applicationName()));
        }
        guardedController->m_ui.actionRename->setEnabled(!fileName.isEmpty());
        guardedController->m_ui.actionMove_to_New_Window->setEnabled(isClean);
        guardedController->m_ui.actionOpen_in_New_Window->setEnabled(isClean);
    });

    const bool allowReloading = !editor->filePath().isEmpty();
    m_ui.actionReload_File_Interpreted_As->setEnabled(allowReloading);
    m_ui.actionReload_from_Disk->setEnabled(allowReloading);

    const QString eol = editor->endOfLineSequence();
    if (eol == "\r\n") {
        m_ui.actionWindows_Format->setChecked(true);
        m_window.m_sbEOLFormatBtn->setText(m_window.tr("Windows"));
    } else if (eol == "\n") {
        m_ui.actionUNIX_Format->setChecked(true);
        m_window.m_sbEOLFormatBtn->setText(m_window.tr("UNIX / OS X"));
    } else if (eol == "\r") {
        m_ui.actionMac_Format->setChecked(true);
        m_window.m_sbEOLFormatBtn->setText(m_window.tr("Old Mac"));
    }

    QString encoding;
    const bool isUnicodeCodec = editor->codec()->mibEnum() == MIB_UTF_8 || DocEngine::isUtf16Codec(editor->codec());
    if (isUnicodeCodec && !editor->bom()) {
        encoding = m_window.tr("%1 w/o BOM").arg(QString::fromUtf8(editor->codec()->name()));
    } else {
        encoding = QString::fromUtf8(editor->codec()->name());
    }
    m_window.m_sbTextFormatBtn->setText(encoding);

    if (editor->isUsingCustomIndentationMode())
        m_ui.actionIndentation_Custom->setChecked(true);
    else
        m_ui.actionIndentation_Default_Settings->setChecked(true);

    refreshSpellCheckMenu(editor);
}

void EditorUiController::refreshCursorInfo(const QMap<QString, QVariant>& data)
{
    const auto cursorData = data["cursor"].toList();
    const auto selectionData = data["selections"].toList();
    const auto contentData = data["content"].toList();
    QString message = m_window.tr("Ln %1, Col %2").arg(cursorData[0].toInt() + 1).arg(cursorData[1].toInt() + 1);
    message += m_window.tr("    Sel %1 (%2)").arg(selectionData[1].toInt()).arg(selectionData[0].toInt());
    message += m_window.tr("    %1 chars, %2 lines").arg(contentData[1].toInt()).arg(contentData[0].toInt());
    m_window.m_sbDocumentInfoLabel->setText(message);
}

void EditorUiController::cursorActivity(Editor* editor, const QMap<QString, QVariant>& data)
{
    if (editor != nullptr && currentEditor() == editor)
        refreshCursorInfo(data);
}

void EditorUiController::currentLanguageChanged(Editor* editor)
{
    if (currentEditor() == editor)
        refreshCurrentEditor(editor);
}

void EditorUiController::handleMouseWheel(EditorTabWidget* tabWidget, int tab, QWheelEvent* event)
{
    // Zoom change for one notch of a classic mouse wheel.
    constexpr qreal zoomPerWheelStep = 0.1;

    if (!(event->modifiers() & Qt::ControlModifier))
        return;

    const qreal currentZoom = tabWidget->editor(tab)->zoomFactor();
    // Touchpads and high-resolution wheels split one notch into several smaller events, so keep the fraction.
    const qreal wheelSteps = event->angleDelta().y() / qreal(QWheelEvent::DefaultDeltasPerStep);
    const qreal newZoom = currentZoom + wheelSteps * zoomPerWheelStep;
    tabWidget->setZoomFactor(newZoom);
    m_settings.General.setZoom(newZoom);
}

void EditorUiController::toggleOverwrite()
{
    m_overwrite = !m_overwrite;
    m_editorContainer.forEachEditor([this](const int, const int, EditorTabWidget*, Editor* editor) {
        editor->setOverwrite(m_overwrite);
        return true;
    });
    m_window.m_sbOvertypeBtn->setText(m_overwrite ? m_window.tr("OVR") : m_window.tr("INS"));
}

void EditorUiController::setCurrentEditorLanguage(const QString& language)
{ currentEditor()->setLanguage(language); }

bool EditorUiController::updateSymbols(bool visible)
{
    if (!visible && m_ui.actionShow_All_Characters->isChecked()) {
        m_settings.General.setTabsVisible(m_ui.actionShow_Tabs->isChecked());
        m_settings.General.setSpacesVisisble(m_ui.actionShow_Spaces->isChecked());
        m_settings.General.setShowEOL(m_ui.actionShow_End_of_Line->isChecked());
        m_ui.actionShow_All_Characters->blockSignals(true);
        m_ui.actionShow_All_Characters->setChecked(false);
        m_ui.actionShow_All_Characters->blockSignals(false);
        m_settings.General.setShowAllSymbols(false);
        return true;
    }

    if (visible && !m_ui.actionShow_All_Characters->isChecked()) {
        const bool showEol = m_ui.actionShow_End_of_Line->isChecked();
        const bool showTabs = m_ui.actionShow_Tabs->isChecked();
        const bool showSpaces = m_ui.actionShow_Spaces->isChecked();
        if (showEol && showTabs && showSpaces)
            m_ui.actionShow_All_Characters->setChecked(true);
    }
    return false;
}

void EditorUiController::setTabsVisible(bool visible)
{
    m_editorContainer.forEachEditorConcurrent(
        [visible](const int, const int, EditorTabWidget*, Editor* editor, std::function<void()> done) {
            editor->setTabsVisible(visible);
            done();
        });
    if (!updateSymbols(visible))
        m_settings.General.setTabsVisible(visible);
}

void EditorUiController::setSpacesVisible(bool visible)
{
    m_editorContainer.forEachEditorConcurrent(
        [visible](const int, const int, EditorTabWidget*, Editor* editor, std::function<void()> done) {
            editor->setWhitespaceVisible(visible);
            done();
        });
    if (!updateSymbols(visible))
        m_settings.General.setSpacesVisisble(visible);
}

void EditorUiController::setEndOfLineVisible(bool visible)
{
    m_editorContainer.forEachEditorConcurrent(
        [visible](const int, const int, EditorTabWidget*, Editor* editor, std::function<void()> done) {
            editor->setEOLVisible(visible);
            done();
        });
    if (!updateSymbols(visible))
        m_settings.General.setShowEOL(visible);
}

void EditorUiController::setSymbols(bool visible)
{
    if (visible) {
        m_ui.actionShow_End_of_Line->setChecked(true);
        m_ui.actionShow_Tabs->setChecked(true);
        m_ui.actionShow_Spaces->setChecked(true);
    } else {
        bool showEol = m_settings.General.getShowEOL();
        bool showTabs = m_settings.General.getTabsVisible();
        bool showSpaces = m_settings.General.getSpacesVisisble();
        if (showEol && showTabs && showSpaces) {
            showEol = !showEol;
            showTabs = !showTabs;
            showSpaces = !showSpaces;
        }
        m_ui.actionShow_End_of_Line->setChecked(showEol);
        m_ui.actionShow_Tabs->setChecked(showTabs);
        m_ui.actionShow_Spaces->setChecked(showSpaces);
    }

    m_editorContainer.forEachEditorConcurrent(
        [this, visible](const int, const int, EditorTabWidget*, Editor* editor, std::function<void()> done) {
            editor->setEOLVisible(m_ui.actionShow_End_of_Line->isChecked());
            editor->setTabsVisible(m_ui.actionShow_Tabs->isChecked());
            editor->setWhitespaceVisible(visible);
            done();
        });
    m_settings.General.setShowAllSymbols(visible);
}

void EditorUiController::setMathRendering(bool enabled)
{
    m_editorContainer.forEachEditorConcurrent(
        [enabled](const int, const int, EditorTabWidget*, Editor* editor, std::function<void()> done) {
            editor->setMathEnabled(enabled);
            done();
        });
    m_settings.General.setMathRendering(enabled);
}

void EditorUiController::setIndentGuidesVisible(bool visible)
{
    m_editorContainer.forEachEditor([visible](const int, const int, EditorTabWidget*, Editor* editor) {
        editor->setIndentGuidesVisible(visible);
        return true;
    });
    m_settings.General.setShowIndentGuides(visible);
}

QList<int> EditorUiController::rulerColumnsFor(const Editor* editor, bool visible) const
{
    if (!visible)
        return QList<int>();
    if (editor->maxLineLength() > 0)
        return {editor->maxLineLength()};
    return ColumnRulers::parse(m_settings.Appearance.getColumnRulers());
}

void EditorUiController::setColumnRulersVisible(bool visible)
{
    m_editorContainer.forEachEditor([this, visible](const int, const int, EditorTabWidget*, Editor* editor) {
        editor->setColumnRulers(rulerColumnsFor(editor, visible));
        return true;
    });
    m_settings.General.setShowColumnRulers(visible);
}

void EditorUiController::setWrapSymbolVisible(bool visible)
{
    m_editorContainer.forEachEditor([visible](const int, const int, EditorTabWidget*, Editor* editor) {
        editor->setWrapSymbolVisible(visible);
        return true;
    });
    m_settings.General.setShowWrapSymbol(visible);
}

void EditorUiController::setWordWrap(bool enabled)
{
    m_editorContainer.forEachEditor([enabled](const int, const int, EditorTabWidget*, Editor* editor) {
        editor->setLineWrap(enabled);
        return true;
    });
    m_settings.General.setWordWrap(enabled);
}

void EditorUiController::setSmartIndent(bool enabled)
{
    m_editorContainer.forEachEditor([enabled](const int, const int, EditorTabWidget*, Editor* editor) {
        editor->setSmartIndent(enabled);
        return true;
    });
    m_settings.General.setSmartIndentation(enabled);
}

void EditorUiController::setZoom(qreal zoom)
{
    m_editorContainer.currentTabWidget()->setZoomFactor(zoom);
    m_settings.General.setZoom(zoom);
}

void EditorUiController::restoreDefaultZoom()
{
    const qreal zoom = m_settings.General.resetZoom();
    m_editorContainer.currentTabWidget()->setZoomFactor(zoom);
}

void EditorUiController::restoreSavedZoom()
{
    const qreal zoom = m_settings.General.getZoom();
    for (int i = 0; i < m_editorContainer.count(); ++i)
        m_editorContainer.tabWidget(i)->setZoomFactor(zoom);
}

void EditorUiController::adjustZoom(qreal delta)
{ setZoom(currentEditor()->zoomFactor() + delta); }

void EditorUiController::copySelections()
{
    if (LargeFileView* view = currentEditor()->largeFileView()) {
        QApplication::clipboard()->setText(view->selectedText());
        return;
    }
    currentEditor()->selectedTexts().then(
        [](const QStringList& selections) { QApplication::clipboard()->setText(selections.join("\n")); });
}

void EditorUiController::pasteSelections()
{
    const QString text = QApplication::clipboard()->text().replace(QRegularExpression("\n|\r\n|\r"), "\n");
    currentEditor()->setSelectionsText(text.split("\n"));
}

void EditorUiController::cutSelections()
{
    m_ui.actionCopy->trigger();
    currentEditor()->setSelectionsText(QStringList(""));
}

void EditorUiController::beginEndSelect()
{
    QPointer<EditorUiController> self = this;
    QPointer<Editor> editor = currentEditor();

    if (!m_beginSelectPositionSet) {
        m_beginSelectPositionSet = true;
        editor->cursorPositionP().then([self](const QPair<int, int>& position) {
            if (EditorUiController* controller = self.data())
                controller->m_beginSelectPosition = position;
        });
        return;
    }

    m_beginSelectPositionSet = false;
    // The editor page answers in order, so the begin position has arrived by the time the end position does.
    editor->cursorPositionP().then([self, editor](const QPair<int, int>& end) {
        if (!self || !editor)
            return;
        const QPair<int, int>& begin = self->m_beginSelectPosition;
        editor->setSelection(begin.first, begin.second, end.first, end.second);
    });
}

void EditorUiController::deleteSelections()
{ currentEditor()->setSelectionsText(QStringList("")); }

void EditorUiController::selectAll()
{
    if (LargeFileView* view = currentEditor()->largeFileView())
        view->selectAll();
    else
        sendEditorCommand("C_CMD_SELECT_ALL");
}

void EditorUiController::setRightToLeft()
{ sendEditorCommand("C_CMD_SET_RTL"); }

void EditorUiController::setLeftToRight()
{ sendEditorCommand("C_CMD_SET_LTR"); }

void EditorUiController::undo()
{ sendEditorCommand("C_CMD_UNDO"); }

void EditorUiController::redo()
{ sendEditorCommand("C_CMD_REDO"); }

void EditorUiController::setPlainText()
{ currentEditor()->setLanguage("plaintext"); }

void EditorUiController::transformSelectedText(const std::function<QString(const QString&)>& transform)
{
    QPointer<Editor> editor = currentEditor();
    editor->selectedTexts().then([editor, transform](QStringList selections) {
        if (!editor)
            return;
        for (int i = 0; i < selections.length(); ++i)
            selections.replace(i, transform(selections.at(i)));
        editor->setSelectionsText(selections, Editor::SelectMode::Selected);
    });
}

void EditorUiController::formatSelectionOrDocument(const QString& title, const Formatter& format)
{
    QPointer<Editor> editor = currentEditor();
    QPointer<EditorUiController> self = this;
    editor->selectedTexts()
        .then([editor](const QStringList& selections) {
            const bool nothingSelected =
                std::all_of(selections.begin(), selections.end(), [](const QString& text) { return text.isEmpty(); });
            if (!nothingSelected || !editor)
                return QtPromise::QPromise<QStringList>::resolve(selections);
            return editor->asyncSendMessageWithResultP("C_CMD_SELECT_ALL").then([editor]() {
                return editor ? editor->selectedTexts() : QtPromise::QPromise<QStringList>::reject(0);
            });
        })
        .then([editor](const QStringList& texts) {
            if (!editor)
                return QtPromise::QPromise<std::pair<QStringList, IndentationMode>>::reject(0);
            return editor->indentationModeP().then(
                [texts](const IndentationMode& indentation) { return std::make_pair(texts, indentation); });
        })
        .then([self, editor, title, format](const std::pair<QStringList, IndentationMode>& input) {
            if (!self || !editor)
                return;
            QStringList formatted;
            for (const QString& text : input.first) {
                const DocumentFormatter::FormatResult result = format(text, input.second);
                if (const auto* error = std::get_if<DocumentFormatter::FormatError>(&result)) {
                    self->showFormatError(title, *error);
                    return;
                }
                formatted.append(std::get<QString>(result));
            }
            editor->setSelectionsText(formatted, Editor::SelectMode::Selected);
        });
}

void EditorUiController::showFormatError(const QString& title, const DocumentFormatter::FormatError& error)
{
    QMessageBox::warning(&m_window,
        title,
        m_window.tr("The text could not be formatted: %1 (line %2, column %3).")
            .arg(error.message)
            .arg(error.line)
            .arg(error.column));
}

void EditorUiController::removeBanner(QWidget* banner)
{ delete banner; }

void EditorUiController::checkIndentationMode(Editor* editor)
{
    QPointer<Editor> guardedEditor = editor;
    QPointer<EditorUiController> guardedController = this;
    editor->detectDocumentIndentation().then([guardedController, guardedEditor](
                                                 const std::pair<IndentationMode, bool>& result) {
        if (!guardedController || !guardedEditor || !result.second)
            return;

        const IndentationMode detected = result.first;
        guardedEditor->indentationModeP().then([guardedController, guardedEditor, detected](IndentationMode current) {
            if (!guardedController || !guardedEditor)
                return;
            const bool differentTabSpaces = detected.useTabs != current.useTabs;
            const bool differentSpaceSize = !detected.useTabs && !current.useTabs && detected.size != current.size;
            if (!differentTabSpaces && !differentSpaceSize)
                return;

            auto* banner =
                new BannerIndentationDetected(differentSpaceSize, detected, current, &guardedController->m_window);
            banner->setObjectName("indentationdetected");
            guardedEditor->insertBanner(banner);

            connect(
                banner, &BannerIndentationDetected::useApplicationSettings, guardedController, [guardedEditor, banner] {
                    if (!guardedEditor)
                        return;
                    guardedEditor->removeBanner(banner);
                    guardedEditor->setFocus();
                });
            connect(banner,
                &BannerIndentationDetected::useDocumentSettings,
                guardedController,
                [guardedController, guardedEditor, banner, detected] {
                    EditorUiController* controller = guardedController.data();
                    Editor* target = guardedEditor.data();
                    if (controller == nullptr || target == nullptr)
                        return;
                    target->removeBanner(banner);
                    if (detected.useTabs)
                        target->setCustomIndentationMode(true);
                    else
                        target->setCustomIndentationMode(detected.useTabs, detected.size);
                    controller->m_ui.actionIndentation_Custom->setChecked(true);
                    target->setFocus();
                });
        });
    });
}

void EditorUiController::setEndOfLineSequence(const QString& sequence)
{
    Editor* editor = currentEditor();
    editor->setEndOfLineSequence(sequence);
    editor->markDirty();
}

void EditorUiController::convertEditorEncoding(Editor* editor, QTextCodec* codec, bool bom)
{
    editor->setCodec(codec);
    editor->setBom(bom);
    editor->markDirty();
    if (editor == currentEditor())
        refreshCurrentEditor(editor);
}

void EditorUiController::convertCurrentEditorEncoding(QTextCodec* codec, bool bom)
{ convertEditorEncoding(currentEditor(), codec, bom); }

void EditorUiController::reinterpretCurrentEditorEncoding(QTextCodec* codec, bool bom)
{
    QPointer<EditorUiController> self = this;
    m_docEngine.reinterpretEncoding(currentEditor(), codec, bom).then([self]() {
        if (self)
            self->refreshCurrentEditor(self->currentEditor());
    });
}

void EditorUiController::chooseEncodingForConversion()
{
    Editor* editor = currentEditor();
    auto* dialog = new frmEncodingChooser(&m_window);
    dialog->setEncoding(editor->codec());
    dialog->setInfoText(m_window.tr("Convert to:"));
    if (dialog->exec() == QDialog::Accepted)
        convertEditorEncoding(editor, dialog->selectedCodec(), false);
    dialog->deleteLater();
}

void EditorUiController::chooseEncodingForReload()
{
    Editor* editor = currentEditor();
    if (editor->filePath().isEmpty())
        return;

    auto* dialog = new frmEncodingChooser(&m_window);
    dialog->setEncoding(editor->codec());
    dialog->setInfoText(m_window.tr("Reload as:"));
    if (dialog->exec() == QDialog::Accepted) {
        m_docEngine.getDocumentLoader()
            .setUrl(editor->filePath())
            .setTabWidget(m_editorContainer.currentTabWidget())
            .setTextCodec(dialog->selectedCodec())
            .execute();
    }
    dialog->deleteLater();
}

void EditorUiController::useDefaultIndentation()
{ currentEditor()->clearCustomIndentationMode(); }

void EditorUiController::chooseCustomIndentation()
{
    QPointer<EditorUiController> self = this;
    QPointer<Editor> editor = currentEditor();
    editor->indentationModeP().then([self, editor](const IndentationMode& current) {
        if (!self || !editor)
            return;

        auto* dialog = new frmIndentationMode(&self->m_window);
        dialog->populateWidgets(current);
        // The dialog runs its own event loop, so the editor may have been closed meanwhile.
        if (dialog->exec() == QDialog::Accepted && self && editor) {
            const IndentationMode indentation = dialog->indentationMode();
            editor->setCustomIndentationMode(indentation.useTabs, indentation.size);
        }
        dialog->deleteLater();
        if (!self || !editor)
            return;

        if (editor->isUsingCustomIndentationMode())
            self->m_ui.actionIndentation_Custom->setChecked(true);
        else
            self->m_ui.actionIndentation_Default_Settings->setChecked(true);
    });
}

void EditorUiController::chooseEncodingForInterpretation()
{
    Editor* editor = currentEditor();
    auto* dialog = new frmEncodingChooser(&m_window);
    dialog->setEncoding(editor->codec());
    dialog->setInfoText(m_window.tr("Interpret as:"));
    if (dialog->exec() == QDialog::Accepted)
        m_docEngine.reinterpretEncoding(editor, dialog->selectedCodec(), false);
    dialog->deleteLater();
}

QtPromise::QPromise<QStringList> EditorUiController::currentWordOrSelections()
{
    QPointer<Editor> editor = currentEditor();
    return editor->selectedTexts().then([editor](const QStringList& selections) {
        if (!editor)
            return QtPromise::QPromise<QStringList>::resolve({});
        if (selections.isEmpty() || selections.first().isEmpty())
            return editor->getCurrentWord().then([](const QString& word) { return QStringList(word); });
        return QtPromise::QPromise<QStringList>::resolve(selections);
    });
}

QtPromise::QPromise<QString> EditorUiController::currentWordOrSelection()
{
    return currentWordOrSelections().then(
        [](const QStringList& terms) { return terms.isEmpty() ? QString() : terms.first(); });
}

void EditorUiController::sendEditorCommand(const QString& command)
{ currentEditor()->sendMessage(command); }

void EditorUiController::goToLine()
{
    if (LargeFileView* view = currentEditor()->largeFileView()) {
        bool accepted = false;
        const qint64 lines = view->document().lineCount();
        const int line = QInputDialog::getInt(&m_window,
            m_window.tr("Go to line"),
            m_window.tr("Line (1 - %1):").arg(lines),
            static_cast<int>(view->cursorPosition().line) + 1,
            1,
            static_cast<int>(std::min<qint64>(lines, INT_MAX)),
            1,
            &accepted);
        if (accepted)
            view->moveCursor({line - 1, 0}, LargeFileView::SelectionMode::Move);
        view->setFocus();
        return;
    }
    QPointer<Editor> editor = currentEditor();
    QPointer<EditorUiController> guardedController = this;
    auto currentLine = std::make_shared<int>(0);
    editor->cursorPositionP()
        .then([editor, currentLine](const QPair<int, int>& cursor) {
            *currentLine = cursor.first;
            return editor ? editor->lineCount() : QtPromise::QPromise<int>::reject(0);
        })
        .then([guardedController, editor, currentLine](int lines) {
            if (!guardedController || !editor)
                return;
            frmLineNumberChooser chooser(1, lines, *currentLine + 1, &guardedController->m_window);
            if (chooser.exec() == QDialog::Accepted) {
                const int line = chooser.value();
                editor->setSelection(line - 1, 0, line - 1, 0);
            }
        });
}
