How to build external user code (such as e.g. alex_zcu.C)
==========================================================

1) It's all in the ALEX/Makefile and later in the AXAU/Makefile.
NONE of which you really need to modify.

2) Work on daqst3 (the server) in the ALEX directory where alex_zcu.C is

3) Type "make". This will compile alex_zcu.C into alex_zcu.o
and then automatically call the AXAU/Makefile which will do the
rest:
	link the alex_zcu.o into AXAU/eicroc

4) This step is only useful to check your syntax and that the chain
can build. AXAU/eicroc is an executable on the daqst3 machine but
NOT on petalinux. For the petalinux simply do

5) "make peta"
And this will 

	a) copy to the peta1 machine required sources (via scp; they go into the petalinux user's src directory)
	b) execute a "make" but on the peta1 machine (via ssh)
	c) copy ITS (peta1's) eicroc into ITS /RTS/bin directory (via ssh)

Which makes it ready for a "tdaq" call from daqst3.

I know, it sounds complicated but it is trivial
	a) make your changes to your alex_zcu.C as you normally would
	b) type "make"
	c) type "make peta"

and you can now use "tdaq" as before but with your code changes in place
on the peta1 machine.
You do NOT need to login into the petalinux machine at all!

