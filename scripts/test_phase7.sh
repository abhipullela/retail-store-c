#!/bin/bash
cd "$(dirname "$0")/.."
B=http://localhost/cgi-bin
C=/tmp/cust.txt; A=/tmp/adm.txt
q()       { mysql -uretail -pretail123 retail -N -e "$1" 2>/dev/null; }
place()   { curl -s -o /dev/null -w "%{redirect_url}" -b $C --data-urlencode "action=place" --data-urlencode "address=12 MG Road, Hyderabad" $B/checkout.cgi; }
newcart() { curl -s -o /dev/null -b $C -d "action=add&product=$1&qty=$2" $B/cart.cgi; }
payc()    { curl -s -o /dev/null -b $C --data-urlencode "action=pay" --data-urlencode "order=$1" --data-urlencode "method=$2" \
            --data-urlencode "card=4242 4242 4242 4242" --data-urlencode "expiry=12/30" --data-urlencode "cvv=123" $B/pay.cgi; }
adv()     { curl -s -o /dev/null -b $A -d "action=advance&order=$1&to=$2" $B/admin_orders.cgi; }

./scripts/db_init.sh >/dev/null 2>&1
curl -s -c $A -o /dev/null -d "email=admin@retail.local&password=admin123" $B/login.cgi
curl -s -c $C -o /dev/null -d "email=cust@retail.local&password=cust123" $B/login.cgi

newcart 1 2;  R=$(place); O1=${R##*=}; payc $O1 CARD
newcart 3 1;  R=$(place); O2=${R##*=}; payc $O2 COD; adv $O2 PACKED; adv $O2 SHIPPED; adv $O2 DELIVERED
newcart 2 1;  R=$(place); O3=${R##*=}; payc $O3 CARD; adv $O3 CANCELLED
newcart 15 1; R=$(place); O4=${R##*=}

P=$(curl -s -b $A $B/admin_reports.cgi)
echo "== 1 customer on reports (expect 403), customer on CSV export (expect 403)"
curl -s -o /dev/null -w "%{http_code}\n" -b $C $B/admin_reports.cgi
curl -s -o /dev/null -w "%{http_code}\n" -b $C "$B/admin_reports.cgi?export=sales"
echo "== 2 admin report page (expect 200)"
curl -s -o /dev/null -w "%{http_code}\n" -b $A $B/admin_reports.cgi
echo "== 3 summary numbers (expect: 3 orders, 1 cancelled, Rs. 3197.00, 4 units, 1 customer)"
echo "$P" | grep -o "Orders (not cancelled)</td><td>[0-9]*"
echo "$P" | grep -o "Cancelled orders</td><td>[0-9]*"
echo "$P" | grep -o "Revenue</td><td>Rs. [0-9.]*"
echo "$P" | grep -o "Units sold</td><td>[0-9]*"
echo "$P" | grep -o "Customers</td><td>[0-9]*"
echo "== 4 revenue rows (expect 2: the day row and the month row)"
echo "$P" | grep -o "<td>2</td><td>Rs. 3197.00</td>" | wc -l
echo "== 5 top product (expect 1)"
echo "$P" | grep -o "Wireless Mouse</td><td>2</td><td>Rs. 1198.00" | wc -l
echo "== 6 low stock lists Skipping Rope with stock 4 (expect 1)"
echo "$P" | grep -o "<td>15</td><td>Skipping Rope</td><td>Sports</td><td>4</td>" | wc -l
echo "== 7 threshold 1000 (expect 15 low-stock products)"
curl -s -b $A "$B/admin_reports.cgi?t=1000" | grep -o "below 1000)</td><td>[0-9]*"
echo "== 8 sales CSV headers (expect 200, text/csv, attachment)"
curl -si -b $A "$B/admin_reports.cgi?export=sales" | grep -iE "^(HTTP|Content-Type|Content-Disposition)"
echo "== 9 sales CSV lines (expect 5: header + 4 order lines)"
curl -s -b $A "$B/admin_reports.cgi?export=sales" | wc -l
echo "== 10 inventory CSV lines (expect 16: header + 15 products)"
curl -s -b $A "$B/admin_reports.cgi?export=inventory" | wc -l
echo "== 11 CSV formula injection neutralised (customer name '=1+1' must appear as '=1+1, expect >=1)"
q "UPDATE users SET name='=1+1' WHERE id=2"
curl -s -b $A "$B/admin_reports.cgi?export=sales" | grep -c "\"'=1+1\""
echo "== 12 no zombie processes left by fork (expect 0)"
sleep 1; ps -eo stat | grep -c '^Z'
echo "== log"
sudo tail -6 /var/log/retail/app.log
