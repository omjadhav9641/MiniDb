#pragma once
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "btree.h"
#include "sql.h"

namespace fs = std::filesystem;
using Row = std::vector<Value>;

struct Table {
    std::string name;
    std::vector<Column> cols;
    std::vector<Row> rows;  // deleted rows stay in memory until restart
    BPlusTree index;        // column 0 (INT primary key) -> row id

    int colIndex(const std::string& n) const {
        for (size_t i = 0; i < cols.size(); ++i)
            if (cols[i].name == n) return (int)i;
        return -1;
    }
};

// Storage: one text file per table (<dir>/<table>.tbl).
//   line 1: schema  "id:INT,name:TEXT"
//   next lines: one tab-separated row each. INSERT appends, DELETE rewrites the file.
class Database {
    std::string dir;
    std::map<std::string, Table> tables;

public:
    explicit Database(std::string d) : dir(std::move(d)) {
        fs::create_directories(dir);
        load();
    }

    std::vector<std::string> tableNames() const {
        std::vector<std::string> v;
        for (auto& kv : tables) v.push_back(kv.first);
        return v;
    }

    std::string execute(const std::string& sql) {
        Stmt s = Parser(sql).parse();
        switch (s.kind) {
            case Stmt::Create: return create(s);
            case Stmt::Insert: return insert(s);
            case Stmt::Select: return select(s);
            case Stmt::Delete: return del(s);
            case Stmt::Drop:   return drop(s);
        }
        return "";
    }

private:
    // ---------- helpers ----------
    static std::string toStr(const Value& v) {
        if (std::holds_alternative<int64_t>(v)) return std::to_string(std::get<int64_t>(v));
        return std::get<std::string>(v);
    }
    static bool typeOk(const Value& v, Type ty) {
        return (ty == Type::INT) == std::holds_alternative<int64_t>(v);
    }
    static bool isIdent(const std::string& s) {
        if (s.empty() || std::isdigit((unsigned char)s[0])) return false;
        for (char c : s)
            if (!std::isalnum((unsigned char)c) && c != '_') return false;
        return true;
    }
    static bool cmp(const Value& a, const std::string& op, const Value& b) {
        int c;
        if (std::holds_alternative<int64_t>(a)) {
            int64_t x = std::get<int64_t>(a), y = std::get<int64_t>(b);
            c = x < y ? -1 : (x > y ? 1 : 0);
        } else {
            c = std::get<std::string>(a).compare(std::get<std::string>(b));
        }
        if (op == "=") return c == 0;
        if (op == "!=") return c != 0;
        if (op == "<") return c < 0;
        if (op == "<=") return c <= 0;
        if (op == ">") return c > 0;
        return c >= 0;  // ">="
    }
    static std::string esc(const std::string& s) {
        std::string o;
        for (char c : s) {
            if (c == '\\') o += "\\\\";
            else if (c == '\t') o += "\\t";
            else if (c == '\n') o += "\\n";
            else o += c;
        }
        return o;
    }
    static std::string unesc(const std::string& s) {
        std::string o;
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '\\' && i + 1 < s.size()) {
                ++i;
                o += (s[i] == 't') ? '\t' : (s[i] == 'n') ? '\n' : s[i];
            } else {
                o += s[i];
            }
        }
        return o;
    }
    static std::vector<std::string> split(const std::string& s, char sep) {
        std::vector<std::string> out(1);
        for (char c : s) {
            if (c == sep) out.emplace_back();
            else out.back() += c;
        }
        return out;
    }

    Table& get(const std::string& name) {
        auto it = tables.find(name);
        if (it == tables.end()) throw std::runtime_error("no such table: " + name);
        return it->second;
    }
    std::string path(const std::string& name) const { return (fs::path(dir) / (name + ".tbl")).string(); }

    static std::string header(const Table& t) {
        std::string h;
        for (size_t i = 0; i < t.cols.size(); ++i) {
            if (i) h += ",";
            h += t.cols[i].name + ":" + (t.cols[i].type == Type::INT ? "INT" : "TEXT");
        }
        return h;
    }
    static std::string rowLine(const Row& r) {
        std::string line;
        for (size_t i = 0; i < r.size(); ++i) {
            if (i) line += '\t';
            line += esc(toStr(r[i]));
        }
        return line;
    }

    // Rewrite via temp file + rename so a crash can't leave a half-written table.
    void rewrite(const Table& t) {
        std::string tmp = path(t.name) + ".tmp";
        {
            std::ofstream out(tmp, std::ios::trunc);
            out << header(t) << "\n";
            t.index.scan([&](int64_t, size_t id) {
                out << rowLine(t.rows[id]) << "\n";
                return true;
            });
        }
        fs::rename(tmp, path(t.name));
    }

    void load() {
        for (auto& e : fs::directory_iterator(dir)) {
            if (e.path().extension() != ".tbl") continue;
            std::ifstream in(e.path());
            std::string line;
            if (!std::getline(in, line)) continue;
            Table& t = tables[e.path().stem().string()];
            t.name = e.path().stem().string();
            for (auto& part : split(line, ',')) {
                size_t c = part.find(':');
                if (c == std::string::npos) throw std::runtime_error("corrupt header in " + t.name);
                t.cols.push_back({part.substr(0, c), part.substr(c + 1) == "INT" ? Type::INT : Type::TEXT});
            }
            while (std::getline(in, line)) {
                if (line.empty()) continue;
                auto f = split(line, '\t');
                if (f.size() != t.cols.size()) throw std::runtime_error("corrupt row in " + t.name);
                Row r;
                for (size_t i = 0; i < f.size(); ++i) {
                    if (t.cols[i].type == Type::INT) r.push_back((int64_t)std::stoll(f[i]));
                    else r.push_back(unesc(f[i]));
                }
                t.index.insert(std::get<int64_t>(r[0]), t.rows.size());
                t.rows.push_back(std::move(r));
            }
        }
    }

    // ---------- statements ----------
    std::string create(const Stmt& s) {
        if (!isIdent(s.table)) throw std::runtime_error("invalid table name: " + s.table);
        if (tables.count(s.table)) throw std::runtime_error("table already exists: " + s.table);
        if (s.cols[0].type != Type::INT)
            throw std::runtime_error("first column is the primary key and must be INT");
        for (size_t i = 0; i < s.cols.size(); ++i) {
            if (!isIdent(s.cols[i].name)) throw std::runtime_error("invalid column name: " + s.cols[i].name);
            for (size_t j = 0; j < i; ++j)
                if (s.cols[j].name == s.cols[i].name)
                    throw std::runtime_error("duplicate column: " + s.cols[i].name);
        }
        Table& t = tables[s.table];
        t.name = s.table;
        t.cols = s.cols;
        rewrite(t);
        return "table created";
    }

    std::string drop(const Stmt& s) {
        get(s.table);
        tables.erase(s.table);
        fs::remove(path(s.table));
        return "table dropped";
    }

    std::string insert(const Stmt& s) {
        Table& t = get(s.table);
        if (s.values.size() != t.cols.size())
            throw std::runtime_error("expected " + std::to_string(t.cols.size()) + " values");
        for (size_t i = 0; i < t.cols.size(); ++i)
            if (!typeOk(s.values[i], t.cols[i].type))
                throw std::runtime_error("type mismatch for column " + t.cols[i].name);
        int64_t pk = std::get<int64_t>(s.values[0]);
        if (!t.index.insert(pk, t.rows.size()))
            throw std::runtime_error("duplicate primary key: " + std::to_string(pk));
        t.rows.push_back(s.values);
        std::ofstream out(path(t.name), std::ios::app);
        out << rowLine(s.values) << "\n";
        return "1 row inserted";
    }

    // Picks the access path: B+ tree lookup / range scan on the primary key, else full scan.
    std::vector<size_t> findRows(Table& t, const Stmt& s, std::string& plan) {
        std::vector<size_t> ids;
        if (!s.hasWhere) {
            plan = "full scan";
            t.index.scan([&](int64_t, size_t id) { ids.push_back(id); return true; });
            return ids;
        }
        const Cond& w = s.where;
        int c = t.colIndex(w.col);
        if (c < 0) throw std::runtime_error("unknown column: " + w.col);
        if (!typeOk(w.val, t.cols[c].type)) throw std::runtime_error("type mismatch in WHERE on " + w.col);

        if (c == 0) {
            int64_t k = std::get<int64_t>(w.val);
            if (w.op == "=") {
                plan = "index lookup";
                size_t id;
                if (t.index.find(k, id)) ids.push_back(id);
                return ids;
            }
            if (w.op == ">" || w.op == ">=") {
                plan = "index range scan";
                t.index.scanFrom(k, [&](int64_t key, size_t id) {
                    if (cmp(Value(key), w.op, w.val)) ids.push_back(id);
                    return true;
                });
                return ids;
            }
            if (w.op == "<" || w.op == "<=") {
                plan = "index range scan";
                t.index.scan([&](int64_t key, size_t id) {
                    if (!cmp(Value(key), w.op, w.val)) return false;
                    ids.push_back(id);
                    return true;
                });
                return ids;
            }
        }
        plan = "full scan";
        t.index.scan([&](int64_t, size_t id) {
            if (cmp(t.rows[id][c], w.op, w.val)) ids.push_back(id);
            return true;
        });
        return ids;
    }

    std::string select(const Stmt& s) {
        Table& t = get(s.table);
        std::vector<int> proj;
        if (s.fields.empty()) {
            for (size_t i = 0; i < t.cols.size(); ++i) proj.push_back((int)i);
        } else {
            for (auto& f : s.fields) {
                int c = t.colIndex(f);
                if (c < 0) throw std::runtime_error("unknown column: " + f);
                proj.push_back(c);
            }
        }
        std::string plan;
        auto ids = findRows(t, s, plan);

        std::vector<std::string> head;
        for (int c : proj) head.push_back(t.cols[c].name);
        std::vector<std::vector<std::string>> body;
        for (size_t id : ids) {
            std::vector<std::string> r;
            for (int c : proj) r.push_back(toStr(t.rows[id][c]));
            body.push_back(std::move(r));
        }
        return render(head, body) + "(" + std::to_string(ids.size()) + " rows, " + plan + ")";
    }

    std::string del(const Stmt& s) {
        Table& t = get(s.table);
        std::string plan;
        auto ids = findRows(t, s, plan);
        for (size_t id : ids) t.index.erase(std::get<int64_t>(t.rows[id][0]));
        rewrite(t);
        return std::to_string(ids.size()) + " rows deleted (" + plan + ")";
    }

    static std::string render(const std::vector<std::string>& head,
                              const std::vector<std::vector<std::string>>& body) {
        std::vector<size_t> w(head.size());
        for (size_t i = 0; i < head.size(); ++i) w[i] = head[i].size();
        for (auto& r : body)
            for (size_t i = 0; i < r.size(); ++i) w[i] = std::max(w[i], r[i].size());
        auto line = [&](const std::vector<std::string>& r) {
            std::string o;
            for (size_t i = 0; i < r.size(); ++i) {
                if (i) o += " | ";
                o += r[i] + std::string(w[i] - r[i].size(), ' ');
            }
            return o + "\n";
        };
        size_t total = 3 * (head.size() - 1);
        for (size_t x : w) total += x;
        std::string out = line(head) + std::string(total, '-') + "\n";
        for (auto& r : body) out += line(r);
        return out;
    }
};
