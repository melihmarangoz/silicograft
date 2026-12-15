// Modified by Melih Marangoz in 2026 for the dental socket model and the shared core (changes marked [DENTAL], [L2A]
// and [CORE]; see NOTICE).
#include <cstdlib>
#include <iostream>
#include <fstream>
#include "header.h"
#include <ctime>
#include <algorithm>

using namespace std;

// [DENTAL] MSCs of an element, in its inclusive bounding box (the range the random picks use), that may differentiate
static int count_eligible(char cells[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int elem, int imin, int imax, int jmin, int jmax, int kmin, int kmax, int age_mature)
{
	int n = 0;
	for (int i = imin; i <= imax; i++)
		for (int j = jmin; j <= jmax; j++)
			for (int k = kmin; k <= kmax; k++)
				if (lpe[i][j][k] == elem + 1 && cells[i][j][k] == 1 && age[i][j][k] >= age_mature && (Neighbour_presence(cells, i, j, k, i, j, k) || vasc_guides(i, j, k)) && vasc_ok(i, j, k))
					n++;
	return n;
}

void Cell_differentiation(char cells_dif[LATTICE_X][LATTICE_Y][LATTICE_Z],short age_dif[LATTICE_X][LATTICE_Y][LATTICE_Z],char stimulus_dif[NUMBER_ELEMS], 
	int element_local_min[NUMBER_ELEMS][3],int element_local_max[NUMBER_ELEMS][3],int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z],int iter)
{
     
    /************************************************************
        			CLAES-HEIGELE STIMULUS
		If Stimulus = 5               Fibrous tissue
        If Stimulus = 4               Cartilage (endochondral ossif)        
        If Stimulus = 2        		  Bone    
		If Stimulus = 1				  Resorption      
    *************************************************************/
     
     
    int elem;
    int points;
    int i,j,k;
    int imin,imax,jmin,jmax,kmin,kmax;
    int r1,r2,r3;
    int i1,j1,k1;
    int i2,j2,k2;
    int i3,j3,k3;
    int cells_to_differentiate;
    int cells_differentiated;
    int mature_osteoblasts,chondrocytes,fibroblasts;
    const int age_mature_cell=P.msc_maturation; // [LEARN] runtime (upstream 6)
	int MSCs, to_diff, osteo_diff, chondro_diff, fibro_diff; // to store total number of MSCs and how many differentiate into each phenotype
	MSCs=to_diff=osteo_diff=chondro_diff=fibro_diff=0;
	long remodelled = 0; // [DENTAL]
        
    int chondrocytes_apoptosis;
    int fibroblasts_apoptosis;
    int mature_osteoblasts_apoptosis;
    
    const float apoptosis_rate_osteoblasts=0.16;
    const float apoptosis_rate_chondrocytes=0.1;
    const float apoptosis_rate_fibroblasts=0.05;
    
    int chondrocytes_removed;
    int fibroblasts_removed;
    int mature_osteoblasts_removed;
    
    for (elem=0;elem<NUMBER_ELEMS;elem++)
    {
        const int t = iter - g_elem_start[elem]; // [DENTAL] the element's biological day (iter without granules)
        if (t <= 5) continue;                    // differentiation from biological day 6, as upstream
        long elem_points = 0, granule_points = 0; // [DENTAL] for the graded early factor
        cells_to_differentiate=0;
        cells_differentiated=0;

        mature_osteoblasts=0;
        chondrocytes=0;
        fibroblasts=0;
        
        imax=element_local_max[elem][0];
        imin=element_local_min[elem][0];
        jmax=element_local_max[elem][1];
        jmin=element_local_min[elem][1];
        kmax=element_local_max[elem][2];
        kmin=element_local_min[elem][2];
         
        for (i=imin;i<imax;i++)
        {
            for (j=jmin;j<jmax;j++)
            {
                for (k=kmin;k<kmax;k++)
                {
                    if (lattice_point_element[i][j][k]==elem+1)
                    {
                        if (is_socket_point(cells_dif[i][j][k])) elem_points++; // [DENTAL]
                        if (cells_dif[i][j][k]==LATTICE_GRANULE) granule_points++;
                        if (cells_dif[i][j][k]==1 && age_dif[i][j][k]>=age_mature_cell && (Neighbour_presence(cells_dif, i,j,k,i,j,k) || vasc_guides(i,j,k)) && vasc_ok(i,j,k))
                        {
                            cells_to_differentiate=cells_to_differentiate+1;
                        }
                        if (cells_dif[i][j][k]==2)
                        {
                            mature_osteoblasts=mature_osteoblasts+1;                          
                        }
                        if (cells_dif[i][j][k]==4)
                        {
                           chondrocytes=chondrocytes+1;
                        }
                        if (cells_dif[i][j][k]==5)
                        {
                           fibroblasts=fibroblasts+1;
                        }
                    }
                }
            }
        }
        
		MSCs += cells_to_differentiate;
		double diff_rate = 0; // [SIG]
		{
			// [DENTAL] with granules: late factor x P.tcp_late_mult ("TCP stimulation" variant) and, early on,
			// differentiation x P.tcp_diff_mult (inhibition variant); both 1 by default
			const bool tcp = P.granule_fraction > 0;
			const double late = P.late_factor * (tcp ? P.tcp_late_mult : 1.0);
			const double inhib = tcp_activity_factor(granule_points, elem_points, iter); // [DENTAL] real clock
			const int tact = P.tcp_delay_activity ? t : iter; // [DENTAL] high-activity period on the element's or the real clock
			if (P.mc_activity || P.gf_activity) // [STAGE C] the rate follows the element's macrophages, [STAGE D] or the repair factor (no window, no late factor)
				diff_rate=std::min(1.0,0.3*P.rate_msc_diff*(P.gf_activity ? Sigd_activity(elem) : Sigc_activity(elem))*inhib);
			else if (tact<P.activity_days) // [DENTAL] runtime length of the high-activity period (upstream ACTIVITY_MAX = 15)
				diff_rate=std::min(1.0,0.3*P.rate_msc_diff*inhib); // [DENTAL] sg_count: stochastic rounding [LEARN] multiplier
			else
				diff_rate=std::min(1.0,0.3*P.rate_msc_diff*late*inhib); // lower activity after lateny period [DENTAL] upstream 0.06 = 0.3/5
			if (P.mc_msc && stimulus_dif[elem]==2) diff_rate=std::min(1.0,diff_rate*Sigc_tnf_factor(elem)); // [STAGE C] TNF, biphasic
			cells_to_differentiate=sg_count(cells_to_differentiate,diff_rate); // [SIG] the rate is kept for the O2 couplings
		}
		to_diff += cells_to_differentiate;
        
        mature_osteoblasts_apoptosis=sg_count_f(mature_osteoblasts,apoptosis_rate_osteoblasts); // [DENTAL] [CORE] float rate
        chondrocytes_apoptosis=sg_count_f(chondrocytes,apoptosis_rate_chondrocytes); // [DENTAL]
        fibroblasts_apoptosis=sg_count_f(fibroblasts,apoptosis_rate_fibroblasts); // [DENTAL]
        chondrocytes_removed=fibroblasts_removed=mature_osteoblasts_removed=0;
        
        /*********************************************************************************************************
                                            FIBROUS TISSUE         
        **********************************************************************************************************/
        if (stimulus_dif[elem]==5)
        {
            //cout<<"fibroblast differentiation"<<endl;                 
            //CELL APOPTOSIS
            while (chondrocytes_removed<chondrocytes_apoptosis)
            {
                //cout<<"apoptosis chondrocytes under fibroblast stimulus"<<endl;
                r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
                r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
                r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
                i=imin+r1;
                j=jmin+r2;
                k=kmin+r3;
                if (lattice_point_element[i][j][k]==elem+1)
                {                       
                    if (cells_dif[i][j][k]==4)
                    {
                        cells_dif[i][j][k]=0;
                        age_dif[i][j][k]=0;   
                        chondrocytes_removed=chondrocytes_removed+1;                    
                    }
                }
            }
                  
            //CELL DIFFERENTIATION
            // [DENTAL] apoptosis just above can remove the only guiding neighbour of an eligible MSC; cap the target at
            // the MSCs still eligible in the picking box, otherwise the loop below may never end [CORE] P.diff_cap
            if (P.diff_cap) cells_to_differentiate = std::min(cells_to_differentiate, count_eligible(cells_dif, age_dif, lattice_point_element, elem, imin, imax, jmin, jmax, kmin, kmax, age_mature_cell));
            while (cells_differentiated<cells_to_differentiate)
            {
                r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
                r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
                r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
                i=imin+r1;
                j=jmin+r2;
                k=kmin+r3;
                if (lattice_point_element[i][j][k]==elem+1)
                {
                    if (cells_dif[i][j][k]==1 && age_dif[i][j][k]>=age_mature_cell && (Neighbour_presence(cells_dif, i,j,k,i,j,k) || vasc_guides(i,j,k)) && vasc_ok(i,j,k))
                    {
                        cells_dif[i][j][k]=5;
                        age_dif[i][j][k]=1;
                        cells_differentiated=cells_differentiated+1;
                    }                                        
                }
            }
			fibro_diff+=cells_differentiated;
        }//end stimulus fibrous tissue
        
        /*********************************************************************************************************
                                             CHONDROCYTES         
        **********************************************************************************************************/
          
        if (stimulus_dif[elem]==4)
        {
            //cout<<"cartilage differentiation"<<endl;
            //CELL APOPTOSIS
            while (fibroblasts_removed<fibroblasts_apoptosis)
            {
                //cout<<"apoptosis fibroblasts under cartilage stimulus"<<endl;
                r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
                r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
                r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
                i=imin+r1;
                j=jmin+r2;
                k=kmin+r3;
                if (lattice_point_element[i][j][k]==elem+1)
                {
                    if (cells_dif[i][j][k]==5)
                    {
                        cells_dif[i][j][k]=0;
                        age_dif[i][j][k]=0;   
                        fibroblasts_removed=fibroblasts_removed+1;                    
                    }
                }
            }
                  
            //CELL DIFFERENTIATION
            // [DENTAL] apoptosis just above can remove the only guiding neighbour of an eligible MSC; cap the target at
            // the MSCs still eligible in the picking box, otherwise the loop below may never end [CORE] P.diff_cap
            if (P.diff_cap) cells_to_differentiate = std::min(cells_to_differentiate, count_eligible(cells_dif, age_dif, lattice_point_element, elem, imin, imax, jmin, jmax, kmin, kmax, age_mature_cell));
            while (cells_differentiated<cells_to_differentiate)
            {
                //cout<<"cartilage differentiation"<<endl;
                r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
                r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
                r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
                i=imin+r1;
                j=jmin+r2;
                k=kmin+r3;
                if (lattice_point_element[i][j][k]==elem+1)
                {
                    if (cells_dif[i][j][k]==1 && age_dif[i][j][k]>=age_mature_cell && (Neighbour_presence(cells_dif, i,j,k,i,j,k) || vasc_guides(i,j,k)) && vasc_ok(i,j,k))
                    {
                        cells_dif[i][j][k]=4;
                        age_dif[i][j][k]=1;
                        cells_differentiated=cells_differentiated+1;
                    }                                     
                }
            }
			chondro_diff+=cells_differentiated;
                                  
        } //end stimulus chondrocyte
                 
        /*********************************************************************************************************
                                             MATURE BONE         
        **********************************************************************************************************/                  
        if (stimulus_dif[elem]==2)
        {
            //cout<<"mature bone differentiation"<<endl;                    
            //CELL APOPTOSIS
            while (fibroblasts_removed<fibroblasts_apoptosis)
            {
                       
                //cout<<"fibroblast apoptosis under mature bone stimulus"<<endl;                    
                r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
                r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
                r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
                i=imin+r1;
                j=jmin+r2;
                k=kmin+r3;
                if (lattice_point_element[i][j][k]==elem+1)
                {
                    if (cells_dif[i][j][k]==5)
                    {
                        cells_dif[i][j][k]=0;
                        age_dif[i][j][k]=0;   
                        fibroblasts_removed=fibroblasts_removed+1;                    
                    }                                         
                }
            }

            while (chondrocytes_removed<chondrocytes_apoptosis)
            {
                //cout<<"chondrocytes apoptosis under mature bone stimulus"<<endl; 
                r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
                r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
                r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
                i=imin+r1;
                j=jmin+r2;
                k=kmin+r3;
                if (lattice_point_element[i][j][k]==elem+1)
                {
                    if (cells_dif[i][j][k]==4)
                    {
                        cells_dif[i][j][k]=0;
                        age_dif[i][j][k]=0;
                        chondrocytes_removed=chondrocytes_removed+1;                    
                    }                                             
                }
            }        
     
            //CELL DIFFERENTIATION
            if (P.o2_osteo_gate || P.o2_chondro) { // [SIG] O2 couplings: hypoxic MSCs to cartilage, osteogenesis gated by O2
                int to_bone = 0, to_cart = 0;
                Sig_bone_differentiation(cells_dif, age_dif, lattice_point_element, elem, imin, imax, jmin, jmax, kmin, kmax, age_mature_cell, diff_rate, to_bone, to_cart);
                osteo_diff += to_bone; chondro_diff += to_cart;
            } else {
            // [DENTAL] apoptosis just above can remove the only guiding neighbour of an eligible MSC; cap the target at
            // the MSCs still eligible in the picking box, otherwise the loop below may never end [CORE] P.diff_cap
            if (P.diff_cap) cells_to_differentiate = std::min(cells_to_differentiate, count_eligible(cells_dif, age_dif, lattice_point_element, elem, imin, imax, jmin, jmax, kmin, kmax, age_mature_cell));
            while (cells_differentiated<cells_to_differentiate)
            {
                r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
                r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
                r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
                i=imin+r1;
                j=jmin+r2;
                k=kmin+r3;
                if (lattice_point_element[i][j][k]==elem+1)
                {
                    if (cells_dif[i][j][k]==1 && age_dif[i][j][k]>=age_mature_cell && (Neighbour_presence(cells_dif, i,j,k,i,j,k) || vasc_guides(i,j,k)) && vasc_ok(i,j,k))
                    {
                        cells_dif[i][j][k]=2;
                        age_dif[i][j][k]=1;
                        cells_differentiated=cells_differentiated+1;
                    }
                }// end if         
            }
			osteo_diff+=cells_differentiated;			
            } // [SIG]
        } //end stimulus mature osteoblasts

        /*********************************************************************************************************
                                             BONE RESORPTION      
        **********************************************************************************************************/        
        if (stimulus_dif[elem]==1)
        {
                //CELL APOPTOSIS
            //cout<<"bone resorption"<<endl;

            while (fibroblasts_removed<fibroblasts_apoptosis)
            {
	            r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
                r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
                r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
            	i=imin+r1;
                j=jmin+r2;
                k=kmin+r3;
                if (lattice_point_element[i][j][k]==elem+1)
                {
                    if (cells_dif[i][j][k]==5)
                    {
                        cells_dif[i][j][k]=0;
                        age_dif[i][j][k]=0;   
                        fibroblasts_removed=fibroblasts_removed+1;                    
                    }                                      
                }
            }
              
            while (chondrocytes_removed<chondrocytes_apoptosis)
            {
            	//cout<<"apoptosis chondrocytes under fibroblast stimulus"<<endl;
	            r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
                r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
                r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
                i=imin+r1;
                j=jmin+r2;
                k=kmin+r3;
                if (lattice_point_element[i][j][k]==elem+1)
                {                       
                    if (cells_dif[i][j][k]==4)
                    {
                        cells_dif[i][j][k]=0;
                        age_dif[i][j][k]=0;   
                        chondrocytes_removed=chondrocytes_removed+1;                    
                    }
                }
            }

            while (mature_osteoblasts_removed<mature_osteoblasts_apoptosis)
            {
	            r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
                r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
                r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
                i=imin+r1;
                j=jmin+r2;
                k=kmin+r3;
                if (lattice_point_element[i][j][k]==elem+1)
                {
                    if (cells_dif[i][j][k]==2)
                    {
                        cells_dif[i][j][k]=0;
                        age_dif[i][j][k]=0;   
                        mature_osteoblasts_removed=mature_osteoblasts_removed+1;                    
                    } 
                }
        	} 
        }//end for bone resorption
	        // system("PAUSE");
        /*********************************************************************************************************
            [DENTAL] WOVEN-BONE REMODELLING: from P.remodel_day, osteoblasts are removed at P.remodel_rate per day
            (P.remodel_rate2 from P.remodel_day2) in
            elements that are not under the resorption stimulus (which already removes them at 0.16). The freed
            point is a marrow / vascular space (empty), which cells may occupy again. It acts after the element's
            differentiation, so that it cannot change the eligible MSCs while they are being picked.
        **********************************************************************************************************/
        if (P.remodel_rate > 0 && t >= P.remodel_day && stimulus_dif[elem] != 1)
        {
            // [DENTAL] two phases: remodel_rate from remodel_day, remodel_rate2 from remodel_day2 (biological days)
            const int to_remove = sg_count(mature_osteoblasts, t >= P.remodel_day2 ? P.remodel_rate2 : P.remodel_rate);
            int removed = 0;
            while (removed < to_remove)
            {
                i=imin+nrand(imax-imin+1);
                j=jmin+nrand(jmax-jmin+1);
                k=kmin+nrand(kmax-kmin+1);
                if (lattice_point_element[i][j][k]==elem+1 && cells_dif[i][j][k]==2)
                {
                    cells_dif[i][j][k]=0;
                    age_dif[i][j][k]=0;
                    removed++;
                }
            }
            remodelled += removed;
        }

        /*********************************************************************************************************
            [L2A] WOVEN-BONE TURNOVER, MARROW AND A BONE SET POINT (P.turnover_mode 1; off by default, so nothing
            here runs and the random stream is untouched). From P.turnover_day (biological), P.woven_turnover of the
            element's woven-bone points (code 2) turn over each day: P.lamellar_frac of them become lamellar bone
            (15), the rest marrow (16). Marrow is stable (occupied, not guiding) unless P.marrow_refill frees it.
            Set point: where the element's bone share (woven + lamellar) exceeds P.bone_setpoint, bone is resorbed
            to marrow at P.setpoint_rate x the relative excess; with P.mechanostat and FE, only where the element's
            |e_min| is below P.mech_lazy_low (disuse), elsewhere bone is maintained.
        **********************************************************************************************************/
        if (P.turnover_mode && t >= P.turnover_day && stimulus_dif[elem] != 1)
        {
            vector<Point> wov, lam, mar;
            long nsock = 0;
            for (i=imin;i<imax;i++) for (j=jmin;j<jmax;j++) for (k=kmin;k<kmax;k++) {
                if (lattice_point_element[i][j][k]!=elem+1) continue;
                const char c = cells_dif[i][j][k];
                if (is_socket_point(c)) nsock++;
                if (c==2) wov.push_back({i,j,k});
                else if (c==LATTICE_LAMELLAR) lam.push_back({i,j,k});
                else if (c==LATTICE_MARROW) mar.push_back({i,j,k});
            }
            std::shuffle(wov.begin(), wov.end(), rng());
            std::shuffle(lam.begin(), lam.end(), rng());
            std::shuffle(mar.begin(), mar.end(), rng());
            std::uniform_real_distribution<double> u01(0.0, 1.0);
            const int nw = sg_count((int)wov.size(), P.woven_turnover);
            size_t wleft = wov.size();
            for (int q = 0; q < nw; q++) {
                const Point& p = wov[wleft - 1 - q];
                const bool lamellar = u01(rng()) < P.lamellar_frac;
                cells_dif[p.x][p.y][p.z] = lamellar ? LATTICE_LAMELLAR : LATTICE_MARROW;
                age_dif[p.x][p.y][p.z] = 0;
                if (lamellar) lam.push_back(p); else mar.push_back(p);
            }
            wleft -= nw;
            double sp = P.bone_setpoint;
            if (P.mechanostat && !P.force_stimulus && elem_abs_minE(elem) >= P.mech_lazy_low) sp = 1.0;
            if (sp < 1.0 && nsock > 0) {
                const double bf = double(wleft + lam.size()) / nsock;
                if (bf > sp) {
                    const double rate = std::min(1.0, P.setpoint_rate * (bf - sp) / bf);
                    const int nl = sg_count((int)lam.size(), rate), nw2 = sg_count((int)wleft, rate);
                    for (int q = 0; q < nl; q++) { const Point& p = lam[q]; cells_dif[p.x][p.y][p.z] = LATTICE_MARROW; age_dif[p.x][p.y][p.z] = 0; }
                    for (int q = 0; q < nw2; q++) { const Point& p = wov[q]; cells_dif[p.x][p.y][p.z] = LATTICE_MARROW; age_dif[p.x][p.y][p.z] = 0; }
                }
            }
            if (P.marrow_refill > 0) {
                const int nr = sg_count((int)mar.size(), P.marrow_refill);
                for (int q = 0; q < nr; q++) { const Point& p = mar[q]; if (cells_dif[p.x][p.y][p.z]==LATTICE_MARROW) { cells_dif[p.x][p.y][p.z] = 0; age_dif[p.x][p.y][p.z] = 0; } }
            }
            remodelled += nw;
        }

    }// end for element
	
	// Write differentiation info to a file
    ofstream myfile;
	myfile.open("differentiation.txt", ios::app); // total number of MSCs, how many should differentiation, then differentiation in following order: osteoblasts, chondrocytes, fibroblasts
	myfile << MSCs << " " << to_diff << " " << osteo_diff << " " << chondro_diff << " " << fibro_diff;
	if (P.model == MODEL_DENTAL) myfile << " " << remodelled; // [DENTAL] + remodelled (the long-bone file keeps 5 columns)
	myfile << endl;
	myfile.close();
} 
