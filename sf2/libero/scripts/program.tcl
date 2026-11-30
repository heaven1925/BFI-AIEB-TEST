# FlashPro5 ile programlama islemleri (Libero PROGRAMDEVICE).
#   scripts\fpga.ps1 info      -> DEVICE_INFO (karttaki tasarimin adi, imzasi; yalnizca okur)
#   scripts\fpga.ps1 program   -> PROGRAM (FPGA dokusunu yazar; eNVM'ye dokunmaz)
#   scripts\fpga.ps1 verify    -> VERIFY (karttaki icerigi projeyle karsilastirir)
# Arguman: <islem>  (DEVICE_INFO | PROGRAM | VERIFY | VERIFY_DIGEST | READ_IDCODE)

source [file join [file dirname [info script]] settings.tcl]

set action [string toupper [lindex $argv 0]]
if {[lsearch {DEVICE_INFO PROGRAM VERIFY VERIFY_DIGEST READ_IDCODE} $action] < 0} {
    fail "Gecersiz islem: '$action'"
}

open_project -file $prj_file -do_backup_on_convert 0
step "PROGRAMDEVICE: $action"
configure_tool -name {PROGRAMDEVICE} -params "prog_action:$action"
if {[catch {run_tool -name {PROGRAMDEVICE}} err]} { fail "PROGRAMDEVICE $action basarisiz: $err" }
close_project -save 0
puts "SCRIPT_TAMAM"
