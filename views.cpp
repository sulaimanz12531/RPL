#include "views.h"
#include <cctype>
#include <cstdio>
#include "schema.h"

static const char* css =
    "body{font-family:sans-serif;margin:0;color:#222;background:#f6f6f6}"
    "nav{background:#b71c1c;padding:10px 16px;display:flex;flex-wrap:wrap;gap:12px}"
    "nav a{color:#fff;text-decoration:none;font-size:14px}"
    "main{max-width:1000px;margin:20px auto;padding:0 16px}"
    "table{border-collapse:collapse;width:100%;background:#fff}"
    "th,td{border:1px solid #ddd;padding:6px 8px;text-align:left;font-size:14px}"
    "th{background:#eee}.wrap{overflow-x:auto}form.inline{display:inline}"
    "label{display:block;margin:10px 0}"
    "input,select,textarea{display:block;width:100%;max-width:420px;padding:6px;box-sizing:border-box}"
    "button,.btn{padding:6px 12px;cursor:pointer}.err{color:#b71c1c}.ok{color:#1b5e20}";

std::string esc(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '&') o += "&amp;";
        else if (c == '<') o += "&lt;";
        else if (c == '>') o += "&gt;";
        else if (c == '"') o += "&quot;";
        else if (c == '\'') o += "&#39;";
        else o += c;
    }
    return o;
}

std::string urlEncode(const std::string& s) {
    std::string o;
    char buf[4];
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            o += c;
        } else {
            std::snprintf(buf, sizeof(buf), "%%%02X", c);
            o += buf;
        }
    }
    return o;
}

std::string layout(const std::string& title, const std::string& body, bool admin) {
    std::string h = "<!DOCTYPE html><html lang=\"id\"><head><meta charset=\"utf-8\">"
                    "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
                    "<title>" + esc(title) + " - SIPPUD</title><style>" + css + "</style></head><body>";
    if (admin) {
        h += "<nav><a href=\"/\">Dashboard</a>";
        for (const auto& t : tables) {
            h += "<a href=\"/t/" + t.name + "\">" + esc(t.title) + "</a>";
        }
        h += "<a href=\"/laporan\">Laporan</a><a href=\"/logout\">Keluar</a></nav>";
    }
    h += "<main>" + body + "</main></body></html>";
    return h;
}

std::string listView(const Table& t, const std::vector<std::string>& heads,
                     const std::vector<ListRow>& items, const std::string& err, bool admin) {
    std::string b = "<h1>" + esc(t.title) + "</h1>";
    if (!err.empty()) b += "<p class=\"err\">" + esc(err) + "</p>";
    b += "<p><a class=\"btn\" href=\"/t/" + t.name + "/new\">Tambah " + esc(t.title) + "</a></p>";
    b += "<div class=\"wrap\"><table><tr>";
    for (const auto& h : heads) b += "<th>" + esc(h) + "</th>";
    b += "<th>Aksi</th></tr>";
    for (const auto& it : items) {
        b += "<tr>";
        for (const auto& c : it.cells) b += "<td>" + esc(c) + "</td>";
        b += "<td>";
        for (const auto& l : it.links) b += "<a href=\"" + esc(l.href) + "\">" + esc(l.text) + "</a> ";
        b += "<a href=\"/t/" + t.name + "/" + it.id + "/edit\">Ubah</a> ";
        b += "<form class=\"inline\" method=\"post\" action=\"/t/" + t.name + "/" + it.id +
             "/delete\" onsubmit=\"return confirm('Hapus data ini?')\"><button>Hapus</button></form>";
        b += "</td></tr>";
    }
    b += "</table></div>";
    return layout(t.title, b, admin);
}

std::string formView(const Table& t, const std::vector<FormField>& fields, bool isNew,
                     const std::string& action, const std::string& err, bool admin) {
    std::string b = "<h1>" + std::string(isNew ? "Tambah " : "Ubah ") + esc(t.title) + "</h1>";
    if (!err.empty()) b += "<p class=\"err\">" + esc(err) + "</p>";
    b += "<form method=\"post\" action=\"" + esc(action) + "\">";
    for (const auto& f : fields) {
        b += "<label>" + esc(f.label) + (f.req ? " *" : "");
        if (f.kind == "select") {
            b += "<select name=\"" + f.name + "\">";
            for (const auto& o : f.options) {
                b += "<option value=\"" + esc(o.value) + "\"" + (o.selected ? " selected" : "") + ">" +
                     esc(o.label) + "</option>";
            }
            b += "</select>";
        } else if (f.kind == "textarea") {
            b += "<textarea name=\"" + f.name + "\" rows=\"4\">" + esc(f.value) + "</textarea>";
        } else {
            b += "<input type=\"" + f.inputType + "\" name=\"" + f.name + "\" value=\"" + esc(f.value) +
                 "\" step=\"any\">";
        }
        b += "</label>";
    }
    b += "<button>Simpan</button> <a href=\"/t/" + t.name + "\">Batal</a></form>";
    return layout(t.title, b, admin);
}
