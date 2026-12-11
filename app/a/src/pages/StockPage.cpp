#include "StockPage.h"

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

StockPage::StockPage(Database& db, QWidget* parent)
    : QWidget(parent), db_(db)
{
    auto* refreshBtn = new QPushButton(QStringLiteral("刷新预警"));
    auto* inBtn = new QPushButton(QStringLiteral("图书入库"));
    auto* adjustBtn = new QPushButton(QStringLiteral("盘点调整"));
    auto* checkBtn = new QPushButton(QStringLiteral("全库检查下限"));

    table_ = new QTableWidget;
    setupTable(table_, { QStringLiteral("书号"), QStringLiteral("书名"),
                         QStringLiteral("库存"), QStringLiteral("最低存书量"),
                         QStringLiteral("建议补货") });

    auto* top = new QHBoxLayout;
    top->addWidget(refreshBtn);
    top->addWidget(inBtn);
    top->addWidget(adjustBtn);
    top->addWidget(checkBtn);
    top->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(table_, 1);

    connect(refreshBtn, &QPushButton::clicked, this, &StockPage::refresh);
    connect(inBtn, &QPushButton::clicked, this, &StockPage::stockIn);
    connect(adjustBtn, &QPushButton::clicked, this, &StockPage::adjustStock);
    connect(checkBtn, &QPushButton::clicked, this, &StockPage::checkMinStock);
}

void StockPage::refresh()
{
    std::vector<LowStockRow> rows;
    if (!dao::listLowStock(db_, rows))
    {
        showDbError(this, QStringLiteral("查询低库存失败"), db_);
        return;
    }

    QVector<QStringList> data;
    for (const auto& r : rows)
        data.push_back({ U8(r.bookNo), U8(r.title), QString::number(r.stock),
                         QString::number(r.minStock), QString::number(r.needQty) });
    fillTable(table_, data);
}

void StockPage::stockIn()
{
    bool ok = false;
    QString bookNo = QInputDialog::getText(this, QStringLiteral("图书入库"),
                                          QStringLiteral("书号："), QLineEdit::Normal,
                                          currentCell(table_, 0), &ok);
    if (!ok || bookNo.trimmed().isEmpty())
        return;

    int qty = QInputDialog::getInt(this, QStringLiteral("图书入库"),
                                   QStringLiteral("入库数量："), 1, 1, 100000, 1, &ok);
    if (!ok)
        return;

    long long stock = 0;
    if (!dao::stockIn(db_, ToU8(bookNo.trimmed()), qty, stock))
    {
        showDbError(this, QStringLiteral("入库失败"), db_);
        return;
    }

    refresh();
    QMessageBox::information(this, QStringLiteral("成功"),
                             QStringLiteral("入库 %1 本，当前库存 %2。\n"
                                            "该书的未解决缺书记录已自动标为“已解决”。")
                                 .arg(qty)
                                 .arg(stock));
}

void StockPage::adjustStock()
{
    bool ok = false;
    QString bookNo = QInputDialog::getText(this, QStringLiteral("盘点调整"),
                                          QStringLiteral("书号："), QLineEdit::Normal,
                                          currentCell(table_, 0), &ok);
    if (!ok || bookNo.trimmed().isEmpty())
        return;

    int qty = QInputDialog::getInt(this, QStringLiteral("盘点调整"),
                                   QStringLiteral("实际库存（绝对值）："), 0, 0, 1000000, 1, &ok);
    if (!ok)
        return;

    std::string msg;
    if (!dao::stockAdjust(db_, ToU8(bookNo.trimmed()), qty, msg))
    {
        showDbError(this, QStringLiteral("盘点调整失败"), db_);
        return;
    }

    refresh();
    QMessageBox::information(this, QStringLiteral("成功"), U8(msg));
}

void StockPage::checkMinStock()
{
    if (!dao::checkMinStock(db_))
    {
        showDbError(this, QStringLiteral("检查最低存书量失败"), db_);
        return;
    }

    refresh();
    QMessageBox::information(this, QStringLiteral("完成"),
                             QStringLiteral("已检查全库，新产生的缺书可在“缺书登记”页查看。"));
}
