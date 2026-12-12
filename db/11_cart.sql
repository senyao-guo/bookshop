/* 购物车（跨登录保留）：按客户 + 书号唯一；执行时用 -D bookshop 指定库 */
CREATE TABLE IF NOT EXISTS cart_item (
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
