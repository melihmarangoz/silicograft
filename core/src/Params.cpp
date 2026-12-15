// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [DENTAL] [CORE] Runtime parameters (params.def, struct Params in header.h): per-model defaults, then params.txt,
// echoed to params_used.txt and params_full.txt. For the dental model params_used.txt is written exactly as before
// the shared core; the core's own keys (model, counting, ...) are added only when they differ from the dental
// defaults. params_used.txt is a frozen, hand-written format (the regression compares it): a new key goes only to
// params.def, and from there into the reader, params_full.txt and the range check.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <map>
#include <functional>
#include "header.h"

using namespace std;

Params P;

// [CORE] malformed lines of params.txt: a key set twice, or a token after the value (e.g. "msc_jumps 7.5" reads 7,
// "late_factor 0.25 # note"). Both stop the run. Before 2026-11-28 they were accepted silently; no committed deck,
// design CSV or case list has either (core/tests/test_params.py scans them). -DSG_STRICT_DUPLICATES=0 or
// -DSG_STRICT_TRAILING=0 turns them back into warnings.
#ifndef SG_STRICT_DUPLICATES
#define SG_STRICT_DUPLICATES 1
#endif
#ifndef SG_STRICT_TRAILING
#define SG_STRICT_TRAILING 1
#endif

static const char* model_name(int m) { return m == MODEL_LONG_BONE ? "long_bone" : "dental"; }

// [CORE] Defaults that differ between the models. Each reproduces that model's code before the shared core:
// long bone = long_bone/src (port of mechanobio_bone_2), dental = dental/src.
void Set_model_defaults(Params& p, int model)
{
	p.model = model;
	if (model == MODEL_LONG_BONE) {
		p.counting = COUNT_UPSTREAM; // upstream integer truncation, apoptosis in float
		p.diff_cap = 0;              // upstream differentiation loop
	} else {
		p.counting = COUNT_STOCHASTIC;
#ifdef SG_UPSTREAM_COUNTING
		p.counting = COUNT_TRUNCATE; // milestone-1 compile flag
#endif
		p.diff_cap = 1;
	}
#ifdef CLAES_HEIGELE_BASMA_POZITIF
	p.claes_sign = 1; // compile flag of both models
#endif
}

// [CORE] params_full.txt: every key of params.def in table order, exact values, readable again as a params.txt
// (an empty string is written as a comment line, the reader's default for it)
static void full_value(ostream& o, const char* k, int v)
{
	if (!strcmp(k, "model")) o << k << " " << model_name(v) << "\n";
	else o << k << " " << v << "\n";
}
static void full_value(ostream& o, const char* k, double v)
{
	char b[40];
	for (int prec = 15; prec <= 17; prec++) { // shortest of %.15g .. %.17g that reads back to the same double
		snprintf(b, sizeof b, "%.*g", prec, v);
		if (strtod(b, nullptr) == v) break;
	}
	o << k << " " << b << "\n";
}
static void full_value(ostream& o, const char* k, const string& v)
{
	if (v.empty()) o << "# " << k << " (empty)\n";
	else o << k << " " << v << "\n";
}
static void Write_params_full(const char* path)
{
	ofstream o(path);
	o << "# Every runtime parameter of this run (core/src/params.def, core/PARAMETERS.md); valid as a params.txt\n";
#define SG_PARAM(name, type, dflt, lo, hi, group, doc) full_value(o, #name, P.name);
#include "params.def"
#undef SG_PARAM
}

// [CORE] range check of params.def: inclusive bounds, SG_ANY none, SG_POS as a minimum > 0
static bool range_ok(const char* k, double v, double lo, double hi)
{
	if ((lo == SG_ANY || v >= lo) && (hi == SG_ANY || v <= hi)) return true;
	cerr << "ERROR: " << k << " " << v << " must be";
	if (lo == SG_POS) cerr << " > 0"; else if (lo != SG_ANY) cerr << " >= " << lo;
	if (lo != SG_ANY && hi != SG_ANY) cerr << " and";
	if (hi != SG_ANY) cerr << " <= " << hi;
	cerr << " (core/src/params.def, core/PARAMETERS.md)" << endl;
	return false;
}
static bool range_ok(const char*, const string&, double, double) { return true; }

bool Load_params(const char* file)
{
	// [CORE] the model first (its defaults come before every other value of params.txt)
	{
		int model = SG_MESH_MODEL;
		ifstream f0(file);
		string line;
		while (f0 && getline(f0, line)) {
			istringstream ss(line);
			string key, val; ss >> key >> val;
			if (key != "model") continue;
			if (val == "long_bone" || val == "0") model = MODEL_LONG_BONE;
			else if (val == "dental" || val == "1") model = MODEL_DENTAL;
			else { cerr << "ERROR: model must be long_bone or dental, not '" << val << "'" << endl; return false; }
		}
		if (model != SG_MESH_MODEL) {
			cerr << "ERROR: model " << model_name(model) << " in " << file << ", but this binary is built for a "
			     << model_name(SG_MESH_MODEL) << " mesh (" << (SG_MESH_MODEL == MODEL_LONG_BONE ? "model_bilgi.h" : "model_info.h") << ")" << endl;
			return false;
		}
		Set_model_defaults(P, model);
	}
	map<string, function<void(istringstream&)>> set = { // [CORE] one entry per line of params.def
#define SG_PARAM(name, type, dflt, lo, hi, group, doc) {#name, [](istringstream& s) { s >> P.name; }},
#include "params.def"
#undef SG_PARAM
	};
	set["model"] = [](istringstream& s) { string v; s >> v; }; // [CORE] read above (a name or 0/1)
#ifdef FORCE_STIMULUS
	P.force_stimulus = FORCE_STIMULUS; // milestone-1 compile flag
#endif
#ifdef SG_COVER_GUIDES
	P.cover_source = 1;
#endif
	ifstream f(file);
	string line;
	int n = 0, line_no = 0;
	map<string, int> first_line; // [CORE] duplicate keys
	while (f && getline(f, line)) {
		line_no++;
		if (line.empty() || line[0] == '#') continue;
		istringstream ss(line);
		string key; ss >> key;
		auto it = set.find(key);
		if (it == set.end()) { cerr << "ERROR: unknown parameter '" << key << "' in " << file << endl; return false; }
		it->second(ss);
		if (ss.fail()) { cerr << "ERROR: bad value for '" << key << "' in " << file << endl; return false; }
		string extra; // [CORE] a value the reader did not take ("15.0" for an int key reads 15)
		if (ss >> extra) {
			cerr << (SG_STRICT_TRAILING ? "ERROR: " : "WARNING: ") << file << " line " << line_no << ": '" << extra
			     << "' after the value of '" << key << "' is not read" << endl;
			if (SG_STRICT_TRAILING) return false;
		}
		auto seen = first_line.find(key);
		if (seen != first_line.end()) {
			cerr << (SG_STRICT_DUPLICATES ? "ERROR: " : "WARNING: ") << file << " line " << line_no << ": '" << key
			     << "' was already set on line " << seen->second << (SG_STRICT_DUPLICATES ? "" : " (the last value is used)") << endl;
			if (SG_STRICT_DUPLICATES) return false;
		} else first_line[key] = line_no;
		n++;
	}
	ofstream o("params_used.txt");
	// [CORE] the core's keys: always for the long bone (its params_used.txt is new), for the dental model only when
	// they differ from its defaults (so a dental params_used.txt is unchanged)
	{
		Params D; // defaults of this model
		Set_model_defaults(D, P.model);
		const bool lb = P.model == MODEL_LONG_BONE;
		if (lb) o << "model " << model_name(P.model) << "\n";
		if (lb || P.counting != D.counting) o << "counting " << P.counting << "\n";
		if (lb || P.diff_cap != D.diff_cap) o << "diff_cap " << P.diff_cap << "\n";
		if (lb || P.raw_interval != D.raw_interval) o << "raw_interval " << P.raw_interval << "\n";
		if (lb || P.claes_sign != D.claes_sign) o << "claes_sign " << P.claes_sign << "\n";
		if (lb || P.site_channels != D.site_channels) o << "site_channels " << P.site_channels << "\n";
	}
	o << "farfield_strain " << P.farfield_strain << "\nforce_stimulus " << P.force_stimulus
	  << "\nskip_fe_when_forced " << P.skip_fe_when_forced << "\n";
	// [CORE] fe_every is a core key (4c9377d): always for the long bone, for the dental model only when it is not
	// the default 3, so a default dental params_used.txt is byte-identical with the legacy dental/src one again
	if (P.model == MODEL_LONG_BONE || P.fe_every != 3) o << "fe_every " << P.fe_every << "\n";
	o << "stimulus_mode " << P.stimulus_mode
	  << "\nlower_window " << P.lower_window << "\nactivity_days " << P.activity_days << "\nlate_factor " << P.late_factor
	  << "\nseed_fraction " << P.seed_fraction << "\nlining_voxels " << P.lining_voxels << "\ncover_source " << P.cover_source
	  << "\nmatrix_day " << P.matrix_day << "\nremodel_rate " << P.remodel_rate << "\nremodel_day " << P.remodel_day
	  << "\nraw_daily " << P.raw_daily << "\ngranule_fraction " << P.granule_fraction << "\ngranule_dmin " << P.granule_dmin
	  << "\ngranule_dmax " << P.granule_dmax << "\ngranule_overlap " << P.granule_overlap << "\ngranule_pattern " << P.granule_pattern
	  << "\ntcp_k " << P.tcp_k << "\ntcp_lag " << P.tcp_lag << "\ntcp_E " << P.tcp_E << "\ntcp_nu " << P.tcp_nu
	  << "\ntcp_guides " << P.tcp_guides << "\ntcp_guide_day " << P.tcp_guide_day << "\ntcp_late_mult " << P.tcp_late_mult
	  << "\ntcp_diff_mult " << P.tcp_diff_mult << "\ntcp_inhibit_days " << P.tcp_inhibit_days
	  << "\ntcp_delay " << P.tcp_delay << "\ntcp_delay_all " << P.tcp_delay_all << "\ntcp_delay_activity " << P.tcp_delay_activity
	  << "\nremodel_day2 " << P.remodel_day2 << "\nremodel_rate2 " << P.remodel_rate2 << "\ntcp_inhibit_graded " << P.tcp_inhibit_graded
	  << "\ntcp_inhibit_prolif " << P.tcp_inhibit_prolif << "\ntcp_wall_exempt " << P.tcp_wall_exempt
	  << "\ntime_scale " << P.time_scale << "\ntcp_k2 " << P.tcp_k2 << "\ntcp_k_switch " << P.tcp_k_switch << "\niterations " << P.iterations << "\nnative_E " << P.native_E
	  << "\nnative_nu " << P.native_nu << "\n";
	if (!P.bc_file.empty()) o << "bc_file " << P.bc_file << "\n";
	if (!P.bc_file2.empty()) o << "bc_file2 " << P.bc_file2 << "\nbc_switch_day " << P.bc_switch_day << "\n";
	o << "implant_E " << P.implant_E << "\nimplant_nu " << P.implant_nu << "\n";
	o << "rate_msc_prolif " << P.rate_msc_prolif << "\nrate_ob_prolif " << P.rate_ob_prolif << "\nrate_msc_diff " << P.rate_msc_diff
	  << "\nmsc_jumps " << P.msc_jumps << "\nmsc_maturation " << P.msc_maturation << "\n"; // [LEARN]
	if (P.vessel_mode || P.wall_supply > 0 || P.ts_ratio != 1.0 || P.primary_output) // [L2B] only when used
		o << "vessel_mode " << P.vessel_mode << "\nvessel_speed " << P.vessel_speed << "\nvessel_lag " << P.vessel_lag
		  << "\nvessel_msc " << P.vessel_msc << "\nwall_supply " << P.wall_supply << "\nwall_supply_decay " << P.wall_supply_decay
		  << "\nts_ratio " << P.ts_ratio << "\nprimary_output " << P.primary_output << "\nvessel_guides " << P.vessel_guides << "\n";
	if (P.turnover_mode) // [L2A] only when on, so the default params_used.txt is unchanged
		o << "turnover_mode " << P.turnover_mode << "\nwoven_turnover " << P.woven_turnover << "\nturnover_day " << P.turnover_day
		  << "\nlamellar_frac " << P.lamellar_frac << "\nmarrow_refill " << P.marrow_refill << "\nbone_setpoint " << P.bone_setpoint
		  << "\nsetpoint_rate " << P.setpoint_rate << "\nmechanostat " << P.mechanostat << "\nmech_lazy_low " << P.mech_lazy_low << "\n";
	if (!P.ct_days.empty()) o << "ct_days " << P.ct_days << "\n"; // [CT] only when set
	if (P.sig_o2) { // [SIG] stage A, only when on (so the default params_used.txt is unchanged)
		o << "sig_o2 " << P.sig_o2 << "\n"
		  << "sig_vegf " << P.sig_vegf << "\n"
		  << "ang_mode " << P.ang_mode << "\n"
		  << "o2_osteo_gate " << P.o2_osteo_gate << "\n"
		  << "o2_chondro " << P.o2_chondro << "\n"
		  << "o2_death " << P.o2_death << "\n"
		  << "ang_gate " << P.ang_gate << "\n"
		  << "ang_guides " << P.ang_guides << "\n"
		  << "ang_msc " << P.ang_msc << "\n"
		  << "sig_h " << P.sig_h << "\n"
		  << "sig_tol " << P.sig_tol << "\n"
		  << "sig_tol_o2 " << P.sig_tol_o2 << "\n"
		  << "o2_D " << P.o2_D << "\n"
		  << "o2_pv " << P.o2_pv << "\n"
		  << "o2_kv " << P.o2_kv << "\n"
		  << "o2_bone " << P.o2_bone << "\n"
		  << "o2_density " << P.o2_density << "\n"
		  << "o2_q_msc " << P.o2_q_msc << "\n"
		  << "o2_q_ob " << P.o2_q_ob << "\n"
		  << "o2_q_ch " << P.o2_q_ch << "\n"
		  << "o2_q_fib " << P.o2_q_fib << "\n"
		  << "o2_q_clot " << P.o2_q_clot << "\n"
		  << "o2_km " << P.o2_km << "\n"
		  << "clot_decay " << P.clot_decay << "\n"
		  << "vegf_D " << P.vegf_D << "\n"
		  << "vegf_k " << P.vegf_k << "\n"
		  << "vegf_fold " << P.vegf_fold << "\n"
		  << "vegf_hif " << P.vegf_hif << "\n"
		  << "vegf_r_msc " << P.vegf_r_msc << "\n"
		  << "vegf_r_ob " << P.vegf_r_ob << "\n"
		  << "vegf_r_ch " << P.vegf_r_ch << "\n"
		  << "vegf_r_hyper " << P.vegf_r_hyper << "\n"
		  << "vegf_r_fib " << P.vegf_r_fib << "\n"
		  << "vegf_r_clot " << P.vegf_r_clot << "\n"
		  << "vegf_hyper_age " << P.vegf_hyper_age << "\n"
		  << "ang_vmax " << P.ang_vmax << "\n"
		  << "ang_ec50 " << P.ang_ec50 << "\n"
		  << "ang_lag " << P.ang_lag << "\n"
		  << "o2_ob_k " << P.o2_ob_k << "\n"
		  << "o2_ch_p " << P.o2_ch_p << "\n"
		  << "o2_death_p " << P.o2_death_p << "\n"
		  << "o2_death_rate " << P.o2_death_rate << "\n";
	}
	if (P.sig_rankl || P.sig_opg || P.oc_mode) { // [STAGE B] only when on (so the default params_used.txt is unchanged)
#define SG_PARAM(name, type, dflt, lo, hi, group, doc) if (std::string(#group) == "ocl") o << #name << " " << P.name << "\n";
#include "params.def"
#undef SG_PARAM
	}
	if (P.mac_mode) { // [STAGE C] only when on
#define SG_PARAM(name, type, dflt, lo, hi, group, doc) if (std::string(#group) == "mac") o << #name << " " << P.name << "\n";
#include "params.def"
#undef SG_PARAM
	}
	if (P.gf_mode) { // [STAGE D] only when on; [STAGE E] its four keys only with gf_form (so a stage D params_used.txt is unchanged)
		auto stage_e_key = [](const std::string& k) { return k == "gf_form" || k == "gf_Kc" || k == "gf_kf" || k == "gf_lag"; };
#define SG_PARAM(name, type, dflt, lo, hi, group, doc) if (std::string(#group) == "gf" && (P.gf_form || !stage_e_key(#name))) o << #name << " " << P.name << "\n";
#include "params.def"
#undef SG_PARAM
	}
	o.close();
	Write_params_full("params_full.txt"); // [CORE] every key, always
	if (P.model == MODEL_LONG_BONE) {
		// [CORE] dental features bound to the socket geometry have no long-bone counterpart yet
		const char* bad = P.granule_fraction > 0 ? "granule_fraction" : P.cover_source ? "cover_source" : !P.bc_file.empty() ? "bc_file"
			: !P.bc_file2.empty() ? "bc_file2" : P.vessel_mode ? "vessel_mode" : P.wall_supply > 0 ? "wall_supply"
			: P.primary_output ? "primary_output" : P.time_scale != 1.0 ? "time_scale" : P.ts_ratio != 1.0 ? "ts_ratio" : nullptr;
		if (bad) { cerr << "ERROR: " << bad << " is a dental (socket) feature, not available with model long_bone" << endl; return false; }
		if (P.turnover_mode) cerr << "WARNING: turnover_mode with model long_bone: istatistik.csv has no lamellar / marrow columns" << endl;
	}
	{ // [SIG] stage A: each switch needs the fields below it
		const char* bad = nullptr;
		if (!P.sig_o2 && (P.sig_vegf || P.ang_mode || P.o2_osteo_gate || P.o2_chondro || P.o2_death)) bad = "sig_vegf, ang_mode and the O2 couplings need sig_o2 1";
		else if (P.ang_mode && !P.sig_vegf) bad = "ang_mode needs sig_vegf 1";
		else if (!P.ang_mode && (P.ang_gate || P.ang_guides || P.ang_msc > 0)) bad = "ang_gate, ang_guides and ang_msc need ang_mode 1";
		else if (P.ang_gate && P.vessel_mode) bad = "ang_gate and vessel_mode are two vessel gates: use one";
		else if (P.sig_h < 0 || P.sig_tol <= 0 || P.sig_tol_o2 <= 0 || P.o2_D <= 0 || P.vegf_D <= 0 || P.vegf_k <= 0 || P.o2_km <= 0) bad = "sig_h >= 0, tolerances, diffusion, vegf_k and o2_km > 0";
		if (bad) { cerr << "ERROR: " << bad << endl; return false; }
	}
	{ // [STAGE C] each coupling needs mac_mode and the field it acts on
		const char* bad = nullptr;
		if (!P.mac_mode && (P.mgc_mode || P.mc_activity || P.mc_msc || P.mc_o2 || P.mc_vegf || P.mc_rankl || P.mc_oc || P.mgc_tcp))
			bad = "mgc_mode and the stage-C couplings (mc_*, mgc_tcp) need mac_mode 1";
		else if (P.mc_o2 && !P.sig_o2) bad = "mc_o2 needs sig_o2 1";
		else if (P.mc_vegf && !P.sig_vegf) bad = "mc_vegf needs sig_vegf 1";
		else if (P.mc_rankl && !P.sig_rankl) bad = "mc_rankl needs sig_rankl 1";
		else if (P.mc_oc && !P.oc_mode) bad = "mc_oc needs oc_mode 1";
		else if (P.mgc_tcp && !(P.mgc_mode && P.oc_mode && P.oc_tcp)) bad = "mgc_tcp needs mgc_mode 1, oc_mode 1 and oc_tcp 1";
		if (bad) { cerr << "ERROR: " << bad << endl; return false; }
	}
	{ // [STAGE D] the repair factor replaces the window only alone, and only on the one-phase clock
		const char* bad = nullptr;
		if (P.gf_activity && !P.gf_mode) bad = "gf_activity needs gf_mode 1 (or 2)";
		else if (P.gf_activity && P.mc_activity) bad = "gf_activity and mc_activity are two activity rules: use one";
		else if (P.gf_activity && P.ts_ratio != 1.0) bad = "gf_activity cannot be used with ts_ratio != 1 (real_day() reads activity_days as the switch iteration)";
		else if (P.gf_mode && P.gf_r_m2 > 0 && !P.mac_mode) bad = "gf_r_m2 > 0 needs mac_mode 1 (the M2 come from stage C)";
		else if (P.gf_D > 0 && P.gf_mode != 2) bad = "gf_D needs gf_mode 2 (the per-cell pools)";
		else if (P.gf_form == 1) bad = "gf_form 1 is not a form (0: stage D's pool, 2: form L, 3: form C; core/SIGNALS.md)";
		else if (P.gf_form && P.gf_mode != 1) bad = "gf_form above 0 needs gf_mode 1 (one well-mixed region; core/SIGNALS.md)";
		else if (P.gf_form && P.gf_n != 1.0) bad = "gf_form above 0 needs gf_n 1 (the late term's response is fixed at n 1; core/SIGNALS.md)";
		if (bad) { cerr << "ERROR: " << bad << endl; return false; }
	}
	if (P.oc_mode && P.oc_tcp && P.tcp_k2 >= 0) { // [STAGE B] the biphasic tcp_k2 belongs to the first-order proxy route
		cerr << "ERROR: tcp_k2 (biphasic first-order resorption) cannot be used with oc_mode 1 and oc_tcp 1 (dissolution tcp_dis_k + osteoclasts)" << endl;
		return false;
	}
	if (P.counting < 0 || P.counting > 2 || P.raw_interval < 1 || P.site_channels < 0 || P.fe_every < 1) {
		cerr << "ERROR: counting must be 0-2, raw_interval >= 1, site_channels >= 0, fe_every >= 1" << endl;
		return false;
	}
	if (P.iterations < 1 || P.iterations > NUMBER_ITERATIONS) {
		cerr << "ERROR: iterations must be 1.." << NUMBER_ITERATIONS << " (build with -DNUMBER_ITERATIONS_OVERRIDE=N for more)" << endl;
		return false;
	}
	{ // [CORE] the ranges of params.def (after the checks above, whose messages stay as they were)
		bool ok = true;
#define SG_PARAM(name, type, dflt, lo, hi, group, doc) ok = range_ok(#name, P.name, lo, hi) && ok;
#include "params.def"
#undef SG_PARAM
		if (!ok) return false;
	}
	cout << "  Parameters: " << n << " set in " << file << " (values in params_used.txt, every key in params_full.txt)" << endl;
	return true;
}
