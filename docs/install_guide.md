---
title: "Online Retail Store: Installation Guide"
author: "Abhinav"
---

# 1. Requirements

- Ubuntu 22.04 or 24.04 (other distributions are not supported), with sudo access
- Internet access for the packages
- About 500 MB of disk space

# 2. Quick install (recommended)

~~~
git clone https://github.com/abhipullela/retail-store-c.git
cd retail-store-c
./scripts/install.sh
~~~

The script installs Apache, MySQL, gcc and the libraries, enables CGI, creates the database and user, creates the config, log and session directories, loads the schema, sample data and demo users, and compiles and installs the programs. When it finishes, open **http://localhost/cgi-bin/login.cgi**.

# 3. Manual install

1. **Packages**

~~~
sudo apt update
sudo apt install -y apache2 mysql-server build-essential libmysqlclient-dev libcrypt-dev openssl curl
~~~

2. **Apache CGI**

~~~
sudo a2enmod cgid
sudo a2enconf serve-cgi-bin
sudo systemctl enable --now mysql apache2
sudo systemctl restart apache2
~~~

3. **Database and user**

~~~
sudo mysql -e "CREATE DATABASE IF NOT EXISTS retail CHARACTER SET utf8mb4;
CREATE USER IF NOT EXISTS 'retail'@'localhost' IDENTIFIED BY 'retail123';
GRANT ALL PRIVILEGES ON retail.* TO 'retail'@'localhost'; FLUSH PRIVILEGES;"
~~~

4. **System directories and configuration**

~~~
./scripts/setup_system.sh
~~~

This creates `/etc/retail/retail.conf` (database credentials, mode 0640, `root:www-data`), `/var/log/retail` (log) and `/var/lib/retail/sessions` (mode 0700), owned by `www-data`.

5. **Schema, sample data and demo users**

~~~
./scripts/db_init.sh
~~~

6. **Build and install**

~~~
make clean
make install
~~~

`make install` compiles `common/*.c` into `build/libcommon.a`, links each program in `cgi/`, copies the `.cgi` files to `/usr/lib/cgi-bin/` and the stylesheet to `/var/www/html/retail/`.

# 4. Verify

~~~
curl -s -o /dev/null -w "%{http_code}\n" http://localhost/cgi-bin/login.cgi
curl http://localhost/cgi-bin/dbtest.cgi
~~~

The first should print `200`; the second prints `Connected! MySQL version: ...`. Then log in with the demo accounts listed in the user manual.

To run the automated tests: `./scripts/test_phase8.sh` and `./scripts/test_concurrency.sh`. These reset the database.

# 5. Configuration

| Item | Location |
|---|---|
| Database credentials | `/etc/retail/retail.conf` |
| Application log | `/var/log/retail/app.log` |
| Sessions | `/var/lib/retail/sessions` (idle timeout 3600 s, set in `common/session.h`) |
| Apache error log | `/var/log/apache2/error.log` |

Change the database password in both MySQL (`ALTER USER`) and `retail.conf`. Before real use, change the demo account passwords and serve the site over HTTPS.

# 6. Reset and uninstall

~~~
./scripts/db_init.sh                       # reset data to the sample set
sudo rm -f /usr/lib/cgi-bin/*.cgi          # remove programs
sudo rm -rf /var/www/html/retail /etc/retail /var/log/retail /var/lib/retail
sudo mysql -e "DROP DATABASE retail; DROP USER 'retail'@'localhost';"
~~~

# 7. Troubleshooting

| Symptom | Fix |
|---|---|
| 404 on `/cgi-bin/...` | `sudo a2enconf serve-cgi-bin && sudo systemctl restart apache2`; check `make install` completed |
| 500 error | `sudo tail -20 /var/log/apache2/error.log` |
| "Database unavailable" | `sudo tail /var/log/retail/app.log`; check `/etc/retail/retail.conf` exists and is `root:www-data` 0640 |
| Page has no styling | Run `make install` again; check `http://localhost/retail/style.css` |
| `undefined reference` while building | `make clean && make` |
| Browser downloads the CGI | `sudo a2enmod cgid` and restart Apache |
| Logged out unexpectedly | Use `localhost` consistently (cookies are per host); sessions expire after 1 hour idle |


# 8. Running it on another computer

`localhost` always means the machine you are sitting at, so the store is not reachable from other devices by that address. To run it somewhere else, install it there from GitHub. The installer sets up everything and the new machine serves its own copy at its own `localhost`.

Requirements: Ubuntu 22.04 or 24.04 (a virtual machine or WSL2 on Windows also works), sudo access and internet access.

~~~
sudo apt update && sudo apt install -y git
git clone https://github.com/abhipullela/retail-store-c.git
cd retail-store-c
./scripts/install.sh
~~~

When the script finishes, open **http://localhost/cgi-bin/login.cgi** in a browser on that machine and log in with the demo accounts from the user manual. To start again with clean sample data, run `./scripts/db_init.sh`.

Windows and macOS cannot run the programs natively, because they need Linux, Apache CGI and MySQL. Use an Ubuntu virtual machine (VirtualBox) or WSL2.

# 9. Installing from the zip file

~~~
unzip IC2025021_OSLab_Project.zip
cd IC2025021_OSLab_Project
chmod +x scripts/*.sh
./scripts/install.sh
~~~

The `chmod` line is needed because some zip tools drop the executable permission. The install takes a few minutes and asks for your sudo password. At the end it prints `Self-check passed: the store is running.`, and the store is at **http://localhost/cgi-bin/login.cgi**.

# 10. What the installer does to your computer

It installs Apache, MySQL and a C compiler, creates a database called `retail`, and copies the programs to `/usr/lib/cgi-bin/`. Running it again resets the store data. Section 6 explains how to remove everything.
