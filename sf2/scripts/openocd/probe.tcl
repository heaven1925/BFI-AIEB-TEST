# Board probe script (read only): dumps the MSS state and measures the CPU clock.
# Usage: scripts\probe.ps1   (directly: openocd -c "set DEVICE M2S090" -f board/microsemi-cortex-m3.cfg -f probe.tcl)
#
# The CPU is halted briefly and resumed where it stopped at the end.
# No MSS register or memory is written (only the DWT cycle counter is enabled).
# With -c "set DO_RESET 1" first, the board is reset (the eNVM application starts again)
# and probed 1 s later.

proc rd32 {addr} {
    mem2array v 32 $addr 1
    return $v(0)
}

proc show {name addr} {
    echo [format "  %-28s @0x%08X = 0x%08X" $name $addr [rd32 $addr]]
}

init
if {[info exists DO_RESET] && $DO_RESET} {
    echo "(resetting the board)"
    reset run
    sleep 1000
}
halt
echo ""
echo "=== CPU ==="
echo [format "  PC   = %s" [lindex [reg pc] 2]]
echo [format "  SP   = %s" [lindex [reg sp] 2]]
show "CPUID"            0xE000ED00
show "VTOR"             0xE000ED08

echo ""
echo "=== SYSREG (0x40038000) ==="
set S 0x40038000
foreach {name off} {
    ESRAM_CR 0x00  ENVM_CR 0x0C  ENVM_REMAP_BASE_CR 0x10  SOFT_RST_CR 0x48  M3_CR 0x4C
    FAB_IF_CR 0x50  LOOPBACK_CR 0x54  PERIPH_CLK_MUX_SEL_CR 0x68  WDOG_CR 0x6C
    MSSDDR_PLL_STATUS_LOW_CR 0x90  MSSDDR_PLL_STATUS_HIGH_CR 0x94
    MSSDDR_FACC1_CR 0x98  MSSDDR_FACC2_CR 0x9C  RESET_SOURCE_CR 0xB0
    DEVICE_SR 0x140  DEVICE_VERSION 0x14C  MSSDDR_PLL_STATUS 0x150  MSS_GPIO_DEF 0x18C
} {
    show $name [expr {$S + $off}]
}

echo ""
echo "=== IOMUXCELL_CONFIG\[0..56\] (0x400381B0) ==="
mem2array io 32 0x400381B0 57
for {set i 0} {$i < 57} {incr i} {
    echo [format "  IOMUX%02d = 0x%08X" $i $io($i)]
}

echo ""
echo "=== Start of eNVM (0x60000000): vector table ==="
mem2array nv 32 0x60000000 8
echo [format "  initial SP = 0x%08X   reset vector = 0x%08X" $nv(0) $nv(1)]
echo [format "  %08X %08X %08X %08X %08X %08X" $nv(2) $nv(3) $nv(4) $nv(5) $nv(6) $nv(7)]

echo ""
echo "=== MSS peripherals (state left by the running software) ==="
show "MMUART0 LCR"      0x4000000C
show "MMUART1 LCR"      0x4001000C
show "SPI0 CONTROL"     0x40001000
show "SPI1 CONTROL"     0x40011000
show "GPIO_OUT"         0x40013088
show "GPIO_IN"          0x40013084
mem2array gc 32 0x40013000 32
for {set i 0} {$i < 32} {incr i} {
    if {$gc($i) != 0} { echo [format "  GPIO_%02d CFG = 0x%08X" $i $gc($i)] }
}

echo ""
echo "=== Traces of the AIEB FPGA design (libero/) ==="
# MSS_GPIO_DEF: reset states of the GPIO groups of 8 (bit0: 7_0, bit1: 15_8, bit2: 23_16, bit3: 31_24).
# AIEB design: 0x3 (LED/CS_N = 1, MR = 0). Previous design: 0xF.
set gdef [expr {[rd32 0x4003818C] & 0xF}]
echo [format "  MSS_GPIO_DEF = 0x%X  -> %s" $gdef [expr {$gdef == 3 ? "AIEB design" : "NOT the AIEB design"}]]
set go [rd32 0x40013088]
echo [format "  GPIO_OUT: LED(0-7)=0x%02X  CS_N(8-10)=%d%d%d  MR(16)=%d" \
    [expr {$go & 0xFF}] [expr {($go >> 8) & 1}] [expr {($go >> 9) & 1}] [expr {($go >> 10) & 1}] [expr {($go >> 16) & 1}]]
set gi [rd32 0x40013084]
echo [format "  GPIO_IN : IRQ_COMMON(15)=%d  R1/R2INT #1=%d%d #2=%d%d #3=%d%d" \
    [expr {($gi >> 15) & 1}] [expr {($gi >> 17) & 1}] [expr {($gi >> 18) & 1}] [expr {($gi >> 19) & 1}] \
    [expr {($gi >> 20) & 1}] [expr {($gi >> 21) & 1}] [expr {($gi >> 22) & 1}]]
# CoreUARTapb (FIC_0): status register +0x10 (bit0 TXRDY)
echo [format "  RS422_2 CoreUARTapb @0x50000000 status = 0x%02X" [expr {[rd32 0x50000010] & 0xFF}]]
echo [format "  RS422_3 CoreUARTapb @0x50001000 status = 0x%02X" [expr {[rd32 0x50001010] & 0xFF}]]

echo ""
echo "=== CPU clock measurement (DWT CYCCNT, 2 s) ==="
# DEMCR.TRCENA = 1, DWT_CTRL.CYCCNTENA = 1
mww 0xE000EDFC [expr {[rd32 0xE000EDFC] | 0x01000000}]
mww 0xE0001000 [expr {[rd32 0xE0001000] | 1}]
resume
set c0 [rd32 0xE0001004]
set t0 [clock milliseconds]
sleep 2000
set c1 [rd32 0xE0001004]
set t1 [clock milliseconds]
set dc [expr {($c1 - $c0) & 0xFFFFFFFF}]
set dt [expr {$t1 - $t0}]
echo [format "  %u cycles / %u ms  ->  approximately %.2f MHz" $dc $dt [expr {$dc / 1000.0 / $dt}]]
echo "  (the counter may stop while the CPU sleeps in WFI; a value near 0 indicates this)"
echo ""
shutdown
