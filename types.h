#pragma once
#include <map>
#include <string>
#include <vector>

using Row = std::map<std::string, std::string>;

struct Field {
    std::string name;
    std::string label;
    std::string kind;
    std::string ref;
    std::vector<std::string> opts;
    std::string mode;
    bool req;
};

struct Table {
    std::string name;
    std::string title;
    std::string show;
    std::vector<Field> fields;
};
