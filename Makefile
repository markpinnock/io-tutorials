# Top level useful Make targets for installation etc.

.PHONY: install-dependencies

install-dependencies:
	sudo apt update && sudo apt install build-essential strace man-db manpages-de
