// Driven by rigctl_server_test.py; this fixture never connects to a physical rig.
#include "rigctl_process.h"
#include <iostream>
#include <string>
#include <cstdlib>
#include <fstream>
#ifndef _WIN32
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#endif
int main(int argc,char **argv) {
#ifndef _WIN32
    if(argc>1 && std::string(argv[1])=="-v" && std::getenv("FLRIG_DESCRIPTOR_PROBE")) {
        int fd=std::atoi(std::getenv("FLRIG_DESCRIPTOR_PROBE"));
        bool closed=fcntl(fd,F_GETFD)<0 && errno==EBADF;
        std::cout<<(closed?"DESCRIPTORS_CLOSED":"DESCRIPTOR_LEAK")<<std::endl;
        return closed?0:1;
    }
    if(argc==3 && std::string(argv[1])=="--check-descriptors") {
        int device=open("/dev/null",O_RDWR);
        if(device<0 || dup2(device,100)!=100)return 1;
        close(device);
        if(fcntl(100,F_SETFD,0))return 1;
        setenv("FLRIG_DESCRIPTOR_PROBE","100",1);
        RigctlProcess child;
        if(!child.start(argv[0],"127.0.0.1",4532,12345,argv[2]))return 1;
        for(int i=0;i<1000 && child.running();++i)usleep(5000);
        if(child.running())return 1;
        std::ifstream log(argv[2]);std::string line;std::getline(log,line);
        bool pass=line=="DESCRIPTORS_CLOSED" && fcntl(100,F_GETFD)>=0;
        close(100);
        std::cout<<(pass?"DESCRIPTOR_ISOLATION_PASS":"DESCRIPTOR_ISOLATION_FAIL")<<std::endl;
        return pass?0:1;
    }
#endif
    if(argc!=5)return 2;
    RigctlProcess process;
    auto start=[&]() { return process.start(argv[1],"127.0.0.1",std::atoi(argv[2]),std::atoi(argv[3]),argv[4]); };
    std::cout<<(start()?"STARTED":"FAILED")<<std::endl;
    std::string command;
    while(std::getline(std::cin,command)) {
        if(command=="stop") { process.stop();std::cout<<"STOPPED"<<std::endl; }
        else if(command=="start")std::cout<<(start()?"STARTED":"FAILED")<<std::endl;
        else if(command=="invalid") {
            bool ok=process.start(argv[1],"127.0.0.1",0,std::atoi(argv[3]),argv[4]);
            std::cout<<(!ok && process.running()?"PRESERVED":"FAILED")<<std::endl;
        }
        else if(command=="quit")break;
        else std::cout<<(process.running()?"RUNNING ":"EXITED ")<<process.status()<<std::endl;
    }
}
