#include "ResourcesPage.h"

#include "UiUtil.h"
#include "db/Dao.h"
#include "db/Database.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

namespace
{
    class PublisherDialog : public QDialog
    {
    public:
        PublisherDialog(const PublisherRow* existing, QWidget* parent)
            : QDialog(parent), editing_(existing != nullptr)
        {
            setWindowTitle(editing_ ? QStringLiteral("修改出版社") : QStringLiteral("新增出版社"));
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

        PublisherRow value() const
        {
            PublisherRow p;
            p.name = ToU8(nameEdit_->text().trimmed());
            p.contact = ToU8(contactEdit_->text().trimmed());
            p.phone = ToU8(phoneEdit_->text().trimmed());
            p.email = ToU8(emailEdit_->text().trimmed());
            p.address = ToU8(addrEdit_->text().trimmed());
            return p;
        }

    private:
        bool editing_ = false;
        QLineEdit* nameEdit_ = nullptr;
        QLineEdit* contactEdit_ = nullptr;
        QLineEdit* phoneEdit_ = nullptr;
        QLineEdit* emailEdit_ = nullptr;
        QLineEdit* addrEdit_ = nullptr;
    };

    class SeriesDialog : public QDialog
    {
    public:
        SeriesDialog(Database& db, const SeriesRow* existing, QWidget* parent)
            : QDialog(parent), editing_(existing != nullptr)
        {
            setWindowTitle(editing_ ? QStringLiteral("修改丛书") : QStringLiteral("新增丛书"));
            setMinimumWidth(400);

            nameEdit_ = new QLineEdit;
            pubCombo_ = new QComboBox;
            countSpin_ = new QSpinBox;
            countSpin_->setRange(0, 9999);

            pubCombo_->addItem(QStringLiteral("（无）"), 0);
            std::vector<PublisherRow> pubs;
            if (dao::listPublishers(db, pubs))
            {
                for (const auto& p : pubs)
                    pubCombo_->addItem(U8(p.name), p.id);
            }

            if (existing != nullptr)
            {
                nameEdit_->setText(U8(existing->name));
                countSpin_->setValue(existing->volumeCount);
                int idx = pubCombo_->findData(existing->pubId);
                if (idx >= 0)
                    pubCombo_->setCurrentIndex(idx);
            }

            auto* form = new QFormLayout;
            form->addRow(QStringLiteral("丛书名："), nameEdit_);
            form->addRow(QStringLiteral("出版社："), pubCombo_);
            form->addRow(QStringLiteral("册数："), countSpin_);

            auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
            buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("保存"));
            buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
            connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
            connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

            auto* layout = new QVBoxLayout(this);
            layout->addLayout(form);
            layout->addWidget(buttons);
        }

        SeriesRow value() const
        {
            SeriesRow s;
            s.name = ToU8(nameEdit_->text().trimmed());
            s.pubId = pubCombo_->currentData().toInt();
            s.volumeCount = countSpin_->value();
            return s;
        }

    private:
        bool editing_ = false;
        QLineEdit* nameEdit_ = nullptr;
        QComboBox* pubCombo_ = nullptr;
        QSpinBox* countSpin_ = nullptr;
    };
}

ResourcesPage::ResourcesPage(Database& db, QWidget* parent)
    : QWidget(parent), db_(db)
{
    /* ---------- 出版社 ---------- */
    pubTable_ = new QTableWidget;
    setupTable(pubTable_, { QStringLiteral("编号"), QStringLiteral("名称"),
                            QStringLiteral("联系人"), QStringLiteral("电话"),
                            QStringLiteral("邮箱"), QStringLiteral("地址") });

    auto* pubAdd = new QPushButton(QStringLiteral("新增出版社"));
    auto* pubEdit = new QPushButton(QStringLiteral("修改"));
    auto* pubDel = new QPushButton(QStringLiteral("删除"));

    auto* pubBtns = new QHBoxLayout;
    pubBtns->addWidget(pubAdd);
    pubBtns->addWidget(pubEdit);
    pubBtns->addWidget(pubDel);
    pubBtns->addStretch();

    auto* pubBox = new QGroupBox(QStringLiteral("出版社"));
    auto* pubLayout = new QVBoxLayout(pubBox);
    pubLayout->addLayout(pubBtns);
    pubLayout->addWidget(pubTable_);

    /* ---------- 丛书 ---------- */
    seriesTable_ = new QTableWidget;
    setupTable(seriesTable_, { QStringLiteral("编号"), QStringLiteral("丛书名"),
                               QStringLiteral("出版社编号"), QStringLiteral("册数") });

    auto* seriesAdd = new QPushButton(QStringLiteral("新增丛书"));
    auto* seriesEdit = new QPushButton(QStringLiteral("修改"));
    auto* seriesDel = new QPushButton(QStringLiteral("删除"));

    auto* seriesBtns = new QHBoxLayout;
    seriesBtns->addWidget(seriesAdd);
    seriesBtns->addWidget(seriesEdit);
    seriesBtns->addWidget(seriesDel);
    seriesBtns->addStretch();

    auto* seriesBox = new QGroupBox(QStringLiteral("丛书"));
    auto* seriesLayout = new QVBoxLayout(seriesBox);
    seriesLayout->addLayout(seriesBtns);
    seriesLayout->addWidget(seriesTable_);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(pubBox, 3);
    layout->addWidget(seriesBox, 2);

    connect(pubAdd, &QPushButton::clicked, this, &ResourcesPage::addPublisher);
    connect(pubEdit, &QPushButton::clicked, this, &ResourcesPage::editPublisher);
    connect(pubDel, &QPushButton::clicked, this, &ResourcesPage::removePublisher);
    connect(seriesAdd, &QPushButton::clicked, this, &ResourcesPage::addSeries);
    connect(seriesEdit, &QPushButton::clicked, this, &ResourcesPage::editSeries);
    connect(seriesDel, &QPushButton::clicked, this, &ResourcesPage::removeSeries);
}

void ResourcesPage::refresh()
{
    std::vector<PublisherRow> pubs;
    if (dao::listPublishers(db_, pubs))
    {
        QVector<QStringList> rows;
        for (const auto& p : pubs)
            rows.push_back({ QString::number(p.id), U8(p.name), U8(p.contact),
                             U8(p.phone), U8(p.email), U8(p.address) });
        fillTable(pubTable_, rows);
    }
    else
    {
        showDbError(this, QStringLiteral("查询出版社失败"), db_);
    }

    std::vector<SeriesRow> series;
    if (dao::listSeries(db_, series))
    {
        QVector<QStringList> rows;
        for (const auto& s : series)
            rows.push_back({ QString::number(s.id), U8(s.name),
                             QString::number(s.pubId), QString::number(s.volumeCount) });
        fillTable(seriesTable_, rows);
    }
    else
    {
        showDbError(this, QStringLiteral("查询丛书失败"), db_);
    }
}

void ResourcesPage::addPublisher()
{
    PublisherDialog dlg(nullptr, this);
    if (dlg.exec() != QDialog::Accepted)
        return;

    PublisherRow p = dlg.value();
    if (p.name.empty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("名称不能为空。"));
        return;
    }

    int id = 0;
    if (dao::addPublisher(db_, p, id))
    {
        refresh();
        QMessageBox::information(this, QStringLiteral("成功"),
                                 QStringLiteral("新出版社编号：%1").arg(id));
    }
    else
    {
        showDbError(this, QStringLiteral("新增出版社失败"), db_);
    }
}

void ResourcesPage::editPublisher()
{
    int row = pubTable_->currentRow();
    if (row < 0)
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("先选中一个出版社。"));
        return;
    }

    PublisherRow p;
    p.id = currentCell(pubTable_, 0).toInt();
    p.name = ToU8(currentCell(pubTable_, 1));
    p.contact = ToU8(currentCell(pubTable_, 2));
    p.phone = ToU8(currentCell(pubTable_, 3));
    p.email = ToU8(currentCell(pubTable_, 4));
    p.address = ToU8(currentCell(pubTable_, 5));

    PublisherDialog dlg(&p, this);
    if (dlg.exec() != QDialog::Accepted)
        return;

    PublisherRow v = dlg.value();
    v.id = p.id;

    if (dao::updatePublisher(db_, v))
        refresh();
    else
        showDbError(this, QStringLiteral("修改出版社失败"), db_);
}

void ResourcesPage::removePublisher()
{
    int row = pubTable_->currentRow();
    if (row < 0)
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("先选中一个出版社。"));
        return;
    }

    int id = currentCell(pubTable_, 0).toInt();
    QString name = currentCell(pubTable_, 1);

    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除出版社“%1”？\n"
                                             "还有图书或丛书引用它时会因外键约束失败。")
                                  .arg(name),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    if (dao::deletePublisher(db_, id))
        refresh();
    else
        showDbError(this, QStringLiteral("删除出版社失败"), db_);
}

void ResourcesPage::addSeries()
{
    SeriesDialog dlg(db_, nullptr, this);
    if (dlg.exec() != QDialog::Accepted)
        return;

    SeriesRow s = dlg.value();
    if (s.name.empty())
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("丛书名不能为空。"));
        return;
    }

    int id = 0;
    if (dao::addSeries(db_, s, id))
    {
        refresh();
        QMessageBox::information(this, QStringLiteral("成功"),
                                 QStringLiteral("新丛书编号：%1").arg(id));
    }
    else
    {
        showDbError(this, QStringLiteral("新增丛书失败"), db_);
    }
}

void ResourcesPage::editSeries()
{
    int row = seriesTable_->currentRow();
    if (row < 0)
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("先选中一个丛书。"));
        return;
    }

    SeriesRow s;
    s.id = currentCell(seriesTable_, 0).toInt();
    s.name = ToU8(currentCell(seriesTable_, 1));
    s.pubId = currentCell(seriesTable_, 2).toInt();
    s.volumeCount = currentCell(seriesTable_, 3).toInt();

    SeriesDialog dlg(db_, &s, this);
    if (dlg.exec() != QDialog::Accepted)
        return;

    SeriesRow v = dlg.value();
    v.id = s.id;

    if (dao::updateSeries(db_, v))
        refresh();
    else
        showDbError(this, QStringLiteral("修改丛书失败"), db_);
}

void ResourcesPage::removeSeries()
{
    int row = seriesTable_->currentRow();
    if (row < 0)
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("先选中一个丛书。"));
        return;
    }

    int id = currentCell(seriesTable_, 0).toInt();
    QString name = currentCell(seriesTable_, 1);

    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除丛书“%1”？\n"
                                             "还有图书引用它时会因外键约束失败。")
                                  .arg(name),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    if (dao::deleteSeries(db_, id))
        refresh();
    else
        showDbError(this, QStringLiteral("删除丛书失败"), db_);
}
