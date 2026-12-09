// Native integration fixture: only isolated --test profiles are accepted.
#define main flrig_application_main
#include "../src/main.cxx"
#undef main
#include <FL/fl_draw.H>
#include "rigctl_server.h"
#include <cstdio>

static void finish(void*) {
    cbExit(); // Exercise production shutdown, including owned rigctld cleanup.
    std::puts("RIGCTL_GUI_PASS");std::fflush(stdout);std::exit(0);
}
static void ready(void*) {
    select_tab("Server");Fl::wait(.1);Fl::flush();
    if(const char *file=std::getenv("FLRIG_SERVER_SCREENSHOT")) {
        dlgXcvrConfig->make_current();
        unsigned char *pixels=fl_read_image(NULL,0,0,dlgXcvrConfig->w(),dlgXcvrConfig->h());
        if(!pixels)std::abort();
        FILE *out=std::fopen(file,"wb");if(!out)std::abort();
        std::fprintf(out,"P6\n%d %d\n255\n",dlgXcvrConfig->w(),dlgXcvrConfig->h());
        std::fwrite(pixels,1,dlgXcvrConfig->w()*dlgXcvrConfig->h()*3,out);
        std::fclose(out);delete[] pixels;
    }
    std::puts("RIGCTL_GUI_READY");std::fflush(stdout);
    Fl::add_timeout(8,finish);
}
int main(int argc,char **argv) {
    bool isolated=false,test=false;
    for(int i=1;i<argc;++i) {
        if(std::string(argv[i])=="--config-dir" && i+1<argc)isolated=true;
        if(std::string(argv[i])=="--test")test=true;
    }
    if(!isolated || !test)return 2;
    Fl::add_timeout(2,ready);
    return flrig_application_main(argc,argv);
}
