-- Apply once to an existing v2 catalog; re-running preserves inventory.
START TRANSACTION;
INSERT INTO products(name,variant,photo,cents,stock) SELECT '叉烧溏心蛋拉面','标准碗','ramen',2800,20 WHERE NOT EXISTS (SELECT 1 FROM products WHERE name='叉烧溏心蛋拉面' AND variant='标准碗');
INSERT INTO products(name,variant,photo,cents,stock) SELECT '彩椒小炒面','标准份','noodles',1800,20 WHERE NOT EXISTS (SELECT 1 FROM products WHERE name='彩椒小炒面' AND variant='标准份');
INSERT INTO products(name,variant,photo,cents,stock) SELECT '葱香鲜肉汤饺','一碗','dumplings',2200,20 WHERE NOT EXISTS (SELECT 1 FROM products WHERE name='葱香鲜肉汤饺' AND variant='一碗');
INSERT INTO products(name,variant,photo,cents,stock) SELECT '番茄罗勒意面','标准份','pasta',2400,20 WHERE NOT EXISTS (SELECT 1 FROM products WHERE name='番茄罗勒意面' AND variant='标准份');
INSERT INTO products(name,variant,photo,cents,stock) SELECT '芝士牛肉汉堡','单个','burger',2600,20 WHERE NOT EXISTS (SELECT 1 FROM products WHERE name='芝士牛肉汉堡' AND variant='单个');
INSERT INTO products(name,variant,photo,cents,stock) SELECT '炙烤鸡肉卷','单份','wrap',2000,20 WHERE NOT EXISTS (SELECT 1 FROM products WHERE name='炙烤鸡肉卷' AND variant='单份');
INSERT INTO products(name,variant,photo,cents,stock) SELECT '黑橄榄芝士披萨','单人份','pizza',3200,20 WHERE NOT EXISTS (SELECT 1 FROM products WHERE name='黑橄榄芝士披萨' AND variant='单人份');
INSERT INTO products(name,variant,photo,cents,stock) SELECT '鲜虾香辣汤粉','标准碗','prawn',2800,20 WHERE NOT EXISTS (SELECT 1 FROM products WHERE name='鲜虾香辣汤粉' AND variant='标准碗');
COMMIT;
