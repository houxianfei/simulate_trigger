set root [file normalize [file join [file dirname [info script]] ..]]
exec xvlog [file join $root rtl trigger_engine.v] [file join $root sim tb_trigger_engine.v]
exec xelab tb_trigger_engine -s tb_trigger_engine_sim
set result [exec xsim tb_trigger_engine_sim -runall]
puts $result
if {[string first "PASS trigger_engine" $result] < 0} {
    error "trigger_engine simulation did not pass"
}
exec xvlog -sv [file join $root rtl control_register.v] [file join $root sim tb_control_register.sv]
exec xelab tb_control_register -s tb_control_register_sim
set result [exec xsim tb_control_register_sim -runall]
puts $result
if {[string first "PASS control_register" $result] < 0} {
    error "control_register simulation did not pass"
}
exec xvlog -sv [file join $root rtl USB_axi4lite.v] [file join $root rtl usb_command_assembler.v] [file join $root rtl trigger_core.v] [file join $root sim tb_trigger_core.sv]
exec xelab tb_trigger_core -s tb_trigger_core_sim
set result [exec xsim tb_trigger_core_sim -runall]
puts $result
if {[string first "PASS trigger_core" $result] < 0} {
    error "control protocol integration simulation did not pass"
}
exec xvlog [file join $root rtl signal_outputs.v] [file join $root sim tb_signal_outputs.v] [file join $::env(XILINX_VIVADO) data verilog src glbl.v]
exec xelab tb_signal_outputs glbl -L unisims_ver -s tb_signal_outputs_sim
set result [exec xsim tb_signal_outputs_sim -runall]
puts $result
if {[string first "PASS signal_outputs" $result] < 0} {
    error "complementary output simulation did not pass"
}
