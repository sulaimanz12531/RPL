#include "rules.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <random>
#include "schema.h"
#include "store.h"

static std::string beforeSave(const std::string& t, Row& r, const Row* old);
static void afterSave(const std::string& t, const Row& r, const Row* old);
static std::string validate(const Table& t, const Row& row, const Row* old);
static std::string setPassword(Row& r, const Row* old);
static bool dup(const std::string& t, const std::string& key, const std::string& v, const Row& r);
static std::string slugify(const std::string& s);
static std::string uniqueSlug(const std::string& judul);
static std::string uniqueKode();
static std::string lower(std::string s);
static bool isNumber(const std::string& s);
static bool isDate(const std::string& s);
static bool isInt(const std::string& s);

bool saveRow(const Table& t, Row& row, const Row* old, std::string& err) {
    err = validate(t, row, old);
    if (!err.empty()) return false;
    err = beforeSave(t.name, row, old);
    if (!err.empty()) return false;
    if (old == nullptr) {
        insert(t.name, row);
    } else {
        replace(t.name, row);
    }
    afterSave(t.name, row, old);
    save();
    return true;
}

static std::string validate(const Table& t, const Row& row, const Row* old) {
    for (const auto& f : t.fields) {
        std::string v = val(row, f.name);
        if (v.empty()) {
            if (f.req && f.mode != "auto" && !(f.kind == "password" && old != nullptr)) {
                return f.label + " wajib diisi";
            }
            continue;
        }
        if (f.kind == "number" && !isNumber(v)) {
            return f.label + " harus berupa angka tidak negatif";
        }
        if (f.kind == "date" && !isDate(v)) {
            return f.label + " harus berupa tanggal yang valid";
        }
        if (f.kind == "ref" && find(f.ref, v) == nullptr) {
            return f.label + " tidak ditemukan";
        }
        if (f.kind == "select" && !contains(f.opts, v)) {
            return f.label + " tidak valid";
        }
    }
    return "";
}

static std::string beforeSave(const std::string& t, Row& r, const Row* old) {
    bool isNew = old == nullptr;
    if (t == "pelanggan") {
        if (dup(t, "email", r["email"], r)) return "email sudah terdaftar";
        return setPassword(r, old);
    }
    if (t == "admin") {
        if (dup(t, "username", r["username"], r)) return "username sudah dipakai";
        return setPassword(r, old);
    }
    if (t == "pesanan" && isNew) {
        Row* tp = find("template", r["id_template"]);
        r["tgl_pesan"] = today();
        r["total"] = val(*tp, "harga");
        r["status"] = "menunggu_bayar";
    }
    if (t == "pembayaran") {
        if (isNew) {
            Row* ps = find("pesanan", r["id_pesanan"]);
            if (val(*ps, "status") != "menunggu_bayar") {
                return "pesanan tidak berstatus menunggu_bayar";
            }
            r["status_verifikasi"] = "menunggu";
        } else if (r["status_verifikasi"] != "menunggu" && r["id_admin"].empty()) {
            return "admin pemverifikasi wajib dipilih";
        }
    }
    if (t == "undangan") {
        if (isNew) {
            Row* ps = find("pesanan", r["id_pesanan"]);
            if (val(*ps, "status") != "lunas") {
                return "pesanan belum lunas, undangan belum dapat dibuat";
            }
            if (!findBy("undangan", "id_pesanan", r["id_pesanan"]).empty()) {
                return "pesanan ini sudah memiliki undangan";
            }
            r["slug"] = uniqueSlug(r["judul"]);
            r["status"] = "draf";
        } else if (r["status"] == "terbit" && findBy("acara", "id_undangan", r["id_undangan"]).empty()) {
            return "undangan harus memiliki minimal satu acara sebelum terbit";
        }
    }
    if (t == "tamu" && isNew) {
        r["kode_unik"] = uniqueKode();
    }
    if (t == "rsvp") {
        if (isNew && !findBy("rsvp", "id_tamu", r["id_tamu"]).empty()) {
            return "tamu ini sudah mengisi RSVP";
        }
        if (r["jumlah_hadir"].empty()) r["jumlah_hadir"] = "0";
        if (!isInt(r["jumlah_hadir"])) return "jumlah hadir harus bilangan bulat";
        int n = std::stoi(r["jumlah_hadir"]);
        if (r["status_hadir"] == "tidak_hadir") {
            r["jumlah_hadir"] = "0";
        } else if (r["status_hadir"] == "hadir" && n < 1) {
            return "jumlah hadir minimal 1 jika status hadir";
        }
    }
    return "";
}

static void afterSave(const std::string& t, const Row& r, const Row* old) {
    if (t != "pembayaran") return;
    Row* ps = find("pesanan", val(r, "id_pesanan"));
    if (ps == nullptr) return;
    if (old == nullptr) {
        (*ps)["status"] = "menunggu_verifikasi";
        return;
    }
    std::string now = val(r, "status_verifikasi");
    if (now == val(*old, "status_verifikasi")) return;
    if (now == "valid") (*ps)["status"] = "lunas";
    else if (now == "ditolak") (*ps)["status"] = "menunggu_bayar";
    else (*ps)["status"] = "menunggu_verifikasi";
}

static bool dup(const std::string& t, const std::string& key, const std::string& v, const Row& r) {
    for (const auto& x : rows(t)) {
        if (lower(val(x, key)) == lower(v) && val(x, pk(t)) != val(r, pk(t))) return true;
    }
    return false;
}

static std::string setPassword(Row& r, const Row* old) {
    if (r["password"].empty()) {
        if (old != nullptr) {
            r["password"] = val(*old, "password");
            return "";
        }
        return "password wajib diisi";
    }
    r["password"] = hashPass(r["password"]);
    return "";
}

std::string hashPass(const std::string& p) {
    std::string salt = randHex(8);
    return salt + ":" + sha256hex(salt + p);
}

bool checkPass(const std::string& stored, const std::string& p) {
    auto i = stored.find(':');
    if (i == std::string::npos) return false;
    return sha256hex(stored.substr(0, i) + p) == stored.substr(i + 1);
}

std::string randHex(int n) {
    static std::random_device rd;
    static std::mt19937_64 gen(rd());
    const char* hex = "0123456789abcdef";
    std::string out;
    for (int i = 0; i < n; i++) {
        unsigned b = gen() & 0xff;
        out += hex[b >> 4];
        out += hex[b & 15];
    }
    return out;
}

static std::string slugify(const std::string& s) {
    std::string b;
    bool dash = false;
    for (unsigned char c : s) {
        c = std::tolower(c);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            b += c;
            dash = false;
        } else if (!dash && !b.empty()) {
            b += '-';
            dash = true;
        }
    }
    while (!b.empty() && b.back() == '-') b.pop_back();
    return b;
}

static std::string uniqueSlug(const std::string& judul) {
    std::string base = slugify(judul);
    if (base.empty()) base = "undangan";
    std::string s = base;
    while (!findBy("undangan", "slug", s).empty()) s = base + "-" + randHex(2);
    return s;
}

static std::string uniqueKode() {
    while (true) {
        std::string k = randHex(4);
        if (findBy("tamu", "kode_unik", k).empty()) return k;
    }
}

static std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string today() {
    char buf[16];
    std::time_t now = std::time(nullptr);
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", std::localtime(&now));
    return buf;
}

static bool isNumber(const std::string& s) {
    bool dot = false, digit = false;
    for (char c : s) {
        if (c == '.' && !dot) dot = true;
        else if (c >= '0' && c <= '9') digit = true;
        else return false;
    }
    return digit;
}

static bool isInt(const std::string& s) {
    if (s.empty() || s.size() > 9) return false;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

static bool isDate(const std::string& s) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
    int y, m, d;
    if (std::sscanf(s.c_str(), "%4d-%2d-%2d", &y, &m, &d) != 3) return false;
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > 12 || d < 1) return false;
    int max = days[m - 1];
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) max = 29;
    return d <= max;
}

static uint32_t rotr(uint32_t x, int n) {
    return (x >> n) | (x << (32 - n));
}

std::string sha256hex(const std::string& s) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                     0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::string msg = s;
    uint64_t bits = static_cast<uint64_t>(s.size()) * 8;
    msg += static_cast<char>(0x80);
    while (msg.size() % 64 != 56) msg += static_cast<char>(0);
    for (int i = 7; i >= 0; i--) msg += static_cast<char>((bits >> (i * 8)) & 0xff);
    for (size_t off = 0; off < msg.size(); off += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; i++) {
            w[i] = (static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4])) << 24) |
                   (static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4 + 1])) << 16) |
                   (static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4 + 2])) << 8) |
                   static_cast<uint32_t>(static_cast<unsigned char>(msg[off + i * 4 + 3]));
        }
        for (int i = 16; i < 64; i++) {
            uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; i++) {
            uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ (~e & g);
            uint32_t t1 = hh + S1 + ch + k[i] + w[i];
            uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t t2 = S0 + mj;
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    char buf[9];
    std::string out;
    for (int i = 0; i < 8; i++) {
        std::snprintf(buf, sizeof(buf), "%08x", h[i]);
        out += buf;
    }
    return out;
}
