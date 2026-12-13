#!/bin/bash
B=http://localhost/cgi-bin
curl -s -c /tmp/adm.txt  -o /dev/null -d "email=admin@retail.local&password=admin123" $B/login.cgi
curl -s -c /tmp/cust.txt -o /dev/null -d "email=cust@retail.local&password=cust123" $B/login.cgi

echo "== 1 customer shop: expect 16 (15 products + header row)"
curl -s -b /tmp/cust.txt $B/products.cgi | grep -o '<tr' | wc -l
echo "== 2 search 'mouse': expect 1"
curl -s -b /tmp/cust.txt -G --data-urlencode "q=mouse" $B/products.cgi | grep -c "Wireless Mouse"
echo "== 3 category filter cat=2 (Books): expect 4 (3 products + header)"
curl -s -b /tmp/cust.txt "$B/products.cgi?cat=2" | grep -o '<tr' | wc -l
echo "== 4 SQL injection in search: expect 1 (header only) and 'No products found'"
curl -s -b /tmp/cust.txt -G --data-urlencode "q=' OR '1'='1" $B/products.cgi | grep -c "No products found"
echo "== 5 customer on admin_products (expect 403)"
curl -s -o /dev/null -w "%{http_code}\n" -b /tmp/cust.txt $B/admin_products.cgi
echo "== 6 customer tries to POST a delete (expect 403)"
curl -s -o /dev/null -w "%{http_code}\n" -b /tmp/cust.txt -d "action=delete&id=1" $B/admin_products.cgi
echo "== 7 admin list (expect 200)"
curl -s -o /dev/null -w "%{http_code}\n" -b /tmp/adm.txt $B/admin_products.cgi
echo "== 8 create product with XSS name (expect 302 ... msg=saved)"
curl -s -o /dev/null -w "%{http_code} %{redirect_url}\n" -b /tmp/adm.txt \
  --data-urlencode "action=save" --data-urlencode "id=0" --data-urlencode "category=1" \
  --data-urlencode "name=<b>XSS</b> Test Item" --data-urlencode "description=demo" \
  --data-urlencode "price=123.5" --data-urlencode "stock=7" $B/admin_products.cgi
echo "== 9 name is escaped in admin list (expect 1)"
curl -s -b /tmp/adm.txt $B/admin_products.cgi | grep -c "&lt;b&gt;XSS"
echo "== 10 bad price (expect 'Invalid price')"
curl -s -b /tmp/adm.txt -d "action=save&id=0&category=1&name=Bad&price=abc&stock=1" $B/admin_products.cgi | grep -o "Invalid price"
echo "== 11 negative stock (expect the stock error)"
curl -s -b /tmp/adm.txt -d "action=save&id=0&category=1&name=Bad&price=10&stock=-5" $B/admin_products.cgi | grep -o "Stock must be[^<]*"
echo "== 12 bad category (expect 'Invalid category')"
curl -s -b /tmp/adm.txt -d "action=save&id=0&category=999&name=Bad&price=10&stock=1" $B/admin_products.cgi | grep -o "Invalid category"
ID=$(mysql -uretail -pretail123 retail -N -e "SELECT MAX(id) FROM products" 2>/dev/null)
echo "== 13 edit product $ID price to 200 (expect msg=saved, DB shows 200.00)"
curl -s -o /dev/null -w "%{redirect_url}\n" -b /tmp/adm.txt \
  --data-urlencode "action=save" --data-urlencode "id=$ID" --data-urlencode "category=1" \
  --data-urlencode "name=Test Item" --data-urlencode "description=demo" \
  --data-urlencode "price=200" --data-urlencode "stock=7" $B/admin_products.cgi
mysql -uretail -pretail123 retail -N -e "SELECT name,price FROM products WHERE id=$ID" 2>/dev/null
echo "== 14 customer sees it (expect 1)"
curl -s -b /tmp/cust.txt -G --data-urlencode "q=Test Item" $B/products.cgi | grep -c "Test Item"
echo "== 15 admin deletes it, customer no longer sees it (expect 0)"
curl -s -o /dev/null -b /tmp/adm.txt -d "action=delete&id=$ID" $B/admin_products.cgi
curl -s -b /tmp/cust.txt -G --data-urlencode "q=Test Item" $B/products.cgi | grep -c "Test Item"
echo "== 16 restore (expect 1)"
curl -s -o /dev/null -b /tmp/adm.txt -d "action=restore&id=$ID" $B/admin_products.cgi
curl -s -b /tmp/cust.txt -G --data-urlencode "q=Test Item" $B/products.cgi | grep -c "Test Item"
echo "== log"
sudo tail -8 /var/log/retail/app.log
