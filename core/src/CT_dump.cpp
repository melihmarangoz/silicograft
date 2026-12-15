// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [CT] Lattice dumps for a comparison with CT images. With P.ct_days empty (the default)
// nothing happens: no file, no random number, no change
// to any other output.
//
// ct_<day>.bin, written at the end of the first iteration whose real day reaches a requested day:
//   char[4]  "SGCT"
//   int32    LATTICE_X, LATTICE_Y, LATTICE_Z
//   float32  real day of the state, lattice spacing (mm), time_scale (real days per iteration)
//   uint8    lattice code per point   [LATTICE_X][LATTICE_Y][LATTICE_Z] (x outer, z inner, as lattice_N.raw)
//   int16    age per point (iterations since the cell or bone at the point appeared; 0 = none), same layout
// The age of a woven-bone point (code 2) counts from its differentiation or division, so it is the age of the bone
// there; the CT model turns it into a degree of mineralization.
#include "header.h"
#include <cmath>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

namespace {
vector<int> g_ct_days;    // requested real days, not yet written
bool g_ct_parsed = false;
}

void Write_ct_dump(char const lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short const age[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	if (P.ct_days.empty()) return;
	if (!g_ct_parsed) {
		g_ct_parsed = true;
		string s = P.ct_days;
		for (char& c : s) if (c == ',' || c == ';') c = ' ';
		istringstream in(s);
		int d;
		while (in >> d) g_ct_days.push_back(d);
	}
	const double day = real_day(iter + 1);
	for (size_t q = 0; q < g_ct_days.size();) {
		if (day + 1e-6 < g_ct_days[q]) { q++; continue; }
		const int want = g_ct_days[q];
		g_ct_days.erase(g_ct_days.begin() + q);
		ofstream f("ct_" + to_string(want) + ".bin", ios::binary);
		const int32_t dims[3] = {LATTICE_X, LATTICE_Y, LATTICE_Z};
		const float info[3] = {(float)day, (float)CELL_DIAMETER, (float)P.time_scale};
		f.write("SGCT", 4);
		f.write(reinterpret_cast<const char*>(dims), sizeof dims);
		f.write(reinterpret_cast<const char*>(info), sizeof info);
		f.write(reinterpret_cast<const char*>(&lattice[0][0][0]), (size_t)LATTICE_X * LATTICE_Y * LATTICE_Z);
		f.write(reinterpret_cast<const char*>(&age[0][0][0]), sizeof(short) * (size_t)LATTICE_X * LATTICE_Y * LATTICE_Z);
	}
}
