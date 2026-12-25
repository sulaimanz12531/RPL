#pragma once
#include "types.h"

extern std::vector<Table> tables;

const Table* tableOf(const std::string& name);
std::string pk(const std::string& t);
bool contains(const std::vector<std::string>& list, const std::string& v);
std::string val(const Row& r, const std::string& key);
