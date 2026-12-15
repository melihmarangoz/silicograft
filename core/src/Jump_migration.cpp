// Modified by Melih Marangoz in 2026 for the dental socket model and the shared core (changes marked [DENTAL] and
// [CORE]; see NOTICE).
#include <iostream>
#include <fstream>
#include <cstdlib>
#include <cmath>
#include "header.h"

using namespace std;

// [DENTAL] Migration guidance. Upstream: the destination needs a guiding neighbour (Neighbour_presence).
// From iteration P.matrix_day on, the clot has turned into provisional matrix and a free socket point is a
// substrate in itself, so MSCs may also move into it without a guiding neighbour. Differentiation still needs
// a guiding neighbour (Cell_differentiation uses Neighbour_presence directly).
static bool Migration_guided(char cells[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter,
	int i_source, int j_source, int k_source, int i_dest, int j_dest, int k_dest)
{
	if (P.matrix_day >= 0 && iter >= P.matrix_day && lpe[i_dest][j_dest][k_dest] != 0) return true;
	return Neighbour_presence(cells, i_source, j_source, k_source, i_dest, j_dest, k_dest);
}

int Jump_migration(char cell_jump[LATTICE_X][LATTICE_Y][LATTICE_Z],int i_jump, int j_jump, int k_jump,short age_jump[LATTICE_X][LATTICE_Y][LATTICE_Z], 
	int cell_number, int lattice_points_element[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
    int position_occupied;
    int positioned;
    int possibilities[6];
    int r,r1;
   
    position_occupied=0;
    positioned=0;
   
    const int number_jumps=P.msc_jumps;  // velocity = 30 micrometers/hour [LEARN] runtime (upstream 7)
	int jumps=0;
    int distance;
    distance=0;
    
    const int i0 = i_jump;
    const int j0 = j_jump;
    const int k0 = k_jump;
   
    while  (jumps<number_jumps && position_occupied<6)
    {
        position_occupied=0;
        positioned=0;  
        possibilities[0]=0;
        possibilities[1]=1;
        possibilities[2]=2;
        possibilities[3]=3;
        possibilities[4]=4;
        possibilities[5]=5;    
        //cout<<"jump: "<<jumps<<endl;
        //cout<<"i_jump,j_jump,k_jump: "<<i_jump<<" ,"<<j_jump<<" ,"<<k_jump<<endl;
      
        while (positioned==0 && position_occupied<6)
        {
            r=nrand(6);
            r1=possibilities[r];
            if (r1!=999)
            {
                if (r1==0)  //move +x
                {
                    if (i_jump==LATTICE_X-1 || cell_jump[i_jump+1][j_jump][k_jump]!=0 
						|| !Migration_guided(cell_jump, lattice_points_element, iter, i_jump, j_jump, k_jump, i_jump+1, j_jump, k_jump)) // add check for neighbours in the migration process
                    {
                        position_occupied=position_occupied+1;
                        possibilities[r]=999;
                    }
                    else
                    {
                        cell_jump[i_jump+1][j_jump][k_jump]=cell_number+5;
                        cell_jump[i_jump][j_jump][k_jump]=0;
                        age_jump[i_jump+1][j_jump][k_jump]=age_jump[i_jump][j_jump][k_jump];
                        age_jump[i_jump][j_jump][k_jump]=0;
                        positioned=1;
                        jumps=jumps+1;
                        i_jump=i_jump+1;
                    }
                }
                else
                if (r1==1) //move -x
                {
                    if (i_jump==0 || cell_jump[i_jump-1][j_jump][k_jump]!=0
						|| !Migration_guided(cell_jump, lattice_points_element, iter, i_jump, j_jump, k_jump, i_jump-1, j_jump, k_jump)) // add check for neighbours in the migration process                    
                    {
                        position_occupied=position_occupied+1;
                        possibilities[r]=999;
                    }
                    else
                    {
                        cell_jump[i_jump-1][j_jump][k_jump]=cell_number+5;
                        cell_jump[i_jump][j_jump][k_jump]=0;
                        age_jump[i_jump-1][j_jump][k_jump]=age_jump[i_jump][j_jump][k_jump];
                        age_jump[i_jump][j_jump][k_jump]=0;
                        positioned=1;
                        jumps=jumps+1;
                        i_jump=i_jump-1;
                    }                            
                }
                else 
                if (r1==2) //move +y
                {
                    if (j_jump==LATTICE_Y-1 || cell_jump[i_jump][j_jump+1][k_jump]!=0
                    	|| !Migration_guided(cell_jump, lattice_points_element, iter, i_jump, j_jump, k_jump, i_jump, j_jump+1, k_jump))
                    {
                        position_occupied=position_occupied+1;
                        possibilities[r]=999;
                    }
                    else
                    {
                        cell_jump[i_jump][j_jump+1][k_jump]=cell_number+5;
                        cell_jump[i_jump][j_jump][k_jump]=0;
                        age_jump[i_jump][j_jump+1][k_jump]=age_jump[i_jump][j_jump][k_jump];
                        age_jump[i_jump][j_jump][k_jump]=0;
                        positioned=1;
                        jumps=jumps+1;
                        j_jump=j_jump+1;
                    }                    
                }
                else 
                if (r1==3) //move -y
                {
                    if (j_jump==0 || cell_jump[i_jump][j_jump-1][k_jump]!=0
                    	|| !Migration_guided(cell_jump, lattice_points_element, iter, i_jump, j_jump, k_jump, i_jump, j_jump-1, k_jump))
                    {
                        position_occupied=position_occupied+1;
                        possibilities[r]=999;
                    }
                    else
                    {
                        cell_jump[i_jump][j_jump-1][k_jump]=cell_number+5;
                        cell_jump[i_jump][j_jump][k_jump]=0;
                        age_jump[i_jump][j_jump-1][k_jump]=age_jump[i_jump][j_jump][k_jump];
                        age_jump[i_jump][j_jump][k_jump]=0;
                        positioned=1;
                        jumps=jumps+1;
                        j_jump=j_jump-1;
                    }                    
                }
                else 
                if (r1==4) //move +z
                {
                    if (k_jump==LATTICE_Z-1 || cell_jump[i_jump][j_jump][k_jump+1]!=0
                    	|| !Migration_guided(cell_jump, lattice_points_element, iter, i_jump, j_jump, k_jump, i_jump, j_jump, k_jump+1))
                    {
                        position_occupied=position_occupied+1;
                        possibilities[r]=999;
                    }
                    else
                    {
                        cell_jump[i_jump][j_jump][k_jump+1]=cell_number+5;
                        cell_jump[i_jump][j_jump][k_jump]=0;
                        age_jump[i_jump][j_jump][k_jump+1]=age_jump[i_jump][j_jump][k_jump];
                        age_jump[i_jump][j_jump][k_jump]=0;
                        positioned=1;
                        jumps=jumps+1;
                        k_jump=k_jump+1;
                    }                     
                }
                else 
                if (r1==5) //move -z
                {
                    if (k_jump==0 || cell_jump[i_jump][j_jump][k_jump-1]!=0
                    	|| !Migration_guided(cell_jump, lattice_points_element, iter, i_jump, j_jump, k_jump, i_jump, j_jump, k_jump-1))
                    {
                        position_occupied=position_occupied+1;
                        possibilities[r]=999;
                    }
                    else
                    {
                        cell_jump[i_jump][j_jump][k_jump-1]=cell_number+5;
                        cell_jump[i_jump][j_jump][k_jump]=0;
                        age_jump[i_jump][j_jump][k_jump-1]=age_jump[i_jump][j_jump][k_jump];
                        age_jump[i_jump][j_jump][k_jump]=0;
                        positioned=1;
                        jumps=jumps+1;
                        k_jump=k_jump-1;
                    }                     
                }                          
            }
        }     
    }
    
    // If the cell is not anymore in the callus and not in the bone marrow, it is removed
    // [CORE] long bone: the marrow zone of upstream (LB_marrow_mobile). [DENTAL] no marrow zone in the socket model:
    // all free points lie inside socket elements, so this only guards against a cell leaving the socket.
    if (lattice_points_element[i_jump][j_jump][k_jump]==0 && !(P.model == MODEL_LONG_BONE && LB_marrow_mobile(i_jump, j_jump, k_jump))) {
    	cell_jump[i_jump][j_jump][k_jump] = 0;
    	age_jump[i_jump][j_jump][k_jump] = 0;
    	distance=-1; 
	}
	else {
		distance = abs(i_jump-i0) + abs(j_jump-j0) + abs(k_jump-k0);
	}
	
	return distance; // number of jumps actually taken by the cell

}
