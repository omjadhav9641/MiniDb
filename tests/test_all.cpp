#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <random>

#include "db.h"

#define CHECK(c)                                                         \
    do {                                                                 \
        if (!(c)) {                                                      \
            std::cerr << "FAIL line " << __LINE__ << ": " #c << "\n";    \
            std::exit(1);                                                \
        }                                                                \
    } while (0)

static bool has(const std::string& s, const std::string& sub) { return s.find(sub) != std::string::npos; }

static void testBTree() {
    BPlusTree t;
    std::vector<int64_t> keys(10000);
    std::iota(keys.begin(), keys.end(), 1);
    std::shuffle(keys.begin(), keys.end(), std::mt19937(42));

    for (auto k : keys) CHECK(t.insert(k, (size_t)k * 2));
    CHECK(!t.insert(5, 0));  // duplicate rejected

    for (int64_t k = 1; k <= 10000; ++k) {
        size_t v;
        CHECK(t.find(k, v) && v == (size_t)k * 2);
    }
    size_t v;
    CHECK(!t.find(0, v) && !t.find(10001, v));

    int64_t prev = 0;
    size_t count = 0;
    t.scan([&](int64_t k, size_t) { CHECK(k > prev); prev = k; ++count; return true; });
    CHECK(count == 10000);

    int64_t first = -1;
    t.scanFrom(5000, [&](int64_t k, size_t) { first = k; return false; });
    CHECK(first == 5000);

    for (int64_t k = 2; k <= 10000; k += 2) CHECK(t.erase(k));
    CHECK(!t.erase(2));
    for (int64_t k = 1; k <= 10000; ++k) CHECK(t.find(k, v) == (k % 2 == 1));
    count = 0;
    t.scan([&](int64_t, size_t) { ++count; return true; });
    CHECK(count == 5000);
}

static void testDatabase() {
    fs::path dir = fs::temp_directory_path() / "minidb_test";
    fs::remove_all(dir);
    {
        Database db(dir.string());
        db.execute("CREATE TABLE users (id INT PRIMARY KEY, name TEXT, age INT)");
        db.execute("INSERT INTO users VALUES (1, 'alice', 30)");
        db.execute("INSERT INTO users VALUES (2, 'bob', 25)");
        db.execute("INSERT INTO users VALUES (3, 'carol', 41)");

        bool threw = false;
        try { db.execute("INSERT INTO users VALUES (2, 'dup', 1)"); } catch (...) { threw = true; }
        CHECK(threw);
        threw = false;
        try { db.execute("INSERT INTO users VALUES ('x', 'y', 1)"); } catch (...) { threw = true; }
        CHECK(threw);

        std::string r = db.execute("SELECT * FROM users WHERE id = 2");
        CHECK(has(r, "bob") && has(r, "(1 rows, index lookup)"));
        r = db.execute("SELECT name FROM users WHERE age > 28");
        CHECK(has(r, "alice") && has(r, "carol") && !has(r, "bob") && has(r, "full scan"));
        r = db.execute("SELECT * FROM users WHERE id >= 2");
        CHECK(has(r, "(2 rows, index range scan)"));

        CHECK(has(db.execute("DELETE FROM users WHERE id = 1"), "1 rows deleted"));
        CHECK(has(db.execute("SELECT * FROM users"), "(2 rows"));
    }
    {
        Database db(dir.string());  // reopen: data must persist
        std::string r = db.execute("SELECT * FROM users");
        CHECK(has(r, "(2 rows") && !has(r, "alice") && has(r, "carol"));
        db.execute("DROP TABLE users");
        CHECK(db.tableNames().empty());
    }
    fs::remove_all(dir);
}

int main() {
    testBTree();
    testDatabase();
    std::cout << "all tests passed\n";
    return 0;
}
