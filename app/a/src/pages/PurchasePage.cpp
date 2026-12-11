#include "PurchasePage.h"

#include "UiUtil.h"
#include "db/Dao.h"
#include "db/Database.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>

PurchasePage::PurchasePage(Database& db, QWidget* parent)
    : QWidget(parent), db_(db)
{
    auto* refreshBtn = new QPushButton(QStringLiteral("刷新"));
    auto* genBtn = new QPushButton(QStringLiteral("生成采购单"));
    auto* recvBtn = new QPushButton(QStringLiteral("采购到货"));
    auto* itemBtn = new QPushButton(QStringLiteral("查看明细"));

    table_ = new QTableWidget;
    setupTable(table_, { QStringLiteral("采购单号"), QStringLiteral("供应商"),
                         QStringLiteral("采购日期"), QStringLiteral("状态"),
                         QStringLiteral("金额") });

    auto* top = new QHBoxLayout;
    top->addWidget(refreshBtn);
    top->addWidget(genBtn);
    top->addWidget(recvBtn);
    top->addWidget(itemBtn);
    top->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(table_, 1);

    connect(refreshBtn, &QPushButton::clicked, this, &PurchasePage::refresh);
    connect(genBtn, &QPushButton::clicked, this, &PurchasePage::generate);
    connect(recvBtn, &QPushButton::clicked, this, &PurchasePage::receive);
    connect(itemBtn, &QPushButton::clicked, this, &PurchasePage::showItems);
    connect(table_, &QTableWidget::doubleClicked, this, &PurchasePage::showItems);
}

void PurchasePage::refresh()
{
    std::vector<PurchaseOrderRow> rows;
    if (!dao::listPurchaseOrders(db_, rows))
    {
        showDbError(this, QStringLiteral("查询采购单失败"), db_);
        return;
    }

    QVector<QStringList> data;
    for (const auto& r : rows)
        data.push_back({ U8(r.poNo), U8(r.supplierName), U8(r.orderDate),
                         U8(r.status), U8(r.totalAmount) });
    fillTable(table_, data);
}

void PurchasePage::generate()
{
    std::vector<SupplierRow> suppliers;
    if (!dao::listSuppliers(db_, suppliers) || suppliers.empty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("还没有供应商。"));
        return;
    }

    QStringList names;
    for (const auto& s : suppliers)
        names << QStringLiteral("%1 - %2").arg(s.id).arg(U8(s.name));

    bool ok = false;
    QString chosen = QInputDialog::getItem(this, QStringLiteral("生成采购单"),
                                           QStringLiteral("选择供应商："), names, 0, false, &ok);
    if (!ok)
        return;

    int index = names.indexOf(chosen);
    int supplierId = suppliers[(size_t)index].id;

    std::string poNo;
    if (!dao::generatePurchase(db_, supplierId, poNo))
    {
        showDbError(this, QStringLiteral("生成采购单失败"), db_);
        return;
    }

    refresh();
    QMessageBox::information(this, QStringLiteral("成功"),
                             QStringLiteral("已生成采购单：") + U8(poNo));
}

void PurchasePage::receive()
{
    QString poNo = currentCell(table_, 0);
    if (poNo.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("先选中一张采购单。"));
        return;
    }

    if (QMessageBox::question(this, QStringLiteral("确认到货"),
                              QStringLiteral("确认采购单 %1 已到货并入库？").arg(poNo),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    std::string msg;
    if (!dao::receivePurchase(db_, ToU8(poNo), msg))
    {
        showDbError(this, QStringLiteral("到货处理失败"), db_);
        return;
    }

    refresh();
    QMessageBox::information(this, QStringLiteral("成功"), U8(msg));
}

void PurchasePage::showItems()
{
    QString poNo = currentCell(table_, 0);
    if (poNo.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("先选中一张采购单。"));
        return;
    }

    std::vector<PurchaseItemRow> rows;
    if (!dao::listPurchaseItems(db_, ToU8(poNo), rows))
    {
        showDbError(this, QStringLiteral("查询采购明细失败"), db_);
        return;
    }

    if (rows.empty())
    {
        QMessageBox::information(this, QStringLiteral("采购明细"),
                                 QStringLiteral("这张采购单没有明细。"));
        return;
    }

    QString text;
    for (const auto& r : rows)
    {
        text += QStringLiteral("%1  %2\n     %3 本 × %4 = %5\n")
                    .arg(U8(r.bookNo), U8(r.title))
                    .arg(r.quantity)
                    .arg(U8(r.purchasePrice), U8(r.amount));
    }

    QMessageBox::information(this, QStringLiteral("采购明细 %1").arg(poNo), text);
}
