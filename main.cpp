#include <iostream>
#include "rules.h"
#include "server.h"
#include "store.h"

void seedAdmin();

int main() {
    initStore("data.db");
    seedAdmin();
    runServer(8080);
    return 0;
}

void seedAdmin() {
    if (!rows("admin").empty()) return;
    Row a;
    a["nama"] = "Administrator";
    a["username"] = "admin";
    a["password"] = hashPass("admin123");
    insert("admin", a);
    save();
    std::cout << "Admin awal dibuat: username admin, password admin123" << std::endl;
}
