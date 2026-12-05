#ifndef _EICROC_C_H_
#define _EICROC_C_H_

#if 0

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
volatile int rtsLogLevel = 2 ;	// WARN and above



#include <AXAU/dam_c.h>		// for AXAU15
#include <ZCU106/zcu106lib.h>	// for ZCU106

#include "jparse.h"
#include "regjson.h"



extern int alex_eicroc(eicroc_c *eic) ;	// DUMMY


#endif

#include <sys/types.h>
#include <stdio.h>

/************ For any Board and ASIC **************/
#define RDO_AXAU15	0	// RBv1 implied
#define RDO_ZCU106	1

#define FEB_OMEGA	0	// OMEGA
#define FEB_1X3		1	// Jack's ROman Pot
#define FEB_2X2		2	// FTOF 2x2 ASIC

#define ASIC_EICROC0A	0	// EICROC0A
#define ASIC_EICROC1	1	// EICROC1
#define ASIC_EICROC2	2	// EICROC2
#define ASIC_EICROC0AF	8	// with metal-fix
#define ASIC_EICROC1F	9	// with metal-fix
#define ASIC_EICROC0	10	// EICROC0

#define I2C_EICROC1_DEV		0x40
#define I2C_EICROC0_DEV		0x00
#define I2C_EICROC0A_DEV	0x08


class dam_c ;	//forward declaration

class eicroc_c {
public:
	eicroc_c() { 
		dam = 0 ;	// will provoke an error
		usb_dev = 0 ;
		config_fname = 0 ;

		fmt_type = 0 ;
		rdo_type = 0 ;
		feb_type = 0 ;
		asic_type = 0 ;
		run_type = 0 ;
		asic_mask = 0 ;
		rdo_mode = 1 ;	// request configure
		mode = 1 ;	// request configure
	} ;
	~eicroc_c() { ; } ;

	u_int reg_w(u_int addr, u_int val) ;
	u_int reg_r(u_int addr) ;
	u_int reg_wp(u_int addr, int bit) ;
	u_int reg_ws(u_int addr, int bit) ;
	u_int reg_wc(u_int addr, int bit) ;

	u_short i2c_set_device(u_char dev) ;
	u_short i2c_wr(u_short addr, u_char val) ;
	u_short i2c_rd(u_short addr) ;

	const char *rdo2c() ;
	const char *feb2c() ;
	const char *asic2c() ;
	const char *rt2c() ;
	const char *fmt2c() ;

	int rdo_status() ;
	int init() ;	// setup 
	int send_config() ;
	int run_start(FILE *out, u_int num_events) ;
	int run_start(const char *fname, u_int num_events) ;
	int fmt_and_dump(int evt) ;

	int rdo_reset() ;
	int rdo_configure() ;
	int rdo_reg_dump() ;	// debugging

	int asic_reset(int how=3) ;
	int asic_configure() ;
	int asic_reg_dump() ;	// debugging

	// for AXAU readout
	dam_c *dam ;

	// general
	const char *usb_dev ;	// all boards can to USB
	int rdo_type ;	
	int asic_type ;
	int feb_type ;

	u_int asic_mask ;

	int run_type ;
	u_int mode ;
	u_int rdo_mode ;
	u_int rdo_id ;

	u_int fmt_type ;	// 0:classic ASCII like before Nov 26

	const char *config_fname ;	

	// RDO
	u_int fw_version ;
	u_int fw_flavor ;

	// EICROC configuration
	u_short i2c_dev ;
	int vref ;
	int vthr ;
	int glo_threshold ;
	int pulser_0 ;	// pulser 0 strength (the 6 bit one)

	u_int lane_mask ;

	int start_acq_to_cmd ;
	int cmd_to_end_acq ;

	u_int num_events ;

	// storage
	struct event_t {
		u_int hdr[16] ;
		u_int trl[16] ;
		u_char asic_mask ;	// asics in this packet

		struct asic_t {
			u_char id ;	// 0..3, for now

			u_int wc ;	// including header and trailer
			u_int trl_ix ;	// offset in dta
			u_int dta[9000] ;	// per ASIC
		} asic[4] ;

		// data is sent out
		// hdr, [wc(n), asic[n].dta], trl
	} event ;

	// EICROC I2C registers
	static int i2c_reg_cou ;
	struct i2c_reg_t {
		u_short reg ;
		u_char val ;
	} ;

	static struct i2c_reg_t i2c_regs[6000] ;

	static u_char i2c_glo_shadow[256] ;

	// loads the defaults from a python script
	static int open_py(const char *fname) ;

	// temporary hacks
	void eicroc0_hack() ;
private:
	u_short eicr_wr(u_short addr, u_char val) ;
	u_short eicr_rd(u_short addr) ;

	u_short i2c_first ;
	u_short i2c_last ;
} ;

#endif
