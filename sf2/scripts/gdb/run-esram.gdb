# Programi eSRAM'e yukler, calistirir ve baglantiyi keser (debug'siz calistirma).
# scripts\run.ps1 tarafindan kullanilir; ELF dosyasi komut satirindan verilir.
set pagination off
set confirm off
target extended-remote localhost:3333
monitor reset init
load
# load yalnizca PC'yi ayarlar; SP ve vektor tablosu adresi elle verilir
set $sp = *((unsigned long *)&__vector_table_vma_base_address)
set *0xe000ed08 = &__vector_table_vma_base_address
printf "  yuklendi: PC=0x%08x SP=0x%08x VTOR=0x%08x\n", $pc, $sp, *(unsigned long *)0xe000ed08
monitor resume
monitor shutdown
