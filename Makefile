# CMake/Kconfig remain the actual Zephyr build system.
NCS_VERSION ?= v3.4.0
export NCS_VERSION

.PHONY: all build app sqspi test help
all: build

build:
	./examples/nrf54LM20B/demo/demo_dzbj/build.sh

app: build

sqspi:
	BUILD_DIR="$(CURDIR)/gccout/demo_dzbj/$(NCS_VERSION)/sqspi" ./examples/nrf54LM20B/demo/demo_dzbj/build.sh -- -DCONFIG_APP_SQSPI_TEST=y -DCONFIG_APP_LVGL_TRIAL=n

test:
	python3 examples/nrf54LM20B/demo/demo_dzbj/tests/display/run_host_test.py
	python3 examples/nrf54LM20B/demo/demo_dzbj/tests/trial_ui/run_host_test.py

help:
	@echo "make build (or app): LVGL watch application"
	@echo "make sqspi: independent sQSPI smoke test"
	@echo "make test: existing host display and UI regression tests"
