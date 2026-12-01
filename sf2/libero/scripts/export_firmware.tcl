# Firmware export only (sys_config + MSS/fabric drivers). No build required.
#   scripts\fpga.ps1 firmware
# Argument: <output_folder>

source [file join [file dirname [info script]] settings.tcl]

set out_dir [file normalize [lindex $argv 0]]
file mkdir $out_dir
open_project -file $prj_file -do_backup_on_convert 0
step "export_firmware -> $out_dir"
if {[catch {export_firmware -export_dir $out_dir -create_project {0}} err]} { fail "export_firmware: $err" }
close_project -save 0
puts "SCRIPT_DONE"
