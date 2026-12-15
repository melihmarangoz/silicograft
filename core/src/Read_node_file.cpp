// Modified by Melih Marangoz in 2026 for the CalculiX port (changes marked [CCX]; see NOTICE).
// [CCX] the corrected version of Read_node_file.cpp.
// Upstream problems: (1) it went on silently when the file did not open, (2) the while(!eof) pattern could read
// the last line twice, (3) a node label outside 1..NUMBER_NODES overflowed the array (undefined behaviour).
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cstdlib>
#include "header.h"

using namespace std;

void Read_node_file(float nodes_position[NUMBER_NODES][3])
{
	for (int i = 0; i < NUMBER_NODES; i++)
		for (int j = 0; j < 3; j++)
			nodes_position[i][j] = 999999;

	ifstream infile("node_file.txt");
	if (!infile) {
		cerr << "ERROR: cannot open node_file.txt." << endl;
		exit(1);
	}
	string line;
	int read = 0, lineno = 0;
	while (getline(infile, line)) {
		lineno++;
		if (line.find_first_not_of(" \t\r\n") == string::npos) continue; // empty line
		for (char& c : line) if (c == ',') c = ' ';
		istringstream ss(line);
		int node; float x, y, z;
		if (!(ss >> node >> x >> y >> z)) {
			cerr << "ERROR: cannot read node_file.txt line " << lineno << ": " << line << endl;
			exit(1);
		}
		if (node < 1 || node > NUMBER_NODES) {
			cerr << "ERROR: node label " << node << " outside [1," << NUMBER_NODES << "] (NUMBER_NODES of the mesh header?)" << endl;
			exit(1);
		}
		nodes_position[node - 1][0] = x;
		nodes_position[node - 1][1] = y;
		nodes_position[node - 1][2] = z;
		read++;
	}
	if (read != NUMBER_NODES)
		cerr << "WARNING: " << read << " nodes read, NUMBER_NODES = " << NUMBER_NODES << endl;
}
