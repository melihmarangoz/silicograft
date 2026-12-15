// SilicoGraft shared core: one source tree for the long-bone and the dental model (core/README.md).
// Modified by Melih Marangoz in 2026 from mechanobio_bone_2 for the CalculiX port, the dental socket model and
// the shared core (changes marked [CCX], [DENTAL], [L2A], [L2B], [LEARN] and [CORE]; see NOTICE).
#pragma once
#include <random>
#include <vector>
#include <string>
#include <iosfwd>

// [CORE] Geometry of the mesh this binary is built for. The lattice and mesh sizes stay compile-time constants
// (static array dimensions, as upstream), so a binary is built per mesh (core/build.sh <mesh_dir>). The mesh
// folder says which model family it is:
//   model_info.h   dental mesh (dental/geometry/socket_geometry.py or socket_from_masks.py): NUMBER_NODES,
//                  NUMBER_ELEMS, LATTICE_X/Y/Z, LATTICE_ORIGIN_*, BLOCK_LENGTH_X, SOCKET_Z_APEX, SECTION_J
//   model_bilgi.h  long-bone mesh (long_bone/geometri/uzun_kemik_geometri.py): NUMBER_NODES, NUMBER_ELEMS; the
//                  lattice is the upstream 361 x 361 x 401 box at the callus mesh's minimum corner
#if __has_include("model_info.h")
#include "model_info.h"
#define SG_MESH_DENTAL 1
constexpr int SG_MESH_MODEL = 1;          // Model::dental
constexpr int SG_DEFAULT_ITERATIONS = 56; // [DENTAL] 8 weeks (Hong et al. 2014); day d = state after iteration d-1
#define SG_DEFAULT_RAW_INTERVAL 1         // [DENTAL] the socket lattice is small (~170 kB): write every day
#elif __has_include("model_bilgi.h")
#include "model_bilgi.h"
#define SG_MESH_LONG_BONE 1
constexpr int SG_MESH_MODEL = 0;          // Model::long_bone
constexpr int SG_DEFAULT_ITERATIONS = 360;
#define SG_DEFAULT_RAW_INTERVAL 10        // [CCX] a 52 MB lattice_N.raw every day would be ~19 GB in 360 days
#ifdef SG_LB_CELL
// [SIG] reduced long-bone model (core/SIGNALS.md, "Reduced long-bone model"): the same 36 x 36 x 40 mm box and FE
// mesh with a coarser lattice, e.g. -DSG_LB_CELL=0.2 (181 x 181 x 201 points, 8x fewer)
constexpr int LATTICE_X = (int)(36.0 / SG_LB_CELL + 0.5) + 1;
constexpr int LATTICE_Y = (int)(36.0 / SG_LB_CELL + 0.5) + 1;
constexpr int LATTICE_Z = (int)(40.0 / SG_LB_CELL + 0.5) + 1;
#else
constexpr int LATTICE_X = 361;
constexpr int LATTICE_Y = 361;
constexpr int LATTICE_Z = 401;
#endif
// [CORE] dental geometry constants, never used when model = long_bone (the dental code paths only compile here)
constexpr float LATTICE_ORIGIN_X = 0.0f, LATTICE_ORIGIN_Y = 0.0f, LATTICE_ORIGIN_Z = 0.0f;
constexpr float BLOCK_LENGTH_X = 0.0f, SOCKET_Z_APEX = 0.0f;
constexpr int SECTION_J = 0;
#else
#error "no mesh header: build with -I<mesh_dir> holding model_info.h (dental) or model_bilgi.h (long bone)"
#endif

#if defined(SG_LB_CELL) && defined(SG_MESH_DENTAL)
#error "SG_LB_CELL (reduced lattice) is for the long-bone mesh only"
#endif

#ifdef NUMBER_ITERATIONS_OVERRIDE
constexpr int NUMBER_ITERATIONS = NUMBER_ITERATIONS_OVERRIDE; // [CCX] array size and default run length
#else
constexpr int NUMBER_ITERATIONS = SG_DEFAULT_ITERATIONS;
#endif
#ifndef RAW_WRITE_INTERVAL
#define RAW_WRITE_INTERVAL SG_DEFAULT_RAW_INTERVAL // [CORE] default of P.raw_interval
#endif
constexpr int IPS_PER_ELEM = 4;          // [CCX] C3D10 -> 4 integration points
constexpr int FIRST_CALLUS_ELEMENT = 1;  // [CCX] first callus / socket element label
constexpr int NODES_PER_ELEM = 10; // number of nodes per element in Abaqus model (for callus part)
#ifdef SG_LB_CELL
constexpr float CELL_DIAMETER = SG_LB_CELL; // [SIG] reduced long-bone model (mm)
constexpr int LB_PLATE_HALF = (int)(6.8 / SG_LB_CELL + 0.5); // plate half width in lattice points
#else
constexpr float CELL_DIAMETER = 0.1; // (in mm)
constexpr int LB_PLATE_HALF = 68;    // [SIG] upstream literal: plate half width 6.8 mm in lattice points
#endif
constexpr int ACTIVITY_MAX = 15; // latency period of 15 days [DENTAL] default of P.activity_days

// Lattice codes: 0 free, 1 MSC, 2 osteoblast (woven bone), 4 chondrocyte, 5 fibroblast, 6-10 temporary (an MSC
// that has just migrated: cell type + 5), and:
constexpr char LATTICE_BONE = 11;  // native bone (long bone: the bone ends; dental: the socket wall)
constexpr char LATTICE_GRANULE = 12; // [DENTAL] beta-TCP granule (upstream: scaffold)
constexpr char LATTICE_IMPLANT = 13; // [DENTAL] implant (titanium): occupied, guiding (osteoconductive), not a cell source
constexpr char LATTICE_PLATE = 13;   // long bone: fixation plate (upstream code 13; never inside a callus element)
constexpr char LATTICE_COVER = 14; // [DENTAL] soft-tissue cover over the socket opening (closed flap)
constexpr char LATTICE_LAMELLAR = 15; // [L2A] lamellar (mature) bone, from woven-bone turnover (P.turnover_mode)
constexpr char LATTICE_MARROW = 16;   // [L2A] bone marrow, from woven-bone turnover; stable unless P.marrow_refill
// [DENTAL] a socket point holds cells or graft; native bone and cover points inside socket elements (possible in
// models built from segmentation masks, SG_INIT_DECIDES) are not socket points
inline bool is_socket_point(char c) { return c != LATTICE_BONE && c != LATTICE_COVER && c != LATTICE_IMPLANT; }

// [DENTAL] day-0 cell source: MSCs in a lining of LINING_VOXELS lattice points along the bony socket wall
// (PDL remnants and wall marrow openings), SEED_FRACTION of those points, chosen with a fixed pattern seed so
// every run starts from the same seeding. The long-bone model seeded 30 % of marrow and periosteum points.
#ifndef SEED_FRACTION
#define SEED_FRACTION 0.30
#endif
#ifndef LINING_VOXELS
#define LINING_VOXELS 2
#endif
#ifndef SEED_PATTERN
#define SEED_PATTERN 2014u
#endif

// [DENTAL] far-field mesio-distal strain applied to the bone block (compression negative in the input deck).
// Default 300 microstrain; see dental/README.md for the choice.
#ifndef FARFIELD_STRAIN
#define FARFIELD_STRAIN 3.0e-4
#endif

// [CORE] the two model families. The model sets the geometry-bound parts (day-0 lattice and cell sources,
// marrow cavity, FE deck and load, output files); every rule is a runtime parameter of struct Params.
enum Model { MODEL_LONG_BONE = 0, MODEL_DENTAL = 1 };
// [CORE] how a count of cells acting at a rate is formed (sg_count): see Rule_utils.cpp
enum Counting { COUNT_STOCHASTIC = 0, COUNT_TRUNCATE = 1, COUNT_UPSTREAM = 2 };

// Runtime parameters (Params.cpp). [CORE] Each one is defined once, in params.def (name, type, default, range,
// group, meaning): the fields below, the params.txt reader, params_full.txt, the range checks and
// core/PARAMETERS.md are all made from it. Defaults: the expressions of params.def for this mesh, then the
// per-model ones of Set_model_defaults (counting, diff_cap), then params.txt ("name value" lines) may override any
// of them. The values used are written to params_used.txt (the older, partial record the regression compares)
// and to params_full.txt (every key, exact values).
#include <limits>
constexpr double SG_ANY = std::numeric_limits<double>::max();        // params.def bound: none
constexpr double SG_POS = std::numeric_limits<double>::denorm_min(); // params.def minimum: > 0
typedef int sg_param_int;
typedef double sg_param_double;
typedef std::string sg_param_string;
struct Params {
#define SG_PARAM(name, type, dflt, lo, hi, group, doc) sg_param_##type name = dflt;
#include "params.def"
#undef SG_PARAM
};
double real_day(int n);        // [L2B] real day after n iterations (time_scale, two-phase with ts_ratio)
bool vasc_ok(int i, int j, int k); // [L2B] has the vascular front reached this point (always true when off)
bool vasc_guides(int i, int j, int k); // [L2B] vascularised point that guides differentiation (false when off)
void Init_vessels(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z]);
void Cell_supply(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
                 int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);
float elem_abs_minE(int elem); // [L2A] |minimum principal strain| of an element in the last FE solution (0 if none)
// [DENTAL] biological clock of each element: day of iteration it = it - g_elem_start[elem] (0 without granules;
// tcp_delay in a grafted socket, 0 again for wall elements with tcp_wall_exempt). Set in Initialize_lattice.
extern int g_elem_start[NUMBER_ELEMS];
// [DENTAL] optional per-point zone ids (zone_map.raw, 0 = none) for zones.csv; loaded by Initialize_lattice
extern std::vector<unsigned char> g_zone_map;
extern std::vector<std::string> g_zone_names;
// [DENTAL] activity factor of a grafted element early on (tcp_diff_mult, graded by its granule share)
double tcp_activity_factor(long granule_points, long element_points, int iter);
extern Params P;
void Set_model_defaults(Params& p, int model); // [CORE] per-model defaults of struct Params (Params.cpp)
bool Load_params(const char* file);
extern unsigned int g_run_seed; // [DENTAL] run seed (main.cpp), for the granule packing
extern int g_iter;              // [DENTAL] current iteration (main.cpp), for day-dependent rules
// [DENTAL] granules: placed on free socket points before the MSC seeding; resorbed day by day
long Place_granules(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z]);
long Resorb_granules(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);

// [CCX] shared, seedable random engine (nrand.cpp)
std::mt19937& rng();
void seed_rng(unsigned int seed);
int nrand(int n);
int sg_count(int n, double rate); // [DENTAL] number of cells out of n that act at a given rate (Rule_utils.cpp, P.counting)
int sg_count_f(int n, float rate); // [CORE] the same for a single-precision rate (upstream apoptosis rates)
bool Neighbour_guides(char v);    // [DENTAL] does a lattice value count as a neighbour for migration/differentiation?

void Read_node_file(float nodes_position[NUMBER_NODES][3]);
void Read_element_file(int nodes_element[NUMBER_ELEMS][NODES_PER_ELEM]);
void Calculate_lattice(int lattice_element[NUMBER_ELEMS][NODES_PER_ELEM], float lattice_node_position[NUMBER_NODES][3], float Global_min[3], float Global_max[3]);
void Extremes_element(int extremes_element_nodes[NUMBER_ELEMS][NODES_PER_ELEM],float extremes_node_positions[NUMBER_NODES][3],int extreme_min[NUMBER_ELEMS][3],
	int extreme_max[NUMBER_ELEMS][3], float Global_min_extreme[3],float Global_max_extreme[3]);
void Lattice_point_in_element (char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_points_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int element_min[NUMBER_ELEMS][3],
	int element_max[NUMBER_ELEMS][3],float Global_min[3], float Global_max[3],float node_pos[NUMBER_NODES][3],int elem_nodes[NUMBER_ELEMS][NODES_PER_ELEM]);
float Plane_intersection(float face[3][3],float x,float y,float z);
// [CORE] model-specific: the day-0 lattice before the mesh mapping (long bone: plate and bone ends; dental: bone)
void Setup_lattice(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z]);
// [CORE] model-specific: cells and tissues of day 0 after the mesh mapping (long bone: marrow and periosteum MSCs;
// dental: lattice_init.raw, implant, granules, wall-lining MSCs)
bool Initialize_lattice(char initial_lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short initial_age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z]);
bool Read_stimulus(char Stimulus_read[NUMBER_ELEMS],int elements_read[NUMBER_ELEMS][NODES_PER_ELEM]);
void Write_mechanics(int iter); // [DENTAL] per-element HP and minimum principal strain of the last FE solution

void Cell_differentiation(char cells_dif[LATTICE_X][LATTICE_Y][LATTICE_Z],short age_dif[LATTICE_X][LATTICE_Y][LATTICE_Z],char stimulus_dif[NUMBER_ELEMS],
	int element_local_min[NUMBER_ELEMS][3],int element_local_max[NUMBER_ELEMS][3],int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);
void Cell_proliferation(char cells_prol[LATTICE_X][LATTICE_Y][LATTICE_Z], short age_prol[LATTICE_X][LATTICE_Y][LATTICE_Z],int element_local_min [NUMBER_ELEMS][3],
	int element_local_max[NUMBER_ELEMS][3],int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], char stimulus_prol[NUMBER_ELEMS], int iter);
void Cell_mitosis(char cells_mitosis[LATTICE_X][LATTICE_Y][LATTICE_Z], int i1, int j1, int k1, int cellnumber,short age_mitosis[LATTICE_X][LATTICE_Y][LATTICE_Z]);
void Cell_migration(char cells_migration[LATTICE_X][LATTICE_Y][LATTICE_Z], short age_migration[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lattice_points_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);
int Jump_migration(char cell_jump[LATTICE_X][LATTICE_Y][LATTICE_Z],int i_jump, int j_jump, int k_jump,short age_jump[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int cell_number, int lattice_points_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);
bool Neighbour_presence(char cell_neighbour[LATTICE_X][LATTICE_Y][LATTICE_Z], int i_source, int j_source, int k_source, int i_dest, int j_dest, int k_dest);

void Write_raw_lattice_file(char const raw_cell[LATTICE_X][LATTICE_Y][LATTICE_Z], int td);

bool Update_model(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z],float Young_modulus_prop[NUMBER_ELEMS][NUMBER_ITERATIONS], float Poison_ratio_prop[NUMBER_ELEMS][NUMBER_ITERATIONS],
	int t_prop,int element_local_min[NUMBER_ELEMS][3], int element_local_max[NUMBER_ELEMS][3],int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z]);
bool Write_ccx_input(const float* Young_mod_elem, const float* Poison_rat_elem); // [CCX] [CORE] deck per model
void Cell_age(short age[LATTICE_X][LATTICE_Y][LATTICE_Z]);

void Write_statistics(char const lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z],
	char const stimulus[NUMBER_ELEMS], int iter); // [CCX] daily cell counts [CORE] per model: istatistik.csv (long bone),
	                                              // statistics.csv + zones.csv (dental)
extern float E_soft_phase[NUMBER_ELEMS]; // [DENTAL] modulus of the non-bone part of each element (Update_model.cpp)

struct Point {
	int x, y, z;
};

// [CORE] model-specific parts (Model_long_bone.cpp, Model_dental.cpp; dispatch in Model.cpp)
const char* Stimulus_file();       // CalculiX .dat read by Read_stimulus
void Write_mapping(int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], const float Global_min[3]); // day-0 map files
bool Write_load_step(std::ostream& deck); // load step(s) of the CalculiX deck
const char* Deck_template();       // mesh part of the deck, copied first
const char* Deck_name();           // CalculiX job name (deck = <name>.inp)
const char* Deck_elset_prefix();   // element-set prefix of the callus / socket materials
bool LB_marrow_msc(int i, int j, int k);    // long bone: MSC of the marrow cavity counted for migration
bool LB_marrow_mobile(int i, int j, int k); // long bone: marrow MSC that migrates, and where a cell may stay
void LB_setup_lattice(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z]);
void LB_initialize_lattice(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z]);
void LB_calculate_lattice(int lattice_element[NUMBER_ELEMS][NODES_PER_ELEM], float node_position[NUMBER_NODES][3], float Global_min[3], float Global_max[3]);
void LB_write_mapping(int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], const float Global_min[3]);
void LB_write_load_step(std::ostream& deck);
void LB_write_statistics(char const lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z],
	char const stimulus[NUMBER_ELEMS], int iter);
void DN_setup_lattice(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z]);
bool DN_initialize_lattice(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z]);
void DN_calculate_lattice(int lattice_element[NUMBER_ELEMS][NODES_PER_ELEM], float node_position[NUMBER_NODES][3], float Global_min[3], float Global_max[3]);
void DN_write_mapping(int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], const float Global_min[3]);
bool DN_write_load_step(std::ostream& deck);
void DN_write_statistics(char const lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z],
	char const stimulus[NUMBER_ELEMS], int iter);

// [CORE] extension points for a later signal-field module (Extensions.cpp). Both are inert now: they draw no
// random numbers and change no lattice point, so every output stays bit-identical.
// Per-site state slot: P.site_channels floats per lattice point, channel-major index
// (c * LATTICE_X*LATTICE_Y*LATTICE_Z + flat lattice index); empty when P.site_channels is 0.
extern std::vector<float> g_site_state;
inline size_t site_index(int c, int i, int j, int k)
{ return (size_t)c * LATTICE_X * LATTICE_Y * LATTICE_Z + ((size_t)i * LATTICE_Y + j) * LATTICE_Z + k; }
// Called once after the day-0 lattice is complete (cells seeded, granules placed), before the initial FE solution.
void Extensions_init(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z]);
// Called every iteration after the mechanical stimulus is known (Read_stimulus) and before the cell rules
// (differentiation, proliferation, migration).
void Daily_hook(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], const char stimulus[NUMBER_ELEMS], int iter);
// [CORE] Called every iteration after the day's statistics are written (inert unless a module is on).
void Daily_end_hook(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);

// [SIG] signal-field layer, stage A (Signals.cpp, core/SIGNALS.md); everything inert unless P.sig_o2
bool Sig_on();
bool Sig_grid_on(); // [STAGE B] the coarse signal grid is needed (stage A, B or C switched on)
double Sig_o2(int i, int j, int k);   // O2 (mmHg) at a lattice point, trilinear from the coarse grid (o2_pv when off)
double Sig_vegf(int i, int j, int k); // VEGF (units of the normoxic MSC level), 0 when off
bool Sig_vascular(int i, int j, int k); // vascularised point (ang_mode); false when off
double Sig_osteo_factor(double p);    // osteogenic factor of the O2 gate (1 at o2_pv)
void Write_ct_dump(char const lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short const age[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter); // [CT]
void Sig_init(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z]);
void Sig_daily(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);
void Sig_end_of_day(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);
void Sig_bone_differentiation(char cells[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int elem, int imin, int imax, int jmin, int jmax, int kmin, int kmax,
	int age_mature, double rate, int& to_bone, int& to_cart);
int Sig_osteoblast_proliferation(char cells[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int elem, int imin, int imax, int jmin, int jmax, int kmin, int kmax, double rate);
// [STAGE B] osteoclast lineage, RANKL and OPG fields, resorption of bone and granules (Osteoclasts.cpp,
// core/SIGNALS.md); everything inert unless P.sig_rankl, P.sig_opg or P.oc_mode. Called from Sig_init, Sig_daily
// (after stage A, before the cell rules) and Sig_end_of_day.
void Sigb_init(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z]);
void Sigb_daily(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);
void Sigb_end_of_day(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);
bool Sigb_tcp_route(); // osteoclasts + dissolution replace the first-order tcp_k (oc_mode and oc_tcp)
// [STAGE C] debris, monocytes, M1/M2 macrophages, TNF-alpha, IL-1beta, IL-6, giant cells (Macrophages.cpp,
// core/SIGNALS.md); everything inert unless P.mac_mode. Called from Sig_init, Sig_daily (before stages A and B) and
// Sig_end_of_day. The cell rules read the per-element factors (1 unless mc_activity / mc_msc).
void Sigc_init(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z]);
void Sigc_daily(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);
void Sigc_end_of_day(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);
double Sigc_activity(int elem);   // activity factor A of an element (mc_activity); 1 when off
double Sigc_tnf_factor(int elem); // TNF factor of an element's osteogenic MSC differentiation (mc_msc); 1 when off
// [STAGE D] one slow repair factor in place of the activity window (RepairFactor.cpp, core/SIGNALS.md); everything
// inert unless P.gf_mode. Called from Extensions.cpp: init after Sig_init, daily after Sig_daily (stage C's cells of
// the day are known), end of day after Sig_end_of_day. The cell rules read the factor only with P.gf_activity.
void Sigd_init(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z]);
void Sigd_daily(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter);
void Sigd_end_of_day(int iter);
double Sigd_activity(int elem);   // response A of the repair factor for an element (gf_activity); 1 when off

