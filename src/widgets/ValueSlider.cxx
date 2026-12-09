// ----------------------------------------------------------------------------
// Copyright (C) 2014
//              David Freese, W1HKJ
//
// This file is part of flrig.
//
// flrig is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 3 of the License, or
// (at your option) any later version.
//
// flrig is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
// ----------------------------------------------------------------------------

//======================================================================
// class wheel_slider - based on Fl_Slider
// class wheel_value_slider - based on Fl_Value_Slider
//======================================================================

#include <iostream>

#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <algorithm>
#include "ValueSlider.h"
#include "slider_snap.h"
#include "workspace.h"

namespace {
void cobalt_slider(Fl_Slider *slider,bool value_box) {
    const int value_width=value_box?35:0;
    const int X=slider->x()+value_width+Fl::box_dx(slider->box());
    const int W=std::max(1,slider->w()-value_width-Fl::box_dw(slider->box()));
    const int H=slider->h()-Fl::box_dh(slider->box());
    const double span=slider->maximum()-slider->minimum();
    const double fraction=span?std::max(0.0,std::min(1.0,(slider->value()-slider->minimum())/span)):0.5;
    // Use the same thumb bounds as Fl_Slider::handle, retaining exact hit testing.
    const int thumb=std::min(W,std::max(int(slider->slider_size()*W+0.5),H/2+1+(slider->type()==FL_HOR_NICE_SLIDER?4:0)));
    const int center=X+int(fraction*(W-thumb)+0.5)+thumb/2;
    const int cy=slider->y()+slider->h()/2;
    fl_color(fl_rgb_color(7,10,16));fl_rectf(slider->x(),slider->y(),slider->w(),slider->h());
    const int start=X+thumb/2,track_width=std::max(1,W-thumb);
    fl_color(fl_rgb_color(37,45,61));fl_rectf(start,cy-3,track_width,6);
    fl_color(slider->active_r()?fl_rgb_color(66,125,255):fl_rgb_color(48,66,98));
    fl_rectf(start,cy-3,std::max(0,center-start),6);
    fl_color(fl_rgb_color(43,56,78));fl_rectf(center-3,cy-9,7,18);
    fl_color(fl_rgb_color(191,208,235));fl_rect(center-3,cy-9,7,18);
    fl_color(fl_rgb_color(66,125,255));fl_rectf(center-2,cy-8,2,16);
    if(value_box){char text[128];slider->format(text);fl_font(FL_COURIER,11);fl_color(slider->active_r()?FL_FOREGROUND_COLOR:FL_INACTIVE_COLOR);fl_draw(text,slider->x(),slider->y(),32,slider->h(),FL_ALIGN_RIGHT|FL_ALIGN_INSIDE);}
}
struct EventStep {
    Fl_Valuator &slider;
    Fl_Widget_Tracker tracker;
    double original;
    EventStep(Fl_Valuator &widget) : slider(widget),tracker(&widget),original(widget.step()) {
        slider.step(slider_snap::effective_step(original,workspace_slider_step()));
    }
    ~EventStep(){if(!tracker.deleted())slider.step(original);}
};
int arrow_direction(int key,bool horizontal) {
    if(horizontal)return key==FL_Right?1:key==FL_Left?-1:0;
    return key==FL_Down?1:key==FL_Up?-1:0;
}
}

void Fl_Wheel_Slider::draw() {
    if(workspace_active() && workspace_theme()==3 && horizontal()){
        cobalt_slider(this,false);if(Fl::focus()==this)draw_focus();
    }else Fl_Slider::draw();
}
void Fl_Wheel_Value_Slider::draw() {
    if(workspace_active() && workspace_theme()==3 && horizontal()){
        cobalt_slider(this,true);if(Fl::focus()==this)draw_focus();
    }else Fl_Value_Slider::draw();
}

/* events

 0  FL_NO_EVENT - No event (or an event fltk does not understand) occurred (0).
 1  FL_PUSH - A mouse button was pushed.
 2  FL_RELEASE - A mouse button was released.
 3  FL_ENTER - The mouse pointer entered a widget.
 4  FL_LEAVE - The mouse pointer left a widget.
 5  FL_DRAG - The mouse pointer was moved with a button pressed.
 6  FL_FOCUS - A widget should receive keyboard focus.
 7  FL_UNFOCUS - A widget loses keyboard focus.
 8  FL_KEYBOARD - A key was pressed.
 9  FL_CLOSE - A window was closed.
 10 FL_MOVE - The mouse pointer was moved with no buttons pressed.
 11 FL_SHORTCUT - The user pressed a shortcut key.
 12 FL_DEACTIVATE - The widget has been deactivated.
 13 FL_ACTIVATE - The widget has been activated.
 14 FL_HIDE - The widget has been hidden.
 15 FL_SHOW - The widget has been shown.
 16 FL_PASTE - The widget should paste the contents of the clipboard.
 17 FL_SELECTIONCLEAR - The widget should clear any selections made for the clipboard.
 18 FL_MOUSEWHEEL - The horizontal or vertical mousewheel was turned.
 19 FL_DND_ENTER - The mouse pointer entered a widget dragging data.
 20 FL_DND_DRAG - The mouse pointer was moved dragging data.
 21 FL_DND_LEAVE - The mouse pointer left a widget still dragging data.
 22 FL_DND_RELEASE - Dragged data is about to be dropped.
 23 FL_SCREEN_CONFIGURATION_CHANGED - The screen configuration (number, positions) was changed.
 24 FL_FULLSCREEN - The fullscreen state of the window has changed.
*/
int Fl_Wheel_Slider::handle(int event)
{
	EventStep event_step(*this);

	if (event == FL_RELEASE) {// || event == FL_LEAVE) {
		do_callback();
		return 1;
	}

	if (event==FL_KEYBOARD) {
		int direction=arrow_direction(Fl::event_key(),horizontal());
		if(direction) {
			Fl_Widget_Tracker watch(this);
			handle_push();
			handle_drag(slider_snap::advance(value(),step(),direction,minimum(),maximum()));
			if(!watch.deleted())handle_release();
			return 1;
		}
	}
	if (!Fl::event_inside(this) && event!=FL_FOCUS && event!=FL_UNFOCUS) return 0;

	if (event == FL_MOUSEWHEEL) {
		int d;
		if ( !((d = Fl::event_dy()) || (d = Fl::event_dx())) )
			return Fl_Slider::handle(event);
		if (reverse_) d = -d;
		value(slider_snap::advance(value(),step(),d,minimum(),maximum()));
		do_callback();
		return 1;
	}
	return Fl_Slider::handle(event);
}

int Fl_Wheel_Value_Slider::handle(int event)
{
	EventStep event_step(*this);
	if (event == FL_RELEASE) {// || event == FL_LEAVE) {
		do_callback();
		return 1;
	}

	if (event==FL_KEYBOARD) {
		int direction=arrow_direction(Fl::event_key(),horizontal());
		if(direction) {
			Fl_Widget_Tracker watch(this);
			handle_push();
			handle_drag(slider_snap::advance(value(),step(),direction,minimum(),maximum()));
			if(!watch.deleted())handle_release();
			return 1;
		}
	}
	if (!Fl::event_inside(this) && event!=FL_FOCUS && event!=FL_UNFOCUS) return 0;

	if (event == FL_MOUSEWHEEL) {
		int d;
		if ( !((d = Fl::event_dy()) || (d = Fl::event_dx())) )
			return Fl_Value_Slider::handle(event);
		if (reverse_) d = -d;
		value(slider_snap::advance(value(),step(),d,minimum(),maximum()));
		do_callback();
		return 1;
	}
	return Fl_Value_Slider::handle(event);
}
