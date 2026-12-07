#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <netdb.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>


#include <LOG/rtsLog.h>
volatile int rtsLogLevel = 2 ;

#define DEFAULT_HOST "peta1"
#define DEFAULT_PORT "19000"
#define RCVBUF_SIZE  (4 * 1024 * 1024)   /* requested kernel receive buffer */
#define STDIO_BUF    (256 * 1024)        /* stdio buffer for the read side */

struct conn {
    int   fd;      /* the socket itself, read/write */
    FILE *in;      /* read side  (fdopen of fd)      */
    FILE *out;     /* write side (fdopen of dup(fd)) */
};

static int conn_open(struct conn *c, const char *host, const char *port) ;
static void conn_close(struct conn *c) ;
static int parse_hostport(const char *arg, char *host, size_t hsz,
                          char *port, size_t psz) ;
static int get_use_filename(const char *text, char *out, size_t outsize,
                     long *num, int *has_num) ;





int main(int argc, char **argv)
{
	char host[256], port[16];
	const char *hp = NULL;
	int opt;
	const char *ofname = 0 ;
	int text_mode = 0 ;

	while ((opt = getopt(argc, argv, "+H:f:D:t")) != -1) {
	switch (opt) {
        case 'H': 
		hp = optarg; 
		break;
	case 'f' :
		ofname = optarg ;
		break ;
	case 'D' :
		rtsLogLevel = atoi(optarg) ;
		break ;
	case 't' :
		text_mode = 1 ;
		break ;
        default:
		LOG(ERR,"usage: %s [-H host[:port]] [-D log_level] [-f outfile] -- remote flags", argv[0]);
		return 2;
        }
	}

	
	// get the host and port from -H
	if (parse_hostport(hp, host, sizeof host, port, sizeof port) < 0) {
		LOG(ERR,"bad -H argument: %s", hp ? hp : "");
		return 2;
	}

	signal(SIGPIPE, SIG_IGN);   /* get EPIPE from writes instead of dying */

	// connect
	struct conn c;
	if (conn_open(&c, host, port) < 0) {
		LOG(ERR,"connection failed to %s:%s [%s]",host,port,strerror(errno)) ;
		return 1;
	}


	
	LOG(INFO,"connected to %s:%s", host, port);


	// concatenate all the parameters after "--" into 1 string and pass it to the remote eicroc
	char cmd[256] ;
	cmd[0] = 0 ;
	for(int i=optind;i<argc;i++) {
		strcat(cmd,argv[i]) ;
		strcat(cmd," ") ;
	}

	if(cmd[0]==0) {	// oh, well... use defaults
		fprintf(c.out, "-R 1 -A 0 -F 0 -m 1\n");
	}
	else {
		fprintf(c.out, "%s\n",cmd);
	}

	fflush(c.out);	// goes to the remote gost...

	char buf[65536];
	
	FILE *ofile = 0 ;

	if(ofname) {
		ofile = fopen(ofname,"w") ;
		if(ofile==0) {
			LOG(ERR,"Can't create \"%s\" [%s]",ofname,strerror(errno)) ;
			return -1 ;
		}
	}
	else {
		ofile = stdout ;
	}

	if(text_mode) {
		LOG(WARN,"Entering text mode. Type quit to quit.") ;

		while(fgets(buf,sizeof(buf),stdin)!=0) {
			buf[strlen(buf)-1] = 0 ;
			LOG(TERR,"Read [%s]",buf) ;
			if(strstr(buf,"quit")) break ;

			fprintf(c.out,"%s\n",buf) ;
			fflush(c.out) ;
			// I support
			// i2c_wr 0xXX 0xX 
			// i2c_rd
			// run_start events
		}
	}


	// and now start reading from the socket
	LOG(INFO,"Waiting for ZCU") ;

	while(!feof(c.in)) {
		if(fgets(buf,sizeof(buf),c.in)==0) {
			LOG(NOTE,"Read 0?") ;
			continue ;
		}

		if(strstr(buf," [line ")) {		// signature of the LOG
			fprintf(stderr,"%s",buf) ;

			if(strstr(buf,"USE_FILENAME")) {
				long num = 0 ;
				int has_num = 0 ;
				char fname[256] ;

				if(ofile && ofile!=stdout) {	// don't close stdout!
					fclose(ofile) ;
					ofile = 0 ;
				}

				int ret = get_use_filename(buf, fname, sizeof(fname), &num, &has_num) ;

				LOG(TERR,"Using file \"%s\": ret %d, has_num %d, num %d",fname, ret,has_num,(int)num) ;
				ofile = fopen(fname,"w") ;
				if(ofile==0) {
					LOG(ERR,"filename [%s] [%s]",fname,strerror(errno)) ;
				}

			}

		}
		else if(strstr(buf,"STARTING_BINARY")) {	// for later use
			LOG(INFO,"Binary starting") ;
		}
		else {
			fprintf(ofile,"%s",buf) ;		// data to stdout
		}
	}

#if 0
	// this will be used for binary data later on...
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, c.in)) > 0) {
		LOG(TERR,"Read %d bytes",n) ;
	}

#endif


	conn_close(&c);

	LOG(INFO,"Done.") ;
	return 0;
}

/* Split "host:port" into host and port. Missing parts get the defaults.
   Accepts: host, host:port, :port, [v6addr], [v6addr]:port.
   A bare IPv6 literal (several colons, no brackets) is taken as host only. */
static int parse_hostport(const char *arg, char *host, size_t hsz,
                          char *port, size_t psz)
{
    const char *h = DEFAULT_HOST, *p = DEFAULT_PORT;
    size_t hlen = strlen(DEFAULT_HOST), plen = strlen(DEFAULT_PORT);

    if (arg && *arg) {
        const char *colon = NULL;

        if (arg[0] == '[') {
            const char *close = strchr(arg, ']');
            if (!close) return -1;
            h = arg + 1;
            hlen = (size_t)(close - h);
            if (close[1] == ':') colon = close + 1;
            else if (close[1] != '\0') return -1;
        } else {
            const char *first = strchr(arg, ':');
            if (first && first == strrchr(arg, ':'))
                colon = first;                 /* exactly one colon */
            h = arg;
            hlen = colon ? (size_t)(colon - arg) : strlen(arg);
        }

        if (hlen == 0) { h = DEFAULT_HOST; hlen = strlen(DEFAULT_HOST); }
        if (colon && colon[1]) { p = colon + 1; plen = strlen(p); }
    }

    if (hlen >= hsz || plen >= psz) return -1;
    memcpy(host, h, hlen); host[hlen] = '\0';
    memcpy(port, p, plen); port[plen] = '\0';
    return 0;
}

/* Connect to host:port. On success fills *c and returns 0, else -1. */
static int conn_open(struct conn *c, const char *host, const char *port)
{
    struct addrinfo hints, *res, *ai;
    int fd = -1, rc;

    memset(&hints, 0, sizeof hints);
    hints.ai_family   = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    rc = getaddrinfo(host, port, &hints, &res);
    if (rc) {
        LOG(ERR, "%s:%s: %s\n", host, port, gai_strerror(rc));
        return -1;
    }

    for (ai = res; ai; ai = ai->ai_next) {
        fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd < 0) continue;

        /* Must be set BEFORE connect(): the TCP window scale factor is
           negotiated in the SYN, so a later setsockopt can't raise the
           advertised window beyond what was agreed. */
        int sz = RCVBUF_SIZE;
        if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &sz, sizeof sz) < 0)
            perror("setsockopt(SO_RCVBUF)");

        if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0)
            break;

        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);

    if (fd < 0) {
        LOG(ERR, "cannot connect to %s:%s: %s",
                host, port, strerror(errno));
        return -1;
    }

    /* Linux silently caps the request at net.core.rmem_max and reports
       double the usable value, so show what we really got. */
    int got = 0;
    socklen_t len = sizeof got;
    if (getsockopt(fd, SOL_SOCKET, SO_RCVBUF, &got, &len) == 0)
        LOG(NOTE, "receive buffer: requested %d, got %d",
                RCVBUF_SIZE, got);

    /* Two FILE streams over the same socket: one for reading, one for
       writing. This avoids the fflush/fseek dance that a single "r+"
       stream would need between reads and writes. */
    int wfd = dup(fd);
    if (wfd < 0) { 
	LOG(ERR,"dup [%s]",strerror(errno)) ;
	close(fd); 
	return -1; 
    }

    c->fd  = fd;
    c->in  = fdopen(fd,  "r");
    c->out = fdopen(wfd, "w");
    if (!c->in || !c->out) {
        LOG(ERR,"fdopen [%s]",strerror(errno));
        if (c->in)  fclose(c->in);  else close(fd);
        if (c->out) fclose(c->out); else close(wfd);
        return -1;
    }

    setvbuf(c->in, NULL, _IOFBF, STDIO_BUF);   /* big reads, fewer syscalls */
    return 0;
}

static void conn_close(struct conn *c)
{
    fflush(c->out);
    fclose(c->out);    /* closes the dup'ed descriptor */
    fclose(c->in);     /* closes the socket; connection ends here */
    c->in = c->out = NULL;
    c->fd = -1;
}

/*
 * Finds "USE_FILENAME=<path> <number>" in 'text'.
 *
 * Path: copied into 'out' (size 'outsize').
 *   - quoted  ("..." or '...') : ends at the closing quote, spaces allowed
 *   - unquoted                  : ends at the first space/tab/end of line;
 *                                 a space can be kept by escaping it as "\ "
 *
 * Number: the word right after the path, if it is a whole decimal integer
 *   (optional sign). Stored in *num, and *has_num is set to 1; otherwise
 *   *has_num is 0. Either pointer may be NULL if you don't need it.
 *
 * Returns length of the path, or -1 if not found / empty / too long.
 */
static int get_use_filename(const char *text, char *out, size_t outsize,
                     long *num, int *has_num)
{
    static const char key[] = "USE_FILENAME=";
    const char *p;
    char *endp;
    long val;
    size_t len = 0;

    if (has_num) *has_num = 0;
    if (!text || !out || outsize == 0) return -1;
    out[0] = '\0';

    p = strstr(text, key);
    if (!p) return -1;
    p += sizeof(key) - 1;

    if (*p == '"' || *p == '\'') {
        /* Quoted: copy up to the matching quote (or end of string) */
        char q = *p++;
        while (*p && *p != q) {
            if (len + 1 >= outsize) { out[0] = '\0'; return -1; }
            out[len++] = *p++;
        }
        if (*p == q) p++;                           /* skip closing quote */
    } else {
        /* Unquoted: copy up to whitespace, "\ " is an escaped space */
        while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
            if (p[0] == '\\' && p[1] == ' ') p++;   /* drop the backslash */
            if (len + 1 >= outsize) { out[0] = '\0'; return -1; }
            out[len++] = *p++;
        }
    }
    out[len] = '\0';
    if (len == 0) return -1;

    /* Number: next word on the same line, must be digits only */
    while (*p == ' ' || *p == '\t') p++;
    if ((*p >= '0' && *p <= '9') || *p == '-' || *p == '+') {
        errno = 0;
        val = strtol(p, &endp, 10);
        if (endp != p && errno == 0 &&
            (*endp == '\0' || *endp == ' ' || *endp == '\t' ||
             *endp == '\r' || *endp == '\n')) {
            if (num) *num = val;
            if (has_num) *has_num = 1;
        }
    }

    return (int)len;
}
