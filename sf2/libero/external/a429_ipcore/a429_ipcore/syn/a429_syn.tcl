# Libero batch: synthesis, place & route, timing for a429_apb
# Run: libero.exe SCRIPT:a429_syn.tcl   (from syn/ folder)

set root [file normalize [file dirname [info script]]/..]
set prj  $root/syn/libero_prj

new_project -location $prj -name a429_syn -project_description "A429 IP core synth check" \
    -hdl VHDL -family SmartFusion2 -die PA4M7500_TS -package fg484 -speed -1 -die_voltage 1.2

foreach f {a429_pkg a429_fifo a429_tx a429_rx a429_apb} {
    import_files -hdl_source $root/hdl/$f.vhd
}

build_design_hierarchy
set_root -module {a429_apb::work}

import_files -sdc $root/syn/a429_apb.sdc
organize_tool_files -tool {SYNTHESIZE}    -file $prj/constraint/a429_apb.sdc -module {a429_apb::work} -input_type {constraint}
organize_tool_files -tool {PLACEROUTE}    -file $prj/constraint/a429_apb.sdc -module {a429_apb::work} -input_type {constraint}
organize_tool_files -tool {VERIFYTIMING}  -file $prj/constraint/a429_apb.sdc -module {a429_apb::work} -input_type {constraint}

run_tool -name {SYNTHESIZE}
run_tool -name {PLACEROUTE}
run_tool -name {VERIFYTIMING}

save_project
close_project
