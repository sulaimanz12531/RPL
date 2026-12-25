#include "server.h"
#include <cstdio>
#include <iostream>
#include <set>
#include "httplib.h"
#include "rules.h"
#include "schema.h"
#include "store.h"
#include "views.h"

using httplib::Request;
using httplib::Response;

static std::set<std::string> sessions;

static bool isAdmin(const Request& req);
static void html(Response& res, const std::string& body);
static void notFound(Response& res);
static std::string label(const std::string& t, const Row& row);
static std::string refLabel(const std::string& t, const std::string& id);
static std::vector<FormField> buildForm(const Table& t, const Row& row, bool isNew);
static Row readForm(const Table& t, const Request& req, const Row& base, bool isNew);
static bool skipField(const Field& f, bool isNew);
static void formPage(const Request& req, Response& res, const Table& t, const Row& row, bool isNew,
                     const std::string& err);
static void guestView(const Request& req, Response& res, const Row& u, const Row& tm,
                      const std::string& status, const std::string& jumlah, const std::string& ucapan,
                      const std::string& msg, const std::string& err);
static bool guestLookup(const Request& req, Row& u, Row& tm);
static std::string money(double v);
static void loginPage(const Request& req, Response& res);
static void loginSubmit(const Request& req, Response& res);
static void logout(const Request& req, Response& res);
static void homePage(const Request& req, Response& res);
static void listPage(const Request& req, Response& res);
static void newPage(const Request& req, Response& res);
static void createRow(const Request& req, Response& res);
static void editPage(const Request& req, Response& res);
static void updateRow(const Request& req, Response& res);
static void deleteRow(const Request& req, Response& res);
static void laporanPage(const Request& req, Response& res);
static void rekapPage(const Request& req, Response& res);
static void guestPage(const Request& req, Response& res);
static void guestRSVP(const Request& req, Response& res);

using Fn = void (*)(const Request&, Response&);

static httplib::Server::Handler locked(Fn fn, bool needAuth) {
    return [fn, needAuth](const Request& req, Response& res) {
        std::lock_guard<std::mutex> g(mu);
        if (needAuth && !isAdmin(req)) {
            res.set_redirect("/login", 303);
            return;
        }
        fn(req, res);
    };
}

void runServer(int port) {
    httplib::Server svr;
    svr.Get("/login", locked(loginPage, false));
    svr.Post("/login", locked(loginSubmit, false));
    svr.Get("/logout", locked(logout, false));
    svr.Get("/", locked(homePage, true));
    svr.Get(R"(/t/(\w+))", locked(listPage, true));
    svr.Get(R"(/t/(\w+)/new)", locked(newPage, true));
    svr.Post(R"(/t/(\w+))", locked(createRow, true));
    svr.Get(R"(/t/(\w+)/(\d+)/edit)", locked(editPage, true));
    svr.Post(R"(/t/(\w+)/(\d+))", locked(updateRow, true));
    svr.Post(R"(/t/(\w+)/(\d+)/delete)", locked(deleteRow, true));
    svr.Get("/laporan", locked(laporanPage, true));
    svr.Get(R"(/rekap/(\d+))", locked(rekapPage, true));
    svr.Get(R"(/u/([^/]+)/([^/]+))", locked(guestPage, false));
    svr.Post(R"(/u/([^/]+)/([^/]+))", locked(guestRSVP, false));
    std::cout << "Server berjalan di http://localhost:" << port << std::endl;
    if (!svr.listen("0.0.0.0", port)) {
        std::cout << "Server gagal dijalankan" << std::endl;
    }
}

static bool isAdmin(const Request& req) {
    std::string c = req.get_header_value("Cookie");
    auto p = c.find("sid=");
    if (p == std::string::npos) return false;
    auto e = c.find(';', p);
    std::string v = c.substr(p + 4, e == std::string::npos ? std::string::npos : e - p - 4);
    return sessions.count(v) > 0;
}

static void html(Response& res, const std::string& body) {
    res.set_content(body, "text/html; charset=utf-8");
}

static void notFound(Response& res) {
    res.status = 404;
    res.set_content("Halaman tidak ditemukan", "text/plain; charset=utf-8");
}

static std::string label(const std::string& t, const Row& row) {
    const Table* tb = tableOf(t);
    if (tb == nullptr || tb->show.empty()) return "#" + val(row, pk(t));
    return val(row, tb->show) + " (#" + val(row, pk(t)) + ")";
}

static std::string refLabel(const std::string& t, const std::string& id) {
    Row* x = find(t, id);
    return x == nullptr ? id : label(t, *x);
}

static std::string money(double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.2f", v);
    return buf;
}

static void loginPage(const Request& req, Response& res) {
    (void)req;
    html(res, layout("Login Admin",
                     "<h1>Login Admin</h1><form method=\"post\" action=\"/login\">"
                     "<label>Username<input name=\"username\"></label>"
                     "<label>Password<input type=\"password\" name=\"password\"></label>"
                     "<button>Masuk</button></form>",
                     false));
}

static void loginSubmit(const Request& req, Response& res) {
    for (const auto& a : findBy("admin", "username", req.get_param_value("username"))) {
        if (checkPass(val(a, "password"), req.get_param_value("password"))) {
            std::string sid = randHex(16);
            sessions.insert(sid);
            res.set_header("Set-Cookie", "sid=" + sid + "; Path=/; HttpOnly");
            res.set_redirect("/", 303);
            return;
        }
    }
    html(res, layout("Login Admin",
                     "<h1>Login Admin</h1><p class=\"err\">Username atau password salah</p>"
                     "<form method=\"post\" action=\"/login\">"
                     "<label>Username<input name=\"username\"></label>"
                     "<label>Password<input type=\"password\" name=\"password\"></label>"
                     "<button>Masuk</button></form>",
                     false));
}

static void logout(const Request& req, Response& res) {
    std::string c = req.get_header_value("Cookie");
    auto p = c.find("sid=");
    if (p != std::string::npos) {
        auto e = c.find(';', p);
        sessions.erase(c.substr(p + 4, e == std::string::npos ? std::string::npos : e - p - 4));
    }
    res.set_redirect("/login", 303);
}

static void homePage(const Request& req, Response& res) {
    (void)req;
    std::string b = "<h1>Dashboard</h1><div class=\"wrap\"><table><tr><th>Data</th><th>Jumlah</th></tr>";
    for (const auto& t : tables) {
        b += "<tr><td><a href=\"/t/" + t.name + "\">" + esc(t.title) + "</a></td><td>" +
             std::to_string(rows(t.name).size()) + "</td></tr>";
    }
    b += "</table></div><p><a href=\"/laporan\">Laporan pesanan dan pembayaran</a></p>";
    html(res, layout("Dashboard", b, true));
}

static void listPage(const Request& req, Response& res) {
    const Table* t = tableOf(req.matches[1]);
    if (t == nullptr) return notFound(res);
    std::vector<std::string> heads;
    for (const auto& f : t->fields) {
        if (f.kind != "password") heads.push_back(f.label);
    }
    std::vector<ListRow> items;
    for (const auto& row : rows(t->name)) {
        ListRow item;
        item.id = val(row, pk(t->name));
        for (const auto& f : t->fields) {
            if (f.kind == "password") continue;
            std::string v = val(row, f.name);
            if (f.kind == "ref" && !v.empty()) v = refLabel(f.ref, v);
            item.cells.push_back(v);
        }
        if (t->name == "undangan") {
            item.links.push_back({"/rekap/" + item.id, "Rekap"});
        }
        if (t->name == "tamu") {
            Row* u = find("undangan", val(row, "id_undangan"));
            if (u != nullptr && val(*u, "status") == "terbit") {
                item.links.push_back({"/u/" + val(*u, "slug") + "/" + val(row, "kode_unik"), "Buka"});
            }
        }
        items.push_back(item);
    }
    html(res, listView(*t, heads, items, req.get_param_value("err"), true));
}

static bool skipField(const Field& f, bool isNew) {
    return f.mode == "auto" || (f.mode == "new" && !isNew) || (f.mode == "edit" && isNew);
}

static std::vector<FormField> buildForm(const Table& t, const Row& row, bool isNew) {
    std::vector<FormField> out;
    for (const auto& f : t.fields) {
        if (skipField(f, isNew)) continue;
        std::string cur = val(row, f.name);
        FormField ff{f.name, f.label, f.kind, "text", cur, f.req, {}};
        if (f.kind == "number" || f.kind == "date" || f.kind == "password") ff.inputType = f.kind;
        if (f.kind == "select") {
            for (const auto& o : f.opts) ff.options.push_back({o, o, o == cur});
        }
        if (f.kind == "ref") {
            ff.kind = "select";
            if (!f.req) ff.options.push_back({"", "-", cur.empty()});
            for (const auto& x : rows(f.ref)) {
                std::string id = val(x, pk(f.ref));
                ff.options.push_back({id, label(f.ref, x), id == cur});
            }
        }
        if (f.kind == "password") ff.value = "";
        out.push_back(ff);
    }
    return out;
}

static Row readForm(const Table& t, const Request& req, const Row& base, bool isNew) {
    Row row = base;
    for (const auto& f : t.fields) {
        if (skipField(f, isNew)) continue;
        std::string v = req.get_param_value(f.name);
        row[f.name] = f.kind == "password" ? v : trim(v);
    }
    return row;
}

static void formPage(const Request& req, Response& res, const Table& t, const Row& row, bool isNew,
                     const std::string& err) {
    (void)req;
    std::string action = "/t/" + t.name;
    if (!isNew) action += "/" + val(row, pk(t.name));
    html(res, formView(t, buildForm(t, row, isNew), isNew, action, err, true));
}

static void newPage(const Request& req, Response& res) {
    const Table* t = tableOf(req.matches[1]);
    if (t == nullptr) return notFound(res);
    formPage(req, res, *t, Row{}, true, "");
}

static void createRow(const Request& req, Response& res) {
    const Table* t = tableOf(req.matches[1]);
    if (t == nullptr) return notFound(res);
    Row row = readForm(*t, req, Row{}, true);
    std::string err;
    if (!saveRow(*t, row, nullptr, err)) {
        formPage(req, res, *t, row, true, err);
        return;
    }
    res.set_redirect("/t/" + t->name, 303);
}

static void editPage(const Request& req, Response& res) {
    const Table* t = tableOf(req.matches[1]);
    if (t == nullptr) return notFound(res);
    Row* row = find(t->name, req.matches[2]);
    if (row == nullptr) return notFound(res);
    formPage(req, res, *t, *row, false, "");
}

static void updateRow(const Request& req, Response& res) {
    const Table* t = tableOf(req.matches[1]);
    if (t == nullptr) return notFound(res);
    Row* cur = find(t->name, req.matches[2]);
    if (cur == nullptr) return notFound(res);
    Row old = *cur;
    Row row = readForm(*t, req, old, false);
    std::string err;
    if (!saveRow(*t, row, &old, err)) {
        formPage(req, res, *t, row, false, err);
        return;
    }
    res.set_redirect("/t/" + t->name, 303);
}

static void deleteRow(const Request& req, Response& res) {
    const Table* t = tableOf(req.matches[1]);
    if (t == nullptr) return notFound(res);
    std::string id = req.matches[2];
    std::string by = referenced(t->name, id);
    if (!by.empty()) {
        std::string msg = "Data tidak dapat dihapus karena masih dipakai oleh data " + by;
        res.set_redirect("/t/" + t->name + "?err=" + urlEncode(msg), 303);
        return;
    }
    remove(t->name, id);
    save();
    res.set_redirect("/t/" + t->name, 303);
}

static void laporanPage(const Request& req, Response& res) {
    std::string awal = req.get_param_value("awal");
    std::string akhir = req.get_param_value("akhir");
    int jumlah = 0;
    double total = 0;
    std::string tbody;
    for (const auto& p : rows("pesanan")) {
        std::string d = val(p, "tgl_pesan");
        if ((!awal.empty() && d < awal) || (!akhir.empty() && d > akhir)) continue;
        jumlah++;
        for (const auto& b : findBy("pembayaran", "id_pesanan", val(p, "id_pesanan"))) {
            if (val(b, "status_verifikasi") == "valid") {
                total += std::stod(val(p, "total"));
                break;
            }
        }
        tbody += "<tr><td>#" + val(p, "id_pesanan") + "</td><td>" +
                 esc(refLabel("pelanggan", val(p, "id_pelanggan"))) + "</td><td>" +
                 esc(refLabel("template", val(p, "id_template"))) + "</td><td>" + esc(d) + "</td><td>" +
                 esc(val(p, "total")) + "</td><td>" + esc(val(p, "status")) + "</td></tr>";
    }
    std::string b = "<h1>Laporan Pesanan dan Pembayaran</h1><form method=\"get\">"
                    "<label>Dari<input type=\"date\" name=\"awal\" value=\"" + esc(awal) + "\"></label>"
                    "<label>Sampai<input type=\"date\" name=\"akhir\" value=\"" + esc(akhir) + "\"></label>"
                    "<button>Tampilkan</button></form>"
                    "<p>Jumlah pesanan: " + std::to_string(jumlah) + "</p>"
                    "<p>Total pembayaran valid: Rp " + money(total) + "</p>"
                    "<div class=\"wrap\"><table><tr><th>Pesanan</th><th>Pelanggan</th><th>Template</th>"
                    "<th>Tanggal</th><th>Total</th><th>Status</th></tr>" + tbody + "</table></div>";
    html(res, layout("Laporan", b, true));
}

static void rekapPage(const Request& req, Response& res) {
    Row* u = find("undangan", req.matches[1]);
    if (u == nullptr) return notFound(res);
    int hadir = 0, tidak = 0, ragu = 0, belum = 0;
    std::string tbody;
    for (const auto& tm : findBy("tamu", "id_undangan", val(*u, "id_undangan"))) {
        std::string status = "belum mengisi", jumlah, ucapan;
        auto rs = findBy("rsvp", "id_tamu", val(tm, "id_tamu"));
        if (!rs.empty()) {
            status = val(rs[0], "status_hadir");
            jumlah = val(rs[0], "jumlah_hadir");
            ucapan = val(rs[0], "ucapan");
            if (status == "hadir") hadir += std::stoi(jumlah);
            else if (status == "tidak_hadir") tidak++;
            else if (status == "ragu") ragu++;
        } else {
            belum++;
        }
        tbody += "<tr><td>" + esc(val(tm, "nama_tamu")) + "</td><td>" + esc(status) + "</td><td>" +
                 esc(jumlah) + "</td><td>" + esc(ucapan) + "</td></tr>";
    }
    std::string b = "<h1>Rekap RSVP: " + esc(val(*u, "judul")) + "</h1>"
                    "<p>Total orang hadir: " + std::to_string(hadir) + "</p>"
                    "<p>Tamu tidak hadir: " + std::to_string(tidak) + "</p>"
                    "<p>Tamu ragu: " + std::to_string(ragu) + "</p>"
                    "<p>Tamu belum mengisi: " + std::to_string(belum) + "</p>"
                    "<div class=\"wrap\"><table><tr><th>Nama Tamu</th><th>Status</th><th>Jumlah</th>"
                    "<th>Ucapan</th></tr>" + tbody + "</table></div>"
                    "<p><a href=\"/t/undangan\">Kembali</a></p>";
    html(res, layout("Rekap RSVP", b, true));
}

static bool guestLookup(const Request& req, Row& u, Row& tm) {
    for (const auto& x : findBy("undangan", "slug", req.matches[1])) {
        if (val(x, "status") != "terbit") continue;
        for (const auto& y : findBy("tamu", "kode_unik", req.matches[2])) {
            if (val(y, "id_undangan") == val(x, "id_undangan")) {
                u = x;
                tm = y;
                return true;
            }
        }
    }
    return false;
}

static void guestView(const Request& req, Response& res, const Row& u, const Row& tm,
                      const std::string& status, const std::string& jumlah, const std::string& ucapan,
                      const std::string& msg, const std::string& err) {
    std::string b = "<h1>" + esc(val(u, "judul")) + "</h1><p>Kepada Yth. " + esc(val(tm, "nama_tamu")) +
                    "</p><ul>";
    for (const auto& a : findBy("acara", "id_undangan", val(u, "id_undangan"))) {
        b += "<li>" + esc(val(a, "nama_acara") + " - " + val(a, "tgl_acara") + " - " + val(a, "lokasi")) +
             "</li>";
    }
    b += "</ul><h2>RSVP</h2>";
    if (!msg.empty()) b += "<p class=\"ok\">" + esc(msg) + "</p>";
    if (!err.empty()) b += "<p class=\"err\">" + esc(err) + "</p>";
    auto opt = [&](const std::string& v, const std::string& text) {
        return "<option value=\"" + v + "\"" + (status == v ? " selected" : "") + ">" + text + "</option>";
    };
    b += "<form method=\"post\"><label>Kehadiran<select name=\"status_hadir\">" + opt("hadir", "Hadir") +
         opt("tidak_hadir", "Tidak hadir") + opt("ragu", "Masih ragu") + "</select></label>"
         "<label>Jumlah hadir<input type=\"number\" name=\"jumlah_hadir\" min=\"0\" value=\"" +
         esc(jumlah) + "\"></label><label>Ucapan<textarea name=\"ucapan\" rows=\"4\">" + esc(ucapan) +
         "</textarea></label><button>Kirim</button></form>";
    html(res, layout(val(u, "judul"), b, isAdmin(req)));
}

static void guestPage(const Request& req, Response& res) {
    Row u, tm;
    if (!guestLookup(req, u, tm)) return notFound(res);
    std::string status = "hadir", jumlah = "1", ucapan;
    auto rs = findBy("rsvp", "id_tamu", val(tm, "id_tamu"));
    if (!rs.empty()) {
        status = val(rs[0], "status_hadir");
        jumlah = val(rs[0], "jumlah_hadir");
        ucapan = val(rs[0], "ucapan");
    }
    guestView(req, res, u, tm, status, jumlah, ucapan, "", "");
}

static void guestRSVP(const Request& req, Response& res) {
    Row u, tm;
    if (!guestLookup(req, u, tm)) return notFound(res);
    Row old, row;
    bool exists = false;
    auto rs = findBy("rsvp", "id_tamu", val(tm, "id_tamu"));
    if (!rs.empty()) {
        old = rs[0];
        row = old;
        exists = true;
    }
    row["id_tamu"] = val(tm, "id_tamu");
    row["status_hadir"] = req.get_param_value("status_hadir");
    row["jumlah_hadir"] = trim(req.get_param_value("jumlah_hadir"));
    row["ucapan"] = trim(req.get_param_value("ucapan"));
    std::string err;
    if (!saveRow(*tableOf("rsvp"), row, exists ? &old : nullptr, err)) {
        guestView(req, res, u, tm, row["status_hadir"], row["jumlah_hadir"], row["ucapan"], "", err);
        return;
    }
    guestView(req, res, u, tm, row["status_hadir"], row["jumlah_hadir"], row["ucapan"],
              "Terima kasih, RSVP Anda sudah tersimpan.", "");
}
