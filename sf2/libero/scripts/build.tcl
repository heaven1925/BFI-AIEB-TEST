# Projeyi derler: sentez -> yerlesim/yonlendirme -> zamanlama -> programlama verisi.
# Ciktilari (pin raporu, bitstream, firmware) verilen klasore aktarir.
#   scripts\fpga.ps1 build
# Argumanlar: <cikti_klasoru> <silicon_signature (8 hex)>

source [file join [file dirname [info script]] settings.tcl]

set out_dir   [file normalize [lindex $argv 0]]
set signature [lindex $argv 1]
if {$out_dir eq "" || ![regexp {^[0-9A-Fa-f]{1,8}$} $signature]} {
    fail "Kullanim: build.tcl <cikti_klasoru> <silicon_signature_hex>"
}
foreach sub {reports bitstream firmware} { file mkdir [file join $out_dir $sub] }

open_project -file $prj_file -do_backup_on_convert 0

proc run {tool} {
    step $tool
    if {[catch {run_tool -name $tool} err]} { fail "$tool basarisiz: $err" }
    puts "  $tool tamam"
}

# Programlama secenekleri: kartta USERCODE olarak okunabilen imza
step "Programlama secenekleri (silicon_signature = $signature)"
configure_tool -name {CONFIGURE_PROG_OPTIONS} -params {design_version:1} \
    -params "silicon_signature:$signature" -params {enable_auto_update:false} \
    -params {enable_prog_recovery:false}
# Yalnizca FPGA dokusu (eNVM'ye dokunulmaz; tasarimda eNVM istemcisi yok)
configure_tool -name {GENERATEPROGRAMMINGFILE} -params {program_fabric:true} -params {program_security:false}

run SYNTHESIZE
run PLACEROUTE
run VERIFYTIMING

step "Pin raporlari"
export_pin_reports -export_dir [file join $out_dir reports] -pin_report_by_name {1} \
    -pin_report_by_pkg_pin {1} -bank_report {1} -io_report {1}

run GENERATEPROGRAMMINGDATA
run GENERATEPROGRAMMINGFILE

step "Bitstream (STAPL) aktariliyor"
export_bitstream_file -file_name $prj_name -export_dir [file join $out_dir bitstream] -format {STP} \
    -master_file {FALSE} -encrypted_uek1_file {FALSE} -encrypted_uek2_file {FALSE} \
    -trusted_facility_file {TRUE} -trusted_facility_file_components {FABRIC}

step "Bellek haritasi"
if {[catch {run_tool -name {GENERATE_MEMORY_MAP}} err]} { puts "  (bellek haritasi uretilemedi: $err)" }

step "Firmware (sys_config + suruculer) aktariliyor"
if {[catch {export_firmware -export_dir [file join $out_dir firmware] -create_project {0}} err]} {
    puts "UYARI: export_firmware basarisiz: $err"
}

# Zamanlama ozeti: SmartTime raporlarini cikti klasorune kopyala
foreach rpt [glob -nocomplain [file join $prj_dir designer $top_name *timing*.xml] \
                               [file join $prj_dir designer $top_name *_timing_*.rpt] \
                               [file join $prj_dir designer $top_name *_has_violation]] {
    file copy -force $rpt [file join $out_dir reports]
}

save_project
step "Derleme bitti: $out_dir"
puts "SCRIPT_TAMAM"
