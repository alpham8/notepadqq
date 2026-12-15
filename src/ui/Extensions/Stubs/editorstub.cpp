#include "include/Extensions/Stubs/editorstub.h"

#include <QJsonArray>

namespace Extensions {
namespace Stubs {

EditorStub::EditorStub(const QWeakPointer<QObject>& object, RuntimeSupport* rts)
    : Stub(object, rts)
{
}

EditorStub::EditorStub(QObject* object, RuntimeSupport* rts)
    : Stub(object, rts)
{
}

EditorStub::~EditorStub() {}

EditorNS::Editor* EditorStub::editor()
{ return static_cast<EditorNS::Editor*>(objectUnmanagedPtr()); }

NQQ_DEFINE_EXTENSION_METHOD(EditorStub, setValue, args)
{
    if (!(args.count() >= 1))
        return StubReturnValue(ErrorCode::INVALID_ARGUMENT_NUMBER);

    Q_ASSERT(args.count() >= 1);

    // A large file viewer is read-only; its editor page holds no text.
    if (!editor()->isLargeFileViewer())
        editor()->setValue(convertToString(args.at(0)));
    return StubReturnValue();
}

NQQ_DEFINE_EXTENSION_METHOD(EditorStub, value, )
{
    return StubReturnValue::later(editor()->valueP().then([](const QString& text) { return QJsonValue(text); }));
}

NQQ_DEFINE_EXTENSION_METHOD(EditorStub, isClean, )
{
    return StubReturnValue::later(editor()->isCleanP().then([](bool isClean) { return QJsonValue(isClean); }));
}

NQQ_DEFINE_EXTENSION_METHOD(EditorStub, markClean, )
{
    return StubReturnValue::later(editor()->markClean().then([]() { return QJsonValue(); }));
}

NQQ_DEFINE_EXTENSION_METHOD(EditorStub, markDirty, )
{
    return StubReturnValue::later(editor()->markDirty().then([]() { return QJsonValue(); }));
}

NQQ_DEFINE_EXTENSION_METHOD(EditorStub, getHistoryGeneration, )
{
    return StubReturnValue::later(
        editor()->getHistoryGeneration().then([](int generation) { return QJsonValue(generation); }));
}

NQQ_DEFINE_EXTENSION_METHOD(EditorStub, selectedTexts, )
{
    return StubReturnValue::later(editor()->selectedTexts().then(
        [](const QStringList& texts) { return QJsonValue(QJsonArray::fromStringList(texts)); }));
}

NQQ_DEFINE_EXTENSION_METHOD(EditorStub, setSelectionsText, args)
{
    if (!args.at(0).isArray())
        return StubReturnValue(ErrorCode::INVALID_ARGUMENT_TYPE);

    QStringList strList;
    QJsonArray jsonArr = args.at(0).toArray();
    for (int i = 0; i < jsonArr.count(); i++) {
        strList.append(convertToString(jsonArr.at(i)));
    }

    editor()->setSelectionsText(strList);
    return StubReturnValue();
}

} // namespace Stubs
} // namespace Extensions
