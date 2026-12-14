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

## Project deliverables

All documents are in the [`docs/`](docs/) folder.

| Deliverable | File |
|---|---|
| Design document | `docs/design.docx` (source: `docs/design.md`) |
| User manual | `docs/user_manual.docx` (source: `docs/user_manual.md`) |
| Installation guide | `docs/install_guide.docx` (source: `docs/install_guide.md`) |
| Presentation slides | `docs/Online Retail Store Management System Operating Systems Lab.pptx` |
| Screenshots | `docs/screens/` |
| Source code | `common/`, `cgi/`, `sql/`, `scripts/`, `Makefile` |
| Demo video | link in the "Demo video" section below |

Course: Operating Systems Lab. Author: Abhinav Pullela (IC2025021).

## Demo video

[Watch demo.mp4](demo.mp4) (about 12 minutes, shows registration, shopping, payment, order tracking, admin pages, reports and the concurrency test).

## Demo video

[Watch demo.mp4](demo.mp4) (about 7 minutes, shows registration, shopping, payment, order tracking, admin pages, reports and the concurrency test).
