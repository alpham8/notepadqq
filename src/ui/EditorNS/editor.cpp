#include "include/EditorNS/editor.h"

#include "include/EditorNS/bannerbasicmessage.h"
#include "include/EditorNS/defer.h"
#include "include/EditorNS/editorpage.h"
#include "include/EditorNS/valueblocks.h"
#include "include/largefileview.h"
#include "include/notepadqq.h"
#include "include/nqqsettings.h"
#include "include/spellchecker.h"

#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QShowEvent>
#include <QTimer>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QWebChannel>
#include <QWebEngineSettings>

namespace EditorNS {

namespace {

// How long the editor page may take for a single request before it counts as hanging. It usually answers within
// milliseconds, but setting a very large text or a busy system can hold it up for many seconds.
constexpr std::chrono::seconds kEditorReplyTimeout{30};
// How long a request may wait for the page to load. Loading normally takes well under a second, but can take
// much longer on a busy system; this only bounds a page that never becomes ready.
constexpr std::chrono::minutes kEditorReadyTimeout{2};
// How many corrections the context menu offers for a misspelled word.
constexpr int kMaxSpellingSuggestions = 5;

QColor colorFromRgb(const QVariant& rgb)
{
    const QVariantList channels = rgb.toList();
    if (channels.size() != 3) {
        return QColor();
    }

    return QColor(channels[0].toInt(), channels[1].toInt(), channels[2].toInt());
}

} // namespace

std::deque<std::unique_ptr<Editor>> Editor::m_editorBuffer;

Editor::Editor(QWidget* parent)
    : QWidget(parent)
{
    QString themeName = NqqSettings::getInstance().Appearance.getColorScheme();

    fullConstructor(themeFromName(themeName), PageLoad::Immediately);
}

Editor::Editor(const Theme& theme, QWidget* parent)
    : QWidget(parent)
{ fullConstructor(theme, PageLoad::Immediately); }

Editor::Editor(PageLoad pageLoad, QWidget* parent)
    : QWidget(parent)
{ fullConstructor(themeFromName(NqqSettings::getInstance().Appearance.getColorScheme()), pageLoad); }

bool Editor::useMonaco()
{
    QString engine = NqqSettings::getInstance().General.getEditorEngine();
    if (engine == "monaco")
        return true;
    if (engine == "codemirror")
        return false;
#ifdef NQQ_USE_MONACO
    return true;
#else
    return false;
#endif
}

void Editor::fullConstructor(const Theme& theme, PageLoad pageLoad)
{
    m_asyncRequestTracker = new AsyncRequestTracker(this, kEditorReplyTimeout, kEditorReadyTimeout);
    m_jsToCppProxy = new JsToCppProxy(this);
    connect(m_jsToCppProxy, &JsToCppProxy::messageReceived, this, &Editor::on_proxyMessageReceived);

    m_webView = new CustomQWebView(this);

    QUrlQuery query;
    query.addQueryItem("themePath", theme.path);
    query.addQueryItem("themeName", theme.name);

    const bool monaco = useMonaco();
    if (monaco) {
        query.addQueryItem("engine", "monaco");
    }

    QString htmlFile =
        monaco ? QFileInfo(Notepadqq::editorPath()).absolutePath() + "/index_monaco.html" : Notepadqq::editorPath();

    m_pageUrl = QUrl("file://" + htmlFile);
    m_pageUrl.setQuery(query);
    m_webView->setPage(new EditorPage(m_pageUrl, m_webView));

    QWebChannel* channel = new QWebChannel(this);
    m_webView->page()->setWebChannel(channel);
    channel->registerObject(QStringLiteral("cpp_ui_driver"), m_jsToCppProxy);

    m_webView->page()->setBackgroundColor(qApp->palette().color(QPalette::Window));

    m_pageWatch = new EditorPageWatch(kEditorReadyTimeout, this);
    connect(m_webView, &QWebEngineView::loadStarted, m_pageWatch, &EditorPageWatch::pageLoading);
    connect(m_webView, &QWebEngineView::loadFinished, m_pageWatch, &EditorPageWatch::pageLoaded);
    connect(m_pageWatch, &EditorPageWatch::failed, this, &Editor::showPageFailedBanner);
    connect(m_pageWatch, &EditorPageWatch::recovered, this, &Editor::removePageFailedBanner);
    connect(m_webView->page(), &QWebEnginePage::renderProcessTerminated, this, &Editor::onRenderProcessTerminated);
    if (pageLoad == PageLoad::Immediately)
        loadPage();
    else
        m_deferredState = std::make_unique<DeferredPageState>();

    // To load the page in the background (http://stackoverflow.com/a/10520029):
    // (however, no noticeable improvement here on an i5, september 2014)
    // QString content = QString("<html><body onload='setTimeout(function() { window.location=\"%1\"; },
    // 1);'>Loading...</body></html>").arg("file://" + Notepadqq::editorPath());
    // m_webView->setContent(content.toUtf8());

    m_webView->pageAction(QWebEnginePage::InspectElement)->setVisible(false);

    // m_webView->page()->setLinkDelegationPolicy(QWebPage::DelegateAllLinks);

    QWebEngineSettings* pageSettings = m_webView->page()->settings();
#ifdef QT_DEBUG
// pageSettings->setAttribute(QWebEngineSettings::DeveloperExtrasEnabled, true);
#endif
    pageSettings->setAttribute(QWebEngineSettings::JavascriptCanAccessClipboard, true);

    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
    m_layout->addWidget(m_webView, 1);
    setLayout(m_layout);

    connect(m_webView, &CustomQWebView::mouseWheel, this, &Editor::mouseWheel);
    connect(m_webView, &CustomQWebView::urlsDropped, this, &Editor::urlsDropped);
    connect(m_webView, &CustomQWebView::gotFocus, this, &Editor::gotFocus);
    connect(m_webView, &CustomQWebView::contextMenuRequested, this, &Editor::showContextMenu);
    connect(m_webView, &CustomQWebView::keyPressed, this, &Editor::keyPressedInPage);
    connect(m_webView, &CustomQWebView::textCommitted, this, &Editor::textCommittedInPage);
    connect(&SpellChecker::shared(), &SpellChecker::personalDictionaryChanged, this, [this](const QString& word) {
        if (m_spellCheckEnabled)
            asyncSendMessageWithResultP("C_CMD_SET_SPELLING_RESULTS",
                QVariantMap{{"language", m_spellCheckLanguage}, {"correct", QVariantList{word}}});
    });
    setLanguage(nullptr);
}

void Editor::loadPage()
{ m_webView->setUrl(m_pageUrl); }

bool Editor::isPageDeferred() const
{ return m_deferredState != nullptr && !m_deferredPageRequested; }

void Editor::loadDeferredPage()
{
    if (!isPageDeferred())
        return;

    m_deferredPageRequested = true;
    for (const DeferredPageState::Command& command : m_deferredState->takeCommands())
        sendToPage(command.message, command.data);
    loadPage();
}

void Editor::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (!isLargeFileViewer())
        loadDeferredPage();
}

void Editor::showPageFailedBanner(EditorPageWatch::Failure failure)
{
    qWarning() << "The editor page failed:" << failure << m_webView->url().toString();
    if (m_pageFailedBanner)
        return;

    auto* banner = new BannerBasicMessage(this);
    banner->setObjectName("editorpagefailed");
    if (failure == EditorPageWatch::Failure::LoadFailed)
        banner->setMessage(tr("The editor could not be loaded."));
    else
        banner->setMessage(tr("The editor did not finish loading."));
    QPushButton* reload = banner->addButton(tr("Reload"));
    connect(reload, &QPushButton::clicked, this, &Editor::loadPage);

    insertBanner(banner);
    m_pageFailedBanner = banner;
}

void Editor::onRenderProcessTerminated(QWebEnginePage::RenderProcessTerminationStatus status, int)
{
    if (status == QWebEnginePage::NormalTerminationStatus)
        return;

    qWarning() << "The renderer of the editor page ended:" << status;
    m_rendererCrashed = true;
    m_loaded = false;
    if (m_crashBanner)
        return;

    auto* banner = new BannerBasicMessage(this);
    banner->setObjectName("editorcrashed");
    banner->setMessage(
        tr("The editor of this tab crashed. Reloading reads the file again from disk; changes that "
           "were not saved are lost."));
    QPushButton* reload = banner->addButton(tr("Reload"));
    connect(reload, &QPushButton::clicked, this, &Editor::reloadAfterCrash);

    insertBanner(banner);
    m_crashBanner = banner;
}

void Editor::reloadAfterCrash()
{
    if (m_crashBanner) {
        m_layout->removeWidget(m_crashBanner);
        m_crashBanner->deleteLater();
    }
    m_loaded = false;
    loadPage();
}

void Editor::removePageFailedBanner()
{
    if (!m_pageFailedBanner)
        return;

    m_layout->removeWidget(m_pageFailedBanner);
    m_pageFailedBanner->deleteLater();
}

Editor* Editor::takeNewEditor()
{
    static_assert(std::is_same_v<decltype(m_editorBuffer), std::deque<std::unique_ptr<Editor>>>,
        "The preload buffer must exclusively own unattached editors");
    if (m_editorBuffer.size() < 2)
        addEditorToBuffer(2 - static_cast<int>(m_editorBuffer.size()));

    std::unique_ptr<Editor> editor = std::move(m_editorBuffer.front());
    m_editorBuffer.pop_front();
    return editor.release();
}

void Editor::addEditorToBuffer(const int howMany)
{
    for (int i = 0; i < howMany; i++)
        m_editorBuffer.push_back(std::make_unique<Editor>());
}

void Editor::invalidateEditorBuffer()
{ m_editorBuffer.clear(); }

void Editor::on_proxyMessageReceived(QString msg, QVariant data)
{
    deferToObject(this, [this, msg, data] {
        emit messageReceived(msg, data);

        if (msg.startsWith("[ASYNC_REPLY]")) {
            const auto reply = resolveAsyncReply(*m_asyncRequestTracker, msg, data);
            if (reply)
                emit asyncReplyReceived(reply->id, reply->message, data);

        } else if (msg == "J_EVT_READY") {
            m_pageWatch->pageReady();
            m_loaded = true;
            m_deferredState.reset();
            if (m_rendererCrashed) {
                m_rendererCrashed = false;
                // setLanguage() skips the language the editor already has, but the new page has none yet.
                if (m_currentLanguage != nullptr)
                    asyncSendMessageWithResultP("C_CMD_SET_LANGUAGE",
                        m_currentLanguage->mime.isEmpty() ? m_currentLanguage->mode : m_currentLanguage->mime);
                emit pageRestoredAfterCrash();
            }
            notifyReadyAndFlushOneWayMessages(
                m_pendingOneWayMessages,
                [this] { emit editorReady(); },
                [this](const QString& message, const QVariant& payload) {
                    emit m_jsToCppProxy->messageReceivedByJs(message, payload);
                });
            m_deferringOneWayMessages = false;
        } else if (msg == "J_EVT_CONTENT_CHANGED")
            emit contentChanged();
        else if (msg == "J_EVT_CLEAN_CHANGED")
            emit cleanChanged(data.toBool());
        else if (msg == "J_EVT_CURSOR_ACTIVITY") {
            emit cursorActivity(data.toMap());
        } else if (msg == "J_EVT_DOCUMENT_INFO") {
            emit documentInfoRequested(data.toMap());
        } else if (msg == "J_EVT_THEME_COLORS") {
            const QVariantMap colors = data.toMap();
            emit themeColorsChanged({colorFromRgb(colors.value("background")),
                colorFromRgb(colors.value("foreground")),
                colorFromRgb(colors.value("selection")),
                colorFromRgb(colors.value("link"))});
        } else if (msg == "J_EVT_SHORTCUT") {
            emit shortcutPressed(QKeySequence::fromString(data.toString(), QKeySequence::PortableText));
        } else if (msg == "J_EVT_SPELL_CHECK_WORDS") {
            checkSpelling(data.toMap());
        } else if (msg == "J_EVT_CHANGES") {
            if (Editor* partner = m_linkedEditor.data())
                partner->asyncSendMessageWithResultP("C_CMD_APPLY_CHANGES", data);
            else if (m_collectingChanges)
                m_pendingChanges.append(data);
        }
    });
}

void Editor::setFocus()
{
    if (m_largeFileView != nullptr)
        m_largeFileView->setFocus();
    else
        m_webView->setFocus();
}

void Editor::clearFocus()
{ m_webView->clearFocus(); }

/**
 * Automatically converts local relative file names to absolute ones.
 */
void Editor::setFilePath(const QUrl& filename)
{
    QUrl old = m_filePath;
    QUrl newUrl = filename;

    if (newUrl.isLocalFile())
        newUrl = QUrl::fromLocalFile(QFileInfo(filename.toLocalFile()).absoluteFilePath());

    m_filePath = newUrl;
    emit fileNameChanged(old, newUrl);
    mirror([newUrl](Editor* partner) { partner->setFilePath(newUrl); });
}

/**
 * Always returns an absolute url.
 */
QUrl Editor::filePath() const
{ return m_filePath; }

QString Editor::tabName() const
{ return m_tabName; }

void Editor::setTabName(const QString& name)
{ m_tabName = name; }

QtPromise::QPromise<bool> Editor::isCleanP()
{
    return asyncSendMessageWithResultP("C_FUN_IS_CLEAN", QVariant(0)).then([](QVariant v) { return v.toBool(); });
}

QtPromise::QPromise<void> Editor::markClean()
{
    mirror([](Editor* partner) { partner->markClean(); });
    return asyncSendMessageWithResultP("C_CMD_MARK_CLEAN").then([]() {});
}

QtPromise::QPromise<void> Editor::markDirty()
{
    mirror([](Editor* partner) { partner->markDirty(); });
    return asyncSendMessageWithResultP("C_CMD_MARK_DIRTY").then([]() {});
}

QtPromise::QPromise<int> Editor::getHistoryGeneration()
{
    return asyncSendMessageWithResultP("C_FUN_GET_HISTORY_GENERATION").then([](QVariant v) { return v.toInt(); });
}

void Editor::setLanguage(const Language* lang)
{
    if (lang == nullptr) {
        lang = LanguageService::getInstance().lookupById("plaintext");
    }
    if (m_currentLanguage == lang) {
        return;
    }
    if (!m_customIndentationMode) {
        setIndentationMode(lang);
    }
    m_currentLanguage = lang;
    mirror([lang](Editor* partner) { partner->setLanguage(lang); });
    QPointer<Editor> self = this;
    asyncSendMessageWithResultP("C_CMD_SET_LANGUAGE", lang->mime.isEmpty() ? lang->mode : lang->mime).then([self]() {
        Editor* editor = self.data();
        if (editor != nullptr)
            emit editor->currentLanguageChanged(editor->m_currentLanguage->id, editor->m_currentLanguage->name);
    });
}

void Editor::setLanguage(const QString& language)
{
    auto& cache = LanguageService::getInstance();
    auto lang = cache.lookupById(language);
    if (lang != nullptr) {
        setLanguage(lang);
    }
}

void Editor::setLanguageFromFilePath(const QString& filePath)
{
    // filePath() is a URL; the path patterns need the path.
    const QUrl url(filePath);
    const QString path = url.isLocalFile() ? url.toLocalFile() : filePath;
    if (const Language* lang = LanguageService::getInstance().lookupByPath(path))
        setLanguage(lang);
}

void Editor::setLanguageFromFilePath()
{ setLanguageFromFilePath(filePath().toString()); }

QtPromise::QPromise<void> Editor::setIndentationMode(const Language* lang)
{
    const auto& s = NqqSettings::getInstance().Languages;
    const bool useDefaults = s.getUseDefaultSettings(lang->id);
    const auto& langId = useDefaults ? "default" : lang->id;

    return setIndentationMode(!s.getIndentWithSpaces(langId), s.getTabSize(langId));
}

QtPromise::QPromise<void> Editor::setIndentationMode(const bool useTabs, const int size)
{
    return asyncSendMessageWithResultP("C_CMD_SET_INDENTATION_MODE", QVariantMap{{"useTabs", useTabs}, {"size", size}})
        .then([]() {});
}

QtPromise::QPromise<IndentationMode> Editor::indentationModeP()
{
    return asyncSendMessageWithResultP("C_FUN_GET_INDENTATION_MODE").then([](QVariant result) {
        QVariantMap indent = result.toMap();
        IndentationMode out;
        out.useTabs = indent.value("useTabs", true).toBool();
        out.size = indent.value("size", 4).toInt();
        return out;
    });
}

void Editor::setCustomIndentationMode(const bool useTabs, const int size)
{
    m_customIndentationMode = true;
    setIndentationMode(useTabs, size);
}

void Editor::setCustomIndentationMode(const bool useTabs)
{
    m_customIndentationMode = true;
    setIndentationMode(useTabs, 0);
}

void Editor::clearCustomIndentationMode()
{
    m_customIndentationMode = false;
    setIndentationMode(getLanguage());
}

bool Editor::isUsingCustomIndentationMode() const
{ return m_customIndentationMode; }

void Editor::setSmartIndent(bool enabled)
{ asyncSendMessageWithResultP("C_CMD_SET_SMART_INDENT", enabled); }

QtPromise::QPromise<void> Editor::setValue(const QString& value)
{
    auto lang = LanguageService::getInstance().lookupByContent(value);
    if (lang != nullptr) {
        setLanguage(lang);
    }
    // A large text goes in blocks, so that no single message holds all of it; the page sets it with the last one.
    const QStringList blocks = splitIntoBlocks(value);
    for (qsizetype i = 0; i + 1 < blocks.size(); ++i)
        asyncSendMessageWithResultP("C_CMD_ADD_VALUE_BLOCK", blocks.at(i));
    return asyncSendMessageWithResultP("C_CMD_SET_VALUE", blocks.last()).then([]() {});
}

QtPromise::QPromise<QString> Editor::valueP()
{
    return asyncSendMessageWithResultP("C_FUN_GET_VALUE").then([](QVariant v) { return v.toString(); });
}

bool Editor::fileOnDiskChanged() const
{ return m_fileOnDiskChanged; }

void Editor::setFileOnDiskChanged(bool fileOnDiskChanged)
{ m_fileOnDiskChanged = fileOnDiskChanged; }

void Editor::sendMessage(const QString msg, const QVariant data)
{
#ifdef QT_DEBUG
    qDebug() << "Legacy message " << msg << " sent.";
#endif
    // A one-way message changes the page in ways the deferred state does not track.
    loadDeferredPage();
    sendOrQueueOneWayMessage(m_loaded && !m_deferringOneWayMessages,
        m_pendingOneWayMessages,
        msg,
        data,
        [this](const QString& message, const QVariant& payload) {
            emit m_jsToCppProxy->messageReceivedByJs(message, payload);
        });
}

void Editor::sendMessage(const QString msg)
{ sendMessage(msg, 0); }

unsigned int messageIdentifier = 0;

QtPromise::QPromise<QVariant> Editor::asyncSendMessageWithResultP(const QString msg, const QVariant data)
{
    if (m_deferredState == nullptr)
        return sendToPage(msg, data);

    // Until the page is ready, the deferred state keeps the commands and answers what it can. A page that has not
    // started loading yet gets the commands when it does; one that is loading gets them now.
    if (DeferredPageState::isCommand(msg)) {
        m_deferredState->record(msg, data);
        if (!m_deferredPageRequested)
            return QtPromise::QPromise<QVariant>::resolve(QVariant());
        m_deferredState->takeCommands();
        return sendToPage(msg, data);
    }
    if (const std::optional<QVariant> answer = m_deferredState->answer(msg))
        return QtPromise::QPromise<QVariant>::resolve(*answer);

    loadDeferredPage();
    return sendToPage(msg, data);
}

QtPromise::QPromise<QVariant> Editor::sendToPage(const QString& msg, const QVariant& data)
{
    unsigned int currentMsgIdentifier = ++messageIdentifier;
    QString message_id = "[ASYNC_REQUEST]" + msg + "[ID=" + QString::number(currentMsgIdentifier) + "]";

    EmitAsyncRequest emitRequest = [this, message_id, data] {
        emit m_jsToCppProxy->messageReceivedByJs(message_id, data);
    };
    DeferAsyncRequest deferRequest = [this](EmitAsyncRequest request) {
        return QObject::connect(this, &Editor::editorReady, this, [this, request = std::move(request)]() mutable {
            m_loaded = true;
            request();
        });
    };

    return registerPromiseAndSend(
        *m_asyncRequestTracker, currentMsgIdentifier, msg, m_loaded, std::move(emitRequest), std::move(deferRequest));
}

QtPromise::QPromise<QVariant> Editor::asyncSendMessageWithResultP(const QString msg)
{ return this->asyncSendMessageWithResultP(msg, 0); }

void Editor::setZoomFactor(const qreal& factor)
{
    qreal normFact = factor;
    if (normFact > 14)
        normFact = 14;
    else if (normFact < 0.10)
        normFact = 0.10;

    m_webView->setZoomFactor(normFact);
}

qreal Editor::zoomFactor() const
{ return m_webView->zoomFactor(); }

void Editor::setSelectionsText(const QStringList& texts, SelectMode mode)
{
    QVariantMap data{{"text", texts}};
    switch (mode) {
    case SelectMode::After:
        data.insert("select", "after");
        break;
    case SelectMode::Before:
        data.insert("select", "before");
        break;
    default:
        data.insert("select", "selected");
        break;
    }
    sendMessage("C_CMD_SET_SELECTIONS_TEXT", data);
}

void Editor::setSelectionsText(const QStringList& texts)
{ setSelectionsText(texts, SelectMode::After); }

void Editor::insertBanner(QWidget* banner)
{ m_layout->insertWidget(0, banner); }

void Editor::removeBanner(QWidget* banner)
{
    if (banner != m_webView && m_layout->indexOf(banner) >= 0) {
        m_layout->removeWidget(banner);
        emit bannerRemoved(banner);
    }
}

void Editor::removeBanner(QString objectName)
{
    for (auto&& banner : findChildren<QWidget*>(objectName)) {
        removeBanner(banner);
    }
}

void Editor::setLineWrap(const bool wrap)
{ asyncSendMessageWithResultP("C_CMD_SET_LINE_WRAP", wrap); }

void Editor::setEOLVisible(const bool showeol)
{ asyncSendMessageWithResultP("C_CMD_SHOW_END_OF_LINE", showeol); }

void Editor::setWhitespaceVisible(const bool showspace)
{ asyncSendMessageWithResultP("C_CMD_SHOW_WHITESPACE", showspace); }

void Editor::setIndentGuidesVisible(bool visible)
{ asyncSendMessageWithResultP("C_CMD_SHOW_INDENT_GUIDES", visible); }

void Editor::setWrapSymbolVisible(bool visible)
{ asyncSendMessageWithResultP("C_CMD_SHOW_WRAP_SYMBOL", visible); }

int Editor::maxLineLength() const
{ return m_maxLineLength; }

void Editor::setMaxLineLength(int columns)
{ m_maxLineLength = columns; }

void Editor::setColumnRulers(const QList<int>& columns)
{
    QVariantList list;
    for (int column : columns)
        list.append(column);
    asyncSendMessageWithResultP("C_CMD_SET_COLUMN_RULERS", list);
}

namespace {

/** Qt's modifier for the key CodeMirror calls "Ctrl": on macOS Qt reports the Control key as Meta. */
#ifdef Q_OS_MACOS
constexpr Qt::KeyboardModifier kCodeMirrorCtrlModifier = Qt::MetaModifier;
constexpr Qt::KeyboardModifier kCodeMirrorCmdModifier = Qt::ControlModifier;
#else
constexpr Qt::KeyboardModifier kCodeMirrorCtrlModifier = Qt::ControlModifier;
constexpr Qt::KeyboardModifier kCodeMirrorCmdModifier = Qt::MetaModifier;
#endif

/** Number of function keys CodeMirror names. */
constexpr int kFunctionKeyCount = 12;

/**
 * @brief CodeMirror's name of a key without modifiers.
 * @param key A Qt::Key.
 * @return The name, such as "U", "F5" or "PageDown"; empty for keys whose name depends on the keyboard layout.
 */
QString codeMirrorKeyName(int key)
{
    static const QHash<int, QString> kNamedKeys = {{Qt::Key_Up, "Up"},
        {Qt::Key_Down, "Down"},
        {Qt::Key_Left, "Left"},
        {Qt::Key_Right, "Right"},
        {Qt::Key_Home, "Home"},
        {Qt::Key_End, "End"},
        {Qt::Key_PageUp, "PageUp"},
        {Qt::Key_PageDown, "PageDown"},
        {Qt::Key_Insert, "Insert"},
        {Qt::Key_Delete, "Delete"},
        {Qt::Key_Backspace, "Backspace"},
        {Qt::Key_Tab, "Tab"},
        {Qt::Key_Return, "Enter"},
        {Qt::Key_Enter, "Enter"},
        {Qt::Key_Escape, "Esc"},
        {Qt::Key_Space, "Space"}};

    if ((key >= Qt::Key_A && key <= Qt::Key_Z) || (key >= Qt::Key_0 && key <= Qt::Key_9))
        return QString(QChar(key));
    if (key >= Qt::Key_F1 && key < Qt::Key_F1 + kFunctionKeyCount)
        return QStringLiteral("F%1").arg(key - Qt::Key_F1 + 1);
    return kNamedKeys.value(key);
}

/**
 * @brief CodeMirror's name of a key combination, such as "Shift-Ctrl-U".
 * @param combination Key and modifiers, as a QKeySequence holds them.
 * @return The name; empty if CodeMirror's name of the key depends on the keyboard layout.
 */
QString codeMirrorKeyName(QKeyCombination combination)
{
    QString name = codeMirrorKeyName(combination.key());
    if (name.isEmpty())
        return name;

    const Qt::KeyboardModifiers modifiers = combination.keyboardModifiers();
    if (modifiers.testFlag(Qt::ShiftModifier))
        name.prepend("Shift-");
    if (modifiers.testFlag(kCodeMirrorCmdModifier))
        name.prepend("Cmd-");
    if (modifiers.testFlag(kCodeMirrorCtrlModifier))
        name.prepend("Ctrl-");
    if (modifiers.testFlag(Qt::AltModifier))
        name.prepend("Alt-");
    return name;
}

} // namespace

void Editor::setForwardedShortcuts(const QList<QKeySequence>& shortcuts)
{
    QVariantMap keys;
    for (const QKeySequence& shortcut : shortcuts) {
        if (shortcut.count() != 1)
            continue;
        const QString name = codeMirrorKeyName(shortcut[0]);
        if (!name.isEmpty())
            keys.insert(name, shortcut.toString(QKeySequence::PortableText));
    }
    asyncSendMessageWithResultP("C_CMD_SET_FORWARDED_SHORTCUTS", keys);
}

void Editor::setMathEnabled(const bool enabled)
{ asyncSendMessageWithResultP("C_CMD_ENABLE_MATH", enabled); }

QtPromise::QPromise<QPair<int, int>> Editor::cursorPositionP()
{
    return asyncSendMessageWithResultP("C_FUN_GET_CURSOR").then([](QVariant v) {
        QList<QVariant> cursor = v.toList();
        return QPair<int, int>(cursor[0].toInt(), cursor[1].toInt());
    });
}

void Editor::requestDocumentInfo()
{ asyncSendMessageWithResultP("C_CMD_GET_DOCUMENT_INFO"); }

void Editor::setCursorPosition(const int line, const int column)
{ asyncSendMessageWithResultP("C_CMD_SET_CURSOR", QList<QVariant>{line, column}); }

void Editor::setCursorPosition(const QPair<int, int>& position)
{ setCursorPosition(position.first, position.second); }

void Editor::setCursorPosition(const Cursor& cursor)
{ setCursorPosition(cursor.line, cursor.column); }

void Editor::setSelection(qsizetype fromLine, qsizetype fromCol, qsizetype toLine, qsizetype toCol)
{
    QVariantList arg{fromLine, fromCol, toLine, toCol};
    asyncSendMessageWithResultP("C_CMD_SET_SELECTION", QVariant(arg));
}

QtPromise::QPromise<QPair<int, int>> Editor::scrollPositionP()
{
    return asyncSendMessageWithResultP("C_FUN_GET_SCROLL_POS").then([](QVariant v) {
        const QVariantList scroll = v.toList();
        if (scroll.size() < 2)
            return QPair<int, int>(0, 0);
        return QPair<int, int>(scroll[0].toInt(), scroll[1].toInt());
    });
}

void Editor::setScrollPosition(const int left, const int top)
{ asyncSendMessageWithResultP("C_CMD_SET_SCROLL_POS", QVariantList{left, top}); }

void Editor::setScrollPosition(const QPair<int, int>& position)
{ setScrollPosition(position.first, position.second); }

QtPromise::QPromise<QList<int>> Editor::bookmarksP()
{
    return asyncSendMessageWithResultP("C_FUN_GET_BOOKMARKS").then([](const QVariant& v) {
        QList<int> lines;
        const QVariantList answer = v.toList();
        for (const QVariant& line : answer)
            lines.append(line.toInt());
        return lines;
    });
}

void Editor::runBookmarkCommand(BookmarkCommand command)
{
    switch (command) {
    case BookmarkCommand::Toggle:
        asyncSendMessageWithResultP("C_CMD_TOGGLE_BOOKMARK");
        break;
    case BookmarkCommand::Next:
        asyncSendMessageWithResultP("C_CMD_NEXT_BOOKMARK");
        break;
    case BookmarkCommand::Previous:
        asyncSendMessageWithResultP("C_CMD_PREVIOUS_BOOKMARK");
        break;
    case BookmarkCommand::ClearAll:
        asyncSendMessageWithResultP("C_CMD_CLEAR_BOOKMARKS");
        break;
    }
}

QtPromise::QPromise<void> Editor::cloneFrom(Editor* original)
{
    setFilePath(original->filePath());
    m_codec = original->m_codec;
    m_bom = original->m_bom;
    m_endOfLineSequence = original->m_endOfLineSequence;
    setLanguage(original->getLanguage());
    setSpellCheck(original->m_spellCheckEnabled, original->m_spellCheckLanguage);

    // The page takes the text and starts reporting edits in one step. Its reports can arrive before the
    // continuation below runs, so the original keeps them until the two are linked.
    original->m_collectingChanges = true;
    QPointer<Editor> self = this;
    QPointer<Editor> source = original;
    return original->asyncSendMessageWithResultP("C_FUN_START_CHANGE_REPORTING")
        .then([self, source](const QVariant& value) {
            const QString text = value.toString();
            Editor* clone = self.data();
            Editor* origin = source.data();
            if (clone == nullptr || origin == nullptr)
                return QtPromise::QPromise<bool>::reject(0);
            clone->asyncSendMessageWithResultP("C_CMD_SET_VALUE", text);
            // Undoing the text the clone started with would empty both views.
            clone->asyncSendMessageWithResultP("C_CMD_CLEAR_HISTORY");
            link(origin, clone);
            return origin->isCleanP();
        })
        .then([self, source](bool isClean) {
            Editor* clone = self.data();
            Editor* origin = source.data();
            if (clone == nullptr || origin == nullptr)
                return QtPromise::QPromise<IndentationMode>::reject(0);
            // Only the clone's page needs the state; the original has it already.
            clone->asyncSendMessageWithResultP(isClean ? "C_CMD_MARK_CLEAN" : "C_CMD_MARK_DIRTY");
            return origin->indentationModeP();
        })
        .then([self, source](const IndentationMode& mode) {
            Editor* clone = self.data();
            Editor* origin = source.data();
            if (clone != nullptr && origin != nullptr && origin->isUsingCustomIndentationMode())
                clone->setCustomIndentationMode(mode.useTabs, mode.size);
        })
        .tapFail([source]() {
            Editor* origin = source.data();
            if (origin == nullptr || origin->m_linkedEditor)
                return;
            origin->m_collectingChanges = false;
            origin->m_pendingChanges.clear();
            origin->asyncSendMessageWithResultP("C_CMD_SET_CHANGE_REPORTING", false);
        });
}

Editor* Editor::linkedEditor() const
{ return m_linkedEditor.data(); }

bool Editor::isClone() const
{ return m_isClone && !m_linkedEditor.isNull(); }

void Editor::link(Editor* original, Editor* clone)
{
    original->m_linkedEditor = clone;
    clone->m_linkedEditor = original;
    clone->m_isClone = true;
    original->m_collectingChanges = false;
    for (const QVariant& changes : std::exchange(original->m_pendingChanges, {}))
        clone->asyncSendMessageWithResultP("C_CMD_APPLY_CHANGES", changes);
    original->asyncSendMessageWithResultP("C_CMD_SET_CHANGE_REPORTING", true);
    clone->asyncSendMessageWithResultP("C_CMD_SET_CHANGE_REPORTING", true);
    connect(original, &QObject::destroyed, clone, &Editor::unlink);
    connect(clone, &QObject::destroyed, original, &Editor::unlink);
}

void Editor::unlink()
{
    m_linkedEditor = nullptr;
    m_isClone = false;
    asyncSendMessageWithResultP("C_CMD_SET_CHANGE_REPORTING", false);
}

void Editor::mirror(const std::function<void(Editor*)>& apply)
{
    Editor* partner = m_linkedEditor.data();
    if (partner == nullptr || m_mirroring)
        return;
    partner->m_mirroring = true;
    apply(partner);
    partner->m_mirroring = false;
}

QtPromise::QPromise<QString> Editor::playMacroStepP(const QVariantMap& payload)
{
    return asyncSendMessageWithResultP("C_FUN_PLAY_KEY", payload).then([](const QVariant& v) { return v.toString(); });
}

bool Editor::hasPendingRequests() const
{ return m_asyncRequestTracker->pendingCount() > 0; }

void Editor::setSpellCheck(bool enabled, const QString& language)
{
    m_spellCheckEnabled = enabled;
    m_spellCheckLanguage = language;
    asyncSendMessageWithResultP("C_CMD_SET_SPELL_CHECK", QVariantMap{{"enabled", enabled}, {"language", language}});
}

bool Editor::isSpellCheckEnabled() const
{ return m_spellCheckEnabled; }

QString Editor::spellCheckLanguage() const
{ return m_spellCheckLanguage; }

QtPromise::QPromise<Editor::MisspelledWord> Editor::misspelledWordAtP(const QPointF& pagePoint)
{
    return asyncSendMessageWithResultP("C_FUN_GET_MISSPELLED_WORD_AT", QVariantList{pagePoint.x(), pagePoint.y()})
        .then([](const QVariant& v) {
            const QVariantMap answer = v.toMap();
            const QVariantList from = answer.value("from").toList();
            const QVariantList to = answer.value("to").toList();
            MisspelledWord word;
            if (from.size() < 2 || to.size() < 2)
                return word;
            word.word = answer.value("word").toString();
            word.fromLine = from[0].toInt();
            word.fromColumn = from[1].toInt();
            word.toLine = to[0].toInt();
            word.toColumn = to[1].toInt();
            return word;
        });
}

void Editor::replaceWord(const MisspelledWord& word, const QString& replacement)
{
    asyncSendMessageWithResultP(
        "C_CMD_REPLACE_RANGE", QVariantList{word.fromLine, word.fromColumn, word.toLine, word.toColumn, replacement});
}

void Editor::checkSpelling(const QVariantMap& request)
{
    const QString language = request.value("language").toString();
    const QVariantList words = request.value("words").toList();
    SpellChecker& checker = SpellChecker::shared();
    QVariantList misspelled;
    QVariantList correct;
    for (const QVariant& word : words) {
        const QString text = word.toString();
        if (checker.isCorrect(language, text))
            correct.append(text);
        else
            misspelled.append(text);
    }
    asyncSendMessageWithResultP("C_CMD_SET_SPELLING_RESULTS",
        QVariantMap{{"language", language}, {"misspelled", misspelled}, {"correct", correct}});
}

void Editor::showContextMenu(const QPoint& globalPos, const QPoint& pos)
{
    if (!m_spellCheckEnabled) {
        popupContextMenu(globalPos, MisspelledWord());
        return;
    }

    QPointer<Editor> self = this;
    misspelledWordAtP(QPointF(pos) / m_webView->zoomFactor())
        .then([self, globalPos](const MisspelledWord& word) {
            if (Editor* editor = self.data())
                editor->popupContextMenu(globalPos, word);
        })
        .fail([self, globalPos]() {
            if (Editor* editor = self.data())
                editor->popupContextMenu(globalPos, MisspelledWord());
        });
}

void Editor::popupContextMenu(const QPoint& globalPos, const MisspelledWord& word)
{
    QMenu* menu = m_webView->createStandardContextMenu();
    if (!word.word.isEmpty())
        addSpellingActions(menu, word);
    menu->popup(globalPos);
}

void Editor::addSpellingActions(QMenu* menu, const MisspelledWord& word)
{
    QAction* first = menu->actions().value(0);
    const QStringList suggestions =
        SpellChecker::shared().suggestions(m_spellCheckLanguage, word.word, kMaxSpellingSuggestions);
    for (const QString& suggestion : suggestions) {
        // An ampersand would otherwise mark a mnemonic.
        auto* action = new QAction(QString(suggestion).replace('&', QLatin1String("&&")), menu);
        connect(action, &QAction::triggered, this, [this, word, suggestion] { replaceWord(word, suggestion); });
        menu->insertAction(first, action);
    }
    if (suggestions.isEmpty()) {
        auto* none = new QAction(tr("No Suggestions"), menu);
        none->setEnabled(false);
        menu->insertAction(first, none);
    }

    auto* add =
        new QAction(tr("Add \"%1\" to Dictionary").arg(QString(word.word).replace('&', QLatin1String("&&"))), menu);
    connect(
        add, &QAction::triggered, this, [added = word.word] { SpellChecker::shared().addToPersonalDictionary(added); });
    menu->insertAction(first, add);
    menu->insertSeparator(first);
}

void Editor::setBookmarks(const QList<int>& lines)
{
    QVariantList data;
    for (const int line : lines)
        data.append(line);
    asyncSendMessageWithResultP("C_CMD_SET_BOOKMARKS", data);
}

QString Editor::endOfLineSequence() const
{ return m_endOfLineSequence; }

void Editor::setEndOfLineSequence(const QString& newLineSequence)
{
    m_endOfLineSequence = newLineSequence;
    mirror([newLineSequence](Editor* partner) { partner->setEndOfLineSequence(newLineSequence); });
}

void Editor::setFont(QString fontFamily, int fontSize, double lineHeight)
{
    QMap<QString, QVariant> tmap;
    tmap.insert("family", fontFamily == nullptr ? "" : fontFamily);
    tmap.insert("size", QString::number(fontSize));
    tmap.insert("lineHeight", QString::number(lineHeight, 'f', 2));
    asyncSendMessageWithResultP("C_CMD_SET_FONT", tmap);

    m_textFont = fontFamily.isEmpty() ? QFontDatabase::systemFont(QFontDatabase::FixedFont) : QFont(fontFamily);
    if (fontSize > 0)
        m_textFont.setPointSize(fontSize);
    if (m_largeFileView != nullptr)
        m_largeFileView->setTextFont(m_textFont);
}

bool Editor::openLargeFileViewer(const QString& path, QTextCodec* codec, qint64 skipBytes)
{
    LargeFileView* view = m_largeFileView != nullptr ? m_largeFileView : new LargeFileView(this);
    if (m_textFont != QFont())
        view->setTextFont(m_textFont);
    if (!view->open(path, codec, skipBytes)) {
        if (view != m_largeFileView)
            delete view;
        return false;
    }

    if (m_largeFileView == nullptr) {
        m_largeFileView = view;
        m_layout->addWidget(view, 1);
        connect(view, &LargeFileView::cursorPositionChanged, this, [this, view](qint64 line, qsizetype column) {
            const LargeFileDocument& document = view->document();
            emit cursorActivity({{"cursor", QVariantList{line, column}},
                {"selections", QVariantList{0, 0}},
                {"content", QVariantList{document.lineCount(), QFileInfo(document.path()).size()}}});
        });
        showLargeFileBanner(QFileInfo(path).size());
    }
    m_webView->hide();
    view->show();
    return true;
}

void Editor::showLargeFileBanner(qint64 fileSize)
{
    constexpr qint64 kMebibyte = 1024 * 1024;
    auto* banner = new BannerBasicMessage(this);
    banner->setObjectName("largefileviewer");
    banner->setMessage(
        tr("This file is %1 MiB large, so it is shown read-only. Opening it for editing loads all of it "
           "into memory.")
            .arg(fileSize / kMebibyte));
    QPushButton* edit = banner->addButton(tr("Open for Editing"));
    connect(edit, &QPushButton::clicked, this, &Editor::largeFileEditingRequested);
    insertBanner(banner);
    m_largeFileBanner = banner;
}

void Editor::closeLargeFileViewer()
{
    if (m_largeFileView == nullptr)
        return;
    // The window deletes a removed banner.
    removeBanner(m_largeFileBanner);
    m_largeFileBanner = nullptr;
    m_largeFileView->deleteLater();
    m_largeFileView = nullptr;
    m_webView->show();
    loadDeferredPage();
}

void Editor::showMixedEncodingBanner(const QByteArray& strayEncoding)
{
    if (m_mixedEncodingBanner)
        removeBanner(m_mixedEncodingBanner);
    if (strayEncoding.isEmpty())
        return;

    auto* banner = new BannerBasicMessage(this);
    banner->setObjectName("mixedencoding");
    banner->setMessage(
        tr("This file mixes UTF-8 with characters in another encoding (%1). Saving it converts all of it "
           "to UTF-8.")
            .arg(QString::fromLatin1(strayEncoding)));
    QPushButton* ok = banner->addButton(tr("OK"));
    // Queued: the window deletes a removed banner, and with it the button that is still handling the click.
    connect(ok, &QPushButton::clicked, this, [this] { removeBanner(m_mixedEncodingBanner); }, Qt::QueuedConnection);
    insertBanner(banner);
    m_mixedEncodingBanner = banner;
}

bool Editor::isLargeFileViewer() const
{ return m_largeFileView != nullptr; }

LargeFileView* Editor::largeFileView() const
{ return m_largeFileView; }

void Editor::setLargeFileViewerAllowed(bool allowed)
{ m_largeFileViewerAllowed = allowed; }

bool Editor::isLargeFileViewerAllowed() const
{ return m_largeFileViewerAllowed; }

void Editor::setLineNumbersVisible(bool visible)
{ asyncSendMessageWithResultP("C_CMD_SET_LINE_NUMBERS_VISIBLE", visible); }

QTextCodec* Editor::codec() const
{ return m_codec; }

void Editor::setCodec(QTextCodec* codec)
{
    m_codec = codec;
    mirror([codec](Editor* partner) { partner->setCodec(codec); });
}

bool Editor::bom() const
{ return m_bom; }

void Editor::setBom(bool bom)
{
    m_bom = bom;
    mirror([bom](Editor* partner) { partner->setBom(bom); });
}

Editor::Theme Editor::themeFromName(QString name)
{
    if (name == "default" || name.isEmpty())
        return Theme();

    if (useMonaco()) {
        return Theme(name, "");
    }

    QFileInfo editorPath(Notepadqq::editorPath());
    QDir bundledThemesDir(editorPath.absolutePath() + "/libs/codemirror/theme/");

    if (bundledThemesDir.exists(name + ".css"))
        return Theme(name, bundledThemesDir.filePath(name + ".css"));

    return Theme();
}

QList<Editor::Theme> Editor::themes()
{
    auto editorPath = QFileInfo(Notepadqq::editorPath());

    if (useMonaco()) {
        QList<Theme> out;
        out.append(Theme("vs", ""));
        out.append(Theme("vs-dark", ""));
        out.append(Theme("hc-black", ""));
        out.append(Theme("hc-light", ""));

        QDir addonThemesDir(editorPath.absolutePath() + "/libs/monaco-addons/themes/", "*.js");
        for (auto&& theme : addonThemesDir.entryInfoList()) {
            const QString name = theme.completeBaseName();
            if (name != "_all") {
                out.append(Theme(name, ""));
            }
        }
        return out;
    }

    QDir bundledThemesDir(editorPath.absolutePath() + "/libs/codemirror/theme/", "*.css");

    QList<Theme> out;
    for (auto&& theme : bundledThemesDir.entryInfoList()) {
        // Not a theme of its own: CodeMirror's addition to "ambiance" for small screens, without any colours.
        if (theme.completeBaseName() == "ambiance-mobile")
            continue;
        out.append(Theme(theme.completeBaseName(), theme.filePath()));
    }
    return out;
}

void Editor::setTheme(Theme theme)
{ sendMessage("C_CMD_SET_THEME", QVariantMap{{"name", theme.name}, {"path", theme.path}}); }

QtPromise::QPromise<QList<Selection>> Editor::selectionsP()
{
    return asyncSendMessageWithResultP("C_FUN_GET_SELECTIONS").then([](QVariant v) {
        QList<Selection> out;
        for (const QVariant& selection : v.toList()) {
            const QVariantMap selMap = selection.toMap();
            const QVariantMap from = selMap.value("anchor").toMap();
            const QVariantMap to = selMap.value("head").toMap();

            Selection sel;
            sel.from.line = from.value("line").toInt();
            sel.from.column = from.value("ch").toInt();
            sel.to.line = to.value("line").toInt();
            sel.to.column = to.value("ch").toInt();
            out.append(sel);
        }
        return out;
    });
}

QtPromise::QPromise<QStringList> Editor::selectedTexts()
{
    return asyncSendMessageWithResultP("C_FUN_GET_SELECTIONS_TEXT").then([](QVariant text) {
        return text.toStringList();
    });
}

void Editor::setOverwrite(bool overwrite)
{ asyncSendMessageWithResultP("C_CMD_SET_OVERWRITE", overwrite); }

void Editor::setTabsVisible(bool visible)
{ asyncSendMessageWithResultP("C_CMD_SET_TABS_VISIBLE", visible); }

QtPromise::QPromise<std::pair<IndentationMode, bool>> Editor::detectDocumentIndentation()
{
    return asyncSendMessageWithResultP("C_FUN_DETECT_INDENTATION_MODE").then([](QVariant result) {
        QVariantMap indent = result.toMap();
        IndentationMode out;

        bool found = indent.value("found", false).toBool();

        if (found) {
            out.useTabs = indent.value("useTabs", true).toBool();
            out.size = indent.value("size", 4).toInt();
        }

        return std::make_pair(out, found);
    });
}

QtPromise::QPromise<QByteArray> Editor::printToPdf(const QPageLayout& pageLayout)
{
    // 1. Set theme to default because dark themes would force the printer to color the entire
    //    document in the background color. Default theme has white background.
    // 2. Set WebView's bg-color to white to prevent visual artifacts when printing less than one page.
    // 3. Set C_CMD_DISPLAY_PRINT_STYLE to hide UI elements like the gutter.
    const QColor prevBackgroundColor = m_webView->page()->backgroundColor();
    const QString prevStylesheet = m_webView->styleSheet();

    this->setLineWrap(true);
    setTheme(themeFromName("default"));
    m_webView->page()->setBackgroundColor(Qt::transparent);
    m_webView->setStyleSheet("background-color: white");

    // The editor may be closed while it prints; every step checks that it still exists.
    QPointer<Editor> self = this;
    return asyncSendMessageWithResultP("C_CMD_DISPLAY_PRINT_STYLE")
        .then([self, pageLayout, prevBackgroundColor, prevStylesheet]() {
            if (!self)
                return QtPromise::QPromise<QByteArray>::reject(QByteArray());

            return QtPromise::QPromise<QByteArray>([self, pageLayout, prevBackgroundColor, prevStylesheet](
                                                       const QtPromise::QPromiseResolve<QByteArray>& resolve,
                                                       const QtPromise::QPromiseReject<QByteArray>& reject) {
                self->m_webView->page()->printToPdf(
                    [self, resolve, reject, prevBackgroundColor, prevStylesheet](const QByteArray& data) {
                        if (self)
                            self->restoreAfterPrinting(prevBackgroundColor, prevStylesheet);

                        if (data.isEmpty() || data.isNull()) {
                            reject(QByteArray());
                        } else {
                            resolve(data);
                        }
                    },
                    pageLayout);
            });
        });
}

void Editor::restoreAfterPrinting(const QColor& backgroundColor, const QString& styleSheet)
{
    QPointer<Editor> self = this;
    QTimer::singleShot(0, this, [self, backgroundColor, styleSheet]() {
        if (!self)
            return;
        self->asyncSendMessageWithResultP("C_CMD_DISPLAY_NORMAL_STYLE").then([self, backgroundColor, styleSheet]() {
            if (!self)
                return;
            self->m_webView->setStyleSheet(styleSheet);
            self->m_webView->page()->setBackgroundColor(backgroundColor);
            self->setTheme(themeFromName(NqqSettings::getInstance().Appearance.getColorScheme()));
            self->setLineWrap(NqqSettings::getInstance().General.getWordWrap());
        });
    });
}

QtPromise::QPromise<QString> Editor::getCurrentWord()
{
    return asyncSendMessageWithResultP("C_FUN_GET_CURRENT_WORD").then([](QVariant v) { return v.toString(); });
}

QtPromise::QPromise<int> Editor::lineCount()
{
    return asyncSendMessageWithResultP("C_FUN_GET_LINE_COUNT").then([](QVariant v) { return v.toInt(); });
}
} // namespace EditorNS
