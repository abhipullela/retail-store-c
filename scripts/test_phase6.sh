#!/bin/bash
cd "$(dirname "$0")/.."
B=http://localhost/cgi-bin
C=/tmp/cust.txt; C2=/tmp/cust2.txt; A=/tmp/adm.txt
q()       { mysql -uretail -pretail123 retail -N -e "$1" 2>/dev/null; }
place()   { curl -s -o /dev/null -w "%{redirect_url}" -b $C --data-urlencode "action=place" --data-urlencode "address=12 MG Road, Hyderabad" $B/checkout.cgi; }
newcart() { curl -s -o /dev/null -b $C -d "action=add&product=$1&qty=1" $B/cart.cgi; }
payc()    { curl -s -o /dev/null -b $C --data-urlencode "action=pay" --data-urlencode "order=$1" --data-urlencode "method=$2" \
            --data-urlencode "card=4242 4242 4242 4242" --data-urlencode "expiry=12/30" --data-urlencode "cvv=123" $B/pay.cgi; }
adv()     { curl -s -o /dev/null -w "%{redirect_url}\n" -b $A -d "action=advance&order=$1&to=$2" $B/admin_orders.cgi; }

./scripts/db_init.sh >/dev/null 2>&1
curl -s -o /dev/null -d "name=Second+Customer&email=cust2@retail.local&password=cust2pass1&password2=cust2pass1" $B/register.cgi
curl -s -c $A  -o /dev/null -d "email=admin@retail.local&password=admin123" $B/login.cgi
curl -s -c $C  -o /dev/null -d "email=cust@retail.local&password=cust123" $B/login.cgi
curl -s -c $C2 -o /dev/null -d "email=cust2@retail.local&password=cust2pass1" $B/login.cgi

newcart 1; R=$(place); O1=${R##*=}; payc $O1 CARD
echo "== 1 customer order list links to order $O1 (expect 1)"
curl -s -b $C $B/myorders.cgi | grep -o "myorders.cgi?id=$O1\"" | wc -l
echo "== 2 detail page: tracker has 2 done stages (PLACED, PAID) and shows a TXN reference"
curl -s -b $C "$B/myorders.cgi?id=$O1" | grep -o 'class="done"' | wc -l
curl -s -b $C "$B/myorders.cgi?id=$O1" | grep -o "TXN[0-9A-F]*" | head -1
echo "== 3 other customer cannot see it (expect 404)"
curl -s -o /dev/null -w "%{http_code}\n" -b $C2 "$B/myorders.cgi?id=$O1"
echo "== 4 customer on admin_orders (expect 403) and customer POST advance (expect 403)"
curl -s -o /dev/null -w "%{http_code}\n" -b $C $B/admin_orders.cgi
curl -s -o /dev/null -w "%{http_code}\n" -b $C -d "action=advance&order=$O1&to=PACKED" $B/admin_orders.cgi
q "SELECT status FROM orders WHERE id=$O1"
echo "== 5 admin list 200, filter PAID contains order (expect 200 then 1)"
curl -s -o /dev/null -w "%{http_code}\n" -b $A $B/admin_orders.cgi
curl -s -b $A "$B/admin_orders.cgi?status=PAID" | grep -o "id=$O1\"" | wc -l
echo "== 6 illegal moves rejected (expect msg=bad x3, status still PAID)"
adv $O1 DELIVERED; adv $O1 HACKED; adv $O1 PAID
q "SELECT status FROM orders WHERE id=$O1"
echo "== 7 legal chain (expect msg=ok x3, history PLACED,PAID,PACKED,SHIPPED,DELIVERED)"
adv $O1 PACKED; adv $O1 SHIPPED; adv $O1 DELIVERED
q "SELECT GROUP_CONCAT(status ORDER BY id) FROM order_status_history WHERE order_id=$O1"
echo "== 8 delivered order cannot be cancelled (expect msg=bad, status DELIVERED)"
adv $O1 CANCELLED; q "SELECT status FROM orders WHERE id=$O1"
echo "== 9 COD flow (product 3): PLACED+PENDING -> PACKED -> SHIPPED -> DELIVERED, payment becomes SUCCESS"
newcart 3; R=$(place); O2=${R##*=}; payc $O2 COD
q "SELECT o.status, p.status FROM orders o JOIN payments p ON p.order_id=o.id WHERE o.id=$O2"
adv $O2 PACKED; adv $O2 SHIPPED; adv $O2 DELIVERED
q "SELECT o.status, p.status FROM orders o JOIN payments p ON p.order_id=o.id WHERE o.id=$O2"
echo "== 10 admin cancel after payment restocks (product 2: expect 39 then 40)"
newcart 2; R=$(place); O3=${R##*=}; payc $O3 CARD
q "SELECT stock FROM products WHERE id=2"
adv $O3 PACKED; adv $O3 CANCELLED
q "SELECT stock FROM products WHERE id=2"; q "SELECT status FROM orders WHERE id=$O3"
echo "== 11 unpaid card order cannot be packed, but can be cancelled (product 4: expect bad, ok, stock 29 then 30)"
newcart 4; R=$(place); O4=${R##*=}
q "SELECT stock FROM products WHERE id=4"
adv $O4 PACKED; adv $O4 CANCELLED
q "SELECT stock FROM products WHERE id=4"
echo "== 12 cancelled order shows the notice to the customer (expect 1)"
curl -s -b $C "$B/myorders.cgi?id=$O4" | grep -o "This order was cancelled" | wc -l
echo "== log"
sudo tail -10 /var/log/retail/app.log
