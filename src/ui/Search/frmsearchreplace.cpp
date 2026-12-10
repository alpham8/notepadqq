#include "include/Search/frmsearchreplace.h"

#include "include/EditorNS/editor_properties.h"
#include "include/Search/searchstring.h"
#include "include/editortabwidget.h"
#include "include/iconprovider.h"
#include "include/nqqsettings.h"
#include "ui_frmsearchreplace.h"

#include <QAbstractButton>
#include <QActionGroup>
#include <QCompleter>
#include <QFileDialog>
#include <QHideEvent>
#include <QLineEdit>
#include <QPointer>
#include <QThread>

frmSearchReplace::frmSearchReplace(TopEditorContainer* topEditorContainer, QWidget* parent)
    : QMainWindow(parent)
    , ui(new Ui::frmSearchReplace)
    , m_topEditorContainer(topEditorContainer)
{
    ui->setupUi(this);

    // A dialog of the main window, not a window of its own: tiling window managers float it, and it has no task bar
    // entry. It stays a QMainWindow for its tool bar.
    setWindowFlags(((windowFlags() & ~Qt::WindowType_Mask) | Qt::Dialog | Qt::CustomizeWindowHint) &
                   ~Qt::WindowMaximizeButtonHint);

    move(parentWidget()->window()->frameGeometry().topLeft() + parentWidget()->window()->rect().center() -
         rect().center());

    ui->cmbSearch->completer()->setCaseSensitivity(Qt::CaseSensitive);
    ui->cmbReplace->completer()->setCaseSensitivity(Qt::CaseSensitive);

    NqqSettings& s = NqqSettings::getInstance();

    ui->cmbSearch->addItems(s.Search.getSearchHistory());
    ui->cmbSearch->setCurrentText("");
    ui->cmbReplace->addItems(s.Search.getReplaceHistory());
    ui->cmbReplace->setCurrentText("");

    connect(ui->cmbSearch->lineEdit(), &QLineEdit::textEdited, this, &frmSearchReplace::on_searchStringEdited);
    connect(ui->cmbSearch->lineEdit(), &QLineEdit::returnPressed, this, &frmSearchReplace::on_btnFindNext_clicked);
    connect(ui->cmbReplace->lineEdit(), &QLineEdit::returnPressed, this, &frmSearchReplace::on_btnFindNext_clicked);

    connect(ui->actionAdvancedSearch, &QAction::triggered, this, &frmSearchReplace::toggleAdvancedSearch);

    ui->actionFind->setIcon(IconProvider::fromTheme("edit-find"));
    ui->actionReplace->setIcon(IconProvider::fromTheme("edit-find-replace"));

    QActionGroup* tabGroup = new QActionGroup(this);
    tabGroup->addAction(ui->actionFind);
    tabGroup->addAction(ui->actionReplace);
    tabGroup->addAction(ui->actionAdvancedSearch);
    tabGroup->setExclusive(true);

    // Initialize all the tabs
    ui->actionFind->setChecked(true);
    ui->actionReplace->setChecked(true);

    restoreOptions();
    // The status line keeps its height when empty, so that the window does not change its size with every message.
    ui->lblStatus->setMinimumHeight(ui->lblStatus->fontMetrics().height());
    ui->chkShowAdvanced->toggled(ui->chkShowAdvanced->isChecked());
    const QList<QAbstractButton*> options = {ui->radSearchPlainText,
        ui->radSearchWithSpecialChars,
        ui->radSearchWithRegex,
        ui->chkMatchCase,
        ui->chkMatchWholeWord,
        ui->chkShowAdvanced};
    for (QAbstractButton* option : options)
        connect(option, &QAbstractButton::toggled, this, &frmSearchReplace::storeOptions);

    setCurrentTab(TabSearch);
}

void frmSearchReplace::restoreOptions()
{
    const NqqSettings& settings = NqqSettings::getInstance();
    const auto mode = static_cast<SearchHelpers::SearchMode>(settings.Search.getMode());
    if (mode == SearchHelpers::SearchMode::Regex)
        ui->radSearchWithRegex->setChecked(true);
    else if (mode == SearchHelpers::SearchMode::SpecialChars)
        ui->radSearchWithSpecialChars->setChecked(true);
    else
        ui->radSearchPlainText->setChecked(true);

    ui->chkMatchCase->setChecked(settings.Search.getMatchCase());
    // The modes that cannot match whole words disable the option.
    if (ui->chkMatchWholeWord->isEnabled())
        ui->chkMatchWholeWord->setChecked(settings.Search.getMatchWholeWord());
    ui->chkShowAdvanced->setChecked(settings.Search.getShowAdvancedOptions());
}

void frmSearchReplace::storeOptions()
{
    NqqSettings& settings = NqqSettings::getInstance();
    settings.Search.setMode(static_cast<int>(searchModeFromUI()));
    settings.Search.setMatchCase(ui->chkMatchCase->isChecked());
    settings.Search.setMatchWholeWord(ui->chkMatchWholeWord->isChecked());
    settings.Search.setShowAdvancedOptions(ui->chkShowAdvanced->isChecked());
}

frmSearchReplace::~frmSearchReplace()
{ delete ui; }

void frmSearchReplace::keyPressEvent(QKeyEvent* evt)
{
    switch (evt->key()) {
    case Qt::Key_Escape:
        close();
        break;
    default:
        QMainWindow::keyPressEvent(evt);
    }
}

void frmSearchReplace::hideEvent(QHideEvent* event)
{
    QMainWindow::hideEvent(event);

    if (event->spontaneous())
        return;

    parentWidget()->window()->activateWindow();
    EditorTabWidget* tabWidget = m_topEditorContainer->currentTabWidget();
    if (tabWidget != nullptr && tabWidget->currentEditor() != nullptr)
        tabWidget->currentEditor()->setFocus();
}

void frmSearchReplace::show(Tabs defaultTab)
{
    setCurrentTab(defaultTab);
    ui->cmbSearch->setFocus();
    ui->cmbSearch->lineEdit()->selectAll();
    QMainWindow::show();
    manualSizeAdjust();
}

void frmSearchReplace::setSearchText(QString string)
{ ui->cmbSearch->setCurrentText(string); }

void frmSearchReplace::setCurrentTab(Tabs tab)
{
    if (tab == TabSearch) {
        ui->actionFind->setChecked(true);
    } else if (tab == TabReplace) {
        ui->actionReplace->setChecked(true);
    }
}

Editor* frmSearchReplace::currentEditor()
{ return this->m_topEditorContainer->currentTabWidget()->currentEditor(); }

QString frmSearchReplace::regexModifiersFromSearchOptions(SearchHelpers::SearchOptions searchOptions)
{
    QString modifiers = "m";
    if (!searchOptions.MatchCase)
        modifiers.append("i");

    return modifiers;
}

void frmSearchReplace::search(
    QString string, SearchHelpers::SearchMode searchMode, bool forward, SearchHelpers::SearchOptions searchOptions)
{
    if (!string.isEmpty()) {
        QString rawSearch = SearchString::format(string, searchMode, searchOptions);

        auto editor = currentEditor();

        if (searchOptions.SearchFromStart) {
            editor->setCursorPosition(0, 0);
        }

        QList<QVariant> data = QList<QVariant>();
        data.append(rawSearch);
        data.append(regexModifiersFromSearchOptions(searchOptions));
        data.append(forward);
        QPointer<frmSearchReplace> self = this;
        editor->asyncSendMessageWithResultP("C_FUN_SEARCH", QVariant::fromValue(data))
            .then([self, forward](const QVariant& result) {
                if (self)
                    self->showSearchResult(result, forward);
            });
    }
}

void frmSearchReplace::replace(QString string,
    QString replacement,
    SearchHelpers::SearchMode searchMode,
    bool forward,
    SearchHelpers::SearchOptions searchOptions)
{
    if (!string.isEmpty()) {
        QString rawSearch = SearchString::format(string, searchMode, searchOptions);
        if (searchMode == SearchHelpers::SearchMode::SpecialChars) {
            replacement = SearchString::unescape(replacement);
        } else if (searchMode == SearchHelpers::SearchMode::Regex) {
            replacement = SearchString::unescapeRegexReplacement(replacement);
        }

        auto editor = currentEditor();

        if (searchOptions.SearchFromStart) {
            editor->setCursorPosition(0, 0);
        }

        QList<QVariant> data = QList<QVariant>();
        data.append(rawSearch);
        data.append(regexModifiersFromSearchOptions(searchOptions));
        data.append(forward);
        data.append(replacement);
        data.append(QString::number(static_cast<int>(searchMode)));
        QPointer<frmSearchReplace> self = this;
        editor->asyncSendMessageWithResultP("C_FUN_REPLACE", QVariant::fromValue(data))
            .then([self, forward](const QVariant& result) {
                if (self)
                    self->showSearchResult(result, forward);
            });
    }
}

QtPromise::QPromise<int> frmSearchReplace::replaceAll(QString string,
    QString replacement,
    SearchHelpers::SearchMode searchMode,
    SearchHelpers::SearchOptions searchOptions)
{
    QString rawSearch = SearchString::format(string, searchMode, searchOptions);
    if (searchMode == SearchHelpers::SearchMode::SpecialChars) {
        replacement = SearchString::unescape(replacement);
    } else if (searchMode == SearchHelpers::SearchMode::Regex) {
        replacement = SearchString::unescapeRegexReplacement(replacement);
    }

    QList<QVariant> data = QList<QVariant>();
    data.append(rawSearch);
    data.append(regexModifiersFromSearchOptions(searchOptions));
    data.append(replacement);
    data.append(QString::number(static_cast<int>(searchMode)));
    data.append(static_cast<bool>(searchOptions.InSelection));
    return currentEditor()
        ->asyncSendMessageWithResultP("C_FUN_REPLACE_ALL", QVariant::fromValue(data))
        .then([](const QVariant& count) { return count.toInt(); });
}

QtPromise::QPromise<int> frmSearchReplace::selectAll(
    QString string, SearchHelpers::SearchMode searchMode, SearchHelpers::SearchOptions searchOptions)
{
    QString rawSearch = SearchString::format(string, searchMode, searchOptions);

    QList<QVariant> data = QList<QVariant>();
    data.append(rawSearch);
    data.append(regexModifiersFromSearchOptions(searchOptions));
    data.append(static_cast<bool>(searchOptions.InSelection));
    return currentEditor()
        ->asyncSendMessageWithResultP("C_FUN_SEARCH_SELECT_ALL", QVariant::fromValue(data))
        .then([](const QVariant& count) { return count.toInt(); });
}

QtPromise::QPromise<int> frmSearchReplace::countMatches(
    QString string, SearchHelpers::SearchMode searchMode, SearchHelpers::SearchOptions searchOptions)
{
    QList<QVariant> data = QList<QVariant>();
    data.append(SearchString::format(string, searchMode, searchOptions));
    data.append(regexModifiersFromSearchOptions(searchOptions));
    data.append(static_cast<bool>(searchOptions.InSelection));
    return currentEditor()
        ->asyncSendMessageWithResultP("C_FUN_COUNT_MATCHES", QVariant::fromValue(data))
        .then([](const QVariant& count) { return count.toInt(); });
}

void frmSearchReplace::showSearchResult(const QVariant& result, bool forward)
{
    const QVariantMap outcome = result.toMap();
    if (!outcome.value("found").toBool())
        ui->lblStatus->setText(tr("No match."));
    else if (!outcome.value("wrapped").toBool())
        ui->lblStatus->clear();
    else if (forward)
        ui->lblStatus->setText(tr("Reached the end of the document, continued from the start."));
    else
        ui->lblStatus->setText(tr("Reached the start of the document, continued from the end."));
}

void frmSearchReplace::setInSelection(bool inSelection)
{ ui->chkInSelection->setChecked(inSelection); }

SearchHelpers::SearchMode frmSearchReplace::searchModeFromUI()
{
    if (ui->radSearchPlainText->isChecked())
        return SearchHelpers::SearchMode::PlainText;

    else if (ui->radSearchWithSpecialChars->isChecked())
        return SearchHelpers::SearchMode::SpecialChars;

    else if (ui->radSearchWithRegex->isChecked())
        return SearchHelpers::SearchMode::Regex;

    else
        return SearchHelpers::SearchMode::PlainText;
}

SearchHelpers::SearchOptions frmSearchReplace::searchOptionsFromUI()
{
    SearchHelpers::SearchOptions searchOptions;

    if (ui->chkMatchCase->isChecked())
        searchOptions.MatchCase = true;
    if (ui->chkMatchWholeWord->isChecked())
        searchOptions.MatchWholeWord = true;
    if (ui->chkInSelection->isChecked())
        searchOptions.InSelection = true;

    return searchOptions;
}

void frmSearchReplace::findFromUI(bool forward, bool searchFromStart)
{
    SearchHelpers::SearchOptions sOpts = searchOptionsFromUI();
    sOpts.SearchFromStart = searchFromStart;

    this->search(ui->cmbSearch->currentText(), searchModeFromUI(), forward, sOpts);
}

void frmSearchReplace::replaceFromUI(bool forward, bool searchFromStart)
{
    SearchHelpers::SearchOptions sOpts = searchOptionsFromUI();
    sOpts.SearchFromStart = searchFromStart;

    this->replace(ui->cmbSearch->currentText(), ui->cmbReplace->currentText(), searchModeFromUI(), forward, sOpts);
}

void frmSearchReplace::on_btnFindNext_clicked()
{
    findFromUI(true);
    addToSearchHistory(ui->cmbSearch->currentText());
}

void frmSearchReplace::on_btnFindPrev_clicked()
{
    findFromUI(false);
    addToSearchHistory(ui->cmbSearch->currentText());
}

void frmSearchReplace::on_btnReplaceNext_clicked()
{
    replaceFromUI(true);
    addToSearchHistory(ui->cmbSearch->currentText());
    addToReplaceHistory(ui->cmbReplace->currentText());
}

void frmSearchReplace::on_btnReplacePrev_clicked()
{
    replaceFromUI(false);
    addToSearchHistory(ui->cmbSearch->currentText());
    addToReplaceHistory(ui->cmbReplace->currentText());
}

void frmSearchReplace::on_btnReplaceAll_clicked()
{
    QPointer<frmSearchReplace> self = this;
    this->replaceAll(
            ui->cmbSearch->currentText(), ui->cmbReplace->currentText(), searchModeFromUI(), searchOptionsFromUI())
        .then([self](int n) {
            if (self)
                self->ui->lblStatus->setText(tr("Replaced: %1").arg(n));
        });

    addToSearchHistory(ui->cmbSearch->currentText());
    addToReplaceHistory(ui->cmbReplace->currentText());
}

void frmSearchReplace::on_btnSelectAll_clicked()
{
    QPointer<frmSearchReplace> self = this;
    this->selectAll(ui->cmbSearch->currentText(), searchModeFromUI(), searchOptionsFromUI()).then([self](int count) {
        if (!self)
            return;
        if (count == 0) {
            self->ui->lblStatus->setText(tr("No match."));
        } else {
            self->ui->lblStatus->setText(tr("Matches: %1").arg(count));
            // Focus on main window
            self->m_topEditorContainer->activateWindow();
        }
    });

    addToSearchHistory(ui->cmbSearch->currentText());
}

void frmSearchReplace::on_btnCount_clicked()
{
    if (ui->cmbSearch->currentText().isEmpty())
        return;

    QPointer<frmSearchReplace> self = this;
    countMatches(ui->cmbSearch->currentText(), searchModeFromUI(), searchOptionsFromUI()).then([self](int count) {
        if (self)
            self->ui->lblStatus->setText(tr("Matches: %1").arg(count));
    });
    addToSearchHistory(ui->cmbSearch->currentText());
}

void frmSearchReplace::on_actionReplace_toggled(bool on)
{
    ui->btnReplaceAll->setVisible(on);
    ui->btnReplaceNext->setVisible(on);
    ui->btnReplacePrev->setVisible(on);
    ui->cmbReplace->setVisible(on);
    ui->lblReplace->setVisible(on);

    ui->cmbSearch->setFocus();

    manualSizeAdjust();
}

void frmSearchReplace::on_actionFind_toggled(bool /*on*/)
{
    ui->cmbSearch->setFocus();

    manualSizeAdjust();
}

void frmSearchReplace::manualSizeAdjust()
{
    int curX = geometry().x();
    int curY = geometry().y();

    QApplication::processEvents();
    QApplication::processEvents();
    setGeometry(curX, curY, width(), 0);

    setFixedSize(width(), height());
}

void frmSearchReplace::on_chkShowAdvanced_toggled(bool checked)
{
    if (checked)
        ui->groupAdvanced->show();
    else
        ui->groupAdvanced->hide();

    manualSizeAdjust();
}

void frmSearchReplace::on_radSearchWithRegex_toggled(bool checked)
{
    if (checked) {
        ui->chkMatchWholeWord->setChecked(false);
        ui->chkMatchWholeWord->setEnabled(false);

        manualSizeAdjust();
    }
}

void frmSearchReplace::on_radSearchPlainText_toggled(bool checked)
{
    if (checked) {
        ui->chkMatchWholeWord->setEnabled(true);

        manualSizeAdjust();
    }
}

void frmSearchReplace::on_radSearchWithSpecialChars_toggled(bool checked)
{
    if (checked) {
        ui->chkMatchWholeWord->setChecked(false);
        ui->chkMatchWholeWord->setEnabled(false);

        manualSizeAdjust();
    }
}

void frmSearchReplace::on_searchStringEdited(const QString& /*text*/)
{
    NqqSettings& s = NqqSettings::getInstance();

    if (s.Search.getSearchAsIType()) {
        if (ui->actionFind->isChecked()) {
            QPointer<frmSearchReplace> self = this;
            QPointer<Editor> editor = currentEditor();

            // Search from the start of the selection, which the editor page has to tell first.
            editor->selectionsP().then([self, editor](const QList<Selection>& selections) {
                if (!self || !editor)
                    return;
                if (selections.length() > 0) {
                    editor->setCursorPosition(std::min(selections[0].from, selections[0].to));
                }
                self->findFromUI(true);
            });
        }
    }
}

/**
 * @brief Helper function to modify a list of strings that serve as a history.
 *        The provided string will be prepended to the history, and the history
 *        will be given to the comboBox as the list of suggestions to display.
 *        This only serves as a helper to reduce code duplication.
 * @param history The current history list passed as a reference. This list will
 *        have the string from the second parameter prepended to it after the function
 *        finishes.
 * @param string The string to add to the history.
 * @param comboBox The QComboBox to receive the history as suggestions list.
 */
void addToHistory(QStringList& history, QString string, QComboBox* comboBox)
{
    if (string.isEmpty())
        return;

    history.prepend(string);
    history.removeDuplicates();
    history = history.mid(0, 10);
    comboBox->clear();
    comboBox->addItems(history);
}

// Returns a QStringList of all items in the combo box.
static QStringList getComboBoxContents(const QComboBox* cb)
{
    QStringList list;
    const int size = cb->count();
    for (int index = 0; index < size; index++) {
        list << cb->itemText(index);
    }
    return list;
}

void frmSearchReplace::addToSearchHistory(QString string)
{
    NqqSettings& s = NqqSettings::getInstance();

    auto history = s.Search.getSaveHistory() ? s.Search.getSearchHistory() : getComboBoxContents(ui->cmbSearch);

    addToHistory(history, string, ui->cmbSearch);

    if (s.Search.getSaveHistory()) {
        s.Search.setSearchHistory(history);
    }
}

void frmSearchReplace::addToReplaceHistory(QString string)
{
    NqqSettings& s = NqqSettings::getInstance();

    auto history = s.Search.getSaveHistory() ? s.Search.getReplaceHistory() : getComboBoxContents(ui->cmbReplace);

    addToHistory(history, string, ui->cmbReplace);

    if (s.Search.getSaveHistory()) {
        s.Search.setReplaceHistory(history);
    }
}
