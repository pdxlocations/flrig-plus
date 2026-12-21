#include "config.h"
#include "compat.h"
#include "workspace.h"
#include "slider_snap.h"
#include "support.h"
#include "rigpanel.h"
#include "status.h"
#include "rig.h"
#include "ui.h"
#include "rig_meters.h"
#include "dialogs.h"
#include <FL/Fl_Scroll.H>
#include <FL/Fl_Preferences.H>
#include <FL/Fl_Slider.H>
#include <FL/Fl_Input_.H>
#include <FL/Fl_Value_Slider.H>
#include <FL/Fl_Browser_.H>
#include <FL/Fl_Menu_Item.H>
#include <FL/fl_draw.H>
#include <algorithm>
#include <vector>
#include <string>
#include <typeinfo>
#include <cstdio>
#include <ctime>

Fl_Choice *workspace_theme_choice = NULL;
Fl_Choice *workspace_slider_step_choice = NULL;
Fl_Check_Button *workspace_enabled_choice = NULL;

extern Fl_Group *grpMAIN, *grpSLIDERS, *grpBUTTONS, *grpOTHER;
namespace {
const int gap = 8, header = 24, toolbar = 32;
const int minimum_width = 420, minimum_height = 440;
int snapped_pane_size(int requested,int minimum,int available) {
    const int low=(minimum+gap-1)/gap*gap;
    const int high=std::max(low,available/gap*gap);
    return std::max(low,std::min(high,(std::max(minimum,requested)+gap/2)/gap*gap));
}
// Map shared panel edges together, with minimum sizes, instead of rounding
// and clamping each panel independently. This preserves ordering and gaps.
void map_layout_axis(const int bounds[5][4],int axis,int extent,int available,int output[5][2]) {
    struct Constraint {int from,to,minimum;};
    std::vector<int> edges={0,extent};
    for(int i=0;i<5;++i){edges.push_back(bounds[i][axis]);edges.push_back(bounds[i][axis]+bounds[i][axis+2]);}
    std::sort(edges.begin(),edges.end());edges.erase(std::unique(edges.begin(),edges.end()),edges.end());
    std::vector<Constraint> constraints;
    for(int i=0;i+1<int(edges.size());++i)constraints.push_back({i,i+1,0});
    int starts[5],ends[5];
    for(int i=0;i<5;++i){
        starts[i]=std::lower_bound(edges.begin(),edges.end(),bounds[i][axis])-edges.begin();
        ends[i]=std::lower_bound(edges.begin(),edges.end(),bounds[i][axis]+bounds[i][axis+2])-edges.begin();
        int minimum=axis==0?(i<2?140:i==3?220:160):(i<2?64:88);
        constraints.push_back({starts[i],ends[i],std::min(minimum,bounds[i][axis+2])});
    }
    std::vector<int> lower(edges.size(),0),upper(edges.size(),available),positions(edges.size(),0);
    auto limits=[&](){
        std::fill(lower.begin(),lower.end(),0);
        for(int i=0;i<int(edges.size());++i)for(const auto& c:constraints)
            if(c.to==i)lower[i]=std::max(lower[i],lower[c.from]+c.minimum);
    };
    limits();
    if(lower.back()>available){
        // Very tall or wide custom arrangements still fit; only their minimum
        // sizes relax, and their topology remains intact.
        const double factor=double(available)/lower.back();
        for(auto& c:constraints)c.minimum=int(c.minimum*factor);
        limits();
    }
    for(int i=int(edges.size())-1;i>=0;--i)for(const auto& c:constraints)
        if(c.from==i)upper[i]=std::min(upper[i],upper[c.to]-c.minimum);
    for(int i=0;i<int(edges.size());++i){
        int minimum=lower[i];
        for(const auto& c:constraints)if(c.to==i)minimum=std::max(minimum,positions[c.from]+c.minimum);
        const int preferred=int(double(edges[i])*available/std::max(1,extent)+0.5);
        positions[i]=std::max(minimum,std::min(upper[i],preferred));
    }
    for(int i=0;i<5;++i){output[i][0]=positions[starts[i]];output[i][1]=positions[ends[i]]-output[i][0];}
}
class Workspace;
Workspace *desk = NULL;
Fl_Preferences *preferences = NULL;
bool native_prepared = false;
bool enabled = true, mounted = false, suspended = false, editing = false, custom = false;
int slider_step = 1;
int appearance = 3, legacy_depth = 0, saved_width = 820, saved_height = 520;
int legacy_width=425,legacy_height=360,menu_height=0;
Fl_Widget *legacy_resizable = NULL;
std::string layout_rig;
int active_slot=-1;
bool loading_layout=false;
void refresh_slots();
Fl_Color surface() { return fl_rgb_color(progStatus.bg_red, progStatus.bg_green, progStatus.bg_blue); }
Fl_Color ink() { return fl_rgb_color(progStatus.fg_red, progStatus.fg_green, progStatus.fg_blue); }
Fl_Color accent() { return appearance == 3 ? fl_rgb_color(66,125,255) : appearance == 1 ? fl_rgb_color(45,212,191) : fl_rgb_color(13,135,124); }
void load() {
    if (preferences) return;
    preferences = new Fl_Preferences(RigHomeDir.c_str(), "pdxlocations.flrig", "workspace");
    int value = 1;
    preferences->get("enabled", value, 1); enabled = value != 0;
    preferences->get("appearance", appearance, 3);
    preferences->get("slider_step",slider_step,1);slider_step=slider_snap::valid_step(slider_step);
    appearance = appearance>=0 && appearance<=3 ? appearance : 3;
    int revision=0;preferences->get("cobalt_glass_version",revision,0);
    if(!revision){appearance=3;preferences->set("appearance",appearance);preferences->set("cobalt_glass_version",1);preferences->flush();}
}
struct Original {
    Fl_Widget *widget;
    Fl_Group *parent;
    int index, x, y, w, h;
    Fl_Align align;
    Fl_Labeltype labeltype;
    bool visible;
    std::string label;
    int labelsize;
};
std::vector<Original> originals;
Original extra_original;
bool extra_detached=false;
struct Row {
    Fl_Widget *slider, *button;
    const char *name;
    Fl_Box *caption;
};
std::vector<Row> rows;

class LayoutSlot : public Fl_Button {
    bool holding, held, occupied, flash;
    std::string pressed_rig;
    static void clear_flash(void *data){LayoutSlot *b=static_cast<LayoutSlot *>(data);b->flash=false;b->redraw();}
    static void hold(void *data){
        LayoutSlot *b=static_cast<LayoutSlot *>(data);
        if(!b->holding || !mounted || b->pressed_rig!=layout_rig || !b->visible_r() || !b->active_r())return;
        b->held=true;
        workspace_layout_save(b->slot);
    }
    void menu(){
        Fl_Menu_Item items[]={{"Load layout",0,0,0,occupied?0:FL_MENU_INACTIVE},{"Save current layout",0,0,0,0},{0}};
        const Fl_Menu_Item *picked=items->popup(Fl::event_x_root(),Fl::event_y_root());
        if(picked==items)workspace_layout_load(slot);
        else if(picked==items+1)workspace_layout_save(slot);
    }
protected:
    void draw(){
        const Fl_Color old=labelcolor();labelcolor(occupied?ink():fl_color_average(ink(),surface(),0.45f));
        Fl_Button::draw();labelcolor(old);
        if(flash || active_slot==slot){fl_color(flash?fl_rgb_color(91,219,162):accent());fl_rect(x(),y(),w(),h());}
        if(occupied){fl_color(flash?fl_rgb_color(91,219,162):accent());fl_rectf(x()+5,y()+h()-4,w()-10,2);}
    }
public:
    int slot;
    LayoutSlot(int X,int Y,int number,const char *label):Fl_Button(X,Y,22,24,label),holding(false),held(false),occupied(false),flash(false),slot(number){
        labelsize(11);labelfont(FL_HELVETICA_BOLD);callback([](Fl_Widget *,void *){});
    }
    ~LayoutSlot(){cancel();}
    void cancel(){Fl::remove_timeout(hold,this);Fl::remove_timeout(clear_flash,this);holding=false;held=false;flash=false;value(0);}
    void refresh(){occupied=workspace_layout_saved(slot);redraw();}
    void saved_feedback(){flash=true;Fl::remove_timeout(clear_flash,this);Fl::add_timeout(0.8,clear_flash,this);redraw();}
    int handle(int event){
        if(event==FL_PUSH && Fl::event_button()==FL_RIGHT_MOUSE){cancel();menu();return 1;}
        if(event==FL_PUSH && Fl::event_button()==FL_LEFT_MOUSE){
            holding=true;held=false;pressed_rig=layout_rig;Fl::remove_timeout(hold,this);Fl::add_timeout(0.7,hold,this);
        }
        if(event==FL_DRAG && !Fl::event_inside(this)){holding=false;Fl::remove_timeout(hold,this);}
        if(event==FL_LEAVE || event==FL_HIDE || event==FL_DEACTIVATE || event==FL_UNFOCUS){holding=false;Fl::remove_timeout(hold,this);}
        if(event==FL_RELEASE){
            const bool load=holding && !held && Fl::event_inside(this) && pressed_rig==layout_rig;
            holding=false;Fl::remove_timeout(hold,this);const int result=Fl_Button::handle(event);
            if(load)workspace_layout_load(slot);return result;
        }
        if(event==FL_KEYBOARD && (Fl::event_key()==' ' || Fl::event_key()==FL_Enter)){workspace_layout_load(slot);return 1;}
        return Fl_Button::handle(event);
    }
};

class Panel : public Fl_Group {
public:
    int id, min_width, min_height;
    Fl_Scroll *body;
    Fl_Box *anchor;
    bool dragging, resizing;
    int press_x, press_y, old_x, old_y, old_w, old_h;
    std::vector<Fl_Widget *> controls;
    std::vector<Fl_Widget *> visible_controls;
    Panel(int number, const char *title, int minw, int minh)
        : Fl_Group(0,0,minw,minh,title), id(number), min_width(minw), min_height(minh),
          dragging(false), resizing(false) {
        body = new Fl_Scroll(0,header,minw,minh-header);
        body->type(Fl_Scroll::VERTICAL);
        body->scrollbar_size(8);
        body->box(FL_FLAT_BOX);
        body->color(surface());
        // Fl_Scroll ignores hidden children when deriving its content origin.
        // This visible, unpainted marker keeps padding from becoming scroll drift.
        anchor = new Fl_Box(0,header,1,1);
        anchor->box(FL_NO_BOX);
        body->end(); end(); resizable(NULL); labeltype(FL_NO_LABEL);
    }
    void pack();
    void resize(int X, int Y, int W, int H) {
        if(X==x() && Y==y() && W==w() && H==h())return;
        Fl_Widget::resize(X,Y,W,H);
        body->resize(X+4,Y+header,W-8,std::max(1,H-header-4-(id>=3?24:0)));
        pack();
    }
    void draw() {
        fl_push_clip(x(),y(),w(),h());
        // Child/scroll damage must retain existing pixels: Fl_Scroll blits the
        // unchanged area and repaints only the exposed strip.
        if (damage() & ~FL_DAMAGE_CHILD) {
        fl_color(surface()); fl_rectf(x(),y(),w(),h());
        fl_color(appearance==3?fl_rgb_color(76,85,101):fl_color_average(ink(),surface(),0.18f)); fl_rect(x(),y(),w(),h());
        if(appearance==3){fl_color(fl_rgb_color(76,85,101));fl_line(x()+1,y()+header-1,x()+w()-2,y()+header-1);}
        else {fl_color(accent()); fl_rectf(x()+1,y()+1,3,header-2);}
        fl_font(appearance==3?FL_HELVETICA_BOLD_ITALIC:FL_HELVETICA_BOLD,11); fl_color(ink());
        fl_draw(label(),x()+11,y()+1,w()-24,header-2,FL_ALIGN_LEFT);
        if(id<2){
            const bool selected=(id==0)==(selrig->inuse!=onB);
            fl_color(accent());fl_font(FL_HELVETICA_BOLD_ITALIC,10);
            fl_draw(selected?(btnPTT->value()?"TX":"RX"):"STBY",x()+w()-49,y()+1,39,header-2,FL_ALIGN_RIGHT);
        }else if(appearance==3){
            fl_color(accent());for(int r=0;r<3;++r)for(int c=0;c<2;++c)fl_rectf(x()+w()-17+c*3,y()+8+r*3,1,1);
        }
        if (editing || appearance==3) {
            fl_color(editing?accent():fl_rgb_color(96,113,139));
            for (int i=0;i<3;++i) fl_line(x()+w()-5-i*3,y()+h()-3,x()+w()-3,y()+h()-5-i*3);
        }
        }
        draw_children();
        if(id>=3){
            fl_color(surface());fl_rectf(x()+1,y()+h()-25,w()-2,24);
            fl_color(fl_rgb_color(76,85,101));fl_line(x()+1,y()+h()-25,x()+w()-2,y()+h()-25);
            fl_color(fl_color_average(ink(),surface(),0.75f));fl_font(FL_COURIER,10);
            char text[128];
            if(id==3)std::snprintf(text,sizeof(text),"SLIDER SNAP  %d",workspace_slider_step());
            else std::snprintf(text,sizeof(text),"%s / %s",btnPTT->value()?"TX":"RX",selrig->name_.c_str());
            fl_draw(text,x()+10,y()+h()-23,w()-20,20,FL_ALIGN_LEFT);
        }
        fl_pop_clip();
    }
    int handle(int event);
};
class UTCClock : public Fl_Box {
public:
    UTCClock(int H) : Fl_Box(0,0,144,H) {}
    int handle(int event) {
        // A click on the clock must not activate a legacy menu underneath it.
        if(event==FL_PUSH || event==FL_RELEASE || event==FL_ENTER || event==FL_LEAVE)return 1;
        return Fl_Box::handle(event);
    }
};
class Workspace : public Fl_Group {
public:
    Panel *panels[5];
    Fl_Check_Button *arrange;
    Fl_Button *reset, *extras;
    LayoutSlot *slots[5];
    Fl_Box *clock;
    std::string clock_text;
    int last_w, last_h;
    bool reference_valid=false;
    int reference_w=1,reference_h=1,reference_bounds[5][4];
    Workspace(int X,int Y,int W,int H) : Fl_Group(X,Y,W,H),last_w(W),last_h(H) {
        box(FL_FLAT_BOX);
        arrange = new Fl_Check_Button(X+8,Y+4,90,24,"Arrange");
        arrange->labelsize(12);
        arrange->callback([](Fl_Widget *w,void *) { workspace_arrange(static_cast<Fl_Check_Button *>(w)->value()); });
        reset = new Fl_Button(X+102,Y+4,74,24,"Auto layout");
        reset->labelsize(11); reset->callback([](Fl_Widget *,void *) { workspace_reset(); });
        extras = new Fl_Button(X+182,Y+4,90,24,"More controls");
        extras->labelsize(11); extras->callback([](Fl_Widget *,void *) { workspace_show_extras(); });
        static const char *names[]={"A","B","C","D","E"};
        for(int i=0;i<5;++i)slots[i]=new LayoutSlot(X+280+i*26,Y+4,i,names[i]);
        clock = new UTCClock(grp_menu->h());
        // Legacy touch menus draw beyond their own width. Keep their text
        // from showing through the clock on a compact menu row.
        clock->box(FL_FLAT_BOX);
        grp_menu->add(clock);
        clock->hide();
        clock->align(FL_ALIGN_RIGHT|FL_ALIGN_INSIDE);clock->labelfont(FL_COURIER_BOLD);clock->labelsize(12);
        panels[0]=new Panel(0,"VFO A / MAIN",200,76);
        panels[1]=new Panel(1,"VFO B / SUB",200,76);
        panels[2]=new Panel(2,"SIGNAL / TRANSMIT",220,100);
        panels[3]=new Panel(3,"GAIN / FILTERS",260,140);
        panels[4]=new Panel(4,"RADIO CONTROLS",220,120);
        end(); resizable(NULL);
    }
    void layout(bool scale=false) {
        const int X=x()+gap,Y=y()+toolbar+gap,W=w()-2*gap,H=h()-toolbar-2*gap;
        if (!custom) {
            const int top_height=appearance==3?128:96;
            if (W>=800) {
                int mw=std::max(220,W*29/100), aw=(W-mw-2*gap)*55/100,bw=W-mw-aw-2*gap;
                panels[0]->resize(X,Y,aw,top_height); panels[1]->resize(X+aw+gap,Y,bw,top_height);
                panels[2]->resize(X+aw+bw+2*gap,Y,mw,top_height);
                int sw=(W-gap)*53/100;
                panels[3]->resize(X,Y+top_height+gap,sw,H-top_height-gap);
                panels[4]->resize(X+sw+gap,Y+top_height+gap,W-sw-gap,H-top_height-gap);
            } else {
                int aw=(W-gap)/2, mw=std::max(220,(W-gap)*44/100);
                panels[0]->resize(X,Y,aw,84); panels[1]->resize(X+aw+gap,Y,W-aw-gap,84);
                panels[2]->resize(X,Y+92,mw,110);
                panels[4]->resize(X+mw+gap,Y+92,W-mw-gap,110);
                panels[3]->resize(X,Y+210,W,H-210);
            }
        } else {
            if(scale && mounted && !editing && reference_valid){
                int horizontal[5][2],vertical[5][2];
                map_layout_axis(reference_bounds,0,reference_w,W,horizontal);
                map_layout_axis(reference_bounds,1,reference_h,H,vertical);
                for(int i=0;i<5;++i)panels[i]->resize(X+horizontal[i][0],Y+vertical[i][0],horizontal[i][1],vertical[i][1]);
            }else{
                for(int i=0;i<5;++i){
                    Panel *p=panels[i];
                    const int minw=editing?p->min_width:i<2?140:i==3?220:160;
                    const int minh=editing?p->min_height:i<2?64:88;
                    const int pw=std::min(W,std::max(minw,p->w())),ph=std::min(H,std::max(minh,p->h()));
                    p->resize(std::max(X,std::min(X+W-pw,p->x())),std::max(Y,std::min(Y+H-ph,p->y())),pw,ph);
                }
            }
        }
        last_w=w(); last_h=h(); redraw();
    }
    void resize(int X,int Y,int W,int H) {
        if (W==w() && H==h() && X==x() && Y==y()) return;
        if(mounted && custom && !editing && !reference_valid)remember_layout();
        Fl_Widget::resize(X,Y,W,H);
        arrange->position(X+8,Y+4); reset->position(X+102,Y+4); extras->position(X+182,Y+4);
        for(int i=0;i<5;++i)slots[i]->position(X+280+i*26,Y+4);
        grp_menu->resize(0,0,W,menu_height);
        position_clock();
        if(mounted && !loading_layout){active_slot=-1;refresh_slots();}
        if (mounted && editing) {
            // Arrange treats the window as a viewport over fixed pane bounds.
            // Do not scale or clamp panes, even when the viewport gets smaller.
            custom=true;
            last_w=W;last_h=H;
            redraw();
            return;
        }
        layout(true);
    }
    void remember_layout() {
        reference_w=std::max(1,w()-2*gap);reference_h=std::max(1,h()-toolbar-2*gap);
        for(int i=0;i<5;++i){
            const int px=std::max(0,panels[i]->x()-x()-gap),py=std::max(0,panels[i]->y()-y()-toolbar-gap);
            reference_bounds[i][0]=px;reference_bounds[i][1]=py;
            reference_bounds[i][2]=panels[i]->w();reference_bounds[i][3]=panels[i]->h();
            reference_w=std::max(reference_w,px+panels[i]->w());reference_h=std::max(reference_h,py+panels[i]->h());
        }
        reference_valid=true;
    }
    void read_reference(Fl_Preferences& group) {
        reference_valid=false;int version=0;
        group.get("reference_version",version,0);if(version!=1)return;
        group.get("reference_width",reference_w,0);group.get("reference_height",reference_h,0);
        if(reference_w<1 || reference_w>32768 || reference_h<1 || reference_h>32768)return;
        for(int i=0;i<5;++i){
            char key[40];
            for(int n=0;n<4;++n){std::snprintf(key,sizeof(key),"reference_panel_%d_%d",i,n);group.get(key,reference_bounds[i][n],-1);}
            const int *b=reference_bounds[i];
            if(b[0]<0 || b[1]<0 || b[2]<1 || b[3]<1 || b[0]>reference_w || b[1]>reference_h || b[2]>reference_w-b[0] || b[3]>reference_h-b[1])return;
        }
        reference_valid=true;
    }
    void position_clock() {
        const int status_width=tcpip_box && tcpip_box->visible()?64:0;
        clock->resize(grp_menu->x()+grp_menu->w()-152-status_width,
                      grp_menu->y(),144,grp_menu->h());
    }
    void draw() { color(FL_BACKGROUND_COLOR); Fl_Group::draw(); }
};

void refresh_slots(){if(desk)for(int i=0;i<5;++i)desk->slots[i]->refresh();}

void save_layout() {
    if (!desk || !preferences || !mounted) return;
    Fl_Preferences group(*preferences,layout_rig.c_str());
    group.set("custom",int(custom)); group.set("width",mainwindow->w()); group.set("height",mainwindow->h());
    group.set("active_slot",active_slot);
    group.set("reference_version",int(custom && desk->reference_valid));
    if(custom && desk->reference_valid){
        group.set("reference_width",desk->reference_w);group.set("reference_height",desk->reference_h);
        for(int i=0;i<5;++i)for(int n=0;n<4;++n){
            char key[40];std::snprintf(key,sizeof(key),"reference_panel_%d_%d",i,n);group.set(key,desk->reference_bounds[i][n]);
        }
    }
    for (int i=0;i<5;++i) {
        char key[32]; Panel *p=desk->panels[i];
        int values[]={p->x()-desk->x(),p->y()-desk->y(),p->w(),p->h()};
        for (int n=0;n<4;++n) { std::snprintf(key,sizeof(key),"panel_%d_%d",i,n); group.set(key,values[n]); }
        std::snprintf(key,sizeof(key),"order_%d",i);group.set(key,desk->find(p));
    }
    preferences->flush();
}
int Panel::handle(int event) {
    if(event==FL_MOVE && editing && window()){
        bool corner=Fl::event_x()>=x()+w()-14 && Fl::event_y()>=y()+h()-14;
        window()->cursor(corner?FL_CURSOR_SE:Fl::event_y()<y()+header?FL_CURSOR_MOVE:FL_CURSOR_DEFAULT);
    }
    if(event==FL_LEAVE && window())window()->cursor(FL_CURSOR_DEFAULT);
    if (editing && event==FL_PUSH && Fl::event_button()==FL_LEFT_MOUSE) {
        resizing=Fl::event_x()>=x()+w()-14 && Fl::event_y()>=y()+h()-14;
        dragging=!resizing && Fl::event_y()<y()+header;
        if (resizing || dragging) {
            active_slot=-1;refresh_slots();
            press_x=Fl::event_x_root(); press_y=Fl::event_y_root();
            old_x=x();old_y=y();old_w=w();old_h=h();
            // Bring the selected panel to the front without changing controls.
            if (parent()) parent()->add(*this);
            return 1;
        }
    }
    if ((resizing || dragging) && event==FL_DRAG) {
        int dx=Fl::event_x_root()-press_x,dy=Fl::event_y_root()-press_y;
        custom=true;
        if (resizing) {
            const int available_w=desk->x()+desk->w()-gap-old_x;
            const int available_h=desk->y()+desk->h()-gap-old_y;
            resize(old_x,old_y,snapped_pane_size(old_w+dx,min_width,available_w),
                snapped_pane_size(old_h+dy,min_height,available_h));
            desk->redraw();
        } else {
            resize(old_x+dx,old_y+dy,old_w,old_h);
            desk->layout();
        }
        return 1;
    }
    if ((resizing || dragging) && event==FL_RELEASE) {
        resizing=dragging=false;desk->remember_layout();save_layout();return 1;
    }
    return Fl_Group::handle(event);
}
void Panel::pack() {
    const int offset=body->yposition();
    anchor->resize(body->x(),body->y()-offset,1,1);
    for (std::size_t i=0;i<controls.size();++i)
        if (!controls[i]->visible()) controls[i]->resize(body->x(),body->y()-offset,1,1);
    if (id<3) {
        for (std::size_t i=0;i<controls.size();++i)
            controls[i]->resize(body->x()+2,body->y()+2,std::max(1,body->w()-4),std::max(1,body->h()-4));
        return;
    }
    if (id==3) {
        int y=body->y()+4-body->yposition();
        for (std::size_t i=0;i<rows.size();++i) {
            Row &r=rows[i]; if (!r.slider->visible()) { r.caption->hide(); r.caption->resize(body->x(),body->y()-offset,1,1); continue; }
            bool button=r.button && r.button->visible();
            r.caption->show();
            r.caption->resize(body->x()+8,y,76,24);
            if (button) {r.button->labeltype(FL_NO_LABEL);r.button->labelsize(11);r.button->resize(body->x()+86,y,18,24);}
            r.slider->align(FL_ALIGN_INSIDE);r.slider->labeltype(FL_NO_LABEL);
            r.slider->resize(body->x()+108,y,std::max(60,body->w()-124),24);
            y+=28;
        }
        int max_scroll=std::max(0,y+offset-body->y()+4-body->h());
        if(offset>max_scroll)body->scroll_to(0,max_scroll);
        return;
    }
    const int X=body->x()+4, Y=body->y()+4-offset;
    const int available=std::max(1,body->w()-20), spacing=6, height=30;
    const int columns=std::max(1,(available+spacing)/(96+spacing));
    const int width=(available-(columns-1)*spacing)/columns;
    std::vector<Fl_Widget *> grid;
    Fl_Widget *actions[]={btnPTT,btnTune,btn_tune_on_off};
    for (int i=0;i<3;++i)
        if(actions[i] && actions[i]->visible() && std::find(controls.begin(),controls.end(),actions[i])!=controls.end())grid.push_back(actions[i]);
    for (std::size_t i=0;i<controls.size();++i) {
        Fl_Widget *w=controls[i]; if (!w->visible()) continue;
        if(std::find(grid.begin(),grid.end(),w)==grid.end())grid.push_back(w);
    }
    for (std::size_t i=0;i<grid.size();++i)
        grid[i]->resize(X+(i%columns)*(width+spacing),Y+(i/columns)*(height+spacing),width,height);
    int content_height=grid.empty()?8:8+((grid.size()+columns-1)/columns)*(height+spacing)-spacing;
    int max_scroll=std::max(0,content_height-body->h());
    if(offset>max_scroll)body->scroll_to(0,max_scroll);
}
void collect(Fl_Group *g,std::vector<Fl_Widget *> &out) {
    std::vector<Fl_Widget *> children(g->array(),g->array()+g->children());
    for (std::size_t i=0;i<children.size();++i) {
        Fl_Widget *w=children[i];
        if (w==grpOTHER || dynamic_cast<Fl_Tabs *>(w)) continue;
        if (w==FreqDispA || w==FreqDispB || w==grpMeters) {out.push_back(w);continue;}
        Fl_Group *child=dynamic_cast<Fl_Group *>(w);
        if (child && typeid(*child)==typeid(Fl_Group)) {
            if (child->visible() || child==grpMAIN || child==grpSLIDERS || child==grpBUTTONS || child==grpOTHER)
                collect(child,out);
        } else if (w==labelMEMORY || typeid(*w)!=typeid(Fl_Box) || (w->label() && *w->label())) out.push_back(w);
    }
}
void remember(Fl_Widget *w) {
    Original o={w,w->parent(),w->parent()->find(w),w->x(),w->y(),w->w(),w->h(),w->align(),w->labeltype(),!!w->visible(),w->label()?w->label():"",w->labelsize()};
    originals.push_back(o);
}
void park_extras() {
    Fl_Group *extra=grpTABS?grpTABS:grpOTHER;
    if(!extra || !extra->parent())return;
    if(!extra_detached){
        extra_original={extra,extra->parent(),extra->parent()->find(extra),extra->x(),extra->y(),extra->w(),extra->h(),extra->align(),extra->labeltype(),!!extra->visible(),extra->label()?extra->label():"",extra->labelsize()};
        extra_detached=true;
    }
    if(!tabs_dialog){
        Fl_Group *previous=Fl_Group::current();tabs_dialog=new Fl_Double_Window(1024,240,"flrig+ extra controls");
        tabs_dialog->end();Fl_Group::current(previous);
    }
    // A hidden legacy parent is insufficient: rig refreshes can show its tabs
    // again. Give every advanced control a separate, hidden window owner.
    if(extra->parent()!=tabs_dialog)tabs_dialog->add(extra);
    extra->resize(0,0,tabs_dialog->w(),tabs_dialog->h());
    tabs_dialog->hide();
}
void detach() {
    if (!mounted) return;
    save_layout();
    for(int i=0;i<5;++i)desk->slots[i]->cancel();
    desk->hide();
    desk->clock->hide();
    mainwindow->resizable(NULL);
    mainwindow->size(legacy_width,legacy_height);
    grp_menu->resize(0,0,legacy_width,menu_height);
    if(extra_detached) {
        if(tabs_dialog)tabs_dialog->hide();
        extra_original.parent->insert(*extra_original.widget,extra_original.index);
        extra_original.widget->resize(extra_original.x,extra_original.y,extra_original.w,extra_original.h);
        if(!extra_original.visible)extra_original.widget->hide();
        extra_detached=false;
    }
    for (std::size_t i=0;i<originals.size();++i) {
        Original &o=originals[i];
        o.parent->insert(*o.widget,o.index);
        o.widget->resize(o.x,o.y,o.w,o.h);o.widget->align(o.align);o.widget->labeltype(o.labeltype);
        o.widget->labelsize(o.labelsize);
        if(o.widget==btn_tune_on_off || o.widget==btnA || o.widget==btnB)o.widget->copy_label(o.label.c_str());
        if (o.widget==FreqDispA || o.widget==FreqDispB) { if(o.visible)o.widget->show();else o.widget->hide(); }
        o.parent->init_sizes();
    }
    for (std::size_t i=0;i<rows.size();++i) { desk->panels[3]->body->remove(rows[i].caption); delete rows[i].caption; }
    rows.clear(); originals.clear();
    for (int i=0;i<5;++i) {desk->panels[i]->controls.clear();desk->panels[i]->visible_controls.clear();}
    mounted=false; main_group->show(); mainwindow->resizable(legacy_resizable);
}

void theme_widget(Fl_Widget *w) {
    if (dynamic_cast<cFreqControl *>(w) || dynamic_cast<Fl_SigBar *>(w)) return;
    const bool preset=appearance!=2;
    Fl_Color text=preset?ink():fl_rgb_color(progStatus.fg_sys_red,progStatus.fg_sys_green,progStatus.fg_sys_blue);
    w->labelcolor(text);
    if (dynamic_cast<Fl_ComboBox *>(w)) {
        Fl_ComboBox *combo=static_cast<Fl_ComboBox *>(w);
        if(preset)combo->color(appearance==3?fl_rgb_color(3,9,30):FL_BACKGROUND2_COLOR);
        combo->textcolor(text);combo->textfont(FL_HELVETICA);combo->textsize(12);
    } else if (dynamic_cast<Fl_Tree *>(w)) {
        Fl_Tree *tree=static_cast<Fl_Tree *>(w);
        if(preset){tree->box(FL_FLAT_BOX);tree->color(FL_BACKGROUND2_COLOR);tree->selection_color(accent());tree->selectbox(FL_FLAT_BOX);}
        tree->item_labelfgcolor(text);tree->item_labelbgcolor(Fl_Color(0xffffffff));
        tree->connectorcolor(fl_color_average(text,tree->color(),0.45f));
        // Tree items cache their colors independently from the widget label.
        for(Fl_Tree_Item *item=tree->first();item;item=tree->next(item)){
            item->labelfgcolor(text);item->labelbgcolor(Fl_Color(0xffffffff));
        }
    } else if (dynamic_cast<Fl_Input_ *>(w)) {
        Fl_Input_ *in=static_cast<Fl_Input_ *>(w);if(preset)in->color(FL_BACKGROUND2_COLOR);in->textcolor(text);in->cursor_color(accent());
    } else if (dynamic_cast<Fl_Menu_ *>(w)) {
        Fl_Menu_ *menu=static_cast<Fl_Menu_ *>(w);if(preset){menu->color(FL_BACKGROUND_COLOR);menu->selection_color(accent());}menu->textcolor(text);
    } else if (dynamic_cast<Fl_Value_Slider *>(w)) {
        Fl_Value_Slider *slider=static_cast<Fl_Value_Slider *>(w);slider->textcolor(text);if(preset){slider->color(FL_BACKGROUND2_COLOR);slider->selection_color(accent());}
    } else if (dynamic_cast<Fl_Browser_ *>(w)) {
        Fl_Browser_ *browser=static_cast<Fl_Browser_ *>(w);browser->textcolor(text);if(preset)browser->color(FL_BACKGROUND2_COLOR);
    } else if (preset && dynamic_cast<Fl_Button *>(w)) {w->color(appearance==3?fl_rgb_color(53,61,75):FL_BACKGROUND_COLOR);w->selection_color(accent());}
    else if (preset && dynamic_cast<Fl_Group *>(w)) w->color(FL_BACKGROUND_COLOR);
    else if (preset && (w->color()==Fl_Color(246) || w->color()==FL_WHITE || w->color()==FL_LIGHT2)) w->color(FL_BACKGROUND_COLOR);
    Fl_Group *g=dynamic_cast<Fl_Group *>(w);
    if (g) for (int i=0;i<g->children();++i) theme_widget(g->child(i));
    if(dynamic_cast<Fl_ComboBox *>(w)){
        Fl_ComboBox *combo=static_cast<Fl_ComboBox *>(w);combo->flat_style(preset && appearance==3);
        if(preset){combo->color(appearance==3?fl_rgb_color(3,9,30):FL_BACKGROUND2_COLOR);combo->textcolor(text);}
    }
}
void apply_theme() {
    if(appearance!=2) {
    bool dark=appearance==1;
    progStatus.bg_sys_red=dark?27:228;progStatus.bg_sys_green=dark?35:234;progStatus.bg_sys_blue=dark?46:239;
    progStatus.bg2_sys_red=dark?19:250;progStatus.bg2_sys_green=dark?27:252;progStatus.bg2_sys_blue=dark?38:254;
    progStatus.fg_sys_red=progStatus.fg_red=dark?225:25;
    progStatus.fg_sys_green=progStatus.fg_green=dark?233:44;
    progStatus.fg_sys_blue=progStatus.fg_blue=dark?240:57;
    progStatus.bg_red=dark?32:246;progStatus.bg_green=dark?42:249;progStatus.bg_blue=dark?55:252;
    progStatus.slider_red=progStatus.bg2_sys_red;progStatus.slider_green=progStatus.bg2_sys_green;progStatus.slider_blue=progStatus.bg2_sys_blue;
    progStatus.slider_btn_red=dark?45:13;progStatus.slider_btn_green=dark?212:135;progStatus.slider_btn_blue=dark?191:124;
    progStatus.tab_red=progStatus.bg_sys_red;progStatus.tab_green=progStatus.bg_sys_green;progStatus.tab_blue=progStatus.bg_sys_blue;
    if(appearance==3){
        progStatus.bg_sys_red=17;progStatus.bg_sys_green=21;progStatus.bg_sys_blue=28;
        progStatus.bg2_sys_red=7;progStatus.bg2_sys_green=10;progStatus.bg2_sys_blue=16;
        progStatus.fg_sys_red=progStatus.fg_red=243;progStatus.fg_sys_green=progStatus.fg_green=245;progStatus.fg_sys_blue=progStatus.fg_blue=255;
        progStatus.bg_red=7;progStatus.bg_green=10;progStatus.bg_blue=16;
        progStatus.slider_red=20;progStatus.slider_green=28;progStatus.slider_blue=44;
        progStatus.slider_btn_red=66;progStatus.slider_btn_green=125;progStatus.slider_btn_blue=255;
        progStatus.tab_red=17;progStatus.tab_green=21;progStatus.tab_blue=28;
    }
    }
    progStatus.UI_laststate();
    Fl::foreground(progStatus.fg_sys_red,progStatus.fg_sys_green,progStatus.fg_sys_blue);
    if(appearance==3)Fl::set_color(FL_SELECTION_COLOR,66,125,255);
    for (Fl_Window *w=Fl::first_window();w;w=Fl::next_window(w)) {theme_widget(w);w->redraw();}
    // Hidden dialogs are absent from FLTK's shown-window list.
    if(dlgXcvrConfig){theme_widget(dlgXcvrConfig);dlgXcvrConfig->redraw();}
    if(tabs_dialog){theme_widget(tabs_dialog);tabs_dialog->redraw();}
    if(desk)for(int i=0;i<5;++i)desk->panels[i]->body->color(surface());
    if(FreqDispA && FreqDispB){
        FreqDispA->megahertz(mounted);FreqDispB->megahertz(mounted);
        FreqDispA->display_mode(selrig->get_modename_(vfoA.imode));FreqDispB->display_mode(selrig->get_modename_(vfoB.imode));
        FreqDispA->glass_style(appearance==3,selrig->inuse!=onB);FreqDispB->glass_style(appearance==3,selrig->inuse==onB);
        if(appearance==3){
            FreqDispA->font(FL_HELVETICA_BOLD_ITALIC);FreqDispB->font(FL_HELVETICA_BOLD_ITALIC);
            FreqDispA->SetCOLORS(fl_rgb_color(255,255,255),fl_rgb_color(0,26,114));
            FreqDispB->SetCOLORS(fl_rgb_color(255,255,255),fl_rgb_color(8,14,27));
        }
    }
    if(desk && mounted && !custom)desk->layout();
    modern_control_style();
}
void attach() {
    if (!enabled || mounted || !main_group || !FreqDispA || !grpMeters) return;
    legacy_width=mainwindow->w();legacy_height=mainwindow->h();
    if(!menu_height)menu_height=grp_menu->h();
    Fl_Group *previous=Fl_Group::current();mainwindow->begin();
    if (!desk) { legacy_resizable=mainwindow->resizable();desk=new Workspace(0,grp_menu->h(),820,498); }
    mainwindow->end();Fl_Group::current(previous);
    std::vector<Fl_Widget *> candidates;collect(main_group,candidates);
    // Avoid collecting a frequency's component buttons or a meter's legacy children.
    for (std::size_t i=0;i<candidates.size();++i) remember(candidates[i]);
    Row definitions[]={
        {sldrVOLUME,btnVol,"Volume",NULL},{sldrRFGAIN,btnAGC,"RF gain",NULL},
        {sldrSQUELCH,NULL,"Squelch",NULL},{sldrNR,btnNR,"NR",NULL},
        {sldrNOTCH,btnNotch,"Notch",NULL},{sldrIFSHIFT,btnIFsh,"IF shift",NULL},
        {sldrINNER,btnLOCK,"PBT in",NULL},{sldrOUTER,btnCLRPBT,"PBT out",NULL},
        {sldrMICGAIN,NULL,"Mic gain",NULL},{sldrPOWER,btnPOWER,"RF power",NULL}};
    for (std::size_t i=0;i<sizeof(definitions)/sizeof(Row);++i)
        if (definitions[i].slider && std::find(candidates.begin(),candidates.end(),definitions[i].slider)!=candidates.end()) rows.push_back(definitions[i]);
    for (std::size_t i=0;i<candidates.size();++i) {
        Fl_Widget *w=candidates[i];int id=4;
        if (w==FreqDispA)id=0;else if(w==FreqDispB)id=1;else if(w==grpMeters)id=2;
        else for (std::size_t n=0;n<rows.size();++n) if(w==rows[n].slider || (w==rows[n].button && rows[n].slider->visible()))id=3;
        desk->panels[id]->body->add(w);desk->panels[id]->controls.push_back(w);
        if (id<3) w->show();
        if (w==btn_show_controls) w->hide();
        if (w==btn_tune_on_off) w->copy_label("Tuner");
        if (w==btnA) w->copy_label("VFO A");
        if (w==btnB) w->copy_label("VFO B");
    }
    for (std::size_t i=0;i<rows.size();++i) {
        Fl_Group::current(desk->panels[3]->body);
        rows[i].caption=new Fl_Box(0,0,76,24,rows[i].name); rows[i].caption->labelsize(11);rows[i].caption->align(FL_ALIGN_LEFT|FL_ALIGN_INSIDE);
    }
    Fl_Group::current(previous);
    layout_rig=selrig->name_+std::string("_")+char('0'+int(progStatus.UIsize));
    Fl_Preferences group(*preferences,layout_rig.c_str());int value=0;
    group.get("custom",value,0);custom=value!=0;
    group.get("active_slot",active_slot,-1);if(active_slot<0 || active_slot>4)active_slot=-1;
    group.get("width",saved_width,820);group.get("height",saved_height,520);
    saved_width=std::max(minimum_width,std::min(8192,saved_width));saved_height=std::max(minimum_height,std::min(4320,saved_height));
    mainwindow->resizable(NULL);mainwindow->size(saved_width,saved_height);mainwindow->size_range(minimum_width,minimum_height);
    grp_menu->resize(0,0,saved_width,menu_height);
    desk->resize(0,menu_height,saved_width,saved_height-menu_height);
    if (custom) for(int i=0;i<5;++i) {
        int values[]={8,toolbar+8,240,140};char key[32];
        for(int n=0;n<4;++n){std::snprintf(key,sizeof(key),"panel_%d_%d",i,n);group.get(key,values[n],values[n]);}
        desk->panels[i]->resize(desk->x()+values[0],desk->y()+values[1],values[2],values[3]);
    }
    std::vector<std::pair<int,Panel *> > panel_order;
    for(int i=0;i<5;++i){char key[32];int order=i;std::snprintf(key,sizeof(key),"order_%d",i);group.get(key,order,i);panel_order.push_back(std::make_pair(order,desk->panels[i]));}
    std::stable_sort(panel_order.begin(),panel_order.end(),[](const std::pair<int,Panel *>& a,const std::pair<int,Panel *>& b){return a.first<b.first;});
    for(std::size_t i=0;i<panel_order.size();++i)desk->add(*panel_order[i].second);
    park_extras();
    mounted=true;main_group->hide();desk->show();desk->clock->show();desk->position_clock();desk->layout();
    desk->read_reference(group);if(!custom || !desk->reference_valid)desk->remember_layout();
    refresh_slots();
    for(int i=0;i<5;++i)desk->panels[i]->pack();
    mainwindow->resizable(desk);mainwindow->init_sizes();
    if(!native_prepared) {mainwindow->hide();mainwindow->show();native_prepared=true;}
    apply_theme();
}
void tick(void *) {
    if (mounted && !legacy_depth) {
        if(main_group->visible())main_group->hide();
        desk->position_clock();
        const std::time_t now=std::time(NULL);std::tm utc;
#ifdef _WIN32
        gmtime_s(&utc,&now);
#else
        gmtime_r(&now,&utc);
#endif
        char text[24];std::strftime(text,sizeof(text),"%H:%M:%S UTC",&utc);
        if(desk->clock_text!=text){desk->clock_text=text;desk->clock->copy_label(text);}
        FreqDispA->display_mode(selrig->get_modename_(vfoA.imode));FreqDispB->display_mode(selrig->get_modename_(vfoB.imode));
        // Only the VFO headers and radio footer depend on these values.
        static int last_vfo = -1, last_ptt = -1;
        static std::string last_rig;
        const bool changed = last_ptt != btnPTT->value() || last_rig != selrig->name_;
        for(int i=0;i<5;++i) {
            Panel *p=desk->panels[i];
            size_t count=0;
            bool repack=false;
            for(auto *control : p->controls) {
                if(!control->visible())continue;
                if(count>=p->visible_controls.size() || p->visible_controls[count]!=control) repack=true;
                ++count;
            }
            if(repack || count!=p->visible_controls.size()){
                p->visible_controls.clear();
                for(auto *control : p->controls) if(control->visible())p->visible_controls.push_back(control);
                p->pack();
                p->redraw();
            } else if ((i<2 && (changed || last_vfo!=selrig->inuse)) || (i==4 && changed)) {
                p->redraw();
            }
        }
        last_vfo=selrig->inuse;
        last_ptt=btnPTT->value();
        last_rig=selrig->name_;
    }
    Fl::repeat_timeout(0.2,tick);
}
}

void workspace_prepare_window(){load();if(enabled){mainwindow->size_range(minimum_width,minimum_height);native_prepared=true;}}
bool workspace_active(){return mounted;}
int workspace_button_role(const Fl_Widget *widget){
    if(!mounted || !desk || !widget)return 0;
    if(widget->parent()==desk->panels[3]->body)return 2;
    if(widget->parent()==desk->panels[4]->body)return 1;
    return 0;
}
bool workspace_enabled(){load();return enabled;}
int workspace_theme(){load();return appearance;}
int workspace_slider_step(){load();return slider_step;}
void workspace_set_slider_step(int increment){load();slider_step=slider_snap::valid_step(increment);preferences->set("slider_step",slider_step);preferences->flush();}
void workspace_initialize(void *) {
    load();
    if (!main_group || (grpInitializing && grpInitializing->visible())) {Fl::repeat_timeout(0.2,workspace_initialize);return;}
    if(enabled)attach();else apply_theme();
    Fl::remove_timeout(tick);Fl::add_timeout(0.2,tick);
}
void workspace_shutdown(){save_layout();Fl::remove_timeout(tick);if(desk)for(int i=0;i<5;++i)desk->slots[i]->cancel();}
void workspace_arrange(bool value){const bool was_editing=editing;editing=value;if(desk){desk->arrange->value(value);if(was_editing && !value)desk->remember_layout();desk->redraw();}if(!value)save_layout();}
void workspace_reset(){custom=false;active_slot=-1;if(desk){desk->reference_valid=false;desk->layout();refresh_slots();save_layout();}}

bool workspace_layout_saved(int slot){
    if(slot<0 || slot>4 || !preferences || layout_rig.empty())return false;
    Fl_Preferences rig(*preferences,layout_rig.c_str());
    const char key[]={char('A'+slot),0};
    if(!rig.groupExists("layout_slots"))return false;
    Fl_Preferences slots(rig,"layout_slots");if(!slots.groupExists(key))return false;
    Fl_Preferences saved(slots,key);int version=0;saved.get("version",version,0);return version==1;
}
bool workspace_layout_save(int slot){
    if(slot<0 || slot>4 || !mounted || !desk)return false;
    desk->remember_layout();
    Fl_Preferences rig(*preferences,layout_rig.c_str()),slots(rig,"layout_slots");
    const char name[]={char('A'+slot),0};Fl_Preferences saved(slots,name);
    saved.set("width",mainwindow->w());saved.set("height",mainwindow->h());
    for(int i=0;i<5;++i){
        Panel *p=desk->panels[i];const int values[]={p->x()-desk->x(),p->y()-desk->y(),p->w(),p->h()};char key[32];
        for(int n=0;n<4;++n){std::snprintf(key,sizeof(key),"panel_%d_%d",i,n);saved.set(key,values[n]);}
        int order=0;for(int n=0;n<desk->children();++n)if(desk->child(n)==p)order=n;
        std::snprintf(key,sizeof(key),"order_%d",i);saved.set(key,order);
    }
    saved.set("version",1);active_slot=slot;save_layout();refresh_slots();desk->slots[slot]->saved_feedback();return true;
}
bool workspace_layout_load(int slot){
    if(!mounted || !desk || !workspace_layout_saved(slot))return false;
    Fl_Preferences rig(*preferences,layout_rig.c_str()),slots(rig,"layout_slots");
    const char name[]={char('A'+slot),0};Fl_Preferences saved(slots,name);
    int width,height;saved.get("width",width,820);saved.get("height",height,520);
    width=std::max(minimum_width,std::min(8192,width));height=std::max(minimum_height,std::min(4320,height));
    const bool arranging=editing;loading_layout=true;editing=true;custom=true;
    mainwindow->size(width,height);grp_menu->resize(0,0,width,menu_height);
    editing=arranging;loading_layout=false;
    std::vector<std::pair<int,Panel *> > order;
    for(int i=0;i<5;++i){
        int values[]={8,toolbar+gap,240,140};char key[32];
        for(int n=0;n<4;++n){std::snprintf(key,sizeof(key),"panel_%d_%d",i,n);saved.get(key,values[n],values[n]);}
        Panel *p=desk->panels[i];
        p->resize(desk->x()+std::max(gap,std::min(4800,values[0])),desk->y()+std::max(toolbar+gap,std::min(3200,values[1])),std::max(32,std::min(4800,values[2])),std::max(32,std::min(3200,values[3])));
        int index=i;std::snprintf(key,sizeof(key),"order_%d",i);saved.get(key,index,i);order.push_back(std::make_pair(index,p));
        p->body->scroll_to(0,0);
    }
    std::stable_sort(order.begin(),order.end(),[](const std::pair<int,Panel *>& a,const std::pair<int,Panel *>& b){return a.first<b.first;});
    for(std::size_t i=0;i<order.size();++i)desk->add(*order[i].second);
    desk->last_w=desk->w();desk->last_h=desk->h();desk->remember_layout();mainwindow->init_sizes();desk->redraw();
    active_slot=slot;save_layout();refresh_slots();return true;
}
void workspace_settings(bool value,int theme){
    load();if(mounted && !value)detach();enabled=value;appearance=theme>=0 && theme<=3 ? theme : 3;
    preferences->set("enabled",int(enabled));preferences->set("appearance",appearance);preferences->flush();
    if(enabled)attach();else {adjust_control_positions();grp_menu->resize(0,0,mainwindow->w(),menu_height?menu_height:grp_menu->h());mainwindow->redraw();}
    apply_theme();
}
void workspace_show_extras(){
    if(!mounted)return;
    Fl_Group *extra=grpTABS ? grpTABS : grpOTHER;
    if(!extra)return;
    if(!extra_detached)park_extras();
    extra->show();tabs_dialog->show();
}
void workspace_focus_panel(int panel){if(desk && mounted && panel>=0 && panel<5){desk->add(*desk->panels[panel]);active_slot=-1;refresh_slots();desk->redraw();}}
WorkspaceLegacyGuard::WorkspaceLegacyGuard(){
    ++legacy_depth;if(mounted && legacy_depth==1){saved_width=mainwindow->w();saved_height=mainwindow->h();detach();suspended=true;}
}
WorkspaceLegacyGuard::~WorkspaceLegacyGuard(){
    --legacy_depth;if(!legacy_depth && suspended){suspended=false;attach();}
}
