#include "store.h"
#include <fstream>
#include <sstream>
#include "schema.h"

std::mutex mu;

static std::map<std::string, std::vector<Row>> data;
static std::map<std::string, int> nextId;
static std::string file;

static std::string escape(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '\\') o += "\\\\";
        else if (c == '\t') o += "\\t";
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else o += c;
    }
    return o;
}

static std::string unescape(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            i++;
            if (s[i] == 't') o += '\t';
            else if (s[i] == 'n') o += '\n';
            else if (s[i] == 'r') o += '\r';
            else o += s[i];
        } else {
            o += s[i];
        }
    }
    return o;
}

static std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == sep) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    out.push_back(cur);
    return out;
}

void initStore(const std::string& path) {
    file = path;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        auto parts = split(line, '\t');
        if (parts.size() < 3) continue;
        if (parts[0] == "N") {
            nextId[parts[1]] = std::stoi(parts[2]);
        } else if (parts[0] == "R") {
            Row r;
            for (size_t i = 2; i < parts.size(); i++) {
                auto eq = parts[i].find('=');
                if (eq == std::string::npos) continue;
                r[parts[i].substr(0, eq)] = unescape(parts[i].substr(eq + 1));
            }
            data[parts[1]].push_back(r);
        }
    }
}

void save() {
    std::ofstream out(file, std::ios::trunc);
    for (const auto& n : nextId) {
        out << "N\t" << n.first << "\t" << n.second << "\n";
    }
    for (const auto& t : data) {
        for (const auto& r : t.second) {
            out << "R\t" << t.first;
            for (const auto& kv : r) {
                out << "\t" << kv.first << "=" << escape(kv.second);
            }
            out << "\n";
        }
    }
}

std::vector<Row>& rows(const std::string& t) {
    return data[t];
}

Row* find(const std::string& t, const std::string& id) {
    for (auto& r : data[t]) {
        if (val(r, pk(t)) == id) return &r;
    }
    return nullptr;
}

std::vector<Row> findBy(const std::string& t, const std::string& key, const std::string& v) {
    std::vector<Row> out;
    for (const auto& r : data[t]) {
        if (val(r, key) == v) out.push_back(r);
    }
    return out;
}

std::string insert(const std::string& t, Row r) {
    std::string id = std::to_string(++nextId[t]);
    r[pk(t)] = id;
    data[t].push_back(r);
    return id;
}

void replace(const std::string& t, const Row& r) {
    for (auto& x : data[t]) {
        if (val(x, pk(t)) == val(r, pk(t))) {
            x = r;
            return;
        }
    }
}

void remove(const std::string& t, const std::string& id) {
    auto& v = data[t];
    for (size_t i = 0; i < v.size(); i++) {
        if (val(v[i], pk(t)) == id) {
            v.erase(v.begin() + i);
            return;
        }
    }
}

std::string referenced(const std::string& t, const std::string& id) {
    for (const auto& tb : tables) {
        for (const auto& f : tb.fields) {
            if (f.kind == "ref" && f.ref == t && !findBy(tb.name, f.name, id).empty()) {
                return tb.title;
            }
        }
    }
    return "";
}
