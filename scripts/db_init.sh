#!/bin/bash
set -e
cd "$(dirname "$0")/.."

MYSQL="mysql -uretail -pretail123 retail"

echo "[1/3] Creating schema..."
$MYSQL < sql/schema.sql 2>/dev/null

echo "[2/3] Loading seed data..."
$MYSQL < sql/seed.sql 2>/dev/null

echo "[3/3] Creating demo users..."
ADMIN_HASH=$(openssl passwd -6 'admin123')
CUST_HASH=$(openssl passwd -6 'cust123')

$MYSQL 2>/dev/null <<EOF
INSERT INTO users (name,email,password_hash,role,phone,address) VALUES
 ('Store Admin','admin@retail.local','$ADMIN_HASH','admin','9999999999','HQ'),
 ('Demo Customer','cust@retail.local','$CUST_HASH','customer','8888888888','12 MG Road, Hyderabad');
EOF

echo "Done. Admin: admin@retail.local / admin123   Customer: cust@retail.local / cust123"
