#include <stdio.h>
#include <unistd.h>
#include <getopt.h>
#include <sys/time.h>
#include <stdlib.h>
#include <time.h>
#include <signal.h>
#include <string.h>
#include <errno.h>

#include <LOG/rtsLog.h>




#include <AXAU/dam_c.h>		// for AXAU15
#include <ZCU106/zcu106lib.h>	// for ZCU106

#include "jparse.h"
#include "regjson.h"

#include "eicroc_c.h" 


//extern int alex_eicroc(eicroc_c *eic) ;	// DUMMY


int eicroc_c::fmt_and_dump(int evt)
{

#if 0
	u_int *trl ;
	// create header and trailer
	LOG(TERR,"ASIC Hdr 0x%08X 0x%08X",event.dta[16], event.dta[17]) ;



	// trailer starts at (event.cou-8)
	trl = &(event.dta[event.cou-8]) ;

	for(int i=0;i<8;i++) {
		LOG(TERR,"ASIC Trl %2d = 0x%08X",i,trl[i]) ;
	}

	int board_id = (trl[4]>>8) & 0xF ;

	event.dta[0] = 0xABCD1001 ;	// event header
	event.dta[1] = 0x06050400 | board_id ;	// geo ID
	event.dta[2] = 0 ;		// word count
	event.dta[3] = 0 ;		// DAM status
	event.dta[4] = 0 ;		// GTU lo
	event.dta[5] = 0 ;		// GTU hi
	event.dta[6] = trl[1] ;		// ZCU Xing Lo
	event.dta[7] = trl[2] ;		// ZCU Xing Hi	
	event.dta[8] = 0 ;	// tslice counter at event start
	event.dta[9] = 0x00000011 ;	// event type
	event.dta[10] = 0 ;		// board and asic error
	event.dta[11] = trl[6] ;	// unused: now FW version
	event.dta[12] = 0 ;		// unused: now
	event.dta[13] = (trl[2]>>8)&0xFFFFF ;		// tslice cou at end of event: now event counter 
	event.dta[14] = 0 ;		// err at end of event	
	event.dta[15] = 0xFEED1001 ;	// end of header

//	for(u_int i=event.cou-8;i<event.cou;i++) {
//		LOG(TERR,"... %d = 0x%08X",i,event.dta[i]) ;
//	}
#endif
	return 0 ;
}

int eicroc_c::rdo_reg_dump()
{
	int ret = -1 ;

	switch(rdo_type) {
	case RDO_ZCU106 :
		ret = zcu_reg_dump() ;
		break ;
	case RDO_AXAU15 :
		u_short reg ;

		for(int i=0;i<32;i++) {
			reg = i ;
			u_int v = dam->reg_r(reg) ;

			printf("slv100 %2d[0x%03X] = 0x%08X[%u]\n",i,reg,v,v) ;
		}

		for(int i=0;i<32;i++) {
			reg = 0x400+i ;
			u_int v = dam->reg_r(reg) ;

			printf("slv160 %2d[0x%03X] = 0x%08X[%u]\n",i,reg,v,v) ;
		}

		for(int i=0;i<16;i++) {
			reg = 0x800+i ;
			u_int v = dam->reg_r(reg) ;

			printf("slv250 %2d[0x%03X] = 0x%08X[%u]\n",i,reg,v,v) ;
		}

	}


	return ret ;
}

int eicroc_c::asic_reg_dump()
{
	int ret = -1 ;

	return ret ;
}

// WARNING: only called when we want tdaq!
int eicroc_c::run_start(const char *fname, u_int num_events)
{
	// CRITICAL: must be done with this exact syntax
	LOG(INFO,"Request: USE_FILENAME=%s %d ",fname, num_events) ;

	int ret = run_start(stdout, num_events) ;

	return ret ;
}

int eicroc_c::run_start(FILE *f, u_int num_events)
{
	int ret = 0 ;
	u_int dta ;
	u_int evt = 0 ;
	int cou = 0 ;	// counts datums per event
	int first = 1 ;

	u_int r800 ;
	time_t t_start ;

	LOG(INFO,"run_start: %s[%d], output %s[%d]: %u events",rt2c(),run_type,fmt2c(),fmt_type,num_events) ;

	// setup
	int cmd_mode = 4 ;	// 4 = no CMDPULSE, default
	int rdout_mode = 0 ;	// 0=no_wait, b011=wait for trgout, b100=wait for external trigger, b001=test,eait for externl

	switch(run_type) {
	case 0 :			// pedestal runs
	case 1 :
		break ;
	case 2 :			// pulser
		cmd_mode = 0 ;
		break ;
	case 20 :			// pulser
		cmd_mode = 0 ;
		rdout_mode = 3 ;	// wait for TRGOUT
		break ;
	case 21 :
		cmd_mode = 0 ;		//  cmdpulse
		rdout_mode = 4 ;	//  but wait for external trigger
		break ;
	case 3:
		rdout_mode = 4 ;	// physics: wait for external trigger
		break ;
	case 4 :
		rdout_mode = 3 ;	// physics: wait for TRGOUT
		break ;
	default:
		LOG(ERR,"run_start: UNKNOWN run_type %d",run_type) ;
		return -1 ;
	}

	start_acq_to_cmd &= 0xFF ;
	cmd_to_end_acq &= 0xFF ;

	LOG(INFO,"start_acq_to_cmd[W] %d, cmd_to_end_acq[w] %d",start_acq_to_cmd, cmd_to_end_acq) ;

	if(num_events==0) return 0 ;

	t_start = time(0) ;

	int tmout ;
	u_int vv ;
	u_int vv2 ;
//	int asic_words ;

	switch(rdo_type) {
	case RDO_ZCU106 :		
//		asic_words = reg_r(4)&0xFFFF ;

		// setup
		vv = reg_r(1) ;
		vv &= ~(0x7<<8) ;	// clear 3 bits
		LOG(NOTE,"r1 0x%08X",vv) ;
		vv |= (rdout_mode<<8) ;
		reg_w(1,vv) ;
		LOG(NOTE,"r1 0x%08X",vv) ;

		vv = reg_r(2) ;
		vv &= ~(0x7<<1) ;	// clear 3 bits
		vv |=(cmd_mode<<1) ;
		LOG(NOTE,"r2 0x%08X",vv) ;
		reg_w(2,vv) ;	// set cmd_mode, clear go
		LOG(NOTE,"r2 0x%08X",vv) ;

		reg_w(3,(start_acq_to_cmd<<8)|(cmd_to_end_acq)) ;

		// clear run by pulsing
		vv = reg_r(1) ;
		LOG(NOTE,"r1: 0x%08X",vv) ;
		vv |= (1<<12)|(1<<0) ;	// 0:reset FIFO,  12:reset_state
		reg_w(1,vv) ;
		LOG(NOTE,"r1: 0x%08X",vv) ;
		vv &= ~((1<<12)|(1<<0)) ;
		reg_w(1,vv) ;
		LOG(NOTE,"r1: 0x%08X",vv) ;


		vv2 = reg_r(2) & 0xFFFE ;	// mask fire bit
		reg_w(2,vv2) ;
		LOG(NOTE,"r2: 0x%08X",vv2) ;


		// ASIC mask
		vv = reg_r(0) ;
		vv &= ~(0x7<<11) ;		// clear ASIC mask
		vv |= (asic_mask<<11) ;
		reg_w(0,vv) ;

		cou = 0 ;
		tmout = 10000 ;

		// set to running
		vv = reg_r(0) ;

		vv &= ~(1<<15) ;	// clear
		reg_w(0,vv) ;
		usleep(100) ;

		vv |= (1<<15) ;		// set
		reg_w(0,vv) ;		// to running!


		LOG(NOTE,"regs at start 0..2: 0x%08X 0x%08X 0x%08X",reg_r(0),reg_r(1),reg_r(2)) ;
		LOG(NOTE,"regs at start 3..5: 0x%08X 0x%08X 0x%08X",reg_r(3),reg_r(4),reg_r(5)) ;

		LOG(NOTE,"vv2 0x%08X",vv2) ;



		u_int trl[8], hdr[8] ;



		LOG(INFO,"run_start: NOW") ;
		fflush(stderr) ;

		for(u_int i=0;i<num_events;i++) {
			int w ;
			int trl_cou ;
			int trl_ix ;
			time_t t_event ;

			//LOG(NOTE,"r1 0x%08X, r2 0x%08X to 0x%04X",reg_r(1),reg_r(2),vv2|1) ;
			reg_w(2,vv2|1) ;	// fire
			t_event = time(0) ;

			//LOG(NOTE,"r1 0x%08X, r2 0x%08X",reg_r(1), reg_r(2)) ;
		
			re_wait:;

			int err = 0 ;

			// wait for FIFO not empty
			for(w=0;w<tmout;w++) {
				if(!(reg_r(1) & (1<<17))) break ;	// fifo NOT empty!
			}

			//LOG(NOTE,"evt %d: FIFO available after %d loops 0x%08X",i,w,reg_r(1)) ;

			if(w>=tmout) {
				fflush(f) ;
				// this depends on the run_type...
				if(rdout_mode==0) {
					LOG(ERR,"timeout") ;
					goto end_fifo;
				}
				else {
					//LOG(NOTE,"wait: %d",time(0)-t_event) ;

					if(first || ((time(0)-t_event)>5)) {
						LOG(TERR,"  waiting for trigger...") ;
						t_event = time(0) ;
					}
					first = 0 ;
					goto re_wait ;
				}
			}
			else {
				if(rdout_mode) {
					//fflush(f) ;
					//LOG(TERR,"event %d fired",i) ;
				}
			}
			
			// ready to read data
			cou = 0 ;
			trl_cou = 0 ;
			trl_ix = -1 ;

			// WARNING: can't have LOG in the readout body!

			for(;;) {
				u_int dta = reg_r(6) ;

				switch(fmt_type) {
				default :
				case 0 :	// old default
					fprintf(f,"Evt %d: %d = 0x%08X\n",i,cou,dta) ;
					break ;
				case 1 :
					fprintf(f,"0x%X\n",dta) ;
					break ;
				case 10 :	// binary
					//event.dta[event.cou++] = dta ;
					break ;
				}


				if(cou==0) hdr[0] = dta ;
				else if(cou==1) hdr[1] = dta ;

				cou++ ;

				if(dta==0xCDEF1000) {	// start of trailer
					trl_ix = cou ;
					trl[0] = dta ;
					trl_cou = 1 ;
				}	
				else if(trl_cou && (trl_cou<=7)) {
					trl[trl_cou++] = dta ;
				}

				if(dta==0xEEEE1000) {	// DONE!
					if(trl_cou != 8) {
						err |= 2 ;
					}
					
					evt++ ;

					break ;
				}

				if(cou>10000) {
					err |= 1 ;
					//LOG(ERR,"evt %d: too many lines 0x%08X",i,reg_r(1)) ;
					break ;
				}
			}
			end_fifo: ;

			// end of event!

			reg_w(2,vv2) ;	// clear fire

			fflush(f) ;
			
			// switch off printf
			if(err) {
				LOG(ERR,"evt %d: error 0x%X",i,err) ;
				ret = -1 ; 
			}

			if((evt%1000)==1) {
				LOG(INFO,"...%d events in %d seconds",evt,time(0)-t_start) ;
			}



			//if(fmt_type == 10) fmt_and_dump(i) ;


		}

		reg_w(2,vv2) ;	// clear fire
		break ;
	case RDO_AXAU15 :
		// set daq params
		reg_w(0x400+2,(cmd_to_end_acq<<8)|(start_acq_to_cmd<<0)) ;	// at run start



		// redo parts of the setup
		reg_w(0,0) ;
		reg_w(0x400,0) ;

		reg_w(0x400+1,0x06050400|rdo_id) ;	// geo-id, jsut something...
		
		reg_wp(0x800,1) ;		// clear MEMP
		reg_w(0x800+1,0x80000000) ;	// set MEMP address
		reg_wp(0x800,0) ;		// un-clear MEMP
		reg_w(0x800,(1<<16)) ;		// CPU readout, NOT via MEMP

		reg_wp(0x400+2,30) ;		// reset FCMD state

		// set cmd and readout modes
		u_int v = reg_r(0x400+2) & 0xFFFF ;	// keep lower 16 bits
		reg_w(0x400+2, v|(cmd_mode<<16)|(rdout_mode<<19)) ;

		reg_w(0,(1<<5)|(1<<8)|(1<<9)) ;	// pulse reset All
		usleep(1000) ;
		reg_w(0,0) ;			// clear pulse

		reg_w(0,(1<<0)) ;		// goto running
		reg_w(0x400,(1<<20)) ;		// start GTU slice


		reg_wc(0x800,17) ;		// make sure FIFO rd_en bit is clear

		r800 = reg_r(0x800) ;	// cache the value

		reg_wp(0x400+2,31) ;		// and fire event!


		LOG(INFO,"run_start: NOW") ;

		for(;;) {
		if(!(reg_r(0x800+8) & (1<<4))) {	// FIFO not empty
			dta = reg_r(0x800+9) ;		// read data

			reg_w(0x800,r800|(1<<17)) ;	// pulse FIFO rd_en
			reg_w(0x800,r800) ;

			switch(fmt_type) {
			case 0 :	// old default
			default :
				fprintf(stdout,"Evt %d: %d = 0x%08X\n",evt,cou,dta) ;
				break ;
			case 1 :
				fprintf(stdout,"0x%X\n",dta) ;
				break ;
			}

			cou++ ;

			switch(dta) {
			case 0x44760000 :	// end of ASIC packet
				evt++ ;

				if((evt%100)==1) {
					LOG(INFO,"...%d events in %d seconds",evt,time(0)-t_start) ;
				}

				if(evt>=num_events) goto end_run ;

				reg_wp(0x400+2,31) ;	// fire the next event
				break ;
			case 0xFEED0001 :
				cou = 0 ;
				break ;
			}
		}
		}

		
	}

	end_run:;

	// should flush the FIFOs here, for debugging at least
	cou = 0 ;
	time_t now = time(0) ;

	if(rdo_type==RDO_AXAU15) {

		r800 = reg_r(0x800) ;	// cache the value

		if(!(reg_r(0x800+8) & (1<<4))) {	// FIFO not empty
			LOG(WARN,"run_start: flushing FIFO...") ;
		}
		
		while(!(reg_r(0x800+8) & (1<<4))) {	// FIFO not empty
		dta = reg_r(0x800+9) ;		// read data

		reg_w(0x800,r800|(1<<17)) ;	// pulse FIFO rd_en
		reg_w(0x800,r800) ;


		LOG(TERR,"FLush: Evt %d: %d = 0x%08X",evt,cou,dta) ;
#if 0
		switch(fmt_type) {
		case 0 :	// old default
		default :
			fprintf(stdout,"Evt %d: %d = 0x%08X\n",evt,cou,dta) ;
			break ;
		case 1 :
			fprintf(stdout,"0x%X\n",dta) ;
			break ;
		}
#endif

		cou++ ;

		if((time(0)-now)>5) break ;	// max 5 seconds of dumping
		
		if(dta==0xFEED0001) {		// end of timeslice
			break ;
		}

		}
	}

	float rate = (float)evt/(float)(time(0)-t_start) ;

	LOG(INFO,"run_start: done with %d events in %d seconds, %.1f Hz [%d]",evt,time(0)-t_start,rate,ret) ;
	
	return ret ;
}

int eicroc_c::rdo_configure()
{
	int ret = 0 ;
	u_int freq = 40000000 ;
	u_int v ;
	int clk40_delay = 0 ;
	int words ;

	LOG(INFO,"rdo_configure: rdo_mode 0x%X[B]",rdo_mode) ;


	switch(rdo_type) {
	case RDO_AXAU15 :
		ret = dam->lpgbt_init(0) ;

		
		reg_w(1,0x3636) ;		// set FCMD; not really used
		dam->lpgbt_gpio(16,1) ;		// set SEL_FCMD;	// in init?

		reg_w(2,freq) ;	// set tslice frequency			// in init?

		LOG(NOTE,"tslice frequency %u",freq) ;

		reg_w(0,0) ;
		reg_w(0x400,0) ;

		break ;
	case RDO_ZCU106 :
		switch(asic_type) {
			
		case ASIC_EICROC1 :
		case ASIC_EICROC1F :
//			reg_w(4,6510) ;
			words = 6510 ;
			clk40_delay = 0 ;
			break ;
		default :
//			reg_w(4,820) ;
			words = 820 ;
			clk40_delay = 0 ;
			break ;
		}

		reg_w(4,words) ;


		LOG(NOTE,"rdo_id %d, lane_mask 0x%02X, words %d, clk40_delay %d",
		    rdo_id, lane_mask, words, clk40_delay) ;

		reg_w(5,((rdo_id&0xF)<<8)|(lane_mask&0xFF)) ;
		reg_w(6,(run_type & 0xFF)) ;

		v = (clk40_delay<<1)|(asic_type<<4) ;

		reg_w(1,v) ;
		reg_w(1,v|(1<<11)) ;
		usleep(1000) ;
		reg_w(1,v) ;	// clear


		v = 0x3 ;	// ASIC not in reset

		switch(asic_type) {
		case ASIC_EICROC0A :

			v |= (1<<4) ;	// tristate 320 MHz
			v |= (1<<5) ;	// swap dout
			v |= (1<<6) ;	// use dout
			v |= (1<<7) ;	// swap trgout too

			break ;
		case ASIC_EICROC0 :
			v |= (1<<4) ;	// tristate 320 MHz
			v |= (1<<5) ;	// swap dout_p and _n
			v |= (0<<6) ;	// use dout: NO because of pin swap (Alex)
			v |= (1<<7) ;	// swap trgout_p and _n too

			break ;

		case ASIC_EICROC1 :
		default :
			v |= (0<<4) ;	// tristate 320 MHz
			v |= (0<<5) ;	// swap dout
			v |= (0<<6) ;	// use dout
			v |= (0<<7) ;	// swap trgout too

			break ;
		}

		reg_w(0,v) ;

		ret = 0 ;
		break ;
	}


	if(ret==0) {
		LOG(INFO,"rdo_configure: success") ;
	}
	else {
		LOG(CRIT,"rdo_configure: failed [%d]",ret) ;
	}


	return ret ;
}

int eicroc_c::rdo_reset()
{
	int ret = -1 ;

	LOG(INFO,"rdo_reset: %s",rdo2c()) ;
	
	switch(rdo_type) {
	case RDO_AXAU15 :
		ret = dam->lpgbt_reset() ;
		break ;
	case RDO_ZCU106 :
		ret = 0 ;	// nothing to do
		break ;
	}


	if(ret==0) {
		LOG(INFO,"rdo_reset: success") ;
	}
	else {
		LOG(ERR,"rdo_reset: failed [%d]",ret) ;
	}

	return ret ;
}

int eicroc_c::asic_reset(int how)
{
	int ret = - 1 ;


	LOG(WARN,"asic_reset %s (0x%X): -- remember to reconfigure!",asic2c(),how) ;

	switch(rdo_type) {
	case RDO_AXAU15 :
		if(how & 1) {
			dam->lpgbt_gpio(8,0) ;	
			dam->lpgbt_gpio(11,0) ;

			usleep(10000) ;
		}

		// for a test: should fail!
		// and indeed, I verified and it does fail -- good
		//LOG(TERR,"local reg %d after reset = 0x%02X",1,i2c_rd(1)) ;

		if(how & 2) {
			dam->lpgbt_gpio(11,1) ;
			dam->lpgbt_gpio(8,1) ;

			usleep(10000) ;
		}

		ret = 0 ;

		for(int r=1;r<=5;r++) {
			LOG(NOTE,"local reg %d after reset = 0x%02X",r,i2c_rd(r)) ;
		}

		break ;
	case RDO_ZCU106 :
		u_int val = reg_r(0) ;

		if(how & 1) {
			reg_w(0,val&0xFFFC) ;		// reset to 0 last 2 bits
			usleep(10000) ;
		}

		if(how & 2) {
			reg_w(0,val|0x3) ;		// reset to 1 last 2 bits
			usleep(10000) ;
		}

		ret = 0 ;
		
	}

	return ret ;
}

int eicroc_c::asic_configure()
{
	int ret = -1 ;
	int skip_local = 1 ;

	int on_ctest  ;	
	int reg_pulser ;
	int written  ;


	switch(asic_type) {
	case ASIC_EICROC1 :
	case ASIC_EICROC0A :
	case ASIC_EICROC0 :
		break ;
	default :
		LOG(CRIT,"ASIC type NOT yet supported [%s,%d]",asic2c(),asic_type) ;
		return -1 ;
	}

	if(config_fname==0) {	// set defaults
		switch(asic_type) {
		case ASIC_EICROC0A :
//			config_fname = "../CONF/eicroc0a_defaults.py" ;
			config_fname = "/RTS/conf/eicroc0a_global.json" ;
			break ;
		case ASIC_EICROC1 :
//			config_fname = "../CONF/e1_orig_reg_values.py" ;
			config_fname = "/RTS/conf/eicroc1_global.json" ;
			break ;
		default :
			LOG(ERR,"No default for ASIC %s",asic2c()) ;
			break ;
		case ASIC_EICROC0 :
//			config_fname = "../CONF/eicroc0_global_reg_defaults.py" ;
			config_fname = "/RTS/conf/eicroc0_global.json" ;
			break ;
		}
	}

	LOG(INFO,"asic_configure: mode 0x%X[m], I2C defaults[C] \"%s\"",mode,config_fname) ;
		
	if(strstr(config_fname,".py")) {	// python?
		// first defaults
		if(open_py(config_fname)<0) {
			LOG(ERR,"open_py(%s) failed [%s]",config_fname,strerror(errno)) ;
			goto end ;
		}
	}
	else {	// must be json
		int glo = json_load(config_fname) ;

		i2c_reg_cou = 0 ;

		if(glo<0) {
			LOG(ERR,"json_load(%s) failed [%s]",config_fname,strerror(errno)) ;
		}
		else {

			LOG(NOTE,"I2C global: first 0x%X, last 0x%X",i2c_first,i2c_last) ;
			for(int i=0;i<40;i++) {
				int v = json_read(glo,i) ;

				LOG(NOTE,"json reg %d[0x%02X] = 0x%X",i,i,v) ;

				if(v<0) break ;

				i2c_regs[i].reg = i2c_first | i ;	// watch it for EICROC0
				i2c_regs[i].val = v ;
				i2c_reg_cou++ ;
			}
			json_close(glo) ;

			//LOG(WARN,"REMEMBER: that reset on 0x4000 needs to be implemented!") ;
		}
	}


	written = 0 ;
	skip_local = 0 ;

	if(!skip_local) {
		LOG(WARN,"I will write to local registers if present in the conf file") ;
	}

	for(int i=0;i<i2c_reg_cou;i++) {
		u_int reg = i2c_regs[i].reg ;

		LOG(NOTE,"%d: 0x%04X = 0x%02X",i,reg,i2c_regs[i].val) ;

		if(skip_local) {
			// I don't want to write to local pixels at this point!!!
			if(reg<i2c_first || reg>i2c_last) {
				LOG(NOTE,"not written 0x%04X",reg) ;
				continue ;
			}
		}


		written++ ;
		i2c_wr(reg, i2c_regs[i].val) ;

		u_int rreg = i2c_rd(reg) ;

		if(rreg & 0xFF00) {
			LOG(NOTE,"   i2c readback of reg 0x%04X is timing out: 0x%02X",reg,rreg) ;
		}
		else {
			LOG(NOTE,"   i2c readback of reg 0x%04X is: 0x%02X",reg,rreg) ;
		}
	}
	LOG(INFO,"   i2c: wrote %d/%d registers",written,i2c_reg_cou) ;


	LOG(INFO,"   run_type: %s[%d]",rt2c(),run_type) ;

	// then my stuff
	glo_threshold &= 0x3FF ;	// cleanup
	reg_pulser = (0x3F - pulser_0)&0x3F ;	// switch endcoding

	switch(asic_type) {
	case ASIC_EICROC1 :
	case ASIC_EICROC0A :
	default :

		LOG(WARN,"reset TDC counter: writing sequence 0->1->0 to 0x4001",i2c_regs[1].val&0xFE) ;
		// Adrien email 23Nov2026
		i2c_wr(0x4001,i2c_regs[1].val & 0xFE) ;	// write 0
		i2c_wr(0x4001,i2c_regs[1].val | 1) ;	// write 1
		i2c_wr(0x4001,i2c_regs[1].val & 0xFE) ;	// write 0 again and leave at 0

		i2c_wr(0x400A,glo_threshold&0xFF) ;
		i2c_wr(0x400B,0x60|((glo_threshold>>8)&3)) ;
		i2c_wr(0x400C,0xC0|reg_pulser) ;
		break ;
	case ASIC_EICROC0 :
		LOG(WARN,"%s: pulser and global threshold not done yet",asic2c()) ;
		break ;
	}

	switch(asic_type) {
	u_char msk ;
	case ASIC_EICROC1 :
	case ASIC_EICROC1F :
		// masks

		msk = 0 ;

		if(lane_mask&1) {
			msk |= 0x0F ;
		}
		if(lane_mask&2) {
			msk |= 0xF0 ;
		}

		i2c_wr(0x4013,msk) ;	// enable lanes aka columns 0..7

		msk = 0 ;

		if(lane_mask&4) {
			msk |= 0x0F ;
		}
		if(lane_mask&8) {
			msk |= 0xF0 ;
		}

		i2c_wr(0x4014,msk) ;	// enable lanes aka columns 0..7

		msk = 0 ;

		if(lane_mask&0x10) {
			msk |= 0x0F ;
		}
		if(lane_mask&0x20) {
			msk |= 0xF0 ;
		}

		i2c_wr(0x4015,msk) ;	// enable lanes aka columns 0..7

		msk = 0 ;

		if(lane_mask&0x40) {
			msk |= 0x0F ;
		}
		if(lane_mask&0x80) {
			msk |= 0xF0 ;
		}

		i2c_wr(0x4016,msk) ;	// enable lanes aka columns 0..7


		LOG(INFO,"   enabling lanes 0x%02X",lane_mask) ;

		break ;
	}



	// then per pixel defaults: MUST come last, after global registers!
	vthr &= 0x7F ;	// cleanup
	vref &= 0x7F ;	// cleanup
	on_ctest = 0 ;	// default for no cmdpulse

	switch(run_type) {
	case 0 :
		vthr = vref = 0 ;
		break ;
	case 1 :
		vthr = 0 ;
		break ;
	case 2 :
	case 20 :
	case 21 :
		on_ctest = 0x04 ;
		break ;
	}

	LOG(INFO,"   asic_configure: local regs") ;

	switch(asic_type) {
	case ASIC_EICROC0A :
	case ASIC_EICROC1 :
	default :
		// after a reset I read the values
		// 0x80,0x00,0x00,0x01,0x00

		// Per-pixel defaults MUST come last!
		i2c_wr(0x0001,0x80|vthr) ;
		i2c_wr(0x0002,vref) ;
		i2c_wr(0x0003,0x00|on_ctest) ;
		i2c_wr(0x0004,0x01) ;	// NOT sure why this? I need 0x01 but the rest is DAC_CAL_CTDC? so 0x29
		i2c_wr(0x0005,0x00) ;

		for(int r=1;r<=5;r++) {
			LOG(NOTE,"local reg %d read = 0x%02X",r,i2c_rd(r)) ;
		}

		break ;

	case ASIC_EICROC0:	//EICROC0, old one
#if 0
		for(u_int column = 0; column < 4; column++){
                for(u_int row = 0; row < 4; row++){
			u_int local_reg ;

			local_reg = (1 << (5+column)) + row*5; //starting local value for column
			local_reg = 0x0FFF & local_reg;

			LOG(INFO, "   local_reg CR %d:%d = 0x%X",column,row,local_reg);

			i2c_wr(local_reg + 0, 0x80|vthr); //turns on discriminator, set Vth_corr to 0
			i2c_wr(local_reg + 1, vref); //turns on integrator, sets Vref_corr to 0
			i2c_wr(local_reg + 2, 0x80|on_ctest); //turns on debug outputs (PA, TRGOUT), turns on PA, turns on in_ctest
			i2c_wr(local_reg + 3, 0x01); //turns on TDC
			i2c_wr(local_reg + 4, 0x00); //doesn't mask any ADCs

                }
		}


		i2c_wr(0x8C,0x90) ;
		LOG(WARN,"Hack for EICROC0: i2c_wr(0x8C,0x90) returns: 0x%02X",i2c_rd(0x8C)) ;
#endif		
		break ;
	}

	ret = 0 ;

	LOG(INFO,"   glo_thr %d, pulser %d, lane_mask 0x%02X; per-pixel: on_ctest %c, vref %d, vthr %d",
	    glo_threshold,pulser_0,lane_mask,
	    on_ctest?'Y':'N',vref,vthr) ;


	end:;

	if(ret==0) {
		LOG(INFO,"asic_configure: success") ;
	}
	else {
		LOG(ERR,"asic_configure: failed [%d]",ret) ;
	}
	
	return ret ;
}

int eicroc_c::rdo_status()
{
	int ret = -1 ;

	LOG(INFO,"rdo_status: checking...") ;

	switch(rdo_type) {
	case RDO_AXAU15 :
		ret = dam->status() ;
		break ;
	case RDO_ZCU106 :
		ret = 0 ;	// nothing really
	}

	if(ret<0) {
		LOG(ERR,"rdo_status: error %d",ret) ;
	}
	else {
		LOG(INFO,"rdo_status: OK") ;
	}

	return ret ;

}

// static variables
struct eicroc_c::i2c_reg_t eicroc_c::i2c_regs[6000] ;
u_char eicroc_c::i2c_glo_shadow[256] ;
int eicroc_c::i2c_reg_cou ;


const char *eicroc_c::rdo2c()
{
	switch(rdo_type) {
	case RDO_ZCU106 :
		if(usb_dev) {
			return "ZCU106onUSB" ;
		}
		else {
			return "ZCU106onPeta" ;
		}
	case RDO_AXAU15 :
		if(usb_dev) {
			return "AXAU15onUSB" ;
		}
		else {
			return "AXAU15onPCI" ;
		}
	}

	return "RDO:UNKNOWN" ;
}

const char *eicroc_c::feb2c()
{
	switch(feb_type) {
	case FEB_OMEGA :
		return "OMEGA" ;
		break ;
	case FEB_1X3 :
		return "RP" ;
		break ;
	case FEB_2X2 :
		return "FTOF" ;
		break ;
	}

	return "FEB:UNKNOWN" ;
}

const char *eicroc_c::asic2c()
{
	switch(asic_type) {
	case ASIC_EICROC0A :
		return "EICROC0A" ;
	case 1 :
		return "EICROC1" ;
	case 2 :
		return "EICROC2" ;
	case 8 :
		return "EICROC0Af" ;
	case 9 :
		return "EICROC1f" ;
	case 10 :
		return "EICROC0" ;
	}

	return "ASIC:UNKNOWN" ;
}

const char *eicroc_c::rt2c()
{
	switch(run_type) {
	case 0 :
		return "PEDESTAL" ;
	case 1 :
		return "PEDESTALwVREF" ;
	case 2 :
		return "CMDPULSE" ;
	case 3 :
		return "PHYSICSwTRIGGER" ;
	case 4 :
		return "PHYSICSwTRGOUT" ;
	case 20 :
		return "CMDPULSEwTRGOUT" ;
	case 21 :
		return "CMDPULSEwTRIGGER" ;
	}

	return "run_type:UNKNOWN" ;
}

const char *eicroc_c::fmt2c()
{
	switch(fmt_type) {
	case 0 :
		return "ASCII" ;
	case 1 :
		return "ASCII_1" ;
	}

	return "fmt_type: UNKNOWN" ;
}



// This gets executed ALWAYS, regardless of board or ASIC modes!
int eicroc_c::init()
{
	int ret = -1 ;

	char buff[256] ;

	buff[0] =  0 ;	// zap

	if(usb_dev) sprintf(buff," (%s)",usb_dev) ;


	LOG(INFO,"init: %s%s[id %d], %s with %s",rdo2c(),buff,rdo_id,feb2c(),asic2c()) ;

	// setting I2C is requred here because this part of the code is always
	// executed regardless of modes

	switch(rdo_type) {
	case RDO_ZCU106 :
		ret = zcu_ser_open(usb_dev) ;
		// because it returns a valid descriptor
		if(ret<0) ;
		else ret = 0 ;

		if(feb_type==FEB_OMEGA) {
			u_char dev ;

			switch(asic_type) {
			case ASIC_EICROC1 :
			case ASIC_EICROC1F :
			default :
				dev = I2C_EICROC1_DEV ;
				break ;
			case ASIC_EICROC0A :
			case ASIC_EICROC0AF :
				dev = I2C_EICROC0A_DEV ;
				break ;
			case ASIC_EICROC0 :
				dev = I2C_EICROC0_DEV ;
				break ;				
			}

			LOG(NOTE,"I2C device ID is 0x%02X",dev) ;
			i2c_set_device(dev) ;
		}
		else {
			LOG(ERR,"I2C device: not coded yet") ;
			i2c_set_device(I2C_EICROC1_DEV) ;
		}


		break ;
	case RDO_AXAU15 :
		dam = new dam_c(usb_dev) ;
		dam->lpgbt_board_type = 3 ;
		ret = dam->init() ;

		LOG(NOTE,"dam-init returns %d",ret) ;

		// EICROC1
		
		i2c_set_device(I2C_EICROC1_DEV) ;	// MUST do it here -- just a varible setting, no other effects

		break ;
	}

	i2c_first = 0 ;
	i2c_last = 0 ;

	switch(asic_type) {
	case ASIC_EICROC0A :	// eicroc0a
	case ASIC_EICROC0AF :
		i2c_first = 0x4000 ;
		i2c_last = 0x4012 ;

		break ;
	case ASIC_EICROC1 :	// eicroc1
	case ASIC_EICROC1F :
	default :
		i2c_first = 0x4000 ;
		i2c_last = 0x401b ;

		break ;
	case ASIC_EICROC0 :	// eicroc0 ;
		i2c_first = 0x0200 ;
		i2c_last = 0x0212 ;
	
		break ;
	}

	if(ret==0) {
		LOG(INFO,"init: succeeded") ;
	}
	else {
		LOG(ERR,"init: failed [%d]",ret) ;
	}

	return ret ;
}

u_short eicroc_c::i2c_wr(u_short addr, u_char val)
{
	u_short ret = 0xFFFF ;

	if(addr>=i2c_first && addr<=i2c_last) {
		i2c_glo_shadow[addr-i2c_first] = val ;	
	}

	switch(rdo_type) {
	case RDO_ZCU106 :
		ret = zcu_i2c_wr(addr,val) ;
		break ;
	case RDO_AXAU15 :
		ret =  eicr_wr(addr,val) ;
		break ;
	}

	if(ret & 0xFF00) {
		LOG(ERR,"i2c_wr(0x%04X,0x%02X) returns 0x%04X",addr,val,ret) ;
	}

	return ret ;
} ;

u_short eicroc_c::i2c_rd(u_short addr)
{
	u_short ret = 0xFFFF ;

	switch(rdo_type) {
	case RDO_ZCU106 :
		ret = zcu_i2c_rd(addr) ;
		break ;
	case RDO_AXAU15 :
		ret = eicr_rd(addr) ;
		break ;
	}

	if(ret & 0xFF00) {
		LOG(ERR,"i2c_rd(0x%04X) returns 0x%04X",addr,ret) ;
	}

	return ret ;	// error
} ;

u_short eicroc_c::i2c_set_device(u_char id)	// 0X40 for EICROC1
{
	i2c_dev = id ;

	switch(rdo_type) {
	case RDO_ZCU106 :
		return zcu_i2c_set_dev(id) ;
		break ;
	case RDO_AXAU15 :
		break ;
	}

	return i2c_dev ;
}

u_int eicroc_c::reg_w(u_int addr, u_int val)
{
	switch(rdo_type) {
	case RDO_AXAU15 :
		return dam->reg_w(addr,val) ;
	case RDO_ZCU106 :
		return zcu_wr(addr,val) ;
	}

	return 0xFFFFFFFF ;
}

u_int eicroc_c::reg_wp(u_int addr, int bit)
{
	switch(rdo_type) {
	case RDO_AXAU15 :
		return dam->reg_wp(addr,bit) ;
	}

	return 0xFFFFFFFF ;
}

u_int eicroc_c::reg_ws(u_int addr, int bit)
{
	switch(rdo_type) {
	case RDO_AXAU15 :
		return dam->reg_ws(addr,bit) ;
	}

	return 0xFFFFFFFF ;
}

u_int eicroc_c::reg_wc(u_int addr, int bit)
{
	switch(rdo_type) {
	case RDO_AXAU15 :
		return dam->reg_wc(addr,bit) ;
	}

	return 0xFFFFFFFF ;
}


u_int eicroc_c::reg_r(u_int addr)
{
	switch(rdo_type) {
	case RDO_AXAU15 :
		return dam->reg_r(addr) ;
	case RDO_ZCU106 :
		return zcu_rd(addr) ;
	}

	return 0xFFFFFFFF ;
}

u_short eicroc_c::eicr_wr(u_short reg, u_char value)
{

	int devs ;

	// lpGBT Bus #1 registers and constants
	int data0 = 0x109 ;
	int cmd = 0x10d ;
	int addr = 0x108 ;
	int status = 0x186 ;
//	int read0 = 0x188 ;

	dam->lpgbt_write(data0,(1<<2)|(1<<0)) ;
	dam->lpgbt_write(cmd,0) ;	// write this in

	LOG(DBG,"Using dev 0x%02X",i2c_dev) ;

	dam->lpgbt_write(addr,i2c_dev) ;		// device
	dam->lpgbt_write(data0,reg&0xFF) ;	// lower 8 bits of address
	dam->lpgbt_write(cmd,0x2) ;		// 1-byte write


	devs = 0 ;
	for(int i=0;i<10;i++) {
			
		u_int val = dam->lpgbt_read(status) ;
		if(val==0) continue ;

		if(val != 0x40) {
			if(val & 0x04) {
				//LOG(INFO,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
				devs++ ;
				break ;
			}
			else {
				LOG(WARN,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
			}
		}
	}


	if(devs==0) {
		LOG(ERR,"I2C write 0x%04X",reg) ;
		return 0xFFFF ;
	}

	dam->lpgbt_write(addr,i2c_dev+1) ;		// device+1
	dam->lpgbt_write(data0,reg>>8) ;	// upper 8 bits of address ;
	dam->lpgbt_write(cmd,0x2) ;		// 1-byte write


	devs = 0 ;
	for(int i=0;i<10;i++) {
			
		u_int val = dam->lpgbt_read(status) ;
		if(val==0) continue ;

		if(val != 0x40) {
			if(val & 0x04) {
				//LOG(INFO,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
				devs++ ;
				break ;
			}
			else {
				LOG(WARN,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
			}
		}
	}


	if(devs==0) {
		LOG(ERR,"EICR: I2C write 0x%04X",reg) ;
		return 0xFFFF ;
	}

	dam->lpgbt_write(addr,i2c_dev+2) ;		// device+2
	dam->lpgbt_write(data0, value) ;		// value
	dam->lpgbt_write(cmd,0x2) ;		// 1-byte write


	devs = 0 ;
	for(int i=0;i<10;i++) {
			
		u_int val = dam->lpgbt_read(status) ;
		if(val==0) continue ;

		if(val != 0x40) {
			if(val & 0x04) {
				//LOG(INFO,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
				devs++ ;
				break ;
			}
			else {
				LOG(WARN,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
			}
		}
	}


	if(devs==0) {
		LOG(ERR,"EICR: I2C write 0x%04X",reg) ;
		return 0xFFFF ;
	}


	if((reg&0xFF00)==0x4000) {
		i2c_glo_shadow[reg&0xFF] = value ;
	}

	return 0 ;
}

u_short eicroc_c::eicr_rd(u_short reg)
{
	u_short val ;
	int devs ;

	// lpGBT Bus #1 registers and constants
	int data0 = 0x109 ;
	int cmd = 0x10d ;
	int addr = 0x108 ;
	int status = 0x186 ;
	int read0 = 0x188 ;

	dam->lpgbt_write(data0,(1<<2)|(1<<0)) ;
	dam->lpgbt_write(cmd,0) ;	// write this in


	dam->lpgbt_write(addr,i2c_dev) ;		// device
	dam->lpgbt_write(data0,reg&0xFF) ;	// lower 8 bits of address
	dam->lpgbt_write(cmd,0x2) ;		// 1-byte write


	devs = 0 ;
	for(int i=0;i<10;i++) {
			
		u_int val = dam->lpgbt_read(status) ;
		if(val==0) continue ;

		if(val != 0x40) {
			if(val & 0x04) {
				//LOG(INFO,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
				devs++ ;
				break ;
			}
			else {
				LOG(WARN,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
			}
		}
	}


	if(devs==0) {
		LOG(ERR,"EICR: I2C read 0x%04X",reg) ;
		return 0xFFFF ;
	}

	dam->lpgbt_write(addr,i2c_dev+1) ;		// device+1
	dam->lpgbt_write(data0,reg>>8) ;	// upper 8 bits of address ;
	dam->lpgbt_write(cmd,0x2) ;		// 1-byte write


	devs = 0 ;
	for(int i=0;i<10;i++) {
			
		u_int val = dam->lpgbt_read(status) ;
		if(val==0) continue ;

		if(val != 0x40) {
			if(val & 0x04) {
				//LOG(INFO,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
				devs++ ;
				break ;
			}
			else {
				LOG(WARN,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
			}
		}
	}


	if(devs==0) {
		LOG(ERR,"EICR: I2C read 0x%04X",reg) ;
		return 0xFFFF ;
	}

	dam->lpgbt_write(addr,i2c_dev+2) ;		// device+2
	dam->lpgbt_write(cmd,0x3) ;		// 1-byte read


	devs = 0 ;
	for(int i=0;i<10;i++) {
			
		u_int val = dam->lpgbt_read(status) ;
		if(val==0) continue ;

		if(val != 0x40) {
			if(val & 0x04) {
				//LOG(INFO,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
				devs++ ;
				break ;
			}
			else {
				LOG(WARN,"lpGBT: I2C: dev 0x%02X: status 0x%02X",i2c_dev,val) ;
			}
		}
	}


	if(devs==0) {
		LOG(ERR,"EICR: I2C read 0x%04X",reg) ;
		return 0xFFFF ;
	}


	val = dam->lpgbt_read(read0) ;
//	LOG(DBG,"EICROC1: I2C R: reg 0x%04X = 0x%02X",reg,val) ;
	return val ;
}


int eicroc_c::open_py(const char *fname)
{
	FILE *f = fopen(fname,"r") ;
	int lines = 0 ;

	i2c_reg_cou = 0 ;	// zap it first

	if(f==0) {
		LOG(ERR,"open_py(%s): %s",fname,strerror(errno)) ;
		return -1 ;
	}

	while(!feof(f)) {
		char buff[256] ;
		char b[256] ;
		u_int reg ;

		if(fgets(buff,sizeof(buff),f)==0) continue ;

		lines++ ;

		if(buff[0]=='#') continue ;
		if(strlen(buff)<10) continue ;	// skip short lines

		int ret = sscanf(buff,"eic_clib.write_asic_indirect_reg(0x%X, %s",&reg,b) ;
		if(ret!=2) {
			LOG(WARN,"open_py: can't parse %d: \"%s\"",lines,buff) ;
			continue ;
		}

		u_int val = 0 ;
		int bit = 7 ;
		if(b[0]=='0' && (b[1]=='b' || b[1]=='B')) {
			for(int j=2;j<20;j++) {
				//printf(".... j=%d, bit=%d, bj=%c\n",j,bit,b[j]) ;

				if(b[j]=='1') {
					val |= 1<<bit ;
					bit-- ;
				}
				else if(b[j]=='0') bit-- ;
			}
		}
		else {
			LOG(WARN,"open_py: %d: %c%c",lines,b[0],b[1]) ;
			continue ;
		}

		//printf("Reg %d: 0x%04X = [%s] -- 0x%02X\n",i2c_reg_cou,reg,b,val) ;

		if(val>0xFF) {
			LOG(WARN,"open_py: value 0x%X",val) ;
			continue ;
		}

		i2c_regs[i2c_reg_cou].reg = reg ;
		i2c_regs[i2c_reg_cou].val = val ;
		i2c_reg_cou++ ;
	}

	fclose(f) ;

//	printf("Read %d items\n",i2c_reg_cou) ;
//	for(int i=0;i<i2c_reg_cou;i++) {
//		printf("I2C %d: reg 0x%04X = 0x%02X\n",i,regs[i].reg,regs[i].val) ;
//	}

	return i2c_reg_cou ;

}

void eicroc_c::eicroc0_hack()
{
	int on_ctest = 4 ;
	int reg_pulser ;

	reg_pulser = (0x3F - pulser_0)&0x3F ;

	LOG(WARN,"EICROC0 config hack: glo thr %d, pulser %d, vref %d, vth %d",glo_threshold,pulser_0,vref,vthr) ;



	for(int r=0x200;r<=0x212;r++) {
		LOG(NOTE,"reg 0x%X = 0x%02X",r,i2c_rd(r)) ;
	}

	i2c_wr(0x20A,glo_threshold&0xFF) ;
	i2c_wr(0x20B,0x60|((glo_threshold>>8)&3)) ;
	i2c_wr(0x20C,0xC0|reg_pulser) ;


//	LOG(TERR,"0x%02X 0x%02X 0x%2X",i2c_rd(0x20A), i2c_rd(0x20B), i2c_rd(0x20C)) ;

	for(u_int column = 0; column < 4; column++){
                for(u_int row = 0; row < 4; row++){
			u_int local_reg ;

			local_reg = (1 << (5+column)) + row*5; //starting local value for column
			local_reg = 0x0FFF & local_reg;

			LOG(INFO, "   local_reg CR %d:%d = 0x%X",column,row,local_reg);

			i2c_wr(local_reg + 0, 0x80|vthr); //turns on discriminator, set Vth_corr to 0
			i2c_wr(local_reg + 1, vref); //turns on integrator, sets Vref_corr to 0
			i2c_wr(local_reg + 2, 0x80|on_ctest); //turns on debug outputs (PA, TRGOUT), turns on PA, turns on in_ctest
			i2c_wr(local_reg + 3, 0x01); //turns on TDC
			i2c_wr(local_reg + 4, 0x00); //doesn't mask any ADCs

                }
	}


//	i2c_wr(0x8C,0x90) ;
//	LOG(WARN,"Hack for EICROC0: i2c_wr(0x8C,0x90) returns: 0x%02X",i2c_rd(0x8C)) ;



}
