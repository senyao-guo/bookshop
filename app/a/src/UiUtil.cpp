#include "UiUtil.h"

#include "db/Database.h"

#include <QHeaderView>
#include <QMessageBox>
#include <QTableWidget>
#include <QTableWidgetItem>

QString U8(const std::string& s)
{
    return QString::fromUtf8(s.c_str());
}

std::string ToU8(const QString& s)
{
    QByteArray a = s.toUtf8();
    return std::string(a.constData(), (size_t)a.size());
}

void setupTable(QTableWidget* table, const QStringList& headers)
{
    table->clear();
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
}

void fillTable(QTableWidget* table, const QVector<QStringList>& rows)
{
    table->setRowCount(rows.size());
    for (int r = 0; r < rows.size(); ++r)
    {
        const QStringList& row = rows[r];
        for (int c = 0; c < table->columnCount(); ++c)
        {
            QString text = c < row.size() ? row[c] : QString();
            table->setItem(r, c, new QTableWidgetItem(text));
        }
    }
}

void showDbError(QWidget* parent, const QString& action, Database& db)
{
    QString detail = U8(db.lastError());
    if (detail.isEmpty())
        detail = QStringLiteral("未知错误");
    QMessageBox::warning(parent, action, detail);
}

QString currentCell(QTableWidget* table, int column)
{
    int row = table->currentRow();
    if (row < 0 || column < 0 || column >= table->columnCount())
        return QString();

    QTableWidgetItem* item = table->item(row, column);
    return item ? item->text() : QString();
}
