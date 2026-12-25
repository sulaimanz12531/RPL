#pragma once
#include <string>
#include <vector>
#include "types.h"

struct Link {
    std::string href;
    std::string text;
};

struct ListRow {
    std::string id;
    std::vector<std::string> cells;
    std::vector<Link> links;
};

struct Option {
    std::string value;
    std::string label;
    bool selected;
};

struct FormField {
    std::string name;
    std::string label;
    std::string kind;
    std::string inputType;
    std::string value;
    bool req;
    std::vector<Option> options;
};

std::string esc(const std::string& s);
std::string urlEncode(const std::string& s);
std::string layout(const std::string& title, const std::string& body, bool admin);
std::string listView(const Table& t, const std::vector<std::string>& heads,
                     const std::vector<ListRow>& items, const std::string& err, bool admin);
std::string formView(const Table& t, const std::vector<FormField>& fields, bool isNew,
                     const std::string& action, const std::string& err, bool admin);
