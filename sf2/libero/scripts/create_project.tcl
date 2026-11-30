# Libero projesini SIFIRDAN olusturur (libero/work/sf2_aieb). Var olan proje silinir.
#   scripts\fpga.ps1 create
#
# Icerik:
#   - System Builder (aieb_sb): MSS + saat + reset, FIC_0 dogrudan mod (AHB-Lite + MSS_INT_F2M disarida)
#       MMUART_1 -> ayrilmis pinler (FlashPro5 D kanali, konsol)
#       MSS_SPI_1 -> fabric uzerinden M21/L21/M22 (J38). SS0 hicbir pine baglanmaz
#                    (IO modunda SS0, SWITCH1 butonunun bagli oldugu L20'ye cikardi).
#       MSS_GPIO  -> fabric uzerinden: LED'ler, HI-3593 CS_N/MR, kesme girisleri
#   - Ust SmartDesign'da FIC_0 veri yolu: COREAHBTOAPB3 -> CoreAPB3 -> CoreUARTapb x2
#       (RS-422 kanal 2 ve 3); UART RX/TX kesmeleri MSS_INT_F2M[0..3]'e
#   - Ust SmartDesign (aieb_top): portlar ve baglantilar pins/aieb_sf2_pins.csv'den
#   - G/C kisitlari (PDC) ayni CSV'den uretilir.

source [file join [file dirname [info script]] settings.tcl]

# ---------------------------------------------------------------------------
# MSS GPIO -> fabric baglanti yolu. M2S090TS FG484'te Libero ile tek tek sinandi
# (SPI_1 fabric modundayken):  A: 0-11, 14-16   B: 17-22, 24-31
# Cikis olarak kullanilamaz: 12, 13 (SPI_1 DO/SS0 ile cakisir). 23: hic yok.
proc gpio_connection {n dir} {
    if {$n == 23} { fail "GPIO_23 fabric'e baglanamaz" }
    if {($n == 12 || $n == 13) && $dir eq "OUT"} { fail "GPIO_$n cikis olarak fabric'e baglanamaz" }
    if {$n <= 16} { return CONNECTION_FABRICA }
    return CONNECTION_FABRICB
}

set rows [read_pin_csv $pin_csv]

# ---------------------------------------------------------------------------
step "Proje olusturuluyor: $prj_dir"
if {[file exists $prj_dir]} {
    if {[file tail [file dirname $prj_dir]] ne "work"} { fail "Beklenmeyen proje yolu: $prj_dir" }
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

# FIC_0 dogrudan mod: SB, FIC_0'in AHB-Lite ana arayuzunu (FIC_0_AMBA_MASTER) ve MSS_INT_F2M[15:0]
# kesme girislerini disari acar; fabric cevre birimleri ust SmartDesign'da kurulur.
# Neden: SB kendi icine eklenen CoreUARTapb'nin kesmesini RXRDY | TXRDY | hatalar olarak OR'layip
# MSS_INT_F2M'ye baglar ve bu degistirilemez. TXRDY bosta surekli 1 oldugu icin bu kesme hep
# aktif kalir; kesmeli alim icin kullanilamaz.
sb_set_fic_direct_mode -component_name $sb -mode {true}

foreach p {MM_UART_0 MSS_CAN MSS_I2C_0 MSS_I2C_1 MSS_MAC MSS_SPI_0 MSS_USB} {
    sb_disable_peripheral -component_name $sb -peripheral_name $p
}

# Konsol: MMUART_1, ayrilmis pinler (karttaki eski tasarimla ayni)
sb_enable_peripheral -component_name $sb -peripheral_name {MM_UART_1}
sb_configure_peripheral -component_name $sb -peripheral_name {MM_UART_1} \
    -params {MODE:MODE_ASYNC} -params {MODE_DUPLEX:MODE_FULL} -params {MODEM_MUX:MUX_IO} \
    -params {TX_RX_MUX:MUX_IO} -params {USE_MODEM:false}

# HI-3593: MSS SPI_1, fabric uzerinden
sb_enable_peripheral -component_name $sb -peripheral_name {MSS_SPI_1}
sb_configure_peripheral -component_name $sb -peripheral_name {MSS_SPI_1} \
    -params {SPI_MUX:MUX_FABRIC} -params {NB_SLAVES:1}

# MSS GPIO: CSV'deki MSS_GPIO_n satirlarindan
set gpio_params {}
foreach r $rows {
    if {[regexp {^MSS_GPIO_(\d+)$} [dict get $r source] -> n]} {
        set dir [dict get $r dir]
        set usage [expr {$dir eq "OUT" ? "USAGE_OUTPUT" : "USAGE_INPUT"}]
        lappend gpio_params -params "GPIO${n}_USAGE:$usage" -params "GPIO${n}_TYPE:[gpio_connection $n $dir]"
        puts "  GPIO_$n $dir -> [dict get $r port]"
    }
}
# Reset durumlari (8'li gruplar): 7_0 LED'ler sonuk, 15_8 CS_N pasif (1), 23_16 MR pasif (0)
lappend gpio_params -params {GPIO_7_0_SET_RESET_VAL:RESET_STATE_1} \
                    -params {GPIO_15_8_SET_RESET_VAL:RESET_STATE_1} \
                    -params {GPIO_23_16_SET_RESET_VAL:RESET_STATE_0} \
                    -params {GPIO_31_24_SET_RESET_VAL:RESET_STATE_0}
sb_enable_peripheral -component_name $sb -peripheral_name {MSS_GPIO}
sb_configure_peripheral -component_name $sb -peripheral_name {MSS_GPIO} {*}$gpio_params

# Saatler: karttaki eski tasarimla ayni (dahili 50 MHz RC -> M3/APB/FIC0 100 MHz)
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
if {![file exists $mss_v]} { fail "MSS uretilemedi (ayrinti log'da: PA4MSSGEN1 satirlari)" }

set f [open [file join $prj_dir component work $sb ${sb}.v] r]; set sb_v [read $f]; close $f

# ---------------------------------------------------------------------------
# Fabric cevre birimleri (ust SmartDesign'da kurulur):
#   FIC_0 AHB-Lite (0x5000_0000-0x5FFF_FFFF) -> COREAHBTOAPB3 -> CoreAPB3
#     yuva 0: UART_RS422_2 @ 0x5000_0000     yuva 1: UART_RS422_3 @ 0x5000_1000
#   FIC_0'in tek bagimlisi kopru oldugu icin AHB veri yolu cekirdegi (CoreAHBLite) yok: kopru
#   sinyal duzeyinde baglanir, HSEL = 1, HREADY = HREADYOUT. (CoreAHBLite'in AHB arayuz
#   baglantilari Libero 2025.2 batch modunda "Parameter 'to' is missing" hatasi veriyor.)
# RS-422 UART'lari: CoreUARTapb 5.2.2, baud yazilimdan (FIXEDMODE 0), kesirli baud (CTRL3),
# TX/RX FIFO acik (kesmeyle bile tampon payi saglar).
#   Dikkat: create_and_configure_core tum parametreleri TEK -params listesinde ister; birden cok
#   -params verilirse yalnizca sonuncusu uygulanir (sb_configure_core'dan farkli).
step "Fabric cevre birimleri: FIC_0 AHB-Lite -> APB3 -> 2 x CoreUARTapb"
create_and_configure_core -core_vlnv {Actel:DirectCore:COREAHBTOAPB3:3.1.100} \
    -component_name {fic0_ahb2apb} -params {}
set apb_params [list {APB_DWIDTH:32} {IADDR_OPTION:0} {MADDR_BITS:16} {UPR_NIBBLE_POSN:3}]
for {set s 0} {$s < 16} {incr s} {
    lappend apb_params "APBSLOT${s}ENABLE:[expr {$s <= 1 ? {true} : {false}}]" "SC_$s:false"
}
create_and_configure_core -core_vlnv {Actel:DirectCore:CoreAPB3:4.1.100} \
    -component_name {fic0_apb3} -params $apb_params
create_and_configure_core -core_vlnv {Actel:DirectCore:CoreUARTapb:5.2.2} \
    -component_name {rs422_uart} -params [list \
        {BAUD_VAL_FRCTN:0} {BAUD_VAL_FRCTN_EN:true} {BAUD_VALUE:1} {FIXEDMODE:0} \
        {PRG_BIT8:0} {PRG_PARITY:0} {RX_FIFO:1} {RX_LEGACY_MODE:0} {TX_FIFO:1} {USE_SOFT_FIFO:0}]
# Uretilen cekirdekte ayarlar gercekten uygulanmis mi (sessizce varsayilana donmesin)
set f [open [file join $prj_dir component work rs422_uart rs422_uart.v] r]; set uv [read $f]; close $f
foreach {p v} {BAUD_VAL_FRCTN_EN 1 RX_FIFO 1 TX_FIFO 1} {
    if {![regexp "\\.$p\\s*\\(\\s*$v\\s*\\)" $uv]} { fail "rs422_uart: $p = $v uygulanmadi" }
}
set f [open [file join $prj_dir component work fic0_apb3 fic0_apb3.v] r]; set av [read $f]; close $f
if {![regexp {\.APBSLOT2ENABLE\s*\(\s*0\s*\)} $av]} { fail "fic0_apb3: APB yuva ayarlari uygulanmadi" }

# Pin adlarini Libero'nun bekledigi bicimde verir: {"A:x" "B:y[0:0]"}. Dilim adlarindaki koseli
# parantezler duz Tcl listesiyle verilince Libero'da bozuluyor (SDCTRL05: Pin '' does not exist).
proc qpins {args} {
    set s ""
    foreach a $args { append s "\"$a\" " }
    return [string trim $s]
}

# ---------------------------------------------------------------------------
step "Ust SmartDesign: $top_name"
set sd $top_name
create_smartdesign -sd_name $sd
auto_promote_pad_pins -promote_all 0
sd_instantiate_component -sd_name $sd -component_name $sb -instance_name $sb_inst
set I $sb_inst

foreach {port dir} {DEVRST_N IN MMUART_1_RXD IN MMUART_1_TXD OUT} {
    sd_create_scalar_port -sd_name $sd -port_name $port -port_direction $dir -port_is_pad {1}
    sd_connect_pins -sd_name $sd -pin_names [list $port "$I:$port"]
}

# ---- FIC_0 veri yolu ve RS-422 UART'lari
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

# ---- Kesmeler (MSS_INT_F2M -> NVIC FabricIrq0..3):
#   [0] RS422_2 RX: RXRDY | PARITY_ERR | OVERFLOW | FRAMING_ERR   (hatalar RX okununca temizlenir)
#   [1] RS422_3 RX: ayni
#   [2] RS422_2 TX: TXRDY (TX FIFO dolu degil). Yazilim bu kesmeyi yalnizca gonderilecek veri
#   [3] RS422_3 TX: TXRDY  varken acar; bosta TXRDY hep 1'dir.
sd_create_pin_slices -sd_name $sd -pin_name "$I:MSS_INT_F2M" -pin_slices {"[0:0]" "[1:1]" "[2:2]" "[3:3]" "[15:4]"}
foreach u $uarts n {0 1} t {2 3} {
    sd_instantiate_macro -sd_name $sd -macro_name {OR4} -instance_name "${u}_RXINT"
    sd_connect_pins -sd_name $sd -pin_names [list "$u:RXRDY"       "${u}_RXINT:A"]
    sd_connect_pins -sd_name $sd -pin_names [list "$u:PARITY_ERR"  "${u}_RXINT:B"]
    sd_connect_pins -sd_name $sd -pin_names [list "$u:OVERFLOW"    "${u}_RXINT:C"]
    sd_connect_pins -sd_name $sd -pin_names [list "$u:FRAMING_ERR" "${u}_RXINT:D"]
    sd_connect_pins -sd_name $sd -pin_names [qpins "${u}_RXINT:Y" "$I:MSS_INT_F2M\[$n:$n\]"]
    sd_connect_pins -sd_name $sd -pin_names [qpins "$u:TXRDY" "$I:MSS_INT_F2M\[$t:$t\]"]
}
sd_connect_pins_to_constant -sd_name $sd -pin_names "$I:MSS_INT_F2M\[15:4\]" -value {GND}

foreach r $rows {
    set port [dict get $r port]
    set dir  [dict get $r dir]
    set src  [dict get $r source]
    sd_create_scalar_port -sd_name $sd -port_name $port -port_direction $dir
    if {[regexp {^MSS_GPIO_(\d+)$} $src -> n]} {
        set pin [expr {$dir eq "OUT" ? "GPIO_${n}_M2F" : "GPIO_${n}_F2M"}]
        sd_connect_pins -sd_name $sd -pin_names [list $port "$I:$pin"]
    } elseif {$src eq "MSS_SPI_1_CLK"} {
        # Master modda saat ciktisi; ayni sinyal F2M girisine de geri verilir (IO modundaki gibi)
        sd_connect_pins -sd_name $sd -pin_names [list $port "$I:SPI_1_CLK_M2F" "$I:SPI_1_CLK_F2M"]
    } elseif {$src eq "MSS_SPI_1_DO"} {
        sd_connect_pins -sd_name $sd -pin_names [list $port "$I:SPI_1_DO_M2F"]
    } elseif {$src eq "MSS_SPI_1_DI"} {
        sd_connect_pins -sd_name $sd -pin_names [list $port "$I:SPI_1_DI_F2M"]
    } elseif {[regexp {^CoreUARTapb (RS422_\d)$} $src -> ch]} {
        sd_connect_pins -sd_name $sd -pin_names [list $port "UART_$ch:[expr {$dir eq {OUT} ? {TX} : {RX}}]"]
    } elseif {$src eq "sabit 0"} {
        sd_connect_pins_to_constant -sd_name $sd -pin_names $port -value {GND}
    } else {
        fail "CSV'de bilinmeyen kaynak: $src ($port)"
    }
}

# SPI_1 SS0 kullanilmiyor (CS'ler GPIO ile); giris pasif (1) tutulur
sd_connect_pins_to_constant -sd_name $sd -pin_names "$I:SPI_1_SS0_F2M" -value {VCC}
foreach p {SPI_1_SS0_M2F SPI_1_SS0_M2F_OE POWER_ON_RESET_N INIT_DONE FIC_0_LOCK} {
    if {[catch {sd_mark_pins_unused -sd_name $sd -pin_names "$I:$p"}]} { puts "  (pin yok: $p)" }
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
step "G/C kisitlari (PDC) CSV'den uretiliyor"
set pdc [file join $work_dir aieb_io.pdc]
set f [open $pdc w]
puts $f "# URETILDI: libero/pins/aieb_sf2_pins.csv -> libero/scripts/create_project.tcl. Elle duzenlemeyin."
puts $f "# Bank gerilimleri: kit kilavuzu Tablo 6 (Bank2/3/5/8 = 3.3 V)."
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

step "Zamanlama kisitlari (derive_constraints_sdc)"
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
step "Proje hazir: $prj_file"
puts "SCRIPT_TAMAM"
