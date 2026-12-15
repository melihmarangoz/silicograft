// Modified by Melih Marangoz in 2026 for the CalculiX port, the dental socket model and the shared core
// (changes marked [CCX], [DENTAL] and [CORE]; see NOTICE, dental/README.md and core/README.md).
// [CORE] One daily loop for both models; the model-specific steps are Setup_lattice, Calculate_lattice,
// Initialize_lattice, Write_mapping, Write_statistics and the deck (Model.cpp). Daily_hook is the extension point
// of a later signal-field module, after the stimulus and before the cell rules.
#include <cstdlib>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include <cmath>
#include <string>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include "header.h"

// [CCX] CalculiX port, changes marked "[CCX]":
//  - seed from the command line: ./mechanobio <seed>  (reproducible; mt19937, nrand.cpp)
//  - the initial FE solution (whole callus / socket granulation tissue) is computed here (by hand upstream)
//  - FE_CMD (default ./run.sh -> ccx) instead of "./run.bat" (Abaqus); its return value is checked
//  - the program stops with a clear message when Read_stimulus / Update_model fail
//  - lattice_N.raw every P.raw_interval days + the last day (disk); daily statistics
#ifndef FE_CMD
#define FE_CMD "./run.sh"
#endif

// For a new model: adapt LATTICE_X, LATTICE_Y, LATTICE_Z, NUMBER_ELEMS, NUMBER_NODES, NUMBER_ITERATIONS, NODES_PER_ELEM (header.h); min_elem_callus (update_model.cpp)
//       Initial cell seeding (Initialize_lattice.cpp and main.cpp)
//       Update_model.cpp : last lines with loads & BCs + file names + material properties (different species)
// 		 Calculate_lattice.cpp : adapt Global_min and Global_max if necessary (if boundaries different between FE model and 3D lattice)
// 		 Cell_proliferation.cpp & cell_differentiation.cpp: possibly adaptations to remove some elements from the proliferation process / for different mechanoregulation levels
//		 Cell_migration.cpp & Jump_migration.cpp: adapt the zones to be included or not in the migration process; number of jumps
//		 Write_raw_lattice_file: ROI written in raw file (if not full lattice)
//		 Read_stimulus: proper file
//		 Jump_migration: adapt values for cells to be removed

using namespace std;

unsigned int g_run_seed = 0; // [DENTAL]
int g_iter = 0;              // [DENTAL]

int main(int argc, char** argv)
{
    float (*nodes)[3] = new float[NUMBER_NODES][3];
	int (*elements)[NODES_PER_ELEM] = new int[NUMBER_ELEMS][NODES_PER_ELEM]; 
	char* stimulus = new char[NUMBER_ELEMS];
	
	int (*element_local_min)[3] = new int[NUMBER_ELEMS][3];
	int (*element_local_max)[3] = new int[NUMBER_ELEMS][3];
	float* Global_minimum = new float[3];
	float* Global_maximum = new float[3];
	
	char (*lattice)[LATTICE_Y][LATTICE_Z] = new char[LATTICE_X][LATTICE_Y][LATTICE_Z];
	short (*age_cells)[LATTICE_Y][LATTICE_Z] = new short[LATTICE_X][LATTICE_Y][LATTICE_Z];
	int (*lattice_point_element)[LATTICE_Y][LATTICE_Z] = new int[LATTICE_X][LATTICE_Y][LATTICE_Z]; //element number for each lattice point

	float (*Young_modulus)[NUMBER_ITERATIONS] = new float[NUMBER_ELEMS][NUMBER_ITERATIONS];
	float (*Poisson_ratio)[NUMBER_ITERATIONS] = new float[NUMBER_ELEMS][NUMBER_ITERATIONS];
	
	// Initialization for first iterations (granulation tissue properties)
	for(int elem=0; elem!=NUMBER_ELEMS; elem++) {
		for(int i=0;i!=6;i++) {
			Young_modulus[elem][i] = 0.2; 
			Poisson_ratio[elem][i]=0.167;
		}
	}
	
	// [CCX] never overwrite the outputs of an earlier run
	if (std::filesystem::exists("lattice_999.raw") && getenv("MECHANOBIO_UZERINE_YAZ") == nullptr) {
		cerr << "STOP: this folder holds the outputs of an earlier run (lattice_999.raw). Use a new folder "
		     << "or set MECHANOBIO_UZERINE_YAZ=1." << endl;
		return 3;
	}
	if (!Load_params("params.txt")) return 5; // [DENTAL] runtime parameters (params.txt is optional) [CORE] + model
	unsigned int seed = (argc > 1) ? (unsigned)strtoul(argv[1], nullptr, 10) : (unsigned)time(NULL); // [CCX]
	srand(seed); // seed for random numbers
	seed_rng(seed); // [CCX]
	g_run_seed = seed; // [DENTAL]
	cout<<"Random number seed: "<<seed<<endl;
    
    int iteration;
    int i,j,k;
	
    /****************************************************************************************
    	Set lattice points (12:scaffold, 13: plate, 11:bone, 0:free, age 666)
    	[CORE] per model: long bone = plate and bone ends; dental = all bone (the socket lattice comes from
    	lattice_init.raw in Initialize_lattice, after the socket elements have been mapped)
    *****************************************************************************************/
	Setup_lattice(lattice, age_cells);
    
    /**************************************************************************************
                                              Read node file
    *****************************************************************************************/
    cout<<"Read nodes"<<endl;
    Read_node_file(nodes);
 
    /**************************************************************************************
                                              Read element file
    *****************************************************************************************/
    cout<<"Read elements"<<endl;
    Read_element_file(elements);
 
    /**************************************************************************************
                                     Calculate dimensions of the lattice
    *****************************************************************************************/
    cout<<"Calculate dimensions lattice"<<endl;
    Calculate_lattice(elements,nodes,Global_minimum,Global_maximum);
    
    /**************************************************************************************
                               Calculate extreme values of x,y and z of the element
    *****************************************************************************************/
    cout<<"Calculate extreme dimensions element (cube that contains it)"<<endl;
    Extremes_element(elements,nodes,element_local_min,element_local_max,Global_minimum,Global_maximum);    

    /**************************************************************************************
                               Calculate lattice points inside each element
    *****************************************************************************************/
    cout<<"Calculate lattice points inside each tissue element and make them free"<<endl;
    Lattice_point_in_element(lattice,lattice_point_element,element_local_min,element_local_max,Global_minimum,Global_maximum,nodes,elements);   
    
    /**************************************************************************************
                                        Initialize lattice
    *****************************************************************************************/
    cout<<"Initialize lattice"<<endl;
    if (!Initialize_lattice(lattice,age_cells,lattice_point_element)) return 2; // [DENTAL]
    if (P.vessel_mode || P.wall_supply > 0) Init_vessels(lattice, lattice_point_element); // [L2B]
    Extensions_init(lattice, lattice_point_element); // [CORE] extension point (inert)
    
    /**************************************************************************************
                                     Write_lattice_file_for_gnuplot
    *****************************************************************************************/
    cout<<"Write results file"<<endl;
    iteration=999;
    Write_raw_lattice_file(lattice, iteration); // full 3D model as binary file    

    // [CORE] element maps for the viewers (long bone: kesit_eleman.bin, three central sections; dental:
    // lattice_element.bin, the whole lattice)
    Write_mapping(lattice_point_element, Global_minimum);

    // [CCX] initial FE solution: the whole callus / socket is granulation tissue (E = 0.2 MPa, nu = 0.167)
    {
        float* E0 = new float[NUMBER_ELEMS]; float* nu0 = new float[NUMBER_ELEMS];
        for (int e=0; e<NUMBER_ELEMS; e++) { E0[e]=0.2f; nu0[e]=0.167f; }
        const bool ok = Write_ccx_input(E0, nu0);
        delete[] E0; delete[] nu0;
        if (!ok) return 2;
        cout << "Initial FE solution (CalculiX)" << endl;
        if (system(FE_CMD) != 0) { cerr << "ERROR: initial FE solution failed (" << FE_CMD << ")." << endl; return 4; }
    }
    
//    system("PAUSE");
    
    const int N_IT = P.iterations; // [DENTAL] runtime run length (<= NUMBER_ITERATIONS)
    for (iteration=0;iteration<N_IT;iteration++)
    {
    
        /****************************************************************************************
                                               Read stimulus
        *****************************************************************************************/   
        g_iter = iteration; // [DENTAL]
        Resorb_granules(lattice, age_cells, iteration); // [DENTAL] beta-TCP resorption (no-op without granules)
        // [DENTAL] grafted socket: each element's cell biology runs on its own clock, iteration - g_elem_start[elem]
        // (tcp_delay days late; wall elements on time with tcp_wall_exempt). Before its start an element's cells wait
        // (with tcp_delay_all 0 only differentiation waits). Resorption, ageing and mechanics keep the real clock.
        // The rule functions are only called when some element is active, as before per-element clocks existed.
        int min_start = 1 << 30;
        for (int e = 0; e < NUMBER_ELEMS; e++) min_start = std::min(min_start, g_elem_start[e]);
        const int bio = iteration - min_start;               // the earliest element's clock
        const bool cells_act = bio >= 0 || !P.tcp_delay_all;
        cout<<"Read stimulus"<<endl;
        if (!Read_stimulus(stimulus,elements)) { // [CCX]
            cerr << "Iteration " << iteration << ": stimulus could not be read, simulation stopped." << endl;
            return 2;
        }
        if (P.model == MODEL_DENTAL && P.raw_daily) Write_mechanics(iteration); // [DENTAL]
        Daily_hook(lattice, age_cells, lattice_point_element, stimulus, iteration); // [CORE] extension point (inert)
        
        /**************************************************************************************
                                               Differentiation
        *****************************************************************************************/   
        if (bio>5) // [DENTAL] biological clock (= iteration without granules)
        {
           cout<<"Cell differentiation"<<endl;
           Cell_differentiation(lattice,age_cells,stimulus,element_local_min,element_local_max,lattice_point_element,iteration); // [DENTAL] real clock
        }  
        
        /**************************************************************************************
                                               Proliferation
        *****************************************************************************************/   
        if (cells_act) { // [DENTAL]
        cout<<"Cell proliferation"<<endl;
        Cell_proliferation(lattice,age_cells,element_local_min,element_local_max,lattice_point_element,stimulus,iteration); // [DENTAL] real clock
        }
            
        /**************************************************************************************
                                               Migration
        *****************************************************************************************/   
        if (cells_act) { // [DENTAL]
        cout<<"Cell migration"<<endl;
        Cell_migration(lattice,age_cells,lattice_point_element,iteration); // [DENTAL] real clock
        }
        if (P.vessel_mode || P.wall_supply > 0 || P.ang_msc > 0) Cell_supply(lattice, age_cells, lattice_point_element, iteration); // [L2B] [SIG]
        
        /**************************************************************************************
                                     Write lattice content into files
        *****************************************************************************************/
        cout<<"Write results files"<<endl;
//        Write_lattice_file_gnuplot(lattice,iteration); // txt files with one slice
        if (P.raw_daily ? (iteration % P.raw_interval == 0 || iteration == N_IT-1) // [CCX] disk [CORE] runtime
                        : (iteration == 13 || iteration == 27 || iteration == 55)) // [DENTAL] days 14, 28, 56 only
            Write_raw_lattice_file(lattice, iteration); // full 3D model as binary file
        Write_statistics(lattice, lattice_point_element, stimulus, iteration); // [CCX]
        Daily_end_hook(lattice, lattice_point_element, iteration); // [SIG] signal statistics (inert when off)
        Write_ct_dump(lattice, age_cells, iteration); // [CT] ct_<day>.bin at P.ct_days (none by default)
        
        /**************************************************************************************
                                              Update model
        *****************************************************************************************/  
        if (iteration>5 && iteration<N_IT-1) // no need to update model in the last iteration
        {
           cout<<"Update model"<<endl;
           if (!Update_model(lattice, Young_modulus, Poisson_ratio, iteration, element_local_min, element_local_max, lattice_point_element)) { // [CCX]
               cerr << "Update_model failed, simulation stopped." << endl;
               return 3;
           }
        }
        /**************************************************************************************
                                           Increase cell age
        *****************************************************************************************/               
        
		if (iteration<N_IT-1) // not for last iteration
		{
			cout<<"Increase_age"<<endl;
        	Cell_age(age_cells); 
    	}
             
        /**************************************************************************************
                                              Run abaqus
        *****************************************************************************************/  
        const bool fe_needed = !(P.force_stimulus > 0 && P.skip_fe_when_forced); // [DENTAL] forced stimulus: mechanics unused
        if (fe_needed && iteration>5 && iteration<N_IT-1 && iteration%P.fe_every==0) // no need to run ABAQUS model in the last iteration; run every P.fe_every (3) iterations [SIG]
        {
            cout<<"run FE (CalculiX)"<<endl; // [CCX] upstream: system("./run.bat") (Abaqus), unchecked
            if (system(FE_CMD) != 0) {
                cerr << "ERROR: FE command (" << FE_CMD << ") failed, iteration " << iteration << endl;
                return 4;
            }
        }
        
        cout<<"Iteration no."<<iteration<<" completed!"<<endl;
        
    }
    
	delete[] nodes;
	delete[] elements;
	delete[] stimulus;

	delete[] element_local_min;
	delete[] element_local_max;
	delete[] Global_minimum;
	delete[] Global_maximum;
	
	delete[] lattice;
	delete[] age_cells;
	delete[] lattice_point_element;

	delete[] Young_modulus;
	delete[] Poisson_ratio;
	
    //system("PAUSE");
    return 0;
}
