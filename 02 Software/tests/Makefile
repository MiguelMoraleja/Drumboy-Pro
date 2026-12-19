# Host-side unit tests for hardware-independent firmware code.
#   make         build and run all tests (with address and undefined-behaviour sanitizers)

CXX      ?= g++
APP       = ../Drumboy-Pro-App-H723/Core/Library
CXXFLAGS  = -std=gnu++14 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -Imock -I$(APP)/Global -I$(APP)/Lcd
BUILD    ?= build

TESTS = test_fill test_routing test_beatlist test_euclid test_pitch test_preview test_songchain test_midi test_autosave test_beatnote test_undo test_crash test_laneview test_loadmeter test_filtercurve test_statusline test_sampleview test_dubmix test_dubview test_noteview test_pan test_pingpong test_samplepool test_dspmath test_atomicsave test_generator test_generatorview test_generatorscreens test_filescreens test_filesummary test_quantize test_quantizeview test_quantizescreens test_midicc test_lfomod test_performview test_lfoview test_quantizenow test_channelstrip test_chainview test_stageview test_automation test_autopan test_reverbtypes test_filterglide test_masterout test_reverbinput test_outputtone test_lfowave test_sampleread test_sdtest test_fxview test_fixedtext test_groove test_stemsplit test_stemcopy test_stemfat test_stemrecorder test_effectdsp

.PHONY: all clean
all: $(addprefix $(BUILD)/,$(TESTS))
	@for t in $^; do echo "== $$t"; ./$$t || exit 1; done

$(BUILD)/%: %.cpp $(wildcard $(APP)/Global/*.h $(APP)/Lcd/Font_*.h mock/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) $< -o $@

# test_stemfat runs the firmware's own FatFs (ff.c, its ffconf.h) on a card image: copied here with 32-bit integer types
# (as on the M7) and without the HAL includes of ffconf.h.
FATFS_SRC = ../Drumboy-Pro-App-H723/Middlewares/Third_Party/FatFs/src
FATFS_CONF = ../Drumboy-Pro-App-H723/FATFS/Target/ffconf.h
HOSTFATFS = $(BUILD)/fatfs
$(HOSTFATFS)/ff.o: $(FATFS_SRC)/ff.c $(FATFS_SRC)/ff.h $(FATFS_SRC)/diskio.h $(FATFS_SRC)/integer.h $(FATFS_SRC)/option/ccsbcs.c $(FATFS_CONF) $(APP)/Global/StemStripe.h
	@mkdir -p $(HOSTFATFS)/option
	cp $(FATFS_SRC)/ff.c $(FATFS_SRC)/ff.h $(FATFS_SRC)/diskio.h $(HOSTFATFS)/
	cp $(FATFS_SRC)/option/ccsbcs.c $(HOSTFATFS)/option/
	sed -e 's/typedef long\t\t\tLONG;/typedef int LONG;/' -e 's/typedef unsigned long\tDWORD;/typedef unsigned int DWORD;/' $(FATFS_SRC)/integer.h > $(HOSTFATFS)/integer.h
	grep -q 'typedef unsigned int DWORD;' $(HOSTFATFS)/integer.h
	sed -e '/#include "main.h"/d' -e '/#include "stm32h7xx_hal.h"/d' -e '/#include "bsp_driver_sd.h"/d' $(FATFS_CONF) > $(HOSTFATFS)/ffconf.h
	$(CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=all -I$(HOSTFATFS) -I$(APP)/Global -c $(HOSTFATFS)/ff.c -o $@
	$(CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=all -I$(HOSTFATFS) -c $(HOSTFATFS)/option/ccsbcs.c -o $(HOSTFATFS)/ccsbcs.o

$(BUILD)/test_stemfat: test_stemfat.cpp $(HOSTFATFS)/ff.o $(APP)/Global/StemStripe.h
	$(CXX) -I$(HOSTFATFS) $(CXXFLAGS) test_stemfat.cpp $(HOSTFATFS)/ff.o $(HOSTFATFS)/ccsbcs.o -o $@

clean:
	rm -rf $(BUILD)
