# Online Retail Store Management System

Linux systems programming mini project: a retail store (inventory, cart, checkout, payment,
order tracking, reports) written in **C** as CGI programs, backed by **MySQL**, served by **Apache**.

## Quick start (Ubuntu)

    ./scripts/install.sh
    # then open http://localhost/cgi-bin/login.cgi
    # admin@retail.local / admin123      cust@retail.local / cust123

## Highlights
- Salted SHA-512 passwords, `/dev/urandom` session tokens, file-based sessions with `flock`
- Transactional checkout with `SELECT ... FOR UPDATE` (no overselling under concurrency)
- Order state machine with full status history
- Reports with CSV export through `fork` + `pipe` + `waitpid`
- Prepared statements, output escaping, CSRF and clickjacking defences

## Documentation
See `docs/`: `design.md`, `user_manual.md`, `install_guide.md`.

## Tests
`scripts/test_phase*.sh` and `scripts/test_concurrency.sh` (they reset the database).

## Run it on any Ubuntu machine

    git clone https://github.com/abhipullela/retail-store-c.git
    cd retail-store-c
    ./scripts/install.sh

Then open http://localhost/cgi-bin/login.cgi on that machine.
