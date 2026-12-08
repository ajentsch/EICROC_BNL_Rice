#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <math.h>

#include <LOG/rtsLog.h>
volatile int rtsLogLevel = 2 ;

#include <ZCU106/eicroc_decoder_c.h>

static eicroc_decoder_c decoder ;

static int evts  ;
static int run_type ;


static u_char lane_use[32] ;

static float ped[32], rms[32] ;


static int ana() 
{

	for(int c=0;c<decoder.col_max;c++) {


	if(decoder.lane_had_bits[c/4]) {
		lane_use[c] = 1 ;
	}



	for(int r=0;r<decoder.row_max;r++) {
		u_int flag = 0 ;		
		

		for(int t=0;t<8;t++) {
			u_int adc = decoder.pixel[c][r].adc[t] ;
//			u_int tdc = decoder.pixel[c][r].tdc[t] ;
//			int discr = decoder.pixel[c][r].discr[t] ;



			float adc_sub = (float)adc - ped[r] ;

//			printf("Row %d, tb %d = %.1f\n",r,t,adc_sub) ;

			if(adc_sub>(1.8*rms[r])) {
				flag++ ;
			}


		}

		if(flag) {
			for(int t=0;t<8;t++) {


				u_int adc = decoder.pixel[c][r].adc[t] ;
				u_int tdc = decoder.pixel[c][r].tdc[t] ;
				int discr = decoder.pixel[c][r].discr[t] ;

				float adc_sub = (float)adc - ped[r] ;

				//printf("evt %d, row %d tb %d = %d %.3f %d %d\n",evts,r,t,flag,adc_sub,tdc,discr) ;

				printf("%d,%d,%d,%.1f\n",evts,r,t,adc_sub) ;
			}

		}


	}}

	evts++ ;

	return 0 ;
}


int main(int argc, char *argv[])
{
	int c;
	int first = 1 ;

	// setup
	decoder.is_fcmd = 1 ;

	while((c=getopt(argc,argv,"Et:D:")) != EOF) {
	switch(c) {
	case 'E' :
		decoder.is_fcmd = 0 ;	// use legacy DOUT, not SDOUT
		break ;
	case 't' :
		run_type = atoi(optarg) ;
		break ;
	case 'D' :
		rtsLogLevel = atoi(optarg) ;
		break ;
	}
	}

	// load pedestals
	FILE *fped = fopen("ped","r") ;
	while(!feof(fped)) {
		char buff[256] ;

		if(fgets(buff,sizeof(buff),fped)==0) continue ;

		if(strstr(buff,"mean")) ;
		else continue ;

		// C  0, R  5: mean 158.785, sigma 26.846, flag 0x00

		int col, row ;
		float mean, sigma ;

		int ret = sscanf(buff,"C %d, R %d: mean %f, sigma %f",&col,&row,&mean,&sigma) ;

		if(ret != 4) continue ;

		ped[row] = mean ;
		rms[row] = sigma ;

//		printf("Ped %d = %f +- %f\n",row,mean,sigma) ;

	}
	fclose(fped) ;

	// start a new event...
	decoder.evt_start() ;


	printf("Evt,Row,Tb,ADC\n") ;

	while(!feof(stdin)) {	// read from stdin

	char buff[256] ;

	if(fgets(buff,sizeof(buff),stdin)==0) continue ;

	int ret = decoder.decode(buff) ;

	if(ret==3) {	// flags end of event, let's do something with the event data
		if(first) {
			LOG(INFO,"ASIC type %d, words %d",decoder.asic_type,decoder.word_cou) ;
			first = 0 ;
		}
		ana() ;

		// Restart a new event: REQUIRED!
		decoder.evt_start() ;
	}


	}	// fgets...


//	ped_calc() ;

	return 0 ;
}
