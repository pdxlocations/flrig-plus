// Driven by rigctl_server_test.py; this fixture never connects to a physical rig.
#include "rigctl_process.h"
#include <iostream>
#include <string>
#include <cstdlib>
int main(int argc,char **argv) {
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
