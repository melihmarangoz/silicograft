// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [DENTAL] [CORE] Runtime parameters (see struct Params in header.h): per-model defaults, then params.txt, echoed to
// params_used.txt. For the dental model params_used.txt is written exactly as before the shared core; the core's own
// keys (model, counting, ...) are added only when they differ from the dental defaults.
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <map>
#include <functional>
#include "header.h"

using namespace std;

Params P;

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
	map<string, function<void(istringstream&)>> set = {
		{"model", [](istringstream& s) { string v; s >> v; }}, // [CORE] read above
		{"counting", [](istringstream& s) { s >> P.counting; }},
		{"diff_cap", [](istringstream& s) { s >> P.diff_cap; }},
		{"raw_interval", [](istringstream& s) { s >> P.raw_interval; }},
		{"claes_sign", [](istringstream& s) { s >> P.claes_sign; }},
		{"site_channels", [](istringstream& s) { s >> P.site_channels; }},
		{"farfield_strain", [](istringstream& s) { s >> P.farfield_strain; }},
		{"force_stimulus", [](istringstream& s) { s >> P.force_stimulus; }},
		{"skip_fe_when_forced", [](istringstream& s) { s >> P.skip_fe_when_forced; }},
		{"fe_every", [](istringstream& s) { s >> P.fe_every; }},
		{"stimulus_mode", [](istringstream& s) { s >> P.stimulus_mode; }},
		{"lower_window", [](istringstream& s) { s >> P.lower_window; }},
		{"activity_days", [](istringstream& s) { s >> P.activity_days; }},
		{"late_factor", [](istringstream& s) { s >> P.late_factor; }},
		{"seed_fraction", [](istringstream& s) { s >> P.seed_fraction; }},
		{"lining_voxels", [](istringstream& s) { s >> P.lining_voxels; }},
		{"cover_source", [](istringstream& s) { s >> P.cover_source; }},
		{"matrix_day", [](istringstream& s) { s >> P.matrix_day; }},
		{"remodel_rate", [](istringstream& s) { s >> P.remodel_rate; }},
		{"remodel_day", [](istringstream& s) { s >> P.remodel_day; }},
		{"remodel_day2", [](istringstream& s) { s >> P.remodel_day2; }},
		{"remodel_rate2", [](istringstream& s) { s >> P.remodel_rate2; }},
		{"tcp_inhibit_graded", [](istringstream& s) { s >> P.tcp_inhibit_graded; }},
		{"tcp_inhibit_prolif", [](istringstream& s) { s >> P.tcp_inhibit_prolif; }},
		{"tcp_wall_exempt", [](istringstream& s) { s >> P.tcp_wall_exempt; }},
		{"time_scale", [](istringstream& s) { s >> P.time_scale; }},
		{"tcp_k2", [](istringstream& s) { s >> P.tcp_k2; }},
		{"tcp_k_switch", [](istringstream& s) { s >> P.tcp_k_switch; }},
		{"iterations", [](istringstream& s) { s >> P.iterations; }},
		{"native_E", [](istringstream& s) { s >> P.native_E; }},
		{"bc_file", [](istringstream& s) { s >> P.bc_file; }},
		{"bc_file2", [](istringstream& s) { s >> P.bc_file2; }},
		{"bc_switch_day", [](istringstream& s) { s >> P.bc_switch_day; }},
		{"implant_E", [](istringstream& s) { s >> P.implant_E; }},
		{"implant_nu", [](istringstream& s) { s >> P.implant_nu; }},
		{"native_nu", [](istringstream& s) { s >> P.native_nu; }},
		{"raw_daily", [](istringstream& s) { s >> P.raw_daily; }},
		{"granule_fraction", [](istringstream& s) { s >> P.granule_fraction; }},
		{"granule_dmin", [](istringstream& s) { s >> P.granule_dmin; }},
		{"granule_dmax", [](istringstream& s) { s >> P.granule_dmax; }},
		{"granule_overlap", [](istringstream& s) { s >> P.granule_overlap; }},
		{"granule_pattern", [](istringstream& s) { s >> P.granule_pattern; }},
		{"tcp_k", [](istringstream& s) { s >> P.tcp_k; }},
		{"tcp_lag", [](istringstream& s) { s >> P.tcp_lag; }},
		{"tcp_E", [](istringstream& s) { s >> P.tcp_E; }},
		{"tcp_nu", [](istringstream& s) { s >> P.tcp_nu; }},
		{"tcp_guides", [](istringstream& s) { s >> P.tcp_guides; }},
		{"tcp_guide_day", [](istringstream& s) { s >> P.tcp_guide_day; }},
		{"tcp_late_mult", [](istringstream& s) { s >> P.tcp_late_mult; }},
		{"tcp_diff_mult", [](istringstream& s) { s >> P.tcp_diff_mult; }},
		{"tcp_inhibit_days", [](istringstream& s) { s >> P.tcp_inhibit_days; }},
		{"tcp_delay", [](istringstream& s) { s >> P.tcp_delay; }},
		{"tcp_delay_all", [](istringstream& s) { s >> P.tcp_delay_all; }},
		{"tcp_delay_activity", [](istringstream& s) { s >> P.tcp_delay_activity; }},
		{"rate_msc_prolif", [](istringstream& s) { s >> P.rate_msc_prolif; }}, // [LEARN]
		{"rate_ob_prolif", [](istringstream& s) { s >> P.rate_ob_prolif; }},
		{"rate_msc_diff", [](istringstream& s) { s >> P.rate_msc_diff; }},
		{"msc_jumps", [](istringstream& s) { s >> P.msc_jumps; }},
		{"msc_maturation", [](istringstream& s) { s >> P.msc_maturation; }},
		{"turnover_mode", [](istringstream& s) { s >> P.turnover_mode; }}, // [L2A]
		{"woven_turnover", [](istringstream& s) { s >> P.woven_turnover; }},
		{"turnover_day", [](istringstream& s) { s >> P.turnover_day; }},
		{"lamellar_frac", [](istringstream& s) { s >> P.lamellar_frac; }},
		{"marrow_refill", [](istringstream& s) { s >> P.marrow_refill; }},
		{"bone_setpoint", [](istringstream& s) { s >> P.bone_setpoint; }},
		{"setpoint_rate", [](istringstream& s) { s >> P.setpoint_rate; }},
		{"mechanostat", [](istringstream& s) { s >> P.mechanostat; }},
		{"mech_lazy_low", [](istringstream& s) { s >> P.mech_lazy_low; }},
		{"vessel_mode", [](istringstream& s) { s >> P.vessel_mode; }}, // [L2B]
		{"vessel_speed", [](istringstream& s) { s >> P.vessel_speed; }},
		{"vessel_lag", [](istringstream& s) { s >> P.vessel_lag; }},
		{"vessel_msc", [](istringstream& s) { s >> P.vessel_msc; }},
		{"wall_supply", [](istringstream& s) { s >> P.wall_supply; }},
		{"wall_supply_decay", [](istringstream& s) { s >> P.wall_supply_decay; }},
		{"ts_ratio", [](istringstream& s) { s >> P.ts_ratio; }},
		{"primary_output", [](istringstream& s) { s >> P.primary_output; }},
		{"vessel_guides", [](istringstream& s) { s >> P.vessel_guides; }},
		{"sig_o2", [](istringstream& s) { s >> P.sig_o2; }}, // [SIG] stage A
		{"sig_vegf", [](istringstream& s) { s >> P.sig_vegf; }},
		{"ang_mode", [](istringstream& s) { s >> P.ang_mode; }},
		{"o2_osteo_gate", [](istringstream& s) { s >> P.o2_osteo_gate; }},
		{"o2_chondro", [](istringstream& s) { s >> P.o2_chondro; }},
		{"o2_death", [](istringstream& s) { s >> P.o2_death; }},
		{"ang_gate", [](istringstream& s) { s >> P.ang_gate; }},
		{"ang_guides", [](istringstream& s) { s >> P.ang_guides; }},
		{"ang_msc", [](istringstream& s) { s >> P.ang_msc; }},
		{"ct_days", [](istringstream& s) { s >> P.ct_days; }}, // [CT] lattice dumps for the CT observation model
		{"sig_h", [](istringstream& s) { s >> P.sig_h; }},
		{"sig_tol", [](istringstream& s) { s >> P.sig_tol; }},
		{"sig_tol_o2", [](istringstream& s) { s >> P.sig_tol_o2; }},
		{"o2_D", [](istringstream& s) { s >> P.o2_D; }},
		{"o2_pv", [](istringstream& s) { s >> P.o2_pv; }},
		{"o2_kv", [](istringstream& s) { s >> P.o2_kv; }},
		{"o2_bone", [](istringstream& s) { s >> P.o2_bone; }},
		{"o2_density", [](istringstream& s) { s >> P.o2_density; }},
		{"o2_q_msc", [](istringstream& s) { s >> P.o2_q_msc; }},
		{"o2_q_ob", [](istringstream& s) { s >> P.o2_q_ob; }},
		{"o2_q_ch", [](istringstream& s) { s >> P.o2_q_ch; }},
		{"o2_q_fib", [](istringstream& s) { s >> P.o2_q_fib; }},
		{"o2_q_clot", [](istringstream& s) { s >> P.o2_q_clot; }},
		{"o2_km", [](istringstream& s) { s >> P.o2_km; }},
		{"clot_decay", [](istringstream& s) { s >> P.clot_decay; }},
		{"vegf_D", [](istringstream& s) { s >> P.vegf_D; }},
		{"vegf_k", [](istringstream& s) { s >> P.vegf_k; }},
		{"vegf_fold", [](istringstream& s) { s >> P.vegf_fold; }},
		{"vegf_hif", [](istringstream& s) { s >> P.vegf_hif; }},
		{"vegf_r_msc", [](istringstream& s) { s >> P.vegf_r_msc; }},
		{"vegf_r_ob", [](istringstream& s) { s >> P.vegf_r_ob; }},
		{"vegf_r_ch", [](istringstream& s) { s >> P.vegf_r_ch; }},
		{"vegf_r_hyper", [](istringstream& s) { s >> P.vegf_r_hyper; }},
		{"vegf_r_fib", [](istringstream& s) { s >> P.vegf_r_fib; }},
		{"vegf_r_clot", [](istringstream& s) { s >> P.vegf_r_clot; }},
		{"vegf_hyper_age", [](istringstream& s) { s >> P.vegf_hyper_age; }},
		{"ang_vmax", [](istringstream& s) { s >> P.ang_vmax; }},
		{"ang_ec50", [](istringstream& s) { s >> P.ang_ec50; }},
		{"ang_lag", [](istringstream& s) { s >> P.ang_lag; }},
		{"o2_ob_k", [](istringstream& s) { s >> P.o2_ob_k; }},
		{"o2_ch_p", [](istringstream& s) { s >> P.o2_ch_p; }},
		{"o2_death_p", [](istringstream& s) { s >> P.o2_death_p; }},
		{"o2_death_rate", [](istringstream& s) { s >> P.o2_death_rate; }},
	};
#ifdef FORCE_STIMULUS
	P.force_stimulus = FORCE_STIMULUS; // milestone-1 compile flag
#endif
#ifdef SG_COVER_GUIDES
	P.cover_source = 1;
#endif
	ifstream f(file);
	string line;
	int n = 0;
	while (f && getline(f, line)) {
		if (line.empty() || line[0] == '#') continue;
		istringstream ss(line);
		string key; ss >> key;
		auto it = set.find(key);
		if (it == set.end()) { cerr << "ERROR: unknown parameter '" << key << "' in " << file << endl; return false; }
		it->second(ss);
		if (ss.fail()) { cerr << "ERROR: bad value for '" << key << "' in " << file << endl; return false; }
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
	  << "\nskip_fe_when_forced " << P.skip_fe_when_forced << "\nfe_every " << P.fe_every << "\nstimulus_mode " << P.stimulus_mode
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
	if (P.counting < 0 || P.counting > 2 || P.raw_interval < 1 || P.site_channels < 0 || P.fe_every < 1) {
		cerr << "ERROR: counting must be 0-2, raw_interval >= 1, site_channels >= 0, fe_every >= 1" << endl;
		return false;
	}
	if (P.iterations < 1 || P.iterations > NUMBER_ITERATIONS) {
		cerr << "ERROR: iterations must be 1.." << NUMBER_ITERATIONS << " (build with -DNUMBER_ITERATIONS_OVERRIDE=N for more)" << endl;
		return false;
	}
	cout << "  Parameters: " << n << " set in " << file << " (all values in params_used.txt)" << endl;
	return true;
}
