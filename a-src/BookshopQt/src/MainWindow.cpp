#include "MainWindow.h"

#include "LoginDialog.h"
#include "UiUtil.h"
#include "db/Database.h"
#include "pages/BookPage.h"
#include "pages/PurchasePage.h"
#include "pages/ResourcesPage.h"
#include "pages/ShortagePage.h"
#include "pages/StockPage.h"
#include "pages/SupplierPage.h"

#include <QAction>
#include <QApplication>
#include <QMenuBar>
#include <QStatusBar>
#include <QTabWidget>

MainWindow::MainWindow(Database& db, const Staff& staff, QWidget* parent)
    : QMainWindow(parent), db_(db), staff_(staff)
{
    setWindowTitle(QStringLiteral("网上书店管理系统（A 端 · 供书目录 / 库存 / 采购 / 供应商）"));
    resize(1100, 700);

    bookPage_ = new BookPage(db_, this);
    stockPage_ = new StockPage(db_, this);
    shortagePage_ = new ShortagePage(db_, this);
    purchasePage_ = new PurchasePage(db_, this);
    supplierPage_ = new SupplierPage(db_, this);
    resourcesPage_ = new ResourcesPage(db_, this);

    tabs_ = new QTabWidget(this);
    tabs_->addTab(bookPage_, QStringLiteral("图书目录"));
    tabs_->addTab(stockPage_, QStringLiteral("库存"));
    tabs_->addTab(shortagePage_, QStringLiteral("缺书登记"));
    tabs_->addTab(purchasePage_, QStringLiteral("采购"));
    tabs_->addTab(supplierPage_, QStringLiteral("供应商"));
    tabs_->addTab(resourcesPage_, QStringLiteral("基础资料"));
    setCentralWidget(tabs_);

    /* 切到某个标签页时自动刷新，避免看到过期数据 */
    connect(tabs_, &QTabWidget::currentChanged, this, [this](int index) {
        switch (index)
        {
        case 0: bookPage_->refresh(); break;
        case 1: stockPage_->refresh(); break;
        case 2: shortagePage_->refresh(); break;
        case 3: purchasePage_->refresh(); break;
        case 4: supplierPage_->refresh(); break;
        case 5: resourcesPage_->refresh(); break;
        default: break;
        }
    });

    auto* fileMenu = menuBar()->addMenu(QStringLiteral("文件"));
    auto* logoutAction = fileMenu->addAction(QStringLiteral("注销并重新登录"));
    connect(logoutAction, &QAction::triggered, this, &MainWindow::logout);
    fileMenu->addSeparator();
    auto* exitAction = fileMenu->addAction(QStringLiteral("退出"));
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

    refreshAll();
    updateStatusBar();
}

void MainWindow::refreshAll()
{
    bookPage_->refresh();
    stockPage_->refresh();
    shortagePage_->refresh();
    purchasePage_->refresh();
    supplierPage_->refresh();
    resourcesPage_->refresh();
}

void MainWindow::updateStatusBar()
{
    statusBar()->showMessage(
        QStringLiteral("当前用户：%1（%2）  数据库：%3")
            .arg(U8(staff_.name), U8(staff_.role), QStringLiteral("已连接")));
}

void MainWindow::selectTab(int index)
{
    if (index >= 0 && index < tabs_->count())
        tabs_->setCurrentIndex(index);
}

void MainWindow::logout()
{
    hide();

    LoginDialog dlg(db_, this);
    if (dlg.exec() != QDialog::Accepted)
    {
        /* 取消登录就退出程序，避免留下一个没人操作的后台窗口 */
        qApp->quit();
        return;
    }

    staff_ = dlg.staff();
    setWindowTitle(QStringLiteral("网上书店管理系统（A 端） - %1").arg(U8(staff_.name)));
    refreshAll();
    updateStatusBar();
    show();
}
