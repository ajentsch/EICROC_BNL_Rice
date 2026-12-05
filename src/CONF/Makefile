
include ../rtsmakefile.def

TARGET ?= petalinux@peta1
DEST ?= /RTS/conf

PW ?= user

scp: 
	sshpass -p '$(PW)' scp -p -o StrictHostKeyChecking=no * $(TARGET):$(DEST)/

