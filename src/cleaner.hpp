#pragma once
#include <string>

namespace Cleaner {
    // Deletes all subdirectories of root up to depth `max_depth`.
    // depth=1 => delete direct subfolders only.
    void delete_subdirs_up_to_depth(const std::string& root, int max_depth);
}
