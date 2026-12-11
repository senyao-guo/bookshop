#include "BookPage.h"

#include "UiUtil.h"
#include "db/Dao.h"
#include "db/Database.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <string>
#include <vector>

namespace
{
    /* 新增 / 修改图书的对话框 */
    class BookFormDialog : public QDialog
    {
    public:
        BookFormDialog(Database& db, const BookRow* existing, QWidget* parent)
            : QDialog(parent), editing_(existing != nullptr)
        {
            setWindowTitle(editing_ ? QStringLiteral("修改图书") : QStringLiteral("新增图书"));
            setMinimumWidth(420);

            noEdit_ = new QLineEdit;
            titleEdit_ = new QLineEdit;
            pubCombo_ = new QComboBox;
            priceEdit_ = new QLineEdit(QStringLiteral("0.00"));
            stockEdit_ = new QLineEdit(QStringLiteral("0"));
            minStockEdit_ = new QLineEdit(QStringLiteral("5"));
            seriesCombo_ = new QComboBox;
            seriesCombo_->addItem(QStringLiteral("无"), 0);
            volumeEdit_ = new QLineEdit;
            volumeEdit_->setPlaceholderText(QStringLiteral("册次，可空"));
            locEdit_ = new QLineEdit;
            dateEdit_ = new QLineEdit;
            dateEdit_->setPlaceholderText(QStringLiteral("YYYY-MM-DD，可空"));

            std::vector<PublisherRow> pubs;
            if (dao::listPublishers(db, pubs))
            {
                for (const auto& p : pubs)
                    pubCombo_->addItem(U8(p.name), p.id);
            }

            std::vector<SeriesRow> seriesRows;
            if (dao::listSeries(db, seriesRows))
            {
                for (const auto& s : seriesRows)
                    seriesCombo_->addItem(U8(s.name), s.id);
            }

            if (existing != nullptr)
            {
                noEdit_->setText(U8(existing->bookNo));
                noEdit_->setReadOnly(true);
                titleEdit_->setText(U8(existing->title));
                priceEdit_->setText(U8(existing->price));
                stockEdit_->setText(QString::number(existing->stock));
                minStockEdit_->setText(QString::number(existing->minStock));
                locEdit_->setText(U8(existing->locationCode));
                dateEdit_->setText(U8(existing->publishDate));

                pubCombo_->setCurrentIndex(pubCombo_->findData(existing->pubId));
                int seriesIndex = seriesCombo_->findData(existing->seriesId);
                if (seriesIndex >= 0)
                    seriesCombo_->setCurrentIndex(seriesIndex);
                if (existing->volumeNo > 0)
                    volumeEdit_->setText(QString::number(existing->volumeNo));
            }

            auto* form = new QFormLayout;
            form->addRow(QStringLiteral("书号（ISBN）："), noEdit_);
            form->addRow(QStringLiteral("书名："), titleEdit_);
            form->addRow(QStringLiteral("出版社："), pubCombo_);
            form->addRow(QStringLiteral("定价："), priceEdit_);
            if (!editing_)
                form->addRow(QStringLiteral("初始库存："), stockEdit_);
            form->addRow(QStringLiteral("最低存书量："), minStockEdit_);
            form->addRow(QStringLiteral("丛书："), seriesCombo_);
            form->addRow(QStringLiteral("册次："), volumeEdit_);
            form->addRow(QStringLiteral("存放位置："), locEdit_);
            form->addRow(QStringLiteral("出版日期："), dateEdit_);

            auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
            buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("保存"));
            buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
            connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
            connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

            auto* layout = new QVBoxLayout(this);
            layout->addLayout(form);
            layout->addWidget(buttons);
        }

        bool editing() const { return editing_; }

        BookInput value() const
        {
            BookInput in;
            in.bookNo = ToU8(noEdit_->text().trimmed());
            in.title = ToU8(titleEdit_->text().trimmed());
            in.pubId = pubCombo_->currentData().toInt();
            in.price = priceEdit_->text().toDouble();
            in.stock = stockEdit_->text().toInt();
            in.minStock = minStockEdit_->text().toInt();
            in.seriesId = seriesCombo_->currentData().toInt();
            in.volumeNo = volumeEdit_->text().trimmed().isEmpty()
                              ? 0
                              : volumeEdit_->text().toInt();
            in.locationCode = ToU8(locEdit_->text().trimmed());
            in.publishDate = ToU8(dateEdit_->text().trimmed());
            return in;
        }

    private:
        bool editing_ = false;
        QLineEdit* noEdit_ = nullptr;
        QLineEdit* titleEdit_ = nullptr;
        QComboBox* pubCombo_ = nullptr;
        QLineEdit* priceEdit_ = nullptr;
        QLineEdit* stockEdit_ = nullptr;
        QLineEdit* minStockEdit_ = nullptr;
        QComboBox* seriesCombo_ = nullptr;
        QLineEdit* volumeEdit_ = nullptr;
        QLineEdit* locEdit_ = nullptr;
        QLineEdit* dateEdit_ = nullptr;
    };

    /* 把字符串列表拼成 JSON 数组，供 p_book_authors_set / p_book_keywords_set 使用 */
    std::string jsonArray(const std::vector<std::string>& items)
    {
        std::string out = "[";
        for (size_t i = 0; i < items.size(); ++i)
        {
            if (i > 0)
                out += ",";
            out += "\"";
            for (char c : items[i])
            {
                if (c == '"' || c == '\\')
                    out += '\\';
                out += c;
            }
            out += "\"";
        }
        out += "]";
        return out;
    }
}

BookPage::BookPage(Database& db, QWidget* parent)
    : QWidget(parent), db_(db)
{
    searchEdit_ = new QLineEdit;
    searchEdit_->setPlaceholderText(QStringLiteral("书名 / 书号 / 作者 / 关键字"));

    auto* searchBtn = new QPushButton(QStringLiteral("搜索"));
    auto* allBtn = new QPushButton(QStringLiteral("全部书目"));
    auto* availBtn = new QPushButton(QStringLiteral("只看有货"));
    auto* detailBtn = new QPushButton(QStringLiteral("查看详情"));
    auto* addBtn = new QPushButton(QStringLiteral("新增"));
    auto* editBtn = new QPushButton(QStringLiteral("修改"));
    auto* delBtn = new QPushButton(QStringLiteral("删除"));
    auto* authorBtn = new QPushButton(QStringLiteral("加作者"));
    auto* keywordBtn = new QPushButton(QStringLiteral("加关键字"));
    auto* delAuthorBtn = new QPushButton(QStringLiteral("删作者"));
    auto* delKeywordBtn = new QPushButton(QStringLiteral("删关键字"));

    table_ = new QTableWidget;
    setupTable(table_, { QStringLiteral("书号"), QStringLiteral("书名"),
                         QStringLiteral("出版社"), QStringLiteral("定价"),
                         QStringLiteral("库存"), QStringLiteral("状态"),
                         QStringLiteral("作者"), QStringLiteral("关键字") });

    auto* top = new QHBoxLayout;
    top->addWidget(searchEdit_, 1);
    top->addWidget(searchBtn);
    top->addWidget(allBtn);
    top->addWidget(availBtn);

    auto* bottom = new QHBoxLayout;
    bottom->addWidget(detailBtn);
    bottom->addWidget(addBtn);
    bottom->addWidget(editBtn);
    bottom->addWidget(delBtn);
    bottom->addWidget(authorBtn);
    bottom->addWidget(keywordBtn);
    bottom->addWidget(delAuthorBtn);
    bottom->addWidget(delKeywordBtn);
    bottom->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(table_, 1);
    layout->addLayout(bottom);

    connect(searchBtn, &QPushButton::clicked, this, &BookPage::search);
    connect(allBtn, &QPushButton::clicked, this, [this]() {
        availableOnly_ = false;
        searchEdit_->clear();
        refresh();
    });
    connect(availBtn, &QPushButton::clicked, this, &BookPage::listAvailable);
    connect(detailBtn, &QPushButton::clicked, this, &BookPage::showDetail);
    connect(addBtn, &QPushButton::clicked, this, &BookPage::addBook);
    connect(editBtn, &QPushButton::clicked, this, &BookPage::editBook);
    connect(delBtn, &QPushButton::clicked, this, &BookPage::removeBook);
    connect(authorBtn, &QPushButton::clicked, this, &BookPage::addAuthor);
    connect(keywordBtn, &QPushButton::clicked, this, &BookPage::addKeyword);
    connect(delAuthorBtn, &QPushButton::clicked, this, &BookPage::removeAuthor);
    connect(delKeywordBtn, &QPushButton::clicked, this, &BookPage::removeKeyword);
    connect(searchEdit_, &QLineEdit::returnPressed, this, &BookPage::search);
    connect(table_, &QTableWidget::doubleClicked, this, &BookPage::showDetail);
}

void BookPage::refresh()
{
    std::string keyword = ToU8(searchEdit_->text().trimmed());
    std::vector<BookRow> books;

    bool ok = availableOnly_ ? dao::listAvailableBooks(db_, keyword, books)
                             : dao::listBooks(db_, keyword, books);
    if (!ok)
    {
        showDbError(this, QStringLiteral("查询书目失败"), db_);
        return;
    }

    QVector<QStringList> rows;
    for (const auto& b : books)
    {
        rows.push_back({ U8(b.bookNo), U8(b.title), U8(b.pubName), U8(b.price),
                         QString::number(b.stock), U8(b.stockFlag),
                         b.authors.empty() ? QStringLiteral("-") : U8(b.authors),
                         b.keywords.empty() ? QStringLiteral("-") : U8(b.keywords) });
    }
    fillTable(table_, rows);
}

void BookPage::search()
{
    availableOnly_ = false;
    refresh();
}

void BookPage::listAvailable()
{
    availableOnly_ = true;
    refresh();
}

void BookPage::showDetail()
{
    QString bookNo = currentCell(table_, 0);
    if (bookNo.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("先选中一本书。"));
        return;
    }

    BookRow b;
    if (!dao::getBook(db_, ToU8(bookNo), b))
    {
        showDbError(this, QStringLiteral("查询图书失败"), db_);
        return;
    }

    std::vector<AuthorRow> authors;
    std::vector<KeywordRow> keywords;
    dao::listBookAuthors(db_, ToU8(bookNo), authors);
    dao::listBookKeywords(db_, ToU8(bookNo), keywords);

    QStringList a;
    for (const auto& x : authors)
        a << U8(x.name);
    QStringList k;
    for (const auto& x : keywords)
        k << U8(x.name);

    QString text = QStringLiteral(
                       "书号：%1\n书名：%2\n出版社：%3\n定价：%4\n库存：%5（下限 %6）\n"
                       "丛书：%7\n作者：%8\n关键字：%9")
                       .arg(U8(b.bookNo), U8(b.title), U8(b.pubName), U8(b.price))
                       .arg(b.stock)
                       .arg(b.minStock)
                       .arg(U8(b.seriesName))
                       .arg(a.isEmpty() ? QStringLiteral("-") : a.join(QStringLiteral(" / ")))
                       .arg(k.isEmpty() ? QStringLiteral("-") : k.join(QStringLiteral("、")));

    QMessageBox::information(this, QStringLiteral("图书详情"), text);
}

void BookPage::addBook()
{
    BookFormDialog dlg(db_, nullptr, this);
    if (dlg.exec() != QDialog::Accepted)
        return;

    BookInput in = dlg.value();
    if (in.bookNo.empty() || in.title.empty())
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("书号和书名不能为空。"));
        return;
    }

    if (dao::addBook(db_, in))
    {
        refresh();
        QMessageBox::information(this, QStringLiteral("成功"),
                                 QStringLiteral("已新增《") + U8(in.title) + QStringLiteral("》"));
    }
    else
    {
        showDbError(this, QStringLiteral("新增图书失败"), db_);
    }
}

void BookPage::editBook()
{
    QString bookNo = currentCell(table_, 0);
    if (bookNo.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("先选中一本书。"));
        return;
    }

    BookRow b;
    if (!dao::getBook(db_, ToU8(bookNo), b))
    {
        showDbError(this, QStringLiteral("查询图书失败"), db_);
        return;
    }

    BookFormDialog dlg(db_, &b, this);
    if (dlg.exec() != QDialog::Accepted)
        return;

    if (dao::updateBook(db_, dlg.value()))
    {
        refresh();
        QMessageBox::information(this, QStringLiteral("成功"),
                                 QStringLiteral("已保存（库存请用“库存”页入库）"));
    }
    else
    {
        showDbError(this, QStringLiteral("修改图书失败"), db_);
    }
}

void BookPage::removeBook()
{
    QString bookNo = currentCell(table_, 0);
    if (bookNo.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("先选中一本书。"));
        return;
    }

    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除 ") + bookNo + QStringLiteral(" ？\n"
                              "如果这本书有订单或缺书记录，会因外键约束失败。"),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    if (dao::deleteBook(db_, ToU8(bookNo)))
    {
        refresh();
    }
    else
    {
        showDbError(this, QStringLiteral("删除图书失败"), db_);
    }
}

void BookPage::addAuthor()
{
    QString bookNo = currentCell(table_, 0);
    if (bookNo.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("先选中一本书。"));
        return;
    }

    bool ok = false;
    QString name = QInputDialog::getText(this, QStringLiteral("添加作者"),
                                         QStringLiteral("作者姓名："), QLineEdit::Normal,
                                         QString(), &ok);
    if (!ok || name.trimmed().isEmpty())
        return;

    std::vector<AuthorRow> authors;
    if (!dao::listBookAuthors(db_, ToU8(bookNo), authors))
    {
        showDbError(this, QStringLiteral("读取作者失败"), db_);
        return;
    }

    std::vector<std::string> names;
    names.reserve(authors.size() + 1);
    for (const auto& a : authors)
        names.push_back(a.name);

    const std::string newName = ToU8(name.trimmed());
    for (const auto& n : names)
    {
        if (n == newName)
        {
            QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("该作者已在列表中。"));
            return;
        }
    }
    if (names.size() >= 4)
    {
        QMessageBox::warning(this, QStringLiteral("添加失败"), QStringLiteral("一本书最多 4 位作者。"));
        return;
    }
    names.push_back(newName);

    std::string msg;
    if (!db_.callProc("p_book_authors_set",
                      { Param::text(ToU8(bookNo)), Param::text(jsonArray(names)) }, msg))
    {
        if (db_.lastError().empty())
            QMessageBox::warning(this, QStringLiteral("添加失败"), QStringLiteral("设置作者失败。"));
        else
            showDbError(this, QStringLiteral("添加作者失败"), db_);
        return;
    }
    refresh();
}

void BookPage::addKeyword()
{
    QString bookNo = currentCell(table_, 0);
    if (bookNo.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("先选中一本书。"));
        return;
    }

    bool ok = false;
    QString name = QInputDialog::getText(this, QStringLiteral("添加关键字"),
                                         QStringLiteral("关键字："), QLineEdit::Normal,
                                         QString(), &ok);
    if (!ok || name.trimmed().isEmpty())
        return;

    std::vector<KeywordRow> keywords;
    if (!dao::listBookKeywords(db_, ToU8(bookNo), keywords))
    {
        showDbError(this, QStringLiteral("读取关键字失败"), db_);
        return;
    }

    std::vector<std::string> names;
    names.reserve(keywords.size() + 1);
    for (const auto& k : keywords)
        names.push_back(k.name);

    const std::string newName = ToU8(name.trimmed());
    for (const auto& n : names)
    {
        if (n == newName)
        {
            QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("该关键字已在列表中。"));
            return;
        }
    }
    if (names.size() >= 10)
    {
        QMessageBox::warning(this, QStringLiteral("添加失败"), QStringLiteral("一本书最多 10 个关键字。"));
        return;
    }
    names.push_back(newName);

    std::string msg;
    if (!db_.callProc("p_book_keywords_set",
                      { Param::text(ToU8(bookNo)), Param::text(jsonArray(names)) }, msg))
    {
        if (db_.lastError().empty())
            QMessageBox::warning(this, QStringLiteral("添加失败"), QStringLiteral("设置关键字失败。"));
        else
            showDbError(this, QStringLiteral("添加关键字失败"), db_);
        return;
    }
    refresh();
}

void BookPage::removeAuthor()
{
    QString bookNo = currentCell(table_, 0);
    if (bookNo.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("先选中一本书。"));
        return;
    }

    std::vector<AuthorRow> authors;
    if (!dao::listBookAuthors(db_, ToU8(bookNo), authors))
    {
        showDbError(this, QStringLiteral("读取作者失败"), db_);
        return;
    }
    if (authors.empty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("这本书还没有作者。"));
        return;
    }

    QStringList names;
    for (const auto& a : authors)
        names << U8(a.name);

    bool ok = false;
    QString chosen = QInputDialog::getItem(this, QStringLiteral("删除作者"),
                                           QStringLiteral("选择要删除的作者："), names, 0,
                                           false, &ok);
    if (!ok)
        return;
    int index = names.indexOf(chosen);
    if (index < 0)
        return;
    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除作者“%1”？").arg(chosen),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    std::vector<std::string> remaining;
    for (size_t i = 0; i < authors.size(); ++i)
    {
        if (static_cast<int>(i) != index)
            remaining.push_back(authors[i].name);
    }

    std::string msg;
    if (!db_.callProc("p_book_authors_set",
                      { Param::text(ToU8(bookNo)), Param::text(jsonArray(remaining)) }, msg))
    {
        if (db_.lastError().empty())
            QMessageBox::warning(this, QStringLiteral("删除失败"), QStringLiteral("设置作者失败。"));
        else
            showDbError(this, QStringLiteral("删除作者失败"), db_);
        return;
    }
    refresh();
}

void BookPage::removeKeyword()
{
    QString bookNo = currentCell(table_, 0);
    if (bookNo.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("先选中一本书。"));
        return;
    }

    std::vector<KeywordRow> keywords;
    if (!dao::listBookKeywords(db_, ToU8(bookNo), keywords))
    {
        showDbError(this, QStringLiteral("读取关键字失败"), db_);
        return;
    }
    if (keywords.empty())
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("这本书还没有关键字。"));
        return;
    }

    QStringList names;
    for (const auto& k : keywords)
        names << U8(k.name);

    bool ok = false;
    QString chosen = QInputDialog::getItem(this, QStringLiteral("删除关键字"),
                                           QStringLiteral("选择要删除的关键字："), names, 0,
                                           false, &ok);
    if (!ok)
        return;
    int index = names.indexOf(chosen);
    if (index < 0)
        return;
    if (QMessageBox::question(this, QStringLiteral("确认删除"),
                              QStringLiteral("确定删除关键字“%1”？").arg(chosen),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    std::vector<std::string> remaining;
    for (size_t i = 0; i < keywords.size(); ++i)
    {
        if (static_cast<int>(i) != index)
            remaining.push_back(keywords[i].name);
    }

    std::string msg;
    if (!db_.callProc("p_book_keywords_set",
                      { Param::text(ToU8(bookNo)), Param::text(jsonArray(remaining)) }, msg))
    {
        if (db_.lastError().empty())
            QMessageBox::warning(this, QStringLiteral("删除失败"), QStringLiteral("设置关键字失败。"));
        else
            showDbError(this, QStringLiteral("删除关键字失败"), db_);
        return;
    }
    refresh();
}
