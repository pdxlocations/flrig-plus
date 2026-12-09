#include "config.h"
#include "compat.h"
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <cstdio>
#include <algorithm>
#include "rig_meters.h"
#include "support.h"
#include "status.h"
#include "rig.h"
#include "ui.h"
#include "workspace.h"

namespace {
void glass_key(int X,int Y,int W,int H,Fl_Color base) {
	const Fl_Color top=fl_color_average(base,FL_WHITE,0.76f);
	const Fl_Color middle=fl_color_average(base,FL_BLACK,0.74f);
	for(int row=0;row<H;++row){
		const float t=float(row)/(H>1?H-1:1);
		fl_color(t<0.5f?fl_color_average(middle,top,t*2):fl_color_average(base,middle,(t-0.5f)*2));
		fl_line(X,Y+row,X+W-1,Y+row);
	}
	fl_color(fl_color_average(base,FL_WHITE,0.6f));fl_rect(X,Y,W,H);
	fl_color(fl_color_average(base,FL_WHITE,0.8f));fl_line(X+1,Y+1,X+W-2,Y+1);
	fl_color(fl_color_average(base,FL_BLACK,0.4f));fl_line(X+1,Y+H-2,X+W-2,Y+H-2);
}
double bounded(double value) {
	return value > 0 ? (value < 100 ? value : 100) : 0;
}

void control_box(int X, int Y, int W, int H, Fl_Color color) {
	if(workspace_theme()==3){glass_key(X,Y,W,H,color);return;}
	fl_color(color);
	fl_rectf(X, Y, W, H);
	fl_color(fl_color_average(color, FL_FOREGROUND_COLOR, 0.78f));
	fl_rect(X, Y, W, H);
}

void pressed_box(int X, int Y, int W, int H, Fl_Color color) {
	control_box(X, Y, W, H, fl_color_average(color, FL_FOREGROUND_COLOR, 0.92f));
}

void action_face(Fl_Button *button,bool indicator=false) {
	const bool down=button->value() || Fl::pushed()==button;
	Fl_Color fill=down ? button->selection_color() :
		fl_color_average(button->color(),FL_FOREGROUND_COLOR,0.91f);
	if (!button->active_r()) fill=fl_inactive(fill);
	if(workspace_theme()==3){
		fill=down?(button==btnPTT?fl_rgb_color(167,45,66):button->selection_color()):fl_rgb_color(53,61,75);
		if(!button->active_r())fill=fl_inactive(fill);
		glass_key(button->x(),button->y(),button->w(),button->h(),fill);
	}else{
	fl_color(fill); fl_rectf(button->x(),button->y(),button->w(),button->h());
	fl_color(fl_color_average(fill,FL_FOREGROUND_COLOR,0.6f));
	fl_rect(button->x(),button->y(),button->w(),button->h());
	if (!down) fl_rectf(button->x()+1,button->y()+button->h()-3,button->w()-2,2);
	}
	Fl_Color text=down ? fl_contrast(button->labelcolor(),fill) : button->labelcolor();
	fl_color(button->active_r()?text:fl_inactive(text));
	fl_font(button==btnPTT || button==btnTune?FL_HELVETICA_BOLD:FL_HELVETICA,12);
	if(indicator){
		const char *label=button->label()?button->label():"";
		const int text_width=int(fl_width(label)),start=button->x()+(button->w()-text_width-11)/2;
		fl_rectf(start,button->y()+button->h()/2-2,5,5);
		fl_draw(label,start+11,button->y()+2,text_width+1,button->h()-4,FL_ALIGN_LEFT|FL_ALIGN_INSIDE);
	}else fl_draw(button->label(),button->x()+4,button->y()+2,button->w()-8,button->h()-4,FL_ALIGN_CENTER);
}

void gain_indicator(Fl_Button *button,bool toggle) {
	const Fl_Color background=fl_rgb_color(progStatus.bg_red,progStatus.bg_green,progStatus.bg_blue);
	const Fl_Color foreground=fl_rgb_color(progStatus.fg_red,progStatus.fg_green,progStatus.fg_blue);
	const Fl_Color blue=button->selection_color();
	const int X=button->x()+(button->w()-12)/2,Y=button->y()+(button->h()-12)/2;
	fl_color(background);fl_rectf(button->x(),button->y(),button->w(),button->h());
	Fl_Color fill=button->value()?blue:fl_color_average(foreground,background,0.12f);
	fl_color(button->active_r()?fill:fl_inactive(fill));fl_rectf(X,Y,12,12);
	fl_color(Fl::focus()==button?blue:fl_color_average(foreground,background,0.5f));fl_rect(X,Y,12,12);
	fl_color(button->active_r()?foreground:fl_inactive(foreground));
	if(toggle && button->value()){
		fl_line(X+3,Y+6,X+5,Y+8);fl_line(X+5,Y+8,X+9,Y+3);
	}else if(!toggle){fl_line(X+4,Y+4,X+8,Y+8);fl_line(X+4,Y+8,X+8,Y+4);}
}
}

void RigActionButton::draw() {
	const int role=workspace_button_role(this);
	if (!role) {Fl_Button::draw();return;}
	if(role==2){gain_indicator(this,false);return;}
	action_face(this);if(Fl::focus()==this)draw_focus();
}
void RigActionLightButton::draw() {
	const int role=workspace_button_role(this);
	if (!role) {Fl_Light_Button::draw();return;}
	if(role==2){gain_indicator(this,true);return;}
	action_face(this,this!=btnPTT);if(Fl::focus()==this)draw_focus();
}

void modern_control_style() {
	// Keep existing widget geometry, focus handling and callbacks.
	Fl::set_boxtype(FL_UP_BOX, control_box, 2, 2, 4, 4);
	Fl::set_boxtype(FL_DOWN_BOX, pressed_box, 2, 2, 4, 4);
	Fl::set_boxtype(FL_THIN_UP_BOX, control_box, 1, 1, 2, 2);
	Fl::set_boxtype(FL_THIN_DOWN_BOX, pressed_box, 1, 1, 2, 2);
}

RigMeters::RigMeters(int X, int Y, int W, int H) : Fl_Group(X, Y, W, H) {
	tooltip("S / power / ALC / SWR. S9 is half scale, followed by +60 dB.\n"
		"ALC uses a relative scale. SWR shows an estimated ratio (~) where supported,\n"
		"otherwise a relative reading. + marks the calibration limit.\n"
		"Right-click: power scale. Left-click: select SWR / ALC / current.\n"
		"Double-click: full meter scales, voltage and current.");
}

void RigMeters::draw() {
	// Do not draw the overlapping legacy faces. Their values, colors, averaging
	// and peak hold still feed this face and the separate detailed meters window.
	const Fl_Color background = fl_rgb_color(progStatus.bg_red, progStatus.bg_green, progStatus.bg_blue);
	const Fl_Color foreground = fl_rgb_color(progStatus.fg_red, progStatus.fg_green, progStatus.fg_blue);
	const Fl_Color muted = fl_color_average(foreground, background, 0.55f);
	const Fl_Color track = fl_color_average(foreground, background, 0.12f);
	const bool transmitting = btnPTT && btnPTT->value();
	const bool volts = sldrVoltage && sldrVoltage->visible();
	const bool glass=workspace_theme()==3;
	Fl_SigBar *bars[] = {sigbar_SMETER, volts ? sigbar_VOLTS : sigbar_PWR, sigbar_ALC, sigbar_SWR};
	const char *labels[] = {"S", volts ? "V" : "PWR", "ALC", "SWR"};
	const bool supported[] = {selrig->has_smeter, volts ? selrig->has_voltmeter : selrig->has_power_out,
		selrig->has_alc_control, selrig->has_swr_control};
	const bool polling[] = {!!progStatus.poll_smeter, volts ? true : !!progStatus.poll_pout,
		!!progStatus.poll_alc, !!progStatus.poll_swr};

	fl_push_clip(x(), y(), w(), h());
	fl_color(background);
	fl_rectf(x(), y(), w(), h());
	const int row_height = h() / 4;
	const int left = x() + 30;
	const int width = w() - 94;
	for (int row = 0; row < 4; ++row) {
		const int top = y() + row * row_height;
		const bool live = supported[row] && polling[row] && (row == 0 ? !transmitting : (volts && row == 1) || transmitting);
		Fl_SigBar *bar = bars[row];
		fl_font(glass?FL_HELVETICA_BOLD_ITALIC:FL_HELVETICA_BOLD, 10);
		fl_color(live ? foreground : muted);
		fl_draw(labels[row], x() + 3, top, 27, row_height, FL_ALIGN_LEFT);
		const bool ruler=glass && row_height>=21 && width>=100;
		const int bar_y=ruler?top+row_height-7:top+row_height/2-2;
		fl_color(track);
		fl_rectf(left,bar_y,width,5);
		if (live && bar) {
			const double range = bar->maximum() - bar->minimum();
			const double level = range > 0 ? 100 * (bar->value() - bar->minimum()) / range : 0;
			const double peak = range > 0 ? 100 * (bar->peak() - bar->minimum()) / range : 0;
			const int filled=int(width*bounded(level)/100);
			if(glass){
				for(int px=0;px<filled;++px){fl_color(fl_color_average(fl_rgb_color(66,125,255),fl_rgb_color(202,223,255),float(px)/std::max(1,width)));fl_line(left+px,bar_y,left+px,bar_y+4);}
			}else{fl_color(bar->color());fl_rectf(left,bar_y,filled,5);}
			fl_color(glass?fl_rgb_color(249,176,76):bar->PeakColor());
			if (bar->peak() > 0)
				fl_rectf(left + int((width - 1) * bounded(peak) / 100),bar_y-1,1,7);
		}
		fl_color(background);
		for (int tick = 1; tick < (glass?40:10); ++tick)
			fl_line(left+width*tick/(glass?40:10),bar_y,left+width*tick/(glass?40:10),bar_y+4);
		if(ruler){
			fl_font(FL_HELVETICA,8);fl_color(muted);
			if(row==0){
				const char *text[]={"1","5","9","+20","+60"};const double positions[]={1.0/18,5.0/18,.5,2.0/3,1};
				for(int i=0;i<5;++i)fl_draw(text[i],left+int((width-14)*positions[i]),top+9);
			}else if(row==1 && bar){
				const double factor=volts?1:selrig->power_scale();char max[16],middle[16];
				std::snprintf(max,sizeof(max),"%.0f",bar->maximum()*factor);std::snprintf(middle,sizeof(middle),"%.0f",(bar->minimum()+bar->maximum())/2*factor);
				fl_draw("0",left,top+9);fl_draw(middle,left+width/2-6,top+9);fl_draw(max,left+width-int(fl_width(max)),top+9);
			}else if(row==2){fl_draw("0",left,top+9);fl_draw("50",left+width/2-5,top+9);fl_draw("100",left+width-15,top+9);}
		}
		char value[32];
		if (!supported[row]) std::snprintf(value, sizeof(value), "--");
		else if (!polling[row]) std::snprintf(value, sizeof(value), "off");
		else if (!live || !bar) std::snprintf(value, sizeof(value), "idle");
		else if (row == 3 && !swr_reading_valid) std::snprintf(value, sizeof(value), "--");
		else if (row == 1 && !volts)
			std::snprintf(value, sizeof(value), "%.1f W", bar->value() * selrig->power_scale());
		else if (row == 1)
			std::snprintf(value, sizeof(value), "%.1f V", bar->value());
		else if (row == 0) {
			// Match the existing S60 face: S9 at half scale, then +60 dB.
			const double signal = bounded(bar->value());
			if (signal <= 50) std::snprintf(value, sizeof(value), "S%.1f", signal * 9 / 50);
			else std::snprintf(value, sizeof(value), "+%.0fdB", (signal - 50) * 60 / 50);
		} else if (row == 3) {
			const double ratio = swr_ratio_display;
			if (ratio >= 1.0 && swr_ratio_overrange_display) std::snprintf(value, sizeof(value), "~%.0f+:1", ratio);
			else if (ratio >= 1000) std::snprintf(value, sizeof(value), "~%.2g:1", ratio);
			else if (ratio >= 1.0) std::snprintf(value, sizeof(value), "~%.1f:1", ratio);
			else std::snprintf(value, sizeof(value), "%.0f rel", bounded(bar->value()));
		} else
			std::snprintf(value, sizeof(value), "%.0f%%", bounded(bar->value()));
		fl_font(FL_COURIER, 10);
		fl_color(live ? foreground : muted);
		fl_draw(value, left + width + 4, top, 58, row_height, FL_ALIGN_RIGHT);
	}
	fl_pop_clip();
}

int RigMeters::handle(int event) {
	if (event == FL_PUSH) return 1;
	if (event == FL_RELEASE) {
		if (!Fl::event_inside(this)) return 1;
		if (Fl::event_button() == FL_RIGHT_MOUSE) select_power_meter_scales();
		else if (Fl::event_button() == FL_LEFT_MOUSE) {
			if (Fl::event_clicks()) meters_dialog->show();
			else cbALC_IDD_SWR();
		}
		return 1;
	}
	return Fl_Widget::handle(event);
}
