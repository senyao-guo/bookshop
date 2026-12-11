#include "ShortagePage.h"

#include "UiUtil.h"
#include "db/Dao.h"
#include "db/Database.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

ShortagePage::ShortagePage(Database& db, QWidget* parent)
    : QWidget(parent), db_(db)
{
    auto* refreshBtn = new QPushButton(QStringLiteral("刷新"));
    auto* addBtn = new QPushButton(QStringLiteral("登记缺书"));

    table_ = new QTableWidget;
    setupTable(table_, { QStringLiteral("编号"), QStringLiteral("书号"),
                         QStringLiteral("书名"), QStringLiteral("供应商"),
                         QStringLiteral("数量"), QStringLiteral("登记日期"),
                         QStringLiteral("来源"), QStringLiteral("状态") });

    auto* top = new QHBoxLayout;
    top->addWidget(refreshBtn);
    top->addWidget(addBtn);
    top->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(table_, 1);

    connect(refreshBtn, &QPushButton::clicked, this, &ShortagePage::refresh);
    connect(addBtn, &QPushButton::clicked, this, &ShortagePage::addShortage);
}

void ShortagePage::refresh()
{
    std::vector<ShortageRow> rows;
    if (!dao::listShortage(db_, rows))
    {
        showDbError(this, QStringLiteral("查询缺书失败"), db_);
        return;
    }

    QVector<QStringList> data;
    for (const auto& r : rows)
    {
        data.push_back({ QString::number(r.id), U8(r.bookNo), U8(r.bookTitle),
                         r.supplierName.empty() ? QStringLiteral("-") : U8(r.supplierName),
                         QString::number(r.quantity), U8(r.regDate),
                         U8(r.source), U8(r.status) });
    }
    fillTable(table_, data);
}

void ShortagePage::addShortage()
{
    bool ok = false;
    QString bookNo = QInputDialog::getText(this, QStringLiteral("登记缺书"),
                                          QStringLiteral("书号："), QLineEdit::Normal,
                                          currentCell(table_, 1), &ok);
    if (!ok || bookNo.trimmed().isEmpty())
        return;

    int qty = QInputDialog::getInt(this, QStringLiteral("登记缺书"),
                                   QStringLiteral("缺书数量："), 1, 1, 32000, 1, &ok);
    if (!ok)
        return;

    int supplierId = QInputDialog::getInt(this, QStringLiteral("登记缺书"),
                                          QStringLiteral("指定供应商编号（0 = 不指定）："),
                                          0, 0, 100000, 1, &ok);
    if (!ok)
        return;

    QString customer = QInputDialog::getText(this, QStringLiteral("登记缺书"),
                                             QStringLiteral("顾客编号（可空）："),
                                             QLineEdit::Normal, QString(), &ok);
    if (!ok)
        return;

    if (dao::addShortage(db_, ToU8(bookNo.trimmed()), qty, supplierId, ToU8(customer.trimmed())))
    {
        refresh();
        QMessageBox::information(this, QStringLiteral("成功"), QStringLiteral("缺书已登记。"));
        return;
    }

    if (db_.lastError().empty())
        QMessageBox::warning(this, QStringLiteral("登记失败"),
                             QStringLiteral("书号不存在，或这本书已有未解决的缺书记录。"));
    else
        showDbError(this, QStringLiteral("登记缺书失败"), db_);
}
