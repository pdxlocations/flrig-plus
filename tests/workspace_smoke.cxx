// Linked against the production objects except main.o; never use a real rig profile.
#ifndef NDEBUG
#define NDEBUG
#endif
#define main flrig_application_main
#include "../src/main.cxx"
#undef main
#include "workspace.h"
#define REQUIRE(condition) do { if (!(condition)) { std::fprintf(stderr,"Workspace check failed: %s at line %d\n",#condition,__LINE__); std::exit(1); } } while (0)
#include <cstdio>
#include <vector>
#include <chrono>
#include <FL/Fl_Scroll.H>
#include <FL/fl_draw.H>
#include "rig_meters.h"
extern Fl_Group *grpOTHER;

static std::vector<unsigned char> capture(Fl_Widget *w) {
    const bool window=dynamic_cast<Fl_Window *>(w)!=NULL;
    (window?static_cast<Fl_Window *>(w):w->window())->make_current();
    unsigned char *pixels=fl_read_image(NULL,window?0:w->x(),window?0:w->y(),w->w(),w->h());
    REQUIRE(pixels);
    std::vector<unsigned char> image(pixels,pixels+w->w()*w->h()*3);
    delete[] pixels;
    REQUIRE(*std::min_element(image.begin(),image.end())!=*std::max_element(image.begin(),image.end()));
    return image;
}
static bool same_picture(const std::vector<unsigned char>& a,const std::vector<unsigned char>& b) {
    if(a.size()!=b.size())return false;
    // CoreGraphics can round an antialiased channel differently by one level
    // when a glyph is copied during scrolling versus rasterized afresh.
    for(std::size_t i=0;i<a.size();++i)if(std::abs(int(a[i])-int(b[i]))>1)return false;
    return true;
}
// Startup must never replay 14.110 MHz (or any saved tuning) into a rig.
// This mock owns no serial connection and catches frequency/mode/width writes.
class StartupRadio : public rigbase {
public:
    int writes=0, selections=0, reads_a=0, reads_b=0;
    explicit StartupRadio(const rigbase& original) { static_cast<rigbase&>(*this)=original; }
    unsigned long long get_vfoA() override { ++reads_a;return 7110000; }
    unsigned long long get_vfoB() override { ++reads_b;return 14205000; }
    int get_modeA() override { return 1; }
    int get_modeB() override { return 1; }
    int get_bwA() override { return 0; }
    int get_bwB() override { return 0; }
    void set_vfoA(unsigned long long) override { ++writes; }
    void set_vfoB(unsigned long long) override { ++writes; }
    void set_modeA(int) override { ++writes; }
    void set_modeB(int) override { ++writes; }
    void set_bwA(int) override { ++writes; }
    void set_bwB(int) override { ++writes; }
    void set_split(bool) override { ++writes; }
    void selectA() override { ++selections;inuse=onA; }
    void selectB() override { ++selections;inuse=onB; }
};
static void verify_startup_readback() {
    guard_lock serial(&mutex_serial);
    rigbase *original=selrig;const std::string original_name=xcvr_name;
    const status saved_status=progStatus;
    const XCVR_STATE saved_a=vfoA,saved_b=vfoB,saved_xa=xcvr_vfoA,saved_xb=xcvr_vfoB;
    const bool was_b=vfo==&vfoB;
    for(int ft891=0;ft891<2;++ft891)for(int active=0;active<2;++active)for(int saved=0;saved<2;++saved) {
        StartupRadio radio(*original);
        radio.name_=ft891?rig_FT891.name_:"Startup test radio";
        radio.inuse=active?onB:onA;selrig=&radio;xcvr_name=radio.name_;
        progStatus.use_rig_data=saved;
        progStatus.freq_A=progStatus.freq_B=14110000;
        init_generic_rig();
        REQUIRE(radio.writes==0 && radio.reads_a>0 && radio.reads_b>0);
        REQUIRE(radio.inuse==(active?onB:onA));
        REQUIRE(!ft891 || radio.selections==0);
        REQUIRE(vfoA.freq==7110000 && vfoB.freq==14205000);
        REQUIRE(progStatus.freq_A==7110000 && progStatus.freq_B==14205000);
        REQUIRE(FreqDispA->value()==7110000 && FreqDispB->value()==14205000);
        REQUIRE(vfo==(active?&vfoB:&vfoA));
        selrig=original;
    }
    xcvr_name=original_name;progStatus=saved_status;
    vfoA=saved_a;vfoB=saved_b;xcvr_vfoA=saved_xa;xcvr_vfoB=saved_xb;vfo=was_b?&vfoB:&vfoA;
    enable_xcvr_ui();setModeControl(NULL);updateBandwidthControl();highlight_vfo(NULL);
    std::puts("STARTUP_READBACK_PASS: FT-891 and generic A/B, stale saved frequencies, both legacy settings, no tuning writes");
}
static int frequency_callbacks=0;
static void verify_glass_frequency() {
    Fl_Group *previous=Fl_Group::current();Fl_Group::current(NULL);
    {
        cFreqControl frequency(0,0,280,65,"8");frequency.value(14195000);
        frequency.callback([](Fl_Widget *,void *){++frequency_callbacks;});
        Fl_Widget *digit=frequency.child(2); // Decimal and fill precede units.
        Fl_Callback *callback=digit->callback();
        frequency.glass_style(true);frequency.megahertz(true);frequency.font(FL_HELVETICA_BOLD_ITALIC);
        REQUIRE(frequency.megahertz());
        Fl_Widget *old_focus=Fl::focus();Fl::focus(&frequency);
        char *old_text=Fl::e_text;int old_length=Fl::e_length,old_state=Fl::e_state;
        const char *entry="14.195000";char key[2]={0,0};
        Fl::e_state=0;
        for(const char *p=entry;*p;++p){key[0]=*p;Fl::e_text=key;Fl::e_length=1;Fl::e_keysym=*p;frequency.handle(FL_KEYBOARD);}
        Fl::e_keysym=FL_Enter;frequency.handle(FL_KEYBOARD);
        Fl::e_text=old_text;Fl::e_length=old_length;Fl::e_state=old_state;Fl::focus(old_focus);
        REQUIRE(frequency.value()==14195000);
        REQUIRE(frequency.child(2)==digit && digit->callback()==callback && digit->box()==FL_NO_BOX);
        Fl::e_x=digit->x()+digit->w()/2;Fl::e_y=digit->y()+digit->h()/2;Fl::e_dy=-1;Fl::e_dx=0;
        frequency_callbacks=0;frequency.handle(FL_MOUSEWHEEL);
        REQUIRE(frequency.value()==14195001 && frequency_callbacks==1);
        frequency.numeric_entry_mode(true);frequency.glass_style(false);frequency.glass_style(true,false);
        REQUIRE(frequency.numeric_entry_mode() && frequency.value()==14195001);
        frequency.numeric_entry_mode(false);frequency.glass_style(false);
        REQUIRE(frequency.child(2)==digit && digit->callback()==callback && digit->box()==FL_FLAT_BOX);
    }
    Fl_Group::current(previous);
}
static int combo_callbacks=0;
static void verify_combo(Fl_ComboBox *combo) {
    REQUIRE(combo && combo->lsize()>1 && std::strlen(combo->value())>0);
    Fl_Callback *callback=combo->callback();void *data=combo->user_data();const int index=combo->index();
    combo_callbacks=0;combo->callback([](Fl_Widget *,void *){++combo_callbacks;});
    combo->fl_popbrwsr(combo);Fl::flush();
    Fl_PopBrowser *popup=NULL;
    for(Fl_Window *w=Fl::first_window();w;w=Fl::next_window(w)){
        Fl_PopBrowser *p=dynamic_cast<Fl_PopBrowser *>(w);if(p && p->parentCB==combo)popup=p;
    }
    REQUIRE(popup && popup->visible() && popup->sb()->visible_r());
    REQUIRE(popup->sb()->x()==0 && popup->sb()->y()==0 && popup->sb()->w()==popup->w() && popup->sb()->h()==popup->h());
    REQUIRE(popup->sb()->size()==combo->lsize() && std::strlen(popup->sb()->text(1))>0);
    unsigned char fr,fg,fb,br,bg,bb;Fl::get_color(popup->sb()->textcolor(),fr,fg,fb);Fl::get_color(popup->sb()->color(),br,bg,bb);
    REQUIRE(std::abs(int(fr)-br)+std::abs(int(fg)-bg)+std::abs(int(fb)-bb)>200);
    popup->sb()->select(index==0?2:1);
    Fl::e_keysym=FL_Enter;popup->handle(FL_KEYBOARD);
    REQUIRE(combo_callbacks==1 && combo->index()!=(index));
    combo->index(index);combo->callback(callback,data);
    REQUIRE(!popup->visible() && !Fl::grab());
}
static void verify_arrange_resize() {
    Fl_Widget *panels[]={FreqDispA->parent()->parent(),FreqDispB->parent()->parent(),grpMeters->parent()->parent(),sldrRFGAIN->parent()->parent(),btnPTT->parent()->parent()};
    int bounds[5][4];
    for(int i=0;i<5;++i){bounds[i][0]=panels[i]->x();bounds[i][1]=panels[i]->y();bounds[i][2]=panels[i]->w();bounds[i][3]=panels[i]->h();}
    const int original_w=mainwindow->w(),original_h=mainwindow->h();
    const int sizes[][2]={{original_w+180,original_h+120},{520,440},{420,440},{original_w,original_h}};
    for(int n=0;n<4;++n){
        mainwindow->size(sizes[n][0],sizes[n][1]);
        for(int i=0;i<5;++i){
            REQUIRE(panels[i]->x()==bounds[i][0] && panels[i]->y()==bounds[i][1]);
            REQUIRE(panels[i]->w()==bounds[i][2] && panels[i]->h()==bounds[i][3]);
        }
    }
}
static void verify_controls() {
    Fl_Scroll *body=dynamic_cast<Fl_Scroll *>(btnPTT->parent());
    REQUIRE(body && body==btnTune->parent());
    REQUIRE(dynamic_cast<RigActionLightButton *>(btnPTT));
    REQUIRE(dynamic_cast<RigActionButton *>(btnTune));
    REQUIRE(std::string(btn_tune_on_off->label())=="Tuner");
    REQUIRE(btnPTT->w()==btnTune->w() && btnPTT->h()==30);
    REQUIRE(btnPTT->y()==btnTune->y() || btnTune->y()==btnPTT->y()+36);
    mainwindow->redraw();Fl::flush();
    const int positions[]={36,72,108,36,0,72,0};
    for(int i=0;i<7;++i) {
        body->scroll_to(0,positions[i]);Fl::flush();
        std::vector<unsigned char> partial=capture(body);
        body->redraw();Fl::flush();
        std::vector<unsigned char> full=capture(body);
        if(!same_picture(partial,full)) {
            int left=body->w(),top=body->h(),right=0,bottom=0,count=0;
            for(int y=0;y<body->h();++y)for(int x=0;x<body->w();++x)for(int c=0;c<3;++c)
                if(std::abs(int(partial[(y*body->w()+x)*3+c])-int(full[(y*body->w()+x)*3+c]))>1){left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);++count;}
            std::fprintf(stderr,"Scroll difference step=%d offset=%d count=%d bounds=%d,%d to %d,%d\n",i,body->yposition(),count,left,top,right,bottom);
        }
        REQUIRE(same_picture(partial,full));
        // Repainting a single control must also preserve all its siblings.
        btnA->redraw();Fl::flush();
        REQUIRE(same_picture(partial,capture(body)));
    }
    body->scroll_to(0,0);body->redraw();Fl::flush();
}

static void pointer(Fl_Widget *panel,int x,int y,int event,int dx=0,int dy=0) {
    Fl::e_keysym=FL_Button+FL_LEFT_MOUSE;
    Fl::e_x=x;Fl::e_y=y;
    Fl::e_x_root=mainwindow->x()+x+dx;Fl::e_y_root=mainwindow->y()+y+dy;
    panel->handle(event);
}
struct LayoutSnapshot {
    int width,height,bounds[5][4],order[5];
};
static std::vector<Fl_Widget *> layout_panels(){
    return {FreqDispA->parent()->parent(),FreqDispB->parent()->parent(),grpMeters->parent()->parent(),sldrRFGAIN->parent()->parent(),btnPTT->parent()->parent()};
}
static void verify_compact_resize(){
    const int old_w=mainwindow->w(),old_h=mainwindow->h();
    std::vector<Fl_Widget *> panels=layout_panels();
    Fl_Group *root=panels[0]->parent();
    workspace_arrange(true);mainwindow->size(520,562);
    // Reproduce the user's stacked layout with unused width at its right.
    const int saved[5][4]={{8,40,200,88},{212,40,224,88},{8,134,424,104},{8,241,424,144},{8,390,424,120}};
    for(int i=0;i<5;++i)panels[i]->resize(saved[i][0],root->y()+saved[i][1],saved[i][2],saved[i][3]);
    workspace_arrange(false);
    const int sizes[][2]={{520,440},{420,440},{420,620},{520,562}};
    for(int n=0;n<4;++n){
        mainwindow->size(sizes[n][0],sizes[n][1]);mainwindow->redraw();Fl::flush();
        for(int i=0;i<5;++i){
            Fl_Widget *p=panels[i];
            REQUIRE(p->x()>=8 && p->y()>=root->y()+40);
            REQUIRE(p->x()+p->w()<=root->w()-8 && p->y()+p->h()<=root->y()+root->h()-8);
            for(int j=i+1;j<5;++j){
                Fl_Widget *q=panels[j];
                REQUIRE(p->x()+p->w()<=q->x() || q->x()+q->w()<=p->x() || p->y()+p->h()<=q->y() || q->y()+q->h()<=p->y());
            }
        }
        Fl_Widget *first[]={sldrVOLUME,btnPTT};
        for(int i=0;i<2;++i){
            Fl_Scroll *body=static_cast<Fl_Scroll *>(first[i]->parent());
            body->redraw();Fl::flush();
            REQUIRE(body->yposition()>=0);
            REQUIRE(first[i]->y()+body->yposition()==body->y()+4);
            body->scrollbar.value(body->scrollbar.maximum());body->scrollbar.do_callback();Fl::flush();
            mainwindow->size(mainwindow->w(),mainwindow->h()+40);mainwindow->redraw();Fl::flush();
            REQUIRE(body->yposition()>=0);
            REQUIRE(first[i]->y()+body->yposition()==body->y()+4);
            body->scrollbar.value(0);body->scrollbar.do_callback();Fl::flush();
            REQUIRE(first[i]->y()==body->y()+4);
            REQUIRE(first[i]->y()<body->y()+body->h());
        }
    }
    workspace_reset();mainwindow->size(old_w,old_h);
    std::puts("COMPACT_RESIZE_PASS: 420px width, non-overlapping panes, stable scroll origin and reachable top controls");
}
static LayoutSnapshot layout_snapshot(){
    LayoutSnapshot result;result.width=mainwindow->w();result.height=mainwindow->h();
    std::vector<Fl_Widget *> panels=layout_panels();
    for(int i=0;i<5;++i){Fl_Widget *p=panels[i];result.bounds[i][0]=p->x();result.bounds[i][1]=p->y();result.bounds[i][2]=p->w();result.bounds[i][3]=p->h();result.order[i]=p->parent()->find(p);}
    return result;
}
static void require_layout(const LayoutSnapshot& expected){
    LayoutSnapshot actual=layout_snapshot();REQUIRE(actual.width==expected.width && actual.height==expected.height);
    for(int i=0;i<5;++i){for(int n=0;n<4;++n){
        if(actual.bounds[i][n]!=expected.bounds[i][n])std::fprintf(stderr,"Panel %d bound %d: got %d, expected %d\n",i,n,actual.bounds[i][n],expected.bounds[i][n]);
        REQUIRE(actual.bounds[i][n]==expected.bounds[i][n]);
    }REQUIRE(actual.order[i]==expected.order[i]);}
}
static void verify_stable_resize(){
    const int old_w=mainwindow->w(),old_h=mainwindow->h();
    auto panels=layout_panels();Fl_Group *root=panels[0]->parent();
    workspace_arrange(true);mainwindow->size(520,562);
    const int saved[5][4]={{8,40,200,88},{212,40,224,88},{8,134,424,104},{8,241,424,144},{8,390,424,120}};
    for(int i=0;i<5;++i)panels[i]->resize(saved[i][0],root->y()+saved[i][1],saved[i][2],saved[i][3]);
    workspace_arrange(false);const LayoutSnapshot original=layout_snapshot();
    mainwindow->size(700,562);
    for(int i=0;i<5;++i){REQUIRE(panels[i]->y()==original.bounds[i][1]);REQUIRE(panels[i]->h()==original.bounds[i][3]);}
    mainwindow->size(520,562);require_layout(original);
    mainwindow->size(520,700);
    for(int i=0;i<5;++i){REQUIRE(panels[i]->x()==original.bounds[i][0]);REQUIRE(panels[i]->w()==original.bounds[i][2]);}
    mainwindow->size(520,562);require_layout(original);
    mainwindow->size(420,440);const LayoutSnapshot compact=layout_snapshot();
    REQUIRE(panels[0]->y()==panels[1]->y());
    REQUIRE(panels[0]->y()+panels[0]->h()<=panels[2]->y());
    REQUIRE(panels[2]->y()+panels[2]->h()<=panels[3]->y());
    REQUIRE(panels[3]->y()+panels[3]->h()<=panels[4]->y());
    for(int cycle=0;cycle<3;++cycle){
        mainwindow->size(520,562);require_layout(original);
        // A slow diagonal drag must end exactly where a direct resize does.
        for(int step=1;step<=25;++step)mainwindow->size(520-step*4,562-step*122/25);
        require_layout(compact);
    }
    // Legacy control refreshes detach/reattach the workspace. They must keep
    // the original reference rather than adopting the temporarily small panes.
    adjust_control_positions();require_layout(compact);
    mainwindow->size(520,562);require_layout(original);
    workspace_reset();mainwindow->size(old_w,old_h);
    std::puts("STABLE_RESIZE_PASS: independent axes, preserved stacking, direct/incremental agreement, exact round trips");
}
static void hold_time(){
    const auto until=std::chrono::steady_clock::now()+std::chrono::milliseconds(780);
    while(std::chrono::steady_clock::now()<until)Fl::wait(0.01);
}
static void verify_layout_slots(){
    const int old_w=mainwindow->w(),old_h=mainwindow->h();
    const unsigned long long frequency=FreqDispA->value();const double power=sldrPOWER->value();
    workspace_arrange(true);mainwindow->size(900,560);workspace_reset();
    Fl_Group *root=FreqDispA->parent()->parent()->parent();Fl_Widget *buttons[5]={};
    for(int n=0;n<root->children();++n){Fl_Widget *w=root->child(n);const char *label=w->label();if(dynamic_cast<Fl_Button *>(w) && label && std::strlen(label)==1 && *label>='A' && *label<='E')buttons[*label-'A']=w;}
    for(int i=0;i<5;++i)REQUIRE(buttons[i]);
    Fl_Widget *pane=FreqDispA->parent()->parent();
    REQUIRE(workspace_layout_save(0));const LayoutSnapshot before=layout_snapshot();
    pane->resize(pane->x()+8,pane->y()+8,pane->w()+16,pane->h()+8);
    pointer(buttons[0],buttons[0]->x()+10,buttons[0]->y()+10,FL_PUSH);
    pointer(buttons[0],buttons[0]->x()-10,buttons[0]->y()+10,FL_DRAG);
    pointer(buttons[0],buttons[0]->x()-10,buttons[0]->y()+10,FL_RELEASE);
    hold_time();REQUIRE(workspace_layout_load(0));require_layout(before);
    pane->resize(pane->x()+8,pane->y()+8,pane->w()+16,pane->h()+8);const LayoutSnapshot held=layout_snapshot();
    pointer(buttons[0],buttons[0]->x()+10,buttons[0]->y()+10,FL_PUSH);hold_time();
    pane->resize(pane->x(),pane->y(),pane->w()+8,pane->h());const int after_hold=pane->w();
    pointer(buttons[0],buttons[0]->x()+10,buttons[0]->y()+10,FL_RELEASE);
    REQUIRE(pane->w()==after_hold);REQUIRE(workspace_layout_load(0));require_layout(held);
    LayoutSnapshot saved[5];
    for(int i=0;i<5;++i){
        mainwindow->size(900+i*24,560+i*16);
        pane->resize(8+i*8,root->y()+40+i*8,248+i*8,112+i*8);workspace_focus_panel(i);
        saved[i]=layout_snapshot();REQUIRE(workspace_layout_save(i) && workspace_layout_saved(i));
    }
    // Confirm the persisted file contains a complete slot independently of the live preferences tree.
    {Fl_Preferences disk(RigHomeDir.c_str(),"pdxlocations.flrig","workspace");
     const std::string name=selrig->name_+std::string("_")+char('0'+int(progStatus.UIsize));
     Fl_Preferences rig(disk,name.c_str()),slots(rig,"layout_slots"),slot(slots,"C");int width=0,version=0;
     slot.get("width",width,0);slot.get("version",version,0);REQUIRE(width==saved[2].width && version==1);}
    workspace_settings(false,3);workspace_settings(true,3);
    for(int i=0;i<5;++i){
        pointer(buttons[i],buttons[i]->x()+10,buttons[i]->y()+10,FL_PUSH);
        pointer(buttons[i],buttons[i]->x()+10,buttons[i]->y()+10,FL_RELEASE);require_layout(saved[i]);
    }
    Fl::e_keysym=FL_Enter;buttons[2]->handle(FL_KEYBOARD);require_layout(saved[2]);
    REQUIRE(!workspace_layout_load(-1) && !workspace_layout_save(5) && !workspace_layout_saved(99));require_layout(saved[2]);
    REQUIRE(FreqDispA->value()==frequency && sldrPOWER->value()==power);
    mainwindow->size(520,440);
    for(int i=0;i<5;++i)REQUIRE(buttons[i]->x()>=280 && buttons[i]->x()+buttons[i]->w()<=406);
    mainwindow->size(old_w,old_h);workspace_reset();workspace_arrange(false);
}
static void verify_extras_isolation(){
    Fl_Group *extra=grpTABS?grpTABS:grpOTHER;REQUIRE(extra);
    const int embed=progStatus.embed_tabs,shown=progStatus.show_tabs;
    {
        WorkspaceLegacyGuard legacy;
        // Reproduce a legacy refresh that exposes the Misc tab directly over
        // the main window, as with embedded controls before the workspace.
        mainwindow->add(extra);extra->resize(0,100,425,100);extra->show();
        if(tabsGeneric){tabsGeneric->show();if(genericMisc)tabsGeneric->value(genericMisc);}
    }
    REQUIRE(extra->parent()==tabs_dialog && !tabs_dialog->visible());
    REQUIRE(!btn_xcvr_auto_on->visible_r() && !btn_xcvr_auto_off->visible_r());
    btn_xcvr_auto_on->redraw();if(genericMisc)genericMisc->redraw();Fl::flush();
    REQUIRE(!tabs_dialog->visible());
    progStatus.embed_tabs=1;progStatus.show_tabs=0;show_controls();
    REQUIRE(extra->parent()==tabs_dialog && !tabs_dialog->visible());
    adjust_control_positions();
    REQUIRE(extra->parent()==tabs_dialog && !tabs_dialog->visible());
    workspace_show_extras();
    REQUIRE(tabs_dialog->visible() && extra->parent()==tabs_dialog);
    tabs_dialog->hide();
    progStatus.embed_tabs=embed;progStatus.show_tabs=shown;adjust_control_positions();
    REQUIRE(extra->parent()==tabs_dialog && !tabs_dialog->visible());
}
struct SnapCheck { int step,callbacks; double last; };
static void snap_callback(Fl_Widget *widget,void *data) {
    SnapCheck *check=static_cast<SnapCheck *>(data);
    Fl_Valuator *slider=static_cast<Fl_Valuator *>(widget);
    double value=slider->value();
    REQUIRE(value==slider->minimum() || value==slider->maximum()
        || std::fabs(value/check->step-std::round(value/check->step))<1e-9);
    ++check->callbacks;check->last=value;
}
template<class Slider> static void verify_snap(Slider &slider) {
    slider.type(FL_HOR_SLIDER);slider.bounds(0,100);slider.step(1);
    slider.when(FL_WHEN_RELEASE);
    SnapCheck check={1,0,0};slider.callback(snap_callback,&check);
    const int steps[]={1,5,10};
    for(int n=0;n<3;++n){
        check.step=steps[n];check.callbacks=0;
        slider.value(37);workspace_set_slider_step(steps[n]);
        REQUIRE(slider.value()==37 && check.callbacks==0);
        Fl::e_x=slider.x()+slider.w()/2;Fl::e_y=slider.y()+10;
        Fl::e_dy=-1;Fl::e_dx=0;slider.reverse(true);
        slider.handle(FL_MOUSEWHEEL);
        REQUIRE(slider.value()==(n==0?38:40));REQUIRE(slider.step()==1);
        slider.value(37);Fl::e_x=-100;Fl::e_y=-100;Fl::e_keysym=FL_Left;
        slider.handle(FL_KEYBOARD);
        REQUIRE(slider.value()==(n==0?36:n==1?35:30));REQUIRE(slider.step()==1);
        slider.value(0);check.callbacks=0;
        pointer(&slider,slider.x()+65,slider.y()+10,FL_PUSH);
        pointer(&slider,slider.x()+167,slider.y()+10,FL_DRAG);
        REQUIRE(check.callbacks==0);
        REQUIRE(std::fabs(slider.value()/steps[n]-std::round(slider.value()/steps[n]))<1e-9);
        pointer(&slider,slider.x()+167,slider.y()+10,FL_RELEASE);
        REQUIRE(check.callbacks==1);REQUIRE(slider.step()==1);
    }
    slider.step(2);slider.value(20);workspace_set_slider_step(5);check.step=10;
    Fl::e_x=slider.x()+100;Fl::e_y=slider.y()+10;Fl::e_dy=-1;
    slider.handle(FL_MOUSEWHEEL);REQUIRE(slider.value()==30 && slider.step()==2);
    slider.bounds(3,97);slider.step(1);slider.value(95);workspace_set_slider_step(10);check.step=10;
    slider.handle(FL_MOUSEWHEEL);REQUIRE(slider.value()==97 && check.last==97);
    workspace_set_slider_step(1);
}
// A busy port must not block the dial callback. No physical port is opened.
static void verify_dial_dispatch() {
    if (selrig != &rig_FT891 || progStatus.use_tcpip || progStatus.xcvr_serial_port != "NONE") return;
    REQUIRE(!RigSerial->IsOpen());
    disable_background_polling(true);
    const auto saved = FreqDispA->value();
    {
        guard_lock busy(&mutex_serial);
        for (int i = 0; i < 100; ++i) {
            FreqDispA->value(7110000 + i);
            movFreqA(nullptr, nullptr);
        }
        setFreqDispA();
        REQUIRE(FreqDispA->value() == 7110099);
    }
    for (int n = 0; n < 100; ++n) {
        {
            guard_lock idle(&mutex_serial);
            if (vfoA.freq == 7110099) break;
        }
        MilliSleep(5);
    }
    {
        guard_lock idle(&mutex_serial);
        REQUIRE(vfoA.freq == 7110099);
        // Restore the offline driver's cached dial too, before polling resumes.
        selrig->set_vfoA(saved);
        vfoA.freq = saved;
        FreqDispA->value(saved);
    }
    disable_background_polling(false);
    std::puts("DIAL_DISPATCH_PASS: busy serial lock, queued dial, stale read and final value");
}

static void verify(void *) {
    if (!workspace_active()) {Fl::repeat_timeout(0.2,verify);return;}
    // A previous compact screenshot may have saved a narrow viewport. Start
    // pointer/resize checks at a fixed size so they have room for their drags.
    workspace_arrange(false);mainwindow->size(900,600);workspace_reset();
    Fl_Group *previous=Fl_Group::current();Fl_Group::current(NULL);
    {Fl_Wheel_Value_Slider slider(0,0,240,24);verify_snap(slider);}
    {Fl_Wheel_Slider slider(0,0,240,24);verify_snap(slider);}
    Fl_Group::current(previous);
    verify_dial_dispatch();
    verify_glass_frequency();
    verify_startup_readback();
    workspace_reset();
    workspace_arrange(true);verify_arrange_resize();workspace_arrange(false);
    workspace_reset();
    Fl_Widget *panel=FreqDispA->parent()->parent();
    Fl_Callback *callback=sldrRFGAIN->callback();
    const unsigned long long frequency=FreqDispA->value();
    int x=panel->x(),y=panel->y(),w=panel->w(),h=panel->h();
    workspace_arrange(true);
    pointer(panel,x+20,y+10,FL_PUSH);
    pointer(panel,x+20,y+10,FL_DRAG,24,20);
    pointer(panel,x+20,y+10,FL_RELEASE,24,20);
    REQUIRE(panel->x()==x+24 && panel->y()==y+20);
    x=panel->x();y=panel->y();
    pointer(panel,x+w-4,y+h-4,FL_PUSH);
    pointer(panel,x+w-4,y+h-4,FL_DRAG,36,20);
    pointer(panel,x+w-4,y+h-4,FL_RELEASE,36,20);
    REQUIRE(panel->w()==(w+36+4)/8*8 && panel->h()==(h+20+4)/8*8);
    REQUIRE(panel->w()%8==0 && panel->h()%8==0);
    w=panel->w();h=panel->h();
    // Small pointer movements stay in the current cell; either direction
    // crosses to the next cell without moving the pane's upper-left corner.
    const int changes[]={1,-1,7,-7};
    for(int i=0;i<4;++i){
        int sw=panel->w(),sh=panel->h();
        pointer(panel,x+sw-4,y+sh-4,FL_PUSH);
        pointer(panel,x+sw-4,y+sh-4,FL_DRAG,changes[i],changes[i]);
        pointer(panel,x+sw-4,y+sh-4,FL_RELEASE,changes[i],changes[i]);
        REQUIRE(panel->w()==sw+(i<2?0:i==2?8:-8));
        REQUIRE(panel->h()==sh+(i<2?0:i==2?8:-8));
        REQUIRE(panel->x()==x && panel->y()==y);
    }
    verify_arrange_resize();
    workspace_arrange(false);
    workspace_show_extras();
    REQUIRE(tabs_dialog && tabs_dialog->visible());tabs_dialog->hide();
    workspace_settings(false,0);
    REQUIRE(!workspace_active());
    REQUIRE(sldrRFGAIN->callback()==callback && FreqDispA->value()==frequency);
    workspace_settings(true,0);
    panel=FreqDispA->parent()->parent();
    REQUIRE(panel->x()==x && panel->y()==y && panel->w()==w && panel->h()==h);
    adjust_control_positions();
    panel=FreqDispA->parent()->parent();
    REQUIRE(panel->x()==x && panel->y()==y && panel->w()==w && panel->h()==h);
    REQUIRE(sldrRFGAIN->callback()==callback && FreqDispA->value()==frequency);
    workspace_settings(true,1);
    unsigned char r,g,b;Fl::get_color(FL_BACKGROUND_COLOR,r,g,b);REQUIRE(r<60 && g<60 && b<70);
    workspace_settings(true,0);
    Fl::get_color(FL_BACKGROUND_COLOR,r,g,b);REQUIRE(r>200 && g>200 && b>200);
    progStatus.bg_red=42;progStatus.bg_green=43;progStatus.bg_blue=44;
    workspace_settings(true,2);
    REQUIRE(progStatus.bg_red==42 && progStatus.bg_green==43 && progStatus.bg_blue==44);
    workspace_settings(true,0);
    workspace_reset();mainwindow->size(640,480);
    verify_controls();
    Fl_Widget *panels[]={FreqDispA->parent()->parent(),FreqDispB->parent()->parent(),grpMeters->parent()->parent(),sldrRFGAIN->parent()->parent(),btnA->parent()->parent()};
    for(int i=0;i<5;++i){REQUIRE(panels[i]->x()>=0 && panels[i]->y()>=grp_menu->h());REQUIRE(panels[i]->x()+panels[i]->w()<=mainwindow->w());REQUIRE(panels[i]->y()+panels[i]->h()<=mainwindow->h());}
    REQUIRE(FreqDispA->parent()->parent()->y()==FreqDispB->parent()->parent()->y());
    REQUIRE(grpMeters->parent()->parent()->y()>FreqDispA->parent()->parent()->y());
    workspace_settings(true,3);
    REQUIRE(workspace_theme()==3);
    Fl::get_color(FL_BACKGROUND_COLOR,r,g,b);REQUIRE(r==17 && g==21 && b==28);
    REQUIRE(FreqDispA->child(2)->box()==FL_NO_BOX);
    REQUIRE(FreqDispA->child(2)->labelfont()==FL_HELVETICA_BOLD_ITALIC);
    REQUIRE(FreqDispA->value()==frequency);
    REQUIRE(FreqDispA->megahertz());
    verify_combo(opMODE);verify_combo(opBW);
    FreqDispA->value(frequency+1234);Fl::flush();
    std::vector<unsigned char> digits=capture(FreqDispA);
    FreqDispA->redraw();Fl::flush();
    REQUIRE(same_picture(digits,capture(FreqDispA)));
    FreqDispA->value(frequency);
    verify_controls();
    verify_layout_slots();
    verify_extras_isolation();
    verify_compact_resize();
    verify_stable_resize();
    if(const char *screenshot=std::getenv("FLRIG_WORKSPACE_SCREENSHOT")) {
        const char *size=std::getenv("FLRIG_WORKSPACE_COMPACT_SCREENSHOT");
        mainwindow->size(size?420:900,560);workspace_reset();mainwindow->redraw();Fl::flush();
        std::vector<unsigned char> image=capture(mainwindow);
        FILE *file=std::fopen(screenshot,"wb");REQUIRE(file);
        std::fprintf(file,"P6\n%d %d\n255\n",mainwindow->w(),mainwindow->h());
        REQUIRE(std::fwrite(image.data(),1,image.size(),file)==image.size());std::fclose(file);
    }
    if(const char *screenshot=std::getenv("FLRIG_CONFIG_SCREENSHOT")) {
        select_tab("Xcvr");Fl::wait(0.1);Fl::flush();
        std::vector<unsigned char> image=capture(dlgXcvrConfig);
        FILE *file=std::fopen(screenshot,"wb");REQUIRE(file);
        std::fprintf(file,"P6\n%d %d\n255\n",dlgXcvrConfig->w(),dlgXcvrConfig->h());
        REQUIRE(std::fwrite(image.data(),1,image.size(),file)==image.size());std::fclose(file);
        dlgXcvrConfig->hide();
    }
    workspace_shutdown();
    std::printf("WORKSPACE_SMOKE_PASS layout=%d: drag, grid resize, persistence, legacy restore, themes, reflow, callbacks, slider snapping, control grid, scroll repaint, fixed panes while arranging, MHz input, mode/bandwidth popups, A-E slots and long press, advanced-tab isolation\n",int(progStatus.UIsize));
    std::fflush(stdout);
    std::exit(0);
}
int main(int argc,char **argv) {
    bool isolated=false,test=false;
    for(int i=1;i<argc;++i){if(std::string(argv[i])=="--config-dir" && i+1<argc)isolated=true;if(std::string(argv[i])=="--test")test=true;}
    if(!isolated || !test){std::fprintf(stderr,"Use --test --config-dir <isolated test directory>\n");return 2;}
    Fl::add_timeout(2,verify);
    return flrig_application_main(argc,argv);
}
