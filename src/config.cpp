#include "config.hpp"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <filesystem>
#include <cctype>
#include <algorithm>
namespace fs = std::filesystem;

static inline bool starts_with(const std::string& s, const std::string& pref) {
    return s.size() >= pref.size() && std::equal(pref.begin(), pref.end(), s.begin());
}

void Config::load_from_file(const std::string& path) {
    rules.clear();
    interval_sec = 60;

    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot open config file: " + path);

    std::string line;
    size_t lineno = 0;

    while (std::getline(in, line)) {
        ++lineno;

        auto notspace = [](int ch){ return !std::isspace(ch); };
        auto l = std::find_if(line.begin(), line.end(), notspace);
        auto r = std::find_if(line.rbegin(), line.rend(), notspace).base();
        std::string s = (l < r) ? std::string(l, r) : std::string();

        if (s.empty() || s[0] == '#') continue;

        std::istringstream iss(s);
        std::string tok1;
        iss >> tok1;
        if (tok1 == "interval") {
            unsigned secs = 0;
            if (!(iss >> secs)) {
                throw std::runtime_error("Bad interval at line " + std::to_string(lineno));
            }
            interval_sec = secs;
            continue;
        }

        std::string folder = tok1;
        int depth = 0;
        if (!(iss >> depth)) {
            throw std::runtime_error("Bad rule at line " + std::to_string(lineno));
        }
        if (depth < 1) {
            throw std::runtime_error("Depth must be >= 1 at line " + std::to_string(lineno));
        }
        rules.push_back(Rule{folder, depth});
    }
}
