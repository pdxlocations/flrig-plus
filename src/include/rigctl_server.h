// Managed Hamlib server. GPL-3.0-or-later.
#ifndef FLRIG_RIGCTL_SERVER_H
#define FLRIG_RIGCTL_SERVER_H
void rigctl_server_controls(int x,int y,int w);
void rigctl_server_start(int xmlport);
void rigctl_server_stop();
void rigctl_server_radio_changed();
#endif
