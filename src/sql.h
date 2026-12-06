#pragma once
#include <cctype>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

// Supported SQL:
//   CREATE TABLE t (id INT PRIMARY KEY, name TEXT, ...)   (first column = INT primary key)
//   INSERT INTO t VALUES (1, 'abc')
//   SELECT * | col, col FROM t [WHERE col op value]
//   DELETE FROM t [WHERE col op value]
//   DROP TABLE t
// op: = != < <= > >=

using Value = std::variant<int64_t, std::string>;
enum class Type { INT, TEXT };
struct Column { std::string name; Type type; };
struct Cond { std::string col, op; Value val; };

struct Stmt {
    enum Kind { Create, Insert, Select, Delete, Drop } kind = Select;
    std::string table;
    std::vector<Column> cols;         // CREATE
    std::vector<Value> values;        // INSERT
    std::vector<std::string> fields;  // SELECT (empty = *)
    bool hasWhere = false;
    Cond where;
};

inline std::string upper(std::string s) {
    for (auto& c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}

// String literals become tokens that start with a single quote.
inline std::vector<std::string> tokenize(const std::string& s) {
    std::vector<std::string> t;
    size_t i = 0;
    while (i < s.size()) {
        char c = s[i];
        if (std::isspace((unsigned char)c)) { ++i; continue; }
        if (c == '\'') {
            size_t j = i + 1;
            std::string lit = "'";
            while (j < s.size() && s[j] != '\'') lit += s[j++];
            if (j >= s.size()) throw std::runtime_error("unterminated string");
            t.push_back(lit);
            i = j + 1;
        } else if (std::isalnum((unsigned char)c) || c == '_' ||
                   (c == '-' && i + 1 < s.size() && std::isdigit((unsigned char)s[i + 1]))) {
            size_t j = i + 1;
            while (j < s.size() && (std::isalnum((unsigned char)s[j]) || s[j] == '_')) ++j;
            t.push_back(s.substr(i, j - i));
            i = j;
        } else if ((c == '<' || c == '>' || c == '!') && i + 1 < s.size() && s[i + 1] == '=') {
            t.push_back(s.substr(i, 2));
            i += 2;
        } else {
            t.push_back(std::string(1, c));
            ++i;
        }
    }
    return t;
}

class Parser {
    std::vector<std::string> t;
    size_t p = 0;

    const std::string& peek() {
        if (p >= t.size()) throw std::runtime_error("unexpected end of input");
        return t[p];
    }
    std::string next() { std::string s = peek(); ++p; return s; }
    bool accept(const std::string& w) {
        if (p < t.size() && upper(t[p]) == w) { ++p; return true; }
        return false;
    }
    void expect(const std::string& w) {
        std::string s = next();
        if (upper(s) != w) throw std::runtime_error("expected '" + w + "' but got '" + s + "'");
    }
    Value value() {
        std::string s = next();
        if (s[0] == '\'') return s.substr(1);
        if (std::isdigit((unsigned char)s[0]) || s[0] == '-') {
            size_t pos = 0;
            try {
                int64_t n = std::stoll(s, &pos);
                if (pos == s.size()) return n;
            } catch (...) {}
            throw std::runtime_error("bad number: " + s);
        }
        throw std::runtime_error("expected a value but got '" + s + "'");
    }
    void where(Stmt& s) {
        if (!accept("WHERE")) return;
        s.hasWhere = true;
        s.where.col = next();
        s.where.op = next();
        const std::string& o = s.where.op;
        if (o != "=" && o != "!=" && o != "<" && o != "<=" && o != ">" && o != ">=")
            throw std::runtime_error("unsupported operator: " + o);
        s.where.val = value();
    }

public:
    explicit Parser(const std::string& sql) : t(tokenize(sql)) {}

    Stmt parse() {
        Stmt s;
        std::string kw = upper(next());
        if (kw == "CREATE") {
            s.kind = Stmt::Create;
            expect("TABLE");
            s.table = next();
            expect("(");
            do {
                Column c;
                c.name = next();
                std::string ty = upper(next());
                if (ty == "INT") c.type = Type::INT;
                else if (ty == "TEXT") c.type = Type::TEXT;
                else throw std::runtime_error("unknown type: " + ty);
                if (accept("PRIMARY")) expect("KEY");
                s.cols.push_back(c);
            } while (accept(","));
            expect(")");
        } else if (kw == "INSERT") {
            s.kind = Stmt::Insert;
            expect("INTO");
            s.table = next();
            expect("VALUES");
            expect("(");
            do s.values.push_back(value()); while (accept(","));
            expect(")");
        } else if (kw == "SELECT") {
            s.kind = Stmt::Select;
            if (!accept("*")) {
                do s.fields.push_back(next()); while (accept(","));
            }
            expect("FROM");
            s.table = next();
            where(s);
        } else if (kw == "DELETE") {
            s.kind = Stmt::Delete;
            expect("FROM");
            s.table = next();
            where(s);
        } else if (kw == "DROP") {
            s.kind = Stmt::Drop;
            expect("TABLE");
            s.table = next();
        } else {
            throw std::runtime_error("unknown statement: " + kw);
        }
        accept(";");
        if (p != t.size()) throw std::runtime_error("unexpected token: " + t[p]);
        return s;
    }
};
