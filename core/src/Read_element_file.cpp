// Modified by Melih Marangoz in 2026 for the CalculiX port (changes marked [CCX]; see NOTICE).
// [CCX] the corrected version of Read_element_file.cpp.
// Upstream problems: no file or format check; a node reference could lie outside 1..NUMBER_NODES.
// NOTE: an early export_mesh.py used 'e.connectivity' and wrote 0-BASED node indices (0..858), while the C++
// expects 1-based labels (node-1). If 0 is seen here, every reference is shifted by +1 with a warning.
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cstdlib>
#include "header.h"

using namespace std;

void Read_element_file(int nodes_element[NUMBER_ELEMS][NODES_PER_ELEM])
{
	ifstream infile("element_file.txt");
	if (!infile) {
		cerr << "ERROR: cannot open element_file.txt." << endl;
		exit(1);
	}
	string line;
	int e = 0, lineno = 0, minref = 1 << 30, maxref = -1;
	while (getline(infile, line) && e < NUMBER_ELEMS) {
		lineno++;
		if (line.find_first_not_of(" \t\r\n") == string::npos) continue;
		for (char& c : line) if (c == ',') c = ' ';
		istringstream ss(line);
		int label;
		if (!(ss >> label)) { cerr << "ERROR: element_file.txt line " << lineno << endl; exit(1); }
		for (int j = 0; j < NODES_PER_ELEM; j++) {
			if (!(ss >> nodes_element[e][j])) {
				cerr << "ERROR: element_file.txt line " << lineno << ": " << NODES_PER_ELEM
				     << " nodes expected (NODES_PER_ELEM?)" << endl;
				exit(1);
			}
			minref = min(minref, nodes_element[e][j]);
			maxref = max(maxref, nodes_element[e][j]);
		}
		e++;
	}
	if (e != NUMBER_ELEMS) {
		cerr << "ERROR: " << e << " elements read, NUMBER_ELEMS = " << NUMBER_ELEMS << endl;
		exit(1);
	}
	if (minref == 0 && maxref == NUMBER_NODES - 1) {
		cerr << "WARNING: element_file.txt holds 0-based node indices (export_mesh.py 'connectivity' bug). "
		     << "Every reference is shifted by +1." << endl;
		for (int i = 0; i < NUMBER_ELEMS; i++)
			for (int j = 0; j < NODES_PER_ELEM; j++) nodes_element[i][j] += 1;
	} else if (minref < 1 || maxref > NUMBER_NODES) {
		cerr << "ERROR: node reference range [" << minref << "," << maxref << "] is invalid." << endl;
		exit(1);
	}
}
