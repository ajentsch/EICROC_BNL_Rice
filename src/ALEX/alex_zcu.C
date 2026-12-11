#include <stdio.h>
#include <sys/types.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>

#include <LOG/rtsLog.h>

// Tonko: not needed
//#include <ZCU106/zcu106.h>

// Tonko: added for the new style
#include <AXAU/eicroc_c.h>

// Tonko: added static so it doesn't polute the main exec
static int rewriteLocalRegisters(eicroc_c *eic);
static int i2cWrite_with_error_handling(eicroc_c *eic, int reg, int val);

// Tonko: example on how to shorten the various calls for quicker typing
static eicroc_c *eee ;
static u_short i2c_wr(u_short reg, u_char val)
{
	return eee->i2c_wr(reg,val) ;
}
static u_short i2c_rd(u_short reg)
{
	return eee->i2c_rd(reg) ;
}

int alex_zcu106(eicroc_c *eic)
{

    /// need to add functionality to handle ASIC calibrations (read them in)
    /// and to apply the calibrations and adjust the output file naming appropriately

	eee = eic ;	// move to globally visible static...


    bool applyCalibrations = true;
    
    char chip_serial_ID[256];
    sprintf(chip_serial_ID, "B2");

	int asic_type = eic->asic_type ;
//	int run_type = eic->run_type ;
	int num_events = eic->num_events ;
	int mode = eic->mode ;

    //int vth_corr_16_channel[16]  = {-100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100};
    //int vref_corr_16_channel[16] = {-100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100, -100};

    int vth_corr_16_channel[16]  = {0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0};
    int vref_corr_16_channel[16] = {65,65,65,65, 65,65,65,65, 65,65,65,65, 65,65,65,65}; 

	LOG(INFO,"alex_zcu106: mode 0x%X  with ASIC type %d",mode, asic_type) ;

	// do stuff depending on mode&0xFF

	// e.g. open my local .py
	if(asic_type == 0 ){ eic->open_py("alex.py") ; }
    else if(asic_type == 1){ 
        LOG(INFO, "Setting config file to use in alex_zcu --> %s", eic->config_fname);
        eic->open_py(eic->config_fname); 
    }
	else if(asic_type == 10){ 
        eic->open_py("/home/petalinux/configFiles/eicroc0_global_reg_defaults.py") ; 
        if(applyCalibrations == true){
    
            LOG(INFO, "Calibration flag set, using calibration tables for ASIC...");       
     
            char calib_filename[256];
            char line[256];           
 
            sprintf(calib_filename, "/home/petalinux/calibrationFiles/EICROC0/vth_corr_calibration_eicroc0_%s.calib", chip_serial_ID);
    
            FILE *vth_corr_calib_file = fopen(calib_filename, "r");


            if(vth_corr_calib_file == NULL){
                LOG(INFO, "vth calibration file not found, running with no calibration...");
            }
            else{
                int channel = 0;
                while (fgets(line, sizeof(line), vth_corr_calib_file) != NULL) {

                    int num = atoi(line);
                    LOG(INFO, "Vth_corr trim value for pixel %d is %d\n", channel, num);
                    vth_corr_16_channel[channel] = num; //set calibration number to internal array
                    channel++;
                }
                fclose(vth_corr_calib_file);
            }

            

            sprintf(calib_filename, "/home/petalinux/calibrationFiles/EICROC0/vref_corr_calibration_eicroc0_%s.calib", chip_serial_ID);

            FILE *vref_corr_calib_file = fopen(calib_filename, "r");


            if(vref_corr_calib_file == NULL){
                LOG(INFO, "vth calibration file not found, running with no calibration...");
            }
            else{
                int channel = 0;
                while (fgets(line, sizeof(line), vref_corr_calib_file) != NULL) {
                    
                    int num = atoi(line);
                    LOG(INFO, "Vref_corr trim value for pixel %d is %d\n", channel, num);
                    vref_corr_16_channel[channel] = num; //set calibration number to internal array 
                    channel++;
                }
                fclose(vref_corr_calib_file);
            }

        }//apply calibrations flag END

    }
	else{
		LOG(ERR, "Bad ASIC type used...exiting...");
		return 0;
	}

	int current_reg_DAC_pulser = 0;
	int current_reg_MSB_Vth    = 0;
	

	// apply it
	for(int i=0;i<eic->i2c_reg_cou;i++) {
		LOG(INFO, "Looping over Alex Regi assignments...%02X --> %02X", eic->i2c_regs[i].reg, eic->i2c_regs[i].val);

        i2cWrite_with_error_handling(eic, eic->i2c_regs[i].reg, eic->i2c_regs[i].val);

        //int retVal = eic->i2c_wr(eic->i2c_regs[i].reg, eic->i2c_regs[i].val) ;
        //while(retVal != 0){ retVal = retryFailedI2CReadWrite(eic, eic->i2c_regs[i].reg, eic->i2c_regs[i].val); }

        //    LOG(INFO, "attempting to rewrite reg 0x%X...", eic->i2c_regs[i].reg);
        //    retVal = eic->i2c_wr(eic->i2c_regs[i].reg, eic->i2c_regs[i].val);
        //    if(retVal != 0){ LOG(INFO, "failed...trying again..."); }
        //    else LOG(INFO, "Rewrite succeeded!!");
        //}        

		eic->i2c_rd(eic->i2c_regs[i].reg);
		
		if(eic->i2c_regs[i].reg == 0x400B){ current_reg_MSB_Vth = eic->i2c_regs[i].val; }
		if(eic->i2c_regs[i].reg == 0x400C){ current_reg_DAC_pulser = eic->i2c_regs[i].val; }

		if(eic->i2c_regs[i].reg == 0x20B){ current_reg_MSB_Vth = eic->i2c_regs[i].val; }
		if(eic->i2c_regs[i].reg == 0x20C){ current_reg_DAC_pulser = eic->i2c_regs[i].val; }
	}

	// apply local defaults
	//eic->i2c_wr(0x0001,0x80) ;	// 7bits disc threshold
	//eic->i2c_wr(0x0002,0x00) ;	// vref 
	//eic->i2c_wr(0x0003,0x94) ;	// on_ctest?
	//eic->i2c_wr(0x0004,0x29) ;	// no idea... EICROC1 was 0x01
	//eic->i2c_wr(0x0005,0x00) ;	// no idea... EICROC1 was 0x20

	//eic_clib.write_asic_indirect_reg(0x400A, 0b00000000) # vth 7:0
	//eic_clib.write_asic_indirect_reg(0x400B, 0b00000001) # bias PA + vth 9:8
	//eic_clib.write_asic_indirect_reg(0x400C, 0b11100000) # refs + charge dacbpulser

    /////add this to zcu mode number

    int vth_start      = 0; //
    int vth_step_size  = 1; 
    int N_vth_steps    = 500; 

    int q_start      = 0;
    int q_step_size  = 1;
    int N_q_steps    = 63;

    int vth_corr_start     = 0;
    int vth_corr_step_size = 1;
    int N_vth_corr_steps   = 127;

    int vref_corr_start     = 0;
    int vref_corr_step_size = 1;
    int N_vref_corr_steps   = 127;

    char outputFolderName[256];
    char asicFolder[256];    
 
    //default folder name in case an option is not specified   
    sprintf(outputFolderName,"./alexData/");


    if( mode == 0x210){ //threshold global scan
        
        q_start      = 20;
        q_step_size  = 1;   
        N_q_steps    = 1;

        vth_corr_start     = 0;
        vth_corr_step_size = 1;
        N_vth_corr_steps   = 1;

        vref_corr_start     = 65;
        vref_corr_step_size = 1;
        N_vref_corr_steps   = 1;
    
        if(applyCalibrations == true){

            //Set numbers so the loop doesn't needlessly re-run everything
            vth_corr_start     = 0;
            vth_corr_step_size = 1;
            N_vth_corr_steps   = 1;

            vref_corr_start     = 0;
            vref_corr_step_size = 1;
            N_vref_corr_steps   = 1;

        }



        if(asic_type ==  0){ sprintf(asicFolder, "output_EICROC0A");}
        if(asic_type == 10){ sprintf(asicFolder, "output_EICROC0");}
        if(applyCalibrations == true) { sprintf(outputFolderName, "./%s/thresholdScanData_calibrated/", asicFolder); }
        else sprintf(outputFolderName,"./%s/thresholdScanData/", asicFolder);
    }
    if( mode == 0x220){ //charge scan

        vth_start      = 200;
        vth_step_size  = 1;
        N_vth_steps    = 1;

        LOG(INFO, "Running a charge scan from Q = %d to Q = %d with VTh = %d", q_start, q_start+(q_step_size*N_q_steps), vth_start);

        vth_corr_start     = 0;
        vth_corr_step_size = 1;
        N_vth_corr_steps   = 1;

        vref_corr_start     = 90;
        vref_corr_step_size = 1;
        N_vref_corr_steps   = 1;

        if(applyCalibrations == true){

            //Set numbers so the loop doesn't needlessly re-run everything
            vth_corr_start     = 0;
            vth_corr_step_size = 1;
            N_vth_corr_steps   = 1;

            vref_corr_start     = 0;
            vref_corr_step_size = 1;
            N_vref_corr_steps   = 1;

        }


        if(asic_type ==  0){ sprintf(asicFolder, "output_EICROC0A");}
        if(asic_type == 10){ sprintf(asicFolder, "output_EICROC0");}
        sprintf(outputFolderName,"/home/ajentsch/EICROC_BNL_Rice/src/ALEX/%s/chargeScanData/", asicFolder);
    }
    if( mode == 0x230){ //threshold correction scan

        vth_start      = 350;
        vth_step_size  = 1;
        N_vth_steps    = 1;

        q_start      = 20;
        q_step_size  = 1;
        N_q_steps    = 1;

        vref_corr_start     = 65;
        vref_corr_step_size = 1;
        N_vref_corr_steps   = 1;

        LOG(INFO, "Running a Vth_corr scan from Vth_corr = %d to Vth_corr = %d with VTh = %d and Q = %d", vth_corr_start, vth_corr_start+(vth_corr_step_size*N_vth_corr_steps),  vth_start, q_start);

        if(applyCalibrations == true){

            //Set numbers so the loop doesn't needlessly re-run everything
            vth_corr_start     = 0;
            vth_corr_step_size = 1;
            N_vth_corr_steps   = 1;

            vref_corr_start     = 0;
            vref_corr_step_size = 1;
            N_vref_corr_steps   = 1;

        }



        if(asic_type ==  0){ sprintf(asicFolder, "output_EICROC0A");}
        if(asic_type == 10){ sprintf(asicFolder, "output_EICROC0");}
       
        sprintf(outputFolderName,"./%s/thresholdCorrScanData/", asicFolder);
    }

     if( mode == 0x240){ //Radioactive source testing, with TRGOUT loopback

        vth_start      = 290; //from B2 calibration at Q_inj = 20 DACu 
        vth_step_size  = 1;
        N_vth_steps    = 1;

        q_start      = 0;
        q_step_size  = 1;
        N_q_steps    = 1;

        vref_corr_start     = 65;
        vref_corr_step_size = 1;
        N_vref_corr_steps   = 1;

        LOG(INFO, "Running a Vth_corr scan from Vth_corr = %d to Vth_corr = %d with VTh = %d and Q = %d", vth_corr_start, vth_corr_start+(vth_corr_step_size*N_vth_corr_steps),  vth_start, q_start);

        if(applyCalibrations == true){

            //Set numbers so the loop doesn't needlessly re-run everything
            vth_corr_start     = 0;
            vth_corr_step_size = 1;
            N_vth_corr_steps   = 1;

            vref_corr_start     = 0;
            vref_corr_step_size = 1;
            N_vref_corr_steps   = 1;

        }



        if(asic_type ==  0){ sprintf(asicFolder, "output_EICROC0A");}
        if(asic_type == 10){ sprintf(asicFolder, "output_EICROC0");}

        sprintf(outputFolderName,"./%s/radioactiveSourceData/", asicFolder);
    }


    int local_reg;

    if(asic_type == 10){

        LOG(INFO, "Using EICROC0 --> write the local registers...");

        for(u_int column = 0; column < 4; column++){
            for(u_int row = 0; row < 4; row++){

                int pixel = 4*column + row; //to get pixel index from 0 to 15                

                local_reg = (1 << (5+column)) + row*5; //starting local value for column
                    
                local_reg = 0x0FFF & local_reg;
					
				LOG(INFO, "setting registers for pixel (%d, %d)", column, row);
					
				LOG(INFO, "local_reg = 0x%X", local_reg);
				LOG(INFO, "local_reg = 0x%X", local_reg+1);
				LOG(INFO, "local_reg = 0x%X", local_reg+2);
				LOG(INFO, "local_reg = 0x%X", local_reg+3);
				LOG(INFO, "local_reg = 0x%X", local_reg+4);
				
                //int retVal = 0;

                int local_reg_default[5] = {0x80,  //turn on discrimantor, set Vth_corr to 0 
                                            0x00,  //turn on integrator, set Vref_corr to 0
                                            0x84,  //turn on dig_out, and turn OFF PA output (SMA), turn ON preamp, turn ON in_ctest
                                            0x01,  //turn on TDC
                                            0x00}; //don't mask any ADC values

	            if(applyCalibrations == true){
                    
                    local_reg_default[0] = local_reg_default[0] + vth_corr_16_channel[pixel]; //add initial value to new one
                    local_reg_default[1] = local_reg_default[1] + vref_corr_16_channel[pixel]; //add initial value to new one

                }
                
                if(mode == 0x240){ //radioactive source testing
    
                    if(pixel == 5 || pixel == 9){ local_reg_default[2] = 0x90; }
                    else { local_reg_default[2] = 0x80; }
                    

                }    
                
                i2cWrite_with_error_handling(eic, local_reg,   local_reg_default[0]);
                i2cWrite_with_error_handling(eic, local_reg+1, local_reg_default[1]);           
                i2cWrite_with_error_handling(eic, local_reg+2, local_reg_default[2]);
                i2cWrite_with_error_handling(eic, local_reg+3, local_reg_default[3]);
                i2cWrite_with_error_handling(eic, local_reg+4, local_reg_default[4]);                    

            }//row
         } //column

    }// EICROC0 default settings   

 

    //default value
	//int Q_inj = 6; //in DACu, needs to be reversed to be applied correctly
    //Q_inj = 63 - Q_inj; //reverse logic for injected charge

    //int threshold = 350;
    

	for(int vth  = vth_start; vth < vth_start+(vth_step_size*N_vth_steps); vth+=vth_step_size){
	    for(int qinj = q_start; qinj < q_start+(q_step_size*N_q_steps); qinj+=q_step_size){
            for(int vthcor = vth_corr_start; vthcor < vth_corr_start+(vth_corr_step_size*N_vth_corr_steps); vthcor+=vth_corr_step_size){
                for(int vrefcor = vref_corr_start; vrefcor < vref_corr_start+(vref_corr_step_size*N_vref_corr_steps); vrefcor+=vref_corr_step_size){            
    
                    LOG(INFO, "Setup for VTh = %d, Q = %d, vthcorr = %d, vrefcor = %d", vth, qinj, vthcor, vrefcor);
   
                    char fname[256] ;

		            int tmp_LSB_actual_threshold = 0xFF & vth; //get the bottom 8 bits
		            int tmp_MSB_actual_threshold = vth >> 8; //get the top 2 bits
		
		            //LOG(INFO, "check Vth math: %d ---> 0x%02X%02X \n", vth, tmp_MSB_actual_threshold, tmp_LSB_actual_threshold);		

		            int tmp_reg_high_vth_bits = current_reg_MSB_Vth & 0xFC; //preserve all bits except the lowest 2
                    //LOG(INFO, "New reg 0x400B value = %02X \n", tmp_LSB_actual_threshold);		
		            //LOG(INFO, "New reg 0x400B value = %02X \n", tmp_reg_high_vth_bits + tmp_MSB_actual_threshold);

		            //now let's deal with the DAC pulser value
		            int tmp_reg_high_DAC_pulser_bits = current_reg_DAC_pulser & 0xC0; //only the top two bits are not part of the DAC pulser number
		
		            //LOG(INFO, "New reg 0x400C value = %02X \n", tmp_reg_high_DAC_pulser_bits + (63-qinj) );

                    int localWrite = 0;                

                    if(asic_type == 0 || asic_type == 1) { // EICROC0A pre metal fix and EICROC1 pre metal fix
		                eic->i2c_wr(0x400A, tmp_LSB_actual_threshold);
		                eic->i2c_wr(0x400B, tmp_reg_high_vth_bits + tmp_MSB_actual_threshold);
		                eic->i2c_wr(0x400C, tmp_reg_high_DAC_pulser_bits + (63-qinj) );
		
		                localWrite = 1;
                        localWrite = rewriteLocalRegisters(eic);

                        eic->i2c_wr(0x1, 0x80 + vthcor);
                        eic->i2c_wr(0x2, vrefcor);
                        eic->i2c_wr(0x3, 0x94); //0x10010100
                        eic->i2c_wr(0x4, 0x01);
                        eic->i2c_wr(0x5, 0x00);

                        eic->i2c_wr(0x2003, 0x88); //0x00001000
                        //eic->i2c_wr(0x23FB, 0x88);

         
                        if(localWrite == 1){
		                    sprintf(fname,"%svth_global_%d_q_inj_%d_vthcor_%d_vrefcor_%d.dta", outputFolderName, vth, qinj, vthcor, vrefcor);

		                    LOG(TERR,"Running %d events into %s",num_events,fname) ;

				            eic->run_start(fname,num_events) ;
                        }

                    } //For ASIC EICROC0A pre metal fix

                    if(asic_type == 10) {// EICROC0 chip

                        i2cWrite_with_error_handling(eic, 0x20A, tmp_LSB_actual_threshold);
                        i2cWrite_with_error_handling(eic, 0x20B, tmp_reg_high_vth_bits + tmp_MSB_actual_threshold);
                        i2cWrite_with_error_handling(eic, 0x20C, tmp_reg_high_DAC_pulser_bits + (63-qinj));
                    
                        for(u_int column = 0; column < 4; column++){
                            for(u_int row = 0; row < 4; row++){

                                //int pixel = 4*column + row; //to get pixel index from 0 to 15                

                                local_reg = (1 << (5+column)) + row*5; //starting local value for column

                                local_reg = 0x0FFF & local_reg;

                                LOG(INFO, "setting vth_corr and vref_corr for pixel (%d, %d)", column, row);

                                LOG(INFO, "local_reg = 0x%X", local_reg);
                                LOG(INFO, "local_reg = 0x%X", local_reg+1);
                   
                                if(applyCalibrations == false){
                                    i2cWrite_with_error_handling(eic, local_reg  , 0x80 + vthcor);
                                    i2cWrite_with_error_handling(eic, local_reg+1, vrefcor);
                                }
                            }
                        }
            
                        if(applyCalibrations == true){  sprintf(fname,"%svth_global_%d_q_inj_%d_CALIBRATED.dta", outputFolderName, vth, qinj);}
                        else{ sprintf(fname,"%svth_global_%d_q_inj_%d_vthcor_%d_vrefcor_%d.dta", outputFolderName, vth, qinj, vthcor, vrefcor); }

                        LOG(TERR,"Running %d events into %s",num_events,fname) ;

                        eic->run_start(fname,num_events) ;
                    }// EICROC0 chip

                }  //vrefcor loop
            } //vthcor loop
	    } //qinj loop
    } //vth loop




	return -1 ;
}


int rewriteLocalRegisters(eicroc_c *eic){

    for(int i=0;i<eic->i2c_reg_cou;i++) {
        if(eic->i2c_regs[i].reg < 0x4000){ 
            LOG(INFO, "Re-writing local register...%02X --> %02X", eic->i2c_regs[i].reg, eic->i2c_regs[i].val);
			eic->i2c_wr(eic->i2c_regs[i].reg,eic->i2c_regs[i].val);
		}
    }	

	return 1;
}

int i2cWrite_with_error_handling(eicroc_c *eic, int reg, int val){

    int retVal = eic->i2c_wr(reg, val) ;
    while(retVal != 0){
        LOG(INFO, "attempting to rewrite reg 0x%X...", reg);
        retVal = eic->i2c_wr(reg, val);
        if(retVal != 0){ LOG(INFO, "failed...trying again..."); }
        else LOG(INFO, "Rewrite succeeded!!");
    }
    return 1;
}

/*
                    int retVal = eic->i2c_wr(0x20A, tmp_LSB_actual_threshold);
                    while(retVal != 0){
                        LOG(INFO, "attempting to rewrite reg 0x%X...", 0x20A);
                        retVal = eic->i2c_wr(0x20A, tmp_LSB_actual_threshold);
                        if(retVal != 0){ LOG(INFO, "failed...trying again..."); }
                        else LOG(INFO, "Rewrite succeeded!!");
                    }

                    retVal     = eic->i2c_wr(0x20B, tmp_reg_high_vth_bits + tmp_MSB_actual_threshold);
                    while(retVal != 0){
                        LOG(INFO, "attempting to rewrite reg 0x%X...", 0x20B);
                        retVal = eic->i2c_wr(0x20B,  tmp_reg_high_vth_bits + tmp_MSB_actual_threshold);
                        if(retVal != 0){ LOG(INFO, "failed...trying again..."); }
                        else LOG(INFO, "Rewrite succeeded!!");
                    }

                    retVal     = eic->i2c_wr(0x20C, tmp_reg_high_DAC_pulser_bits + (63-qinj) );
                    while(retVal != 0){
                        LOG(INFO, "attempting to rewrite reg 0x%X...", 0x20C);
                        retVal = eic->i2c_wr(0x20C,  tmp_reg_high_DAC_pulser_bits + (63-qinj) );
                        if(retVal != 0){ LOG(INFO, "failed...trying again..."); }
                        else LOG(INFO, "Rewrite succeeded!!");
                    }
                    */




