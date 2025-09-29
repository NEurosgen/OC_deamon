#include "daemon.hpp"
#include "config.hpp"
#include <iostream>
#include <filesystem>

static void usage(const char* argv0) {
    std::cerr << "Usage: " << argv0 << " <config_path>\n"
              << "Config format:\n"
              << "  interval <seconds>          (optional, default 60)\n"
              << "  /absolute/or/relative/path  <depth>\n"
              << "Lines starting with # are comments.\n";
}

int main(int argc, char** argv) {
    if (argc != 2) {
        usage(argv[0]);
        return 1;
    }
    std::string config_input = argv[1];
    try {
        std::filesystem::path abs = std::filesystem::weakly_canonical(config_input);

        Daemon::instance().set_config_path(abs.string());
        Daemon::instance().run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << std::endl;
        return 2;
    }
    return 0;
}
