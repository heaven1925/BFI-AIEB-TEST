# Programming actions with FlashPro5 (Libero PROGRAMDEVICE).
#   scripts\fpga.ps1 info      -> DEVICE_INFO (name and signature of the design on the board; read only)
#   scripts\fpga.ps1 program   -> PROGRAM (writes the FPGA fabric; does not touch eNVM)
#   scripts\fpga.ps1 verify    -> VERIFY (compares the board contents with the project)
# Argument: <action>  (DEVICE_INFO | PROGRAM | VERIFY | VERIFY_DIGEST | READ_IDCODE)

source [file join [file dirname [info script]] settings.tcl]

set action [string toupper [lindex $argv 0]]
if {[lsearch {DEVICE_INFO PROGRAM VERIFY VERIFY_DIGEST READ_IDCODE} $action] < 0} {
    fail "Invalid action: '$action'"
}

open_project -file $prj_file -do_backup_on_convert 0
step "PROGRAMDEVICE: $action"
configure_tool -name {PROGRAMDEVICE} -params "prog_action:$action"
if {[catch {run_tool -name {PROGRAMDEVICE}} err]} { fail "PROGRAMDEVICE $action failed: $err" }
close_project -save 0
puts "SCRIPT_DONE"
