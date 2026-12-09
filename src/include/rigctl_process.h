// Hamlib rigctld child ownership. GPL-3.0-or-later.
#ifndef FLRIG_RIGCTL_PROCESS_H
#define FLRIG_RIGCTL_PROCESS_H
#include <string>

class RigctlProcess {
public:
    RigctlProcess();
    ~RigctlProcess();
    bool start(const std::string& executable, const std::string& address,
               int port, int xmlport, const std::string& logfile);
    void stop();
    bool running();
    const std::string& status() const { return status_; }
    static std::string find_executable();
private:
    RigctlProcess(const RigctlProcess&);
    RigctlProcess& operator=(const RigctlProcess&);
#ifdef _WIN32
    void *process_;
#else
    int pid_;
#endif
    std::string status_;
};
#endif
