#include "include/columnrulers.h"

#include <QStringList>

namespace ColumnRulers {

QList<int> parse(const QString& text)
{
    QList<int> columns;
    for (const QString& part : text.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        bool isNumber = false;
        const int column = part.trimmed().toInt(&isNumber);
        if (isNumber && column >= 1 && column <= kMaxColumn && !columns.contains(column))
            columns.append(column);
    }
    return columns;
}

QString format(const QList<int>& columns)
{
    QStringList parts;
    for (int column : columns)
        parts.append(QString::number(column));
    return parts.join(QStringLiteral(", "));
}

} // namespace ColumnRulers
