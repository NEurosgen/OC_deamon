#pragma once
#include <string>
#include <atomic>
#include <csignal>
#include <vector>

#include "config.hpp"

class Daemon {
public:
    static Daemon& instance();

    void set_config_path(const std::string& abs_path);
    void run();

private:
    Daemon();
    ~Daemon();

    Daemon(const Daemon&) = delete;
    Daemon& operator=(const Daemon&) = delete;

    void daemonize_();
    void setup_logging_();
    void setup_signals_();
    void write_pid_file_();
    void ensure_single_instance_();
    void remember_config_path_();
    void read_remembered_config_path_();

    void load_config_();
    void work_once_();

    static void on_sighup_(int);
    static void on_sigterm_(int);

    void handle_sighup_();
    void handle_sigterm_();


    std::string pidfile_path_;
    std::string confpathfile_path_;
    std::string config_abs_path_;

    std::atomic<bool> running_;
    std::atomic<bool> want_reload_;

    Config config_;
};
