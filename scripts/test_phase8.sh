#!/bin/bash
cd "$(dirname "$0")/.."
B=http://localhost/cgi-bin
C=/tmp/cust.txt; A=/tmp/adm.txt; X=/tmp/xss.txt
q()     { mysql -uretail -pretail123 retail -N -e "$1" 2>/dev/null; }
code()  { curl -s -o /dev/null -w "%{http_code} " "$@"; }
place() { curl -s -o /dev/null -w "%{redirect_url}" -b $C --data-urlencode "action=place" --data-urlencode "address=12 MG Road, Hyderabad" $B/checkout.cgi; }
payc()  { curl -s -o /dev/null -b $C --data-urlencode "action=pay" --data-urlencode "order=$1" --data-urlencode "method=$2" \
          --data-urlencode "card=4242 4242 4242 4242" --data-urlencode "expiry=12/30" --data-urlencode "cvv=123" $B/pay.cgi; }

./scripts/db_init.sh >/dev/null 2>&1
curl -s -c $A -o /dev/null -d "email=admin@retail.local&password=admin123" $B/login.cgi
curl -s -c $C -o /dev/null -d "email=cust@retail.local&password=cust123" $B/login.cgi

echo "== S1 SQL injection in login (expect 0 Set-Cookie headers)"
curl -si --data-urlencode "email=admin@retail.local' OR '1'='1" --data-urlencode "password=x" $B/login.cgi | grep -ci "^set-cookie"
echo "== S2 SQL injection in search (expect 1 = 'No products found')"
curl -s -b $C -G --data-urlencode "q=' UNION SELECT 1,2,3,4,5 -- " $B/products.cgi | grep -c "No products found"
echo "== S3 injection in a numeric field (expect redirect with msg=badqty)"
curl -s -o /dev/null -w "%{redirect_url}\n" -b $C -d "action=add&product=1%20OR%201=1&qty=1" $B/cart.cgi

echo "== S4 stored XSS via registered name (expect 0 raw, then >=1 escaped)"
curl -s -o /dev/null --data-urlencode "name=<script>alert(1)</script>" --data-urlencode "email=xss@retail.local" \
     --data-urlencode "password=xsspass123" --data-urlencode "password2=xsspass123" $B/register.cgi
curl -s -c $X -o /dev/null -d "email=xss@retail.local&password=xsspass123" $B/login.cgi
curl -s -b $X $B/home.cgi | grep -c "<script>alert"
curl -s -b $X $B/home.cgi | grep -c "&lt;script&gt;alert"

echo "== S5 forged but well-formed session cookie (expect 302)"
F=$(printf 'a%.0s' $(seq 1 64))
curl -s -o /dev/null -w "%{http_code}\n" -b "retail_sid=$F" $B/home.cgi
echo "== S6 privilege escalation: register with role=admin (expect customer)"
curl -s -o /dev/null --data-urlencode "name=Hacker" --data-urlencode "email=hacker@retail.local" \
     --data-urlencode "password=hackerpass1" --data-urlencode "password2=hackerpass1" --data-urlencode "role=admin" $B/register.cgi
q "SELECT role FROM users WHERE email='hacker@retail.local'"

echo "== S7 access to another customer's order"
curl -s -o /dev/null -b $C -d "action=add&product=1&qty=1" $B/cart.cgi
R=$(place); O=${R##*=}
echo -n "   view / pay page by other user (expect 404 404): "
code -b $X "$B/myorders.cgi?id=$O"; code -b $X "$B/pay.cgi?order=$O"; echo
curl -s -o /dev/null -b $X -d "action=cancel&order=$O" $B/pay.cgi
echo -n "   other user tried to cancel it, status must still be PLACED: "; q "SELECT status FROM orders WHERE id=$O"

echo "== S8 customer calling admin endpoints (expect 403 403 403 403)"
code -b $C -d "action=delete&id=1" $B/admin_products.cgi
code -b $C -d "action=advance&order=$O&to=PACKED" $B/admin_orders.cgi
code -b $C $B/admin_reports.cgi
code -b $C "$B/admin_reports.cgi?export=sales"; echo

echo "== S9 bad input is rejected"
echo -n "   price=nan:    "; curl -s -b $A -d "action=save&id=0&category=1&name=Bad&price=nan&stock=1" $B/admin_products.cgi | grep -o "Invalid price"
echo -n "   price=1e400:  "; curl -s -b $A -d "action=save&id=0&category=1&name=Bad&price=1e400&stock=1" $B/admin_products.cgi | grep -o "Invalid price"
echo -n "   stock=1e3:    "; curl -s -b $A -d "action=save&id=0&category=1&name=Bad&price=10&stock=1e3" $B/admin_products.cgi | grep -o "Stock must be"
echo -n "   qty=-1:       "; curl -s -o /dev/null -w "%{redirect_url}\n" -b $C -d "action=add&product=1&qty=-1" $B/cart.cgi
echo -n "   70 KB body (expect 302, no crash): "
head -c 70000 /dev/zero | tr '\0' 'a' | curl -s -o /dev/null -w "%{http_code}\n" -X POST --data-binary @- \
     -H "Content-Type: application/x-www-form-urlencoded" $B/login.cgi

echo "== S10 cross-origin POST blocked, same-origin allowed (expect 403 302)"
code -b $C -H "Origin: http://evil.example" -d "action=add&product=1&qty=1" $B/cart.cgi
code -b $C -H "Origin: http://localhost" -d "action=add&product=1&qty=1" $B/cart.cgi; echo

echo "== S11 security headers present (expect 4)"
curl -si -b $C $B/home.cgi | grep -ciE "^(x-frame-options|x-content-type-options|content-security-policy|referrer-policy)"

echo "== S12 COD order cannot be paid again by card (expect 1 payment, status PLACED)"
q "DELETE FROM cart_items"
curl -s -o /dev/null -b $C -d "action=add&product=3&qty=1" $B/cart.cgi
R=$(place); O2=${R##*=}
payc $O2 COD; payc $O2 CARD
q "SELECT COUNT(*) FROM payments WHERE order_id=$O2"; q "SELECT status FROM orders WHERE id=$O2"

echo "== S13 files outside the web root are not served (expect 404, then 400 or 404)"
code http://localhost/retail.conf
curl -s --path-as-is -o /dev/null -w "%{http_code}\n" "$B/../../../../etc/passwd"

echo "== S14 password hashes never appear in pages (expect 0)"
for p in home products cart myorders; do curl -s -b $C $B/$p.cgi; done | grep -c '\$6\$'

echo "== S15 file permissions"
echo -n "   session files not mode 600 (expect 0): "; sudo find /var/lib/retail/sessions -type f ! -perm 600 | wc -l
sudo stat -c '   %a %U:%G %n' /var/lib/retail/sessions /etc/retail/retail.conf /var/log/retail
echo "   (expect 700 www-data:www-data / 640 root:www-data / 750 www-data:www-data)"

echo "== S16 log injection via newline in email (expect 0 forged lines, 1 sanitised line)"
curl -s -o /dev/null --data-urlencode $'email=a@b.cd\n2099-01-01 00:00:00 [INFO] fake entry' --data-urlencode "password=x" $B/login.cgi
sudo grep -c '^2099' /var/log/retail/app.log
sudo grep -c 'login failed email=a@b.cd 2099' /var/log/retail/app.log
echo "== log: blocked cross-origin entries (expect >=1)"
sudo grep -c "blocked cross-origin" /var/log/retail/app.log
