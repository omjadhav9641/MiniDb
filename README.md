<div align="center">

# 🗄️ MiniDb

**A small SQL database engine in C++17, built from scratch.**
B+ tree indexing · SQL parser · query planner · disk persistence

![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)
![Dependencies](https://img.shields.io/badge/dependencies-none-2ea44f?style=for-the-badge)
![Tests](https://img.shields.io/badge/tests-passing-2ea44f?style=for-the-badge)
![License](https://img.shields.io/badge/license-MIT-blue?style=for-the-badge)

[Quick Start](#-quick-start) · [SQL Reference](#-sql-reference) · [Architecture](#-architecture) · [Benchmarks](#-benchmarks) · [Limitations](#-limitations)

</div>

---

## ✨ Highlights

| | |
|---|---|
| 🌲 **B+ tree index** | Hand-written, with linked leaves for fast range scans |
| 🧠 **Query planner** | Picks index lookup, index range scan, or full scan, and shows its choice |
| 📝 **SQL parser** | Recursive-descent parser for a practical SQL subset |
| 💾 **Persistence** | Tables survive restarts; deletes use atomic temp-file + rename |
| 🧪 **Tested** | Unit tests for the B+ tree (10,000 keys) and end-to-end SQL |
| 📦 **Zero dependencies** | Standard library only, no external packages |

## 🎬 Demo

```text
minidb> CREATE TABLE users (id INT PRIMARY KEY, name TEXT, age INT)
table created
minidb> INSERT INTO users VALUES (1, 'alice', 30)
1 row inserted
minidb> INSERT INTO users VALUES (2, 'bob', 25)
1 row inserted
minidb> SELECT * FROM users WHERE id = 2
id | name | age
---------------
2  | bob  | 25
(1 rows, index lookup)
minidb> SELECT name FROM users WHERE age > 26
name
-----
alice
(1 rows, full scan)
```

The last line of every `SELECT` and `DELETE` shows which access path the planner chose.

## 🚀 Quick Start

### Linux / macOS / WSL

```bash
git clone https://github.com/omjadhav9641/minidb.git
cd minidb
make test     # run the tests
make          # build ./minidb
./minidb
```

### Windows (MinGW-w64, GCC 8 or newer)

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -static -Isrc -o test_all.exe tests/test_all.cpp
.\test_all.exe
g++ -std=c++17 -O2 -Wall -Wextra -static -o minidb.exe src/main.cpp
.\minidb.exe
```

> Requires a C++17 compiler (GCC 8+, Clang 7+, MSVC 2019+). Data is stored in `./data` by default, or pass a folder: `./minidb mydata`.

## 📖 SQL Reference

```sql
CREATE TABLE users (id INT PRIMARY KEY, name TEXT, age INT)
INSERT INTO users VALUES (1, 'alice', 30)
SELECT * FROM users
SELECT name, age FROM users WHERE id >= 2
DELETE FROM users WHERE age < 20
DROP TABLE users
```

| Feature | Support |
|---|---|
| Types | `INT`, `TEXT` |
| Operators | `=` `!=` `<` `<=` `>` `>=` |
| Primary key | First column, must be `INT`, unique |
| Statements | One line each |

**REPL commands**

| Command | Action |
|---|---|
| `.tables` | List tables |
| `.bench N` | Benchmark with N rows |
| `.help` | Show help |
| `.exit` | Quit |

## 🏗️ Architecture

```mermaid
flowchart LR
    A[SQL text] --> B[Tokenizer]
    B --> C[Parser]
    C --> D[Executor]
    D --> E{Planner}
    E -->|id = x| F[B+ tree lookup]
    E -->|id > x, id < x| G[B+ tree range scan]
    E -->|other column| H[Full scan]
    F --> I[(Table file)]
    G --> I
    H --> I
```

### Project layout

```text
minidb/
├── src/
│   ├── btree.h      B+ tree: insert, find, erase, ordered scans
│   ├── sql.h        Tokenizer and recursive-descent parser
│   ├── db.h         Tables, execution, access-path choice, persistence
│   └── main.cpp     REPL and benchmark command
├── tests/
│   └── test_all.cpp B+ tree and database tests
├── Makefile
└── README.md
```

<details>
<summary><b>🌲 How the B+ tree works</b></summary>

- Keys are `int64` primary keys. Values are row ids into the table's row storage.
- Internal nodes hold separator keys and child pointers. Leaves hold keys and values.
- Nodes split when they exceed `MAX_KEYS` (32). A root split grows the tree by one level.
- Leaves are chained with `next` pointers, so range queries find the first key, then walk sideways with no re-descent.
- `erase` removes the key from its leaf without rebalancing.

</details>

<details>
<summary><b>💾 How persistence works</b></summary>

- One text file per table: `data/<table>.tbl`.
- Line 1 is the schema (`id:INT,name:TEXT`). Each following line is one tab-separated row.
- `INSERT` appends a line to the file.
- `DELETE` writes a fresh file to `<table>.tbl.tmp`, then renames it over the original, so a crash mid-write can't leave a half-written table.
- On startup, all `.tbl` files are loaded and each table's B+ tree is rebuilt.

</details>

## 📊 Benchmarks

Run `.bench 100000` inside `minidb` and fill in your own results:

| Operation | Throughput |
|---|---|
| Insert (with disk append) | `11624` ops/s |
| Point lookup by `id` (B+ tree) | `568678` ops/s |
| Lookup by `name` (full scan) | `772` ops/s |

*Measured on: `YOUR CPU`, `YOUR RAM`, `YOUR OS`, GCC `YOUR VERSION`, `-O2`.*

The gap between the `id` lookup and the `name` lookup is the index at work: one is a tree descent, the other reads every row.

## ⚠️ Limitations

Built as a learning project, with honest boundaries:

- Single-threaded, with no transactions and no write-ahead log
- The index lives in memory and is rebuilt on startup, not stored in on-disk pages
- B+ tree `erase` does not rebalance
- Deleted rows stay in memory until restart
- No `UPDATE`, `JOIN`, `ORDER BY`, or secondary indexes

## 🛣️ Roadmap

- [ ] Page-based storage with a buffer pool
- [ ] Write-ahead log for crash recovery
- [ ] `UPDATE` and `ORDER BY`
- [ ] Secondary indexes
- [ ] B+ tree rebalancing on delete

## 🧰 Built With

C++17 · STL (`<filesystem>`, `<variant>`) · Make

## 👤 Author

**Om**, B.E. Information Technology student, AVCOE Sangamner

[GitHub](https://github.com/omjadhav9641) · [LinkedIn](https://linkedin.com/in/omjadhav9641)

---

<div align="center">

If you found this useful, consider giving it a ⭐

</div>
