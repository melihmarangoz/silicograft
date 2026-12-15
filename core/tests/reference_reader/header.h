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

// Runtime parameters (Params.cpp): defaults per model (Set_model_defaults), then params.txt ("name value"
// lines) may override any of them. The values used are written to params_used.txt.
struct Params {
	// [CORE] model and rule variants shared by both models (core/README.md, "Parameters"). Their defaults depend on
	// the model (Set_model_defaults): each reproduces the model's earlier code bit for bit.
	int model = SG_MESH_MODEL;     // 0 long_bone, 1 dental (params.txt: "model long_bone" or "model dental"); must
	                               // match the mesh the binary is built for
	int counting = COUNT_STOCHASTIC; // 0 stochastic rounding (dental); 1 int(n x rate) (dental -DSG_UPSTREAM_COUNTING);
	                               // 2 upstream mechanobio_bone_2 (long bone): int(n x rate), apoptosis in float
	int diff_cap = 1;              // 1: cap the differentiation target at the MSCs still eligible after that day's
	                               // apoptosis (dental; avoids a hang); 0: upstream (long bone)
	int raw_interval = RAW_WRITE_INTERVAL; // with raw_daily 1: lattice_N.raw every raw_interval iterations + the last
	int claes_sign = 0;            // 1: cartilage under hydrostatic compression (HP > 0.15), Claes & Heigele 1999;
	                               // 0: upstream sign (HP < -0.15); -DCLAES_HEIGELE_BASMA_POZITIF sets 1
	int site_channels = 0;         // [CORE] extension point: floats per lattice point in g_site_state (0: none)
	double farfield_strain = FARFIELD_STRAIN; // far-field mesio-distal strain on the bone block
	std::string bc_file2;          // second load-step file, used from real day bc_switch_day on (e.g. an implant loaded at 3 months)
	double bc_switch_day = 1e9;
	double implant_E = 110000.0;   // implant (implant_mask.raw) modulus and Poisson ratio, MPa (titanium)
	double implant_nu = 0.34;
	std::string bc_file;           // CalculiX include with the load step(s), replacing the far-field step (e.g. displacements
	                               // of the block's cut faces from a larger model, pressures); several steps: per element
	                               // the step farthest outside the bone window sets the stimulus (daily peak envelope)
	int force_stimulus = 0;        // >0: every element gets this stimulus (2 = bone): biology-only setting
	int skip_fe_when_forced = 1;   // with force_stimulus, skip the FE solves after the initial one
	int fe_every = 3;              // [SIG] FE solve every this many iterations after day 5 (upstream 3); 6 halves
	                               // the CalculiX cost of a learning run (core/SIGNALS.md, "Cheap learning runs")
	int stimulus_mode = 0;         // 0 element-average HP (upstream); 1 soft-tissue phase HP (iso-strain)
	int lower_window = 1;          // 1: upstream resorption window (|HP| < 0.0016 MPa and |e_min| < 0.0004)
	int activity_days = ACTIVITY_MAX; // iterations with high cell activity (upstream 15)
	double late_factor = 0.2;      // rates after activity_days = early rates x late_factor (upstream 1/5)
	double seed_fraction = SEED_FRACTION;
	int lining_voxels = LINING_VOXELS;
	int cover_source = 0;          // 1: the soft-tissue cover over the opening is seeded and guides like the walls
	int matrix_day = -1;           // >=0: from this iteration MSCs migrate into free socket points without a
	                               // guiding neighbour (the clot has become provisional matrix); -1 = never (upstream)
	double remodel_rate = 0.0;     // daily fraction of osteoblasts removed (woven-bone resorption -> marrow space)
	int remodel_day = 14;          // iteration from which remodelling acts
	int remodel_day2 = 60;         // from this (biological) day the rate is remodel_rate2 (plateau, dog sockets)
	double remodel_rate2 = 0.005;
	int raw_daily = 1;             // 1: lattice every day; 0: only the initial lattice and days 14, 28, 56
	// beta-TCP granules (Granules.cpp); granule_fraction 0 = empty socket
	double granule_fraction = 0.0; // target share of socket points occupied by granules at day 0 (envelope)
	double granule_dmin = 0.5, granule_dmax = 1.0; // granule diameters (mm), uniform
	double granule_overlap = 0.1;  // allowed interpenetration (fraction of the radius sum) in the random packing
	int granule_pattern = -1;      // RNG seed of the packing; -1: run seed + 1000 (a new packing per replicate)
	double tcp_k = 0.031;          // first-order resorption rate of granule volume (/day); radius ~ exp(-k t / 3)
	int tcp_lag = 0;               // iteration from which granules resorb
	double tcp_E = 3500.0, tcp_nu = 0.3; // granule modulus (MPa) in the rule of mixtures (35 % porous beta-TCP)
	int tcp_guides = 1;            // 1: granules guide migration and differentiation (upstream scaffold code 12)
	int tcp_guide_day = 0;         // iteration from which they guide
	double tcp_late_mult = 1.0;    // with granules, late_factor x this (upstream "TCP stimulation" = 2.5: /2 instead of /5)
	double tcp_diff_mult = 1.0;    // with granules, differentiation rate x this while iter < tcp_inhibit_days, graded
	int tcp_inhibit_days = 0;      //   by the element's current granule share (tcp_inhibit_graded 1; 0 = uniform)
	int tcp_inhibit_graded = 1;
	int tcp_inhibit_prolif = 1;    //   1: the factor also scales proliferation (an activity factor)
	int tcp_delay = 0;             // with granules, the healing biology runs this many days late (Hong 2014: grafts
	                               // "delay rather than arrest" bone formation); see main.cpp
	int tcp_delay_all = 1;         // 1: proliferation, migration and differentiation all wait; 0: only differentiation
	int tcp_delay_activity = 1;    // 1: the high-activity period also starts late; 0: it ends on the real clock
	int tcp_wall_exempt = 0;       // 1: elements at the bony wall (holding wall-lining points) are not delayed
	// [DENTAL] time and run length
	double time_scale = 1.0;       // real days per iteration (3.5 = human formation phase, biology 3.5x slower than beagle);
	                               // tcp_k, tcp_lag, tcp_k_switch are in real days; output day columns are real days
	double tcp_k2 = -1.0;          // biphasic resorption: k = tcp_k until tcp_k_switch (real days), then tcp_k2 (-1: off)
	double tcp_k_switch = 0.0;
	int iterations = NUMBER_ITERATIONS; // daily iterations to run (at most NUMBER_ITERATIONS, the array size)
	double native_E = 13700.0, native_nu = 0.3; // native bone points inside socket elements (models from masks)
	// [LEARN] cell-kinetics multipliers for sensitivity analysis and calibration; defaults 1, 7, 6
	// reproduce the upstream rates bit for bit. Each rate is capped at 1 per day.
	double rate_msc_prolif = 1.0; // x MSC proliferation (0.6 /day, late period x late_factor)
	double rate_ob_prolif = 1.0;  // x osteoblast proliferation (0.3 /day)
	double rate_msc_diff = 1.0;   // x MSC differentiation (0.3 /day)
	int msc_jumps = 7;            // MSC migration jumps per day (7 lattice points = 30 um/h)
	int msc_maturation = 6;       // minimum MSC age (days) before it can differentiate
	// [L2A] tissue states after the peak ; all off by default (turnover_mode 0)
	int turnover_mode = 0;         // 1: woven bone (code 2) turns over into lamellar bone (15) or marrow (16)
	double woven_turnover = 0.04;  // daily fraction of woven-bone points turned over (from turnover_day)
	int turnover_day = 25;         // biological day from which woven bone turns over
	double lamellar_frac = 0.3;    // share of turned-over woven points that become lamellar bone (rest marrow)
	double marrow_refill = 0.0;    // daily fraction of marrow points that become free again (0: marrow is stable)
	double bone_setpoint = 1.0;    // bone (woven + lamellar) share of an element above which bone is resorbed to
	                               // marrow at setpoint_rate (1: off); the biology-only form of a mechanostat
	double setpoint_rate = 0.05;   // daily resorption of the excess bone towards the set point
	int mechanostat = 0;           // 1 (with FE): the set point applies only where |e_min| < mech_lazy_low (disuse);
	double mech_lazy_low = 4e-4;   //   above it the bone is maintained (Frost's lazy zone, lower bound)
	// [L2B] cell supply and vessels; all off by default (L2b)
	int vessel_mode = 0;           // 1: a vascular front grows from the bony walls and base; MSCs differentiate only
	double vessel_speed = 0.2;     //   where it has arrived: wall distance <= vessel_speed (mm/day) x (iteration - vessel_lag)
	double vessel_lag = 2.0;       //   days before the front starts
	double vessel_msc = 0.0;       // with vessel_mode: daily chance that a free vascularised socket point gets an MSC
	double wall_supply = 0.0;      // daily chance that a free point of the wall lining gets an MSC (continuous supply)
	double wall_supply_decay = 0.0; //   decay of that chance (/day)
	double ts_ratio = 1.0;         // two-phase time scale: real days per iteration x ts_ratio after activity_days (1 = off)
	int vessel_guides = 0;         // with vessel_mode: a vascularised point counts as a guiding surface for differentiation
	                               //   (osteogenesis on the vessels: bone can start in the centre, not only on surfaces)
	int primary_output = 0;        // 1: zones.csv also counts primary marrow (free or MSC points with >= 3 of 6
	                               //    neighbours woven or lamellar bone: the space between woven trabeculae)
	// [SIG] signal-field layer, stage A: oxygen, VEGF, vessels (Signals.cpp, core/SIGNALS.md). Every field and every
	// coupling has its own switch, all off by default (nothing runs or draws random numbers). Values: starting
	// values from the literature or assumptions. O2 in mmHg (1 % O2 = 7.5 mmHg), VEGF in units of the level of a
	// tissue made only of normoxic MSCs, rates per real day.
	int sig_o2 = 0;                // 1: oxygen field (needed by every other stage-A switch)
	int sig_vegf = 0;              // 1: VEGF field (needs sig_o2: hypoxic cells secrete more)
	int ang_mode = 0;              // 1: vessels grow into the healing region along the VEGF field (needs sig_vegf)
	int o2_osteo_gate = 0;         // 1: low O2 slows osteoblast differentiation and proliferation
	int o2_chondro = 0;            // 1: under the bone stimulus, MSCs below o2_ch_p become chondrocytes (fate switch)
	int o2_death = 0;              // 1: cells die below o2_death_p
	int ang_gate = 0;              // 1 (ang_mode): MSCs differentiate only on vascularised points (L2b gate on the new vessels)
	int ang_guides = 0;            // 1 (ang_mode): vascularised points guide differentiation (L2b vessel_guides)
	double ang_msc = 0.0;          // (ang_mode) daily chance that a free vascularised point gets an MSC (perivascular supply; 0 off)
	double sig_h = 0.0;            // coarse grid edge (mm), rounded to whole lattice points; 0: 0.2 dental, 0.4 long bone
	double sig_tol = 1e-6;         // relative residual of the conjugate-gradient solves
	double sig_tol_o2 = 0.05;      // Picard stop: largest O2 change (mmHg) between sweeps
	double o2_D = 170.0;           // O2 diffusion coefficient (mm^2/day)
	double o2_pv = 74.0;           // O2 tension of perfused tissue and vessels (mmHg)
	double o2_kv = 2000.0;         // exchange rate of a perfused / vascularised point (1/day): sets p close to o2_pv there
	double o2_bone = 1.0;          // exchange of native bone points relative to marrow and soft tissue (1 = as perfused)
	double o2_density = 5000.0;    // cells per mm^3 of an occupied point (any cell type)
	double o2_q_msc = 98.0;        // maximal O2 consumption per cell (fmol/cell/h): MSC, osteoblast, chondrocyte, fibroblast
	double o2_q_ob = 47.0;
	double o2_q_ch = 4.9;
	double o2_q_fib = 65.0;
	double o2_q_clot = 40.0;       // free healing point (clot, inflammatory cells): per MSC-density equivalent, fading with clot_decay
	double o2_km = 15.0;           // Michaelis-Menten constant of the consumption (mmHg)
	double clot_decay = 0.15;      // decay of the clot / inflammatory activity (1/day): O2 use and VEGF of free points
	double vegf_D = 5.0;           // VEGF diffusion coefficient (mm^2/day)
	double vegf_k = 20.0;          // VEGF decay (1/day)
	double vegf_fold = 2.0;        // VEGF secretion of a fully hypoxic cell / normoxic
	double vegf_hif = 13.0;        // O2 of half-maximal HIF response (mmHg; Hill 3)
	double vegf_r_msc = 1.0;       // VEGF secretion per point relative to a normoxic MSC: MSC, osteoblast, chondrocyte,
	double vegf_r_ob = 1.0;        //   hypertrophic chondrocyte, fibroblast, free (clot) point
	double vegf_r_ch = 0.5;
	double vegf_r_hyper = 5.0;
	double vegf_r_fib = 0.5;
	double vegf_r_clot = 0.5;
	int vegf_hyper_age = 10;       // chondrocytes of at least this age (days) are hypertrophic (VEGF source, vessels may enter)
	double ang_vmax = 0.15;        // vessel front speed at saturating VEGF (mm/day)
	double ang_ec50 = 0.3;         // VEGF of half-maximal front speed (VEGF units, i.e. a ratio to the normoxic MSC level)
	double ang_lag = 2.0;          // real days before the vessels start to grow
	double o2_ob_k = 34.0;         // O2 of half-maximal osteogenic factor (mmHg; Hill 2, normalised to 1 at o2_pv)
	double o2_ch_p = 22.5;         // O2 below which a bone-stimulus MSC becomes a chondrocyte (mmHg)
	double o2_death_p = 3.75;      // O2 below which cells die (mmHg)
	double o2_death_rate = 0.3;    // daily death chance there (1/day)
	// [CT] real days at which ct_<day>.bin (lattice codes + ages) is written for the CT observation model, comma
	// list ("28,84,168"); empty (default): none (CT_dump.cpp)
	std::string ct_days;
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
