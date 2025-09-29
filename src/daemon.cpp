#include "daemon.hpp"
#include "cleaner.hpp"

#include <sys/types.h>
#include <sys/stat.h>
#include <syslog.h>
#include <unistd.h>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <thread>
#include <cerrno>
#include <cstring>
#include <cstdio>

namespace fs = std::filesystem;

static std::string env_or(const char* key, const char* fallback) {
    const char* v = std::getenv(key);
    return v ? std::string(v) : std::string(fallback);
}

Daemon& Daemon::instance() {
    static Daemon inst;
    return inst;
}

Daemon::Daemon()
    : running_(false), want_reload_(false)
{
    pidfile_path_      = env_or("DIRCLEANERD_PIDFILE", "/var/run/dircleanerd.pid");
    confpathfile_path_ = env_or("DIRCLEANERD_CONFPATHFILE", "/var/run/dircleanerd.confpath");
}

Daemon::~Daemon() {
    closelog();
}

void Daemon::set_config_path(const std::string& abs_path) {
    config_abs_path_ = abs_path;
}

void Daemon::setup_logging_() {
    openlog("dircleanerd", LOG_PID, LOG_DAEMON);
    syslog(LOG_INFO, "dircleanerd starting up");
}

void Daemon::on_sighup_(int) {
    Daemon::instance().want_reload_.store(true);
}

void Daemon::on_sigterm_(int) {
    Daemon::instance().running_.store(false);
}

void Daemon::setup_signals_() {
    struct sigaction sa{};
    sa.sa_handler = &Daemon::on_sighup_;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    if (sigaction(SIGHUP, &sa, nullptr) < 0) {
        syslog(LOG_ERR, "sigaction SIGHUP failed: %s", strerror(errno));
    }

    sa.sa_handler = &Daemon::on_sigterm_;
    if (sigaction(SIGTERM, &sa, nullptr) < 0) {
        syslog(LOG_ERR, "sigaction SIGTERM failed: %s", strerror(errno));
    }

    sa.sa_handler = SIG_IGN;
    if (sigaction(SIGPIPE, &sa, nullptr) < 0) {
        syslog(LOG_ERR, "sigaction SIGPIPE failed: %s", strerror(errno));
    }
}

void Daemon::ensure_single_instance_() {
    try {
        if (fs::exists(pidfile_path_)) {
            std::ifstream in(pidfile_path_);
            pid_t oldpid = 0;
            in >> oldpid;
            in.close();

            if (oldpid > 1) {
                fs::path proc = fs::path("/proc") / std::to_string(oldpid);
                if (fs::exists(proc)) {
                    syslog(LOG_WARNING, "Existing instance (pid=%d) detected. Sending SIGTERM...", oldpid);
                    if (kill(oldpid, SIGTERM) == 0) {
                        // Wait up to ~5 seconds for it to go away
                        for (int i = 0; i < 50; ++i) {
                            std::this_thread::sleep_for(std::chrono::milliseconds(100));
                            if (!fs::exists(proc)) break;
                        }
                    } else {
                        syslog(LOG_ERR, "Failed to SIGTERM old pid %d: %s", oldpid, strerror(errno));
                    }
                }
            }
        }
    } catch (const std::exception& e) {
        syslog(LOG_ERR, "ensure_single_instance_ exception: %s", e.what());
    }
}

void Daemon::write_pid_file_() {
    try {
        fs::path p = pidfile_path_;
        fs::path dir = p.parent_path();
        if (!dir.empty() && !fs::exists(dir)) {
            fs::create_directories(dir);
        }
        std::ofstream out(pidfile_path_, std::ios::trunc);
        if (!out) {

            fs::path fallback = fs::path(std::getenv("HOME") ? std::getenv("HOME") : ".") / ".local/run/dircleanerd.pid";
            fs::create_directories(fallback.parent_path());
            pidfile_path_ = fallback.string();
            std::ofstream out2(pidfile_path_, std::ios::trunc);
            if (!out2) throw std::runtime_error("Cannot write pid file");
            out2 << getpid() << "\n";
            out2.close();
            syslog(LOG_WARNING, "PID file fallback to %s", pidfile_path_.c_str());
            return;
        }
        out << getpid() << "\n";
        out.close();
    } catch (const std::exception& e) {
        syslog(LOG_ERR, "write_pid_file_ exception: %s", e.what());
    }
}

void Daemon::remember_config_path_() {
    try {
        fs::path p = confpathfile_path_;
        if (!p.parent_path().empty() && !fs::exists(p.parent_path())) {
            fs::create_directories(p.parent_path());
        }
        std::ofstream out(confpathfile_path_, std::ios::trunc);
        if (!out) throw std::runtime_error("Cannot write confpath file");
        out << config_abs_path_ << "\n";
        out.close();
    } catch (const std::exception& e) {
        syslog(LOG_ERR, "remember_config_path_ exception: %s", e.what());
    }
}

void Daemon::read_remembered_config_path_() {
    try {
        if (config_abs_path_.empty() && fs::exists(confpathfile_path_)) {
            std::ifstream in(confpathfile_path_);
            std::string p;
            std::getline(in, p);
            if (!p.empty()) config_abs_path_ = p;
        }
    } catch (const std::exception& e) {
        syslog(LOG_ERR, "read_remembered_config_path_ exception: %s", e.what());
    }
}

void Daemon::daemonize_() {
    pid_t pid = fork();
    if (pid < 0) {
        throw std::runtime_error("fork failed");
    }
    if (pid > 0) {
        _exit(0);
    }

    if (setsid() < 0) {
        throw std::runtime_error("setsid failed");
    }

    pid = fork();
    if (pid < 0) throw std::runtime_error("fork#2 failed");
    if (pid > 0) _exit(0);

    umask(0);
    if (chdir("/") != 0) {
    }


    close(STDIN_FILENO);
    close(STDOUT_FILENO);
    close(STDERR_FILENO);


    int fd = open("/dev/null", O_RDWR);
    if (fd >= 0) {
        dup2(fd, STDIN_FILENO);
        dup2(fd, STDOUT_FILENO);
        dup2(fd, STDERR_FILENO);
        if (fd > STDERR_FILENO) close(fd);
    }
}

void Daemon::load_config_() {
    read_remembered_config_path_();
    if (config_abs_path_.empty()) {
        throw std::runtime_error("No config path available to load");
    }

    Config newcfg;
    newcfg.load_from_file(config_abs_path_);
    config_ = std::move(newcfg);

    syslog(LOG_INFO, "Config loaded: %zu rules, interval=%u sec",
           config_.rules.size(), config_.interval_sec);
}

void Daemon::work_once_() {
    for (const auto& rule : config_.rules) {
        try {
            Cleaner::delete_subdirs_up_to_depth(rule.root, rule.depth);
        } catch (const std::exception& e) {
            syslog(LOG_ERR, "Cleanup error for '%s' depth %d: %s",
                   rule.root.c_str(), rule.depth, e.what());
        }
    }
}

void Daemon::handle_sighup_() {
    want_reload_.store(false);
    syslog(LOG_INFO, "SIGHUP received: reloading config");
    try {
        load_config_();
    } catch (const std::exception& e) {
        syslog(LOG_ERR, "Failed to reload config: %s", e.what());
    }
}

void Daemon::handle_sigterm_() {
    syslog(LOG_INFO, "SIGTERM received: shutting down");
    running_.store(false);
}

void Daemon::run() {
    setup_logging_();
    ensure_single_instance_();
    daemonize_();
    setup_logging_();
    write_pid_file_();
    remember_config_path_();
    setup_signals_();

    try {
        load_config_();
    } catch (const std::exception& e) {
        syslog(LOG_ERR, "Initial config load failed: %s", e.what());
    }

    running_.store(true);
    while (running_.load()) {
        if (want_reload_.load()) {
            handle_sighup_();
        }

        work_once_();

        unsigned sec = config_.interval_sec > 0 ? config_.interval_sec : 60u;
        for (unsigned i = 0; i < sec && running_.load(); ++i) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            if (want_reload_.load()) break;
        }
    }

    syslog(LOG_INFO, "dircleanerd stopped");
}
