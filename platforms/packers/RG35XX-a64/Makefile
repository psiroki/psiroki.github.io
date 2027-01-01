PROJECT_ROOT ?= $(shell realpath ../../..)
BUILD_DIR ?= $(PROJECT_ROOT)/build/platforms/a64
PLATFORMS_DIR ?= $(shell realpath "`dirname "$(BUILD_DIR)"`")
ASSETS_DIR := $(PROJECT_ROOT)/assets
PACKER_DIR := $(shell pwd)

# The font itself is inside the program.
ASSETS := $(ASSETS_DIR)/Rajdhani-OFL.txt
ZIP_PACKAGE := $(PLATFORMS_DIR)/nocturnia_rg35xx_muos.zip
EXECUTABLE := $(BUILD_DIR)/target/nocturnia

.PHONY: package

package: $(ZIP_PACKAGE)
	@echo Project root: $(PROJECT_ROOT)
	@echo Target path: $(BUILD_DIR)

$(ZIP_PACKAGE): $(ASSETS) $(EXECUTABLE)
	mkdir -p "$(BUILD_DIR)/ports/nocturnia/assets"
	mkdir -p "$(BUILD_DIR)/ROMS/PORTS"
	@echo Assets: $(ASSETS)
	$(if $(strip $(ASSETS)),cp $(ASSETS) "$(BUILD_DIR)/ports/nocturnia/assets/")
	cp "$(BUILD_DIR)/target/nocturnia" "$(BUILD_DIR)/ports/nocturnia/"
	cp "$(PACKER_DIR)/Nocturnia.sh" "$(BUILD_DIR)/ROMS/PORTS/"
	rm -f "$(ZIP_PACKAGE)"
	(cd "$(BUILD_DIR)"; zip -r "$(ZIP_PACKAGE)" ROMS ports)
