# Loads the program into eSRAM, starts it and disconnects (run without debugging).
# Used by scripts\run.ps1; the ELF file is given on the command line.
set pagination off
set confirm off
target extended-remote localhost:3333
monitor reset init
load
# load only sets the PC; SP and the vector table address are set explicitly
set $sp = *((unsigned long *)&__vector_table_vma_base_address)
set *0xe000ed08 = &__vector_table_vma_base_address
printf "  loaded: PC=0x%08x SP=0x%08x VTOR=0x%08x\n", $pc, $sp, *(unsigned long *)0xe000ed08
monitor resume
monitor shutdown
