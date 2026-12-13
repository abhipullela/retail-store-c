#!/bin/bash
# Installs the Online Retail Store on Ubuntu/Debian. Run from anywhere; needs sudo.
set -e
cd "$(dirname "$0")/.."

echo "[1/6] Installing packages..."
sudo apt-get update -y
sudo apt-get install -y apache2 mysql-server build-essential libmysqlclient-dev \
                        libcrypt-dev openssl curl

echo "[2/6] Enabling Apache CGI..."
sudo a2enmod cgid >/dev/null
sudo a2enconf serve-cgi-bin >/dev/null
sudo systemctl enable --now mysql apache2
sudo systemctl restart apache2

echo "[3/6] Creating database and application user..."
sudo mysql <<'SQL'
CREATE DATABASE IF NOT EXISTS retail CHARACTER SET utf8mb4;
CREATE USER IF NOT EXISTS 'retail'@'localhost' IDENTIFIED BY 'retail123';
GRANT ALL PRIVILEGES ON retail.* TO 'retail'@'localhost';
FLUSH PRIVILEGES;
SQL

echo "[4/6] Creating directories, config and permissions..."
./scripts/setup_system.sh

echo "[5/6] Loading schema, sample products and demo users..."
./scripts/db_init.sh

echo "[6/6] Compiling and installing the CGI programs..."
make clean
make install

echo
echo "Installed. Open http://localhost/cgi-bin/login.cgi"
echo "  Admin:    admin@retail.local / admin123"
echo "  Customer: cust@retail.local  / cust123"
