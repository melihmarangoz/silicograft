// Modified by Melih Marangoz in 2026 for the dental socket model (changes marked [DENTAL]; see NOTICE).
// [CORE] Shared by both models: with the long-bone defaults (counting 2, late_factor 0.2, multipliers 1, no granules)
// every count equals upstream's int(n x rate).
#include <iostream>
#include <cstdlib>
#include <fstream>
#include <time.h>
#include <algorithm>
#include "header.h"

using namespace std;

void Cell_proliferation(char cells_prol[LATTICE_X][LATTICE_Y][LATTICE_Z], short age_prol[LATTICE_X][LATTICE_Y][LATTICE_Z],int element_local_min [NUMBER_ELEMS][3],
	int element_local_max[NUMBER_ELEMS][3],int lattice_point_element[LATTICE_X][LATTICE_Y][LATTICE_Z], char stimulus_prol[NUMBER_ELEMS], int iter)
{
    int elem, elem2;
    int imin,imax,jmin,jmax,kmin,kmax;
    float stimulus;
    int i,j,k;
    int MSCs,fibroblasts,chondrocytes,mature_osteoblasts;
    int MSCs_to_prol,fibroblasts_to_prol,chondrocytes_to_prol,mature_osteoblasts_to_prol;
    int MSC_proliferated, fibro_proliferated, chondro_proliferated, osteo_proliferated; // to store how may cells from each type actually proliferated
    int proliferated;
    int r1,r2,r3;
    int cell; // cell type
    MSC_proliferated=fibro_proliferated=chondro_proliferated=osteo_proliferated=0;
        
    // Shuffle the elements to look them over in a random way (should not have a big impact though)
    int* elements = new int[NUMBER_ELEMS];
    for (elem=0;elem<NUMBER_ELEMS;elem++){
    	elements[elem] = elem;
	}
	int temp;
	for(i=0; i<NUMBER_ELEMS-1; i++) {
		j = i+nrand(NUMBER_ELEMS-1-i);
		temp = elements[i];
		elements[i] = elements[j];
		elements[j] = temp;
	}
	
    for (elem2=0;elem2<NUMBER_ELEMS;elem2++) 
    {
//        cout << "Iter " << elem2 << endl;
		elem = elements[elem2];
//        cout << "Element " << elem << endl;
		
		const int t = iter - g_elem_start[elem]; // [DENTAL] the element's biological day
		if (P.tcp_delay_all && t < 0) continue;  // [DENTAL] cells of a delayed element wait
		long elem_points = 0, granule_points = 0; // [DENTAL]
		stimulus=stimulus_prol[elem];  
        imax=element_local_max[elem][0];
        imin=element_local_min[elem][0];
        jmax=element_local_max[elem][1];
        jmin=element_local_min[elem][1];
        kmax=element_local_max[elem][2];
        kmin=element_local_min[elem][2];
//        cout << "Stimulus " << stimulus << "; imin: " << imin << "; jmin: " << jmin << "; kmin: " << kmin << endl;

		MSCs=fibroblasts=chondrocytes=mature_osteoblasts=0;
		proliferated=0;
		
		for (i=imin;i<=imax;i++)
		{
			for (j=jmin;j<=jmax;j++)
			{
				for (k=kmin;k<=kmax;k++)
				{
					if (lattice_point_element[i][j][k]==elem+1)
					{
						if (is_socket_point(cells_prol[i][j][k])) elem_points++; // [DENTAL]
						if (cells_prol[i][j][k]==LATTICE_GRANULE) granule_points++;
						switch (cells_prol[i][j][k])
						{
							case 1:
								MSCs=MSCs+1;
								break;
							case 2:
								mature_osteoblasts=mature_osteoblasts+1;
								break;
							case 4:
								chondrocytes=chondrocytes+1;
								break;
							case 5:
								fibroblasts=fibroblasts+1;
								break;
						}
					}
				}
			}
		}
			// [DENTAL] early activity factor of a grafted element (1 otherwise)
			const double act = P.tcp_inhibit_prolif ? tcp_activity_factor(granule_points, elem_points, iter) : 1.0;
			double ob_rate = 0; // [SIG]
			const int tact = P.tcp_delay_activity ? std::max(t, 0) : iter; // [DENTAL] element's or real clock
			if (P.mc_activity || P.gf_activity) { // [STAGE C] the rates follow the element's macrophages, [STAGE D] or the repair factor (no window, no late factor)
				const double a = (P.gf_activity ? Sigd_activity(elem) : Sigc_activity(elem)) * act;
				MSCs_to_prol=sg_count(MSCs,std::min(1.0,0.6*P.rate_msc_prolif*a));
				fibroblasts_to_prol=sg_count(fibroblasts,0.55*a);
				chondrocytes_to_prol=sg_count(chondrocytes,0.20*a);
				ob_rate=std::min(1.0,0.3*P.rate_ob_prolif*a);
				mature_osteoblasts_to_prol=sg_count(mature_osteoblasts,ob_rate);
			}
			else if (tact < P.activity_days) { // [DENTAL] runtime (upstream ACTIVITY_MAX = 15)
				MSCs_to_prol=sg_count(MSCs,std::min(1.0,0.6*P.rate_msc_prolif*act)); // [DENTAL] [LEARN] multiplier
				fibroblasts_to_prol=sg_count(fibroblasts,0.55*act); // [DENTAL]
				chondrocytes_to_prol=sg_count(chondrocytes,0.20*act); // [DENTAL]
				ob_rate=std::min(1.0,0.3*P.rate_ob_prolif*act); // [SIG] kept for the O2 gate
				mature_osteoblasts_to_prol=sg_count(mature_osteoblasts,ob_rate); // [DENTAL] [LEARN]
			}
			else { // activity levels divided by 5 after 15 days [DENTAL] multiplied by P.late_factor (upstream 0.2)
				const double late = P.late_factor * (P.granule_fraction > 0 ? P.tcp_late_mult : 1.0) * act; // [DENTAL] TCP variant
				MSCs_to_prol=sg_count(MSCs,std::min(1.0,0.6*P.rate_msc_prolif*late)); // [DENTAL] [LEARN]
				fibroblasts_to_prol=sg_count(fibroblasts,0.55*late); // [DENTAL]
				chondrocytes_to_prol=sg_count(chondrocytes,0.20*late); // [DENTAL]
				ob_rate=std::min(1.0,0.3*P.rate_ob_prolif*late); // [SIG]
				mature_osteoblasts_to_prol=sg_count(mature_osteoblasts,ob_rate); // [DENTAL] [LEARN]
			}        
					 
			/******************************************
					 Proliferate MSCs
			******************************************/

			while (proliferated<MSCs_to_prol)
			{
			    r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
		        r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
		        r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
				i=imin+r1;
				j=jmin+r2;
				k=kmin+r3;
				
				if (lattice_point_element[i][j][k]==elem+1) // if still in same element
				{
					if (cells_prol[i][j][k]==1) // if it is an MSC here
					{
						cell=1;
						Cell_mitosis(cells_prol,i,j,k,cell,age_prol);                        
						proliferated=proliferated+1;
						//cout << "One cell proliferated!" << endl;               
					}
				}
				//cout << proliferated*(elem+1) << endl;
			}
	   
			MSC_proliferated += proliferated;
			proliferated=0;
			 
			/******************************************
				Proliferate fibroblasts 
			******************************************/
			if (stimulus==5)
			{
				while (proliferated<fibroblasts_to_prol)
				{
				    r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
			        r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
			        r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
					i=imin+r1;
					j=jmin+r2;
					k=kmin+r3;
					if (lattice_point_element[i][j][k]==elem+1)
					{
						if (cells_prol[i][j][k]==5)
						{
							cell=5;
							Cell_mitosis(cells_prol,i,j,k,cell,age_prol);                        
							proliferated=proliferated+1;                   
						}
					}
				}		  
			}

			fibro_proliferated += proliferated;
			proliferated=0;         

			/******************************************
				Proliferate chondrocytes
			******************************************/
			if (stimulus==4)
			{
				while (proliferated<chondrocytes_to_prol)
				{
				    r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
			        r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
			        r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
					i=imin+r1;
					j=jmin+r2;
					k=kmin+r3;
					  
					if (lattice_point_element[i][j][k]==elem+1)
					{
						if (cells_prol[i][j][k]==4)
						{
							cell=4;
							Cell_mitosis(cells_prol,i,j,k,cell,age_prol);                        
							proliferated=proliferated+1;                   
						}
					}
				}						 
			}     
			 
			chondro_proliferated += proliferated;
			proliferated=0; 
			 
			/******************************************
				Proliferate mature osteoblasts
			******************************************/
			if (stimulus==2 && P.o2_osteo_gate) // [SIG] O2 gate: rate x mean osteogenic factor, weighted picks
				proliferated = Sig_osteoblast_proliferation(cells_prol, age_prol, lattice_point_element, elem, imin, imax, jmin, jmax, kmin, kmax, ob_rate);
			else if (stimulus==2)
			{
				while (proliferated<mature_osteoblasts_to_prol)
				{
				    r1=nrand(imax-imin+1); //r1=rand()%(imax-imin+1);
			        r2=nrand(jmax-jmin+1); //r2=rand()%(jmax-jmin+1);
			        r3=nrand(kmax-kmin+1); //r3=rand()%(kmax-kmin+1);
					i=imin+r1;
					j=jmin+r2;
					k=kmin+r3;
					if (lattice_point_element[i][j][k]==elem+1)
					{
						if (cells_prol[i][j][k]==2)
						{
							cell=2;
							Cell_mitosis(cells_prol,i,j,k,cell,age_prol);                        
							proliferated=proliferated+1;                   
						}
					}
				}
			}     
			osteo_proliferated += proliferated;
    }// end for element
     

    //Change all the new cells to cell number  
    for (i=0;i<LATTICE_X;i++)
    {
        for (j=0;j<LATTICE_Y;j++)
        {
            for(k=0;k<LATTICE_Z;k++)
            {
                switch (cells_prol[i][j][k])
                {
                    case 6:
                        cells_prol[i][j][k]=1;
                        break;
                    case 7:
                        cells_prol[i][j][k]=2;
                        break;
                    case 8:
                        cells_prol[i][j][k]=3;
                        break;
                    case 9:
                        cells_prol[i][j][k]=4;
                        break;
                    case 10:
                        cells_prol[i][j][k]=5;
                        break;
                }
            }
        }
    }

    // Write proliferation info to a file
    ofstream myfile;
	myfile.open("proliferation.txt", ios::app); // in following order: MSCs, osteoblasts, chondrocytes, fibroblasts
	myfile << MSC_proliferated << " " << osteo_proliferated << " " << chondro_proliferated << " " << fibro_proliferated << endl;
	myfile.close();
    
}
