# Common project settings, sourced by the other Libero scripts.
# Script folder: fpga/project. Generated project folder: fpga/work/<prj_name> (not version controlled).
# Package layout: fpga/rtl (HDL), fpga/rtl/a429_ipcore (external IP), fpga/constraints (pin map CSV).

set script_dir [file normalize [file dirname [info script]]]
set libero_dir [file dirname $script_dir]

set prj_name    {sf2_aieb}
set prj_family  {SmartFusion2}
set prj_die     {M2S090TS}
set prj_package {484 FBGA}
set prj_speed   {-1}
set prj_voltage {1.2}
set prj_range   {COM}

set top_name    {aieb_top}
set sb_name     {aieb_sb}
set sb_inst     {aieb_sb_0}

set work_dir    [file join $libero_dir work]
set prj_dir     [file join $work_dir $prj_name]
set prj_file    [file join $prj_dir ${prj_name}.prjx]
set pin_csv     [file join $libero_dir constraints aieb_sf2_pins.csv]
set rtl_dir     [file join $libero_dir rtl]
set ext_ip_dir  [file join $rtl_dir a429_ipcore a429_ipcore hdl]

# Reads the pin map (CSV); returns one column-name -> value dictionary per row.
proc read_pin_csv {path} {
    set f [open $path r]
    set lines [split [string trim [read $f]] "\n"]
    close $f
    set header [split [string trim [lindex $lines 0]] ","]
    set rows {}
    foreach line [lrange $lines 1 end] {
        set line [string trim $line]
        if {$line eq ""} { continue }
        set vals [split $line ","]
        set d [dict create]
        foreach h $header v $vals { dict set d $h $v }
        lappend rows $d
    }
    return $rows
}

# Marked lines that are easy to find in the script output.
proc step {msg} { puts "\n=== STEP: $msg" }
proc fail {msg} { puts "ERROR: $msg"; error $msg }
