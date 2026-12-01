set root [file normalize [file join [file dirname [info script]] ..]]
create_project trigger [file join $root build vivado_trigger5] -part xc7a100tfgg484-2 -force
set_property target_language Verilog [current_project]
add_files [concat [glob [file join $root rtl *.v]] [glob [file join $root rtl ftdi_245 *.v]]]
add_files -fileset constrs_1 [file join $root constraints trigger.xdc]
set_property top trigger_top [current_fileset]
launch_runs impl_1 -to_step write_bitstream -jobs 4
wait_on_run impl_1
open_run impl_1
report_timing_summary -file [file join $root build timing_summary.rpt]
report_drc -file [file join $root build drc.rpt]
report_cdc -file [file join $root build cdc.rpt]
report_bus_skew -file [file join $root build bus_skew.rpt]
if {[llength [get_drc_violations -filter {SEVERITY == "Critical Warning" || SEVERITY == "Error"}]] > 0} {
    error "Critical DRC violation; inspect build/drc.rpt"
}
if {[get_property STATUS [get_runs impl_1]] ne "write_bitstream Complete!"} {
    error "Implementation did not complete"
}
set worst_path [lindex [get_timing_paths -max_paths 1 -setup] 0]
if {$worst_path eq "" || [get_property SLACK $worst_path] < 0} {
    error "Timing failed; inspect build/timing_summary.rpt before using bitstream"
}
set worst_hold [lindex [get_timing_paths -max_paths 1 -hold] 0]
if {$worst_hold eq "" || [get_property SLACK $worst_hold] < 0} {
    error "Hold timing failed; inspect build/timing_summary.rpt"
}
source [file join $root scripts export_bin.tcl]
