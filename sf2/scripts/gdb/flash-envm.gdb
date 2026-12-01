# Writes the program to eNVM (permanent) and starts it by resetting the board.
# Used by scripts\flash-envm.ps1; the ELF (MEM=envm build) is given on the command line.
set pagination off
set confirm off
target extended-remote localhost:3333
monitor reset init
load
compare-sections
printf "  written: entry=0x%08x\n", $pc
monitor reset run
monitor shutdown
