# Builds the project: synthesis -> place and route -> timing -> programming data.
# Exports the outputs (pin reports, bitstream, firmware) to the given folder.
#   scripts\fpga.ps1 build
# Arguments: <output_folder> <silicon_signature (8 hex digits)>

source [file join [file dirname [info script]] settings.tcl]

set out_dir   [file normalize [lindex $argv 0]]
set signature [lindex $argv 1]
if {$out_dir eq "" || ![regexp {^[0-9A-Fa-f]{1,8}$} $signature]} {
    fail "Usage: build.tcl <output_folder> <silicon_signature_hex>"
}
foreach sub {reports bitstream firmware} { file mkdir [file join $out_dir $sub] }

open_project -file $prj_file -do_backup_on_convert 0

proc run {tool} {
    step $tool
    if {[catch {run_tool -name $tool} err]} { fail "$tool failed: $err" }
    puts "  $tool done"
}

# Programming options: signature readable on the board as USERCODE
step "Programming options (silicon_signature = $signature)"
configure_tool -name {CONFIGURE_PROG_OPTIONS} -params {design_version:1} \
    -params "silicon_signature:$signature" -params {enable_auto_update:false} \
    -params {enable_prog_recovery:false}
# FPGA fabric only (eNVM is not touched; the design has no eNVM client)
configure_tool -name {GENERATEPROGRAMMINGFILE} -params {program_fabric:true} -params {program_security:false}

run SYNTHESIZE
run PLACEROUTE
run VERIFYTIMING

step "Pin reports"
export_pin_reports -export_dir [file join $out_dir reports] -pin_report_by_name {1} \
    -pin_report_by_pkg_pin {1} -bank_report {1} -io_report {1}

run GENERATEPROGRAMMINGDATA
run GENERATEPROGRAMMINGFILE

step "Exporting bitstream (STAPL)"
export_bitstream_file -file_name $prj_name -export_dir [file join $out_dir bitstream] -format {STP} \
    -master_file {FALSE} -encrypted_uek1_file {FALSE} -encrypted_uek2_file {FALSE} \
    -trusted_facility_file {TRUE} -trusted_facility_file_components {FABRIC}

step "Memory map"
if {[catch {run_tool -name {GENERATE_MEMORY_MAP}} err]} { puts "  (memory map could not be generated: $err)" }

step "Exporting firmware (sys_config + drivers)"
if {[catch {export_firmware -export_dir [file join $out_dir firmware] -create_project {0}} err]} {
    puts "WARNING: export_firmware failed: $err"
}

# Timing summary: copy the SmartTime reports to the output folder
foreach rpt [glob -nocomplain [file join $prj_dir designer $top_name *timing*.xml] \
                               [file join $prj_dir designer $top_name *_timing_*.rpt] \
                               [file join $prj_dir designer $top_name *_has_violation]] {
    file copy -force $rpt [file join $out_dir reports]
}

save_project
step "Build finished: $out_dir"
puts "SCRIPT_DONE"
