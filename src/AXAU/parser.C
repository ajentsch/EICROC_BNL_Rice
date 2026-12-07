#include <stdio.h>
#include <sys/types.h>

#include <LOG/rtsLog.h>

static u_int data[100000] ;
static int data_cou ;

u_int hdr1[16], hdr2[16], trl[16] ;
u_int padding[16] ;

static u_char asic[400000] ;

int main()
{
	while(!feof(stdin)) {
	char buff[128] ;

	int line, evt ;
	u_int datum ;

	if(fgets(buff,sizeof(buff),stdin)==0) continue ;

	int ret = sscanf(buff,"Evt %d: %d = 0x%X",&evt,&line,&datum) ;
	if(ret!=3) continue ;

	data[line] = datum ;
	data_cou = line ;

	}

	// header 1
	for(int i=0;i<16;i++) {
		hdr1[i] = data[i] ;
	}

	if((data[16]&0xFFFF0000) != 0x88CD0000) {
		LOG(ERR,"data16") ;
	}
	else {
		LOG(INFO,"Start of ASIC packet at %d = 0x%08X",16,data[16]) ;
	}

	int asic_start_i = 17 ;
	int asic_end_i = -1 ;

//	for(int i=17;i<30;i++) {
//		if(data[i] != 0) {
//			LOG(TERR,"First datum 0x%08X at %d",data[i],i) ;
//			asic_start_i = i ;
//			break ;
//		}
//	}

	for(int i=asic_start_i;i<data_cou;i++) {
		if((data[i]&0xFFFF0000)==0x44760000) {
			asic_end_i = i - 1 ;
			LOG(INFO,"End of ASIC packet at %d",i,data[i]) ;
		}
	}
	
	if(asic_end_i<0) {
		LOG(ERR,"No End-of-ASIC packet!") ;
	}

	// skip padding and search for trl
	int trl_start = 0 ;
	for(int i=asic_end_i+2;i<data_cou;i++) {
		if(data[i]==0xCDEF0001) {	// start of trailer
			trl_start = i ;
			break ;
		}
		printf("Padding at %d = 0x%08X\n",i,data[i]) ;
	}

	for(int i=0;i<16;i++) {
		trl[i] = data[trl_start+i] ;
	}

	for(int i=0;i<16;i++) {
		hdr2[i] = data[trl_start+16+i] ;
	}

	for(int i=0;i<16;i++) {
		printf("Hdr %2d = 0x%08X, 0x%08X; Trl 0x%08X\n",i,
		       hdr1[i],hdr2[i],trl[i]) ;
	}

	printf("ASIC %d..%d\n",asic_start_i,asic_end_i) ;

	int asic_c = 0 ;
	for(int i=asic_start_i;i<asic_end_i;i++) {
//		printf("ASIC %d 0x%08X\n",i,data[i]) ;

		for(int j=0;j<24;j++) {
			asic[asic_c++] = (data[i]>>j)&1 ;
		}

//		asic[asic_c++] = data[i]&0xFF ;
//		asic[asic_c++] = (data[i]>>8)&0xFF ;
//		asic[asic_c++] = (data[i]>>16)&0xFF ;
	}


	int asic_start = -1 ;
	for(int i=0;i<asic_c;i++) {	
		if(asic[i]) {
			asic_start = i ;
			break ;
		}
	}

	int d_cou = 0 ;
	for(int i=asic_start;i<asic_c;i++) {
		const char *c ;

		if((d_cou%8)==0) c=" *" ;
		else c = "" ;

		printf("%d (%d) = %d %s\n",d_cou,i,asic[i],c) ;
		d_cou++ ;
	}

		
	
	for(int pix=0;pix<128;pix++) {
		u_char datum = 0 ;
		int b_cou = 7 ;
		for(int i=asic_start;i<(asic_start+203*8);i++) {
			printf("b_cou %d, asic %d\n",b_cou,asic[i]) ;
			datum |= asic[i]<<b_cou ;
			if(b_cou==0) {
				b_cou=7 ;
				printf("Byte %d 0x%02X\n",i,datum) ;
				datum = 0 ;
			}
			else b_cou-- ;
		}

		asic_start += 203*8+3 ;

	}


#if 0


	for(int i=asic_start;i<asic_c;i++) {
		u_char datum = 0 ;

		for(int j=0;j<8;j++) {
			if(asic[i+j]) {
				datum |= 1<<(7-j) ;
				printf("1") ;
			}
			else printf("0") ;
		}
		printf("\n") ;

		printf("%d 0x%02x\n",d_cou,datum) ;


		if(d_cou==200005) {
			d_cou = 0 ;
			i += 4 ;
		}
		else {
			d_cou++ ;
		}

		i += 8 ;
	}
#endif

	return 0 ;
}

	
		
