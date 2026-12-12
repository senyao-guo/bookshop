#include "mainwindow.h"

#include <QComboBox>
#include <QDate>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QMetaType>
#include <QPushButton>
#include <QSqlError>
#include <QSqlQuery>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QVariant>

#include "db.h"
#include "db/Database.h"
#include "pages/BookPage.h"
#include "pages/StockPage.h"
#include "pages/ShortagePage.h"
#include "pages/PurchasePage.h"
#include "pages/SupplierPage.h"
#include "pages/ResourcesPage.h"

namespace {

QString cellText(const QVariant &value)
{
    switch (value.typeId()) {
    case QMetaType::QDateTime:
        return value.toDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
    case QMetaType::QDate:
        return value.toDate().toString(QStringLiteral("yyyy-MM-dd"));
    case QMetaType::Double:
        return QString::number(value.toDouble(), 'f', 2);
    default:
        return value.toString();
    }
}

QWidget *pageHeader(const QString &title, const QString &sub)
{
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(2);

    auto *t = new QLabel(title);
    t->setObjectName(QStringLiteral("pageTitle"));
    auto *s = new QLabel(sub);
    s->setObjectName(QStringLiteral("pageSub"));
    lay->addWidget(t);
    lay->addWidget(s);
    return w;
}

QPushButton *toolButton(const QString &text, const QString &objectName)
{
    auto *btn = new QPushButton(text);
    btn->setObjectName(objectName);
    btn->setCursor(Qt::PointingHandCursor);
    return btn;
}

} // namespace

MainWindow::MainWindow(Database &aDb, const QString &staffName, const QString &staffRole,
                       QWidget *parent)
    : QMainWindow(parent)
    , m_staffName(staffName)
    , m_staffRole(staffRole)
{
    setWindowTitle(QStringLiteral("知本书店管理系统"));
    resize(1280, 800);

    auto *central = new QWidget;
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---- 左侧导航 ----
    auto *side = new QWidget;
    side->setObjectName(QStringLiteral("sidebar"));
    side->setFixedWidth(220);
    auto *sideLay = new QVBoxLayout(side);
    sideLay->setContentsMargins(0, 0, 0, 18);
    sideLay->setSpacing(0);

    auto *brand = new QLabel(QStringLiteral("知本书店"));
    brand->setObjectName(QStringLiteral("brandLabel"));
    auto *brandSub = new QLabel(QStringLiteral("BOOKSTORE ADMIN"));
    brandSub->setObjectName(QStringLiteral("brandSub"));

    m_nav = new QListWidget;
    m_nav->setObjectName(QStringLiteral("nav"));
    m_nav->setCursor(Qt::PointingHandCursor);
    const QStringList items = {
        QStringLiteral("图书管理"),
        QStringLiteral("库存管理"),
        QStringLiteral("缺书登记"),
        QStringLiteral("采购管理"),
        QStringLiteral("供应商管理"),
        QStringLiteral("基础资料"),
        QStringLiteral("客户管理"),
        QStringLiteral("订单管理"),
        QStringLiteral("发货管理"),
    };
    m_nav->addItems(items);

    auto *foot = new QLabel(QStringLiteral("登录：%1（%2）").arg(m_staffName, m_staffRole));
    foot->setObjectName(QStringLiteral("sideFoot"));

    sideLay->addSpacing(26);
    sideLay->addWidget(brand);
    sideLay->addWidget(brandSub);
    sideLay->addSpacing(28);
    sideLay->addWidget(m_nav, 1);
    sideLay->addWidget(foot);

    // ---- 右侧内容 ----
    m_stack = new QStackedWidget;
    m_aBookPage = new BookPage(aDb, this);
    m_aStockPage = new StockPage(aDb, this);
    m_aShortagePage = new ShortagePage(aDb, this);
    m_aPurchasePage = new PurchasePage(aDb, this);
    m_aSupplierPage = new SupplierPage(aDb, this);
    m_aResourcesPage = new ResourcesPage(aDb, this);

    m_stack->addWidget(m_aBookPage);
    m_stack->addWidget(m_aStockPage);
    m_stack->addWidget(m_aShortagePage);
    m_stack->addWidget(m_aPurchasePage);
    m_stack->addWidget(m_aSupplierPage);
    m_stack->addWidget(m_aResourcesPage);
    m_stack->addWidget(makeCustomerPage());
    m_stack->addWidget(makeOrderPage());
    m_stack->addWidget(makeShipmentPage());

    root->addWidget(side);
    root->addWidget(m_stack, 1);
    setCentralWidget(central);

    connect(m_nav, &QListWidget::currentRowChanged, this, [this](int row) {
        m_stack->setCurrentIndex(row);
        switch (row) {
        case 0: if (m_aBookPage) m_aBookPage->refresh(); break;
        case 1: if (m_aStockPage) m_aStockPage->refresh(); break;
        case 2: if (m_aShortagePage) m_aShortagePage->refresh(); break;
        case 3: if (m_aPurchasePage) m_aPurchasePage->refresh(); break;
        case 4: if (m_aSupplierPage) m_aSupplierPage->refresh(); break;
        case 5: if (m_aResourcesPage) m_aResourcesPage->refresh(); break;
        case 6: refreshCustomers(); break;
        case 7: refreshOrders(); break;
        case 8: refreshShipments(); break;
        default: break;
        }
    });
    m_nav->setCurrentRow(0);

    statusBar()->showMessage(QStringLiteral("已连接 MySQL · bookshop"));
}

void MainWindow::showPage(int index)
{
    if (m_nav && index >= 0 && index < m_nav->count())
        m_nav->setCurrentRow(index);
}

QTableWidget *MainWindow::createTable(const QStringList &headers)
{
    auto *table = new QTableWidget(0, headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->verticalHeader()->setDefaultSectionSize(38);
    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    return table;
}

void MainWindow::fill(QTableWidget *table, const QString &sql)
{
    QSqlQuery query(Db::connection());
    if (!query.exec(sql)) {
        statusBar()->showMessage(QStringLiteral("查询失败：") + query.lastError().text());
        return;
    }
    table->setRowCount(0);
    while (query.next()) {
        const int row = table->rowCount();
        table->insertRow(row);
        for (int col = 0; col < table->columnCount(); ++col) {
            auto *item = new QTableWidgetItem(cellText(query.value(col)));
            table->setItem(row, col, item);
        }
    }

    table->resizeColumnsToContents();
    for (int col = 0; col < table->columnCount(); ++col) {
        if (table->columnWidth(col) > 280)
            table->setColumnWidth(col, 280);
    }
}

QWidget *MainWindow::makeBookPage()
{
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(34, 30, 34, 26);
    lay->setSpacing(18);

    lay->addWidget(pageHeader(QStringLiteral("图书管理"),
                              QStringLiteral("供书目录与库存 · A 负责模块（当前只读预览）")));

    m_bookTable = createTable({QStringLiteral("书号"), QStringLiteral("书名"), QStringLiteral("作者"),
                               QStringLiteral("出版社"), QStringLiteral("定价"), QStringLiteral("库存")});
    lay->addWidget(m_bookTable, 1);
    refreshBooks();
    return page;
}

void MainWindow::refreshBooks()
{
    if (!m_bookTable)
        return;
    fill(m_bookTable,
         QStringLiteral("SELECT book_no, title, authors, pub_name, price, stock "
                        "FROM v_book_info ORDER BY book_no"));
}

QWidget *MainWindow::makeCustomerPage()
{
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(34, 30, 34, 26);
    lay->setSpacing(18);

    lay->addWidget(pageHeader(QStringLiteral("客户管理"),
                              QStringLiteral("客户档案、余额与信用等级")));

    auto *bar = new QHBoxLayout;
    bar->setSpacing(10);
    auto *refresh = toolButton(QStringLiteral("刷新"), QStringLiteral("toolBtn"));
    auto *balance = toolButton(QStringLiteral("调整余额"), QStringLiteral("toolBtn"));
    auto *edit = toolButton(QStringLiteral("编辑资料"), QStringLiteral("toolBtn"));
    auto *credit = toolButton(QStringLiteral("调整信用"), QStringLiteral("toolBtn"));
    auto *hint = new QLabel(QStringLiteral("选择客户后可改资料、调余额、调信用等级"));
    hint->setObjectName(QStringLiteral("pageSub"));
    bar->addWidget(refresh);
    bar->addWidget(edit);
    bar->addWidget(credit);
    bar->addWidget(balance);
    bar->addSpacing(8);
    bar->addWidget(hint);
    bar->addStretch();
    lay->addLayout(bar);

    m_customerTable = createTable({QStringLiteral("网上ID"), QStringLiteral("姓名"),
                                   QStringLiteral("余额"), QStringLiteral("等级"),
                                   QStringLiteral("折扣"), QStringLiteral("订单数"),
                                   QStringLiteral("消费金额"), QStringLiteral("累计购书")});
    lay->addWidget(m_customerTable, 1);

    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshCustomers);
    connect(balance, &QPushButton::clicked, this, &MainWindow::adjustBalance);
    connect(edit, &QPushButton::clicked, this, &MainWindow::editCustomer);
    connect(credit, &QPushButton::clicked, this, &MainWindow::adjustCredit);
    refreshCustomers();
    return page;
}

void MainWindow::refreshCustomers()
{
    if (!m_customerTable)
        return;
    fill(m_customerTable,
         QStringLiteral("SELECT customer_id, name, balance, credit_level, discount, "
                        "order_count, order_amount, total_buy "
                        "FROM v_customer_summary ORDER BY customer_id"));
}

QWidget *MainWindow::makeOrderPage()
{
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(34, 30, 34, 26);
    lay->setSpacing(14);

    lay->addWidget(pageHeader(QStringLiteral("订单管理"),
                              QStringLiteral("顾客订单与状态 · 发货调用 p_ship_order")));

    auto *bar = new QHBoxLayout;
    bar->setSpacing(10);
    auto *refresh = toolButton(QStringLiteral("刷新"), QStringLiteral("toolBtn"));
    auto *detail = toolButton(QStringLiteral("详情"), QStringLiteral("toolBtn"));
    auto *cancel = toolButton(QStringLiteral("取消订单"), QStringLiteral("toolBtn"));
    auto *ship = toolButton(QStringLiteral("发 货"), QStringLiteral("shipBtn"));
    auto *hint = new QLabel(QStringLiteral("选择订单查看详情、取消或发货（整单一次发完）"));
    hint->setObjectName(QStringLiteral("pageSub"));

    bar->addWidget(refresh);
    bar->addWidget(detail);
    bar->addWidget(cancel);
    bar->addWidget(ship);
    bar->addSpacing(8);
    bar->addWidget(hint);
    bar->addStretch();
    lay->addLayout(bar);

    m_orderTable = createTable({QStringLiteral("订单号"), QStringLiteral("下单时间"),
                                QStringLiteral("客户"), QStringLiteral("状态"),
                                QStringLiteral("金额")});
    lay->addWidget(m_orderTable, 1);

    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshOrders);
    connect(detail, &QPushButton::clicked, this, &MainWindow::showOrderDetail);
    connect(cancel, &QPushButton::clicked, this, &MainWindow::cancelOrder);
    connect(ship, &QPushButton::clicked, this, &MainWindow::shipSelectedOrder);
    refreshOrders();
    return page;
}

void MainWindow::refreshOrders()
{
    if (!m_orderTable)
        return;
    fill(m_orderTable,
         QStringLiteral("SELECT o.order_no, o.order_date, c.name, o.status, o.total_amount "
                        "FROM orders o JOIN customer c ON c.customer_id = o.customer_id "
                        "ORDER BY o.order_date DESC"));
}

void MainWindow::shipSelectedOrder()
{
    if (!m_orderTable || m_orderTable->currentRow() < 0) {
        QMessageBox::warning(this, QStringLiteral("发货"), QStringLiteral("请先选择一条订单"));
        return;
    }

    const int row = m_orderTable->currentRow();
    const QString orderNo = m_orderTable->item(row, 0)->text();
    const QString status = m_orderTable->item(row, 3)->text();

    if (status != QStringLiteral("待付款") && status != QStringLiteral("已付款")) {
        QMessageBox::warning(this, QStringLiteral("发货"),
                             QStringLiteral("订单 %1 当前状态为“%2”，不能发货。").arg(orderNo, status));
        return;
    }

    const QString tip = (status == QStringLiteral("已付款"))
        ? QStringLiteral("该订单已付款，发货只扣减库存，不再扣客户余额。")
        : QStringLiteral("该订单未付款，发货将扣减客户余额并扣减库存。");

    const auto answer = QMessageBox::question(
        this, QStringLiteral("确认发货"),
        QStringLiteral("确定对订单 %1 发货吗？\n%2").arg(orderNo, tip),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    bool expressOk = false;
    const QString expressNo = QInputDialog::getText(
        this, QStringLiteral("发货信息"), QStringLiteral("运单号（可空）："),
        QLineEdit::Normal, QString(), &expressOk);
    if (!expressOk)
        return;

    QSqlQuery query(Db::connection());
    query.prepare(QStringLiteral("CALL p_ship_order(?, @msg)"));
    query.addBindValue(orderNo);

    if (!query.exec()) {
        const QString err = query.lastError().text();
        Db::connection().rollback();
        QMessageBox::critical(this, QStringLiteral("发货失败"), err);
        statusBar()->showMessage(QStringLiteral("发货失败：") + err);
        return;
    }
    query.finish();

    QSqlQuery msgQuery(Db::connection());
    QString msg = QStringLiteral("发货成功");
    if (msgQuery.exec(QStringLiteral("SELECT @msg")) && msgQuery.next())
        msg = msgQuery.value(0).toString();

    if (!expressNo.trimmed().isEmpty()) {
        QSqlQuery shipQuery(Db::connection());
        shipQuery.prepare(QStringLiteral(
            "SELECT ship_no FROM shipment WHERE order_no = ? ORDER BY ship_date DESC LIMIT 1"));
        shipQuery.addBindValue(orderNo);
        if (shipQuery.exec() && shipQuery.next()) {
            QSqlQuery update(Db::connection());
            update.prepare(QStringLiteral("UPDATE shipment SET express_no = ? WHERE ship_no = ?"));
            update.addBindValue(expressNo.trimmed());
            update.addBindValue(shipQuery.value(0).toString());
            update.exec();
        }
    }

    QMessageBox::information(this, QStringLiteral("发货结果"), msg);
    statusBar()->showMessage(msg);
    refreshOrders();
    refreshShipments();
    refreshBooks();
}

QWidget *MainWindow::makeShipmentPage()
{
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(34, 30, 34, 26);
    lay->setSpacing(18);

    lay->addWidget(pageHeader(QStringLiteral("发货管理"),
                              QStringLiteral("发货单与运单信息")));

    auto *bar = new QHBoxLayout;
    bar->setSpacing(10);
    auto *refresh = toolButton(QStringLiteral("刷新"), QStringLiteral("toolBtn"));
    auto *express = toolButton(QStringLiteral("填写运单号"), QStringLiteral("toolBtn"));
    auto *hint = new QLabel(QStringLiteral("选择发货单后可补录/修改运单号"));
    hint->setObjectName(QStringLiteral("pageSub"));
    bar->addWidget(refresh);
    bar->addWidget(express);
    bar->addSpacing(8);
    bar->addWidget(hint);
    bar->addStretch();
    lay->addLayout(bar);

    m_shipmentTable = createTable({QStringLiteral("发货单号"), QStringLiteral("订单号"),
                                   QStringLiteral("发货时间"), QStringLiteral("运单号"),
                                   QStringLiteral("金额"), QStringLiteral("状态")});
    lay->addWidget(m_shipmentTable, 1);

    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshShipments);
    connect(express, &QPushButton::clicked, this, &MainWindow::setExpressNo);
    refreshShipments();
    return page;
}

void MainWindow::refreshShipments()
{
    if (!m_shipmentTable)
        return;
    fill(m_shipmentTable,
         QStringLiteral("SELECT ship_no, order_no, ship_date, express_no, amount, status "
                        "FROM shipment ORDER BY ship_date DESC"));
}

QWidget *MainWindow::makePurchasePage()
{
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(34, 30, 34, 26);
    lay->setSpacing(12);

    lay->addWidget(pageHeader(QStringLiteral("采购管理"),
                              QStringLiteral("按缺书生成采购单、到货入库")));

    auto *bar = new QHBoxLayout;
    bar->setSpacing(10);
    bar->addWidget(new QLabel(QStringLiteral("供应商：")));
    m_supplierCombo = new QComboBox;
    m_supplierCombo->setMinimumWidth(220);
    bar->addWidget(m_supplierCombo);
    auto *gen = toolButton(QStringLiteral("生成采购单"), QStringLiteral("shipBtn"));
    auto *refresh = toolButton(QStringLiteral("刷新"), QStringLiteral("toolBtn"));
    bar->addWidget(gen);
    bar->addWidget(refresh);
    bar->addStretch();
    lay->addLayout(bar);

    auto *shortageTitle = new QLabel(QStringLiteral("待处理缺书"));
    shortageTitle->setObjectName(QStringLiteral("sectionTitle"));
    lay->addWidget(shortageTitle);

    m_shortageTable = createTable({QStringLiteral("登记号"), QStringLiteral("书号"),
                                   QStringLiteral("书名"), QStringLiteral("指定供应商"),
                                   QStringLiteral("数量"), QStringLiteral("登记日期"),
                                   QStringLiteral("来源"), QStringLiteral("状态")});
    lay->addWidget(m_shortageTable, 1);

    auto *poBar = new QHBoxLayout;
    poBar->setSpacing(12);
    auto *poTitle = new QLabel(QStringLiteral("采购单"));
    poTitle->setObjectName(QStringLiteral("sectionTitle"));
    auto *receive = toolButton(QStringLiteral("到货处理"), QStringLiteral("toolBtn"));
    poBar->addWidget(poTitle);
    poBar->addWidget(receive);
    poBar->addStretch();
    lay->addLayout(poBar);

    m_purchaseTable = createTable({QStringLiteral("采购单号"), QStringLiteral("供应商"),
                                   QStringLiteral("采购日期"), QStringLiteral("状态"),
                                   QStringLiteral("金额")});
    lay->addWidget(m_purchaseTable, 1);

    QSqlQuery query(Db::connection());
    if (query.exec(QStringLiteral("SELECT supplier_id, supplier_name FROM supplier ORDER BY supplier_id"))) {
        while (query.next())
            m_supplierCombo->addItem(query.value(1).toString(), query.value(0).toInt());
    }

    connect(gen, &QPushButton::clicked, this, &MainWindow::createPurchase);
    connect(receive, &QPushButton::clicked, this, &MainWindow::receivePurchase);
    connect(refresh, &QPushButton::clicked, this, [this]() {
        refreshShortages();
        refreshPurchases();
    });

    refreshShortages();
    refreshPurchases();
    return page;
}

void MainWindow::refreshShortages()
{
    if (!m_shortageTable)
        return;
    fill(m_shortageTable,
         QStringLiteral("SELECT shortage_id, book_no, book_title, "
                        "IFNULL(supplier_name, '—'), quantity, reg_date, source, status "
                        "FROM v_shortage_list ORDER BY shortage_id"));
}

void MainWindow::refreshPurchases()
{
    if (!m_purchaseTable)
        return;
    fill(m_purchaseTable,
         QStringLiteral("SELECT po.po_no, s.supplier_name, po.order_date, po.status, po.total_amount "
                        "FROM purchase_order po JOIN supplier s ON s.supplier_id = po.supplier_id "
                        "ORDER BY po.order_date DESC, po.po_no DESC"));
}

void MainWindow::createPurchase()
{
    if (!m_supplierCombo || m_supplierCombo->count() == 0) {
        QMessageBox::warning(this, QStringLiteral("生成采购单"), QStringLiteral("没有可用供应商"));
        return;
    }

    const int supplierId = m_supplierCombo->currentData().toInt();

    QSqlQuery query(Db::connection());
    query.prepare(QStringLiteral("CALL p_generate_purchase(?, @po)"));
    query.addBindValue(supplierId);
    if (!query.exec()) {
        const QString err = query.lastError().text();
        Db::connection().rollback();
        QMessageBox::critical(this, QStringLiteral("生成采购单失败"), err);
        return;
    }
    query.finish();

    QString poNo;
    QSqlQuery msgQuery(Db::connection());
    if (msgQuery.exec(QStringLiteral("SELECT @po")) && msgQuery.next())
        poNo = msgQuery.value(0).toString();

    QMessageBox::information(this, QStringLiteral("生成采购单"),
                             QStringLiteral("已生成采购单：%1").arg(poNo));
    statusBar()->showMessage(QStringLiteral("采购单 %1 已生成").arg(poNo));
    refreshShortages();
    refreshPurchases();
}

void MainWindow::receivePurchase()
{
    if (!m_purchaseTable || m_purchaseTable->currentRow() < 0) {
        QMessageBox::warning(this, QStringLiteral("到货处理"), QStringLiteral("请先选择一张采购单"));
        return;
    }

    const int row = m_purchaseTable->currentRow();
    const QString poNo = m_purchaseTable->item(row, 0)->text();
    const QString status = m_purchaseTable->item(row, 3)->text();

    if (status != QStringLiteral("已下单")) {
        QMessageBox::warning(this, QStringLiteral("到货处理"),
                             QStringLiteral("采购单 %1 当前状态为“%2”，不能到货。").arg(poNo, status));
        return;
    }

    const auto answer = QMessageBox::question(
        this, QStringLiteral("确认到货"),
        QStringLiteral("确定采购单 %1 已到货吗？\n将增加库存并解决对应缺书。").arg(poNo),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    QSqlQuery query(Db::connection());
    query.prepare(QStringLiteral("CALL p_receive_purchase(?, @msg)"));
    query.addBindValue(poNo);
    if (!query.exec()) {
        const QString err = query.lastError().text();
        Db::connection().rollback();
        QMessageBox::critical(this, QStringLiteral("到货处理失败"), err);
        return;
    }
    query.finish();

    QSqlQuery msgQuery(Db::connection());
    QString msg = QStringLiteral("到货入库成功");
    if (msgQuery.exec(QStringLiteral("SELECT @msg")) && msgQuery.next())
        msg = msgQuery.value(0).toString();

    QMessageBox::information(this, QStringLiteral("到货处理"), msg);
    statusBar()->showMessage(msg);
    refreshPurchases();
    refreshShortages();
    refreshBooks();
}

QWidget *MainWindow::makeSupplierPage()
{
    auto *page = new QWidget;
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(34, 30, 34, 26);
    lay->setSpacing(10);

    lay->addWidget(pageHeader(QStringLiteral("供应商管理"),
                              QStringLiteral("供应商信息与图书供货关系（当前只读）")));

    auto *supTitle = new QLabel(QStringLiteral("供应商"));
    supTitle->setObjectName(QStringLiteral("sectionTitle"));
    lay->addWidget(supTitle);

    m_supplierTable = createTable({QStringLiteral("编号"), QStringLiteral("名称"),
                                   QStringLiteral("联系人"), QStringLiteral("电话"),
                                   QStringLiteral("邮箱"), QStringLiteral("地址")});
    lay->addWidget(m_supplierTable, 1);

    auto *supplyTitle = new QLabel(QStringLiteral("供货关系"));
    supplyTitle->setObjectName(QStringLiteral("sectionTitle"));
    lay->addWidget(supplyTitle);

    m_supplyTable = createTable({QStringLiteral("书号"), QStringLiteral("书名"),
                                 QStringLiteral("供应商"), QStringLiteral("供货价"),
                                 QStringLiteral("到货周期(天)")});
    lay->addWidget(m_supplyTable, 1);

    refreshSuppliers();
    return page;
}

void MainWindow::refreshSuppliers()
{
    if (m_supplierTable) {
        fill(m_supplierTable,
             QStringLiteral("SELECT supplier_id, supplier_name, contact, phone, email, address "
                            "FROM supplier ORDER BY supplier_id"));
    }
    if (m_supplyTable) {
        fill(m_supplyTable,
             QStringLiteral("SELECT bs.book_no, b.title, s.supplier_name, bs.supply_price, bs.lead_days "
                            "FROM book_supplier bs "
                            "JOIN book b ON b.book_no = bs.book_no "
                            "JOIN supplier s ON s.supplier_id = bs.supplier_id "
                            "ORDER BY s.supplier_name, bs.book_no"));
    }
}

void MainWindow::adjustBalance()
{
    if (!m_customerTable || m_customerTable->currentRow() < 0) {
        QMessageBox::warning(this, QStringLiteral("调整余额"), QStringLiteral("请先选择一位客户"));
        return;
    }

    const int row = m_customerTable->currentRow();
    const QString customerId = m_customerTable->item(row, 0)->text();
    const QString customerName = m_customerTable->item(row, 1)->text();
    const QString balance = m_customerTable->item(row, 2)->text();

    bool ok = false;
    const double amount = QInputDialog::getDouble(
        this, QStringLiteral("调整余额"),
        QStringLiteral("%1 当前余额 ￥%2\n变动金额（正数充值，负数扣款）：")
            .arg(customerName, balance),
        0.0, -100000.0, 100000.0, 2, &ok);
    if (!ok || amount == 0.0)
        return;

    const QString memo = QInputDialog::getText(
        this, QStringLiteral("备注"), QStringLiteral("备注（可空）："));

    QSqlQuery query(Db::connection());
    query.prepare(QStringLiteral("CALL p_add_balance(?, ?, ?, @msg)"));
    query.addBindValue(customerId);
    query.addBindValue(amount);
    query.addBindValue(memo);
    if (!query.exec()) {
        const QString err = query.lastError().text();
        Db::connection().rollback();
        QMessageBox::critical(this, QStringLiteral("调整余额失败"), err);
        return;
    }
    query.finish();

    QSqlQuery msgQuery(Db::connection());
    QString msg = QStringLiteral("余额调整成功");
    if (msgQuery.exec(QStringLiteral("SELECT @msg")) && msgQuery.next())
        msg = msgQuery.value(0).toString();

    QMessageBox::information(this, QStringLiteral("调整余额"), msg);
    statusBar()->showMessage(msg);
    refreshCustomers();
}

void MainWindow::editCustomer()
{
    if (!m_customerTable || m_customerTable->currentRow() < 0) {
        QMessageBox::warning(this, QStringLiteral("编辑资料"), QStringLiteral("请先选择一位客户"));
        return;
    }
    const int row = m_customerTable->currentRow();
    const QString customerId = m_customerTable->item(row, 0)->text();

    QSqlQuery query(Db::connection());
    query.prepare(QStringLiteral("SELECT name, address, phone, email FROM customer WHERE customer_id = ?"));
    query.addBindValue(customerId);
    if (!query.exec() || !query.next()) {
        QMessageBox::critical(this, QStringLiteral("编辑资料"), QStringLiteral("读取客户资料失败"));
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("编辑客户资料"));
    auto *form = new QFormLayout(&dialog);
    auto *name = new QLineEdit(query.value(0).toString());
    auto *address = new QLineEdit(query.value(1).toString());
    auto *phone = new QLineEdit(query.value(2).toString());
    auto *email = new QLineEdit(query.value(3).toString());
    form->addRow(QStringLiteral("姓名"), name);
    form->addRow(QStringLiteral("地址"), address);
    form->addRow(QStringLiteral("电话"), phone);
    form->addRow(QStringLiteral("邮箱"), email);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);

    if (dialog.exec() != QDialog::Accepted)
        return;
    if (name->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("编辑资料"), QStringLiteral("姓名不能为空"));
        return;
    }

    QSqlQuery update(Db::connection());
    update.prepare(QStringLiteral(
        "UPDATE customer SET name = ?, address = ?, phone = ?, email = ? WHERE customer_id = ?"));
    update.addBindValue(name->text().trimmed());
    update.addBindValue(address->text().trimmed());
    update.addBindValue(phone->text().trimmed());
    update.addBindValue(email->text().trimmed());
    update.addBindValue(customerId);
    if (!update.exec()) {
        QMessageBox::critical(this, QStringLiteral("编辑资料失败"), update.lastError().text());
        return;
    }

    statusBar()->showMessage(QStringLiteral("客户资料已更新"));
    refreshCustomers();
}

void MainWindow::adjustCredit()
{
    if (!m_customerTable || m_customerTable->currentRow() < 0) {
        QMessageBox::warning(this, QStringLiteral("调整信用"), QStringLiteral("请先选择一位客户"));
        return;
    }
    const int row = m_customerTable->currentRow();
    const QString customerId = m_customerTable->item(row, 0)->text();
    const QString customerName = m_customerTable->item(row, 1)->text();
    const int currentLevel = m_customerTable->item(row, 3)->text().toInt();

    bool ok = false;
    const int level = QInputDialog::getInt(
        this, QStringLiteral("调整信用等级"),
        QStringLiteral("客户：%1\n当前等级：%2 级\n新等级（1-5）：").arg(customerName).arg(currentLevel),
        currentLevel, 1, 5, 1, &ok);
    if (!ok || level == currentLevel)
        return;

    QSqlQuery update(Db::connection());
    update.prepare(QStringLiteral("UPDATE customer SET credit_level = ? WHERE customer_id = ?"));
    update.addBindValue(level);
    update.addBindValue(customerId);
    if (!update.exec()) {
        QMessageBox::critical(this, QStringLiteral("调整信用失败"), update.lastError().text());
        return;
    }

    statusBar()->showMessage(QStringLiteral("信用等级已调整为 %1 级").arg(level));
    refreshCustomers();
}

void MainWindow::showOrderDetail()
{
    if (!m_orderTable || m_orderTable->currentRow() < 0) {
        QMessageBox::warning(this, QStringLiteral("订单详情"), QStringLiteral("请先选择一条订单"));
        return;
    }
    const QString orderNo = m_orderTable->item(m_orderTable->currentRow(), 0)->text();

    QSqlQuery head(Db::connection());
    head.prepare(QStringLiteral(
        "SELECT o.order_no, o.order_date, c.name, o.status, o.total_amount, o.ship_address, "
        "o.paid_amount FROM orders o JOIN customer c ON c.customer_id = o.customer_id "
        "WHERE o.order_no = ?"));
    head.addBindValue(orderNo);
    if (!head.exec() || !head.next()) {
        QMessageBox::critical(this, QStringLiteral("订单详情"), QStringLiteral("读取订单失败"));
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("订单详情"));
    dialog.resize(720, 460);
    auto *layout = new QVBoxLayout(&dialog);

    auto *info = new QLabel(QStringLiteral(
        "订单号：%1\n客户：%2\n状态：%3\n下单时间：%4\n收货地址：%5")
        .arg(head.value(0).toString(), head.value(2).toString(), head.value(3).toString(),
             cellText(head.value(1)), head.value(5).toString()));
    info->setObjectName(QStringLiteral("pageSub"));
    layout->addWidget(info);

    auto *table = createTable({QStringLiteral("书名"), QStringLiteral("数量"),
                               QStringLiteral("单价"), QStringLiteral("折扣"),
                               QStringLiteral("小计")});
    QSqlQuery items(Db::connection());
    items.prepare(QStringLiteral(
        "SELECT b.title, oi.quantity, oi.unit_price, oi.discount, oi.amount "
        "FROM order_item oi JOIN book b ON b.book_no = oi.book_no WHERE oi.order_no = ?"));
    items.addBindValue(orderNo);
    if (items.exec()) {
        while (items.next()) {
            const int row = table->rowCount();
            table->insertRow(row);
            for (int col = 0; col < 5; ++col)
                table->setItem(row, col, new QTableWidgetItem(cellText(items.value(col))));
        }
    }
    table->resizeColumnsToContents();
    layout->addWidget(table, 1);

    auto *total = new QLabel(QStringLiteral("订单金额：￥%1  已付：￥%2")
        .arg(cellText(head.value(4)), cellText(head.value(6))));
    total->setObjectName(QStringLiteral("sectionTitle"));
    layout->addWidget(total);

    auto *close = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(close, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(close);

    dialog.exec();
}

void MainWindow::cancelOrder()
{
    if (!m_orderTable || m_orderTable->currentRow() < 0) {
        QMessageBox::warning(this, QStringLiteral("取消订单"), QStringLiteral("请先选择一条订单"));
        return;
    }
    const int row = m_orderTable->currentRow();
    const QString orderNo = m_orderTable->item(row, 0)->text();
    const QString status = m_orderTable->item(row, 3)->text();

    if (status != QStringLiteral("待付款") && status != QStringLiteral("已付款")) {
        QMessageBox::warning(this, QStringLiteral("取消订单"),
                             QStringLiteral("订单 %1 当前状态为“%2”，不能取消。").arg(orderNo, status));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("确认取消"),
                              QStringLiteral("确定取消订单 %1 吗？").arg(orderNo),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;

    QSqlQuery query(Db::connection());
    query.prepare(QStringLiteral("CALL p_cancel_order(?, @msg)"));
    query.addBindValue(orderNo);
    if (!query.exec()) {
        const QString err = query.lastError().text();
        Db::connection().rollback();
        QMessageBox::critical(this, QStringLiteral("取消订单失败"), err);
        return;
    }
    query.finish();

    QSqlQuery msgQuery(Db::connection());
    QString msg = QStringLiteral("订单已取消");
    if (msgQuery.exec(QStringLiteral("SELECT @msg")) && msgQuery.next())
        msg = msgQuery.value(0).toString();

    QMessageBox::information(this, QStringLiteral("取消订单"), msg);
    statusBar()->showMessage(msg);
    refreshOrders();
}

void MainWindow::setExpressNo()
{
    if (!m_shipmentTable || m_shipmentTable->currentRow() < 0) {
        QMessageBox::warning(this, QStringLiteral("运单号"), QStringLiteral("请先选择一条发货单"));
        return;
    }
    const int row = m_shipmentTable->currentRow();
    const QString shipNo = m_shipmentTable->item(row, 0)->text();
    const QString current = m_shipmentTable->item(row, 3)->text();

    bool ok = false;
    const QString express = QInputDialog::getText(
        this, QStringLiteral("填写运单号"),
        QStringLiteral("发货单 %1\n运单号（留空可清除）：").arg(shipNo),
        QLineEdit::Normal, current, &ok);
    if (!ok)
        return;

    QSqlQuery query(Db::connection());
    if (express.trimmed().isEmpty()) {
        query.prepare(QStringLiteral("UPDATE shipment SET express_no = NULL WHERE ship_no = ?"));
        query.addBindValue(shipNo);
    } else {
        query.prepare(QStringLiteral("UPDATE shipment SET express_no = ? WHERE ship_no = ?"));
        query.addBindValue(express.trimmed());
        query.addBindValue(shipNo);
    }
    if (!query.exec()) {
        QMessageBox::critical(this, QStringLiteral("保存运单号失败"), query.lastError().text());
        return;
    }

    statusBar()->showMessage(QStringLiteral("运单号已更新"));
    refreshShipments();
}
