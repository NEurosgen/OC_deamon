#pragma once
#include <string>
#include <vector>

struct Rule {
    std::string root;
    int depth = 0;
};

struct Config {
    std::vector<Rule> rules;
    unsigned interval_sec = 60;

    void load_from_file(const std::string& path);
};
