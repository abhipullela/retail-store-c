#!/bin/bash
B=http://localhost/cgi-bin
echo "== 1 wrong password (expect 302, ?err=1, no Set-Cookie)"
curl -si -d "email=cust@retail.local&password=wrong" $B/login.cgi | head -6
echo "== 2 correct login (expect 302 to home.cgi + Set-Cookie HttpOnly)"
curl -si -c /tmp/cust.txt -d "email=cust@retail.local&password=cust123" $B/login.cgi | head -8
echo "== 3 session files"
sudo ls -l /var/lib/retail/sessions
echo "== 4 home page (expect a Welcome line)"
curl -s -b /tmp/cust.txt $B/home.cgi | grep -i welcome
echo "== 5 customer on admin page (expect 403)"
curl -s -o /dev/null -w "%{http_code}\n" -b /tmp/cust.txt $B/admintest.cgi
echo "== 6 no cookie (expect 302)"
curl -si $B/home.cgi | head -3
echo "== 7 forged cookie (expect 302)"
curl -si -b "retail_sid=../../../etc/passwd" $B/home.cgi | head -3
echo "== 8 admin (expect 200)"
curl -s -c /tmp/adm.txt -o /dev/null -d "email=admin@retail.local&password=admin123" $B/login.cgi
curl -s -o /dev/null -w "%{http_code}\n" -b /tmp/adm.txt $B/admintest.cgi
echo "== 9 logout then old cookie (expect 302)"
curl -s -o /dev/null -b /tmp/cust.txt $B/logout.cgi
curl -si -b /tmp/cust.txt $B/home.cgi | head -3
sudo ls /var/lib/retail/sessions
echo "== log"
sudo tail -12 /var/log/retail/app.log
