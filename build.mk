# Convenience entry points; each target must run on its matching host/toolchain.
.PHONY: macos linux windows
macos linux windows:
	bash scripts/build-target.sh $@
