connect -url tcp:127.0.0.1:3121
targets -set -nocase -filter {name =~"APU*"}
rst -system
after 3000
targets -set -filter {jtag_cable_name =~ "Digilent Zybo Z7 210351B80804A" && level==0} -index 1
fpga -file C:/Users/benteslp/Documents/A/zybo-z7-10-guitar-pedal/vitis_workspace/guitar_pedal_app/_ide/bitstream/guitar_pedal_hw.bit
targets -set -nocase -filter {name =~"APU*"}
loadhw -hw C:/Users/benteslp/Documents/A/zybo-z7-10-guitar-pedal/vitis_workspace/guitar_pedal_platform/export/guitar_pedal_platform/hw/guitar_pedal_hw.xsa -mem-ranges [list {0x40000000 0xbfffffff}]
configparams force-mem-access 1
targets -set -nocase -filter {name =~"APU*"}
source C:/Users/benteslp/Documents/A/zybo-z7-10-guitar-pedal/vitis_workspace/guitar_pedal_app/_ide/psinit/ps7_init.tcl
ps7_init
ps7_post_config
targets -set -nocase -filter {name =~ "*A9*#0"}
dow C:/Users/benteslp/Documents/A/zybo-z7-10-guitar-pedal/vitis_workspace/guitar_pedal_app/Debug/guitar_pedal_app.elf
configparams force-mem-access 0
targets -set -nocase -filter {name =~ "*A9*#0"}
con
