#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <string>

#include "db.h"

static void bench(Database& db, int n) {
    using clk = std::chrono::steady_clock;
    auto secs = [](clk::time_point a) { return std::chrono::duration<double>(clk::now() - a).count(); };

    try { db.execute("DROP TABLE bench"); } catch (...) {}
    db.execute("CREATE TABLE bench (id INT PRIMARY KEY, name TEXT)");

    auto t0 = clk::now();
    for (int i = 1; i <= n; ++i)
        db.execute("INSERT INTO bench VALUES (" + std::to_string(i) + ", 'user_" + std::to_string(i) + "')");
    double ins = secs(t0);

    t0 = clk::now();
    for (int i = 1; i <= n; ++i)
        db.execute("SELECT * FROM bench WHERE id = " + std::to_string((i * 7919LL) % n + 1));
    double idx = secs(t0);

    int m = std::min(n, 200);
    t0 = clk::now();
    for (int i = 1; i <= m; ++i)
        db.execute("SELECT * FROM bench WHERE name = 'user_" + std::to_string((i * 7919LL) % n + 1) + "'");
    double scan = secs(t0);

    std::printf("rows: %d\n", n);
    std::printf("insert (with disk append): %.0f ops/s\n", n / ins);
    std::printf("point lookup by id (B+ tree): %.0f ops/s\n", n / idx);
    std::printf("lookup by name (full scan, %d queries): %.0f ops/s\n", m, m / scan);
    db.execute("DROP TABLE bench");
}

int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : "data";
    try {
        Database db(dir);
        std::cout << "minidb ready (data dir: " << dir << "). Type .help for commands.\n";
        std::string line;
        while (true) {
            std::cout << "minidb> " << std::flush;
            if (!std::getline(std::cin, line)) break;
            size_t a = line.find_first_not_of(" \t\r");
            if (a == std::string::npos) continue;
            line = line.substr(a, line.find_last_not_of(" \t\r") - a + 1);

            if (line == ".exit" || line == ".quit") break;
            if (line == ".help") {
                std::cout << ".tables      list tables\n"
                             ".bench N     run a benchmark with N rows\n"
                             ".exit        quit\n"
                             "SQL: CREATE TABLE, INSERT INTO, SELECT, DELETE FROM, DROP TABLE (one line each)\n";
                continue;
            }
            if (line == ".tables") {
                for (auto& n : db.tableNames()) std::cout << n << "\n";
                continue;
            }
            try {
                if (line.rfind(".bench", 0) == 0) {
                    int n = line.size() > 7 ? std::stoi(line.substr(7)) : 10000;
                    if (n < 1) throw std::runtime_error("N must be positive");
                    bench(db, n);
                } else {
                    std::cout << db.execute(line) << "\n";
                }
            } catch (const std::exception& e) {
                std::cout << "error: " << e.what() << "\n";
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "fatal: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
