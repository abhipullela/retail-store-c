#!/bin/bash
cd "$(dirname "$0")/.."
B=http://localhost/cgi-bin
N=10
q() { mysql -uretail -pretail123 retail -N -e "$1" 2>/dev/null; }

./scripts/db_init.sh >/dev/null 2>&1
rm -f /tmp/cres_*.txt
for i in $(seq 1 $N); do
  curl -s -o /dev/null -d "name=Buyer+$i&email=buyer$i@retail.local&password=buyerpass$i&password2=buyerpass$i" $B/register.cgi
  curl -s -c /tmp/buyer$i.txt -o /dev/null -d "email=buyer$i@retail.local&password=buyerpass$i" $B/login.cgi
done

echo "== A: 10 buyers, 5 units of Skipping Rope (product 15)"
q "SELECT stock FROM products WHERE id=15" | sed 's/^/   stock before: /'
for i in $(seq 1 $N); do curl -s -o /dev/null -b /tmp/buyer$i.txt -d "action=add&product=15&qty=1" $B/cart.cgi; done
for i in $(seq 1 $N); do
  ( curl -s -o /dev/null -w "%{http_code}" -b /tmp/buyer$i.txt --data-urlencode "action=place" \
      --data-urlencode "address=Address $i Street" $B/checkout.cgi > /tmp/cres_A$i.txt ) &
done
wait
echo -n "   results (expect 5 x 302 and 5 x 200): "; cat /tmp/cres_A*.txt | tr '\n' ' ' | tr ' ' '\n' | sort | uniq -c | tr '\n' ' '; echo
echo -n "   stock after (expect 0): ";                 q "SELECT stock FROM products WHERE id=15"
echo -n "   units sold (expect 5): ";                  q "SELECT COALESCE(SUM(qty),0) FROM order_items WHERE product_id=15"
q "DELETE FROM cart_items"

echo "== B: 10 buyers, products 1 (x2) and 2 (x1), opposite insertion order"
for i in $(seq 1 $N); do
  if [ $((i % 2)) -eq 1 ]; then
    curl -s -o /dev/null -b /tmp/buyer$i.txt -d "action=add&product=1&qty=2" $B/cart.cgi
    curl -s -o /dev/null -b /tmp/buyer$i.txt -d "action=add&product=2&qty=1" $B/cart.cgi
  else
    curl -s -o /dev/null -b /tmp/buyer$i.txt -d "action=add&product=2&qty=1" $B/cart.cgi
    curl -s -o /dev/null -b /tmp/buyer$i.txt -d "action=add&product=1&qty=2" $B/cart.cgi
  fi
done
for i in $(seq 1 $N); do
  ( curl -s -o /dev/null -w "%{http_code} %{redirect_url}" -b /tmp/buyer$i.txt --data-urlencode "action=place" \
      --data-urlencode "address=Address $i Street" $B/checkout.cgi > /tmp/cres_B$i.txt ) &
done
wait
echo -n "   HTTP 302 count (expect 10): ";               cat /tmp/cres_B*.txt | grep -c '^302'
echo -n "   stock of product 1 (expect 30): ";           q "SELECT stock FROM products WHERE id=1"
echo -n "   stock of product 2 (expect 30): ";           q "SELECT stock FROM products WHERE id=2"

echo "== C: 5 simultaneous card payments for ONE order (buyer 1)"
O=$(cut -d' ' -f2 /tmp/cres_B1.txt); O=${O##*=}
for k in 1 2 3 4 5; do
  ( curl -s -o /dev/null -b /tmp/buyer1.txt --data-urlencode "action=pay" --data-urlencode "order=$O" \
      --data-urlencode "method=CARD" --data-urlencode "card=4242 4242 4242 4242" \
      --data-urlencode "expiry=12/30" --data-urlencode "cvv=123" $B/pay.cgi ) &
done
wait
echo -n "   SUCCESS payments (expect 1): ";  q "SELECT COUNT(*) FROM payments WHERE order_id=$O AND status='SUCCESS'"
echo -n "   all payment rows (expect 1): ";  q "SELECT COUNT(*) FROM payments WHERE order_id=$O"
echo -n "   order status (expect PAID): ";   q "SELECT status FROM orders WHERE id=$O"

echo "== invariant: products with negative stock (expect 0)"
q "SELECT COUNT(*) FROM products WHERE stock < 0"
echo "== deadlocks logged (expect 0)"
sudo grep -ci "deadlock" /var/log/retail/app.log
