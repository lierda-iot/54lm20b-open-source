# Run with `make -f Recipes`.
#
# You can get help with `make -f Recipes help`.

ROOT_DIR=$(shell git rev-parse --show-toplevel)
UTESTS_DIR=utest
BUILD_SAN_DIR=utest/build-san
BUILD_COV_DIR=utest/build-cov
CMAKE_COMPILE_CMD=$(BUILD_SAN_DIR)/compile_commands.json

#
# Include-What-You-Use (IWYU) variables.
#
IWYU=include-what-you-use
IWYU_VERSION=0.18
IWYU_COMPILE_CMD=$(BUILD_SAN_DIR)/iwyu/compile_commands.json
IWYU_TOOL_OPTIONS=-Xiwyu --error=1 -Xiwyu --mapping_file=$(ROOT_DIR)/tools/iwyu/gtest.imp
IWYU_TOOL_ARGS=-j 8 -p $(dir $(IWYU_COMPILE_CMD)) . -- $(IWYU_TOOL_OPTIONS)
IWYU_TOOL_REPORT=$(BUILD_SAN_DIR)/iwyu/report.txt
ifneq (, $(shell which iwyu_tool.py))
# Scripts available by iwyu source repository.
IWYU_TOOL=iwyu_tool.py
IWYU_FIX=fix_includes.py
else ifneq (, $(shell which iwyu_tool))
# Scripts are available when distribution package are installed.
# Command line: 'sudo apt install iwyu'
# Notes:
# - Recent Ubuntu/Debian provides the 0.18 version.
# - Ubuntu 22.04 LTS is based on previous testing version of debian.
#   So the package is too old.
IWYU_TOOL=iwyu_tool
IWYU_FIX=fix_include
endif

#
# Kernel doc variables.
#
KERNEL_DOC?=$(ROOT_DIR)/tools/kernel-doc
KERNEL_CMD=$(KERNEL_DOC) -Werror -none

all: build-san $(EXTRA_BUILDS:%=build-san-%)

cmake: cmake-san cmake-cov \
	$(EXTRA_BUILDS:%=cmake-san-%) $(EXTRA_BUILDS:%=cmake-cov-%)

test: test-san $(EXTRA_BUILDS:%=test-san-%)

ifeq (, $(EXTRA_BUILDS))
cov: build-cov
else
LCOV_CONFIG=--config-file $(ROOT_DIR)/tools/cmake/lcovrc
cov: build-cov $(EXTRA_BUILDS:%=build-cov-%)
	lcov $(LCOV_CONFIG) \
		$(EXTRA_BUILDS:%=-a $(BUILD_COV_DIR)-%/utest.info) \
		-a $(BUILD_COV_DIR)/utest.info \
		-o $(BUILD_COV_DIR)/aggregated_utest.info
	genhtml $(LCOV_CONFIG) $(BUILD_COV_DIR)/aggregated_utest.info \
		-o $(BUILD_COV_DIR)/aggregated_utest_html
endif

clean: clean-san clean-cov \
	$(EXTRA_BUILDS:%=clean-san-%) $(EXTRA_BUILDS:%=clean-cov-%)

$(BUILD_SAN_DIR) cmake-san:
	cmake -S $(UTESTS_DIR) -B $(BUILD_SAN_DIR) -G Ninja -DQTEST_MODE=SANITY -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_BUILD_TYPE=Debug

$(BUILD_COV_DIR) cmake-cov:
	cmake -S $(UTESTS_DIR) -B $(BUILD_COV_DIR) -G Ninja -DQTEST_MODE=COVERAGE -DCMAKE_BUILD_TYPE=Debug

build-san: | $(BUILD_SAN_DIR)
	cmake --build $(BUILD_SAN_DIR) $(BUILDFLAGS)

build-cov: | $(BUILD_COV_DIR)
	cmake --build $(BUILD_COV_DIR) $(BUILDFLAGS) -t utest_coverage

test-san: build-san
	./$(BUILD_SAN_DIR)/utest $(TESTFLAGS)

clean-san:
	rm -fr $(BUILD_SAN_DIR)

clean-cov:
	rm -fr $(BUILD_COV_DIR)

define build_template
$$(BUILD_SAN_DIR)-$1 cmake-san-$1:
	cmake -S $$(UTESTS_DIR) -B $$(BUILD_SAN_DIR)-$1 -G Ninja -DQTEST_MODE=SANITY -DCMAKE_EXPORT_COMPILE_COMMANDS=ON $$($1_CMAKEFLAGS)

$$(BUILD_COV_DIR)-$1 cmake-cov-$1:
	cmake -S $$(UTESTS_DIR) -B $$(BUILD_COV_DIR)-$1 -G Ninja -DQTEST_MODE=COVERAGE $$($1_CMAKEFLAGS)

build-san-$1: | $$(BUILD_SAN_DIR)-$1
	cmake --build $$(BUILD_SAN_DIR)-$1 $$(BUILDFLAGS)

build-cov-$1: | $$(BUILD_COV_DIR)-$1
	cmake --build $$(BUILD_COV_DIR)-$1 $$(BUILDFLAGS) -t utest_coverage

test-san-$1: build-san-$1
	./$$(BUILD_SAN_DIR)-$1/utest $$(TESTFLAGS) $$($1_TESTFLAGS)

clean-san-$1:
	rm -fr $$(BUILD_SAN_DIR)-$1

clean-cov-$1:
	rm -fr $$(BUILD_COV_DIR)-$1

endef
$(foreach build,$(EXTRA_BUILDS),$(eval $(call build_template,$(build))))

check: check_format check_doc

check_format:
	$(ROOT_DIR)/tools/check-format .

check_doc:
	git ls-files "*.[ch]" | grep -v "$(UTESTS_DIR)/" | xargs $(KERNEL_CMD)

$(CMAKE_COMPILE_CMD): cmake-san

$(IWYU_COMPILE_CMD): $(CMAKE_COMPILE_CMD)
	@mkdir -p $(dir $@)
	@sed "s/-Wno-unused-but-set-variable //g" $< > $@

check_iwyu_version:
	@if which $(IWYU) > /dev/null; then \
	  $(IWYU) --version; \
	else \
	  echo "'$(IWYU)' is not installed."; \
	  echo "To install '$(IWYU)' in '$(IWYU_VERSION)' do:"; \
	  echo "- 'apt install iwyu' except Ubuntu 22.04"; \
	  echo "- For Ubuntu 22.04, see user manual documentation"; \
	  exit 1; \
	fi
	@if [ "`$(IWYU) --version | awk '{print $$2}'`" != "$(IWYU_VERSION)" ]; then \
	  echo "IWYU version is not $(IWYU_VERSION)"; \
	  exit 1; \
	fi

# Extra coding formatting, which is not managed by other tools
extra_format:
	@$(ROOT_DIR)/tools/extra_format.py

quwbs: | $(BUILD_SAN_DIR)
	cmake --build $(BUILD_SAN_DIR) $(BUILDFLAGS) -- $@

config_manager_plugins_mac_config: | $(BUILD_SAN_DIR)
	cmake --build $(BUILD_SAN_DIR) $(BUILDFLAGS) -- $@

check_includes: check_iwyu_version $(IWYU_COMPILE_CMD)
	$(IWYU_TOOL) $(IWYU_TOOL_ARGS)

fix_includes: check_iwyu_version $(IWYU_COMPILE_CMD)
	$(IWYU_TOOL) $(IWYU_TOOL_ARGS) | tee $(IWYU_TOOL_REPORT)
	$(IWYU_FIX) --noreorder --nocomments < $(IWYU_TOOL_REPORT)

help:
	@echo "all          - build program"
	@echo "test         - build and run tests"
	@echo "cov          - build and run tests with coverage analysis"
	@echo "clean        - remove generated files"
	@echo "cmake        - run cmake to create the build tree"
	@echo "extra_format - apply extra formatting rules"
	@echo "fix_includes - apply include-what-you-use"
	@echo ""
	@echo "check_includes - run include-what-you-use"
	@echo "check_format   - run clang-format"
	@echo "check_doc      - check kernel-doc comments"
	@echo "check          - run all checks"

.PHONY: check_iwyu_version
