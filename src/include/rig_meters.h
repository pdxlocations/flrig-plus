// Compact shared meter face. Legacy children remain the source of meter state.
#ifndef FLRIG_RIG_METERS_H
#define FLRIG_RIG_METERS_H

#include <FL/Fl_Group.H>
#include <FL/Fl_Light_Button.H>

// Keep the original button event handling and radio callbacks.
class RigActionButton : public Fl_Button {
protected:
	void draw();
public:
	RigActionButton(int X,int Y,int W,int H,const char *L=0) : Fl_Button(X,Y,W,H,L) {}
};
class RigActionLightButton : public Fl_Light_Button {
protected:
	void draw();
public:
	RigActionLightButton(int X,int Y,int W,int H,const char *L=0) : Fl_Light_Button(X,Y,W,H,L) {}
};

class RigMeters : public Fl_Group {
protected:
	void draw();
	int handle(int event);
public:
	RigMeters(int X, int Y, int W, int H);
};

void modern_control_style();
#endif
