#!/bin/bash
set -e
sudo mkdir -p /etc/retail /var/log/retail /var/lib/retail/sessions

sudo tee /etc/retail/retail.conf >/dev/null <<'EOF'
db_host=localhost
db_user=retail
db_pass=retail123
db_name=retail
EOF

sudo chown root:www-data /etc/retail/retail.conf
sudo chmod 640 /etc/retail/retail.conf
sudo chown www-data:www-data /var/log/retail /var/lib/retail/sessions
sudo chmod 750 /var/log/retail
sudo chmod 700 /var/lib/retail/sessions
echo "System directories and config ready."
