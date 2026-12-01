# Creates the Libero project FROM SCRATCH (libero/work/sf2_aieb). An existing project is deleted.
#   scripts\fpga.ps1 create
#
# Contents:
#   - System Builder (aieb_sb): MSS + clocks + reset, FIC_0 direct mode (AHB-Lite + MSS_INT_F2M exposed)
#       MMUART_1 -> dedicated pins (FlashPro5 channel D, console)
#       MSS_SPI_1 -> fabric mode, NOT CONNECTED TO ANY PIN. Kept only for the MSS-internal loopback
#                    test (SPI_1 <-> SPI_0). The HI-3593s use PL SPI (CoreSPI).
#       MSS_GPIO  -> through the fabric: LEDs, HI-3593 CS_N/MR, interrupt inputs
#   - FIC_0 bus in the top SmartDesign: COREAHBTOAPB3 -> CoreAPB3 ->
#       slots 0-1: CoreUARTapb x2 (RS-422 channels 2 and 3); RX/TX interrupts to MSS_INT_F2M[0..3]
#                  (RX interrupt through libero/hdl/uart_rx_irq.v)
#       slots 2-4: CORESPI x3 (HI-3593 #1..#3 PL SPI, one bus per device, J1)
#       slot 5:    ARINC 429 IP core (libero/external/a429_ipcore, wrapper libero/hdl/a429_ip_aieb.vhd):
#                  2 TX -> HI-8596 #1/#2 (TX1IN, TX0IN, SLP), 2 RX <- HI-8591 #1/#2 (ROUTA, ROUTB);
#                  interrupt to MSS_INT_F2M[4]
#   - Top SmartDesign (aieb_top): ports and connections from pins/aieb_sf2_pins.csv
#   - I/O constraints (PDC) generated from the same CSV.

source [file join [file dirname [info script]] settings.tcl]

# ---------------------------------------------------------------------------
# MSS GPIO -> fabric connection path. Tested one by one with Libero on the M2S090TS FG484
# (with SPI_1 in fabric mode):  A: 0-11, 14-16   B: 17-22, 24-31
# Not usable as outputs: 12, 13 (conflict with SPI_1 DO/SS0). 23: not available at all.
proc gpio_connection {n dir} {
    if {$n == 23} { fail "GPIO_23 cannot be connected to the fabric" }
    if {($n == 12 || $n == 13) && $dir eq "OUT"} { fail "GPIO_$n cannot be connected to the fabric as an output" }
    if {$n <= 16} { return CONNECTION_FABRICA }
    return CONNECTION_FABRICB
}

set rows [read_pin_csv $pin_csv]

# ---------------------------------------------------------------------------
step "Creating project: $prj_dir"
if {[file exists $prj_dir]} {
    if {[file tail [file dirname $prj_dir]] ne "work"} { fail "Unexpected project path: $prj_dir" }
    file delete -force $prj_dir
}
file mkdir $work_dir
new_project -location $prj_dir -name $prj_name -project_description {BFI-AIEB SF2 test tasarimi} \
    -block_mode 0 -standalone_peripheral_initialization 0 -instantiate_in_smartdesign 1 \
    -ondemand_build_dh 1 -use_relative_path 0 -linked_files_root_dir_env {} -hdl {VERILOG} \
    -family $prj_family -die $prj_die -package $prj_package -speed $prj_speed \
    -die_voltage $prj_voltage -part_range $prj_range \
    -adv_options {IO_DEFT_STD:LVCMOS 3.3V} -adv_options {RESTRICTPROBEPINS:1} \
    -adv_options {RESTRICTSPIPINS:0} -adv_options {TEMPR:COM} -adv_options {VCCI_3.3_VOLTR:COM} \
    -adv_options {VOLTR:COM} -adv_options {PLL_SUPPLY:PLL_SUPPLY_33} \
    -adv_options {DSW_VCCA_VOLTAGE_RAMP_RATE:100_MS}

# ---------------------------------------------------------------------------
step "System Builder: $sb_name"
set sb $sb_name
create_and_configure_core -core_vlnv {Actel:SystemBuilder:SystemBuilder:1.0} -component_name $sb -params {}
open_sb_component -component_name $sb

sb_configure_page -component_name $sb -page_name {DEVICEFEATURES} \
    -params {USE_ENVM:0} -params {USE_FABRIC_DDR:0} -params {USE_MSS_DDR_SDR:0} \
    -params {USE_MSS_EXTMEM:0} -params {USE_PDMA:0} -params {USE_RTC:0} \
    -params {USE_SERDESIF0:0} -params {USE_SERDESIF1:0} -params {USE_SERDESIF2:0} \
    -params {USE_SERDESIF3:0} -params {USE_WATCHDOG:0}

# FIC_0 direct mode: the SB exposes the FIC_0 AHB-Lite master interface (FIC_0_AMBA_MASTER) and
# the MSS_INT_F2M[15:0] interrupt inputs; the fabric peripherals are built in the top SmartDesign.
# Reason: for a CoreUARTapb added inside the SB, the SB ORs RXRDY | TXRDY | errors into
# MSS_INT_F2M and this cannot be changed. TXRDY is permanently 1 when idle, so that interrupt is
# always active and unusable for interrupt-driven reception.
sb_set_fic_direct_mode -component_name $sb -mode {true}

foreach p {MM_UART_0 MSS_CAN MSS_I2C_0 MSS_I2C_1 MSS_MAC MSS_SPI_0 MSS_USB} {
    sb_disable_peripheral -component_name $sb -peripheral_name $p
}

# Console: MMUART_1, dedicated pins (same as the previous design on the board)
sb_enable_peripheral -component_name $sb -peripheral_name {MM_UART_1}
sb_configure_peripheral -component_name $sb -peripheral_name {MM_UART_1} \
    -params {MODE:MODE_ASYNC} -params {MODE_DUPLEX:MODE_FULL} -params {MODEM_MUX:MUX_IO} \
    -params {TX_RX_MUX:MUX_IO} -params {USE_MODEM:false}

# MSS SPI_1: fabric mode, reaches no pin (MSS-internal loopback test only). Fabric mode is kept
# because the GPIO fabric connection options were validated with this setting (see gpio_connection).
sb_enable_peripheral -component_name $sb -peripheral_name {MSS_SPI_1}
sb_configure_peripheral -component_name $sb -peripheral_name {MSS_SPI_1} \
    -params {SPI_MUX:MUX_FABRIC} -params {NB_SLAVES:1}

# MSS GPIO: from the MSS_GPIO_n rows of the CSV
set gpio_params {}
foreach r $rows {
    if {[regexp {^MSS_GPIO_(\d+)$} [dict get $r source] -> n]} {
        set dir [dict get $r dir]
        set usage [expr {$dir eq "OUT" ? "USAGE_OUTPUT" : "USAGE_INPUT"}]
        lappend gpio_params -params "GPIO${n}_USAGE:$usage" -params "GPIO${n}_TYPE:[gpio_connection $n $dir]"
        puts "  GPIO_$n $dir -> [dict get $r port]"
    }
}
# Reset states (groups of 8): 7_0 LEDs off, 15_8 CS_N inactive (1), 23_16 MR inactive (0)
lappend gpio_params -params {GPIO_7_0_SET_RESET_VAL:RESET_STATE_1} \
                    -params {GPIO_15_8_SET_RESET_VAL:RESET_STATE_1} \
                    -params {GPIO_23_16_SET_RESET_VAL:RESET_STATE_0} \
                    -params {GPIO_31_24_SET_RESET_VAL:RESET_STATE_0}
sb_enable_peripheral -component_name $sb -peripheral_name {MSS_GPIO}
sb_configure_peripheral -component_name $sb -peripheral_name {MSS_GPIO} {*}$gpio_params

# Clocks: same as the previous design on the board (internal 50 MHz RC -> M3/APB/FIC0 100 MHz)
sb_configure_page -component_name $sb -page_name {CLOCK} \
    -params {SYSCLK_SOURCE:OSC_50MHZ} -params {SYSCLK_FREQUENCY:50.0} \
    -params {M3CLK_FREQUENCY:100.00} -params {APB0CLK_RATIO:1} -params {APB1CLK_RATIO:1} \
    -params {FIC0CLK_RATIO:1} -params {FIC1CLK_RATIO:1} -params {FIC0_AHBL_BYPASS:0} \
    -params {GL0_IS_USED:1} -params {GL0_OUT_0_FREQ:100} -params {PLL_LOCK_USED:1} \
    -params {GL1_IS_USED:0} -params {GL2_IS_USED:0} -params {GL3_IS_USED:0} \
    -params {RCOSC_1MHZ_IS_USED:0} -params {RCOSC_25_50MHZ_IS_USED:0} -params {XTLOSC_IS_USED:0}

sb_configure_page -component_name $sb -page_name {CM3} \
    -params {MPU_USED:true} -params {STCLK_DIVISOR:STCLK_DIVISOR_32} -params {TRACE_USED:false}
sb_configure_page -component_name $sb -page_name {CACHECONTROLLER} -params {CACHE_ENABLED:false}

generate_sb_component -component_name $sb
close_sb_component -component_name $sb

set mss_v [file join $prj_dir component work ${sb}_MSS ${sb}_MSS.v]
if {![file exists $mss_v]} { fail "MSS generation failed (details in the log: PA4MSSGEN1 lines)" }

set f [open [file join $prj_dir component work $sb ${sb}.v] r]; set sb_v [read $f]; close $f

# ---------------------------------------------------------------------------
# Fabric peripherals (built in the top SmartDesign):
#   FIC_0 AHB-Lite (0x5000_0000-0x5FFF_FFFF) -> COREAHBTOAPB3 -> CoreAPB3
#     slot 0: UART_RS422_2 @ 0x5000_0000     slot 1: UART_RS422_3 @ 0x5000_1000
#     slot 2: SPI_A429_1   @ 0x5000_2000     slot 3: SPI_A429_2   @ 0x5000_3000
#     slot 4: SPI_A429_3   @ 0x5000_4000     slot 5: A429_IP      @ 0x5000_5000
#   The bridge is the only slave of FIC_0, so there is no AHB bus core (CoreAHBLite): the bridge
#   is connected at signal level, HSEL = 1, HREADY = HREADYOUT. (CoreAHBLite's AHB interface
#   connections fail in Libero 2025.2 batch mode with "Parameter 'to' is missing".)
# RS-422 UARTs: CoreUARTapb 5.2.2, baud set by software (FIXEDMODE 0), fractional baud (CTRL3),
# TX/RX FIFOs enabled (buffer margin even in interrupt mode).
#   Note: create_and_configure_core requires all parameters in ONE -params list; with several
#   -params only the last one is applied (unlike sb_configure_core).
step "Fabric peripherals: FIC_0 AHB-Lite -> APB3 -> 2 x CoreUARTapb + 3 x CORESPI + ARINC 429 IP"
create_and_configure_core -core_vlnv {Actel:DirectCore:COREAHBTOAPB3:3.1.100} \
    -component_name {fic0_ahb2apb} -params {}
set apb_params [list {APB_DWIDTH:32} {IADDR_OPTION:0} {MADDR_BITS:16} {UPR_NIBBLE_POSN:3}]
for {set s 0} {$s < 16} {incr s} {
    lappend apb_params "APBSLOT${s}ENABLE:[expr {$s <= 5 ? {true} : {false}}]" "SC_$s:false"
}
create_and_configure_core -core_vlnv {Actel:DirectCore:CoreAPB3:4.1.100} \
    -component_name {fic0_apb3} -params $apb_params
create_and_configure_core -core_vlnv {Actel:DirectCore:CoreUARTapb:5.2.2} \
    -component_name {rs422_uart} -params [list \
        {BAUD_VAL_FRCTN:0} {BAUD_VAL_FRCTN_EN:true} {BAUD_VALUE:1} {FIXEDMODE:0} \
        {PRG_BIT8:0} {PRG_PARITY:0} {RX_FIFO:1} {RX_LEGACY_MODE:0} {TX_FIFO:1} {USE_SOFT_FIFO:0}]
# Check that the settings were really applied to the generated core (no silent fallback to defaults)
set f [open [file join $prj_dir component work rs422_uart rs422_uart.v] r]; set uv [read $f]; close $f
foreach {p v} {BAUD_VAL_FRCTN_EN 1 RX_FIFO 1 TX_FIFO 1} {
    if {![regexp "\\.$p\\s*\\(\\s*$v\\s*\\)" $uv]} { fail "rs422_uart: $p = $v not applied" }
}
set f [open [file join $prj_dir component work fic0_apb3 fic0_apb3.v] r]; set av [read $f]; close $f
if {![regexp {\.APBSLOT5ENABLE\s*\(\s*1\s*\)} $av] || ![regexp {\.APBSLOT6ENABLE\s*\(\s*0\s*\)} $av]} {
    fail "fic0_apb3: APB slot settings not applied"
}

# HI-3593 PL SPI: CORESPI 5.2.104, Motorola mode 0 (CPOL=0, CPHA=0), 8-bit frames, 32-deep FIFO.
# Mode and frame size are fixed in hardware; the clock divider (CLK_DIV @0x2C) is set by software.
# CFG_CLK 31: reset value SCK = PCLK / (2 * (31 + 1)) = 100 MHz / 64 = 1.5625 MHz.
# The SS outputs are unused: CS_N is driven by MSS GPIO (the three devices have separate J1 CS pins).
create_and_configure_core -core_vlnv {Actel:DirectCore:CORESPI:5.2.104} \
    -component_name {a429_spi} -params [list \
        {APB_DWIDTH:32} {CFG_FRAME_SIZE:8} {CFG_FIFO_DEPTH:32} {CFG_CLK:31} {CFG_MODE:0} \
        {CFG_MOT_MODE:0} {CFG_MOT_SSEL:false} {CFG_TI_NSC_CUSTOM:0} {CFG_TI_NSC_FRC:false} \
        {CFG_TI_JMB_FRAMES:false} {CFG_NSC_OPERATION:0}]
set f [open [file join $prj_dir component work a429_spi a429_spi.v] r]; set sv [read $f]; close $f
foreach {p v} {APB_DWIDTH 32 CFG_FRAME_SIZE 8 CFG_FIFO_DEPTH 32 CFG_CLK 31 CFG_MODE 0 CFG_MOT_MODE 0} {
    if {![regexp "\\.$p\\s*\\(\\s*$v\\s*\\)" $sv]} { fail "a429_spi: $p = $v not applied" }
}

# Our own HDL modules (libero/hdl): UART RX interrupt generator
import_files -hdl_source [file join $libero_dir hdl uart_rx_irq.v]

# ARINC 429 IP core (VHDL, library work; the package must come first) and its AIEB wrapper.
# The IP sources stay in libero/external/a429_ipcore and are not modified.
set a429ip_dir [file join $libero_dir external a429_ipcore a429_ipcore hdl]
foreach f {a429_pkg a429_fifo a429_tx a429_rx a429_apb} {
    set fp [file join $a429ip_dir $f.vhd]
    if {![file exists $fp]} { fail "ARINC 429 IP source missing: $fp" }
    import_files -hdl_source $fp
}
import_files -hdl_source [file join $libero_dir hdl a429_ip_aieb.vhd]
build_design_hierarchy

# HDL core with an APB3 slave bus interface, so that it connects to a CoreAPB3 slot like the
# DirectCore peripherals.
create_hdl_core -file [file join $prj_dir hdl a429_ip_aieb.vhd] -module {a429_ip_aieb} -library {work}
hdl_core_add_bif -hdl_core_name {a429_ip_aieb} -bif_definition {APB:AMBA:AMBA2:slave} -bif_name {APB_bif}
foreach {bif_sig core_sig} {PADDR PADDR PSELx PSEL PENABLE PENABLE PWRITE PWRITE PRDATA PRDATA
                            PWDATA PWDATA PREADY PREADY PSLVERR PSLVERR} {
    hdl_core_assign_bif_signal -hdl_core_name {a429_ip_aieb} -bif_name {APB_bif} \
        -bif_signal_name $bif_sig -core_signal_name $core_sig
}

# Returns pin names in the form Libero expects: {"A:x" "B:y[0:0]"}. Brackets in slice names get
# mangled by Libero when passed as a plain Tcl list (SDCTRL05: Pin '' does not exist).
proc qpins {args} {
    set s ""
    foreach a $args { append s "\"$a\" " }
    return [string trim $s]
}

# ---------------------------------------------------------------------------
step "Top SmartDesign: $top_name"
set sd $top_name
create_smartdesign -sd_name $sd
auto_promote_pad_pins -promote_all 0
sd_instantiate_component -sd_name $sd -component_name $sb -instance_name $sb_inst
set I $sb_inst

foreach {port dir} {DEVRST_N IN MMUART_1_RXD IN MMUART_1_TXD OUT} {
    sd_create_scalar_port -sd_name $sd -port_name $port -port_direction $dir -port_is_pad {1}
    sd_connect_pins -sd_name $sd -pin_names [list $port "$I:$port"]
}

# ---- FIC_0 bus and RS-422 UARTs
sd_instantiate_component -sd_name $sd -component_name {fic0_ahb2apb} -instance_name {AHB2APB_0}
sd_instantiate_component -sd_name $sd -component_name {fic0_apb3}    -instance_name {APB_0}
set uarts {UART_RS422_2 UART_RS422_3}
foreach u $uarts {
    sd_instantiate_component -sd_name $sd -component_name {rs422_uart} -instance_name $u
}
foreach s {HADDR HTRANS HWRITE HWDATA} {
    sd_connect_pins -sd_name $sd -pin_names [list "$I:FIC_0_AHB_M_$s" "AHB2APB_0:$s"]
}
sd_connect_pins -sd_name $sd -pin_names [list "AHB2APB_0:HRDATA" "$I:FIC_0_AHB_M_HRDATA"]
sd_connect_pins -sd_name $sd -pin_names [list "AHB2APB_0:HREADYOUT" "AHB2APB_0:HREADY" "$I:FIC_0_AHB_M_HREADY"]
sd_create_pin_slices -sd_name $sd -pin_name {AHB2APB_0:HRESP} -pin_slices {"[0:0]" "[1:1]"}
sd_connect_pins -sd_name $sd -pin_names [qpins {AHB2APB_0:HRESP[0:0]} "$I:FIC_0_AHB_M_HRESP"]
sd_connect_pins_to_constant -sd_name $sd -pin_names {AHB2APB_0:HSEL} -value {VCC}
sd_connect_pins -sd_name $sd -pin_names [list "AHB2APB_0:APBmaster" "APB_0:APB3mmaster"]
sd_connect_pins -sd_name $sd -pin_names [list "APB_0:APBmslave0" "UART_RS422_2:APB_bif"]
sd_connect_pins -sd_name $sd -pin_names [list "APB_0:APBmslave1" "UART_RS422_3:APB_bif"]
sd_connect_pins -sd_name $sd -pin_names [list "$I:FIC_0_CLK" "AHB2APB_0:HCLK" \
                                              "UART_RS422_2:PCLK" "UART_RS422_3:PCLK"]
sd_connect_pins -sd_name $sd -pin_names [list "$I:MSS_READY" "AHB2APB_0:HRESETN" \
                                              "UART_RS422_2:PRESETN" "UART_RS422_3:PRESETN"]

# ---- HI-3593 PL SPI: APB slots 2..4. Master mode: SPISSI inactive (1), SPICLKI unused.
set spis {SPI_A429_1 SPI_A429_2 SPI_A429_3}
foreach s $spis slot {2 3 4} {
    sd_instantiate_component -sd_name $sd -component_name {a429_spi} -instance_name $s
    sd_connect_pins -sd_name $sd -pin_names [list "APB_0:APBmslave$slot" "$s:APB_bif"]
    sd_connect_pins -sd_name $sd -pin_names [list "$I:FIC_0_CLK" "$s:PCLK"]
    sd_connect_pins -sd_name $sd -pin_names [list "$I:MSS_READY" "$s:PRESETN"]
    sd_connect_pins_to_constant -sd_name $sd -pin_names "$s:SPISSI" -value {VCC}
    sd_connect_pins_to_constant -sd_name $sd -pin_names "$s:SPICLKI" -value {GND}
    foreach p {SPIINT SPISS SPIRXAVAIL SPITXRFM SPIOEN SPIMODE} {
        sd_mark_pins_unused -sd_name $sd -pin_names "$s:$p"
    }
}

# ---- ARINC 429 IP core: APB slot 5 (0x5000_5000)
sd_instantiate_hdl_core -sd_name $sd -hdl_core_name {a429_ip_aieb} -instance_name {A429_IP}
sd_connect_pins -sd_name $sd -pin_names [list "APB_0:APBmslave5" "A429_IP:APB_bif"]
sd_connect_pins -sd_name $sd -pin_names [list "$I:FIC_0_CLK" "A429_IP:PCLK"]
sd_connect_pins -sd_name $sd -pin_names [list "$I:MSS_READY" "A429_IP:PRESETN"]

# ---- Interrupts (MSS_INT_F2M -> NVIC FabricIrq0..4):
#   [0] RS422_2 RX: RXRDY (level) | pulse on the rising edge of the error flags (uart_rx_irq.v)
#   [1] RS422_3 RX: same
#       The errors cannot be wired as levels: in FIFO mode FRAMING_ERR / PARITY_ERR are only
#       cleared by the next character; on a quiet line the interrupt would stay at 1 (storm).
#   [2] RS422_2 TX: TXRDY (TX FIFO not full). Software enables this interrupt only while data
#   [3] RS422_3 TX: TXRDY  is pending; TXRDY is always 1 when idle.
#   [4] ARINC 429 IP: level, IRQSTAT & IRQEN (software enables the RX "FIFO not empty" bits)
sd_create_pin_slices -sd_name $sd -pin_name "$I:MSS_INT_F2M" -pin_slices {"[0:0]" "[1:1]" "[2:2]" "[3:3]" "[4:4]" "[15:5]"}
foreach u $uarts n {0 1} t {2 3} {
    sd_instantiate_hdl_module -sd_name $sd -hdl_module_name {uart_rx_irq} \
        -hdl_file {hdl/uart_rx_irq.v} -instance_name "${u}_RXINT"
    sd_connect_pins -sd_name $sd -pin_names [list "$I:FIC_0_CLK"   "${u}_RXINT:CLK"]
    sd_connect_pins -sd_name $sd -pin_names [list "$I:MSS_READY"   "${u}_RXINT:RESETN"]
    sd_connect_pins -sd_name $sd -pin_names [list "$u:RXRDY"       "${u}_RXINT:RXRDY"]
    sd_connect_pins -sd_name $sd -pin_names [list "$u:FRAMING_ERR" "${u}_RXINT:FRAMING_ERR"]
    sd_connect_pins -sd_name $sd -pin_names [list "$u:PARITY_ERR"  "${u}_RXINT:PARITY_ERR"]
    sd_connect_pins -sd_name $sd -pin_names [list "$u:OVERFLOW"    "${u}_RXINT:OVERFLOW"]
    sd_connect_pins -sd_name $sd -pin_names [qpins "${u}_RXINT:IRQ" "$I:MSS_INT_F2M\[$n:$n\]"]
    sd_connect_pins -sd_name $sd -pin_names [qpins "$u:TXRDY" "$I:MSS_INT_F2M\[$t:$t\]"]
}
sd_connect_pins -sd_name $sd -pin_names [qpins "A429_IP:IRQ" "$I:MSS_INT_F2M\[4:4\]"]
sd_connect_pins_to_constant -sd_name $sd -pin_names "$I:MSS_INT_F2M\[15:5\]" -value {GND}

foreach r $rows {
    set port [dict get $r port]
    set dir  [dict get $r dir]
    set src  [dict get $r source]
    sd_create_scalar_port -sd_name $sd -port_name $port -port_direction $dir
    if {[regexp {^MSS_GPIO_(\d+)$} $src -> n]} {
        set pin [expr {$dir eq "OUT" ? "GPIO_${n}_M2F" : "GPIO_${n}_F2M"}]
        sd_connect_pins -sd_name $sd -pin_names [list $port "$I:$pin"]
    } elseif {[regexp {^CoreSPI A429_(\d) (SCK|MOSI|MISO)$} $src -> n sig]} {
        set cp [dict get {SCK SPISCLKO MOSI SPISDO MISO SPISDI} $sig]
        sd_connect_pins -sd_name $sd -pin_names [list $port "SPI_A429_$n:$cp"]
    } elseif {[regexp {^A429 IP (TX|RX)(\d) (ONE|ZERO|SLP)$} $src -> dir_ ch sig]} {
        sd_connect_pins -sd_name $sd -pin_names [list $port "A429_IP:${dir_}${ch}_${sig}"]
    } elseif {[regexp {^CoreUARTapb (RS422_\d)$} $src -> ch]} {
        sd_connect_pins -sd_name $sd -pin_names [list $port "UART_$ch:[expr {$dir eq {OUT} ? {TX} : {RX}}]"]
    } elseif {$src eq "const 0"} {
        sd_connect_pins_to_constant -sd_name $sd -pin_names $port -value {GND}
    } else {
        fail "Unknown source in CSV: $src ($port)"
    }
}

# MSS SPI_1 reaches no pin (MSS-internal loopback test only): the clock output is looped back to
# the F2M input (as in IO mode), data input and SS0 input inactive (1). Outputs unused.
sd_connect_pins -sd_name $sd -pin_names [list "$I:SPI_1_CLK_M2F" "$I:SPI_1_CLK_F2M"]
sd_connect_pins_to_constant -sd_name $sd -pin_names "$I:SPI_1_DI_F2M" -value {VCC}
sd_connect_pins_to_constant -sd_name $sd -pin_names "$I:SPI_1_SS0_F2M" -value {VCC}
foreach p {SPI_1_DO_M2F SPI_1_SS0_M2F SPI_1_SS0_M2F_OE POWER_ON_RESET_N INIT_DONE FIC_0_LOCK} {
    if {[catch {sd_mark_pins_unused -sd_name $sd -pin_names "$I:$p"}]} { puts "  (no such pin: $p)" }
}
if {[regexp {\minput\s+FAB_RESET_N\s*;} $sb_v]} {
    sd_connect_pins_to_constant -sd_name $sd -pin_names "$I:FAB_RESET_N" -value {VCC}
}

auto_promote_pad_pins -promote_all 1
save_smartdesign -sd_name $sd
generate_component -component_name $sd
build_design_hierarchy
set_root -module "${top_name}::work"

# ---------------------------------------------------------------------------
step "Generating I/O constraints (PDC) from the CSV"
set pdc [file join $work_dir aieb_io.pdc]
set f [open $pdc w]
puts $f "# GENERATED: libero/pins/aieb_sf2_pins.csv -> libero/scripts/create_project.tcl. Do not edit."
puts $f "# Bank voltages: kit user guide Table 6 (Bank2/3/5/8 = 3.3 V)."
set banks {}
foreach r $rows { if {[lsearch $banks [dict get $r bank]] < 0} { lappend banks [dict get $r bank] } }
foreach b [lsort -integer $banks] { puts $f "set_iobank Bank$b -vcci 3.30 -fixed yes" }
foreach r $rows {
    set port [dict get $r port]
    set line "set_io $port -pinname [dict get $r pin] -fixed yes -iostd [dict get $r iostd]"
    if {[dict get $r dir] eq "IN"} {
        append line " -RES_PULL [dict get $r res_pull] -DIRECTION INPUT"
    } else {
        append line " -DIRECTION OUTPUT"
    }
    puts $f "$line   ;# [dict get $r connector] [dict get $r source]"
}
close $f
import_files -io_pdc $pdc
set pdc_in [file join $prj_dir constraint io aieb_io.pdc]

step "Timing constraints (derive_constraints_sdc)"
derive_constraints_sdc
set sdc_list [glob -nocomplain [file join $prj_dir constraint *.sdc]]
puts "  SDC: $sdc_list"
set org_pr  [list -tool {PLACEROUTE} -file $pdc_in]
foreach s $sdc_list { lappend org_pr -file $s }
organize_tool_files {*}$org_pr -module "${top_name}::work" -input_type {constraint}
if {[llength $sdc_list]} {
    set org {}
    foreach s $sdc_list { lappend org -file $s }
    organize_tool_files -tool {SYNTHESIZE}   {*}$org -module "${top_name}::work" -input_type {constraint}
    organize_tool_files -tool {VERIFYTIMING} {*}$org -module "${top_name}::work" -input_type {constraint}
}

save_project
step "Project ready: $prj_file"
puts "SCRIPT_DONE"
