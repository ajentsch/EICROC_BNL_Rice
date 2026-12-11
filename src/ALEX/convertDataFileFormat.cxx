#include<iostream>
#include<stdio.h>
#include<fstream>
#include<string>
#include<sstream>
#include<string.h>

/**********

5  0 15 0  88   0 0
5  0 15 1  96   0 0
5  0 15 2 112   0 0
5  0 15 3 147 341 0
5  0 15 4 188   0 0
5  0 15 5 146   0 1
5  0 15 6 102   0 0
5  0 15 7 104   0 0

********/

using namespace std;

//void convertDataFileFormat(TString inputFileName = "./chargeScanData_board_A1/", bool inputIsTonkoFormat = true, int mode = 0x020){
int main(int argc, char *argv[]){

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <filename>\n", argv[0]);
        return 1;
    }

    char inputFileName[256];
    sprintf(inputFileName, argv[1]);

    // Open the file specified in argv[1]
    FILE *file = fopen(argv[1], "r");
    if (file == NULL) {
        perror("Error opening file");
        return 1;
    }
	
    //char inputFileName[256];
    // sprintf(inputFileName, "./output_EICROC0/thresholdCorrScanData/");

	//int vth_start      = 350;
    //int vth_step_size  = 1;
    //int N_vth_steps    = 1;

    //int q_start      = 20;
    //int q_step_size  = 1;
    //int N_q_steps    = 1;

    //int vth_corr_start     = 0;
    //int vth_corr_step_size = 1;
    //int N_vth_corr_steps   = 127;

    //int vref_corr_start     = 65;
    //int vref_corr_step_size = 1;
    //int N_vref_corr_steps   = 1;

	/*
    if( (mode & 0x010) == 0x010){ //threshold global scan

		inputFileName = "./thresholdScanData_board_A1/";

        q_start      = 35;
        q_step_size  = 1;
        N_q_steps    = 1;

        vth_corr_start     = 0;
        vth_corr_step_size = 1;
        N_vth_corr_steps   = 1;

        vref_corr_start     = 25;
        vref_corr_step_size = 1;
        N_vref_corr_steps   = 1;
    }
    if( (mode & 0x020) == 0x020){ //charge scan

		inputFileName = "./chargeScanData_board_A1/";

        vth_start      = 300;
        vth_step_size  = 1;
        N_vth_steps    = 1;

        printf("Running a charge scan from Q = %d to Q = %d with VTh = %d\n", q_start, q_start+(q_step_size*N_q_steps), vth_start);

        vth_corr_start     = 0;
        vth_corr_step_size = 1;
        N_vth_corr_steps   = 1;

        vref_corr_start     = 70;
        vref_corr_step_size = 1;
        N_vref_corr_steps   = 1;
    }
	*/


	//for(int vth  = vth_start; vth < vth_start+(vth_step_size*N_vth_steps); vth+=vth_step_size){
        //for(int qinj = q_start; qinj < q_start+(q_step_size*N_q_steps); qinj+=q_step_size){
            //for(int vthcor = vth_corr_start; vthcor < vth_corr_start+(vth_corr_step_size*N_vth_corr_steps); vthcor+=vth_corr_step_size){
            	//for(int vrefcor = vref_corr_start; vrefcor < vref_corr_start+(vref_corr_step_size*N_vref_corr_steps); vrefcor+=vref_corr_step_size){

					char actualFileName[256];
					char outputFileName[256];

					//sprintf(actualFileName, "%svth_global_%d_q_inj_%d_vthcor_%d_vrefcor_%d.tonko", inputFileName, vth, qinj, vthcor, vrefcor);		
					//sprintf(outputFileName, "%svth_global_%d_q_inj_%d_vthcor_%d_vrefcor_%d.csv", inputFileName, vth, qinj, vthcor, vrefcor);

                    sprintf(actualFileName, "%s", inputFileName);
                    sprintf(outputFileName, "%s.csv", inputFileName);

                    printf("Input file: %s\n", actualFileName);


                    // Open the file specified in argv[1]
                    FILE *ifile = fopen(actualFileName, "r");
                    if (ifile == NULL) {
                        perror("Error opening file");
                        return 1;
                    }

                    // Find the last occurrence of '/'
                    char * last_slash = strrchr(actualFileName, '/');
                    //char * period_file_extension = strrchr(actualFileName, '.');

                    size_t length = (last_slash - actualFileName) + 1;
                    char dir_path[256];
                    // Copy the substring and null-terminate it
                    strncpy(dir_path, actualFileName, length);
                    dir_path[length] = '\0';

                    printf("%s\n", dir_path);

                    char file_name_with_extension[256];
                    sprintf(file_name_with_extension, last_slash + 1);

                    char * period_file_extension = strrchr(file_name_with_extension, '.');

                    length = (period_file_extension - file_name_with_extension); 
                    char filename_no_path_or_extension[256];                    
                    strncpy(filename_no_path_or_extension, file_name_with_extension, length);
                    filename_no_path_or_extension[length] = '\0';                

                    printf("%s\n", filename_no_path_or_extension);

                    sprintf(outputFileName, "%scsv_output/%s.csv", dir_path, filename_no_path_or_extension);

                    printf("Output file: %s\n", outputFileName);

					FILE* outputFile = fopen(outputFileName, "w");

					string line;
                    char buffer[256];
                    
					//while(getline(ifile, line)){
                    while (fgets(buffer, sizeof(buffer), ifile) != NULL) {
                        
                        line = buffer;

						stringstream streamToStoreLine;

						streamToStoreLine << line;

						int eventNumber, pixelColumn, pixelRow, timeSample, ADC, TDC, hitBit;

		
						streamToStoreLine >> eventNumber >> pixelColumn >> pixelRow >> timeSample >> ADC >> TDC >> hitBit;

						if(timeSample == 0)                  { fprintf(outputFile, "%06d;%d;%d;%d;", eventNumber, TDC, ADC, hitBit); }
						if(timeSample > 0 && timeSample < 7) { fprintf(outputFile, "%d;%d;%d;", TDC, ADC, hitBit); }
						if(timeSample == 7)                  { fprintf(outputFile, "%d;%d;%d\n", TDC, ADC, hitBit); }
					}

					fclose(ifile);
					fclose(outputFile);
				//}
			//}
		//}
	//}


	return 0;


}
