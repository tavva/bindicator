CLI?=/opt/homebrew/bin/arduino-cli
PORT?=/dev/cu.usbmodem2101
BOARD?=esp32:esp32:esp32s3:CDCOnBoot=cdc,PartitionScheme=no_fs
OTA_HOST?=bindicator.local
OTA_BUILD_DIR?=build
SKETCH=$(shell ls *.ino | head -n 1)
hr=bash -c 'COLS=`tput cols 2>/dev/null || echo 80`;x=1;dots=""; while [ $$x -le $$COLS ]; do dots="$$dots""-"; x=$$(( $$x + 1 )); done; dots=$${dots:0:$$COLS}; echo $$dots;'

all: upload

compile:
	@${hr}
	@echo Building...
	@${hr}
	@${CLI} -v compile --fqbn $(BOARD) $(SKETCH)

nocache:
	@${hr}
	@echo Clean and build (no cache)
	@${hr}
	@${CLI} -v compile --clean --upload -p $(PORT) --fqbn $(BOARD) $(SKETCH)

upload:
	@${hr}
	@echo Building and uploading afterwards
	@${hr}
	@${CLI} -v compile --upload -p $(PORT) --fqbn $(BOARD) $(SKETCH)

just-upload:
	@${hr}
	@echo JUST UPLOADING!
	@${hr}
	@${CLI} upload -p $(PORT) --fqbn $(BOARD) $(SKETCH)

ota:
	@${hr}
	@echo Building firmware for OTA...
	@${hr}
	@${CLI} -v compile --fqbn $(BOARD) --output-dir $(OTA_BUILD_DIR) $(SKETCH)
	@$(MAKE) ota-upload

ota-upload:
	@${hr}
	@echo Uploading firmware over Wi-Fi to http://$(OTA_HOST)/api/ota...
	@${hr}
	@BIN="$(OTA_BUILD_DIR)/$(SKETCH).bin"; \
	if [ ! -f "$$BIN" ]; then echo "Error: $$BIN not found. Run 'make ota' first."; exit 1; fi; \
	SIZE=$$(stat -f%z "$$BIN" 2>/dev/null || stat -c%s "$$BIN"); \
	echo "Firmware: $$BIN ($$SIZE bytes)"; \
	curl --fail-with-body --progress-bar -H "Expect:" -H "X-Firmware-Size: $$SIZE" \
		-F "firmware=@$$BIN" "http://$(OTA_HOST)/api/ota"; \
	echo ""

update:
	@${hr}
	@echo Updating Arduino platform...
	@${hr}
	@${CLI} update
	@${CLI} upgrade

list:
	@${hr}
	@echo Listing all installed board's FQBN
	@${hr}
	@${CLI} board listall

monitor-once:
	@${hr}
	@echo Starting serial monitor...
	@${hr}
	@${CLI} monitor -p $(PORT) --fqbn $(BOARD)

monitor:
	@while true; do \
		make monitor-once; \
		echo "No connection, restarting..."; \
		sleep 1; \
	done

# Simulator targets
simulator:
	cd simulator && $(MAKE)

sim-run:
	cd simulator && $(MAKE) run

sim-clean:
	cd simulator && $(MAKE) clean

# Tests
test:
	cd tests && ./run_tests.sh

# 3D-printed enclosure: copies the design from the open nurb app and rebuilds the print files and pictures
NURB_PYTHON ?= $(HOME)/Library/Application Support/dev.nurb.desktop/env/bin/python
BLENDER ?= /Applications/Blender.app/Contents/MacOS/Blender

enclosure:
	"$(NURB_PYTHON)" enclosure/update_from_nurb.py
	"$(BLENDER)" -b --python-exit-code 1 -P enclosure/render.py

# Git hooks
hooks:
	git config core.hooksPath .githooks

.PHONY: all compile nocache upload just-upload ota ota-upload update list monitor-once monitor simulator sim-run sim-clean test enclosure hooks
