// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [CORE] Extension points for a later signal-field module (core/README.md, "Extension points").
// [SIG] Stage A of the signal module (Signals.cpp) is called from here; with its switches off (default) every call
// returns at once, draws no random numbers and changes no lattice point or age, so every output of both models
// stays bit-identical. A signal module would
//   - set P.site_channels to its number of fields (e.g. one per signal) and keep them in g_site_state;
//   - initialise the fields in Extensions_init (the day-0 lattice is complete there);
//   - in Daily_hook, update the fields from the lattice of the previous day (diffusion, sources, decay) and from
//     the element stimulus of this day, before the cell rules read them.
#include "header.h"

std::vector<float> g_site_state;

void Extensions_init(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	if (P.site_channels > 0) g_site_state.assign((size_t)P.site_channels * LATTICE_X * LATTICE_Y * LATTICE_Z, 0.0f);
	Sig_init(lattice, lattice_point_element); // [SIG] stage A (no-op unless P.sig_o2)
	Sigd_init(lattice, lattice_point_element); // [STAGE D] repair factor (no-op unless P.gf_mode)
}

void Daily_hook(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], const char /*stimulus*/[NUMBER_ELEMS], int iter)
{
	Sig_daily(lattice, age, lattice_point_element, iter); // [SIG] stage A (no-op unless P.sig_o2)
	Sigd_daily(lattice, lattice_point_element, iter); // [STAGE D] after stage C's cells of the day (no-op unless P.gf_mode)
}

void Daily_end_hook(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	Sig_end_of_day(lattice, lattice_point_element, iter); // [SIG] signals.csv, signals_depth.csv
	Sigd_end_of_day(iter); // [STAGE D] repair.csv and the step to the next day's pool (no-op unless P.gf_mode)
}
