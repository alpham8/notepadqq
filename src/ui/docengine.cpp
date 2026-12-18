#include "include/docengine.h"

#include "include/editorconfig.h"
#include "include/globals.h"
#include "include/iconprovider.h"
#include "include/largefileview.h"
#include "include/mainwindow.h"
#include "include/mixedutf8.h"
#include "include/notepadqq.h"
#include "include/nqqsettings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QTextCodec>

#include <algorithm>
#include <limits>

#include <uchardet.h>

namespace {

// Decodes every byte and is a superset of the printable ISO-8859-1 range, so Western European text stays readable.
const char* const kLegacyFallbackCodec = "windows-1252";

// uchardet gets slow on large input, while this much text is plenty for a reliable guess.
constexpr qsizetype kDetectionWindowSize = 65536;

/**
 * Codec for content that is not valid UTF-8, as guessed by uchardet.
 *
 * uchardet answers "ASCII" when the bytes that rule out UTF-8 are rare, and nothing at all when it is unsure.
 * Decoding with either would turn those bytes into replacement characters, so both fall back to
 * kLegacyFallbackCodec, as does a charset Qt has no codec for.
 *
 * @param contents Complete content without BOM. uchardet sees kDetectionWindowSize bytes of it (or all of it,
 *                 if shorter) that include the first non-ASCII byte: the window starts there, because a long
 *                 leading ASCII-only part tells nothing about the encoding, but moves back as far as needed
 *                 to stay full, because a few non-ASCII bytes alone are too little for a reliable guess.
 * @return Codec to decode the content with, never nullptr.
 */
QTextCodec* detectLegacyCodec(const QByteArray& contents)
{
    const auto isNonAscii = [](char byte) { return static_cast<unsigned char>(byte) >= 0x80; };
    const qsizetype firstNonAscii = std::find_if(contents.cbegin(), contents.cend(), isNonAscii) - contents.cbegin();
    const qsizetype windowStart =
        std::max<qsizetype>(0, std::min(firstNonAscii, contents.size() - kDetectionWindowSize));
    const qsizetype windowSize = std::min(kDetectionWindowSize, contents.size() - windowStart);

    QByteArray charset;
    uchardet_t encodingDetector = uchardet_new();
    if (uchardet_handle_data(encodingDetector, contents.constData() + windowStart, windowSize) == 0) {
        uchardet_data_end(encodingDetector);
        charset = uchardet_get_charset(encodingDetector);
    }
    uchardet_delete(encodingDetector);

    QTextCodec* codec = charset.isEmpty() ? nullptr : QTextCodec::codecForName(charset);
    const QByteArray upperCharset = charset.toUpper();
    if (codec == nullptr || upperCharset == "ASCII" || upperCharset == "US-ASCII") {
        return QTextCodec::codecForName(kLegacyFallbackCodec);
    }

    return codec;
}

constexpr qsizetype kUtf16CodeUnitsPerZeroByte = 100;

QTextCodec* detectUtf16WithoutBom(const QByteArray& contents)
{
    if (contents.size() < 2 || contents.size() % 2 != 0) {
        return nullptr;
    }

    const bool isLittleEndian = contents[0] != '\0' && contents[1] == '\0';
    const bool isBigEndian = contents[0] == '\0' && contents[1] != '\0';
    if (!isLittleEndian && !isBigEndian) {
        return nullptr;
    }

    qsizetype zeroHighBytes = 0;
    for (qsizetype i = isLittleEndian ? 1 : 0; i < contents.size(); i += 2) {
        zeroHighBytes += contents[i] == '\0' ? 1 : 0;
    }
    if (zeroHighBytes * kUtf16CodeUnitsPerZeroByte < contents.size() / 2) {
        return nullptr;
    }

    QTextCodec* codec = QTextCodec::codecForName(isLittleEndian ? "UTF-16LE" : "UTF-16BE");
    const QString text = codec->toUnicode(contents);
    if (!QStringView(text).isValidUtf16() || text.contains(QChar::Null)) {
        return nullptr;
    }

    return codec;
}

} // namespace

DocEngine::DocEngine(TopEditorContainer* topEditorContainer, QObject* parent)
    : QObject(parent)
    , m_topEditorContainer(topEditorContainer)
    , m_fsWatcher(new QFileSystemWatcher(this))
{ connect(m_fsWatcher, &QFileSystemWatcher::fileChanged, this, &DocEngine::documentChanged); }

DocEngine::~DocEngine()
{ delete m_fsWatcher; }

int DocEngine::addNewDocument(QString name, bool setFocus, EditorTabWidget* tabWidget)
{
    int tab = tabWidget->addEditorTab(setFocus, name);
    tabWidget->editor(tab)->setLanguage("plaintext");
    return tab;
}

QString DocEngine::getNewDocumentName() const
{
    QSet<QString> usedNames;
    if (m_topEditorContainer != nullptr) {
        m_topEditorContainer->forEachEditor([&usedNames](int, int tab, EditorTabWidget* tabWidget, Editor*) {
            usedNames.insert(tabWidget->tabText(tab));
            return true;
        });
    }

    for (int number = 1;; ++number) {
        const QString name = tr("new %1").arg(number);
        if (!usedNames.contains(name))
            return name;
    }
}

DocEngine::DecodedText DocEngine::readToString(QFile* file)
{ return readToString(file, nullptr, false); }

DocEngine::DecodedText DocEngine::readToString(QFile* file, QTextCodec* codec, bool bom)
{
    DecodedText decoded;

    if (!file->open(QFile::ReadOnly)) {
        decoded.error = true;
        return decoded;
    }

    if (codec == nullptr) {
        decoded = decodeText(file->readAll());
    } else {
        decoded = decodeText(file->readAll(), codec, bom);
    }

    file->close();

    return decoded;
}

namespace {

/** How a file opens in the large file viewer; useViewer is false if it opens in the editor. */
struct ViewerChoice {
    bool useViewer = false;
    QTextCodec* codec = nullptr;
    bool bom = false;
    qint64 skipBytes = 0; ///< Length of the byte order mark.
};

/** How much of a file is read to pick its encoding for the large file viewer. */
constexpr qint64 kViewerSampleSize = 1024 * 1024;
constexpr qint64 kMebibyte = 1024 * 1024;
constexpr qint64 kUtf8BomSize = 3;

/** The size from which files open in the large file viewer; 0 if they never do. */
qint64 largeFileViewerSize()
{ return std::max<qint64>(0, NqqSettings::getInstance().General.getLargeFileViewerSize()) * kMebibyte; }

/**
 * @brief Whether a file opens in the large file viewer, and with which encoding: a file of at least the viewer size,
 *        unless the user asked to edit it, in an encoding where \n is one byte (not UTF-16 or UTF-32).
 * @param fileName The file.
 * @param editor The editor it opens in.
 * @param codec Encoding asked for; null to detect it from the first megabyte, as for the editor.
 * @param bom With an asked-for encoding: whether the file starts with a byte order mark.
 */
ViewerChoice largeFileViewerChoice(const QString& fileName, const Editor* editor, QTextCodec* codec, bool bom)
{
    const qint64 limit = largeFileViewerSize();
    QFile file(fileName);
    if (limit == 0 || !editor->isLargeFileViewerAllowed() || file.size() < limit || !file.open(QIODevice::ReadOnly))
        return {};

    QByteArray sample = file.read(kViewerSampleSize);
    const QTextCodec* bomCodec = QTextCodec::codecForUtfText(sample, nullptr);
    const QTextCodec* utf8 = QTextCodec::codecForName("UTF-8");
    if (bomCodec != nullptr && bomCodec != utf8)
        return {};

    ViewerChoice choice{true, codec, bomCodec == utf8 || (codec == utf8 && bom), 0};
    if (choice.codec == nullptr) {
        // A sample cut inside a character would not count as valid UTF-8.
        const qsizetype lastBreak = sample.lastIndexOf('\n');
        if (lastBreak >= 0)
            sample.truncate(lastBreak + 1);
        choice.codec = DocEngine::decodeText(sample).codec;
    }
    const int mib = choice.codec->mibEnum();
    constexpr int kFirstUtf32Mib = 1017;
    constexpr int kLastUtf32Mib = 1019;
    if (DocEngine::isUtf16Codec(choice.codec) || (mib >= kFirstUtf32Mib && mib <= kLastUtf32Mib))
        return {};
    choice.skipBytes = choice.bom && choice.codec == utf8 ? kUtf8BomSize : 0;
    return choice;
}

} // namespace

QtPromise::QPromise<void> DocEngine::read(QFile* file, Editor* editor)
{ return read(file, editor, nullptr, false); }

QtPromise::QPromise<void> DocEngine::read(QFile* file, Editor* editor, QTextCodec* codec, bool bom)
{
    QPointer<Editor> guardedEditor = editor;
    if (!guardedEditor)
        return QtPromise::QPromise<void>::reject(0);

    const ViewerChoice viewer = largeFileViewerChoice(file->fileName(), editor, codec, bom);
    if (viewer.useViewer) {
        if (!editor->openLargeFileViewer(file->fileName(), viewer.codec, viewer.skipBytes))
            return QtPromise::QPromise<void>::reject(0);
        editor->setCodec(viewer.codec);
        editor->setBom(viewer.bom);
        editor->setEndOfLineSequence(editor->largeFileView()->document().lineEnding());
        // A tab reloaded into the viewer must not keep its old text in the page.
        return editor->setValue(QString())
            .then([guardedEditor]() {
                return guardedEditor ? guardedEditor->asyncSendMessageWithResultP("C_CMD_CLEAR_HISTORY")
                                     : QtPromise::QPromise<QVariant>::reject(0);
            })
            .then([guardedEditor]() {
                return guardedEditor ? guardedEditor->markClean() : QtPromise::QPromise<void>::reject(0);
            })
            .then([]() {});
    }
    editor->closeLargeFileViewer();

    DecodedText decoded = readToString(file, codec, bom);

    if (decoded.error)
        return QtPromise::QPromise<void>::reject(0);

    guardedEditor->setCodec(decoded.codec);
    guardedEditor->setBom(decoded.bom);
    guardedEditor->showMixedEncodingBanner(decoded.strayEncoding);

    if (decoded.text.indexOf("\r\n") != -1)
        guardedEditor->setEndOfLineSequence("\r\n");
    else if (decoded.text.indexOf("\n") != -1)
        guardedEditor->setEndOfLineSequence("\n");
    else if (decoded.text.indexOf("\r") != -1)
        guardedEditor->setEndOfLineSequence("\r");

    return guardedEditor->setValue(decoded.text)
        .then([guardedEditor]() {
            return guardedEditor ? guardedEditor->asyncSendMessageWithResultP("C_CMD_CLEAR_HISTORY")
                                 : QtPromise::QPromise<QVariant>::reject(0);
        })
        .then([guardedEditor]() {
            return guardedEditor ? guardedEditor->markClean() : QtPromise::QPromise<void>::reject(0);
        })
        .then([]() {});
}

int showFileSizeDialog(const QString docName, long long fileSize, bool multipleFiles)
{
    QMessageBox msgBox;

    msgBox.setWindowTitle(QCoreApplication::applicationName());
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::Cancel);
    auto buttons = QMessageBox::Yes | QMessageBox::No;
    if (multipleFiles)
        buttons |= QMessageBox::YesToAll | QMessageBox::NoToAll;
    msgBox.setStandardButtons(buttons);
    msgBox.setDefaultButton(QMessageBox::No);
    msgBox.setIcon(QMessageBox::Warning);

    msgBox.setText(QObject::tr("The file \"%1\" you are trying to open is %2 MiB in size. Do you want to continue?")
            .arg(docName)
            .arg(QString::number(fileSize / 1024.0 / 1024.0, 'f', 2)));

    return msgBox.exec();
}

int showReloadDialog(const QString docName)
{
    QMessageBox msgBox;

    msgBox.setWindowTitle(QCoreApplication::applicationName());
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::Cancel);
    msgBox.setDefaultButton(QMessageBox::Cancel);

    msgBox.setText("<h3>" + QObject::tr("Do you want to reload «%1»?").arg(docName) + "</h3>");
    msgBox.setInformativeText(QObject::tr("Any changes made by you to this document will be lost."));

    QPixmap img = IconProvider::fromTheme("view-refresh")
                      .pixmap(64, 64)
                      .scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    msgBox.setIconPixmap(img);

    return msgBox.exec();
}

/**
 * @brief Tells the user that a file could not be read and asks how to go on.
 * @param docName File name shown in the dialog.
 * @param errorString Why it failed, shown below the message.
 * @param choices Buttons to offer; Retry is the default.
 * @return The button the user pressed.
 */
int showOpenErrorDialog(const QString& docName, const QString& errorString, QMessageBox::StandardButtons choices)
{
    QMessageBox msgBox;
    msgBox.setWindowTitle(QCoreApplication::applicationName());
    msgBox.setText(DocEngine::tr("Error trying to open \"%1\"").arg(docName));
    msgBox.setInformativeText(errorString);
    msgBox.setStandardButtons(choices);
    msgBox.setDefaultButton(QMessageBox::Retry);
    msgBox.setIcon(QMessageBox::Critical);
    return msgBox.exec();
}

QtPromise::QPromise<DocEngine::ReadOutcome> DocEngine::readWithRetry(const ReadRequest& request)
{
    if (!request.editor)
        return QtPromise::QPromise<ReadOutcome>::resolve(ReadOutcome::EditorGone);

    QFile file(request.fileName);
    auto reading = read(&file, request.editor, request.codec, request.bom);
    // read() takes the text from the file right away, so its error, if any, is known now. Without one, a failure means
    // that the editor page did not take the text.
    const QString errorString =
        file.error() == QFileDevice::NoError ? tr("The editor did not answer in time.") : file.errorString();
    QPointer<DocEngine> self = this;

    return reading.then([]() { return ReadOutcome::Loaded; })
        .fail([self, request, errorString]() -> QtPromise::QPromise<ReadOutcome> {
            if (!self || !request.editor)
                return QtPromise::QPromise<ReadOutcome>::resolve(ReadOutcome::EditorGone);

            const int answer =
                showOpenErrorDialog(QFileInfo(request.fileName).fileName(), errorString, request.choices);
            // The dialog runs its own event loop, so the window may have been closed meanwhile.
            if (!self || !request.editor)
                return QtPromise::QPromise<ReadOutcome>::resolve(ReadOutcome::EditorGone);
            if (answer == QMessageBox::Retry)
                return self->readWithRetry(request);

            return QtPromise::QPromise<ReadOutcome>::resolve(
                answer == QMessageBox::Abort ? ReadOutcome::Aborted : ReadOutcome::Ignored);
        });
}

QtPromise::QPromise<bool> DocEngine::prepareReload(
    QPointer<Editor> editor, const QString& fileName, bool askBeforeDiscarding, std::shared_ptr<ReloadState> state)
{
    Editor* target = editor.data();
    if (target == nullptr)
        return QtPromise::QPromise<bool>::resolve(false);

    state->language = target->getLanguage();
    QPointer<DocEngine> self = this;
    return editor->scrollPositionP()
        .then([editor, state](const QPair<int, int>& scrollPosition) {
            state->scrollPosition = scrollPosition;
            return editor ? editor->cursorPositionP() : QtPromise::QPromise<QPair<int, int>>::reject(0);
        })
        .then([editor, state](const QPair<int, int>& cursorPosition) {
            state->cursorPosition = cursorPosition;
            return editor ? editor->bookmarksP() : QtPromise::QPromise<QList<int>>::reject(0);
        })
        .then([self, editor, fileName, askBeforeDiscarding, state](const QList<int>& bookmarks) {
            state->bookmarks = bookmarks;
            if (!askBeforeDiscarding || !editor)
                return QtPromise::QPromise<bool>::resolve(!editor.isNull());

            return editor->isCleanP().then([self, editor, fileName](bool isClean) {
                if (isClean)
                    return true;
                DocEngine* engine = self.data();
                Editor* shown = editor.data();
                if (engine == nullptr || shown == nullptr)
                    return false;

                if (EditorTabWidget* tabWidget = engine->m_topEditorContainer->tabWidgetFromEditor(shown))
                    tabWidget->setCurrentWidget(shown);
                const int answer = showReloadDialog(fileName);
                return answer != QMessageBox::Cancel && !editor.isNull();
            });
        })
        .fail([]() { return false; });
}

void DocEngine::closeUntouchedNewTab(EditorTabWidget* tabWidget, Editor* openedEditor)
{
    if (tabWidget->count() != 2)
        return;

    Editor* candidate = tabWidget->editor(0);
    if (candidate == nullptr || candidate == openedEditor || candidate->isLoading || !candidate->filePath().isEmpty())
        return;

    QPointer<EditorTabWidget> guardedTabWidget = tabWidget;
    QPointer<Editor> victim = candidate;
    candidate->isCleanP().then([guardedTabWidget, victim](bool isClean) {
        // The tab stays if it was changed, got a file or was closed while the editor page answered.
        EditorTabWidget* tabs = guardedTabWidget.data();
        Editor* untouched = victim.data();
        if (!isClean || tabs == nullptr || untouched == nullptr || untouched->isLoading ||
            !untouched->filePath().isEmpty())
            return;

        const int index = tabs->indexOf(untouched);
        if (index != -1 && tabs->count() > 1)
            tabs->closeEditorTab(index);
    });
}

QList<std::pair<Editor*, QtPromise::QPromise<Editor*>>> DocEngine::loadDocumentsInBackground(
    const DocEngine::DocumentLoader& docLoader)
{
    const auto& fileNames = docLoader.urls;
    const auto& rememberLastSelectedDir = docLoader.rememberLastDir;
    const auto& reloadAction = docLoader.reloadAction;
    const auto& codec = docLoader.textCodec;
    const auto& bom = docLoader.bom;
    auto fileSizeAction = std::make_shared<FileSizeAction>(docLoader.fileSizeAction);

    if (fileNames.empty())
        return QList<std::pair<Editor*, QtPromise::QPromise<Editor*>>>();

    if (rememberLastSelectedDir)
        NqqSettings::getInstance().General.setLastSelectedDir(QFileInfo(fileNames[0].toLocalFile()).absolutePath());

    QList<std::pair<Editor*, QtPromise::QPromise<Editor*>>> loadedEditors;

    bool isFirstDocument = true;

    for (int i = 0; i < fileNames.count(); i++) {
        const QUrl& url = fileNames[i];

        if (url.isEmpty())
            continue;

        if (!url.isLocalFile()) {
            QMessageBox msgBox;
            msgBox.setWindowTitle(QCoreApplication::applicationName());
            msgBox.setText(tr("Protocol not supported for file \"%1\".").arg(url.toDisplayString()));
            msgBox.exec();
            continue;
        }

        QString localFileName = url.toLocalFile();
        QFileInfo fi(localFileName);

        const QPair<int, int> openPos = findOpenEditorByUrl(url);
        const bool isAlreadyOpen = openPos.first > -1; //'true' when we're reloading a tab

        if (isAlreadyOpen && reloadAction == ReloadActionDont) {
            EditorTabWidget* tabW = static_cast<EditorTabWidget*>(m_topEditorContainer->widget(openPos.first));

            if (isFirstDocument) {
                isFirstDocument = false;
                tabW->setCurrentIndex(openPos.second);
            }

            emit this->documentLoaded(tabW, openPos.second, true, rememberLastSelectedDir);
            continue;
        }

        const int warnAtSize = NqqSettings::getInstance().General.getWarnIfFileLargerThan() * 1024 * 1024;
        const auto fileSize = fi.size();

        // Only warn if warnAtSize is at least 1. Otherwise the warning is disabled. A file the large file viewer
        // shows needs no warning: it reads only what is on screen.
        const bool opensInViewer = largeFileViewerSize() > 0 && fileSize >= largeFileViewerSize();
        const bool fileTooLarge = warnAtSize > 0 && fileSize > warnAtSize && !opensInViewer;
        if (*fileSizeAction != FileSizeActionYesToAll && fileTooLarge) {
            if (*fileSizeAction == FileSizeActionNoToAll)
                continue;

            int ret = showFileSizeDialog(fi.fileName(), fileSize, fileNames.size() > 1);

            switch (ret) {
            case QMessageBox::YesToAll:
                *fileSizeAction = FileSizeActionYesToAll;
                break;
            case QMessageBox::Yes:
                break;
            case QMessageBox::NoToAll:
                *fileSizeAction = FileSizeActionNoToAll;
                continue;
            case QMessageBox::No:
                continue;
            }
        }

        QPointer<EditorTabWidget> tabWidget = docLoader.tabWidget;
        const bool deferPage = docLoader.pageLoad == Editor::PageLoad::OnFirstShow;
        int tabIndex;
        if (isAlreadyOpen) {
            tabWidget = m_topEditorContainer->tabWidget(openPos.first);
            tabIndex = openPos.second;
        } else if (deferPage) {
            tabIndex = tabWidget->addDeferredEditorTab(fi.fileName());
        } else {
            tabIndex = tabWidget->addEditorTab(false, fi.fileName());
        }

        Editor* addedEditor = tabWidget->editor(tabIndex);
        if (addedEditor == nullptr)
            continue;
        addedEditor->isLoading = true;
        QPointer<Editor> editor = addedEditor;

        // Once we are here, we can NOT remove the tab we've just added

        // If there was only a new empty tab opened, remove it
        closeUntouchedNewTab(tabWidget, editor);

        // Showing a tab whose page is deferred would load it.
        if (isFirstDocument && !deferPage) {
            isFirstDocument = false;
            tabWidget->setCurrentIndex(tabIndex);
            tabWidget->editor(tabIndex)->setFocus();
        }

        auto continuationP = QtPromise::QPromise<Editor*>([=, this](auto resolve, auto /*reject*/) {
            // Compute the ms of delay based on the priority for this URL.
            constexpr int min_priority_delay = 100;
            int delay_ms = 0;
            if (docLoader.priorityIdx >= 0) {
                delay_ms = docLoader.priorityIdx == i ? 0 : min_priority_delay;
            } else if (docLoader.priorityIdx == DocumentLoader::ALL_MAXIMUM_PRIORITY) {
                delay_ms = 0;
            } else if (docLoader.priorityIdx == DocumentLoader::ALL_MINIMUM_PRIORITY) {
                delay_ms = min_priority_delay;
            } else {
                Q_ASSERT(false); // Should never get here
            }

            QTimer::singleShot(delay_ms, this, [=, this]() {
                if (!editor || !tabWidget) {
                    resolve(nullptr);
                    return;
                }

                // In case of a reload, save cursor, scroll position, language
                QPointer<DocEngine> self = this;
                auto reloadState = std::make_shared<ReloadState>();
                auto proceed =
                    isAlreadyOpen
                        ? prepareReload(editor, fi.fileName(), reloadAction == DocEngine::ReloadActionAsk, reloadState)
                        : QtPromise::QPromise<bool>::resolve(true);

                proceed
                    .then([=](bool goOn) {
                        if (!self || !editor)
                            return QtPromise::QPromise<ReadOutcome>::resolve(ReadOutcome::EditorGone);
                        // A cancelled reload keeps the document as it is, like an ignored read error.
                        if (!goOn)
                            return QtPromise::QPromise<ReadOutcome>::resolve(ReadOutcome::Ignored);
                        if (!QFile::exists(localFileName))
                            return QtPromise::QPromise<ReadOutcome>::resolve(ReadOutcome::Loaded);

                        return self->readWithRetry(
                            {localFileName, editor, codec, bom, QMessageBox::Retry | QMessageBox::Ignore});
                    })
                    .then([=](ReadOutcome outcome) {
                        if (outcome == ReadOutcome::EditorGone || !self || !editor || !tabWidget) {
                            resolve(nullptr);
                            return;
                        }
                        if (outcome != ReadOutcome::Loaded) {
                            resolve(editor.data());
                            return;
                        }

                        if (isAlreadyOpen) {
                            // In case of reload, restore cursor, scroll position, language
                            editor->setScrollPosition(reloadState->scrollPosition);
                            editor->setCursorPosition(reloadState->cursorPosition);
                            editor->setBookmarks(reloadState->bookmarks);
                            editor->setLanguage(reloadState->language);

                            editor->setFileOnDiskChanged(false);

                            if (!QFile::exists(localFileName)) {
                                // If it's a file that doesn't exists,
                                // set it as if it has changed. This way, if someone
                                // creates that file from outside of notepadqq,
                                // when the user tries to save over it he gets a warning.
                                editor->setFileOnDiskChanged(true);
                                editor->markDirty();
                            }

                            self->monitorDocument(editor);
                        } else if (docLoader.manualEditorInitialization == nullptr) {
                            editor->setFilePath(url);
                            tabWidget->setTabToolTip(tabWidget->indexOf(editor), fi.absoluteFilePath());
                            editor->setLanguageFromFilePath();

                            self->monitorDocument(editor);
                        } else {
                            docLoader.manualEditorInitialization(editor, fileNames[i]);
                        }

                        // Slots and the remaining synchronous editor calls can run the event loop, which may close
                        // tabs; take the index only now.
                        const int currentIndex = (self && editor && tabWidget) ? tabWidget->indexOf(editor) : -1;
                        if (currentIndex == -1) {
                            resolve(nullptr);
                            return;
                        }
                        if (isAlreadyOpen)
                            emit self->documentReloaded(tabWidget, currentIndex);
                        else
                            emit self->documentLoaded(tabWidget, currentIndex, false, rememberLastSelectedDir);

                        resolve(editor.data());
                    });
            });
        }).then([](Editor* loadedEditor) {
            if (loadedEditor)
                loadedEditor->isLoading = false;
            return loadedEditor;
        });

        loadedEditors.append(std::make_pair(editor.data(), continuationP));
    }

    return loadedEditors;
}

QtPromise::QPromise<void> DocEngine::loadDocuments(const DocEngine::DocumentLoader& docLoader)
{
    // FIXME Unify with loadDocumentsInBackground by calling
    // loadDocumentsInBackground() and waiting on the result promises.

    const auto& fileNames = docLoader.urls;
    const auto& rememberLastSelectedDir = docLoader.rememberLastDir;
    const auto& reloadAction = docLoader.reloadAction;
    const auto& codec = docLoader.textCodec;
    const auto& bom = docLoader.bom;
    auto fileSizeAction = std::make_shared<FileSizeAction>(docLoader.fileSizeAction);

    if (fileNames.empty())
        return QtPromise::QPromise<void>::resolve();

    if (rememberLastSelectedDir)
        NqqSettings::getInstance().General.setLastSelectedDir(QFileInfo(fileNames[0].toLocalFile()).absolutePath());

    // Used to know if the document that we're loading is
    // the first one in the list.
    auto isFirstDocument = std::make_shared<bool>(true);

    return pFor(0, fileNames.count(), [=, this](qsizetype i, auto _break, auto _continue) {
        const QUrl& url = fileNames[i];

        if (url.isEmpty())
            return _continue;

        if (!url.isLocalFile()) {
            QMessageBox msgBox;
            msgBox.setWindowTitle(QCoreApplication::applicationName());
            msgBox.setText(tr("Protocol not supported for file \"%1\".").arg(url.toDisplayString()));
            msgBox.exec();
            return _continue;
        }

        QString localFileName = url.toLocalFile();
        QFileInfo fi(localFileName);

        const QPair<int, int> openPos = this->findOpenEditorByUrl(url);
        const bool isAlreadyOpen = openPos.first > -1; //'true' when we're reloading a tab

        if (isAlreadyOpen && reloadAction == ReloadActionDont) {
            EditorTabWidget* tabW = static_cast<EditorTabWidget*>(m_topEditorContainer->widget(openPos.first));

            if (*isFirstDocument) {
                *isFirstDocument = false;
                tabW->setCurrentIndex(openPos.second);
            }

            emit this->documentLoaded(tabW, openPos.second, true, rememberLastSelectedDir);
            return _continue;
        }

        const int warnAtSize = NqqSettings::getInstance().General.getWarnIfFileLargerThan() * 1024 * 1024;
        const auto fileSize = fi.size();

        // Only warn if warnAtSize is at least 1. Otherwise the warning is disabled. A file the large file viewer
        // shows needs no warning: it reads only what is on screen.
        const bool opensInViewer = largeFileViewerSize() > 0 && fileSize >= largeFileViewerSize();
        const bool fileTooLarge = warnAtSize > 0 && fileSize > warnAtSize && !opensInViewer;
        if (*fileSizeAction != FileSizeActionYesToAll && fileTooLarge) {
            if (*fileSizeAction == FileSizeActionNoToAll)
                return _continue;

            int ret = showFileSizeDialog(fi.fileName(), fileSize, fileNames.size() > 1);

            switch (ret) {
            case QMessageBox::YesToAll:
                *fileSizeAction = FileSizeActionYesToAll;
                break;
            case QMessageBox::Yes:
                break;
            case QMessageBox::NoToAll:
                *fileSizeAction = FileSizeActionNoToAll;
                return _continue;
            case QMessageBox::No:
                return _continue;
            }
        }

        QPointer<EditorTabWidget> tabWidget = docLoader.tabWidget;
        int tabIndex;
        if (isAlreadyOpen) {
            tabWidget = m_topEditorContainer->tabWidget(openPos.first);
            tabIndex = openPos.second;
        } else {
            tabIndex = tabWidget->addEditorTab(false, fi.fileName());
        }

        // The editor page answers asynchronously; the tab, the editor or the whole window may be gone by then.
        QPointer<Editor> editor = tabWidget->editor(tabIndex);
        QPointer<DocEngine> self = this;

        // In case of a reload, save cursor, scroll position, language
        auto reloadState = std::make_shared<ReloadState>();
        auto proceed =
            isAlreadyOpen
                ? prepareReload(editor, fi.fileName(), reloadAction == DocEngine::ReloadActionAsk, reloadState)
                : QtPromise::QPromise<bool>::resolve(true);

        return proceed.then([=](bool goOn) -> QtPromise::QPromise<PForResult::Enum> {
            if (!goOn || !self || !editor)
                return _continue;

            auto reading = QFile::exists(localFileName)
                               ? self->readWithRetry({localFileName,
                                     editor,
                                     codec,
                                     bom,
                                     QMessageBox::Abort | QMessageBox::Retry | QMessageBox::Ignore})
                               : QtPromise::QPromise<ReadOutcome>::resolve(ReadOutcome::Loaded);

            return reading.then([=](ReadOutcome outcome) -> QtPromise::QPromise<PForResult::Enum> {
                if (outcome == ReadOutcome::EditorGone || !self || !editor || !tabWidget)
                    return _continue;

                if (outcome != ReadOutcome::Loaded) {
                    const int failedIndex = tabWidget->indexOf(editor);
                    if (failedIndex != -1)
                        tabWidget->closeEditorTab(failedIndex);
                    return outcome == ReadOutcome::Aborted ? _break : _continue;
                }

                // In case of reload, restore cursor, scroll position, language
                if (isAlreadyOpen) {
                    editor->setScrollPosition(reloadState->scrollPosition);
                    editor->setCursorPosition(reloadState->cursorPosition);
                    editor->setBookmarks(reloadState->bookmarks);
                    editor->setLanguage(reloadState->language);
                }

                if (!QFile::exists(localFileName)) {
                    // If it's a file that doesn't exists,
                    // set it as if it has changed. This way, if someone
                    // creates that file from outside of notepadqq,
                    // when the user tries to save over it he gets a warning.
                    editor->setFileOnDiskChanged(true);
                    editor->markDirty();
                }

                // If there was only a new empty tab opened, remove it
                self->closeUntouchedNewTab(tabWidget, editor);

                if (isAlreadyOpen) {
                    editor->setFileOnDiskChanged(false);
                } else {
                    editor->setFilePath(url);
                    tabWidget->setTabToolTip(tabWidget->indexOf(editor), fi.absoluteFilePath());
                    editor->setLanguageFromFilePath();
                }

                self->monitorDocument(editor);

                if (*isFirstDocument) {
                    *isFirstDocument = false;
                    tabWidget->setCurrentWidget(editor);
                    editor->setFocus();
                }

                // Slots and the remaining synchronous editor calls can run the event loop, which may close tabs;
                // take the index only now.
                const int currentIndex = (self && editor && tabWidget) ? tabWidget->indexOf(editor) : -1;
                if (currentIndex == -1)
                    return _continue;
                if (isAlreadyOpen)
                    emit self->documentReloaded(tabWidget, currentIndex);
                else
                    emit self->documentLoaded(tabWidget, currentIndex, false, rememberLastSelectedDir);

                return _continue;
            });
        });
    }).then([]() {});
}

QPair<int, int> DocEngine::findOpenEditorByUrl(const QUrl& filename) const
{
    for (int i = 0; i < m_topEditorContainer->count(); i++) {
        EditorTabWidget* tabW = m_topEditorContainer->tabWidget(i);
        int id = tabW->findOpenEditorByUrl(filename);
        if (id > -1)
            return QPair<int, int>(i, id);
    }

    return QPair<int, int>(-1, -1);
}

namespace {

/**
 * @brief Writes all bytes to the device.
 * @return false if the device took fewer bytes than given or reported an error.
 */
bool writeAll(QIODevice* io, const QByteArray& bytes)
{ return bytes.isEmpty() || io->write(bytes) == bytes.size(); }

/**
 * @brief Completes writing to a device and reports whether all data reached it.
 *
 * A QSaveFile is committed, which atomically replaces the target, or discarded when writing already failed.
 * Other file devices are flushed before closing: QFile buffers small writes, so a full disk only shows up
 * when the buffer is flushed, and close() does not report that error.
 *
 * @param io Device opened for writing; closed or committed afterwards.
 * @param isWritten Whether all write() calls succeeded.
 * @return true only if all data was written and committed or flushed.
 */
bool finishWriting(QIODevice* io, bool isWritten)
{
    if (auto* saveFile = qobject_cast<QSaveFile*>(io)) {
        if (!isWritten)
            saveFile->cancelWriting();
        return saveFile->commit() && isWritten;
    }

    auto* fileDevice = qobject_cast<QFileDevice*>(io);
    const bool isFlushed = fileDevice == nullptr || fileDevice->flush();
    io->close();
    return isWritten && isFlushed;
}

} // namespace

bool DocEngine::writeFromString(QIODevice* io, const DecodedText& write)
{
    if (!io->open(QIODevice::WriteOnly))
        return false;

    QByteArray data;
    if (!write.bom && isUtf16Codec(write.codec)) {
        QTextCodec::ConverterState state(QTextCodec::IgnoreHeader);
        // QTextCodec only takes an int length.
        data = write.codec->fromUnicode(write.text.constData(), static_cast<int>(write.text.size()), &state);
    } else {
        data = write.codec->fromUnicode(write.text);
    }

    // Some codecs always put the BOM (e.g. UTF-16BE).
    // Others don't (e.g. UTF-8) so we have to manually
    // write it, if the BOM is required.
    QByteArray manualBom;
    if (write.bom) {
        // We can't write the BOM using QTextStream.setGenerateByteOrderMark(),
        // because we would need to open the QIODevice as Text (QIODevice::Text),
        // but if we do, QTextStream will replace any newline character with
        // the OS representation (and we want to be free to use *whatever*
        // line ending we want).
        // So we generate the BOM here, and then
        // we prepend it to the output of our QIODevice.

        if (write.codec->mibEnum() == MIB_UTF_8) { // UTF-8
            manualBom = QByteArray("\xEF\xBB\xBF", 3);
        }
    }

    const bool isWritten = writeAll(io, manualBom) && writeAll(io, data);
    return finishWriting(io, isWritten);
}

bool DocEngine::canEncode(const QTextCodec* codec, const QString& text)
{
    QTextCodec::ConverterState state;
    // QTextCodec only takes an int length.
    codec->fromUnicode(text.constData(), static_cast<int>(text.size()), &state);
    return state.invalidChars == 0;
}

DocEngine::UnicodeEncoding DocEngine::unicodeEncodingFor(const QString& text)
{
    QTextCodec* utf8 = QTextCodec::codecForName("UTF-8");
    if (canEncode(utf8, text))
        return {utf8, false};
    return {QTextCodec::codecForName("UTF-16"), true};
}

bool DocEngine::isUtf16Codec(const QTextCodec* codec)
{
    const int mib = codec->mibEnum();
    return mib == MIB_UTF_16LE || mib == MIB_UTF_16BE || mib == MIB_UTF_16;
}

QtPromise::QPromise<void> DocEngine::applyEditorConfigForSaving(Editor* editor, const QUrl& outFileName)
{
    const EditorConfigProperties properties = EditorConfig::propertiesForFile(outFileName.toLocalFile());
    if (properties.endOfLine)
        editor->setEndOfLineSequence(*properties.endOfLine);
    QTextCodec* codec = properties.codecName ? QTextCodec::codecForName(properties.codecName->toLatin1()) : nullptr;
    if (codec != nullptr) {
        editor->setCodec(codec);
        editor->setBom(properties.bom.value_or(false));
    }

    // The page runs the edits in order, and before it is asked for the text.
    QtPromise::QPromise<QVariant> edits = QtPromise::QPromise<QVariant>::resolve(QVariant());
    if (properties.trimTrailingWhitespace.value_or(false))
        edits = editor->asyncSendMessageWithResultP("C_CMD_TRIM_TRAILING_SPACE");
    if (properties.insertFinalNewline.value_or(false))
        edits = editor->asyncSendMessageWithResultP("C_CMD_ENSURE_FINAL_NEWLINE");
    return edits.then([]() {});
}

QtPromise::QPromise<DocEngine::DecodedText> DocEngine::contentOf(Editor* editor)
{
    DecodedText content;
    content.codec = editor->codec();
    content.bom = editor->bom();
    const QString lineEnding = editor->endOfLineSequence();

    return editor->valueP().then([content, lineEnding](QString text) mutable {
        content.text = text.replace("\n", lineEnding);
        return content;
    });
}

bool DocEngine::write(QUrl outFileName, const DecodedText& content)
{
    QSaveFile file(outFileName.toLocalFile());
    file.setDirectWriteFallback(true);
    return writeFromString(&file, content);
}

QtPromise::QPromise<void> DocEngine::reinterpretEncoding(Editor* editor, QTextCodec* codec, bool bom)
{
    if (editor->isLargeFileViewer()) {
        // The viewer reads lines up to the byte \n, which UTF-16 does not have.
        if (isUtf16Codec(codec))
            return QtPromise::QPromise<void>::reject(0);
        const qint64 skipBytes = bom && codec == QTextCodec::codecForName("UTF-8") ? kUtf8BomSize : 0;
        if (!editor->openLargeFileViewer(editor->filePath().toLocalFile(), codec, skipBytes))
            return QtPromise::QPromise<void>::reject(0);
        editor->setCodec(codec);
        editor->setBom(bom);
        return QtPromise::QPromise<void>::resolve();
    }

    QPointer<Editor> guarded = editor;
    QTextCodec* oldCodec = editor->codec();
    auto view = std::make_shared<ReloadState>();

    return editor->scrollPositionP()
        .then([guarded, view](const QPair<int, int>& scrollPosition) {
            view->scrollPosition = scrollPosition;
            return guarded ? guarded->cursorPositionP() : QtPromise::QPromise<QPair<int, int>>::reject(0);
        })
        .then([guarded, view](const QPair<int, int>& cursorPosition) {
            view->cursorPosition = cursorPosition;
            return guarded ? guarded->bookmarksP() : QtPromise::QPromise<QList<int>>::reject(0);
        })
        .then([guarded, view](const QList<int>& bookmarks) {
            view->bookmarks = bookmarks;
            return guarded ? guarded->valueP() : QtPromise::QPromise<QString>::reject(0);
        })
        .then([guarded, view, oldCodec, codec, bom](const QString& text) {
            if (!guarded)
                return;

            const QByteArray data = oldCodec->fromUnicode(text);
            guarded->setValue(codec->toUnicode(data));
            guarded->setCodec(codec);
            guarded->setBom(bom);

            guarded->setScrollPosition(view->scrollPosition);
            guarded->setCursorPosition(view->cursorPosition);
            guarded->setBookmarks(view->bookmarks);
        })
        .fail([]() {});
}

void DocEngine::monitorDocument(const QString& fileName)
{
    if (m_fsWatcher && !fileName.isEmpty() && !m_fsWatcher->files().contains(fileName)) {
        m_fsWatcher->addPath(fileName);
    }
}

void DocEngine::unmonitorDocument(const QString& fileName)
{
    if (m_fsWatcher && !fileName.isEmpty()) {
        m_fsWatcher->removePath(fileName);
    }
}

#ifndef NQQ_SAVE_AS_ROOT_HELPER
// Where the build installs the helper for saving as root; it has none on macOS and Windows.
#define NQQ_SAVE_AS_ROOT_HELPER ""
#endif

namespace {

/** pkexec exits with this code when the user dismissed the authentication dialog. */
constexpr int kPkexecDismissed = 126;

/** pkexec exits with this code when the user is not authorized or the authentication failed. */
constexpr int kPkexecNotAuthorized = 127;

/**
 * The target with symbolic links resolved: of the file itself, or of its directory if the file does not exist yet.
 * @return The resolved path, or the target unchanged if not even its directory exists.
 */
QString resolvedTarget(const QString& target)
{
    const QFileInfo targetInfo(target);
    const QString realFile = targetInfo.canonicalFilePath();
    if (!realFile.isEmpty())
        return realFile;

    const QString realDirectory = QFileInfo(targetInfo.absolutePath()).canonicalFilePath();
    return realDirectory.isEmpty() ? target : realDirectory + QStringLiteral("/") + targetInfo.fileName();
}

} // namespace

QString DocEngine::findPkexec()
{
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
    return QStandardPaths::findExecutable(QStringLiteral("pkexec"));
#else
    return QString();
#endif
}

QStringList DocEngine::rootCopyCommand(const QString& source, const QString& target)
{
    const QString helper = QStringLiteral(NQQ_SAVE_AS_ROOT_HELPER);
    // The helper refuses symbolic links, so links are followed here, without root rights.
    if (!helper.isEmpty() && QFileInfo(helper).isExecutable())
        return {helper, source, resolvedTarget(target)};

    const QString cp = QStandardPaths::findExecutable(QStringLiteral("cp"));
    if (cp.isEmpty())
        return {};

    // Copy onto the target itself: a directory at the target path must not take the file in.
#if defined(Q_OS_LINUX)
    return {cp, QStringLiteral("--no-target-directory"), QStringLiteral("--"), source, target};
#else
    return {cp, QStringLiteral("--"), source, target};
#endif
}

QtPromise::QPromise<DocEngine::RootCopy> DocEngine::copyAsRoot(
    const QString& pkexec, const QString& source, const QString& target)
{
    const QStringList arguments = rootCopyCommand(source, target);
    if (arguments.isEmpty())
        return QtPromise::QPromise<RootCopy>::resolve(RootCopy::Failed);

    return QtPromise::QPromise<RootCopy>([pkexec, arguments](const QtPromise::QPromiseResolve<RootCopy>& resolve,
                                             const QtPromise::QPromiseReject<RootCopy>&) {
        // Without a parent the copy completes even if Notepadqq closes meanwhile; the process deletes itself.
        auto* process = new QProcess();
        QObject::connect(
            process, &QProcess::finished, process, [process, resolve](int exitCode, QProcess::ExitStatus status) {
                process->deleteLater();
                const QByteArray reason = process->readAllStandardError().trimmed();
                if (!reason.isEmpty())
                    qWarning() << "Saving as root:" << reason;
                if (status == QProcess::NormalExit && exitCode == 0)
                    resolve(RootCopy::Copied);
                else if (status == QProcess::NormalExit &&
                         (exitCode == kPkexecDismissed || exitCode == kPkexecNotAuthorized))
                    resolve(RootCopy::Dismissed);
                else
                    resolve(RootCopy::Failed);
            });
        QObject::connect(process, &QProcess::errorOccurred, process, [process, resolve](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                process->deleteLater();
                resolve(RootCopy::Failed);
            }
        });
        process->start(pkexec, arguments);
    });
}

QtPromise::QPromise<int> DocEngine::saveAsRoot(const QString& pkexec, const PendingSave& save)
{
    // The text goes into a private file of the user's own first; root only copies it. The file is removed once the
    // last continuation that holds it is gone.
    auto source = std::make_shared<QTemporaryFile>(QDir::tempPath() + QStringLiteral("/notepadqq-save-XXXXXX"));
    if (!writeFromString(source.get(), save.content))
        return writeSavedDocument(save);

    QPointer<DocEngine> self = this;
    return copyAsRoot(pkexec, source->fileName(), save.outFileName.toLocalFile())
        .then([self, save, source](RootCopy outcome) {
            if (!self || !save.editor || !save.tabWidget)
                return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);

            if (outcome == RootCopy::Copied) {
                self->finishSavedDocument(save);
                return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Saved);
            } else if (outcome == RootCopy::Dismissed) {
                if (!save.copy)
                    self->monitorDocument(save.editor);
                return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);
            } else {
                return self->writeSavedDocument(save);
            }
        });
}

QtPromise::QPromise<int> DocEngine::saveDocument(EditorTabWidget* tabWidget, int tab, QUrl outFileName, bool copy)
{
    Editor* editor = tabWidget->editor(tab);
    // The editor page of the large file viewer holds no text: saving it would empty the file.
    if (editor->isLargeFileViewer())
        return QtPromise::QPromise<int>::resolve(saveFileResult_Canceled);

    if (!copy)
        unmonitorDocument(editor);

    if (outFileName.isEmpty())
        outFileName = editor->filePath();

    if (!outFileName.isLocalFile()) {
        QMessageBox msgBox;
        msgBox.setWindowTitle(QCoreApplication::applicationName());
        msgBox.setText(tr("Protocol not supported for file \"%1\".").arg(outFileName.toDisplayString()));
        msgBox.exec();

        return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);
    }

    // The text lives in the editor page: ask for it once, then write it as often as the user retries. The history
    // generation is taken first: an edit in between leaves the document dirty after saving, never clean.
    QPointer<DocEngine> self = this;
    QPointer<Editor> guardedEditor = editor;
    const PendingSave pending{tabWidget, editor, outFileName, copy, DecodedText(), 0};
    auto generation = std::make_shared<int>(0);
    return applyEditorConfigForSaving(editor, outFileName)
        .then([guardedEditor]() {
            return guardedEditor ? guardedEditor->getHistoryGeneration() : QtPromise::QPromise<int>::reject(0);
        })
        .then([guardedEditor, generation](int value) {
            *generation = value;
            return guardedEditor ? contentOf(guardedEditor) : QtPromise::QPromise<DecodedText>::reject(0);
        })
        .then([self, pending, generation](const DecodedText& content) {
            if (!self || !pending.editor || !pending.tabWidget)
                return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);

            PendingSave save = pending;
            save.content = content;
            save.historyGeneration = *generation;
            if (!canEncode(content.codec, content.text)) {
                const UnencodableChoice choice =
                    self->askAboutUnencodableText(pending.outFileName.toLocalFile(), content.codec);
                // The dialog runs its own event loop, so the tab may have been closed meanwhile.
                if (choice == UnencodableChoice::Cancel || !self || !save.editor || !save.tabWidget) {
                    if (self && save.editor && !save.copy)
                        self->monitorDocument(save.editor);
                    return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);
                }
                if (choice == UnencodableChoice::SaveAsUtf8) {
                    const UnicodeEncoding unicode = unicodeEncodingFor(content.text);
                    if (isUtf16Codec(unicode.codec)) {
                        self->tellSavedAsUtf16(pending.outFileName.toLocalFile());
                        if (!self || !save.editor || !save.tabWidget)
                            return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);
                    }
                    save.content.codec = unicode.codec;
                    save.content.bom = unicode.bom;
                    if (!save.copy) {
                        save.editor->setCodec(unicode.codec);
                        save.editor->setBom(unicode.bom);
                    }
                }
            }
            return self->writeSavedDocument(save);
        })
        .fail([self, pending]() {
            if (!self || !pending.editor)
                return int(DocEngine::saveFileResult_Canceled);

            QMessageBox msgBox;
            msgBox.setWindowTitle(QCoreApplication::applicationName());
            msgBox.setIcon(QMessageBox::Critical);
            msgBox.setText(tr("Error trying to write to \"%1\"").arg(pending.outFileName.toLocalFile()));
            msgBox.setDetailedText(tr("The editor did not hand over the text in time. Nothing was written."));
            msgBox.exec();

            if (!pending.copy && pending.editor)
                self->monitorDocument(pending.editor);
            return int(DocEngine::saveFileResult_Canceled);
        });
}

DocEngine::WriteErrorChoice DocEngine::askAfterWriteError(const QFileDevice& file, bool canRetryAsRoot)
{
    QMessageBox msgBox;
    msgBox.setWindowTitle(QCoreApplication::applicationName());
    msgBox.setText(tr("Error trying to write to \"%1\"").arg(file.fileName()));
    msgBox.setDetailedText(file.errorString());
    msgBox.addButton(tr("Abort"), QMessageBox::RejectRole);
    auto retry = msgBox.addButton(tr("Retry"), QMessageBox::AcceptRole);
    auto retryRoot = canRetryAsRoot ? msgBox.addButton(tr("Retry as Root"), QMessageBox::AcceptRole) : nullptr;

    msgBox.exec();
    auto clicked = msgBox.clickedButton();

    if (clicked == retry) {
        return WriteErrorChoice::Retry;
    } else if (clicked != nullptr && clicked == retryRoot) {
        return WriteErrorChoice::RetryAsRoot;
    } else {
        return WriteErrorChoice::Abort;
    }
}

DocEngine::UnencodableChoice DocEngine::askAboutUnencodableText(const QString& fileName, const QTextCodec* codec)
{
    QMessageBox msgBox;
    msgBox.setWindowTitle(QCoreApplication::applicationName());
    msgBox.setIcon(QMessageBox::Warning);
    msgBox.setText(tr("\"%1\" contains characters that the encoding %2 cannot represent.")
            .arg(fileName, QString::fromLatin1(codec->name())));
    msgBox.setInformativeText(tr("Saving anyway replaces them, and they are lost."));
    auto utf8 = msgBox.addButton(tr("Save as UTF-8"), QMessageBox::AcceptRole);
    auto anyway = msgBox.addButton(tr("Save Anyway"), QMessageBox::DestructiveRole);
    msgBox.addButton(QMessageBox::Cancel);
    msgBox.setDefaultButton(utf8);

    msgBox.exec();
    auto clicked = msgBox.clickedButton();

    if (clicked == utf8) {
        return UnencodableChoice::SaveAsUtf8;
    } else if (clicked == anyway) {
        return UnencodableChoice::SaveAnyway;
    } else {
        return UnencodableChoice::Cancel;
    }
}

void DocEngine::tellSavedAsUtf16(const QString& fileName)
{
    QMessageBox msgBox;
    msgBox.setWindowTitle(QCoreApplication::applicationName());
    msgBox.setIcon(QMessageBox::Information);
    msgBox.setText(tr("\"%1\" is saved as UTF-16, because not even UTF-8 can represent its text.").arg(fileName));
    msgBox.setStandardButtons(QMessageBox::Ok);
    msgBox.exec();
}

QtPromise::QPromise<int> DocEngine::writeSavedDocument(const PendingSave& save)
{
    // QSaveFile replaces the file only once all data is written, so a failed save keeps the old content.
    // The fallback writes directly when the directory does not allow creating the temporary file.
    QSaveFile file(save.outFileName.toLocalFile());
    file.setDirectWriteFallback(true);

    while (!writeFromString(&file, save.content)) {
        const QString pkexec = findPkexec();
        const WriteErrorChoice choice = askAfterWriteError(file, !pkexec.isEmpty());

        // The dialog runs its own event loop, so the tab may have been closed meanwhile.
        if (!save.editor || !save.tabWidget)
            return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);

        if (choice == WriteErrorChoice::Abort) {
            monitorDocument(save.editor);
            return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Canceled);
        } else if (choice == WriteErrorChoice::RetryAsRoot) {
            return saveAsRoot(pkexec, save);
        }
    }

    finishSavedDocument(save);
    return QtPromise::QPromise<int>::resolve(DocEngine::saveFileResult_Saved);
}

void DocEngine::finishSavedDocument(const PendingSave& save)
{
    Editor* editor = save.editor;
    const QUrl& outFileName = save.outFileName;

    // Update the file name if necessary.
    if (!save.copy) {
        if (editor->filePath() != outFileName) {
            m_savedFiles.remove(editor->filePath().toLocalFile());
            editor->setFilePath(outFileName);
            editor->setLanguageFromFilePath();
        }
        rememberSavedFile(outFileName.toLocalFile());
        // Text typed after the text was taken is not in the file, so it must keep the document dirty.
        QPointer<Editor> guarded = editor;
        const int savedGeneration = save.historyGeneration;
        editor->getHistoryGeneration().then([guarded, savedGeneration](int generation) {
            if (guarded && generation == savedGeneration)
                guarded->markClean();
        });
        editor->setFileOnDiskChanged(false);
    }

#ifdef Q_OS_MACOS
    // On macOS we need to give it a little bit of time, otherwise we get the
    // "document changed" banner as soon as the document is saved.
    QPointer<Editor> monitoredEditor = editor;
    QTimer::singleShot(100, this, [this, monitoredEditor] {
        if (monitoredEditor)
            monitorDocument(monitoredEditor);
    });
#else
    monitorDocument(editor);
#endif

    if (!save.copy) {
        emit documentSaved(save.tabWidget, save.tabWidget->indexOf(editor));
    }
}

void DocEngine::rememberSavedFile(const QString& fileName)
{
    const QFileInfo info(fileName);
    m_savedFiles.insert(fileName, {info.lastModified(), info.size()});
}

bool DocEngine::isUnchangedSinceOwnSave(const QString& fileName) const
{
    const auto saved = m_savedFiles.constFind(fileName);
    if (saved == m_savedFiles.cend())
        return false;

    const QFileInfo info(fileName);
    return info.exists() && info.lastModified() == saved->lastModified && info.size() == saved->size;
}

void DocEngine::documentChanged(QString fileName)
{
    unmonitorDocument(fileName);
    if (isUnchangedSinceOwnSave(fileName)) {
        monitorDocument(fileName);
        return;
    }

    QPair<int, int> pos = findOpenEditorByUrl(QUrl::fromLocalFile(fileName));
    if (pos.first == -1)
        return;

    EditorTabWidget* tabWidget = m_topEditorContainer->tabWidget(pos.first);
    Editor* editor = tabWidget->editor(pos.second);
    const bool removed = !QFile::exists(fileName);
    if (removed || !NqqSettings::getInstance().General.getReloadChangedFiles()) {
        reportChangedDocument(tabWidget, editor, removed);
        return;
    }

    QPointer<DocEngine> self = this;
    QPointer<EditorTabWidget> guardedTabWidget = tabWidget;
    QPointer<Editor> guardedEditor = editor;
    editor->isCleanP().then([self, guardedTabWidget, guardedEditor](bool isClean) {
        if (!self || !guardedTabWidget || !guardedEditor)
            return;
        if (isClean)
            self->reloadChangedDocument(guardedTabWidget, guardedEditor);
        else
            self->reportChangedDocument(guardedTabWidget, guardedEditor, false);
    });
}

void DocEngine::reportChangedDocument(EditorTabWidget* tabWidget, Editor* editor, bool removed)
{
    editor->markDirty();
    editor->setFileOnDiskChanged(true);
    emit fileOnDiskChanged(tabWidget, tabWidget->indexOf(editor), removed);
}

void DocEngine::reloadChangedDocument(EditorTabWidget* tabWidget, Editor* editor)
{
    QPointer<DocEngine> self = this;
    QPointer<EditorTabWidget> guardedTabWidget = tabWidget;
    QPointer<Editor> guardedEditor = editor;
    editor->cursorPositionP()
        .then([guardedEditor](const QPair<int, int>& cursor) {
            if (!guardedEditor)
                return QtPromise::QPromise<bool>::reject(0);
            return guardedEditor->lineCount().then([cursor](int lines) { return cursor.first >= lines - 1; });
        })
        .then([self, guardedTabWidget, guardedEditor](bool cursorOnLastLine) {
            if (!self || !guardedTabWidget || !guardedEditor)
                return;
            self->getDocumentLoader()
                .setUrl(guardedEditor->filePath())
                .setTabWidget(guardedTabWidget)
                .setReloadAction(ReloadActionDo)
                .setRememberLastDir(false)
                .execute()
                .then([guardedEditor, cursorOnLastLine]() {
                    // Like tail -f: a cursor that was on the last line follows the end of the file; the page clips
                    // the line to the last one.
                    if (cursorOnLastLine && guardedEditor)
                        guardedEditor->setCursorPosition(std::numeric_limits<int>::max(), 0);
                });
        });
}

void DocEngine::closeDocument(EditorTabWidget* tabWidget, int tab)
{
    auto editor = tabWidget->editor(tab);
    // The other view of a cloned document stays open on the same file.
    if (editor->linkedEditor() == nullptr) {
        unmonitorDocument(editor);
        m_savedFiles.remove(editor->filePath().toLocalFile());
    }

    // Silence ALL slots ever connected to this editor's signals, also outside of this class. Unlike a wildcard
    // disconnect(), this keeps destroyed() working: Qt emits it even for blocked objects, and others rely on it.
    editor->blockSignals(true);

    tabWidget->closeEditorTab(tab);
}

void DocEngine::monitorDocument(Editor* editor)
{ monitorDocument(editor->filePath().toLocalFile()); }

void DocEngine::unmonitorDocument(Editor* editor)
{ unmonitorDocument(editor->filePath().toLocalFile()); }

bool DocEngine::isMonitored(Editor* editor)
{ return m_fsWatcher->files().contains(editor->filePath().toLocalFile()); }

DocEngine::DecodedText DocEngine::decodeText(const QByteArray& contents)
{
    // Search for a BOM mark
    QTextCodec* bomCodec = QTextCodec::codecForUtfText(contents, nullptr);
    if (bomCodec != nullptr) {
        return decodeText(contents, bomCodec, true);
    }

    QTextCodec* utf16Codec = detectUtf16WithoutBom(contents);
    if (utf16Codec != nullptr) {
        return decodeText(contents, utf16Codec, false);
    }

    // Check for valid UTF-8 before asking uchardet: its statistical guess takes short UTF-8 text with
    // a few umlauts, such as "Ärger", for a single-byte encoding. ASCII is valid UTF-8 too (issue #904).
    QTextCodec* utf8Codec = QTextCodec::codecForName("UTF-8");
    QTextCodec::ConverterState state;
    // QTextCodec only takes an int length.
    const QString utf8Text = utf8Codec->toUnicode(contents.constData(), static_cast<int>(contents.size()), &state);
    if (state.invalidChars == 0 && state.remainingChars == 0) {
        DecodedText utf8Decoded;
        utf8Decoded.codec = utf8Codec;
        utf8Decoded.text = utf8Text;
        utf8Decoded.bom = false;

        return utf8Decoded;
    }

    // uchardet takes short files that mix UTF-8 with another encoding for a plain older one.
    QTextCodec* legacyCodec = detectLegacyCodec(contents);
    return decodeText(contents, isMixedUtf8(contents, *legacyCodec) ? utf8Codec : legacyCodec, false);
}

DocEngine::DecodedText DocEngine::decodeText(const QByteArray& contents, QTextCodec* codec, bool contentHasBOM)
{
    QTextCodec::ConverterState state;
    // QTextCodec only takes an int length.
    const QString text = codec->toUnicode(contents.constData(), static_cast<int>(contents.size()), &state);

    DecodedText ret;
    ret.bom = contentHasBOM;
    ret.codec = codec;
    ret.text = text;

    if (codec->mibEnum() == MIB_UTF_8 && (state.invalidChars > 0 || state.remainingChars > 0)) {
        const MixedUtf8Text mixed = decodeMixedUtf8(contents);
        ret.text = mixed.text;
        ret.strayEncoding = mixed.strayEncoding;
    }

    return ret;
}
