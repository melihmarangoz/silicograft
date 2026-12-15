// Long-bone model (mechanobio_bone_2 main branch: sheep tibia, 30 mm segmental defect under a fixation plate).
// Modified by Melih Marangoz in 2026 for the CalculiX port and the shared core (changes marked [CCX] and [CORE];
// see NOTICE). [CORE] The geometry-bound parts of long_bone/src, moved here unchanged in logic:
//   LB_setup_lattice       main.cpp: plate (13) and the bone ends (11) of the day-0 lattice
//   LB_calculate_lattice   Calculate_lattice.cpp: the lattice origin at the minimum corner of the callus mesh
//   LB_initialize_lattice  Initialize_lattice.cpp: MSCs in the marrow cavity and along the periosteum
//   LB_marrow_msc/_mobile  Cell_migration.cpp and Jump_migration.cpp: the marrow cavity outside the callus elements
//   LB_write_mapping       main.cpp: kesit_eleman.bin (element maps of three central sections) and the log line
//   LB_write_load_step     Update_model.cpp: 823 N axial load and 9777 N.mm moment (upstream Abaqus step)
//   LB_write_statistics    Write_statistics.cpp: istatistik.csv and stimulus_<it>.bin every day
// Lattice, element and output names keep their Turkish file names (istatistik.csv, kesit_eleman.bin,
// model_sablon.inp) because the long-bone tools read them, and the comment lines written into the CalculiX deck
// keep their text so that the deck stays byte-identical to the one of long_bone/src.
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <cmath>
#include <algorithm>
#include <filesystem>
#include "header.h"

using namespace std;

void LB_setup_lattice(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age_cells[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	int i, j, k;
	int a, b, c, d, h;
	h = int(5/CELL_DIAMETER)+1; // bone extremity is 5 mm high
	a = int(3.75/CELL_DIAMETER)+1; // x axis bone marrow
	b = int(4.4/CELL_DIAMETER)+1; // y axis bone marrow
	c = int(7.5/CELL_DIAMETER)+1; // x axis bone
	d = int(8.5/CELL_DIAMETER)+1; // y axis bone

	cout<<"Initialize lattice as scaffold, bone or empty"<<endl;
	for (i=0;i<LATTICE_X;i++) {
		for (j=0;j<LATTICE_Y;j++) {
			for (k=0;k<LATTICE_Z;k++) {
				age_cells[i][j][k]=666;
				lattice[i][j][k]=0; // first empty everywhere, then given regions will be filled appropriately

				// fixation plate
				if (i-(LATTICE_X-1)/2<LB_PLATE_HALF && -i+(LATTICE_X-1)/2<LB_PLATE_HALF && j>(LATTICE_Y-1)/2+d && j<(LATTICE_Y-1)/2+d+5.6/CELL_DIAMETER) { // plate is 5.6 mm thick
					lattice[i][j][k]=LATTICE_PLATE; // relevant positions will be freed for tissue later on
				}

				if((k<=h || k>=LATTICE_Z-h)) {
					// Intact bone in upper and lower cylinders
					if (pow(i-(LATTICE_X-1)/2,2)/pow(c,2)+pow(j-(LATTICE_Y-1)/2,2)/pow(d,2)<=1 &&
						pow(i-(LATTICE_X-1)/2,2)/pow(a,2)+pow(j-(LATTICE_Y-1)/2,2)/pow(b,2)>1) {
						lattice[i][j][k]=LATTICE_BONE;
					}
				}
			}
		}
	}
}

void LB_calculate_lattice(int lattice_element[NUMBER_ELEMS][NODES_PER_ELEM], float lattice_node_position[NUMBER_NODES][3], float Global_min[3], float Global_max[3])
{
	float xmin,xmax;
	float ymin,ymax;
	float zmin,zmax;
	int node,element;
	int j;

	node=lattice_element[0][0];
	xmin=lattice_node_position[node-1][0];
	xmax=lattice_node_position[node-1][0];
	ymin=lattice_node_position[node-1][1];
	ymax=lattice_node_position[node-1][1];
	zmin=lattice_node_position[node-1][2];
	zmax=lattice_node_position[node-1][2];

	for (element=0;element<NUMBER_ELEMS;element++)
	{
		for (j=0;j<NODES_PER_ELEM;j++)
		{
			node=lattice_element[element][j];
			if (lattice_node_position[node-1][0]<xmin && lattice_node_position[node-1][0]!=999999)
				xmin=lattice_node_position[node-1][0];
			if (lattice_node_position[node-1][0]>xmax && lattice_node_position[node-1][0]!=999999)
				xmax=lattice_node_position[node-1][0];
			if (lattice_node_position[node-1][1]<ymin && lattice_node_position[node-1][0]!=999999)
				ymin=lattice_node_position[node-1][1];
			if (lattice_node_position[node-1][1]>ymax && lattice_node_position[node-1][0]!=999999)
				ymax=lattice_node_position[node-1][1];
			if (lattice_node_position[node-1][2]<zmin && lattice_node_position[node-1][0]!=999999)
				zmin=lattice_node_position[node-1][2];
			if (lattice_node_position[node-1][2]>zmax && lattice_node_position[node-1][0]!=999999)
				zmax=lattice_node_position[node-1][2];
		}
	}

	Global_min[0]=xmin;
	Global_min[1]=ymin;
	Global_min[2]=zmin;
	Global_max[0]=xmax;
	Global_max[1]=ymax;
	Global_max[2]=zmax;
}

void LB_initialize_lattice(char initial_lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short initial_age[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	int i,j,k;
	int a, b, h; // replace with small and big axes of the ellipses

	//*********************************************************************
	//          Seeding of MSCs: marrow cavity
	//********************************************************************
	a = int(3.75/CELL_DIAMETER)+1;
	b = int(4.4/CELL_DIAMETER)+1;
	h = int(5/CELL_DIAMETER)+1; // 5 mm height

	for (i=0;i<LATTICE_X;i++) {
		for (j=0;j<LATTICE_Y;j++) {
			for (k=0;k<h/3;k+=3) { // 30% positions
				if (initial_lattice[i][j][h-k]==0 && pow(i-(LATTICE_X-1)/2,2)/pow(a,2)+pow(j-(LATTICE_Y-1)/2,2)/pow(b,2)<=1) { // in marrow cavity and free position
					initial_lattice[i][j][h-k]=1; // seed one MSC with age 1
					initial_age[i][j][h-k]=1;
				}
				if (initial_lattice[i][j][LATTICE_Z-h+k]==0 && pow(i-(LATTICE_X-1)/2,2)/pow(a,2)+pow(j-(LATTICE_Y-1)/2,2)/pow(b,2)<=1) { // in marrow cavity and free position
					initial_lattice[i][j][LATTICE_Z-h+k]=1; // seed one MSC with age 1
					initial_age[i][j][LATTICE_Z-h+k]=1;
				}
			}
		}
	}

	//**********************
	//    Periosteum
	//**********************
	a = int(7.5/CELL_DIAMETER);
	b = int(8.5/CELL_DIAMETER);
	h = int(5/CELL_DIAMETER)+1;

	for (i=0;i<LATTICE_X;i++) {
		for (j=0;j<LATTICE_Y;j++) {
			for (k=0;k<h;k=k+3) { // 30% positions in h below defect
				if (initial_lattice[i][j][h-k]==0 && pow(i-(LATTICE_X-1)/2,2)/pow(a,2)+pow(j-(LATTICE_Y-1)/2,2)/pow(b,2)>=1 &&
					pow(i-(LATTICE_X-1)/2,2)/pow(a,2)+pow(j-(LATTICE_Y-1)/2,2)/pow(b,2)<=1.05) {
					initial_lattice[i][j][h-k]=1; // put an MSC with age 1
					initial_age[i][j][h-k]=1;
				}
			}
			for (k=LATTICE_Z-h;k<LATTICE_Z;k=k+3) { // 30% positions in h above defect
				if (initial_lattice[i][j][k]==0 && pow(i-(LATTICE_X-1)/2,2)/pow(a,2)+pow(j-(LATTICE_Y-1)/2,2)/pow(b,2)>=1 &&
					pow(i-(LATTICE_X-1)/2,2)/pow(a,2)+pow(j-(LATTICE_Y-1)/2,2)/pow(b,2)<=1.05) {
					initial_lattice[i][j][k]=1;
					initial_age[i][j][k]=1;
				}
			}
		}
	}
}

// Marrow cavity of the bone ends (upstream ellipse, 3.75 x 4.4 mm half axes, in the 5 mm bone ends).
// LB_marrow_msc: the MSCs counted and shuffled for migration (whole bone-end height).
bool LB_marrow_msc(int i, int j, int k)
{
	int a,b,h;
	h = int(5/CELL_DIAMETER)+1;
	a = int(3.75/CELL_DIAMETER)+1; // long axis bone marrow
	b = int(4.4/CELL_DIAMETER)+1; // small axis bone marrow
	return (k<h || k>=LATTICE_Z-h) && (pow(i-(LATTICE_X-1)/2,2)/pow(a,2)+pow(j-(LATTICE_Y-1)/2,2)/pow(b,2)<=1);
}

// LB_marrow_mobile: the marrow MSCs that migrate (the third of the bone-end height next to the defect), and the
// marrow points where a migrating cell is kept although it lies outside every callus element.
bool LB_marrow_mobile(int i, int j, int k)
{
	int a,b,h;
	h = int(5/CELL_DIAMETER)+1;
	a = int(3.75/CELL_DIAMETER)+1; // long axis bone marrow
	b = int(4.4/CELL_DIAMETER)+1; // small axis bone marrow
	return ((k<h && h-k<=h/3) || (k>=LATTICE_Z-h && k-LATTICE_Z+h<h/3)) &&
		(pow(i-(LATTICE_X-1)/2,2)/pow(a,2)+pow(j-(LATTICE_Y-1)/2,2)/pow(b,2)<=1);
}

// [CCX] check of the lattice-mesh overlap (the bone axis must be at the lattice centre) and the element map of
// three central sections for the viewers (int32): x centre (y,z), y centre (x,z), z centre (x,y)
void LB_write_mapping(int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], const float Global_minimum[3])
{
	int i, j, k;
	long n = 0; int imin=LATTICE_X, imax=-1, jmin=LATTICE_Y, jmax=-1, kmin=LATTICE_Z, kmax=-1;
	for (i=0;i<LATTICE_X;i++) for (j=0;j<LATTICE_Y;j++) for (k=0;k<LATTICE_Z;k++)
		if (lattice_point_element[i][j][k]!=0) { n++;
			imin=min(imin,i); imax=max(imax,i); jmin=min(jmin,j); jmax=max(jmax,j); kmin=min(kmin,k); kmax=max(kmax,k); }
	cout << "  Callus lattice points: " << n << " (" << n*1e-3 << " mm3)  i[" << imin << "," << imax << "] j[" << jmin << "," << jmax
	     << "] k[" << kmin << "," << kmax << "]  Global_min = (" << Global_minimum[0] << ", " << Global_minimum[1] << ", " << Global_minimum[2] << ")" << endl;
	std::ofstream kf("kesit_eleman.bin", std::ios::binary);
	const int ci=(LATTICE_X-1)/2, cj=(LATTICE_Y-1)/2, ck=(LATTICE_Z-1)/2;
	for (j=0;j<LATTICE_Y;j++) kf.write((const char*)&lattice_point_element[ci][j][0], sizeof(int)*LATTICE_Z);
	for (i=0;i<LATTICE_X;i++) kf.write((const char*)&lattice_point_element[i][cj][0], sizeof(int)*LATTICE_Z);
	for (i=0;i<LATTICE_X;i++) for (j=0;j<LATTICE_Y;j++) kf.write((const char*)&lattice_point_element[i][j][ck], sizeof(int));
}

// [CCX] the load step of upstream main Update_model.cpp, in CalculiX form (model_sablon.inp holds the rest)
void LB_write_load_step(std::ostream& myfile)
{
	myfile << "**\n** STEP: Step-1 (orijinal main Update_model.cpp ile ayni yukler)\n";
	myfile << "*STEP\n*STATIC\n1., 1., 1e-05, 1.\n";
	myfile << "** Load-1: m_Set-2, 3, -823. (N)\n*CLOAD\nREF, 3, -823.\n";
	myfile << "** Load-2: m_Set-2, 5, 9777. (N.mm) -> rotasyon dugumunun 2. DOF'u\n*CLOAD\nROT, 2, 9777.\n";
	myfile << "*EL PRINT, ELSET=KALLUS\nS, E\n";
	myfile << "*NODE PRINT, NSET=REF\nU\n";
	myfile << "*END STEP\n";
}

// [CCX] daily summary: cell / tissue counts at the callus lattice points and the element stimulus counts
// (istatistik.csv, Turkish column names as the long-bone tools expect), and the element stimulus every day.
// Only reads; does not change the model.
void LB_write_statistics(char const lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z],
	char const stimulus[NUMBER_ELEMS], int iter)
{
	long n[14] = {0};
	long callus = 0, msc_marrow = 0;
	for (int i = 0; i < LATTICE_X; i++)
		for (int j = 0; j < LATTICE_Y; j++)
			for (int k = 0; k < LATTICE_Z; k++) {
				const int c = lattice[i][j][k];
				if (lattice_point_element[i][j][k] != 0) {
					callus++;
					if (c >= 0 && c < 14) n[c]++;
				} else if (c == 1) msc_marrow++;
			}
	long st[6] = {0};
	for (int e = 0; e < NUMBER_ELEMS; e++) if (stimulus[e] >= 0 && stimulus[e] < 6) st[(int)stimulus[e]]++;
	const bool header = !std::filesystem::exists("istatistik.csv");
	ofstream f("istatistik.csv", ios::app);
	if (header)
		f << "gun,kallus_nokta,bos,MSC,kemik,kikirdak,fibroz,MSC_kallus_disi,"
		     "uyaran_rezorpsiyon,uyaran_kemik,uyaran_kikirdak,uyaran_fibroz\n";
	f << iter << "," << callus << "," << n[0] << "," << n[1] << "," << n[2] << "," << n[4] << "," << n[5] << ","
	  << msc_marrow << "," << st[1] << "," << st[2] << "," << st[4] << "," << st[5] << "\n";
	// element stimulus (for the viewers, ~NUMBER_ELEMS bytes)
	ofstream g("stimulus_" + to_string(iter) + ".bin", ios::binary);
	g.write(stimulus, NUMBER_ELEMS);
}
