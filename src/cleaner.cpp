#include "cleaner.hpp"
#include <filesystem>
#include <syslog.h>
#include <stdexcept>
#include <vector>
#include <algorithm>
#include <system_error>

namespace fs = std::filesystem;

struct DirCand {
    fs::path p;
    int depth;
};

void Cleaner::delete_subdirs_up_to_depth(const std::string& root_in, int max_depth) {
    if (max_depth < 1) return;
    std::error_code ec;

    fs::path root = fs::weakly_canonical(root_in, ec);
    if (ec) {
        syslog(LOG_WARNING, "Cannot canonicalize root '%s': %s",
               root_in.c_str(), ec.message().c_str());
        return;
    }

    if (!fs::exists(root) || !fs::is_directory(root)) {
        syslog(LOG_WARNING, "Root '%s' is not a directory or does not exist", root.string().c_str());
        return;
    }

    std::vector<DirCand> to_remove;
    fs::recursive_directory_iterator it(
        root,
        fs::directory_options::skip_permission_denied,
        ec
    ), end;
    if (ec) {
        syslog(LOG_ERR, "Iter error on '%s': %s", root.string().c_str(), ec.message().c_str());
        return;
    }

    for (; it != end; ++it) {
        int d = it.depth();
        if (d == 0) continue;
        if (d > max_depth) {
            if (it->is_directory(ec) && !ec) {
                it.disable_recursion_pending();
            }
            continue;
        }

        if (it->is_directory(ec) && !ec) {
            to_remove.push_back({it->path(), d});
        }
    }

    std::sort(to_remove.begin(), to_remove.end(),
              [](const DirCand& a, const DirCand& b){
                  if (a.depth != b.depth) return a.depth > b.depth;
                  return a.p.string().size() > b.p.string().size();
              });

    for (const auto& cand : to_remove) {
        std::error_code ec2;
        if (!fs::exists(cand.p)) {
            continue;
        }
        auto count = fs::remove_all(cand.p, ec2);
        if (ec2) {
            syslog(LOG_ERR, "Failed to remove '%s': %s",
                   cand.p.string().c_str(), ec2.message().c_str());
        } else if (count > 0) {
            syslog(LOG_INFO, "Removed directory '%s' (entries=%zu)",
                   cand.p.string().c_str(), static_cast<size_t>(count));
        }
    }
}
