USE retail;

INSERT INTO categories (name) VALUES
 ('Electronics'), ('Books'), ('Clothing'), ('Home & Kitchen'), ('Sports');

INSERT INTO products (category_id, name, description, price, stock) VALUES
 (1, 'Wireless Mouse',        '2.4GHz ergonomic wireless mouse',        599.00, 50),
 (1, 'USB-C Charger 30W',     'Fast charger with USB-C cable',          899.00, 40),
 (1, 'Bluetooth Earbuds',     'Noise isolating, 20h battery',          1999.00, 25),
 (1, 'Power Bank 10000mAh',   'Dual port portable charger',            1299.00, 30),
 (2, 'C Programming Language','Kernighan & Ritchie, 2nd edition',       450.00, 20),
 (2, 'Linux Systems Handbook','Practical guide to Linux internals',     799.00, 15),
 (2, 'Notebook A5 (pack of 3)','Ruled notebooks, 200 pages each',       250.00, 100),
 (3, 'Cotton T-Shirt',        'Unisex, regular fit',                    499.00, 60),
 (3, 'Denim Jeans',           'Slim fit, dark blue',                   1499.00, 35),
 (3, 'Hooded Sweatshirt',     'Fleece lined, grey',                    1199.00, 20),
 (4, 'Steel Water Bottle 1L', 'Insulated, keeps cold for 24h',          699.00, 45),
 (4, 'Non-stick Frying Pan',  '24cm induction base',                    849.00, 18),
 (4, 'LED Desk Lamp',         'Adjustable brightness, USB powered',     749.00, 22),
 (5, 'Yoga Mat',              '6mm anti-slip mat',                      599.00, 30),
 (5, 'Skipping Rope',         'Adjustable speed rope',                  199.00,  5);
