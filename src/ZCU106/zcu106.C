#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <termios.h>
#include <sys/file.h>
#include <unistd.h>
#include <ctype.h>
#include <stdlib.h>
#include <time.h>

#define ANSI_GREEN      "\033[32m"
#define ANSI_RED        "\033[31m"
#define ANSI_BLUE       "\033[34m"
#define ANSI_YELLOW     "\033[33m"
#define ANSI_MAGENTA    "\033[35m"
#define ANSI_CYAN       "\033[36m"
#define ANSI_BOLD       "\033[1m"
#define ANSI_ITALIC     "\033[3m"
#define ANSI_UNDERLINE  "\033[4m"
#define ANSI_REVERSE    "\033[7m"
#define ANSI_RESET      "\033[0m"

#include <LOG/rtsLog.h>
volatile int rtsLogLevel = 0 ;

#include <ZCU106/zcu106.h>
#include <ALEX/alex_zcu.h>

static const char *usb_dev = "/dev/ttyUSB3" ;

static int ser_usb ;	// device
static u_char i2c_glo_shadow[255] ;	// to shadow I2C writes to the global registers
static u_int fw_flavor ;
static int asic_type = 1 ;			// EICROC0A, EICROC1...


static const char *usr_access_str(uint32_t v)
{
    static char s[20];
    snprintf(s, sizeof s, "%04u-%02u-%02u %02u:%02u:%02u",
	             ((v >> 17) & 0x3F) + 2000, (v >> 23) & 0x0F, (v >> 27) & 0x1F,
		                  (v >> 12) & 0x1F, (v >> 6) & 0x3F, v & 0x3F);
				      return s;
}

static int ser_open()
{	
//	int baud = 230400 ;
	int baud = 115200 ;
//	int baud = 19200 ;
	int block = 0 ;	// never block in this application...

	if(block==0) {
		ser_usb = open(usb_dev,O_RDWR|O_NOCTTY|O_NONBLOCK|O_NDELAY,0666) ;
	}
	else {
		ser_usb = open(usb_dev,O_RDWR|O_NOCTTY,0666) ;
	}

	if(ser_usb<0) {
		perror(usb_dev) ;
		return -1 ;
	}

	
	struct termios ts ;
	memset(&ts,0,sizeof(ts)) ;
	cfmakeraw(&ts) ;
	cfsetspeed(&ts,baud) ;
	//ts.c_cflag |= CLOCAL | CREAD | CSTOPB ;
	ts.c_cflag |= CLOCAL | CREAD ;
	ts.c_cflag &= ~CSTOPB ;
	tcflush(ser_usb,TCIOFLUSH) ;

	int ret = tcsetattr(ser_usb,TCSANOW,&ts) ;
	if(ret<0) {
		perror("tcsetattr: ") ;
		return -1 ;
	}

	return ser_usb ;

}

static int ser_read(u_char *ch)
{
	int ret = read(ser_usb,ch,1) ;
	if(ret<0) {
		if(errno==EAGAIN) {
			return 0 ;
		}
		perror("ser_read") ;
		return -1 ;
	}
	if(ret==0) {
		perror("got 0??") ;
		return -1 ;
	}
	return ret ;
}

static int ser_ln_read(char *buff)
{
	char *c = buff ;
	u_char ch ;
	int s_cou = 0 ;
	int sret = 0 ;

	for(;;) {
		int ret = ser_read(&ch) ;
		if(ret<0) {
			perror("ser_ln_read") ;
			return -1 ;
		}
		if(ret==0) {
			usleep(2) ;
			s_cou++ ;
			if(s_cou==500) {
				break ;
			}
			continue ;
		}

		if(ch=='\n') break ;

		*c++ = ch ;
		sret = 1 ;
	}

	*c++ = 0 ;

	return sret ;
}


static int ser_write_b(const void *buffer, int bytes)
{
	int ret = write(ser_usb,buffer,bytes) ;

	if(ret != bytes) {
		perror("com_write") ;
	}

	usleep(100) ;

	return ret ;
}

static int ser_write(const char *buffer)
{
	int bytes = strlen(buffer) ;
	return ser_write_b(buffer,bytes) ;
}

u_int rd(u_int reg)
{
	char cmd[16] ;
	u_int r ;
	u_int val ;
 
	sprintf(cmd,"r %u\n",reg) ;
	ser_write(cmd) ;

	ser_ln_read(cmd) ;
	int ret = sscanf(cmd,"R %u = 0x%X",&r,&val) ;

	if(ret==2 && r==reg) {
		return val ;
	}

	LOG(ERR,"rd %d",reg) ;
	return 0 ;
}

u_int wr(u_int reg, u_int val)
{
	char cmd[32] ;
	u_int r ;

	sprintf(cmd,"w %u,0x%X\n",reg,val) ;
	ser_write(cmd) ;

	ser_ln_read(cmd) ;
	int ret = sscanf(cmd,"R %u = 0x%X",&r,&val) ;

	if(ret==2 && r==reg) {
		return val ;
	}

	LOG(ERR,"wr") ;
	return 0 ;
}


u_short i2c_wr(u_short reg, u_char val)
{

	char cmd[32] ;
	u_int r ;
	u_int err ;


	if( (reg&0xFF00)==0x4000 || (reg&0xF00)==0x200 ) {	// global register -- added || is for EICROC0 addresses
		i2c_glo_shadow[reg&0xFF] = val ;
	}

	sprintf(cmd,"Ew %u,0x%X\n",reg,val) ;
	ser_write(cmd) ;

	ser_ln_read(cmd) ;
	int ret = sscanf(cmd,"EIC W 0x%X,0x%X: 0x%X",&r,&val,&err) ;

	if(ret==3 && r==reg) {
		return err ;
	}

	LOG(ERR,"i2c_wr 0x%04X 0x%02X",reg,val) ;
	return 0xFFFF ;

}

u_short i2c_rd(u_short reg)
{
	char cmd[32] ;
	u_int r ;
	u_int val ;

	sprintf(cmd,"Er 0x%X\n",reg) ;
	ser_write(cmd) ;

	ser_ln_read(cmd) ;
	int ret = sscanf(cmd,"EIC R 0x%X: 0x%X",&r,&val) ;
	
	if(ret==2 && r==reg) {
		return val ;
	}

	LOG(ERR,"i2c_rd 0x%04X",reg) ;
	return 0xFFFF ;
	
}


int run_asic(FILE *f, int nevents)
{
	u_int fw_flavor = rd(7) ;
	time_t now ;

	LOG(INFO,"Readout: %d events, FW flavor 0x%08X",nevents,fw_flavor) ;

	if(fw_flavor<0x20260000) {
		LOG(WARN,"Old format") ;
	}

	u_int v = rd(0) ;
	wr(0,v|(1<<15)) ;

	for(int e=0;e<nevents;e++) {
		char cmd[16] ;

		int w_cou = 0 ;
		now = time(0) ;

		sprintf(cmd,"R %d\n",1) ;	// just do R 1 for now
		ser_write(cmd) ;

		for(int i=0;i<10000;i++) {
			char buff[128] ;
			ser_ln_read(buff) ;

			//printf("... %s:   ",buff) ;

			if(strstr(buff,"ERR")) {
				LOG(ERR,"Event %d: %s",e,buff) ;
				goto evt_done ;
			}

			if(strstr(buff,"End")) continue ;
			
			w_cou++ ;
			fprintf(f,"Evt %d: %d = 0x%s\n",e,i,buff) ;

			// look for end of trailer
	
			if(fw_flavor==0xDEADC0DE) {	// old Jun 24, 2026 FW
				if(strcmp(buff,"8FFFFFFF")==0) break ;
			}
			else {	// if(fw_flavor==0x09112026) {
				if(fw_flavor< 0x20260000) {
					if(strcmp(buff,"EEEEEC01")==0) break ;
				}
				else {
					if(strcmp(buff,"EEEE1000")==0) break ;
				}
			}
		}

		evt_done:;

		fflush(f) ;
			
		LOG(NOTE,"Done evt %d, %d words after %d secs...",e,w_cou,time(0)-now) ;
	}



	// flush
	for(int i=0;i<10;i++) {
		char buff[128] ;
		ser_ln_read(buff) ;
//		LOG(TERR,"%d = %s",i,buff) ;
	}


	wr(0,v) ;
	
	return 0 ;
}



int reg_cou ;
struct reg_t regs[6000] ;

int open_py(const char *fname)
{
	FILE *f = fopen(fname,"r") ;

	reg_cou = 0 ;	// zap it first

	if(f==0) {
		LOG(ERR,"open_py(%s): %s",fname,strerror(errno)) ;
		return -1 ;
	}

	while(!feof(f)) {
		char buff[256] ;
		char b[256] ;
		u_int reg ;

		if(fgets(buff,sizeof(buff),f)==0) continue ;


		int ret = sscanf(buff,"eic_clib.write_asic_indirect_reg(0x%X, %s",&reg,b) ;
		if(ret!=2) continue ;

		u_int val = 0 ;
		int bit = 7 ;
		if(b[0]=='0' && b[1]=='b') {
			for(int j=2;j<20;j++) {
				//printf(".... j=%d, bit=%d, bj=%c\n",j,bit,b[j]) ;

				if(b[j]=='1') {
					val |= 1<<bit ;
					bit-- ;
				}
				else if(b[j]=='0') bit-- ;
			}
		}
		else continue ;

		//printf("Reg %d: 0x%04X = [%s] -- 0x%02X\n",reg_cou,reg,b,val) ;

		regs[reg_cou].reg = reg ;
		regs[reg_cou].val = val ;
		reg_cou++ ;
	}

	fclose(f) ;

//	printf("Read %d items\n",reg_cou) ;
//	for(int i=0;i<reg_cou;i++) {
//		printf("I2C %d: reg 0x%04X = 0x%02X\n",i,regs[i].reg,regs[i].val) ;
//	}

	return reg_cou ;

}


static void exit_recover()
{
	fprintf(stderr,"%s\n",ANSI_RESET) ;
	system("/bin/stty sane") ;
}

static int kbhit()
{
	static int first ;
	u_char a ;

	if(first==0) {	// set stdin to non-blocking once
		fcntl(0,F_SETFL,fcntl(0,F_GETFL)|O_NONBLOCK) ;
		first = 1 ;
	}

	int ret = read(0,&a,1) ;
	if(ret==1) {
#if 0
		switch(a) {
		case 0x1B :
			system("/bin/stty sane") ;
			fprintf(stderr,"**** Exiting\n") ;
			exit(0) ;
		}
#endif
		return a ;
	}

	return -1 ;
}




int main(int argc, char *argv[])
{
	int ret ;
	int c ;
	int mode = -1 ;
	int sel_fcmd = 1 ;	// default is lpGBT mode
	int num_events = 1 ;
	int run_type = 0 ;	// default is pedestal
	u_int lane_mask = 1 ;
	const char *reg_values = 0 ;
	const char *c_asic  ;
	char use_dout0 = 0 ;
	int cmd_to_end_ack = 4 ;	// keep at 4 normally
	int en_ack_to_cmd = 12 ;	// any length longer than at least 8


	rtsLogLevel = 2 ;	// set to WARN and above

	while((c=getopt(argc,argv,"m:d:En:t:l:C:A:0D:w:W:")) != EOF) {
	switch(c) {
	case 'm' :	// execute batch command with argument...
		if(sscanf(optarg,"0x%X",&mode)==1) ;
		else mode = atoi(optarg) ;
		break ;
	case 'E' :		// use legacy, non-FCMD, mode
		sel_fcmd = 0 ;
		break ;
	case 'd' :	// change USB device
		usb_dev = optarg ;
		break ;
	case 'n' :
		num_events = atoi(optarg) ;
		break ;
	case 't' :		// 1: pedestal, 2: pulser
		run_type = atoi(optarg) ;
		break ;
	case 'l' :	// lane mask
		if(sscanf(optarg,"0x%X",&lane_mask)==1) ;
		else lane_mask = atoi(optarg) ;
		break ;
	case 'C' :	// default register values file, usually .py
		reg_values = optarg ;
		break ;
	case 'A' :	
		if(sscanf(optarg,"0x%X",&asic_type)==1) ;	// to support hex 0x.. numbers
		else asic_type = atoi(optarg) ;
		break ;
	case '0' :
		use_dout0 = 1 ;
		break ;
	case 'D' :
		rtsLogLevel = atoi(optarg) ;
		break ;
	case 'w' :
		cmd_to_end_ack = atoi(optarg) ;
		break ;
	case 'W' :
		en_ack_to_cmd = atoi(optarg) ;
		break ;
	}
	}

	// Enter interactive terminal mode...
	LOG(INFO,"%s Version %s %s: %s",argv[0],__DATE__,__TIME__,usb_dev) ;


	if(ser_open()<0) exit(-1) ;


	LOG(NOTE,"mode is 0x%X",mode) ;

	if(mode==-1) goto do_interactive ;


	if(mode==0 || (mode&1)) {	// SEND_CONFIG configuration phase; compatible with old style...
		char buff[128] ;
		u_int i2c_last ;
		u_int i2c_first = 0x4000 ;	// apart for EICROC0!

		fw_flavor = rd(7) ;
		u_int fw_version = rd(8) ;

		if(fw_flavor>=0x20261100) {

		}

		LOG(INFO,"FW version \"%s\" [0x%08X], flavor 0x%08X",usr_access_str(fw_version),fw_version,fw_flavor) ;

		switch(asic_type) {
		case 10 :
			c_asic = "EICROC0" ;
			use_dout0 = 1 ;	// automatic override!
			sel_fcmd = 0 ;	// automatic override
			lane_mask = 1 ;	// automatic override

			// THIS WILL CHANGE
			i2c_first = 0x0200 ;
			i2c_last = 0x0212 ;

			if(reg_values==0) reg_values = "eicroc0_global_reg_defaults.py" ; //use Alex EICROC0 global defaults

			if(fw_flavor==0xDEADC0DE) {
				LOG(CRIT,"Old FW can't work with EICROC") ;
				return -1 ;
			}

			break ;
		case 0 :
			c_asic = "EICROC0A" ;
			use_dout0 = 1 ;	// automatic override!
			sel_fcmd = 0 ;	// automatic override
			lane_mask = 1 ;	// automatic override

			i2c_last = 0x4012 ;

			if(reg_values==0) reg_values = "eicroc0a_defaults.py" ;

			if(fw_flavor==0xDEADC0DE) {
				LOG(CRIT,"Old FW can't work with EICROC0A") ;
				return -1 ;
			}

			break ;
		case 2 :	// EICROC2 version 0... etc TBD
			c_asic = "EICROC2" ;
			i2c_last = 0x401B ;

			if(reg_values==0) reg_values = "yada" ;
			break ;
		case 9 :	// EICROC1 with metal fix. etc TBD
			c_asic = "EICROC1_fixed" ;
			i2c_last = 0x401AB ;
			if(reg_values==0) reg_values = "orig_reg_values.py" ;								
			break ;

		case 1 :	// EICROC1
		default :
			c_asic = "EICROC1" ;

			i2c_last = 0x401B ;

			if(reg_values==0) reg_values = "orig_reg_values.py" ;								
			break ;
		}


		LOG(INFO,"Configuring ASIC %s: use FCMD mode %c; from %s",c_asic,
		    sel_fcmd?'Y':'N',
		    use_dout0?"DOUT0":"SDOUT") ;

		LOG(INFO,"Using register values file \"%s\"",reg_values) ;

		open_py(reg_values) ;


		// get the FW version form ZCU106
		for(int i=0;i<10;i++) {		// flush junk
			ser_ln_read(buff) ;
		}
		ser_write("\n\n") ;		// a few ENTERs
		usleep(1000) ;
		ser_write("b\n") ;		// send the version comman
		for(int i=0;i<3;i++) {		// read the 3 version strings
			ser_ln_read(buff) ;
			LOG(INFO,"%s",buff) ;
		}
	

		// reset
		wr(2,0) ;	// reset last run, just in case
		wr(0,0) ;	// reset the ASIC and keep in reset


		// setup ZCU registers while the ASIC is in reset
		{
		int cmd_mode ;		// 4: DON'T issue CMDPULSE, 0: issue CMDPULSE



		switch(run_type) {
		case 2 :		
		case 20 :
			cmd_mode = 0 ;	// issue CMDPULSE
			break ;
		default :
			cmd_mode = 4 ;		// no CMDPULSE
			break ;
		}

		LOG(INFO,"Run_type %d, cmd_mode %s: en_acq_to_cmd %d, cmd_to_end_ack %d",run_type,cmd_mode==4?"PEDESTAL":"PULSER",
		    en_ack_to_cmd,
		    cmd_to_end_ack) ;

		wr(3,(en_ack_to_cmd<<8) | (cmd_to_end_ack)) ;
		wr(2,cmd_mode<<1) ;
		}

		int local_reg;

		// new FW features
		if(fw_flavor != 0xDEADC0DE) {
			u_int v ;
			int clk40_delay = 0 ;

			LOG(NOTE,"New FW 0x%08X",fw_flavor) ;

			switch(asic_type) {
			case 1 :
			default :
				wr(4,6510) ;	// word count
				clk40_delay = 0 ;	// was 2
				break ;
			case 0 :	// EICROC0A
			case 10 :	// EICROC0
				wr(4,820) ;	// word count
				clk40_delay = 0 ;
				break ;
			}



			// set either to use DOUT0 or SDOUT
			v = rd(0) ;

			if(use_dout0) v |= (1<<6) ;
			else v &= ~(1<<6) ;

			wr(0,v) ;
			

			v = 0 ;
			v |= (clk40_delay<<1) ;		// delay from CLK40 to start of data; typically 1 or 0
			v |= (asic_type<<4) ;	// ROC tyoe

			// set readout type
			switch(run_type) {
			default :
			case 0:
				v |= (0<<8) ;		// pedestal=0
				break ;
			case 2 :
				//v |= (1<<8) ;		// CMDPULSE=1,
				v |= (0<<8) ;		// CMDPULSE=1,
				break ;
			case 3 :			// physics, wait for TRIGOUT
			case 20 :			// pulser, wait for TRIGOUT
				v |= (3<<8) ;		// wait for TRIGOUT
				break ;
			case 4 :			// physics, wait for external pin
				v |= (4<<8) ;
				break ;
			case 10 :
				v |= (1<<8) ;		// HACK: for timing tests
				break ;
			}


			wr(1,v) ;		// first write the values

			wr(1,v|(1<<11)) ;	// and then reset delay counter for the values to take...
			usleep(1000) ;
			wr(1,v) ;		// clear reset delay 

		}


		// and now other ASIC-dependent setups
		switch(asic_type) {

		char buff[128] ;
		u_short reg0;

		case 10:		// EICROC0
		
			reg0 = 0 ;		//

			//reg0 |= (1<<3) ;	// Why doesn't bit3 need to be set to 1? When it is, it fails.
			reg0 |= (1<<4) ;	// tristate 320 MHz
			reg0 |= (1<<5) ;	// swap dout_n and _p to fix the bug
			reg0 |= (0<<6) ;	// use dout0 --> WRONG use SDOUT because of how they defined the pins on the old boards
			reg0 |= (1<<7) ;	// swap trgout_p and _n

			wr(0,reg0) ;		// set appropriate bits; leave in reset
			usleep(1000) ;
			wr(0,reg0|0x3) ;	// out of reset, keep bits

			ser_write("2d 0x0\n") ;	// new: I2C address is different than EICROC1's 0x40 -- set to 0x0 for EICROC0
			ser_ln_read(buff) ;		// read but ignore the return string...

			usleep(100000) ;		// wait a bit after reset

			// dump global regs
			for(u_int i=i2c_first;i<=i2c_last;i++) {	// 4012
				u_short v = i2c_rd(i) ;

				LOG(DBG,"EICROC0%s defaults reg 0x%02X = 0x%02X",asic_type==0?"A":"",i,v) ;

			}

			for(int i=0;i<reg_cou;i++) {
				u_int reg = regs[i].reg ;

				//if(reg<i2c_first) continue ;	// skip writes to single pixel! -- not needed for EICROC0

				ret = i2c_wr(reg,regs[i].val) ;

				LOG(NOTE,"I2C %d: write 0x%04X = 0x%02X",i,regs[i].reg,regs[i].val) ;
			}

            ////Now we handle writing to the local registers of EICROC0 -- this step is not even necessary since a user will set this themselves
            //but I will conform to what Tonko is doing for now (Alex)

            //10-bit address -- bit 9: global (1), local (0), bits [8:5] = selects column, 0001, 0010, 0100, 1000 -- [4:0], address of actual reg in block

            for(u_int column = 0; column < 4; column++){
                for(u_int row = 0; row < 4; row++){

                    LOG(INFO, "local_reg = 0x%X", (1 << (5+column)));

                    local_reg = (1 << (5+column)) + row*5; //starting local value for column
                    LOG(INFO, "local_reg = 0x%X", (1 << (5+column)) + row*5);
                    local_reg = 0x0FFF & local_reg;
                    i2c_wr(local_reg,     0x80); //turns on discriminator, set Vth_corr to 0
                    i2c_wr(local_reg + 1, 0x00); //turns on integrator, sets Vref_corr to 0
                    i2c_wr(local_reg + 2, 0x84); //turns on debug outputs (PA, TRGOUT), turns on PA, turns on in_ctest
                    i2c_wr(local_reg + 3, 0x01); //turns on TDC
                    i2c_wr(local_reg + 4, 0x00); //doesn't mask any ADCs

                }
            }

			break ;
		
		case 0 :	// EICROC0A
			reg0 = 0 ;		//

			reg0 |= (1<<4) ;	// tristate 320 MHz
			reg0 |= (1<<5) ;	// swap dout_n and _p to fix the bug
			reg0 |= (1<<6) ;	// use dout0
			reg0 |= (1<<7) ;	// swap trgout_p and _n

			wr(0,reg0) ;		// set appropriate bits; leave in reset
			usleep(1000) ;
			wr(0,reg0|0x3) ;	// out of reset, keep bits

			ser_write("2d 0x08\n") ;	// new: I2C address is different than EICROC1's 0x40
			ser_ln_read(buff) ;		// read but ignore the return string...

			usleep(100000) ;		// wait a bit after reset

			// dump global regs
			for(u_int i=i2c_first;i<=i2c_last;i++) {	// 4012
				u_short v = i2c_rd(i) ;

				LOG(DBG,"EICROC0%s defaults reg 0x%02X = 0x%02X",asic_type==0?"A":"",i,v) ;

			}

			for(int i=0;i<reg_cou;i++) {
				u_int reg = regs[i].reg ;

				if(reg<i2c_first) continue ;	// skip writes to single pixel!

				ret = i2c_wr(reg,regs[i].val) ;

				LOG(NOTE,"I2C %d: write 0x%04X = 0x%02X",i,regs[i].reg,regs[i].val) ;
			}



			// per-pixel DEFAULTs, extracted from Alex' .py
			i2c_wr(0x0001,0x80) ;	// 7bits disc threshold
			i2c_wr(0x0002,0x70) ;	// vref to 0x40 but I will make it 0x70
			i2c_wr(0x0003,0x90) ;	// NOT on cstest

			//i2c_wr(0x0002,0x00) ;	// vref to 0x40 but I will make it 0x70


			switch(run_type) {
			case 0 :	// pedestal
				i2c_wr(0x0002,0x00) ;	// NO Vref
				break ;
			case 2 :
			case 20 :
				i2c_wr(0x0003,0x94) ;	// on_ctest
				break ;
			}

			i2c_wr(0x0004,0x29) ;	// no idea... EICROC1 was 0x01
			i2c_wr(0x0005,0x00) ;	// no idea... EICROC1 was 0x20

			break ;

		case 1 :	// EICROC1

			if(sel_fcmd) sel_fcmd = (1<<3) | (1<<2) ;

			wr(0,sel_fcmd) ;	// set SEL_FCMD while keeping the ASIC in reset
			usleep(1000) ;		// wait a bit...
			wr(0,sel_fcmd|3) ;	// enable ASIC 
			usleep(100000) ;		// wait a bit more



			// load default register values
			for(int i=0;i<reg_cou;i++) {
					u_int reg = regs[i].reg ;

					if(reg<0x4000) continue ;	// skip writes to single pixel!

					ret = i2c_wr(reg,regs[i].val) ;

					LOG(NOTE,"I2C %d: write 0x%04X = 0x%02X",i,regs[i].reg,regs[i].val) ;
			}



			//		i2c_wr(0x400C,0) ;	// pulser

			// setup EICROC1 lanes
			u_char msk ;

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


			LOG(INFO,"Enabling lanes 0x%02X",lane_mask) ;

			// defaults
			u_char vth_corr = 0 ;
			u_char vref = 0 ;

		
			// sanity protection
			vth_corr &= 0x7F ;
	

			// DEFAULT for ALL pixels: MUST be done last due to metal-layer I2C bug
			LOG(INFO,"Setting per-pixel defaults: Vref %d, Vth %d",vref,vth_corr) ;

			i2c_wr(0x0001,0x80|vth_corr) ;	// 0x80 | vth_corr
			i2c_wr(0x0002,vref) ;		// vref

			if(run_type==2 || run_type==20) {	// pulser
				i2c_wr(0x0003,0x04) ;	// on_ctest if 0x04 aka use pulser
			}
			else {
				i2c_wr(0x0003,0x00) ;	// on_ctest is off for other modes
			}
			i2c_wr(0x0004,0x01) ;	// from Kinaan
			i2c_wr(0x0005,0x20) ;	// from Kinaan



			break ;
		}


		// common to all ASICs
		// read those values back and compare to expected ones. Just globals.
		for(u_int i=i2c_first;i<=i2c_last;i++) {
			u_char shd = i2c_glo_shadow[i-i2c_first] ; //originally hard-coded to use 0x4000 for offset, doesn't work for EICROC0, changed to i2c_first

			ret = i2c_rd(i) ;
			if(ret != shd) {
				LOG(WARN,"I2C read 0x%04X = should 0x%02X, is 0x%02X",i,shd,ret) ;
			}
			else {
				LOG(NOTE,"I2C read 0x%04X = should 0x%02X, is 0x%02X",i,shd,ret) ;
			}
		}



	} // if(mode & 1)
	


	if(0x200==(mode & 0xF00)) {	// Alex calls
		LOG(INFO,"Doing alex_zcu106, mode 0x%04X",mode) ;

		// if alex_run returns less than 0 i will terminate
		// if not, I will continue with the state machine, e.g. take runs to stdout
		if(alex_zcu106(asic_type, run_type, num_events, mode)<0) {
			LOG(INFO,"Mode 0x%04X requests termination.Bye.",mode) ;
			return 0 ;
		}
	}

	if(0x100==(mode & 0xF00)) {	// Tonko's testing...
		LOG(INFO,"Doing tonko_run 0x%04X",mode) ;

		int i ;
		int evt = 0 ;

		u_int v = rd(1) ;

//		printf("Start: reg1 0x%08X\n",v) ;

		// reset FIFO and possible earlier wait state by pulsing corresponding bits
		v |= (1<<12)|(1<<0) ;	
		wr(1,v) ;
		v &= ~((1<<12)|(1<<0)) ;
		wr(1,v) ;

		v = rd(1) ;
//		printf("Before go: reg1 0x%08X\n",v) ;

		// fire readout
		v = rd(2) ;
		wr(2,v|1) ;

//		v = rd(1) ;
//		printf("Reg 1: 0x%08X\n",v) ;

//		u_int ro = v&0xFFFF0000 ;

		// wait for data available
		for(i=0;i<2000;i++) {
			v = rd(1) ;

			//if(ro!=(v&0xFFFF0000)) printf("0x%X\n",v) ;
			if(v&(1<<16)) break ;	// data available
		}

		if(i>=2000) {	// timeout
			LOG(ERR,"Timeout: no TRIGOUT. No data available for this event.") ;
		}
		else {
			LOG(TERR,"After i=%d",i) ;
		}
			
//		printf("i=%d, reg1 0x%08X\n",i,v) ;


		int words = 0 ;
		for(i=0;i<100000;i++) {
			u_int v = rd(1) ;
			u_int d = rd(6) ;

			if(v&(1<<17)) break ;	// FIFO empty

			printf("Evt %d: %d = 0x%08X\n",evt,words,d) ;
			words++ ;

		}
		
//		printf("i=%d\n",i) ;
//		printf("Words %d\n",words) ;



		// clear/reset wait state in case of TRIGOUT timeout
		v = rd(1) ;
		v |= (1<<12) ;
		wr(1,v) ;	// pulse reset
		v &= ~(1<<12) ;
		wr(1,v) ;	// clear pulse

		// reenable trgger
		v = rd(2) ;
		v &= ~1 ;	// clear bit 0
		wr(2,v) ;


	}

	// VERY LAST
	if(mode & 2) {
		run_asic(stdout,num_events) ;	// take events, dump to stdout
	}


	/****************************************
	******** DON'T TOUCH BELOW **************
	****************************************/

	if(mode != -1) {
		LOG(INFO,"Done.") ;
		return 0 ;
	}

	do_interactive: ;

	printf("Entering interactive mode:\n") ;

	atexit(exit_recover) ;
	system("/bin/stty -icanon -echo") ;

	char line[256] ;
	int line_cou = 0 ;

	for(;;) {
		u_char ch ;
		int ret ;

		ret = ser_read(&ch) ;
		if(ret<0) {
			perror("ser_read") ;
			break ;
		}

		if(ret==0) {	// nothing to read
			int c = kbhit() ;	// check keyboard
			if(c>=0) {
				printf("%c",c) ;
				//fprintf(of,"%c",c) ;
				fflush(stdout) ;

				if(c!='\n') {
					line[line_cou] = c ;
					line_cou++ ;
				}
				else {
					line[line_cou] = c ;
					line_cou++ ;
					line[line_cou] = 0 ;

					//printf(">>> %s",line) ;
					for(u_int i=0;i<strlen(line);i++) {
						ser_write_b(line+i,1) ;
					}

					line_cou=0 ;
				}


			}

			continue ;
		}
		
		printf("%s%c%s",ANSI_BLUE,ch,ANSI_RESET) ;
		//printf("\n--- 0x%02X\n",ch) ;		

		//fprintf(of,"%c",ch) ;
		//fflush(of) ;
		//printf("--> 0x%02X [%c]\n",ch,ch) ;
	}

	return 0 ;
}
