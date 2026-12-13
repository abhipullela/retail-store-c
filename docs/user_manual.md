---
title: "Online Retail Store: User Manual"
author: "Abhinav"
---

# 1. Getting started

Open **http://localhost/cgi-bin/login.cgi** in a web browser.

| Role | Email | Password |
|---|---|---|
| Administrator | admin@retail.local | admin123 |
| Customer | cust@retail.local | cust123 |

New customers can create an account at **/cgi-bin/register.cgi**. Passwords need at least 8 characters. An account made through the registration page is always a customer.

![Login page](screens/01_login.png)

# 2. Customer guide

## 2.1 Browse and search

After login choose **Browse products**. Type part of a name and/or pick a category, then click **Search**. Stock is shown for each item ("Only 5 left", "Out of stock").

![Shop](screens/02_shop.png)

## 2.2 Cart

Enter a quantity and click **Add to cart**. Open **View cart** to change a quantity (set it to 0 to remove), remove items and see the total. Items that became unavailable or exceed the stock are flagged, and checkout is blocked until you fix them.

![Cart](screens/03_cart.png)

## 2.3 Checkout and payment

1. Click **Checkout**, confirm the shipping address and click **Place order**. Your items are reserved at this point.
2. On the payment page choose a method:
   - **Card**: number, expiry (MM/YY) and CVV. Card details are checked but never stored.
   - **UPI**: an id such as `name@bank`.
   - **Cash on delivery**: pay when the order arrives.
3. After a successful payment you see a reference number (for example `TXN1A2B3C4D5E6F`).
4. A declined payment keeps your order open: try again or click **Cancel order** to release the items.

Demo payment cards: `4242 4242 4242 4242` succeeds; `4000 0000 0000 0002` is declined. Use any future expiry (for example `12/30`) and any 3-digit CVV.

![Payment](screens/04_payment.png)

## 2.4 Track your orders

Choose **My orders** and click **Track**. The tracker shows Placed, Paid, Packed, Shipped and Delivered with the time of each step, plus the items and payments. Cancelled orders show a notice.

![My orders list](screens/04a_orders.png)

![Order tracking](screens/05_tracking.png)

# 3. Administrator guide

## 3.1 Manage products

**Manage products** lists every product. Low stock (under 10) is shown in red.

- **+ Add product**: name, description, price, stock and category.
- **Edit**: change any field. Invalid input is explained and your entries are kept.
- **Delete**: removes the product from the shop but keeps it in past orders. Deleted rows are greyed out and can be restored with **Restore**.

![Manage products](screens/06_admin_products.png)

## 3.2 Manage orders

**Manage orders** lists all orders and can filter by status. Open an order to see the customer, items, payments and tracker. Only the legal next steps appear as buttons:

| Current status | Available actions |
|---|---|
| PAID | PACKED, Cancel order |
| PLACED (cash on delivery) | PACKED, Cancel order |
| PLACED (unpaid card/UPI) | Cancel order |
| PACKED | SHIPPED, Cancel order |
| SHIPPED | DELIVERED |
| DELIVERED, CANCELLED | none |

Cancelling returns the items to stock. Marking a cash-on-delivery order DELIVERED records the cash payment as successful.

![Manage orders](screens/07_admin_orders.png)


## 3.3 Reports

**Reports** shows the summary (orders, cancelled orders, revenue, units sold, customers, low-stock count), orders by status, revenue by day and month, top 5 products, low-stock products (change the threshold and click **Apply**) and inventory value by category. **Download sales CSV** and **Download inventory CSV** open in any spreadsheet program.

Revenue counts only successful payments on orders that are not cancelled.

![Reports](screens/08_reports_01.png)

![Reports, continued](screens/08_reports_02.png)

# 4. Messages you may see

| Message | Meaning |
|---|---|
| Invalid email or password | The credentials do not match (the message is deliberately the same for both) |
| 403 Access denied | Your role is not allowed to open that page |
| Not enough stock for X | Someone else bought the stock first; reduce the quantity |
| Payment declined | The (simulated) bank refused; try another method or cancel |
| Cross-origin request blocked | A form was submitted from another website |

![Access denied page](screens/09_403_Access_Denied.png)
