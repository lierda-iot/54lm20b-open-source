# CMake/Kconfig remain the actual Zephyr build system.
NCS_VERSION ?= v3.4.0
export NCS_VERSION
PRISTINE ?= never
export PRISTINE

.PHONY: all build app sqspi lcd demo_lcd lcd-bench codec demo_codec aliro test help
all: build

build:
	./examples/nrf54LM20B/demo/dzbj/build.sh

app: build

aliro:
	./examples/nrf54L15-DK/demo/demo_aliro/build.sh

lcd demo_lcd:
	./examples/nrf54LM20B/demo/lcd/build.sh

lcd-bench:
	BUILD_DIR="$(CURDIR)/gccout/demo_lcd/$(NCS_VERSION)/benchmark" ./examples/nrf54LM20B/demo/lcd/build.sh -- -DCONFIG_LCD_VIDEO_BENCH=n -DCONFIG_LCD_DEMO_ANIMATION=n

sqspi:
	./examples/nrf54LM20B/demo/sqspi/build.sh

codec demo_codec:
	bash ./examples/nrf54LM20B/demo/codec/build.sh

test:
	python3 component/thirdparty/aliro/opensdk/tests/check_source_layout.py
	python3 component/thirdparty/aliro/opensdk/tests/run_host_test.py
	python3 component/driver/lcd/tests/run_host_test.py

help:
	@echo "Builds are incremental by default; append PRISTINE=always for a clean build"
	@echo "make build (or app): LVGL watch application"
	@echo "make sqspi: independent sQSPI smoke test"
	@echo "make lcd: GC9B72 demo selected by prj.conf (video benchmark or animation)"
	@echo "make lcd-bench: GC9B72 refresh benchmark in a separate output directory"
	@echo "make aliro: nRF54L15 DK Matter + Aliro (sysbuild)"
	@echo "make codec: ES8311 1 kHz playback test"
	@echo "make test: host Aliro and display API regression tests"
