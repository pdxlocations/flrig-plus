#ifndef FLRIG_WORKSPACE_H
#define FLRIG_WORKSPACE_H

// Preserve legacy rig-specific layout routines while panels are attached.
class WorkspaceLegacyGuard {
public:
    WorkspaceLegacyGuard();
    ~WorkspaceLegacyGuard();
};
class Fl_Choice;
class Fl_Check_Button;
class Fl_Widget;
extern Fl_Choice *workspace_theme_choice;
extern Fl_Choice *workspace_slider_step_choice;
extern Fl_Check_Button *workspace_enabled_choice;

void workspace_prepare_window();
void workspace_initialize(void * = 0);
void workspace_shutdown();
bool workspace_active();
int workspace_button_role(const Fl_Widget *widget);
bool workspace_enabled();
int workspace_theme();
int workspace_slider_step();
void workspace_set_slider_step(int increment);
void workspace_settings(bool enabled, int theme);
void workspace_arrange(bool enabled);
void workspace_reset();
bool workspace_layout_saved(int slot);
bool workspace_layout_save(int slot);
bool workspace_layout_load(int slot);
void workspace_show_extras();
void workspace_focus_panel(int panel);
#endif
