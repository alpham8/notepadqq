#include "include/mixedutf8.h"

#include <QList>
#include <QStringDecoder>
#include <QTextCodec>

#include <algorithm>
#include <array>
#include <limits>

#include <optional>

namespace {

/** Characters of a single-byte encoding for the bytes 80 to FF. */
using UpperHalf = std::array<QChar, 128>;

constexpr uchar kFirstNonAscii = 0x80;

/**
 * Stray bytes stand in the text as lone low surrogates until their encoding is known: byte 80 as U+DC80 and so on.
 * Valid UTF-8 never yields a low surrogate without a high one before it, so they cannot be confused with text.
 */
constexpr char16_t kStrayBase = 0xDC00;

/** How badly a character fits its neighbours; the encoding with the lowest sum over all stray bytes is chosen. */
constexpr int kUnusual = 1;
constexpr int kImplausible = 3;

/** Candidates in order of preference, for when they fit equally well. */
constexpr std::array kStrayEncodings = {"windows-1252", "MAC-CENTRALEUROPE", "macintosh"};

/** First byte above the control characters 80 to 9F, which many encodings have there. */
constexpr int kFirstPrintable = 0xA0;
/** Most bytes from A0 on without a character in an encoding that still counts as a single-byte one. */
constexpr int kMostUndefinedCharacters = 24;

/** Lead bytes of Syriac, Thaana and N'Ko; in older files they are far more likely "ß´" or the like. */
constexpr uchar kFirstRareScriptLead = 0xDC;
constexpr uchar kLastRareScriptLead = 0xDF;

/** Length of the valid UTF-8 sequence at a position; 0 if there is none. */
qsizetype utf8SequenceLength(const QByteArray& bytes, qsizetype position)
{
    const auto byteAt = [&bytes](qsizetype index) {
        return index < bytes.size() ? static_cast<uchar>(bytes.at(index)) : uchar{0};
    };
    const auto isContinuation = [&byteAt](qsizetype index) { return (byteAt(index) & 0xC0) == 0x80; };

    const uchar lead = byteAt(position);
    const uchar second = byteAt(position + 1);
    if (lead < kFirstNonAscii)
        return 1;
    if (lead < 0xC2 || lead > 0xF4 || !isContinuation(position + 1))
        return 0;
    if (lead < 0xE0)
        return 2;

    // The second byte rules out overlong forms, surrogates and code points above U+10FFFF.
    if ((lead == 0xE0 && second < 0xA0) || (lead == 0xED && second > 0x9F) || (lead == 0xF0 && second < 0x90) ||
        (lead == 0xF4 && second > 0x8F) || !isContinuation(position + 2))
        return 0;
    if (lead < 0xF0)
        return 3;
    return isContinuation(position + 3) ? 4 : 0;
}

/** Decodes the valid UTF-8 and puts a placeholder for every stray byte; see kStrayBase. */
QString decodeWithPlaceholders(const QByteArray& bytes, qsizetype start)
{
    // Keeps U+FEFF at the start of a part: the byte order mark of the file is skipped by the caller.
    QStringDecoder decoder(
        QStringDecoder::Utf8, QStringDecoder::Flag::Stateless | QStringDecoder::Flag::ConvertInitialBom);
    QString text;
    text.reserve(bytes.size() - start);
    qsizetype validStart = start;
    const auto appendValid = [&](qsizetype end) {
        if (end > validStart)
            text += decoder.decode(QByteArrayView(bytes).sliced(validStart, end - validStart));
    };

    for (qsizetype i = start; i < bytes.size();) {
        const qsizetype length = utf8SequenceLength(bytes, i);
        if (length > 0) {
            i += length;
            continue;
        }
        appendValid(i);
        text += QChar(static_cast<char16_t>(kStrayBase + static_cast<uchar>(bytes.at(i))));
        validStart = ++i;
    }
    appendValid(bytes.size());
    return text;
}

/** Whether the character at a position is the placeholder of a stray byte. */
bool isStray(const QString& text, qsizetype position)
{ return text.at(position).isLowSurrogate() && (position == 0 || !text.at(position - 1).isHighSurrogate()); }

/** The character at a position with stray bytes read in an encoding; a null character outside the text. */
QChar characterAt(const QString& text, qsizetype position, const UpperHalf& encoding)
{
    if (position < 0 || position >= text.size())
        return QChar();
    const QChar character = text.at(position);
    return isStray(text, position) ? encoding.at(character.unicode() - kStrayBase - kFirstNonAscii) : character;
}

/** Cost of a letter between its neighbours. */
int letterCost(QChar previous, QChar letter, QChar next)
{
    const bool breaksCase =
        (previous.isLower() && letter.isUpper()) || (letter.isLower() && next.isUpper() && previous.isLetter());
    if (breaksCase)
        return kImplausible;
    // Beyond Latin-1 are letters such as š, Ÿ and ą, which are rarer in the files in question than ä, é or ñ.
    return letter.unicode() > 0xFF ? kUnusual : 0;
}

/** Cost of a character that is no letter between its neighbours. */
int symbolCost(QChar previous, QChar symbol, QChar next)
{
    const bool isControl = symbol.category() == QChar::Other_Control || symbol.category() == QChar::Other_PrivateUse ||
                           symbol.category() == QChar::Other_NotAssigned || symbol == QChar::ReplacementCharacter;
    if (isControl)
        return kImplausible;

    switch (symbol.category()) {
    case QChar::Mark_NonSpacing:
    case QChar::Mark_SpacingCombining:
    case QChar::Mark_Enclosing:
    case QChar::Punctuation_Dash:
    case QChar::Punctuation_InitialQuote:
    case QChar::Punctuation_FinalQuote:
    case QChar::Punctuation_Open:
    case QChar::Separator_Space:
        return 0;
    default:
        break;
    }

    // "20°C", "und…" and "Qt™" are ordinary; "Gr§e" and "†ber" are not.
    constexpr QStringView kMayTouchLetters = u"°…•™®©¡¿";
    if (kMayTouchLetters.contains(symbol))
        return symbol == u'…' && next.isLetter() ? kUnusual : 0;
    return previous.isLetter() || next.isLetter() ? kImplausible : 0;
}

/** Cost of any character between its neighbours. */
int characterCost(QChar previous, QChar character, QChar next)
{ return character.isLetter() ? letterCost(previous, character, next) : symbolCost(previous, character, next); }

/** Sum of the costs of all stray bytes when read in an encoding. */
qint64 costOf(const QString& text, const UpperHalf& encoding)
{
    qint64 cost = 0;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (!isStray(text, i))
            continue;
        const QChar previous = characterAt(text, i - 1, encoding);
        const QChar character = characterAt(text, i, encoding);
        const QChar next = characterAt(text, i + 1, encoding);
        cost += characterCost(previous, character, next);
    }
    return cost;
}

/** The character of a single byte in an encoding; nothing if the byte has none on its own. */
std::optional<QChar> characterOf(const QTextCodec& codec, uchar byte)
{
    const char encoded = static_cast<char>(byte);
    QTextCodec::ConverterState state;
    const QString decoded = codec.toUnicode(&encoded, 1, &state);
    if (decoded.size() != 1 || decoded.at(0) == QChar::ReplacementCharacter || state.invalidChars > 0)
        return std::nullopt;
    return decoded.at(0);
}

/** Reads the characters of a single-byte encoding for the bytes 80 to FF. */
UpperHalf upperHalfOf(const QTextCodec& codec)
{
    UpperHalf characters;
    for (std::size_t i = 0; i < characters.size(); ++i) {
        const uchar byte = static_cast<uchar>(kFirstNonAscii + i);
        // A byte without a character becomes the Latin-1 character of the same value, so that it is not lost.
        characters.at(i) = characterOf(codec, byte).value_or(QChar(static_cast<char16_t>(byte)));
    }
    return characters;
}

/** Whether an encoding has one byte per character; the others have no character for most bytes from A0 on. */
bool isSingleByteEncoding(const QTextCodec& codec)
{
    int undefined = 0;
    for (int byte = kFirstPrintable; byte <= std::numeric_limits<uchar>::max(); ++byte)
        undefined += characterOf(codec, static_cast<uchar>(byte)).has_value() ? 0 : 1;
    return undefined <= kMostUndefinedCharacters;
}

} // namespace

MixedUtf8Text decodeMixedUtf8(const QByteArray& contents)
{
    constexpr QByteArrayView kUtf8Bom("\xEF\xBB\xBF");
    QString text = decodeWithPlaceholders(contents, contents.startsWith(kUtf8Bom) ? kUtf8Bom.size() : 0);

    QByteArray bestName;
    UpperHalf bestEncoding{};
    qint64 bestCost = std::numeric_limits<qint64>::max();
    for (const char* name : kStrayEncodings) {
        // Qt has the Mac encoding of Central Europe only when built with ICU.
        const QTextCodec* codec = QTextCodec::codecForName(name);
        if (codec == nullptr)
            continue;
        const UpperHalf encoding = upperHalfOf(*codec);
        const qint64 cost = costOf(text, encoding);
        if (cost < bestCost) {
            bestCost = cost;
            bestName = codec->name();
            bestEncoding = encoding;
        }
    }

    bool hasStrayBytes = false;
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (isStray(text, i)) {
            hasStrayBytes = true;
            text[i] = characterAt(text, i, bestEncoding);
        }
    }
    return {text, hasStrayBytes ? bestName : QByteArray()};
}

bool isMixedUtf8(const QByteArray& contents, const QTextCodec& guess)
{
    if (!isSingleByteEncoding(guess))
        return false;

    const UpperHalf encoding = upperHalfOf(guess);
    const auto guessedCharacterAt = [&](qsizetype index) {
        if (index < 0 || index >= contents.size())
            return QChar();
        const uchar byte = static_cast<uchar>(contents.at(index));
        return byte < kFirstNonAscii ? QChar(static_cast<char16_t>(byte)) : encoding.at(byte - kFirstNonAscii);
    };
    const auto makesNoSense = [&](qsizetype index) {
        return characterCost(guessedCharacterAt(index - 1), guessedCharacterAt(index), guessedCharacterAt(index + 1)) >=
               kImplausible;
    };

    qsizetype sequences = 0;
    qsizetype senseless = 0;
    for (qsizetype i = 0; i < contents.size();) {
        const qsizetype length = utf8SequenceLength(contents, i);
        const uchar lead = static_cast<uchar>(contents.at(i));
        const bool isRareScript = lead >= kFirstRareScriptLead && lead <= kLastRareScriptLead;
        if (length > 1 && !isRareScript) {
            ++sequences;
            bool hasSenselessCharacter = false;
            for (qsizetype j = i; j < i + length; ++j)
                hasSenselessCharacter = hasSenselessCharacter || makesNoSense(j);
            senseless += hasSenselessCharacter ? 1 : 0;
        }
        i += std::max<qsizetype>(1, length);
    }
    return senseless * 2 > sequences;
}
