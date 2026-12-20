// Managed Hamlib server, sharing flrig's existing XML-RPC interface.
// GPL-3.0-or-later.
#include "rigctl_server.h"
#include "rigctl_process.h"
#include "xml_server.h"
#include <FL/Fl.H>
#include <FL/Fl_Preferences.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Int_Input.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Box.H>
#include <cstdlib>
#include <string>

extern std::string RigHomeDir;
namespace {
RigctlProcess process;
Fl_Check_Button *enabled=NULL;
Fl_Input *address=NULL,*binary=NULL;
Fl_Int_Input *port=NULL;
Fl_Box *server_status=NULL;
int upstream_port=0;
bool monitor=false;
std::string notice;
void update_status() {
    process.running();
    if(server_status) {
        const std::string &message = notice.empty() ? process.status() : notice;
        if(!server_status->label() || message != server_status->label())
            server_status->copy_label(message.c_str());
    }
}
void poll(void*) {
    update_status();
    if(monitor)Fl::repeat_timeout(0.5,poll);
}
int parse_port(const char *value) {
    char *end=NULL;long n=std::strtol(value,&end,10);
    return *value && !*end && n>0 && n<=65535 ? int(n) : 0;
}
void apply(Fl_Widget*,void*) {
    if(!enabled)return;
    notice.clear();
    if(enabled->value()) {
        if(!xml_server_available(upstream_port)) {
            process.stop();
            notice="XML-RPC unavailable; check its port";update_status();return;
        }
        if(!process.start(binary->value(),address->value(),parse_port(port->value()),
                          upstream_port,RigHomeDir+"rigctl.log")) {
            update_status();return;
        }
    } else process.stop();
    Fl_Preferences prefs(RigHomeDir.c_str(),"pdxlocations.flrig","rigctl");
    prefs.set("enabled",enabled->value());prefs.set("address",address->value());
    prefs.set("port",port->value());prefs.set("executable",binary->value());prefs.flush();
    update_status();
}
}
void rigctl_server_controls(int x,int y,int w) {
    Fl_Preferences prefs(RigHomeDir.c_str(),"pdxlocations.flrig","rigctl");
    char host[256],number[32],path[4096];int on=0;
    prefs.get("enabled",on,0);prefs.get("address",host,"127.0.0.1",sizeof(host));
    prefs.get("port",number,"4532",sizeof(number));
    prefs.get("executable",path,RigctlProcess::find_executable().c_str(),sizeof(path));
    enabled=new Fl_Check_Button(x+12,y,w-108,24,"Rigctl server (Hamlib)");enabled->value(on);
    Fl_Button *button=new Fl_Button(x+w-84,y,72,24,"Apply");button->callback(apply);
    address=new Fl_Input(x+80,y+32,w-204,24,"Listen:");address->value(host);
    port=new Fl_Int_Input(x+w-72,y+32,60,24,"Port:");port->value(number);
    binary=new Fl_Input(x+80,y+64,w-92,24,"rigctld:");binary->value(path);
    server_status=new Fl_Box(x+12,y+96,w-24,24);
    server_status->align(FL_ALIGN_LEFT|FL_ALIGN_INSIDE);server_status->labelsize(12);
    server_status->tooltip("CAT apps: Hamlib NET rigctl (model 2). Diagnostics: rigctl.log in the configuration directory.");
    update_status();
}
void rigctl_server_start(int xmlport) {
    upstream_port=xmlport;
    if(!monitor) { monitor=true;Fl::add_timeout(0.5,poll); }
    if(enabled && enabled->value())apply(NULL,NULL);
}
void rigctl_server_stop() {
    monitor=false;Fl::remove_timeout(poll);process.stop();update_status();
}

void rigctl_server_radio_changed() {
    // Hamlib discovers modes and capabilities when it opens its flrig backend.
    if(monitor && enabled && enabled->value())apply(NULL,NULL);
}
