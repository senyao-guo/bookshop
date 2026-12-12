/* Web 端受限账号（可选，需要 root 执行）
   密码仅用于课程演示；正式环境请改密码并用环境变量 BOOKSHOP_DB_PASSWORD 覆盖。
*/
CREATE USER IF NOT EXISTS 'bookshop'@'localhost' IDENTIFIED BY 'Bookshop@123';
CREATE USER IF NOT EXISTS 'bookshop'@'127.0.0.1' IDENTIFIED BY 'Bookshop@123';

GRANT ALL PRIVILEGES ON bookshop.* TO 'bookshop'@'localhost';
GRANT ALL PRIVILEGES ON bookshop.* TO 'bookshop'@'127.0.0.1';

FLUSH PRIVILEGES;
