// Hamlib rigctld child ownership. GPL-3.0-or-later.
#include "rigctl_process.h"
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#else
#include <spawn.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
extern char **environ;
#endif

RigctlProcess::RigctlProcess() :
#ifdef _WIN32
    process_(NULL),
#else
    pid_(-1),
#endif
    status_("Stopped") {}
RigctlProcess::~RigctlProcess() { stop(); }

std::string RigctlProcess::find_executable() {
#ifdef _WIN32
    char path[32768];
    DWORD n=SearchPathA(NULL,"rigctld.exe",NULL,sizeof(path),path,NULL);
    return n && n<sizeof(path) ? path : "rigctld.exe";
#else
    const char *env=std::getenv("PATH");
    std::stringstream paths(std::string(env ? env : "")+":/opt/homebrew/bin:/usr/local/bin:/usr/bin");
    std::string dir;
    while(std::getline(paths,dir,':')) {
        // Avoid launching a binary from the working directory implicitly.
        if(dir.empty() || dir[0]!='/')continue;
        std::string file=dir+"/rigctld";
        if(access(file.c_str(),X_OK)==0)return file;
    }
    return "rigctld";
#endif
}

#ifdef _WIN32
// Microsoft command line argument quoting (CreateProcess does not use a shell).
static std::string quote_argument(const std::string& value) {
    std::string out="\"";unsigned slashes=0;
    for(char c:value) {
        if(c=='\\') { ++slashes;continue; }
        if(c=='\"')out.append(slashes*2+1,'\\');
        else out.append(slashes,'\\');
        slashes=0;out+=c;
    }
    out.append(slashes*2,'\\');return out+'\"';
}
#endif

bool RigctlProcess::start(const std::string& executable,const std::string& address,
                          int port,int xmlport,const std::string& logfile) {
    // Reject invalid settings before disturbing an existing server.
    if(executable.empty() || address.empty() || port<1 || port>65535 ||
       xmlport<1 || xmlport>65535 || port==xmlport) {
        status_="Invalid address, executable or port";return false;
    }
    stop();
    std::vector<std::string> args={executable,"-v","-m","4","-r",
        "127.0.0.1:"+std::to_string(xmlport),"-T",address,"-t",std::to_string(port)};
#ifdef _WIN32
    SECURITY_ATTRIBUTES security={sizeof(SECURITY_ATTRIBUTES),NULL,TRUE};
    HANDLE log=CreateFileA(logfile.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
                          &security,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(log==INVALID_HANDLE_VALUE) { status_="Cannot open rigctl.log";return false; }
    HANDLE input=CreateFileA("NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                            &security,OPEN_EXISTING,0,NULL);
    STARTUPINFOA si={};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES;
    si.hStdOutput=si.hStdError=log;si.hStdInput=input;
    PROCESS_INFORMATION pi={};std::string command;
    for(const auto& arg:args) { if(!command.empty())command+=' ';command+=quote_argument(arg); }
    std::vector<char> buffer(command.begin(),command.end());buffer.push_back(0);
    BOOL ok=CreateProcessA(executable.c_str(),buffer.data(),NULL,NULL,TRUE,
                           CREATE_NO_WINDOW,NULL,NULL,&si,&pi);
    DWORD error=GetLastError();CloseHandle(log);
    if(input!=INVALID_HANDLE_VALUE)CloseHandle(input);
    if(!ok) { status_="Cannot start rigctld (Windows error "+std::to_string(error)+")";return false; }
    CloseHandle(pi.hThread);process_=pi.hProcess;
#else
    std::vector<char *> argv;
    for(auto& arg:args)argv.push_back(&arg[0]);
    argv.push_back(NULL);
    posix_spawn_file_actions_t actions;
    int error=posix_spawn_file_actions_init(&actions);
    if(error) { status_=std::strerror(error);return false; }
    error=posix_spawn_file_actions_addopen(&actions,STDOUT_FILENO,logfile.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0600);
    if(!error)error=posix_spawn_file_actions_adddup2(&actions,STDOUT_FILENO,STDERR_FILENO);
    if(!error)error=posix_spawn_file_actions_addopen(&actions,STDIN_FILENO,"/dev/null",O_RDONLY,0);
    // A CAT bridge must never inherit flrig's serial device or listening sockets.
    // On macOS close-on-exec-by-default also covers descriptors opened by another
    // thread between preparing these actions and spawning the child.
    posix_spawnattr_t attributes;
    int attribute_error=posix_spawnattr_init(&attributes);
    if(!error)error=attribute_error;
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
    if(!error)error=posix_spawnattr_setflags(&attributes,POSIX_SPAWN_CLOEXEC_DEFAULT);
#else
    DIR *descriptors=NULL;
    if(!error) {
        descriptors=opendir("/proc/self/fd");
        if(!descriptors)descriptors=opendir("/dev/fd");
        if(!descriptors)error=errno;
    }
    if(descriptors) {
        while(!error) {
            errno=0;
            dirent *entry=readdir(descriptors);
            if(!entry) { error=errno;break; }
            char *end=NULL;long fd=std::strtol(entry->d_name,&end,10);
            if(*entry->d_name && !*end && fd>STDERR_FILENO && fd!=dirfd(descriptors))
                error=posix_spawn_file_actions_addclose(&actions,int(fd));
        }
        closedir(descriptors);
    }
#endif
    pid_t child=-1;
    if(!error)error=posix_spawnp(&child,executable.c_str(),&actions,&attributes,argv.data(),environ);
    if(!attribute_error)posix_spawnattr_destroy(&attributes);
    posix_spawn_file_actions_destroy(&actions);
    if(error) { status_="Cannot start rigctld: "+std::string(std::strerror(error));return false; }
    pid_=child;
#endif
    status_="Running on "+address+":"+std::to_string(port);return true;
}

bool RigctlProcess::running() {
#ifdef _WIN32
    if(!process_)return false;
    DWORD code=0;
    if(WaitForSingleObject(process_,0)==WAIT_TIMEOUT)return true;
    GetExitCodeProcess(process_,&code);CloseHandle(process_);process_=NULL;
    status_="rigctld exited ("+std::to_string(code)+"); see rigctl.log";
#else
    if(pid_<0)return false;
    int code=0;pid_t result=waitpid(pid_,&code,WNOHANG);
    if(result==0 || (result<0 && errno==EINTR))return true;
    pid_=-1;
    status_="rigctld exited";
    if(result>0 && WIFEXITED(code))status_+=" ("+std::to_string(WEXITSTATUS(code))+")";
    status_+="; see rigctl.log";
#endif
    return false;
}

void RigctlProcess::stop() {
    if(running()) {
#ifdef _WIN32
        TerminateProcess(process_,0);WaitForSingleObject(process_,1000);
        CloseHandle(process_);process_=NULL;
#else
        // Only signal our own, unreaped child. Bound shutdown even if Hamlib hangs.
        kill(pid_,SIGTERM);
        for(int i=0;i<25;++i) {
            if(!running())break;
            usleep(10000);
        }
        if(pid_>0) {
            kill(pid_,SIGKILL);
            while(waitpid(pid_,NULL,0)<0 && errno==EINTR) {}
            pid_=-1;
        }
#endif
    }
    status_="Stopped";
}
