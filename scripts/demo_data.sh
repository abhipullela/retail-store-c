#!/bin/bash
cd "$(dirname "$0")/.."
B=http://localhost/cgi-bin
C=/tmp/cust.txt; A=/tmp/adm.txt
place()   { curl -s -o /dev/null -w "%{redirect_url}" -b $C --data-urlencode "action=place" --data-urlencode "address=12 MG Road, Hyderabad" $B/checkout.cgi; }
add()     { curl -s -o /dev/null -b $C -d "action=add&product=$1&qty=$2" $B/cart.cgi; }
payc()    { curl -s -o /dev/null -b $C --data-urlencode "action=pay" --data-urlencode "order=$1" --data-urlencode "method=CARD" \
            --data-urlencode "card=4242 4242 4242 4242" --data-urlencode "expiry=12/30" --data-urlencode "cvv=123" $B/pay.cgi; }
adv()     { curl -s -o /dev/null -b $A -d "action=advance&order=$1&to=$2" $B/admin_orders.cgi; }

./scripts/db_init.sh >/dev/null 2>&1
curl -s -c $A -o /dev/null -d "email=admin@retail.local&password=admin123" $B/login.cgi
curl -s -c $C -o /dev/null -d "email=cust@retail.local&password=cust123" $B/login.cgi

add 1 2; add 3 1; R=$(place); O1=${R##*=}; payc $O1; adv $O1 PACKED; adv $O1 SHIPPED; adv $O1 DELIVERED
add 6 1; add 7 1; R=$(place); O2=${R##*=}; payc $O2
add 2 1;          R=$(place); O3=${R##*=}; payc $O3; adv $O3 CANCELLED
add 14 1;         R=$(place); O4=${R##*=}
add 11 1; add 13 1          # leaves 2 items in the cart

echo "Demo data ready."
echo "  Delivered order  : #$O1   (tracker screenshot)"
echo "  Paid order       : #$O2   (admin order page screenshot)"
echo "  Cancelled order  : #$O3"
echo "  Unpaid order     : #$O4   (payment page screenshot)"
echo "  Cart has 2 items (cart screenshot)"
