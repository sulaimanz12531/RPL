#pragma once
#include "types.h"

bool saveRow(const Table& t, Row& row, const Row* old, std::string& err);
std::string hashPass(const std::string& p);
bool checkPass(const std::string& stored, const std::string& p);
std::string randHex(int n);
std::string trim(const std::string& s);
std::string today();
std::string sha256hex(const std::string& s);
