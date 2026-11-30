CREATE TABLE IF NOT EXISTS featured_dish (slot TINYINT PRIMARY KEY, product_id INT NULL, FOREIGN KEY(product_id) REFERENCES products(id)) ENGINE=InnoDB;
INSERT IGNORE INTO featured_dish(slot,product_id) VALUES(1,NULL);
