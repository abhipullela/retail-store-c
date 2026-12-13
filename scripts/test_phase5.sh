#!/bin/bash
cd "$(dirname "$0")/.."
B=http://localhost/cgi-bin
C=/tmp/cust.txt; C2=/tmp/cust2.txt; A=/tmp/adm.txt
q() { mysql -uretail -pretail123 retail -N -e "$1" 2>/dev/null; }
pay() { curl -s -b $C --data-urlencode "action=pay" --data-urlencode "order=$1" --data-urlencode "method=$2" \
        --data-urlencode "card=$3" --data-urlencode "expiry=12/30" --data-urlencode "cvv=123" \
        --data-urlencode "upi=$4" $B/pay.cgi; }

./scripts/db_init.sh >/dev/null 2>&1
curl -s -o /dev/null -d "name=Second+Customer&email=cust2@retail.local&password=cust2pass1&password2=cust2pass1" $B/register.cgi
curl -s -c $A  -o /dev/null -d "email=admin@retail.local&password=admin123" $B/login.cgi
curl -s -c $C  -o /dev/null -d "email=cust@retail.local&password=cust123" $B/login.cgi
curl -s -c $C2 -o /dev/null -d "email=cust2@retail.local&password=cust2pass1" $B/login.cgi

echo "== 1 add 2x Wireless Mouse (expect 302 .../cart.cgi?msg=added)"
curl -s -o /dev/null -w "%{http_code} %{redirect_url}\n" -b $C -d "action=add&product=1&qty=2" $B/cart.cgi
echo "== 2 cart total (expect Total: Rs. 1198.00)"
curl -s -b $C $B/cart.cgi | grep -o "Total: Rs. [0-9.]*"
echo "== 3 update qty to 3 (expect Total: Rs. 1797.00)"
curl -s -o /dev/null -b $C -d "action=update&product=1&qty=3" $B/cart.cgi
curl -s -b $C $B/cart.cgi | grep -o "Total: Rs. [0-9.]*"
echo "== 4 qty 500 rejected (expect redirect with msg=badqty)"
curl -s -o /dev/null -w "%{redirect_url}\n" -b $C -d "action=add&product=1&qty=500" $B/cart.cgi
echo "== 5 nonexistent product ignored (expect 1 cart row)"
curl -s -o /dev/null -b $C -d "action=add&product=999&qty=1" $B/cart.cgi
q "SELECT COUNT(*) FROM cart_items WHERE user_id=2"
echo "== 6 admin cannot use cart (expect 403)"
curl -s -o /dev/null -w "%{http_code}\n" -b $A $B/cart.cgi
echo "== 7 checkout with empty cart (expect 'Your cart is empty')"
curl -s -b $C2 -d "action=place&address=Some+Street+12" $B/checkout.cgi | grep -o "Your cart is empty"
echo "== 8 place order (expect redirect to pay.cgi?order=N)"
R=$(curl -s -o /dev/null -w "%{redirect_url}" -b $C --data-urlencode "action=place" --data-urlencode "address=12 MG Road, Hyderabad" $B/checkout.cgi)
echo "$R"; O1=${R##*=}
echo "   order row (expect total 1797.00, PLACED):"; q "SELECT id,total,status FROM orders WHERE id=$O1"
echo "   stock of product 1 (expect 47):";            q "SELECT stock FROM products WHERE id=1"
echo "   cart rows left (expect 0):";                 q "SELECT COUNT(*) FROM cart_items WHERE user_id=2"
echo "   order_items (expect 1 3 599.00):";           q "SELECT product_id,qty,unit_price FROM order_items WHERE order_id=$O1"
echo "== 9 bad card number (expect 'Invalid card number'; no payment row)"
pay $O1 CARD "1234 5678 9012 3456" "" | grep -o "Invalid card number"
q "SELECT COUNT(*) FROM payments WHERE order_id=$O1"
echo "== 10 declined card (expect 'Payment declined'; payment FAILED; order still PLACED)"
pay $O1 CARD "4000 0000 0000 0002" "" | grep -o "Payment declined"
q "SELECT status FROM payments WHERE order_id=$O1"; q "SELECT status FROM orders WHERE id=$O1"
echo "== 11 good card (expect 'Payment successful'; payments FAILED,SUCCESS; order PAID; history PLACED,PAID)"
pay $O1 CARD "4242 4242 4242 4242" "" | grep -o "Payment successful"
q "SELECT GROUP_CONCAT(status ORDER BY id) FROM payments WHERE order_id=$O1"
q "SELECT status FROM orders WHERE id=$O1"
q "SELECT GROUP_CONCAT(status ORDER BY id) FROM order_status_history WHERE order_id=$O1"
echo "== 12 pay again (expect 'Status: <b>PAID</b>' and still exactly 1 SUCCESS payment)"
pay $O1 CARD "4242 4242 4242 4242" "" | grep -o "Status: <b>[A-Z]*</b>"
q "SELECT COUNT(*) FROM payments WHERE order_id=$O1 AND status='SUCCESS'"
echo "== 13 UPI works (new order), UPI @fail declined"
curl -s -o /dev/null -b $C -d "action=add&product=3&qty=1" $B/cart.cgi
R=$(curl -s -o /dev/null -w "%{redirect_url}" -b $C --data-urlencode "action=place" --data-urlencode "address=12 MG Road, Hyderabad" $B/checkout.cgi); O3=${R##*=}
pay $O3 UPI "" "demo@fail" | grep -o "Payment declined"
pay $O3 UPI "" "demo@upi"  | grep -o "Payment successful"
echo "== 14 cancel restores stock (product 2: expect 40 -> 39 -> 40, status CANCELLED)"
curl -s -o /dev/null -b $C -d "action=add&product=2&qty=1" $B/cart.cgi
R=$(curl -s -o /dev/null -w "%{redirect_url}" -b $C --data-urlencode "action=place" --data-urlencode "address=12 MG Road, Hyderabad" $B/checkout.cgi); O2=${R##*=}
q "SELECT stock FROM products WHERE id=2"
curl -s -o /dev/null -b $C -d "action=cancel&order=$O2" $B/pay.cgi
q "SELECT stock FROM products WHERE id=2"; q "SELECT status FROM orders WHERE id=$O2"
echo "== 15 another customer cannot see my order (expect 404)"
curl -s -o /dev/null -w "%{http_code}\n" -b $C2 "$B/pay.cgi?order=$O1"
echo "== 16 RACE: last unit of product 15 (Skipping Rope), two customers check out at once"
q "UPDATE products SET stock=1 WHERE id=15"
curl -s -o /dev/null -b $C  -d "action=add&product=15&qty=1" $B/cart.cgi
curl -s -o /dev/null -b $C2 -d "action=add&product=15&qty=1" $B/cart.cgi
( curl -s -o /tmp/race1.html -w "%{http_code}\n" -b $C  --data-urlencode "action=place" --data-urlencode "address=Address One Street" $B/checkout.cgi > /tmp/race1.code ) &
( curl -s -o /tmp/race2.html -w "%{http_code}\n" -b $C2 --data-urlencode "action=place" --data-urlencode "address=Address Two Street" $B/checkout.cgi > /tmp/race2.code ) &
wait
echo "   HTTP codes: $(cat /tmp/race1.code) $(cat /tmp/race2.code)   (expect one 302 and one 200)"
grep -ho "Not enough stock[^<]*" /tmp/race1.html /tmp/race2.html
echo "   stock now (expect 0):";                       q "SELECT stock FROM products WHERE id=15"
echo "   units of product 15 sold (expect 1):";        q "SELECT COALESCE(SUM(qty),0) FROM order_items WHERE product_id=15"
echo "== log"
sudo tail -12 /var/log/retail/app.log
