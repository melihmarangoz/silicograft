// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [CORE] Dispatch of the model-specific steps on P.model (Model_long_bone.cpp, Model_dental.cpp).
#include "header.h"

static bool lb() { return P.model == MODEL_LONG_BONE; }

void Setup_lattice(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	if (lb()) LB_setup_lattice(lattice, age); else DN_setup_lattice(lattice, age);
}

void Calculate_lattice(int lattice_element[NUMBER_ELEMS][NODES_PER_ELEM], float node_position[NUMBER_NODES][3], float Global_min[3], float Global_max[3])
{
	if (lb()) LB_calculate_lattice(lattice_element, node_position, Global_min, Global_max);
	else DN_calculate_lattice(lattice_element, node_position, Global_min, Global_max);
}

bool Initialize_lattice(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	if (lb()) { LB_initialize_lattice(lattice, age); return true; }
	return DN_initialize_lattice(lattice, age, lattice_point_element);
}

void Write_mapping(int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], const float Global_min[3])
{
	if (lb()) LB_write_mapping(lattice_point_element, Global_min); else DN_write_mapping(lattice_point_element, Global_min);
}

void Write_statistics(char const lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z],
	char const stimulus[NUMBER_ELEMS], int iter)
{
	if (lb()) LB_write_statistics(lattice, lattice_point_element, stimulus, iter);
	else DN_write_statistics(lattice, lattice_point_element, stimulus, iter);
}

bool Write_load_step(std::ostream& deck)
{
	if (lb()) { LB_write_load_step(deck); return true; }
	return DN_write_load_step(deck);
}

const char* Stimulus_file() { return lb() ? "without_scaffold.dat" : "socket.dat"; }
const char* Deck_template() { return lb() ? "model_sablon.inp" : "model_template.inp"; }
const char* Deck_name() { return lb() ? "without_scaffold" : "socket"; }
const char* Deck_elset_prefix() { return lb() ? "KALLUS_" : "SOCKET_"; }
