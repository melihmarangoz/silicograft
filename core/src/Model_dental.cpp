// Dental model: extraction socket in a block of alveolar bone (dental/README.md).
// Copyright 2026 Melih Marangoz. Part of SilicoGraft; the functions below come from dental/src (changes marked
// [DENTAL], [L2A], [L2B]), moved here unchanged in logic by the shared core ([CORE]); GNU AGPL-3.0 except where
// they modify upstream mechanobio_bone_2 code (Apache-2.0; see LICENSE, NOTICE):
//   DN_setup_lattice       main.cpp: every point starts as native bone
//   DN_calculate_lattice   Calculate_lattice.cpp: the lattice box of model_info.h
//   DN_initialize_lattice  Initialize_lattice.cpp: lattice_init.raw, implant, granules, wall-lining MSCs, zones
//   DN_write_mapping       main.cpp: lattice_element.bin and the log line
//   DN_write_load_step     Update_model.cpp: far-field strain, or the steps of bc_file / bc_file2
//   DN_write_statistics    Write_statistics.cpp: statistics.csv, zones.csv, section_daily.bin, stimulus_<it>.bin
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <vector>
#include <array>
#include <random>
#include <string>
#include <filesystem>
#include "header.h"

using namespace std;

void DN_setup_lattice(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age_cells[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	for (int i=0;i<LATTICE_X;i++) for (int j=0;j<LATTICE_Y;j++) for (int k=0;k<LATTICE_Z;k++) { lattice[i][j][k]=LATTICE_BONE; age_cells[i][j][k]=666; }
}

// [DENTAL] Upstream put the lattice origin at the minimum corner of the callus mesh. The socket lattice also
// needs the bony wall and the cover around the socket, so the origin and size are fixed by the geometry
// script (model_info.h: LATTICE_ORIGIN_*, LATTICE_X/Y/Z). Here we only check that every socket node lies
// inside the lattice box.
void DN_calculate_lattice(int lattice_element[NUMBER_ELEMS][NODES_PER_ELEM], float lattice_node_position[NUMBER_NODES][3], float Global_min[3], float Global_max[3])
{
    Global_min[0] = LATTICE_ORIGIN_X;
    Global_min[1] = LATTICE_ORIGIN_Y;
    Global_min[2] = LATTICE_ORIGIN_Z;
    Global_max[0] = LATTICE_ORIGIN_X + (LATTICE_X - 1) * CELL_DIAMETER;
    Global_max[1] = LATTICE_ORIGIN_Y + (LATTICE_Y - 1) * CELL_DIAMETER;
    Global_max[2] = LATTICE_ORIGIN_Z + (LATTICE_Z - 1) * CELL_DIAMETER;

    int outside = 0;
    for (int element = 0; element < NUMBER_ELEMS; element++)
        for (int j = 0; j < NODES_PER_ELEM; j++) {
            const int node = lattice_element[element][j];
            for (int d = 0; d < 3; d++) {
                const float x = lattice_node_position[node-1][d];
                if (x < Global_min[d] - 1e-4f || x > Global_max[d] + 1e-4f) { outside++; break; }
            }
        }
    if (outside > 0)
        cerr << "WARNING: " << outside << " socket element nodes lie outside the lattice box." << endl;
}

// [DENTAL] Upstream seeded MSCs in the marrow cavity and along the periosteum of the long bone. The socket
// model reads its initial lattice from lattice_init.raw, written by dental/geometry/socket_geometry.py:
//   0  socket point (blood clot / granulation tissue, free for cells)
//   11 native alveolar bone
//   14 soft-tissue cover above the crest (closed flap)
// The analytic socket of the geometry script and the socket elements differ slightly at the wall (the
// elements have planar faces). The FE mesh decides: points inside a socket element are socket points
// (free); points outside are bone, or cover above the crest. MSCs are then seeded in the wall lining:
// P.seed_fraction of the socket points within P.lining_voxels of a native bone point (fixed pattern seed);
// with P.cover_source also along the soft-tissue cover (periosteum of the coronally advanced flap).
bool DN_initialize_lattice(char initial_lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short initial_age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
    const size_t n = (size_t)LATTICE_X * LATTICE_Y * LATTICE_Z;
    vector<unsigned char> init(n);
    ifstream f("lattice_init.raw", ios::binary);
    if (!f || !f.read(reinterpret_cast<char*>(init.data()), n) || f.peek() != EOF) {
        cerr << "ERROR: lattice_init.raw missing or not " << n << " bytes (model_info.h and the mesh must match)." << endl;
        return false;
    }
    long socket = 0, seeded = 0, socket_was_bone = 0, free_outside = 0;
    size_t idx = 0;
    for (int i = 0; i < LATTICE_X; i++)
        for (int j = 0; j < LATTICE_Y; j++)
            for (int k = 0; k < LATTICE_Z; k++, idx++) {
                const unsigned char c = init[idx];
                initial_age[i][j][k] = 666; // as upstream main.cpp: non-cell points carry age 666
                if (lattice_point_element[i][j][k] != 0) {
#ifdef SG_INIT_DECIDES
                    // [DENTAL] model from segmentation masks: elements are coarser than the socket outline, so
                    // lattice_init.raw decides inside them too (0 socket, 11 native bone, 14 cover / soft tissue)
                    if (c == (unsigned char)LATTICE_BONE || c == (unsigned char)LATTICE_COVER) { initial_lattice[i][j][k] = c; continue; }
#endif
                    socket++;
                    initial_lattice[i][j][k] = 0;
                    if (c != 0) socket_was_bone++;
                } else {
                    const float z = LATTICE_ORIGIN_Z + k * CELL_DIAMETER; // crest at z = 0
#ifdef SG_INIT_DECIDES
                    const bool over_opening = false; // [DENTAL] no crest plane in models from masks
#else
                    const bool over_opening = z > -0.1f;
#endif
                    if (c == (unsigned char)LATTICE_COVER || over_opening) initial_lattice[i][j][k] = LATTICE_COVER; // never bone over the opening
                    else {
                        initial_lattice[i][j][k] = LATTICE_BONE;
                        if (c == 0) free_outside++;
                    }
                }
            }
    // [DENTAL] optional implant_mask.raw: implant points (titanium) are set before granules and seeding; they are
    // occupied, guide like other surfaces, are not a cell source and are not socket points in any statistics
    {
        ifstream im("implant_mask.raw", ios::binary);
        if (im) {
            vector<unsigned char> imask((size_t)LATTICE_X * LATTICE_Y * LATTICE_Z, 0);
            if (!im.read(reinterpret_cast<char*>(imask.data()), imask.size())) { cerr << "ERROR: implant_mask.raw has the wrong size." << endl; return false; }
            long n_impl = 0; size_t q = 0;
            for (int i = 0; i < LATTICE_X; i++)
                for (int j = 0; j < LATTICE_Y; j++)
                    for (int k = 0; k < LATTICE_Z; k++, q++)
                        if (imask[q]) { initial_lattice[i][j][k] = LATTICE_IMPLANT; n_impl++; }
            cout << "  Implant points: " << n_impl << endl;
        }
    }
    // [DENTAL] beta-TCP granules (if any) take socket points before the seeding
    Place_granules(initial_lattice, lattice_point_element);
    // seeding of the wall lining
    std::mt19937 pattern(SEED_PATTERN);
    std::uniform_real_distribution<double> U(0.0, 1.0);
    const int L = P.lining_voxels;
    vector<char> wall_elem(NUMBER_ELEMS, 0);
    long lining = 0;
    for (int i = 0; i < LATTICE_X; i++)
        for (int j = 0; j < LATTICE_Y; j++)
            for (int k = 0; k < LATTICE_Z; k++) {
                if (lattice_point_element[i][j][k] == 0 || initial_lattice[i][j][k] != 0) continue; // socket point not taken by a granule
                bool near_bone = false;
                for (int di = -L; di <= L && !near_bone; di++)
                    for (int dj = -L; dj <= L && !near_bone; dj++)
                        for (int dk = -L; dk <= L && !near_bone; dk++) {
                            if (di*di + dj*dj + dk*dk > L*L) continue;
                            const int a = i+di, b = j+dj, c = k+dk;
                            if (a < 0 || b < 0 || c < 0 || a >= LATTICE_X || b >= LATTICE_Y || c >= LATTICE_Z) continue;
                            if (initial_lattice[a][b][c] == LATTICE_BONE || (P.cover_source && initial_lattice[a][b][c] == LATTICE_COVER)) near_bone = true;
                        }
                if (!near_bone) continue;
                lining++;
                wall_elem[lattice_point_element[i][j][k] - 1] = 1; // [DENTAL] element at the bony wall
                if (U(pattern) < P.seed_fraction) { initial_lattice[i][j][k] = 1; initial_age[i][j][k] = 1; seeded++; } // MSC, age 1 as upstream
            }
    // [DENTAL] optional zone map (models from masks): per-point zone ids for zones.csv, names in zone_names.txt
    {
        ifstream zf("zone_map.raw", ios::binary);
        if (zf) {
            g_zone_map.assign(n, 0);
            if (!zf.read(reinterpret_cast<char*>(g_zone_map.data()), n)) { cerr << "ERROR: zone_map.raw is not " << n << " bytes." << endl; return false; }
            ifstream nf("zone_names.txt"); string nm;
            while (getline(nf, nm)) if (!nm.empty()) g_zone_names.push_back(nm);
            cout << "  Zone map: " << g_zone_names.size() << " zones" << endl;
        }
    }
    // [DENTAL] biological start of each element (main.cpp): a grafted socket's cells wait tcp_delay days, except in the
    // elements at the bony wall with tcp_wall_exempt
    long n_wall = 0, n_delayed = 0;
    for (int e = 0; e < NUMBER_ELEMS; e++) {
        n_wall += wall_elem[e];
        g_elem_start[e] = (P.granule_fraction > 0 && !(P.tcp_wall_exempt && wall_elem[e])) ? P.tcp_delay : 0;
        if (g_elem_start[e] > 0) n_delayed++;
    }
    cout << "  Wall elements: " << n_wall << " of " << NUMBER_ELEMS << "; delayed elements: " << n_delayed << endl;
    cout << "  Socket lattice points: " << socket << " (" << socket * 1e-3 << " mm3), wall lining " << lining
         << ", seeded MSCs: " << seeded << endl;
    cout << "  Reconciled with the mesh: " << socket_was_bone << " points inside socket elements were bone/cover in lattice_init.raw, "
         << free_outside << " socket points of lattice_init.raw lie outside the elements and became bone." << endl;
    return true;
}

// [DENTAL] element number of every lattice point (int32, [LATTICE_X][LATTICE_Y][LATTICE_Z], 0 = not socket)
void DN_write_mapping(int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], const float Global_minimum[3])
{
	std::ofstream ef("lattice_element.bin", std::ios::binary);
	ef.write(reinterpret_cast<const char*>(&lattice_point_element[0][0][0]), sizeof(int)*(size_t)LATTICE_X*LATTICE_Y*LATTICE_Z);
	cout << "  Lattice " << LATTICE_X << " x " << LATTICE_Y << " x " << LATTICE_Z << ", origin (" << Global_minimum[0] << ", "
	     << Global_minimum[1] << ", " << Global_minimum[2] << "), far-field strain " << P.farfield_strain << endl;
}

// [DENTAL] the load step: the distal face of the bone block is displaced towards the mesial face (fixed in x),
// which imposes a nominal mesio-distal compressive strain P.farfield_strain on the block; or the steps of bc_file
bool DN_write_load_step(std::ostream& myfile)
{
	namespace fs = std::filesystem;
	// [DENTAL] bc_file2 from real day bc_switch_day on (day at the end of the current iteration)
	const std::string& bcf = (!P.bc_file2.empty() && real_day(g_iter + 1) > P.bc_switch_day) ? P.bc_file2 : P.bc_file;
	if (!bcf.empty()) {
		// [DENTAL] load steps from a file (each step must request *EL PRINT, ELSET=SOCKET / S, E)
		if (!fs::exists(bcf)) { cerr << "ERROR: bc file " << bcf << " missing." << endl; return false; }
		myfile << "**\n** STEPS from " << bcf << "\n*INCLUDE, INPUT=" << bcf << "\n";
	}
	else {
		const double ux = -P.farfield_strain * BLOCK_LENGTH_X; // [DENTAL] runtime parameter
		myfile << "**\n** STEP: far-field mesio-distal strain " << P.farfield_strain << " (distal face ux = " << ux << " mm)\n";
		myfile << "*STEP\n*STATIC\n1., 1., 1e-05, 1.\n";
		myfile << "*BOUNDARY\nDISTAL, 1, 1, " << ux << "\n";
		myfile << "*EL PRINT, ELSET=SOCKET\nS, E\n";
		myfile << "*END STEP\n";
	}
	return true;
}

// [CCX] Daily summary: cell/tissue counts at the socket lattice points and the element stimulus counts.
// Not in the upstream code; it only reads and does not change the model.
// [DENTAL] English column names; day = iteration + 1 (state after that many daily iterations); zones.csv.
void DN_write_statistics(char const lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z],
	char const stimulus[NUMBER_ELEMS], int iter)
{
	long n[16] = {0};
	long socket = 0;
	for (int i = 0; i < LATTICE_X; i++)
		for (int j = 0; j < LATTICE_Y; j++)
			for (int k = 0; k < LATTICE_Z; k++) {
				const int c = lattice[i][j][k];
				if (lattice_point_element[i][j][k] != 0 && is_socket_point((char)c)) { // [DENTAL]
					socket++;
					if (c >= 0 && c < 16) n[c]++;
				}
			}
	long st[6] = {0};
	for (int e = 0; e < NUMBER_ELEMS; e++) if (stimulus[e] >= 0 && stimulus[e] < 6) st[(int)stimulus[e]]++;
	const bool header = !std::filesystem::exists("statistics.csv");
	ofstream f("statistics.csv", ios::app);
	if (header)
		f << "iteration,day,socket_points,empty,MSC,bone,cartilage,fibrous,"
		     "stim_resorption,stim_bone,stim_cartilage,stim_fibrous,granule\n";
	const double day = real_day(iter + 1); // [DENTAL] real days (prints as an integer when it is one) [L2B] two-phase
	f << iter << "," << day << "," << socket << "," << n[0] << "," << n[1] << "," << n[2] << "," << n[4] << "," << n[5] << ","
	  << st[1] << "," << st[2] << "," << st[4] << "," << st[5] << "," << n[12] << "\n"; // [DENTAL] + granule
	if (P.raw_daily) {
		ofstream g("stimulus_" + to_string(iter) + ".bin", ios::binary);
		g.write(stimulus, NUMBER_ELEMS);
	}

	// [DENTAL] section_daily.bin: the central mesio-distal section (lattice plane y = 0) every day, appended as
	// LATTICE_X x LATTICE_Z bytes (x outer, z inner), for the live panel and section maps (4 kB per day).
	{
		ofstream sd("section_daily.bin", ios::binary | ios::app);
		for (int i = 0; i < LATTICE_X; i++) sd.write(&lattice[i][SECTION_J][0], LATTICE_Z);
	}

	// [DENTAL] zones.csv: Hong 2014's outcome every day. Socket points per third of the socket height
	// (crest z = 0 to SOCKET_Z_APEX) and in total, on the central section (lattice plane y = 0) and in the volume.
	const float h = -SOCKET_Z_APEX / 3.0f;
	// [DENTAL] zones: thirds of the idealized socket, or the ids of zone_map.raw (models from masks)
	const bool zmap = !g_zone_map.empty();
	const int NZ = zmap ? (int)g_zone_names.size() + 1 : 4; // last zone = total
	vector<array<array<long, 10>, 2>> cntv(NZ); // [L2A] + lamellar, marrow [L2B] + primary marrow
	for (auto& a2 : cntv) for (auto& a1 : a2) a1.fill(0);
	for (int i = 0; i < LATTICE_X; i++)
		for (int j = 0; j < LATTICE_Y; j++)
			for (int k = 0; k < LATTICE_Z; k++) {
				if (lattice_point_element[i][j][k] == 0 || !is_socket_point(lattice[i][j][k])) continue;
				int zone;
				if (zmap) {
					const int id = g_zone_map[((size_t)i * LATTICE_Y + j) * LATTICE_Z + k];
					if (id < 1 || id >= NZ) continue;
					zone = id - 1;
				} else {
					const float z = LATTICE_ORIGIN_Z + k * CELL_DIAMETER;
					zone = z < SOCKET_Z_APEX + h ? 0 : (z < SOCKET_Z_APEX + 2 * h ? 1 : 2);
				}
				const int c = lattice[i][j][k];
				bool prim = false; // [L2B] primary marrow: free or MSC point between woven/lamellar trabeculae
				if (P.primary_output && (c == 0 || c == 1)) {
					int nb = 0;
					const int di[6] = {1, -1, 0, 0, 0, 0}, dj[6] = {0, 0, 1, -1, 0, 0}, dk[6] = {0, 0, 0, 0, 1, -1};
					for (int q = 0; q < 6; q++) {
						const int a = i + di[q], b = j + dj[q], e = k + dk[q];
						if (a < 0 || b < 0 || e < 0 || a >= LATTICE_X || b >= LATTICE_Y || e >= LATTICE_Z) continue;
						if (lattice[a][b][e] == 2 || lattice[a][b][e] == LATTICE_LAMELLAR) nb++;
					}
					prim = nb >= 3;
				}
				const int col = c == 0 ? 1 : c == 1 ? 2 : c == 2 ? 3 : c == 4 ? 4 : c == 5 ? 5 : c == LATTICE_GRANULE ? 6
				                : c == LATTICE_LAMELLAR ? 7 : c == LATTICE_MARROW ? 8 : -1; // [L2A]
				for (int r = 0; r < 2; r++) {
					if (r == 0 && j != SECTION_J) continue;
					for (int zz : {zone, NZ - 1}) {
						cntv[zz][r][0]++;
						if (col > 0) cntv[zz][r][col]++;
						if (prim) cntv[zz][r][9]++;
					}
				}
			}
	const bool zh = !std::filesystem::exists("zones.csv");
	ofstream z("zones.csv", ios::app);
	if (zh) z << "day,region,zone,points,empty,MSC,bone,cartilage,fibrous,granule" << (P.turnover_mode ? ",lamellar,marrow" : "") << (P.primary_output ? ",primary" : "") << "\n"; // [L2A] bone = woven
	const char* region[2] = {"section", "volume"};
	vector<string> zname = {"apical", "middle", "coronal", "total"};
	if (zmap) { zname = g_zone_names; zname.push_back("total"); }
	for (int r = 0; r < 2; r++)
		for (int zz = 0; zz < NZ; zz++) {
			z << day << "," << region[r] << "," << zname[zz];
			for (int q = 0; q < (P.turnover_mode ? 9 : 7); q++) z << "," << cntv[zz][r][q]; // [L2A]
			if (P.primary_output) z << "," << cntv[zz][r][9]; // [L2B]
			z << "\n";
		}
}
