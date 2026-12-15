#include "include/documentcontroller.h"

#include "include/EditorNS/bannerfilechanged.h"
#include "include/EditorNS/bannerfileremoved.h"
#include "include/EditorNS/defer.h"
#include "include/EditorNS/editor.h"
#include "include/Sessions/backupservice.h"
#include "include/Sessions/persistentcache.h"
#include "include/Sessions/sessions.h"
#include "include/commandlineopenruntime.h"
#include "include/docengine.h"
#include "include/editorconfig.h"
#include "include/editortabwidget.h"
#include "include/iconprovider.h"
#include "include/mainwindow.h"
#include "include/notepadqq.h"
#include "include/nqqfiledialog.h"
#include "include/nqqsettings.h"
#include "include/topeditorcontainer.h"
#include "ui_mainwindow.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QMimeData>
#include <QPointer>

#include <algorithm>

DocumentController::DocumentController(
    MainWindow& window, DocEngine& docEngine, TopEditorContainer& editorContainer, NqqSettings& settings)
    : QObject(&window)
    , m_window(window)
    , m_docEngine(docEngine)
    , m_editorContainer(editorContainer)
    , m_settings(settings)
{
    connect(&m_docEngine, &DocEngine::fileOnDiskChanged, this, &DocumentController::fileOnDiskChanged);
    connect(&m_docEngine, &DocEngine::documentSaved, this, &DocumentController::documentSaved);
    connect(&m_docEngine, &DocEngine::documentReloaded, this, &DocumentController::documentReloaded);
    connect(&m_docEngine, &DocEngine::documentLoaded, this, &DocumentController::documentLoaded);
}

QUrl DocumentController::stringToUrl(const QString& fileName, const QString& workingDirectory) const
{
    const QString baseDirectory = workingDirectory.isEmpty() ? m_window.m_workingDirectory : workingDirectory;
    const QUrl url(fileName);
    if (!url.isRelative())
        return url;

    const QFileInfo fileInfo(fileName);
    if (!fileInfo.isRelative())
        return QUrl::fromLocalFile(fileName);

    return QUrl::fromLocalFile(QDir::cleanPath(baseDirectory + QDir::separator() + fileName));
}

void DocumentController::openCommandLineProvidedUrls(const QString& workingDirectory, const QStringList& arguments)
{
    const int currentlyOpenTabs = m_editorContainer.currentTabWidget()->count();

    if (arguments.isEmpty()) {
        if (currentlyOpenTabs == 0)
            m_window.ui->actionNew->trigger();
        return;
    }

    const QSharedPointer<QCommandLineParser> parser = Notepadqq::getCommandLineArgumentsParser(arguments);
    const QStringList rawUrls = parser->positionalArguments();

    if (rawUrls.isEmpty() && currentlyOpenTabs == 0) {
        m_window.ui->actionNew->trigger();
        return;
    }

    QList<QUrl> files;
    for (const QString& rawUrl : rawUrls)
        files.append(stringToUrl(rawUrl, workingDirectory));

    const auto loading =
        m_docEngine.getDocumentLoader().setUrls(files).setTabWidget(m_editorContainer.currentTabWidget()).execute();

    if (!parser->isSet("line") && !parser->isSet("column"))
        return;

    int line = 0;
    if (parser->isSet("line")) {
        bool okay;
        line = parser->value("line").toInt(&okay);
        if (!okay)
            qWarning() << m_window.tr("Invalid value for '--line' argument: %1").arg(parser->value("line"));
    }

    int column = 0;
    if (parser->isSet("column")) {
        bool okay;
        column = parser->value("column").toInt(&okay);
        if (!okay)
            qWarning() << m_window.tr("Invalid value for '--column' argument: %1").arg(parser->value("column"));
    }

    CommandLineOpenRuntime::continueAfterLoading(loading, this, [this, rawUrls, line, column] {
        if (rawUrls.size() > 1) {
            qWarning() << m_window.tr(
                "The '--line' and '--column' arguments will be ignored since more than one file is opened.");
            return;
        }

        QPointer<EditorNS::Editor> editor = m_editorContainer.currentTabWidget()->currentEditor();
        EditorNS::deferToObject(this, [editor, line, column] {
            if (editor)
                editor->setCursorPosition(line - 1, column - 1);
        });
    });
}

void DocumentController::handleDragEnter(QDragEnterEvent* event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void DocumentController::handleDrop(QDropEvent* event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (urls.isEmpty())
        return;

    m_docEngine.getDocumentLoader().setUrls(urls).setTabWidget(m_editorContainer.currentTabWidget()).execute();
}

void DocumentController::openDroppedUrls(QList<QUrl> urls, EditorNS::Editor* sourceEditor)
{
    EditorTabWidget* tabWidget =
        sourceEditor ? m_editorContainer.tabWidgetFromEditor(sourceEditor) : m_editorContainer.currentTabWidget();
    if (urls.isEmpty())
        return;

    if (urls.size() == 1) {
        const QString path = urls.front().toLocalFile();
        const QFileInfo fileInfo(path);
        if (fileInfo.isDir()) {
            urls.clear();
            for (const QFileInfo& entry : QDir(path).entryInfoList(NqqFileDialog::entryFilters(QDir::Files)))
                urls.push_back(QUrl::fromLocalFile(entry.filePath()));
        }
    }

    m_docEngine.getDocumentLoader().setUrls(urls).setTabWidget(tabWidget).execute();
}

void DocumentController::openFiles()
{
    QUrl defaultUrl = m_window.currentEditor()->filePath();
    if (defaultUrl.isEmpty())
        defaultUrl = QUrl::fromLocalFile(m_settings.General.getLastSelectedDir());

    BackupServicePauser backupServicePauser;
    backupServicePauser.pause();

    const QList<QUrl> fileNames =
        NqqFileDialog::getOpenFileUrls(&m_window, m_window.tr("Open"), defaultUrl, m_window.tr("All files (*)"));
    if (fileNames.isEmpty())
        return;

    m_docEngine.getDocumentLoader().setUrls(fileNames).setTabWidget(m_editorContainer.currentTabWidget()).execute();
}

void DocumentController::openFolder()
{
    QUrl defaultUrl = m_window.currentEditor()->filePath();
    if (defaultUrl.isEmpty())
        defaultUrl = QUrl::fromLocalFile(m_settings.General.getLastSelectedDir());

    BackupServicePauser backupServicePauser;
    backupServicePauser.pause();

    const QString folder =
        NqqFileDialog::getExistingDirectory(&m_window, m_window.tr("Open Folder"), defaultUrl.toLocalFile());
    if (folder.isEmpty())
        return;

    QList<QUrl> fileNames;
    for (const QString& file : QDir(folder).entryList(QStringList(), NqqFileDialog::entryFilters(QDir::Files))) {
        if (!file.endsWith('~'))
            fileNames.append(stringToUrl(file, folder));
    }
    if (fileNames.isEmpty())
        return;

    m_docEngine.getDocumentLoader().setUrls(fileNames).setTabWidget(m_editorContainer.currentTabWidget()).execute();
}

QtPromise::QPromise<bool> DocumentController::saveTabsToCache()
{
    QPointer<DocumentController> self = this;
    return Sessions::saveSession(
        &m_docEngine, &m_editorContainer, PersistentCache::cacheSessionPath(), PersistentCache::cacheDirPath())
        .then([self](bool saved) {
            if (saved || !self)
                return QtPromise::QPromise<bool>::resolve(saved);

            QMessageBox msgBox;
            msgBox.setWindowTitle(QCoreApplication::applicationName());
            msgBox.setText(
                self->m_window.tr("Error while trying to save this session. Please ensure the following directory is "
                                  "accessible:\n\n") +
                PersistentCache::cacheDirPath() + "\n\n" +
                self->m_window.tr("By choosing \"ignore\" your session won't be saved."));
            msgBox.setStandardButtons(QMessageBox::Abort | QMessageBox::Retry | QMessageBox::Ignore);
            msgBox.setDefaultButton(QMessageBox::Retry);
            msgBox.setIcon(QMessageBox::Critical);

            const int result = msgBox.exec();
            // The dialog runs its own event loop, so the window may have been closed meanwhile.
            if (result == QMessageBox::Retry && self)
                return self->saveTabsToCache();
            return QtPromise::QPromise<bool>::resolve(result == QMessageBox::Ignore);
        });
}

QtPromise::QPromise<bool> DocumentController::finalizeAllTabs()
{
    return confirmClosing(openDocuments([](EditorTabWidget*, int, EditorNS::Editor*) { return true; }));
}

DocumentController::OpenDocuments DocumentController::openDocuments(
    const std::function<bool(EditorTabWidget*, int, EditorNS::Editor*)>& include) const
{
    auto documents = std::make_shared<QList<OpenDocument>>();
    m_editorContainer.forEachEditor(
        [&](const int, const int editorId, EditorTabWidget* tabWidget, EditorNS::Editor* editor) {
            if (include(tabWidget, editorId, editor))
                documents->append(OpenDocument{tabWidget, editor});
            return true;
        });
    return documents;
}

QtPromise::QPromise<bool> DocumentController::confirmClosing(OpenDocuments documents, qsizetype next)
{
    // Skip documents that were closed in the meantime.
    while (next < documents->size()) {
        const OpenDocument& document = documents->at(next);
        if (document.tabWidget && document.editor && document.tabWidget->indexOf(document.editor) != -1)
            break;
        ++next;
    }
    if (next >= documents->size())
        return QtPromise::QPromise<bool>::resolve(true);

    const OpenDocument& document = documents->at(next);
    QPointer<DocumentController> self = this;
    return closeTab(document.tabWidget, document.tabWidget->indexOf(document.editor), false, false)
        .then([self, documents, next](int result) {
            if (!self || result == MainWindow::tabCloseResult_Canceled)
                return QtPromise::QPromise<bool>::resolve(false);
            return self->confirmClosing(documents, next + 1);
        });
}

void DocumentController::closeWithoutAsking(const OpenDocuments& documents)
{
    for (qsizetype i = documents->size() - 1; i >= 0; --i) {
        const OpenDocument& document = documents->at(i);
        if (!document.tabWidget || !document.editor)
            continue;

        const int tab = document.tabWidget->indexOf(document.editor);
        if (tab != -1)
            closeTab(document.tabWidget, tab, true, true);
    }
}

QtPromise::QPromise<void> DocumentController::saveUnsaved(OpenDocuments documents, qsizetype next)
{
    while (next < documents->size() && (!documents->at(next).tabWidget || !documents->at(next).editor))
        ++next;
    if (next >= documents->size())
        return QtPromise::QPromise<void>::resolve();

    const OpenDocument document = documents->at(next);
    QPointer<DocumentController> self = this;
    // A page that does not answer counts as unsaved: saving it then reports the problem to the user.
    return document.editor->isCleanP()
        .fail([]() { return false; })
        .then([self, documents, next, document](bool isClean) {
            if (!self)
                return QtPromise::QPromise<void>::resolve();
            if (isClean || !document.tabWidget || !document.editor)
                return self->saveUnsaved(documents, next + 1);

            document.tabWidget->setCurrentWidget(document.editor);
            return self->save(document.tabWidget, document.tabWidget->indexOf(document.editor))
                .then([self, documents, next](int result) {
                    if (!self || result == DocEngine::saveFileResult_Canceled)
                        return QtPromise::QPromise<void>::resolve();
                    return self->saveUnsaved(documents, next + 1);
                });
        });
}

QtPromise::QPromise<bool> DocumentController::prepareToClose()
{
    if (MainWindow::m_instances.size() == 1 && m_settings.General.getRememberTabsOnExit())
        return saveTabsToCache();
    return finalizeAllTabs();
}

int DocumentController::askIfWantToSave(EditorTabWidget* tabWidget, int tab, int reason)
{
    QMessageBox msgBox(&m_window);
    const QString name = tabWidget->tabText(tab).toHtmlEscaped();
    msgBox.setWindowTitle(QCoreApplication::applicationName());
    msgBox.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);

    switch (reason) {
    case MainWindow::askToSaveChangesReason_generic:
        msgBox.setText("<h3>" + m_window.tr("Do you want to save changes to «%1»?").arg(name) + "</h3>");
        if (QAbstractButton* discardButton = msgBox.button(QMessageBox::Discard))
            discardButton->setText(m_window.tr("Don't Save"));
        break;
    case MainWindow::askToSaveChangesReason_tabClosing:
        msgBox.setText("<h3>" + m_window.tr("Do you want to save changes to «%1» before closing?").arg(name) + "</h3>");
        break;
    }

    msgBox.setInformativeText(m_window.tr("If you don't save the changes you made, you'll lose them forever."));
    msgBox.setDefaultButton(QMessageBox::Save);
    msgBox.setEscapeButton(QMessageBox::Cancel);
    msgBox.setIconPixmap(IconProvider::fromTheme("document-save")
            .pixmap(64, 64)
            .scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    msgBox.exec();
    return msgBox.standardButton(msgBox.clickedButton());
}

QtPromise::QPromise<void> DocumentController::cloneToOtherView(EditorTabWidget* tabWidget, int tab)
{
    EditorNS::Editor* original = tabWidget->editor(tab);
    if (refuseLargeFileViewer(original))
        return QtPromise::QPromise<void>::resolve();
    if (EditorNS::Editor* existing = original->linkedEditor()) {
        if (EditorTabWidget* otherView = m_editorContainer.tabWidgetFromEditor(existing)) {
            otherView->setCurrentWidget(existing);
            existing->setFocus();
        }
        return QtPromise::QPromise<void>::resolve();
    }

    EditorTabWidget* otherView = m_editorContainer.inactiveTabWidget(true);
    const int cloneTab = otherView->addEditorTab(true, tabWidget->tabText(tab));
    EditorNS::Editor* clone = otherView->editor(cloneTab);
    return clone->cloneFrom(original);
}

void DocumentController::openLargeFileForEditing(EditorNS::Editor* editor)
{
    EditorTabWidget* tabWidget = m_editorContainer.tabWidgetFromEditor(editor);
    if (tabWidget == nullptr || !editor->isLargeFileViewer())
        return;

    const QMessageBox::StandardButton answer = QMessageBox::question(&m_window,
        QCoreApplication::applicationName(),
        m_window.tr("Opening this file for editing loads all of it into memory, which can take a while and need "
                    "several times its size. Continue?"));
    if (answer != QMessageBox::Yes)
        return;

    editor->setLargeFileViewerAllowed(false);
    m_docEngine.getDocumentLoader()
        .setUrl(editor->filePath())
        .setTabWidget(tabWidget)
        .setTextCodec(editor->codec())
        .setBOM(editor->bom())
        .execute();
}

bool DocumentController::refuseLargeFileViewer(EditorNS::Editor* editor)
{
    if (!editor->isLargeFileViewer())
        return false;
    QMessageBox::information(&m_window,
        QCoreApplication::applicationName(),
        m_window.tr("This file is shown read-only because it is large. Use \"Open for Editing\" above it to change "
                    "it."));
    return true;
}

QtPromise::QPromise<int> DocumentController::closeTab(EditorTabWidget* tabWidget, int tab, bool remove, bool force)
{
    QPointer<DocumentController> self = this;
    QPointer<EditorTabWidget> guardedTabWidget = tabWidget;
    QPointer<EditorNS::Editor> editor = tabWidget->editor(tab);
    const bool closesLastTab = m_editorContainer.count() == 1 && tabWidget->count() == 1;

    // The other view of a cloned document still holds the text, so closing one of the two asks nothing.
    force = force || editor->linkedEditor() != nullptr;

    // Only the text of an untitled document matters: if it is empty, the tab closes without asking.
    const bool needsText = editor->filePath().isEmpty() && (closesLastTab || !force);
    auto isEmptyUntitled = needsText ? editor->valueP().then([](const QString& text) { return text.isEmpty(); })
                                     : QtPromise::QPromise<bool>::resolve(false);

    return isEmptyUntitled.fail([]() { return false; })
        .then([self, guardedTabWidget, editor, remove, force](bool emptyUntitled) {
            if (!self || !guardedTabWidget || !editor)
                return QtPromise::QPromise<int>::resolve(MainWindow::tabCloseResult_AlreadySaved);

            const bool isLastTab = self->m_editorContainer.count() == 1 && guardedTabWidget->count() == 1;
            if (isLastTab && emptyUntitled) {
                if (self->m_settings.General.getExitOnLastTabClose())
                    self->m_window.close();
                return QtPromise::QPromise<int>::resolve(
                    self->finishClosingTab(guardedTabWidget, MainWindow::tabCloseResult_AlreadySaved));
            }

            if (force || emptyUntitled) {
                if (remove)
                    self->removeTab(guardedTabWidget, editor);
                return QtPromise::QPromise<int>::resolve(
                    self->finishClosingTab(guardedTabWidget, MainWindow::tabCloseResult_AlreadySaved));
            }

            return self->askToClose(guardedTabWidget, editor, remove);
        });
}

QtPromise::QPromise<int> DocumentController::askToClose(
    QPointer<EditorTabWidget> tabWidget, QPointer<EditorNS::Editor> editor, bool remove)
{
    QPointer<DocumentController> self = this;
    // Sets the focus back into the tabs after the user was asked.
    const auto finishAsked = [](DocumentController* controller, EditorTabWidget* asked, int result) {
        if (asked->count() > 0)
            asked->currentEditor()->setFocus();
        return controller->finishClosingTab(asked, result);
    };

    // A page that does not answer counts as unsaved, so the user is asked rather than losing changes.
    return editor->isCleanP()
        .fail([]() { return false; })
        .then([self, tabWidget, editor, remove, finishAsked](bool isClean) {
            if (!self || !tabWidget || !editor)
                return QtPromise::QPromise<int>::resolve(MainWindow::tabCloseResult_AlreadySaved);

            if (isClean) {
                if (remove)
                    self->removeTab(tabWidget, editor);
                return QtPromise::QPromise<int>::resolve(
                    self->finishClosingTab(tabWidget, MainWindow::tabCloseResult_AlreadySaved));
            }

            tabWidget->setCurrentWidget(editor);
            const int answer = self->askIfWantToSave(
                tabWidget, tabWidget->indexOf(editor), MainWindow::askToSaveChangesReason_tabClosing);
            // The dialog runs its own event loop, so the tab may have been closed meanwhile.
            if (!self || !tabWidget || !editor)
                return QtPromise::QPromise<int>::resolve(MainWindow::tabCloseResult_Canceled);

            if (answer == QMessageBox::Discard) {
                if (remove)
                    self->removeTab(tabWidget, editor);
                return QtPromise::QPromise<int>::resolve(
                    finishAsked(self, tabWidget, MainWindow::tabCloseResult_NotSaved));
            }
            if (answer != QMessageBox::Save)
                return QtPromise::QPromise<int>::resolve(
                    finishAsked(self, tabWidget, MainWindow::tabCloseResult_Canceled));

            return self->save(tabWidget, tabWidget->indexOf(editor))
                .then([self, tabWidget, editor, remove, finishAsked](int saveResult) {
                    if (!self || !tabWidget)
                        return int(MainWindow::tabCloseResult_Canceled);
                    if (saveResult != DocEngine::saveFileResult_Saved)
                        return finishAsked(self, tabWidget, MainWindow::tabCloseResult_Canceled);

                    if (remove && editor)
                        self->removeTab(tabWidget, editor);
                    return finishAsked(self, tabWidget, MainWindow::tabCloseResult_Saved);
                });
        });
}

void DocumentController::removeTab(EditorTabWidget* tabWidget, EditorNS::Editor* editor)
{
    // How many closed tabs "Reopen Closed Tab" can bring back.
    constexpr int kClosedTabsToRemember = 20;

    const int tab = tabWidget->indexOf(editor);
    if (tab == -1)
        return;

    if (!editor->filePath().isEmpty()) {
        m_closedFiles.removeAll(editor->filePath());
        m_closedFiles.append(editor->filePath());
        if (m_closedFiles.size() > kClosedTabsToRemember)
            m_closedFiles.removeFirst();
    }
    m_docEngine.closeDocument(tabWidget, tab);
}

void DocumentController::reopenClosedTab()
{
    while (!m_closedFiles.isEmpty()) {
        const QUrl url = m_closedFiles.takeLast();
        if (url.isLocalFile() && !QFileInfo::exists(url.toLocalFile()))
            continue;

        m_docEngine.getDocumentLoader().setUrl(url).setTabWidget(m_editorContainer.currentTabWidget()).execute();
        return;
    }
}

int DocumentController::finishClosingTab(EditorTabWidget* tabWidget, int result)
{
    if (tabWidget->count() > 0)
        return result;

    if (m_editorContainer.count() > 1) {
        delete tabWidget;
        m_editorContainer.tabWidget(0)->currentEditor()->setFocus();
    } else if (m_settings.General.getExitOnLastTabClose()) {
        m_window.close();
    } else {
        m_window.ui->actionNew->trigger();
    }
    return result;
}

QtPromise::QPromise<int> DocumentController::closeTab(EditorTabWidget* tabWidget, int tab)
{ return closeTab(tabWidget, tab, true, false); }

QtPromise::QPromise<int> DocumentController::save(EditorTabWidget* tabWidget, int tab)
{
    EditorNS::Editor* editor = tabWidget->editor(tab);
    if (refuseLargeFileViewer(editor))
        return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);
    if (editor->filePath().isEmpty())
        return saveAs(tabWidget, tab, false);

    bool fileOverwrite = false;
    if (editor->filePath().isLocalFile())
        fileOverwrite = QFile(editor->filePath().toLocalFile()).exists();

    if (editor->fileOnDiskChanged() && fileOverwrite) {
        QMessageBox msgBox(&m_window);
        msgBox.setWindowTitle(QCoreApplication::applicationName());
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setText(
            "<h3>" + m_window.tr("The file on disk has changed since the last read.\nDo you want to save it anyway?") +
            "</h3>");
        msgBox.setInformativeText(m_window.tr("Saving the file might cause loss of external data."));
        msgBox.setStandardButtons(QMessageBox::Save | QMessageBox::Cancel);
        msgBox.setDefaultButton(QMessageBox::Cancel);
        if (msgBox.exec() == QMessageBox::Cancel)
            return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);
    }

    return m_docEngine.saveDocument(tabWidget, tab, editor->filePath());
}

QUrl DocumentController::saveDialogDefaultFileName(EditorTabWidget* tabWidget, int tab) const
{
    const QUrl documentFileName = tabWidget->editor(tab)->filePath();
    if (!documentFileName.isEmpty())
        return documentFileName;

    const auto& extensions = tabWidget->editor(tab)->getLanguage()->fileExtensions;
    const QString extension = extensions.isEmpty() ? QString() : "." + extensions.first();
    return QUrl::fromLocalFile(m_settings.General.getLastSelectedDir() + "/" + tabWidget->tabText(tab) + extension);
}

QtPromise::QPromise<int> DocumentController::saveAs(EditorTabWidget* tabWidget, int tab, bool copy)
{
    if (refuseLargeFileViewer(tabWidget->editor(tab)))
        return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);

    BackupServicePauser backupServicePauser;
    backupServicePauser.pause();

    const QString filename = NqqFileDialog::getSaveFileName(&m_window,
        m_window.tr("Save as"),
        saveDialogDefaultFileName(tabWidget, tab).toLocalFile(),
        m_window.tr("Any file (*)"));
    if (filename.isEmpty())
        return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);

    m_settings.General.setLastSelectedDir(QFileInfo(filename).absolutePath());
    return m_docEngine.saveDocument(tabWidget, tab, QUrl::fromLocalFile(filename), copy);
}

void DocumentController::closeAll()
{
    const OpenDocuments documents = openDocuments([](EditorTabWidget*, int, EditorNS::Editor*) { return true; });
    QPointer<DocumentController> self = this;
    confirmClosing(documents).then([self, documents](bool confirmed) {
        if (self && confirmed)
            self->closeWithoutAsking(documents);
    });
}

void DocumentController::closeAllExceptCurrent()
{
    EditorNS::Editor* keepOpen = m_window.currentEditor();
    const OpenDocuments documents =
        openDocuments([keepOpen](EditorTabWidget*, int, EditorNS::Editor* editor) { return editor != keepOpen; });
    QPointer<DocumentController> self = this;
    confirmClosing(documents).then([self, documents](bool confirmed) {
        if (self && confirmed)
            self->closeWithoutAsking(documents);
    });
}

void DocumentController::closeLeft()
{
    EditorTabWidget* current = m_editorContainer.currentTabWidget();
    const int currentEditorId = current->currentIndex();
    const OpenDocuments inTabOrder =
        openDocuments([current, currentEditorId](EditorTabWidget* tabWidget, int id, EditorNS::Editor*) {
            return tabWidget == current && id < currentEditorId;
        });
    // Ask from the current tab outwards, as before.
    auto documents = std::make_shared<QList<OpenDocument>>(*inTabOrder);
    std::reverse(documents->begin(), documents->end());

    QPointer<DocumentController> self = this;
    confirmClosing(documents).then([self, documents](bool confirmed) {
        if (self && confirmed)
            self->closeWithoutAsking(documents);
    });
}

void DocumentController::closeRight()
{
    EditorTabWidget* current = m_editorContainer.currentTabWidget();
    const int currentEditorId = current->currentIndex();
    const OpenDocuments documents =
        openDocuments([current, currentEditorId](EditorTabWidget* tabWidget, int id, EditorNS::Editor*) {
            return tabWidget == current && id > currentEditorId;
        });
    QPointer<DocumentController> self = this;
    confirmClosing(documents).then([self, documents](bool confirmed) {
        if (self && confirmed)
            self->closeWithoutAsking(documents);
    });
}

void DocumentController::saveAll()
{
    saveUnsaved(openDocuments([](EditorTabWidget*, int, EditorNS::Editor*) { return true; }));
}

void DocumentController::fileOnDiskChanged(EditorTabWidget* tabWidget, int tab, bool removed)
{
    EditorNS::Editor* editor = tabWidget->editor(tab);
    if (removed) {
        auto* banner = new BannerFileRemoved(&m_window);
        banner->setObjectName("fileremoved");
        editor->insertBanner(banner);
        connect(banner, &BannerFileRemoved::ignore, this, [editor, banner] {
            editor->removeBanner(banner);
            editor->setFocus();
        });
        connect(banner, &BannerFileRemoved::save, this, [this, tabWidget, tab] { save(tabWidget, tab); });
        return;
    }

    auto* banner = new BannerFileChanged(&m_window);
    banner->setObjectName("filechanged");
    editor->insertBanner(banner);
    connect(banner, &BannerFileChanged::ignore, this, [editor, banner] {
        editor->removeBanner(banner);
        editor->setFocus();
    });
    connect(banner, &BannerFileChanged::reload, this, [this, editor, tabWidget, banner] {
        editor->removeBanner(banner);
        editor->setFocus();
        m_docEngine.getDocumentLoader()
            .setUrl(editor->filePath())
            .setTabWidget(tabWidget)
            .setReloadAction(DocEngine::ReloadActionDo)
            .execute();
    });
}

void DocumentController::restoreDocumentAfterCrash(EditorNS::Editor* editor)
{
    EditorTabWidget* tabWidget = m_editorContainer.tabWidgetFromEditor(editor);
    const QUrl url = editor->filePath();
    if (tabWidget == nullptr || url.isEmpty() || !QFileInfo::exists(url.toLocalFile()))
        return;

    m_docEngine.getDocumentLoader()
        .setUrl(url)
        .setTabWidget(tabWidget)
        .setReloadAction(DocEngine::ReloadActionDo)
        .execute();
}

void DocumentController::documentSaved(EditorTabWidget* tabWidget, int tab)
{
    EditorNS::Editor* editor = tabWidget->editor(tab);
    editor->removeBanner("filechanged");
    editor->removeBanner("fileremoved");
    if (editor == m_window.currentEditor())
        m_window.ui->actionRename->setEnabled(true);
    addRecentDocument(editor->filePath());
}

void DocumentController::documentReloaded(EditorTabWidget* tabWidget, int tab)
{
    EditorNS::Editor* editor = tabWidget->editor(tab);
    editor->removeBanner("filechanged");
    editor->removeBanner("fileremoved");
    if (editor == m_window.currentEditor()) {
        m_window.refreshEditorUiInfo(editor);
        editor->requestDocumentInfo();
    }
}

void DocumentController::documentLoaded(
    EditorTabWidget* tabWidget, int tab, bool wasAlreadyOpened, bool updateRecentDocs)
{
    EditorNS::Editor* editor = tabWidget->editor(tab);
    if (updateRecentDocs)
        addRecentDocument(editor->filePath());

    // The project's .editorconfig decides the indentation; there is nothing to warn about then.
    const bool indentationFromEditorConfig = applyEditorConfig(editor);
    if (wasAlreadyOpened || indentationFromEditorConfig || !m_settings.General.getWarnForDifferentIndentation())
        return;

    // Detecting the indentation needs the page; a tab of a session that is not shown yet is checked once it is.
    if (editor->isPageDeferred()) {
        QPointer<EditorNS::Editor> guarded = editor;
        connect(
            editor,
            &EditorNS::Editor::editorReady,
            this,
            [this, guarded] {
                if (guarded)
                    m_window.checkIndentationMode(guarded);
            },
            Qt::SingleShotConnection);
        return;
    }
    m_window.checkIndentationMode(editor);
}

bool DocumentController::applyEditorConfig(EditorNS::Editor* editor)
{
    if (!editor->filePath().isLocalFile())
        return false;

    const EditorConfigProperties properties = EditorConfig::propertiesForFile(editor->filePath().toLocalFile());
    if (editor->maxLineLength() != properties.maxLineLength.value_or(0)) {
        editor->setMaxLineLength(properties.maxLineLength.value_or(0));
        m_window.applyColumnRulerSettings();
    }
    if (!properties.setsIndentation())
        return false;

    // A property the .editorconfig leaves open keeps what the editor has from the language settings.
    QPointer<EditorNS::Editor> guarded = editor;
    editor->indentationModeP().then([guarded, properties](const EditorNS::IndentationMode& current) {
        if (guarded)
            guarded->setCustomIndentationMode(
                properties.indentWithTabs.value_or(current.useTabs), properties.indentSize.value_or(current.size));
    });
    return true;
}

void DocumentController::addRecentDocument(const QUrl& url)
{
    constexpr int maxRecentEntries = 10;
    QList<QVariant> recentDocs = m_settings.General.getRecentDocuments();
    recentDocs.insert(0, QVariant(url));
    for (qsizetype i = recentDocs.count() - 1; i >= 1; --i) {
        if (url == recentDocs[i].toUrl())
            recentDocs.removeAt(i);
    }
    while (recentDocs.count() > maxRecentEntries)
        recentDocs.removeLast();
    m_settings.General.setRecentDocuments(recentDocs);
    m_window.updateRecentDocsInMenu();
}

void DocumentController::reloadCurrentDocument()
{
    EditorTabWidget* tabWidget = m_editorContainer.currentTabWidget();
    EditorNS::Editor* editor = tabWidget->currentEditor();
    if (editor->filePath().isEmpty())
        return;

    m_docEngine.getDocumentLoader()
        .setUrl(editor->filePath())
        .setTabWidget(tabWidget)
        .setTextCodec(editor->codec())
        .setBOM(editor->bom())
        .execute();
}

void DocumentController::renameCurrentDocument()
{
    EditorTabWidget* tabWidget = m_editorContainer.currentTabWidget();
    QPointer<EditorNS::Editor> editor = tabWidget->currentEditor();
    const QUrl oldFilename = editor->filePath();
    QPointer<DocumentController> self = this;

    saveAs(tabWidget, tabWidget->currentIndex(), false).then([self, editor, oldFilename](int result) {
        if (!self || !editor || result != DocEngine::saveFileResult_Saved || oldFilename.isEmpty() ||
            QFileInfo(oldFilename.toLocalFile()) == QFileInfo(editor->filePath().toLocalFile())) {
            return;
        }

        const QString filename = oldFilename.toLocalFile();
        if (QFile::exists(filename) && !QFile::remove(filename)) {
            QMessageBox::warning(&self->m_window,
                QApplication::applicationName(),
                QString("Error: unable to remove file %1").arg(filename));
        }
    });
}

void DocumentController::clearRecentFiles()
{
    m_settings.General.resetRecentDocuments();
    m_window.updateRecentDocsInMenu();
}

void DocumentController::openAllRecentFiles()
{
    QList<QVariant> allRecentUrlVariants = m_settings.General.getRecentDocuments();
    QList<QUrl> urlsToOpen;
    QList<QUrl> urlsOfMissingFiles;
    for (const QVariant& document : allRecentUrlVariants) {
        const QUrl url = document.toUrl();
        if (QFileInfo::exists(url.toLocalFile()))
            urlsToOpen.push_back(url);
        else
            urlsOfMissingFiles.push_back(url);
    }

    if (!urlsOfMissingFiles.isEmpty()) {
        QString message = m_window.tr("The following files do not exist anymore. Do you want to open them anyway?\n");
        for (const QUrl& url : urlsOfMissingFiles)
            message += '\n' + url.toLocalFile();

        QMessageBox msgBox;
        msgBox.setIcon(QMessageBox::Question);
        msgBox.setText(message);
        msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        if (msgBox.exec() == QMessageBox::Yes) {
            urlsToOpen.clear();
            for (const QVariant& url : allRecentUrlVariants)
                urlsToOpen.push_back(url.toUrl());
        } else {
            for (const QUrl& url : urlsOfMissingFiles)
                allRecentUrlVariants.removeOne(QVariant::fromValue(url));
            m_settings.General.setRecentDocuments(allRecentUrlVariants);
            m_window.updateRecentDocsInMenu();
        }
    }

    m_docEngine.getDocumentLoader().setUrls(urlsToOpen).setTabWidget(m_editorContainer.currentTabWidget()).execute();
}

void DocumentController::openRecentFileEntry(const QUrl& url)
{
    const QString filePath = url.toLocalFile();
    if (!QFileInfo::exists(filePath)) {
        QMessageBox msgBox;
        msgBox.setIcon(QMessageBox::Question);
        msgBox.setText(m_window.tr("The file \"%1\" does not exist. Do you want to re-create it?").arg(filePath));
        msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        if (msgBox.exec() == QMessageBox::No) {
            QList<QVariant> recentDocs = m_settings.General.getRecentDocuments();
            recentDocs.removeOne(QVariant::fromValue(url));
            m_settings.General.setRecentDocuments(recentDocs);
            m_window.updateRecentDocsInMenu();
            return;
        }
    }

    m_docEngine.getDocumentLoader().setUrl(url).setTabWidget(m_editorContainer.currentTabWidget()).execute();
}

void DocumentController::loadSession()
{
    BackupServicePauser backupServicePauser;
    backupServicePauser.pause();

    const QString recentFolder = QUrl::fromLocalFile(m_settings.General.getLastSelectedSessionDir()).toLocalFile();
    const QString filePath = NqqFileDialog::getOpenFileName(
        &m_window, m_window.tr("Open Session..."), recentFolder, m_window.tr("Session file (*.xml);;Any file (*)"));
    if (filePath.isEmpty())
        return;

    m_settings.General.setLastSelectedSessionDir(QFileInfo(filePath).dir().absolutePath());
    Sessions::loadSession(&m_docEngine, &m_editorContainer, filePath);
}

void DocumentController::saveSession()
{
    BackupServicePauser backupServicePauser;
    backupServicePauser.pause();

    const QString recentFolder = QUrl::fromLocalFile(m_settings.General.getLastSelectedSessionDir()).toLocalFile();
    QFileDialog dialog(
        &m_window, m_window.tr("Save Session as..."), recentFolder, m_window.tr("Session file (*.xml);;Any file (*)"));
    dialog.setFileMode(QFileDialog::AnyFile);
    dialog.setDefaultSuffix("xml");
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    NqqFileDialog::applySettings(dialog);
    if (!dialog.exec() || dialog.selectedFiles().isEmpty())
        return;

    const QString filePath = dialog.selectedFiles().first();
    if (filePath.isEmpty())
        return;

    m_settings.General.setLastSelectedSessionDir(QFileInfo(filePath).dir().absolutePath());
    QPointer<DocumentController> self = this;
    Sessions::saveSession(&m_docEngine, &m_editorContainer, filePath).then([self](bool saved) {
        if (saved || !self)
            return;

        QMessageBox msgBox;
        msgBox.setWindowTitle(QCoreApplication::applicationName());
        msgBox.setText(self->m_window.tr("Error while trying to save this session. Please try a different file name."));
        msgBox.setStandardButtons(QMessageBox::Ok);
        msgBox.setIcon(QMessageBox::Critical);
        msgBox.exec();
    });
}
