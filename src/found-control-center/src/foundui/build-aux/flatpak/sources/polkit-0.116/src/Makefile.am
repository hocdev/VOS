
SUBDIRS = polkit polkitagent programs

if BUILD_POLKITD
SUBDIRS += polkitbackend
endif

if BUILD_EXAMPLES
SUBDIRS += examples
endif

clean-local :
	rm -f *~

-include $(top_srcdir)/git.mk
