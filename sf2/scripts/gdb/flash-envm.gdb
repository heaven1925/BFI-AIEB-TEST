# Programi eNVM'ye yazar (kalici) ve karti resetleyerek calistirir.
# scripts\flash-envm.ps1 tarafindan kullanilir; ELF (MEM=envm derlemesi) komut satirindan verilir.
set pagination off
set confirm off
target extended-remote localhost:3333
monitor reset init
load
compare-sections
printf "  yazildi: giris=0x%08x\n", $pc
monitor reset run
monitor shutdown
