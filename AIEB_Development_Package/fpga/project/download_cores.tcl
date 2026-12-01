# Downloads the cores needed by the design and the firmware export into the Libero vault.
#   scripts\fpga.ps1 cores
# Running it once on a new computer is sufficient (vault: Libero > Project > Vault/Repositories Settings).
# If several versions are listed for a core, the first one that can be downloaded is used.

source [file join [file dirname [info script]] settings.tcl]

set cores {
    {Actel:SmartFusion2MSS:MSS:1.1.500}
    {Actel:DirectCore:CoreAPB3:4.1.100}
    {Actel:DirectCore:COREAHBTOAPB3:3.1.100}
    {Actel:DirectCore:CoreResetP:7.1.100}
    {Actel:DirectCore:CoreUARTapb:5.2.2}
    {Actel:DirectCore:CORESPI:5.2.104}
    {Actel:SgCore:FCCC:2.0.201}
    {Actel:SgCore:OSC:2.0.101}
    {Actel:Firmware:SmartFusion2_CMSIS:2.3.105}
    {Actel:Firmware:SmartFusion2_MSS_MMUART_Driver:2.1.100}
    {Actel:Firmware:SmartFusion2_MSS_GPIO_Driver:2.1.102 Actel:Firmware:SmartFusion2_MSS_GPIO_Driver:2.1.101 Actel:Firmware:SmartFusion2_MSS_GPIO_Driver:2.1.100}
    {Actel:Firmware:SmartFusion2_MSS_SPI_Driver:2.1.104 Actel:Firmware:SmartFusion2_MSS_SPI_Driver:2.1.103 Actel:Firmware:SmartFusion2_MSS_SPI_Driver:2.1.102 Actel:Firmware:SmartFusion2_MSS_SPI_Driver:2.1.101 Actel:Firmware:SmartFusion2_MSS_SPI_Driver:2.1.100}
    {Actel:Firmware:CoreUARTapb_Driver:3.3.101}
    {Actel:Firmware:SmartFusion2_MSS_Timer_Driver:2.2.100}
}

set missing 0
foreach alternatives $cores {
    set ok 0
    foreach c $alternatives {
        if {![catch {download_core -vlnv $c}]} { puts "  DOWNLOADED $c"; set ok 1; break }
    }
    if {!$ok} { puts "WARNING: could not download: [lindex $alternatives 0]"; incr missing }
}
puts "Missing: $missing"
puts "SCRIPT_DONE"
