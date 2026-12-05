#ifndef _NQQRUN_H_
#define _NQQRUN_H_

#include "include/nqqsettings.h"

#include <QDialog>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QStyledItemDelegate>
#include <QTableWidget>

namespace NqqRun {
class RunPreferences : public QDialog {
    Q_OBJECT

private:
    NqqSettings& m_settings;
    QTableWidget* m_commands;

public:
    RunPreferences(QWidget* parent = nullptr, Qt::WindowFlags f = Qt::Widget);
    ~RunPreferences();

private slots:
    void slotRemove();
    void slotOk();
    void slotInitCell(int row, int column);
};

class RunDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    RunDelegate(QObject* parent = nullptr);
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    bool editorEvent(QEvent* event,
        QAbstractItemModel* model,
        const QStyleOptionViewItem& option,
        const QModelIndex& index) override;

private:
    QIcon openIcon;
    QIcon rmIcon;

signals:
    void needsRemoval();
};

class RunDialog : public QDialog {
    Q_OBJECT
private:
    NqqSettings& m_settings;
    QLabel* m_status;
    QLineEdit* m_command;
    bool m_saved;

public:
    RunDialog(QWidget* parent = nullptr, Qt::WindowFlags f = Qt::Widget);
    ~RunDialog();
    QString getCommandInput();
    bool saved();
    static QStringList parseCommandString(QString cmd);

    /**
     * @brief Splits a run command into program and arguments, then fills in the placeholders.
     *
     * Placeholders are replaced inside each argument after splitting, in a single pass. A value with spaces
     * or quotes, such as a file name, therefore always stays one argument and can neither add arguments nor
     * introduce further placeholders.
     *
     * @param command Command as configured by the user, e.g. "gedit %path%".
     * @param placeholders Placeholder including the percent signs (e.g. "%path%") mapped to its value.
     *                     Placeholders without an entry stay in the argument as typed.
     * @return Program followed by its arguments; empty if the command is empty.
     */
    static QStringList expandCommand(const QString& command, const QHash<QString, QString>& placeholders);

private slots:
    void slotSave();
    void slotHideStatus();
};

}; // namespace NqqRun
#endif
