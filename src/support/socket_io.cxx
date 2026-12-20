// socket_io.cxx
//
// Author: Dave Freese, W1HKJ
//         Stelios Bounanos, M0GLD
//
// ----------------------------------------------------------------------------
// Copyright (C) 2014
//              David Freese, W1HKJ
//
// This file is part of flrig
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

#include "config.h"
#include "compat.h" // Must precede all FL includes

#include <stdlib.h>
#include <unistd.h>
#include <chrono>
#include <memory>
#include <mutex>
#include <iostream>
#include <fstream>
#include <cstring>
#include <ctime>
#include <math.h>
#include <sys/stat.h>
#include <stdio.h>
#include <errno.h>
#include <pthread.h>

#include <FL/Fl.H>
#include <FL/Enumerations.H>
#include <FL/Fl_Window.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Sys_Menu_Bar.H>
#include <FL/x.H>
#include <FL/Fl_Help_Dialog.H>
#include <FL/Fl_Menu_Item.H>
#include <FL/Fl_File_Icon.H>
#include <FL/x.H>
#include <FL/Fl_Pixmap.H>
#include <FL/Fl_Image.H>

#include "status.h"
#include "debug.h"
#include "util.h"
#include "gettext.h"
#include "rigpanel.h"

#include "socket_io.h"
#include "socket.h"
#include "support.h"

#ifdef WIN32
#  include <winsock2.h>
#else
#  include <arpa/inet.h>
#endif

namespace {
using Clock = std::chrono::steady_clock;
std::mutex connection_mutex;
std::unique_ptr<Socket> connection;
Clock::time_point retry_at;
int drops = 0;

void display_status(void *data)
{
	const Fl_Color color = *static_cast<Fl_Color *>(data);
	if (color == FL_GREEN) tcpip_box->show();
	box_tcpip_connect->color(color);
	box_tcpip_connect->redraw();
	box_xcvr_connect->color(color);
	box_xcvr_connect->redraw();
	tcpip_menu_box->color(color);
	tcpip_menu_box->redraw();
}

void status_changed(Fl_Color color)
{
	static Fl_Color connected = FL_GREEN, idle = FL_LIGHT1, failed = FL_YELLOW;
	static Fl_Color last = FL_LIGHT1;
	if (last == color) return;
	last = color;
	Fl::awake(display_status, color == FL_GREEN ? &connected : color == FL_YELLOW ? &failed : &idle);
}

void open_connection()
{
	if (connection) return;
	Address address(progStatus.tcpip_addr.c_str(), progStatus.tcpip_port.c_str());
	std::unique_ptr<Socket> socket(new Socket(address));
	socket->connect();
	socket->set_nonblocking(true);
	socket->set_timeout(0.001);
	connection = std::move(socket);
	drops = 0;
	retry_at = Clock::time_point();
	status_changed(FL_GREEN);
}

void record_error(const SocketException &e)
{
	LOG_ERROR("Remote CAT error %d, %s", e.error(), e.what());
	status_changed(FL_YELLOW);
	if (!connection || ++drops >= progStatus.tcpip_drops_allowed) {
		connection.reset();
		retry_at = Clock::now() + std::chrono::seconds(progStatus.tcpip_reconnect_after);
	}
}
}

void connect_to_remote()
{
	std::lock_guard<std::mutex> lock(connection_mutex);
	try {
		open_connection();
	} catch (const SocketException &e) {
		record_error(e);
		throw;
	}
}

void disconnect_from_remote()
{
	std::lock_guard<std::mutex> lock(connection_mutex);
	connection.reset();
	retry_at = Clock::time_point();
	status_changed(FL_LIGHT1);
}

void send_to_remote(std::string command)
{
	std::lock_guard<std::mutex> lock(connection_mutex);
	if (Clock::now() < retry_at) return;
	try {
		open_connection();
		size_t offset = 0;
		while (offset < command.size()) {
			size_t sent = connection->send(command.data() + offset, command.size() - offset);
			if (!sent) throw SocketException("Incomplete remote CAT write");
			offset += sent;
		}
		LOG_DEBUG("send to remote: %s", command.c_str());
	} catch (const SocketException &e) {
		record_error(e);
	}
}

// Read on demand from the socket. The kernel buffers replies between calls.
// A zero-length request drains available data for legacy CAT drivers.
int read_from_remote(std::string &str, int expected, const std::string &terminator)
{
	std::lock_guard<std::mutex> lock(connection_mutex);
	str.clear();
	if (!connection) return 0;
	try {
		if (expected <= 0 && terminator.empty()) {
			connection->recv(str);
		} else {
			const auto deadline = Clock::now() + std::chrono::milliseconds(
				progStatus.tcpip_ping_delay + progStatus.serial_timeout);
			char chunk[4096];
			do {
				const double left = std::chrono::duration<double>(deadline - Clock::now()).count();
				if (left <= 0) break;
				connection->set_timeout(left);
				const size_t count = connection->recv(chunk, sizeof(chunk));
				if (!count) break;
				str.append(chunk, count);
				if (!terminator.empty() && str.find(terminator) != std::string::npos) break;
			} while (expected <= 0 || str.size() < static_cast<size_t>(expected));
			connection->set_timeout(0.001);
		}
		if (!str.empty()) {
			drops = 0;
			status_changed(FL_GREEN);
			LOG_DEBUG("read from remote: %s", str.c_str());
		}
	} catch (const SocketException &e) {
		connection->set_timeout(0.001);
		record_error(e);
	}
	return static_cast<int>(str.size());
}
