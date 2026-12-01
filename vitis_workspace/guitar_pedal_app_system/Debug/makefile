#
# This file was created by Xilinx Vitis tool.
#


#
# tools
#

RM = rm -f
RMDIR = rm -rf

#
# variables
#

SDCARD_GEN = sdcard_gen
GENERATE_BIF = ::scw::generate_bif

XPFM_PATH = C:/Users/benteslp/Documents/A/zybo-z7-10-guitar-pedal/vitis_workspace/guitar_pedal_platform/export/guitar_pedal_platform/guitar_pedal_platform.xpfm
SYS_CONFIG = guitar_pedal_platform
DOMAINS = standalone_domain
BIF_PATH = C:/Users/benteslp/Documents/A/zybo-z7-10-guitar-pedal/vitis_workspace/guitar_pedal_app_system/Debug/system.bif

BITSTREAM_PATH = C:/Users/benteslp/Documents/A/zybo-z7-10-guitar-pedal/vitis_workspace/guitar_pedal_app/_ide/bitstream/guitar_pedal_hw.bit
SD_FILES = --elf C:/Users/benteslp/Documents/A/zybo-z7-10-guitar-pedal/vitis_workspace/guitar_pedal_app/Debug/guitar_pedal_app.elf,ps7_cortexa9_0

#
# primary build targets
#

all: sd_card

sd_card:
	-@echo Generating bif file for the system project
	generate_system_bif.bat 63641 ${XPFM_PATH} ${DOMAINS} ${BIF_PATH}
	${SDCARD_GEN} --xpfm ${XPFM_PATH} --sys_config ${SYS_CONFIG} --bif ${BIF_PATH} --bitstream ${BITSTREAM_PATH} ${SD_FILES}

clean:
	$(RMDIR) ./_sds
	${RMDIR} sd_card
	${RM} system.bif

.PHONY: all sd_card clean


