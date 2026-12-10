ACLOCAL_AMFLAGS = -I m4
SUBDIRS = src

if DARWIN
appbundle:
	(cd src && $(MAKE) $(AM_MAKEFLAGS) $@)
endif

if HAVE_NSIS
nsisinst:
	(cd src && $(MAKE) $(AM_MAKEFLAGS) $@)
endif

EXTRA_DIST = tests/ft891_restart_test.py data/flrig-plus.svg data/flrig.png data/flrig.ico scripts/generate-icon.sh README.md BUILDING.md build.mk scripts/build-target.sh scripts/package-windows.py .github/workflows/build.yml docs/screenshots/cobalt-glass.png docs/screenshots/rigctl-server.png tests/rigctl_gui_test.py tests/rigctl_process_test.cxx tests/rigctl_server_test.py doxygen/user_src_doc/rigctl_server.txt tests/slider_snap_test.cxx scripts/import_hamlib_swr.py tests/ft891_swr_test.cxx tests/ft891_power_test.cxx tests/swr_calibration_test.cxx doxygen/user_src_doc/swr_calibration.txt
