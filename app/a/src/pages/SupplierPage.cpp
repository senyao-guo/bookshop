#include "SupplierPage.h"

#include "UiUtil.h"
#include "db/Dao.h"
#include "db/Database.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace
{
    class SupplierFormDialog : public QDialog
    {
    public:
        SupplierFormDialog(const SupplierRow* existing, QWidget* parent)
            : QDialog(parent), editing_(existing != nullptr)
        {
            setWindowTitle(editing_ ? QStringLiteral("修改供应商") : QStringLiteral("新增供应商"));
            setMinimumWidth(400);

            nameEdit_ = new QLineEdit;
            contactEdit_ = new QLineEdit;
            phoneEdit_ = new QLineEdit;
            emailEdit_ = new QLineEdit;
            addrEdit_ = new QLineEdit;

            if (existing != nullptr)
            {
                nameEdit_->setText(U8(existing->name));
                contactEdit_->setText(U8(existing->contact));
                phoneEdit_->setText(U8(existing->phone));
                emailEdit_->setText(U8(existing->email));
                addrEdit_->setText(U8(existing->address));
            }

            auto* form = new QFormLayout;
            form->addRow(QStringLiteral("名称："), nameEdit_);
            form->addRow(QStringLiteral("联系人："), contactEdit_);
            form->addRow(QStringLiteral("电话："), phoneEdit_);
            form->addRow(QStringLiteral("邮箱："), emailEdit_);
            form->addRow(QStringLiteral("地址："), addrEdit_);

            auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
            buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("保存"));
            buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
            connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
            connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

            auto* layout = new QVBoxLayout(this);
            layout->addLayout(form);
            layout->addWidget(buttons);
        }

        SupplierRow value() const
        {
            SupplierRow s;
            s.name = ToU8(nameEdit_->text().trimmed());
            s.contact = ToU8(contactEdit_->text().trimmed());
            s.phone = ToU8(phoneEdit_->text().trimmed());
            s.email = ToU8(emailEdit_->text().trimmed());
            s.address = ToU8(addrEdit_->text().trimmed());
            return s;
        }

    private:
        bool editing_ = false;
        QLineEdit* nameEdit_ = nullptr;
        QLineEdit* contactEdit_ = nullptr;
        QLineEdit* phoneEdit_ = nullptr;
        QLineEdit* emailEdit_ = nullptr;
        QLineEdit* addrEdit_ = nullptr;
    };
}

SupplierPage::SupplierPage(Database& db, QWidget* parent)
    : QWidget(parent), db_(db)
{
    auto* refreshBtn = new QPushButton(QStringLiteral("刷新"));
    auto* addBtn = new QPushButton(QStringLiteral("新增"));
    auto* editBtn = new QPushButton(QStringLiteral("修改"));
    auto* delBtn = new QPushButton(QStringLiteral("删除"));
    auto* supplyBtn = new QPushButton(QStringLiteral("供货关系"));
    auto* priceBtn = new QPushButton(QStringLiteral("设置供货价"));
    auto* delSupplyBtn = new QPushButton(QStringLiteral("删除供货关系"));

    table_ = new QTableWidget;
    setupTable(table_, { QStringLiteral("编号"), QStringLiteral("名称"),
                         QStringLiteral("联系人"), QStringLiteral("电话"),
                         QStringLiteral("邮箱"), QStringLiteral("地址") });

    auto* top = new QHBoxLayout;
    top->addWidget(refreshBtn);
    top->addWidget(addBtn);
    top->addWidget(editBtn);
    top->addWidget(delBtn);
    top->addWidget(supplyBtn);
    top->addWidget(priceBtn);
    top->addWidget(delSupplyBtn);
    top->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(table_, 1);

    connect(refreshBtn, &QPushButton::clicked, this, &SupplierPage::refresh);
    connect(addBtn, &QPushButton::clicked, this, &SupplierPage::addSupplier);
    connect(editBtn, &QPushButton::clicked, this, &SupplierPage::editSupplier);
    connect(delBtn, &QPushButton::clicked, this, &SupplierPage::removeSupplier);
    connect(supplyBtn, &QPushButton::clicked, this, &SupplierPage::showSupplies);
    connect(priceBtn, &QPushButton::clicked, this, &SupplierPage::editSupply);
    connect(delSupplyBtn, &QPushButton::clicked, this, &SupplierPage::removeSupply);
}

void SupplierPage::refresh()
{
    std::vector<SupplierRow> rows;
    if (!dao::listSuppliers(db_, rows))
    {
        showDbError(this, QStringLiteral("查询供应商失败"), db_);
        return;
    }

    QVector<QStringList> data;
    for (const auto& s : rows)
        data.push_back({ QString::number(s.id), U8(s.name), U8(s.contact),
                         U8(s.phone), U8(s.email), U8(s.address) });
    fillTable(table_, data);
}

void SupplierPage::addSupplier()
{
    SupplierFormDialog dlg(nullptr, this);
    if (dlg.exec() != QDialog::Accepted)
        return;

    SupplierRow s = dlg.value();
    if (s.name.empty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("名称不能为空。"));
        return;
    }

    int id = 0;
    if (!dao::addSupplier(db_, s, id))
    {
        showDbError(this, QStringLiteral("新增供应商失败"), db_);
        return;
    }

    refresh();
    QMessageBox::information(this, QStringLiteral("成功"),
                             QStringLiteral("新供应商编号：%1").arg(id));
}

void SupplierPage::editSupplier()
{
    int row = table_->currentRow();
    if (row < 0)
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("先选中一个供应商。"));
        return;
    }

    SupplierRow s;
    s.id = currentCell(table_, 0).toInt();
    s.name = ToU8(currentCell(table_, 1));
    s.contact = ToU8(currentCell(table_, 2));
    s.phone = ToU8(currentCell(table_, 3));
    s.email = ToU8(currentCell(table_, 4));
    s.address = ToU8(currentCell(table_, 5));

    SupplierFormDialog dlg(&s, this);
    if (dlg.exec() != QDialog::Accepted)
        return;

    SupplierRow v = dlg.value();
    v.id = s.id;

    if (dao::updateSupplier(db_, v))
        refresh();
    else
        showDbError(this, QStringLiteral("修改供应商失败"), db_);
}

void SupplierPage::removeSupplier()
{
    int row = table_->currentRow();
    if (row < 0)
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("先选中一个供应商。"));
        return;
    }

    int id = currentCell(table_, 0).toInt();
    QString name = currentCell(table_, 1);

    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除供应商“%1”？\n"
                                             "若已有采购单或供货关系，会因外键约束失败。")
                                  .arg(name),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    if (dao::deleteSupplier(db_, id))
        refresh();
    else
        showDbError(this, QStringLiteral("删除供应商失败"), db_);
}

void SupplierPage::showSupplies()
{
    bool ok = false;
    QString bookNo = QInputDialog::getText(this, QStringLiteral("供货关系"),
                                           QStringLiteral("书号："), QLineEdit::Normal,
                                           QString(), &ok);
    if (!ok || bookNo.trimmed().isEmpty())
        return;

    std::vector<SupplyRow> rows;
    if (!dao::listBookSupplies(db_, ToU8(bookNo.trimmed()), rows))
    {
        showDbError(this, QStringLiteral("查询供货关系失败"), db_);
        return;
    }

    if (rows.empty())
    {
        QMessageBox::information(this, QStringLiteral("供货关系"),
                                 QStringLiteral("这本书还没有登记供应商。"));
        return;
    }

    QString text;
    for (const auto& r : rows)
        text += QStringLiteral("供应商 %1：供货价 %2，到货 %3 天\n")
                    .arg(r.supplierId)
                    .arg(U8(r.supplyPrice))
                    .arg(r.leadDays);

    QMessageBox::information(this, QStringLiteral("供货关系 %1").arg(bookNo), text);
}

void SupplierPage::editSupply()
{
    std::vector<SupplierRow> suppliers;
    if (!dao::listSuppliers(db_, suppliers) || suppliers.empty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("还没有供应商。"));
        return;
    }

    bool ok = false;
    QString bookNo = QInputDialog::getText(this, QStringLiteral("设置供货价"),
                                           QStringLiteral("书号："), QLineEdit::Normal,
                                           QString(), &ok);
    if (!ok || bookNo.trimmed().isEmpty())
        return;

    QStringList names;
    for (const auto& s : suppliers)
        names << QStringLiteral("%1 - %2").arg(s.id).arg(U8(s.name));

    QString chosen = QInputDialog::getItem(this, QStringLiteral("设置供货价"),
                                           QStringLiteral("供应商："), names, 0, false, &ok);
    if (!ok)
        return;

    int index = names.indexOf(chosen);
    int supplierId = suppliers[(size_t)index].id;

    double price = QInputDialog::getDouble(this, QStringLiteral("设置供货价"),
                                           QStringLiteral("供货价："), 0.0, 0.0, 99999.0, 2, &ok);
    if (!ok)
        return;

    int leadDays = QInputDialog::getInt(this, QStringLiteral("设置供货价"),
                                        QStringLiteral("到货周期（天）："), 7, 0, 365, 1, &ok);
    if (!ok)
        return;

    if (dao::upsertBookSupply(db_, ToU8(bookNo.trimmed()), supplierId, price, leadDays))
        QMessageBox::information(this, QStringLiteral("成功"), QStringLiteral("供货关系已保存。"));
    else
        showDbError(this, QStringLiteral("保存供货关系失败"), db_);
}

void SupplierPage::removeSupply()
{
    int row = table_->currentRow();
    if (row < 0)
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("先选中一个供应商。"));
        return;
    }

    int supplierId = currentCell(table_, 0).toInt();
    QString supplierName = currentCell(table_, 1);

    bool ok = false;
    QString bookNo = QInputDialog::getText(
        this, QStringLiteral("删除供货关系"),
        QStringLiteral("供应商：%1\n书号：").arg(supplierName),
        QLineEdit::Normal, QString(), &ok);
    if (!ok || bookNo.trimmed().isEmpty())
        return;

    if (QMessageBox::question(
            this, QStringLiteral("确认删除"),
            QStringLiteral("确定删除供应商“%1”对书号 %2 的供货关系？")
                .arg(supplierName, bookNo.trimmed()),
            QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    std::string msg;
    if (!db_.callProc("p_supply_delete",
                      { Param::text(ToU8(bookNo.trimmed())), Param::integer(supplierId) },
                      msg))
    {
        if (db_.lastError().empty())
            QMessageBox::warning(this, QStringLiteral("删除失败"),
                                 QStringLiteral("供货关系不存在或删除失败。"));
        else
            showDbError(this, QStringLiteral("删除供货关系失败"), db_);
        return;
    }

    QMessageBox::information(this, QStringLiteral("成功"), U8(msg));
}
