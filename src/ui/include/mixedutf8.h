#ifndef MIXEDUTF8_H
#define MIXEDUTF8_H

#include <QByteArray>
#include <QString>

class QTextCodec;

/** The text of a file that mixes UTF-8 with bytes of an older encoding; see decodeMixedUtf8(). */
struct MixedUtf8Text {
    QString text;             ///< The whole text, without a byte order mark.
    QByteArray strayEncoding; ///< Qt's name of the encoding the stray bytes were read with; empty if there are none.
};

/**
 * @brief Decodes text that is UTF-8 except for single bytes of an older encoding.
 *
 * Notepadqq up to 2.1.1 wrote such files: it took a UTF-8 file with a few umlauts for MAC-CENTRALEUROPE and saved the
 * umlauts typed afterwards in that encoding. Decoding them as UTF-8 turns every such byte into U+FFFD, and saving
 * then loses it.
 *
 * Every valid UTF-8 sequence is kept. The remaining bytes are all read with one encoding, windows-1252,
 * MAC-CENTRALEUROPE or Mac Roman: the one whose characters fit best between their neighbours. Byte 9F in "f?r", for
 * example, is "Ÿ" in the first and "ü" in the others.
 *
 * @param contents Complete content of the file; a UTF-8 byte order mark at the start is skipped.
 * @return The text; it never contains U+FFFD for a byte of the file.
 */
MixedUtf8Text decodeMixedUtf8(const QByteArray& contents);

/**
 * @brief Whether content that is not valid UTF-8 is UTF-8 mixed with another encoding, rather than a file in the older
 *        encoding that was guessed for it.
 *
 * Files in older encodings contain valid UTF-8 sequences by chance, but there they are ordinary text, such as "Лё" in
 * windows-1251. In a mixed file they make no sense in the older encoding, such as "rÃ¤s" for "räs".
 *
 * @param contents Complete content of the file, not valid as UTF-8.
 * @param guess The encoding guessed for it. For one with several bytes per character the answer is always false.
 * @return True if most of the UTF-8 sequences make no sense in the guessed encoding.
 */
bool isMixedUtf8(const QByteArray& contents, const QTextCodec& guess);

#endif // MIXEDUTF8_H
