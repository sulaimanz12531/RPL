#include "schema.h"

static Field mk(const std::string& name, const std::string& label, const std::string& kind,
                bool req = false, const std::string& mode = "", const std::string& ref = "",
                std::vector<std::string> opts = {}) {
    return Field{name, label, kind, ref, opts, mode, req};
}

std::vector<Table> tables = {
    Table{"pelanggan", "Pelanggan", "nama", {
        mk("nama", "Nama", "text", true),
        mk("email", "Email", "text", true),
        mk("no_hp", "No HP", "text"),
        mk("password", "Password", "password", true),
    }},
    Table{"admin", "Admin", "username", {
        mk("nama", "Nama", "text", true),
        mk("username", "Username", "text", true),
        mk("password", "Password", "password", true),
    }},
    Table{"template", "Template", "nama_template", {
        mk("nama_template", "Nama Template", "text", true),
        mk("kategori", "Kategori", "select", true, "", "", {"pernikahan", "ulang tahun"}),
        mk("harga", "Harga", "number", true),
        mk("preview_url", "Preview URL", "text"),
    }},
    Table{"pesanan", "Pesanan", "", {
        mk("id_pelanggan", "Pelanggan", "ref", true, "new", "pelanggan"),
        mk("id_template", "Template", "ref", true, "new", "template"),
        mk("tgl_pesan", "Tanggal Pesan", "date", false, "auto"),
        mk("total", "Total", "number", false, "auto"),
        mk("status", "Status", "select", false, "edit", "",
           {"menunggu_bayar", "menunggu_verifikasi", "lunas", "dibatalkan"}),
    }},
    Table{"pembayaran", "Pembayaran", "", {
        mk("id_pesanan", "Pesanan", "ref", true, "new", "pesanan"),
        mk("metode", "Metode", "select", true, "", "", {"transfer bank", "e-wallet"}),
        mk("bukti_bayar", "Bukti Bayar (lokasi file atau URL)", "text", true),
        mk("id_admin", "Admin Pemverifikasi", "ref", false, "edit", "admin"),
        mk("status_verifikasi", "Status Verifikasi", "select", false, "edit", "",
           {"menunggu", "valid", "ditolak"}),
    }},
    Table{"undangan", "Undangan", "judul", {
        mk("id_pesanan", "Pesanan", "ref", true, "new", "pesanan"),
        mk("judul", "Judul", "text", true),
        mk("slug", "Slug", "text", false, "auto"),
        mk("status", "Status", "select", false, "edit", "", {"draf", "terbit", "nonaktif"}),
    }},
    Table{"acara", "Acara", "nama_acara", {
        mk("id_undangan", "Undangan", "ref", true, "", "undangan"),
        mk("nama_acara", "Nama Acara", "text", true),
        mk("tgl_acara", "Tanggal Acara", "date", true),
        mk("lokasi", "Lokasi", "text"),
    }},
    Table{"tamu", "Tamu", "nama_tamu", {
        mk("id_undangan", "Undangan", "ref", true, "new", "undangan"),
        mk("nama_tamu", "Nama Tamu", "text", true),
        mk("no_hp", "No HP", "text"),
        mk("kode_unik", "Kode Unik", "text", false, "auto"),
    }},
    Table{"rsvp", "RSVP", "", {
        mk("id_tamu", "Tamu", "ref", true, "new", "tamu"),
        mk("status_hadir", "Status Hadir", "select", true, "", "", {"hadir", "tidak_hadir", "ragu"}),
        mk("jumlah_hadir", "Jumlah Hadir", "number"),
        mk("ucapan", "Ucapan", "textarea"),
    }},
};

const Table* tableOf(const std::string& name) {
    for (const auto& t : tables) {
        if (t.name == name) return &t;
    }
    return nullptr;
}

std::string pk(const std::string& t) {
    return "id_" + t;
}

bool contains(const std::vector<std::string>& list, const std::string& v) {
    for (const auto& x : list) {
        if (x == v) return true;
    }
    return false;
}

std::string val(const Row& r, const std::string& key) {
    auto it = r.find(key);
    return it == r.end() ? "" : it->second;
}
