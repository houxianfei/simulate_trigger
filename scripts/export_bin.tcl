# Generate a nonvolatile SPI x4 image without connecting to or programming hardware.
set export_root [file normalize [file join [file dirname [info script]] ..]]
set export_checkpoint [file join $export_root build vivado_trigger5 trigger.runs impl_1 trigger_top_routed.dcp]
if {[current_design -quiet] eq ""} {
    if {![file exists $export_checkpoint]} {
        error "Routed checkpoint is missing. Run scripts/build.tcl first."
    }
    open_checkpoint $export_checkpoint
}
if {[get_property PART [current_design]] ne "xc7a100tfgg484-2"} {
    error "Unexpected device; this image is for XC7A100T FGG484 -2."
}
foreach check_type {setup hold} {
    set export_worst [lindex [get_timing_paths -max_paths 1 -$check_type] 0]
    if {$export_worst eq "" || [get_property SLACK $export_worst] < 0} {
        error "Cannot export flash image: $check_type timing did not pass."
    }
}
set_property CFGBVS VCCO [current_design]
set_property CONFIG_VOLTAGE 3.3 [current_design]
set_property CONFIG_MODE SPIx4 [current_design]
set_property BITSTREAM.CONFIG.SPI_BUSWIDTH 4 [current_design]
set_property BITSTREAM.CONFIG.CONFIGRATE 50 [current_design]
set_property BITSTREAM.CONFIG.SPI_FALL_EDGE YES [current_design]
set_property BITSTREAM.GENERAL.COMPRESS TRUE [current_design]
foreach {export_port export_pin} {
    camera_clk AA9 camera_clk_n AB10
    camera_trigger T16 camera_trigger_n U16
    camera_direction T14 camera_direction_n T15
    camera_trigger_copy[0] Y11 camera_trigger_copy_n[0] Y12
    camera_trigger_copy[1] AA10 camera_trigger_copy_n[1] AA11
    camera_trigger_copy[2] AB11 camera_trigger_copy_n[2] AB12
    camera_trigger_copy[3] W11 camera_trigger_copy_n[3] W12
} {
    set export_port_object [get_ports -quiet [list $export_port]]
    if {[llength $export_port_object] != 1 ||
        [get_property PACKAGE_PIN $export_port_object] ne $export_pin ||
        [get_property IOSTANDARD $export_port_object] ne "LVCMOS33"} {
        error "Fourteen-output pin check failed for $export_port ($export_pin). Rebuild the current RTL/XDC."
    }
}
set export_folder [file join $export_root output firmware]
file mkdir $export_folder
set export_bit [file join $export_folder camera_trigger.bit]
set export_bin [file join $export_folder camera_trigger.bin]
write_bitstream -force $export_bit
write_cfgmem -force -format bin -interface SPIx4 -size 16 \
    -loadbit [list up 0x00000000 $export_bit] -file $export_bin
report_io -file [file join $export_folder camera_trigger_io.rpt]
puts "Flash image: $export_bin"
puts "Flash: N25Q128, 16 MB, SPI x4, load address 0x00000000"
