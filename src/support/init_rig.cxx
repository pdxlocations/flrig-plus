// ----------------------------------------------------------------------------
// Copyright (C) 2014-2011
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

#include "support.h"

void TRACED(init_xcvr)

	// Startup always adopts the radio's snapshot. Saved frequencies are UI
	// history, never tuning commands; explicit user tuning still uses serviceA/B.
	vfoA = xcvr_vfoA;
	vfoB = xcvr_vfoB;
	progStatus.freq_A = vfoA.freq;
	progStatus.freq_B = vfoB.freq;
	progStatus.imode_A = vfoA.imode;
	progStatus.imode_B = vfoB.imode;
	progStatus.iBW_A = vfoA.iBW;
	progStatus.iBW_B = vfoB.iBW;
	FreqDispA->value(vfoA.freq);
	FreqDispB->value(vfoB.freq);
	vfo = selrig->inuse == onB ? &vfoB : &vfoA;
	setModeControl(NULL);
	updateBandwidthControl();
	highlight_vfo(NULL);
}

void TRACED(init_generic_rig)

	if (progStatus.CIV > 0)
		selrig->adjustCIV(progStatus.CIV);

	if (selrig->has_getvfoAorB) {
		const int active = selrig->get_vfoAorB();
		if (active == onA || active == onB) selrig->inuse = active;
	}
	rig_startup_data();
	init_xcvr();

	progStatus.compON = xcvr_vfoA.compON;
	progStatus.compression = xcvr_vfoA.compression;
	if (selrig->has_compression)
		update_compression(NULL);

//	vfo = &vfoA;

	rigmodes_.clear();
	opMODE->clear();
	if (selrig->has_mode_control) {
		for (size_t i = 0; i < selrig->modes_.size(); i++) {
			rigmodes_.push_back(selrig->modes_.at(i));
			opMODE->add(selrig->modes_.at(i).c_str());
		}
		opMODE->activate();
		opMODE->index(vfo->imode);
	} else {
		opMODE->add(" ");
		opMODE->index(0);
		opMODE->deactivate();
	}

	if (xcvr_name == rig_K3.name_ ||
		xcvr_name == rig_KX3.name_ ||
		xcvr_name == rig_K4.name_) {
		opBW->hide();
		opBW_A->show();
		opBW_B->show();
		if (progStatus.iBW_A < 1) progStatus.iBW_A = selrig->def_bandwidth(vfoA.imode);
		if (progStatus.iBW_B < 1) progStatus.iBW_B = selrig->def_bandwidth(vfoB.imode);
		if ( (selrig->name_ == rig_K3.name_ && progStatus.iBW_A < 41) ||
			 (selrig->name_ == rig_KX3.name_ && progStatus.iBW_A < 46) ||
			 (selrig->name_ == rig_K4.name_ && progStatus.iBW_A < 46) )
			progStatus.iBW_A = atol(selrig->bandwidths_[progStatus.iBW_A - 1].c_str());
		if ( (selrig->name_ == rig_K3.name_ && progStatus.iBW_B < 41) ||
			 (selrig->name_ == rig_KX3.name_ && progStatus.iBW_B < 46) ||
			 (selrig->name_ == rig_K4.name_ && progStatus.iBW_B < 46) )
			progStatus.iBW_B = atol(selrig->bandwidths_[progStatus.iBW_B - 1].c_str());
		opBW_A->value(selrig->bwA = vfoA.iBW = progStatus.iBW_A);
		opBW_B->value(selrig->bwB = vfoB.iBW = progStatus.iBW_B);
		opBW_A->redraw();
		opBW_B->redraw();
	}
	else if (selrig->has_bandwidth_control) {
		opBW->clear();
		opBW->show();
		try {
			for (size_t i = 0; i < selrig->bandwidths_.size(); i++) {
				opBW->add(selrig->bandwidths_.at(i).c_str());
			}
		} catch (const std::exception& e) {
			LOG_ERROR("%s", e.what());
		}
		opBW->activate();
		if (progStatus.iBW_A == -1) progStatus.iBW_A = selrig->def_bandwidth(vfoA.imode);
		if (progStatus.iBW_B == -1) progStatus.iBW_B = selrig->def_bandwidth(vfoB.imode);
		opBW->index(vfo->iBW);
	} else {
		opBW->add(" ");
		opBW->index(0);
		opBW->deactivate();
	}
}
