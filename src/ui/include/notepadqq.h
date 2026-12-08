/*
 *
 * This file is part of the Notepadqq text editor.
 *
 * Copyright(c) 2010 Notepadqq team.
 * http://notepadqq.sourceforge.net/
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifndef NOTEPADQQ_H
#define NOTEPADQQ_H

#include "include/mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QList>
#include <QObject>
#include <QProcessEnvironment>
#include <QString>
#include <QTranslator>
#include <QUrl>

#define POINTVERSION "2.2.0+git" // major.minor.revision

#define COPYRIGHT_YEAR "2026"

#define MIB_UTF_8 106
#define MIB_UTF_16BE 1013
#define MIB_UTF_16LE 1014
#define MIB_UTF_16 1015

/**
 * @brief Global information and utility functions.
 */
class Notepadqq : public QObject {
    Q_OBJECT
public:
    static Notepadqq& getInstance()
    {
        static Notepadqq instance;
        return instance;
    }

    static const QString version;
    static const QString contributorsUrl;
    static const QString website;
    static QString copyright();
    static QString appDataPath(QString fileName = QString());
    static QString editorPath();
    static QString extensionToolsPath();
    static QString nodejsPath();
    static QString npmPath();
    static QString fileNameFromUrl(const QUrl& url);
    static QSharedPointer<QCommandLineParser> getCommandLineArgumentsParser(const QStringList& arguments);

    static void showQtVersionWarning(bool showCheckBox, QWidget* parent = nullptr);

    static QString extensionsPath();

    static QList<QString> translations();

    /**
     * @brief Loads Qt's own translation of a language, for the texts Qt itself shows: standard buttons, file dialogs
     *        and the like. Notepadqq's own translation does not contain them.
     * @param translator Translator to load into; install it on the application if loading worked.
     * @param languageCode Language as two letters, for example "de".
     * @return false if Qt's translations for the language are not installed.
     */
    static bool loadQtTranslation(QTranslator* translator, const QString& languageCode);

    /**
     * @brief Print environment information for debugging purposes.
     */
    static void printEnvironmentInfo();

signals:
    void newWindow(MainWindow* window);

private:
    Notepadqq() {}
    Notepadqq(Notepadqq const&);      // Don't implement
    void operator=(Notepadqq const&); // Don't implement
};

#endif // NOTEPADQQ_H
