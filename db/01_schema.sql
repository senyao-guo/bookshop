DROP DATABASE IF EXISTS bookshop;
CREATE DATABASE bookshop DEFAULT CHARACTER SET utf8mb4;
USE bookshop;

/* 1. 出版社 */
CREATE TABLE publisher (
    pub_id    INT AUTO_INCREMENT PRIMARY KEY COMMENT '出版社编号',
    pub_name  VARCHAR(60) NOT NULL UNIQUE COMMENT '出版社名称',
    contact   VARCHAR(20)  COMMENT '联系人',
    phone     VARCHAR(20)  COMMENT '联系电话',
    email     VARCHAR(60)  COMMENT '电子邮箱',
    address   VARCHAR(120) COMMENT '地址'
) ENGINE = InnoDB COMMENT = '出版社';
 
/* 2. 丛书（一个书号之外的成套书目） */
CREATE TABLE series (
    series_id    INT AUTO_INCREMENT PRIMARY KEY COMMENT '丛书编号',
    series_name  VARCHAR(80) NOT NULL UNIQUE COMMENT '丛书名',
    pub_id       INT COMMENT '出版该丛书的出版社',
    volume_count INT NOT NULL DEFAULT 0 COMMENT '丛书包含的册数',
    CONSTRAINT fk_series_pub FOREIGN KEY (pub_id) REFERENCES publisher(pub_id)
) ENGINE = InnoDB COMMENT = '丛书';
 
/* 3. 图书：书目信息 + 库存 */
CREATE TABLE book (
    book_no       VARCHAR(20) PRIMARY KEY COMMENT '书号（ISBN）',
    title         VARCHAR(120) NOT NULL COMMENT '书名',
    pub_id        INT NOT NULL COMMENT '出版社',
    price         DECIMAL(8,2) NOT NULL DEFAULT 0 COMMENT '定价',
    stock         INT NOT NULL DEFAULT 0 COMMENT '存货量',
    min_stock     INT NOT NULL DEFAULT 5 COMMENT '最低存书量，低于此值触发缺书登记',
    series_id     INT NULL COMMENT '所属丛书，非丛书为空',
    volume_no     INT NULL COMMENT '在丛书中的册次',
    location_code VARCHAR(20) COMMENT '库存存放位置',
    catalog       TEXT COMMENT '本书目录（可选）',
    cover_url     VARCHAR(200) COMMENT '封皮图片地址（可选）',
    publish_date  DATE COMMENT '出版日期',
    CONSTRAINT ck_book_price CHECK (price >= 0),
    CONSTRAINT ck_book_stock CHECK (stock >= 0),
    CONSTRAINT fk_book_pub    FOREIGN KEY (pub_id)    REFERENCES publisher(pub_id),
    CONSTRAINT fk_book_series FOREIGN KEY (series_id) REFERENCES series(series_id)
) ENGINE = InnoDB COMMENT = '图书书目及库存';
 
/* 4. 作者 */
CREATE TABLE author (
    author_id   INT AUTO_INCREMENT PRIMARY KEY COMMENT '作者编号',
    author_name VARCHAR(40) NOT NULL COMMENT '作者姓名'
) ENGINE = InnoDB COMMENT = '作者';
 
/* 5. 图书—作者（有序，一本书最多 4 位作者） */
CREATE TABLE book_author (
    book_no      VARCHAR(20) NOT NULL COMMENT '书号',
    author_id    INT NOT NULL COMMENT '作者编号',
    author_order TINYINT NOT NULL COMMENT '第几作者（1～4）',
    PRIMARY KEY (book_no, author_id),
    UNIQUE KEY uk_book_author_order (book_no, author_order),
    CONSTRAINT ck_author_order CHECK (author_order BETWEEN 1 AND 4),
    CONSTRAINT fk_ba_book   FOREIGN KEY (book_no)   REFERENCES book(book_no),
    CONSTRAINT fk_ba_author FOREIGN KEY (author_id) REFERENCES author(author_id)
) ENGINE = InnoDB COMMENT = '图书作者关系（有序）';
 
/* 6. 关键字（一本书最多 10 个） */
CREATE TABLE keyword (
    keyword_id   INT AUTO_INCREMENT PRIMARY KEY COMMENT '关键字编号',
    keyword_name VARCHAR(30) NOT NULL UNIQUE COMMENT '关键字'
) ENGINE = InnoDB COMMENT = '关键字';
 
CREATE TABLE book_keyword (
    book_no       VARCHAR(20) NOT NULL COMMENT '书号',
    keyword_id    INT NOT NULL COMMENT '关键字编号',
    keyword_order TINYINT NOT NULL DEFAULT 1 COMMENT '关键字顺序（1～10）',
    PRIMARY KEY (book_no, keyword_id),
    CONSTRAINT fk_bk_book FOREIGN KEY (book_no)    REFERENCES book(book_no),
    CONSTRAINT fk_bk_kw   FOREIGN KEY (keyword_id) REFERENCES keyword(keyword_id)
) ENGINE = InnoDB COMMENT = '图书关键字关系';
 
/* 7. 供应商与供货关系 */
CREATE TABLE supplier (
    supplier_id   INT AUTO_INCREMENT PRIMARY KEY COMMENT '供应商编号',
    supplier_name VARCHAR(80) NOT NULL COMMENT '供应商名称',
    contact       VARCHAR(20) COMMENT '联系人',
    phone         VARCHAR(20) COMMENT '联系电话',
    email         VARCHAR(60) COMMENT '电子邮箱',
    address       VARCHAR(120) COMMENT '地址'
) ENGINE = InnoDB COMMENT = '供应商';
 
CREATE TABLE book_supplier (
    book_no      VARCHAR(20) NOT NULL COMMENT '书号',
    supplier_id  INT NOT NULL COMMENT '供应商编号',
    supply_price DECIMAL(8,2) COMMENT '供货价',
    lead_days    INT DEFAULT 7 COMMENT '到货周期（天）',
    PRIMARY KEY (book_no, supplier_id),
    CONSTRAINT fk_bs_book FOREIGN KEY (book_no)     REFERENCES book(book_no),
    CONSTRAINT fk_bs_sup  FOREIGN KEY (supplier_id) REFERENCES supplier(supplier_id)
) ENGINE = InnoDB COMMENT = '图书供货关系（一书可多供应商）';

/* 8. 信用等级（五级，决定折扣与透支额度） */
CREATE TABLE credit_level (
    level           TINYINT PRIMARY KEY COMMENT '信用等级 1～5',
    discount        DECIMAL(4,2) NOT NULL COMMENT '折扣率，0.90 表示九折',
    can_overdraft   TINYINT(1) NOT NULL DEFAULT 0 COMMENT '能否先发货后付款',
    overdraft_limit DECIMAL(10,2) NULL COMMENT '透支额度，NULL 表示不限',
    CONSTRAINT ck_level      CHECK (level BETWEEN 1 AND 5),
    CONSTRAINT ck_discount   CHECK (discount > 0 AND discount <= 1)
) ENGINE = InnoDB COMMENT = '客户信用等级规则';
 
/* 9. 客户 */
CREATE TABLE customer (
    customer_id VARCHAR(20) PRIMARY KEY COMMENT '网上ID',
    password    VARCHAR(64) NOT NULL COMMENT '登录密码（存哈希值）',
    name        VARCHAR(40) NOT NULL COMMENT '客户名称',
    address     VARCHAR(150) COMMENT '地址',
    phone       VARCHAR(20),
    email       VARCHAR(60),
    balance     DECIMAL(10,2) NOT NULL DEFAULT 0 COMMENT '账户余额',
    credit_level TINYINT NOT NULL DEFAULT 1 COMMENT '信用等级',
    total_buy   DECIMAL(12,2) NOT NULL DEFAULT 0 COMMENT '累计购书总金额',
    reg_date    DATETIME DEFAULT CURRENT_TIMESTAMP COMMENT '注册时间',
    CONSTRAINT fk_cust_level FOREIGN KEY (credit_level) REFERENCES credit_level(level)
) ENGINE = InnoDB COMMENT = '客户';
 
/* 10. 缺书登记（同一书号只允许一条未解决记录，由唯一索引硬约束） */
CREATE TABLE shortage (
    shortage_id INT AUTO_INCREMENT PRIMARY KEY COMMENT '缺书登记号',
    book_no     VARCHAR(20) NULL COMMENT '书号，书目未知时为空',
    book_title  VARCHAR(120) COMMENT '书名（书目未知时记录）',
    pub_name    VARCHAR(60) COMMENT '出版社（书目未知时记录）',
    supplier_id INT NULL COMMENT '指定供应商',
    quantity    SMALLINT NOT NULL COMMENT '缺书数量',
    reg_date    DATE NOT NULL DEFAULT (CURDATE()) COMMENT '登记日期',
    source      ENUM('直接登记','库存下限','顾客请求') NOT NULL DEFAULT '直接登记' COMMENT '产生方式',
    customer_id VARCHAR(20) NULL COMMENT '提出请求的顾客',
    status      ENUM('待处理','已下采购单','已解决') NOT NULL DEFAULT '待处理' COMMENT '处理状态',
    /* 未解决时等于书号，已解决时为 NULL；配合唯一索引实现“同书不重复” */
    active_book_no VARCHAR(20)
        GENERATED ALWAYS AS (IF(status <> '已解决', book_no, NULL)) STORED
        COMMENT '未解决书号（唯一约束用）',
    CONSTRAINT ck_short_qty CHECK (quantity > 0),
    KEY idx_short_book (book_no),
    UNIQUE KEY uk_shortage_active (active_book_no),
    CONSTRAINT fk_short_book FOREIGN KEY (book_no)     REFERENCES book(book_no),
    CONSTRAINT fk_short_sup  FOREIGN KEY (supplier_id) REFERENCES supplier(supplier_id),
    CONSTRAINT fk_short_cust FOREIGN KEY (customer_id) REFERENCES customer(customer_id)
) ENGINE = InnoDB COMMENT = '缺书登记';
 
/* 11. 采购单与采购明细 */
CREATE TABLE purchase_order (
    po_no        VARCHAR(20) PRIMARY KEY COMMENT '采购单号',
    supplier_id  INT NOT NULL COMMENT '供应商',
    order_date   DATE NOT NULL DEFAULT (CURDATE()) COMMENT '采购日期',
    status       ENUM('已下单','已到货','已取消') NOT NULL DEFAULT '已下单',
    total_amount DECIMAL(10,2) NOT NULL DEFAULT 0 COMMENT '采购金额',
    CONSTRAINT fk_po_sup FOREIGN KEY (supplier_id) REFERENCES supplier(supplier_id)
) ENGINE = InnoDB COMMENT = '采购单';
 
CREATE TABLE purchase_item (
    po_no          VARCHAR(20) NOT NULL COMMENT '采购单号',
    book_no        VARCHAR(20) NOT NULL COMMENT '书号',
    quantity       INT NOT NULL COMMENT '采购数量',
    purchase_price DECIMAL(8,2) NOT NULL DEFAULT 0 COMMENT '采购单价',
    PRIMARY KEY (po_no, book_no),
    CONSTRAINT ck_pi_qty CHECK (quantity > 0),
    CONSTRAINT fk_pi_po   FOREIGN KEY (po_no)   REFERENCES purchase_order(po_no),
    CONSTRAINT fk_pi_book FOREIGN KEY (book_no) REFERENCES book(book_no)
) ENGINE = InnoDB COMMENT = '采购明细';
 
/* 12. 订单与订单明细 */
CREATE TABLE orders (
    order_no     VARCHAR(20) PRIMARY KEY COMMENT '订单号',
    order_date   DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP COMMENT '订货日期',
    customer_id  VARCHAR(20) NOT NULL COMMENT '客户',
    ship_address VARCHAR(150) COMMENT '发货地址',
    status       ENUM('待付款','已付款','部分发货','已发货','已完成','已取消')
                 NOT NULL DEFAULT '待付款' COMMENT '订单状态',
    total_amount DECIMAL(10,2) NOT NULL DEFAULT 0 COMMENT '订单金额',
    paid_amount  DECIMAL(10,2) NOT NULL DEFAULT 0 COMMENT '已付金额',
    CONSTRAINT fk_ord_cust FOREIGN KEY (customer_id) REFERENCES customer(customer_id)
) ENGINE = InnoDB COMMENT = '顾客订单';
 
CREATE TABLE order_item (
    order_no   VARCHAR(20) NOT NULL COMMENT '订单号',
    book_no    VARCHAR(20) NOT NULL COMMENT '书号',
    quantity   INT NOT NULL COMMENT '订书数量',
    unit_price DECIMAL(8,2) NOT NULL DEFAULT 0 COMMENT '定价',
    discount   DECIMAL(4,2) NOT NULL DEFAULT 1.00 COMMENT '下单时的折扣',
    amount     DECIMAL(10,2) NOT NULL DEFAULT 0 COMMENT '小计金额',
    PRIMARY KEY (order_no, book_no),
    CONSTRAINT ck_oi_qty CHECK (quantity > 0),
    CONSTRAINT fk_oi_ord  FOREIGN KEY (order_no) REFERENCES orders(order_no),
    CONSTRAINT fk_oi_book FOREIGN KEY (book_no)  REFERENCES book(book_no)
) ENGINE = InnoDB COMMENT = '订单明细';

/* 13. 发货单与发货明细（一张订单可分次发货） */
CREATE TABLE shipment (
    ship_no    VARCHAR(20) PRIMARY KEY COMMENT '发货单号',
    order_no   VARCHAR(20) NOT NULL COMMENT '订单号',
    ship_date  DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP COMMENT '发货日期',
    express_no VARCHAR(30) COMMENT '运单号',
    amount     DECIMAL(10,2) NOT NULL DEFAULT 0 COMMENT '本次发货金额',
    status     ENUM('已发货','已签收') NOT NULL DEFAULT '已发货',
    CONSTRAINT fk_ship_ord FOREIGN KEY (order_no) REFERENCES orders(order_no)
) ENGINE = InnoDB COMMENT = '发货单';
 
CREATE TABLE shipment_item (
    ship_no  VARCHAR(20) NOT NULL COMMENT '发货单号',
    book_no  VARCHAR(20) NOT NULL COMMENT '书号',
    quantity INT NOT NULL COMMENT '发货数量',
    PRIMARY KEY (ship_no, book_no),
    CONSTRAINT ck_si_qty CHECK (quantity > 0),
    CONSTRAINT fk_si_ship FOREIGN KEY (ship_no) REFERENCES shipment(ship_no),
    CONSTRAINT fk_si_book FOREIGN KEY (book_no) REFERENCES book(book_no)
) ENGINE = InnoDB COMMENT = '发货明细';

/* 14. 员工账号（新增）：替代硬编码登录 */
CREATE TABLE staff (
    staff_id   VARCHAR(20) PRIMARY KEY COMMENT '员工账号',
    staff_name VARCHAR(40) NOT NULL COMMENT '姓名',
    password   VARCHAR(64) NOT NULL COMMENT '登录密码（SHA-256）',
    role       ENUM('管理员','库管','客服') NOT NULL DEFAULT '管理员' COMMENT '角色',
    status     ENUM('在职','离职') NOT NULL DEFAULT '在职' COMMENT '在职状态',
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP COMMENT '创建时间'
) ENGINE = InnoDB COMMENT = '员工账号';

/* 15. 客户余额流水（新增）：充值与扣款可追溯 */
CREATE TABLE balance_log (
    log_id         BIGINT AUTO_INCREMENT PRIMARY KEY COMMENT '流水号',
    customer_id    VARCHAR(20) NOT NULL COMMENT '客户',
    change_amount  DECIMAL(10,2) NOT NULL COMMENT '变动金额（正=入账，负=扣款）',
    balance_after  DECIMAL(10,2) NOT NULL COMMENT '变动后余额',
    type           ENUM('充值','订单支付','发货扣款','退款','调整') NOT NULL COMMENT '变动类型',
    order_no       VARCHAR(20) NULL COMMENT '关联订单（发货扣款时）',
    operator       VARCHAR(20) NULL COMMENT '操作员（书店端操作时）',
    memo           VARCHAR(60) NULL COMMENT '备注',
    created_at     DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP COMMENT '发生时间',
    KEY idx_blog_cust (customer_id),
    KEY idx_blog_order (order_no),
    KEY idx_blog_time (created_at),
    CONSTRAINT fk_blog_cust  FOREIGN KEY (customer_id) REFERENCES customer(customer_id),
    CONSTRAINT fk_blog_order FOREIGN KEY (order_no)    REFERENCES orders(order_no)
) ENGINE = InnoDB COMMENT = '客户余额流水';

/* 16. 采购单—缺书关联（新增）：一张采购单覆盖了哪些缺书记录 */
CREATE TABLE purchase_shortage (
    po_no       VARCHAR(20) NOT NULL COMMENT '采购单号',
    shortage_id INT NOT NULL COMMENT '缺书登记号',
    PRIMARY KEY (po_no, shortage_id),
    CONSTRAINT fk_ps_po     FOREIGN KEY (po_no)       REFERENCES purchase_order(po_no),
    CONSTRAINT fk_ps_short  FOREIGN KEY (shortage_id) REFERENCES shortage(shortage_id)
) ENGINE = InnoDB COMMENT = '采购单与缺书记录的关联';

/* 17. 购物车（新增）：跨登录保留，按客户 + 书号唯一 */
CREATE TABLE cart_item (
    customer_id VARCHAR(20) NOT NULL COMMENT '客户',
    book_no     VARCHAR(20) NOT NULL COMMENT '书号',
    quantity    INT NOT NULL DEFAULT 1 COMMENT '数量',
    added_at    DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP COMMENT '加入时间',
    updated_at  DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
                ON UPDATE CURRENT_TIMESTAMP COMMENT '更新时间',
    PRIMARY KEY (customer_id, book_no),
    CONSTRAINT ck_cart_qty  CHECK (quantity > 0),
    CONSTRAINT fk_cart_cust FOREIGN KEY (customer_id) REFERENCES customer(customer_id)
        ON DELETE CASCADE,
    CONSTRAINT fk_cart_book FOREIGN KEY (book_no) REFERENCES book(book_no)
        ON DELETE CASCADE
) ENGINE = InnoDB COMMENT = '购物车';
