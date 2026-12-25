#pragma once
#include <mutex>
#include "types.h"

extern std::mutex mu;

void initStore(const std::string& path);
void save();
std::vector<Row>& rows(const std::string& t);
Row* find(const std::string& t, const std::string& id);
std::vector<Row> findBy(const std::string& t, const std::string& key, const std::string& v);
std::string insert(const std::string& t, Row r);
void replace(const std::string& t, const Row& r);
void remove(const std::string& t, const std::string& id);
std::string referenced(const std::string& t, const std::string& id);
